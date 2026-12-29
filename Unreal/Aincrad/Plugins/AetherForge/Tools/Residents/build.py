"""Rebuild resident meshes from AF cards. --publish also emits both runtime levels and GM data."""
import sys,subprocess,shutil,json,tempfile,os
from pathlib import Path
from argparse import ArgumentParser
from runtime import AF,UE,HERE,CODES,native,read,write,np
from shape import read_cards,Shape,RECIPES,read_recipes
from grow import heads
from grooming import make_hair
from dress import worn
from model import glb
from bind_hair import bind as bind_locks

def run(*argv,**options):
    return subprocess.run([str(v) for v in argv],check=True,**options)
def prepare(out,compileDir,cloth=False,compile_tools=True):
    packets=out/'base';packets.mkdir()
    exe=compileDir/'af_character'
    if compile_tools:
        run('make','-s','-C',AF,'-j','5','BUILD='+str(compileDir),exe,*([compileDir/'af_cloth'] if cloth else []))
    for state in ('base','full'):
        with (packets/f'studio-{state}.buf').open('xb') as stream:
            run(exe,'--wear',state,'--hair','off','--tier','studio','--out','-',stdout=stream)
    return packets

def build(out,profiles,codes):
    packets=prepare(out,out/'native')
    stage=out/'stage';assets=out/'models'
    for p in (stage,assets):p.mkdir()
    db=read_cards(profiles);heads(packets,stage,codes,db)
    # The native head remains in the dressed build; use the same deformation,
    # changing the cap and garments rather than swapping the face.
    src,f=native((packets/'studio-full.buf').read_bytes())
    entries=[]
    for code in codes:
        card=getattr(db,code);shape=Shape(card);folder=stage/code
        if card.id!=code:raise ValueError('Wrong card for '+code)
        v,t=read(folder/'left-head.buf')
        locks,groom=make_hair(shape,v,t)
        body=worn(shape,src,f,v)
        packet=folder/'left-full.buf'
        info=write(packet,[*body,*locks])
        bind_locks(folder,shape,groom,sum(len(section) for section,_ in body))
        item=glb(code,packet,assets/(code+'.glb'))
        with np.load(folder/'hair.npz') as guides:
            item.update(packet=info['sha256'],guides=len(guides['zone']),branches=int((guides['parent']>=0).sum()))
        entries.append(item)
        print(code,item['triangles'],'triangles',flush=True)
    (assets/'index.json').write_text(json.dumps(entries,indent=2))
    recipe=json.dumps(read_recipes(profiles),ensure_ascii=False)
    for dst in (assets,stage): (dst/'residents.json').write_text(recipe,encoding='utf-8')
    return stage

if __name__=='__main__':
    cli=ArgumentParser(description=__doc__)
    cli.add_argument('--out',type=Path)
    cli.add_argument('--cards',type=Path,default=RECIPES)
    cli.add_argument('--id',choices=CODES,action='append')
    cli.add_argument('--publish',action='store_true',help='Emit AFH4, AF dimensions and Scale GM residents in a fresh batch')
    opts=cli.parse_args()
    codes=opts.id or CODES
    if len(set(codes))!=len(codes):cli.error('duplicate id')
    if opts.publish and tuple(codes)!=tuple(CODES):cli.error('Publishing requires the complete ordered cast')
    if opts.out:
        out=opts.out.resolve();out.mkdir(parents=True,exist_ok=False)
    else:
        proof=UE/'LocalProof';proof.mkdir(exist_ok=True)
        out=Path(tempfile.mkdtemp(dir=proof,prefix='ResidentBuild.'))
    print(out,flush=True)
    site=build(out,opts.cards,codes)
    if opts.publish:
        from gallery import publish
        from ScaleGM import body_measures,enable_portrait
        from check import audit
        target=out/'AF'
        publish(out,target)
        run('make','-s','-C',AF,'-j','5','BUILD='+str(out/'native'),out/'native/af_cloth')
        shutil.copy2(out/'native/af_cloth',target/'cloth/ScaleCloth')
        (target/'ResidentDimensions.h').write_text(body_measures.generate(target))
        room=UE/'Validation/Atelier/Residents/Clay/ScaleGM'
        run('zsh',room/'compile_controls.zsh',out/'native')
        for name,content in enable_portrait.assemble(out/'native').items():
            (target/name).write_text(content,encoding='utf-8')
        shutil.copy2(room/'cloth_api.py',target/'cloth_api.py')
        audit(out)
