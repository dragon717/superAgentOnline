"""Generate resident layers using ONLY the procedural T-pose packet and design controls."""
from shape import *
from locator import eye_frame
def heads(binroot,dest,keys,params,tier='studio'):
    src,f=native((binroot/(tier+'-base.buf')).read_bytes())
    for key in keys:
        shape=Shape(getattr(params,key))
        out=dest/key;out.mkdir(exist_ok=True,parents=True)
        v,t=shape.surface(src,f)
        summary=write(out/'left-head.buf',[(v,t)])
        origin,ipd=eye_frame(v)
        summary.update(height=float(1000*v['p'][:,2].max()),span=float(np.ptp(v['p'][:,0])*1000),
            eye=origin.tolist(),pupil=ipd,chin=shape.chin,id=key)
        (out/'left.json').write_text(json.dumps(summary,indent=2))
        print(key,summary['height'],summary['span'],summary['triangles'],flush=True)
if __name__=='__main__':
    heads(Path(sys.argv[1]),Path(sys.argv[2]),sys.argv[3:] or CODES,read_cards())
