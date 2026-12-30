"""Assemble the shared scale room, portrait controls and cloth trial.
Run with the scale workspace and the directory containing ResidentDesk.wasm.
A deployed workspace keeps two portable WebAssembly modules. HTML, CSS and JS are assembled in memory.
"""
import base64,json
from pathlib import Path
import sys

src=Path(__file__).resolve().parent
room=src/'Room'
resident=src.parents[4]/'Plugins/AetherForge/Tools/Residents'

def experiments(build):
    module=base64.b64encode((build/'RenderLab.wasm').read_bytes()).decode('ascii')
    read=lambda name:(room/name).read_text(encoding='utf-8')
    notes=[]
    for i,line in enumerate(read('lesson-notes.txt').splitlines(),1):
        key,detail=line.split('|')
        if int(key[:3])!=i or not detail:raise ValueError(line)
        notes.append((key[4:],detail))
    if len(notes)!=100:raise ValueError('Incomplete rendering notes')
    script=read('lessons.js').replace('__RENDER_MODULE__',module).replace('__NOTES__',json.dumps(notes,ensure_ascii=False))
    return read('lessons.html'),read('lessons.css'),script

def standalone(build,target):
    html,styles,code=experiments(build)
    common=(room/'style.css').read_text(encoding='utf-8')
    if '</script' in code.lower():raise ValueError('Script delimiter in lesson text')
    target.write_text('<!doctype html><html lang="zh-Hans"><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">'
        '<title>木鸟领域 · 100 项渲染实验</title><style>'+common+'\\n'+styles+
        'body[data-lessons]{display:block;background:#dce7e1}body[data-lessons] dialog::backdrop{background:transparent}</style>'
        '<body data-lessons>'+html+'<script>'+code+'</script></body></html>',encoding='utf-8')

def assemble(build):
    wasm=base64.b64encode((build/'ResidentDesk.wasm').read_bytes()).decode('ascii')
    text=lambda name:(src/name).read_text(encoding='utf-8')
    panel=text('portrait.html')
    lab,style,script=experiments(build)
    shell=text('Room/index.html')
    if shell.count('<!-- rendering-lab -->')!=1 or shell.count('<!-- portrait-panel -->')!=1:
        raise ValueError('Missing portrait panel slot')
    files={
        'scene.js':text('Room/scene.js'),
        'stride.js':text('Room/stride.js'),
        'world-light.js':text('Room/world-light.js'),
        'style.css':text('Room/style.css')+'\n'+text('cloth.css')+'\n'+style,
        'portrait.js':(resident/'recipe.js').read_text(encoding='utf-8')+'\n'+text('appearance.js')+'\n'+'\n'.join(text('portrait_'+part+'.js') for part in ('hair','render','compare','panel')).replace('__SHARED_WASM__',wasm),
        'portrait.css':text('portrait.css')+'\n'+(resident/'recipe.css').read_text(encoding='utf-8'),
        'cloth.js':text('cloth.js'),
        'scale.js':text('Room/scale.js')+'\n'+script,
        'index.html':shell.replace('<!-- portrait-panel -->',panel).replace('<!-- rendering-lab -->',lab),
    }
    return files

def install(root,build,check=False):
    for required in ('cloth/A02.rig','residents/index.json','wildlife/index.json'):
        if not (root/required).is_file():raise FileNotFoundError(root/required)
    for name in ('ResidentDesk.wasm','RenderLab.wasm'):
        data=(build/name).read_bytes()
        if not data.startswith(b'\x00asm\x01\x00\x00\x00'):raise ValueError('Invalid module: '+name)
        target=root/name
        if target.is_file() and target.read_bytes()==data:continue
        if check:raise ValueError('Out of date: '+name)
        temp=target.with_suffix('.installing')
        temp.write_bytes(data)
        temp.replace(target)
    files=assemble(root)
    print('Scale GM ·',len(files),'web resources assembled from verified modules')

if __name__=='__main__':
    if sys.argv[1]=='--standalone':
        standalone(Path(sys.argv[2]),Path(sys.argv[3]));raise SystemExit
    install(Path(sys.argv[1]),Path(sys.argv[2]),'--check' in sys.argv[3:])
