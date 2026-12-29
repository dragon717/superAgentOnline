"""Make an A1 pattern in physical millimetres. Run Draft.cpp first. The cloth solver consumes the stitch line."""
import argparse
from pathlib import Path
import numpy as np
p=argparse.ArgumentParser(description=__doc__)
p.add_argument("draft",type=Path)
p.add_argument("output",type=Path)
args=p.parse_args()
scale=.86495330447
rows=np.loadtxt(args.draft).reshape(4,13,13,6)
net=rows[:,:,:,3:5]*1000.*scale
assert np.allclose(net[:2],net[2:])
def seam(a):
    return np.linalg.norm(np.diff(a,axis=0),axis=1).sum()
def outside(v):
    return np.array([v[1],-v[0]])/np.linalg.norm(v)
def cuts(x):
    # Miter the intersections of the offset side, neck and turn-under stitch lines.
    q=np.vstack((x[0,:-1],x[:-1,-1],x[-1,:0:-1],x[:0:-1,0]))
    result=[]
    for i in range(len(q)):
        previous=(i-1)%len(q)
        a=outside(q[i]-q[previous]);b=outside(q[(i+1)%len(q)]-q[i])
        w=lambda j:(10 if 24<=j<36 else 8)*scale
        offset=np.linalg.solve(np.array([a,b]),np.array([w(previous),w(i)])) if abs(a[0]*b[1]-a[1]*b[0])>.001 else a*w(i)
        if np.linalg.norm(offset)>16:offset*=16/np.linalg.norm(offset)
        result.append(q[i]+offset)
    return q,np.array(result)
def let(x,y,s,size=6,bold=400,color="#263c42",anchor="start"):
    doc.append(f'<text x="{x:.2f}" y="{y:.2f}" font-size="{size}" font-weight="{bold}" fill="{color}" text-anchor="{anchor}">{s}</text>')
def line(points,color,width=.5,dash="",closed=False,fill="none"):
    points=' '.join(f'{x:.3f},{y:.3f}' for x,y in points)
    tag="polygon" if closed else "polyline"
    dash=f' stroke-dasharray="{dash}"' if dash else ''
    doc.append(f'<{tag} points="{points}" stroke="{color}" stroke-width="{width}" fill="{fill}"{dash}/>')
def rule(x,y,a,b,stroke="#b5c2bb",size=.5):line([[x,y],[a,b]],stroke,size)
doc=['<svg xmlns="http://www.w3.org/2000/svg" width="841mm" height="594mm" viewBox="0 0 841 594">',
     '<rect width="841" height="594" fill="#f9f8f3"/><g font-family="PingFang SC, Noto Sans CJK SC, sans-serif" stroke-linejoin="round">']
ink='#20393e';red='#913e2b';gold='#ac7b32';teal='#197b75'
let(30,35,"A02    信使红披肩",14,650,ink)
let(30,51,"前中开襟   /   后中拼缝   /   两侧肩缝对合",6.4,500)
let(811,32,"01    /    纸样",8,650,red,"end")
let(811,49,"A1  横向    ·    1∶1    ·    单位 mm",6.3,400,ink,"end")
rule(30,66,811,66,ink,.8)
for i in (0,1):
    labelX=30+i*400
    x=net[i].copy()
    x+=np.array([labelX+194-(x[:,:,0].min()+x[:,:,0].max())/2,148-x[:,:,1].min()])
    stitch,cut=cuts(x)
    edge=seam(x[:,-1]);neck=seam(x[0]);length=seam(x[:,0]);hem=seam(x[-1])
    let(labelX,91,("A   前片","B   后片")[i],10,650,red)
    let(labelX+72,90,"左右镜像各 1 片",6.4,450)
    let(labelX,107,f"领缘  {neck:.1f}     ·     侧缝  {edge:.1f}     ·     下摆  {hem:.1f}     ·     中线  {length:.1f}",5.7)
    line(cut,ink,.62,closed=True,fill="#f0e2d8" if not i else "#e2ece8")
    for j in range(1,12):
        line(x[j], '#c8bcb0' if not i else '#b8cbc4',.27)
        line(x[:,j], '#c8bcb0' if not i else '#b8cbc4',.27)
    line(stitch,red,.61,'3.3 1.9',True)
    line(x[-1],gold,1.3)
    for k in (3,6,9):
        q=x[k,-1];n=outside(x[k+1,-1]-x[k-1,-1])
        line([q-2*n,q+8*n],ink,.9)
        let(q[0]+12,q[1]+2,f"S{k//3}",5.6,600,ink)
    if not i:
        q=x[3,0]
        doc.append(f'<circle cx="{q[0]:.2f}" cy="{q[1]:.2f}" r="3.35" fill="#fff" stroke="{red}" stroke-width=".68"/>')
        rule(*q,q[0]-35,q[1]-19,red,.65)
        let(q[0]-37,q[1]-22,"前中固定点",6.2,550,red,"middle")
    mid=x[6,6]
    along=(x[10,6]-x[2,6]);along/=np.linalg.norm(along)
    right=outside(along);a=mid-45*along;b=mid+42*along
    line([a,b],teal,.83);line([a+7*along+2.2*right,a,a+7*along-2.2*right],teal,.85)
    line([b-7*along+2.2*right,b,b-7*along-2.2*right],teal,.85)
    let(*(mid+right*13), "经向",6,600,teal)
    let(x[-1,5,0]-8,x[-1,5,1]+29,"折边",6.2,500,gold,"middle")
    let(x[0,6,0]+10,x[0,6,1]-20,"领口",6.1,500,ink,"middle")
    let(labelX+193,467,("前中只固定扣下接点，余下开襟","后中全长对合，两处肩侧按 S1 至 S3 缝合")[i],6.4,500,ink,"middle")
rule(423,85,423,467,'#c7d1cc')
rule(30,487,811,487,ink,.6)
rule(30,511,54,511,ink,.85);let(61,513,"裁切线",6.5,600)
line([[129,511],[154,511]],red,.65,"3 2");let(161,513,"净缝线",6.5,600)
rule(224,511,249,511,gold,1.3);let(256,513,"下摆折线",6.5,600)
let(30,539,"版型已按女二身段缩放一次。裁切线含缝份 6.92 mm，下摆折边 8.65 mm。",6.4)
let(30,558,"底布共四片。内领、翻领、领座、金扣和绣线另按穿戴参数装配。",6.4)
rule(698,535,798,535,ink,1)
for i in range(11):rule(698+i*10,535,698+i*10,535-(6 if i%5==0 else 3),ink,.65)
let(748,553,"打印校尺  100 mm",6.3,550,ink,"middle")
doc.append('</g></svg>')
args.output.write_text('\n'.join(doc)+'\n',encoding='utf-8')
