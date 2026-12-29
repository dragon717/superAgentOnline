"""Independent checks on an AF release in a new directory."""
from pathlib import Path
import json,struct,sys,hashlib,subprocess
from concurrent.futures import ThreadPoolExecutor
import numpy as np
from runtime import read,CODES
from scale_audit import measure
from locator import eye_frame

def audit(root,codes=CODES):
    target=root/'AF';folder=target/'residents'
    info=json.loads((folder/'index.json').read_text())
    assert info['source']=='AetherForge' and len(info['items'])==len(CODES)
    game=(target/'ResidentHeads.bin').read_bytes()
    assert game[:8]==struct.pack('<4sI',b'AFH4',len(CODES)) and len(game)<=16*1024**2
    meta={x['id']:x for x in info['items']}
    assert set(meta)==set(CODES)
    def verify(key):
        row=meta[key]
        full=measure(folder/row['glb'],row)['marksMm']
        preview=measure(folder/row['previewGlb'],row)['marksMm']
        change=max(abs(value-preview[name])for name,value in full.items())
        assert change<=5.,(key,change)
        data=(folder/(key+'.face')).read_bytes()
        end=4+struct.unpack_from('<I',data)[0]
        table=json.loads(data[4:end])
        assert table['generator']=='AetherForge' and table['code']==key and table['version']==2
        count=table['guideCount']
        links=np.frombuffer(data,'<f4',2*count,end+table['parentOffset']).reshape(-1,2)
        refs=np.zeros(count+1,dtype=bool)
        for item in table['parts']:
            if 'bindings' not in item:continue
            bindings=np.frombuffer(data,'<u2',item['count']*2,end+item['bindings']).reshape(-1,2)
            refs[bindings[:,0]]=True
        assert refs[1:].all() and np.all((links[:,0]>=-1)&(links[:,0]<np.arange(count)))
        assert np.all((links[:,1]>=0)&(links[:,1]<=1))
        head,faces=read(root/'stage'/key/'left-head.buf')
        origin,ipd=eye_frame(head)
        assert abs(ipd-table['eye']*2)<.001
        assert np.max(abs(np.array(table['origin'])[[0,2,1]]*[1000,-1000,1000]-origin))<.001
        cloth=target/'cloth'
        binding=json.loads((cloth/(key+'.json')).read_text())
        assert binding['sha256']==hashlib.sha256((folder/row['glb']).read_bytes()).hexdigest()
        assert binding['meshBytes']==table['size'] and binding['mapBytes']==(cloth/(key+'.map')).stat().st_size
        for fit,wind in [(0.,0.),(.62,1.85),(1.,8.)]:
            response=subprocess.check_output([cloth/'ScaleCloth',cloth/(key+'.rig'),str(fit),str(wind),'1'],timeout=30)
            block,values=response.split(b'\n',1);run=json.loads(block)
            assert run['mainAccepted']>0 and run['nodes']==binding['nodes'] and run['frames']==121
            assert np.isfinite(np.frombuffer(values,'<f4')).all() and len(values)==121*binding['nodes']*12
            assert max(run[x] for x in ('pinMm','seamMm','bodyMm','contactMm'))<.5,(key,fit,wind,run)
            if key=='A02':
                assert run['layerSamples']>0 and run['layerResidualMm']<.5 and run['stretch']<.19,(key,fit,wind,run)
        print('PASS',key,'max LOD change',round(change,3),'mm, guides',count,flush=True)
        return dict(id=key,spanMm=full['span'],crownMm=full['crown'],lodJumpMm=change,
                    guides=count,branches=int(np.sum(links[:,0]>=0)),clothNodes=binding['nodes'])
    with ThreadPoolExecutor(max_workers=4) as workers:
        result=list(workers.map(verify,codes))
    (target/'verification.json').write_text(json.dumps(result,indent=2)+'\n')
    return result

if __name__=='__main__':audit(Path(sys.argv[1]).resolve())
