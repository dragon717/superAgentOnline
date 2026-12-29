"""Layouts for the fixed scale comparison prints. All source PNGs remain available."""
from atelier import *
ANGLES=[0,-45,-90,-135,180,135,90,45]
LABELS=['正面','左前 45°','左侧 90°','左后 135°','背面','右后 135°','右侧 90°','右前 45°']
def sheet(path,w,h,cols,entries,bar=34,white=0):
    path.parent.mkdir(exist_ok=True,parents=True)
    rows=(len(entries)+cols-1)//cols
    config=f'{path} {w} {h} {cols} {rows} {bar} {white}'
    for file,label in entries:
        if not file.is_file():raise FileNotFoundError(file)
        config+='\t'+str(file)+'\t'+label
    subprocess.run([W/'Build/Sheets'],input=config+'\n',text=True,check=True)
def art():
    base=UE/'Design/Residents/FirstFloor'
    for i,code in enumerate(CODES):
        name,edges,num=('OriginalWomen',[0,383,767,1154,1536],i) if i in (0,3) else ('CourierApothecary',[0,768,1536],i-1) if i<4 else ('Townsmen',[0,445,884,1329,1774],i-4)
        left,right=edges[num:num+2]
        target=W/'Reference'/(code+'.png')
        if not target.exists() or os.getenv("REFRESH_PANELS"):
            height=1024 if i<4 else 887
            subprocess.run(["ffmpeg","-v","error","-y","-i",base/(name+".png"),"-vf",f"format=rgb24,crop={right-left}:{height}:{left}:0:exact=1","-frames:v","1",target],check=True)
def legacy():
    art()
    root=W/'Pre'
    for key in CODES:
        d=root/key
        items=[(d/(p+str(y)+'.png'),s+' · '+label) for p,s in [('bare','无发'),('hair','带发')] for y,label in zip(ANGLES,LABELS)]
        sheet(d/'heads.png',376,376,4,items)
        sheet(d/'body.png',455,545,3,[(d/(p+str(y)+'.png'),s+' · '+str(y)+'°') for p,s in [('shape','旧灰模'),('game','旧程序人像')] for y in [0,-90 if p=='game' else 90,180]])
    for layer in ('bare','hair','game','shape'):
        for ang in ([0,-90] if layer in ('bare','hair') else [0]):
            sheet(root/(layer+str(ang)+'.png'),378,534 if layer=='game' else 378,4,[(root/key/(layer+str(ang)+'.png'),key+'   '+name) for key,name in IDS])
    sheet(root/'cast.png',325,376,4,[(root/key/'hair0.png',key+'   '+name) for key,name in IDS])
    sheet(W/'Reference/approved.png',346,610,4,[(W/'Reference'/(key+'.png'),key+'   '+name) for key,name in IDS])
if __name__=='__main__':legacy()
