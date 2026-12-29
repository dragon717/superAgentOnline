"""Link the named, actually auditioned candidates with the inventory. No audio redistribution."""
from pathlib import Path
import sys,csv
p=Path(sys.argv[1])
items=[]
for line in (Path(__file__).with_name('listened.tsv')).read_text(encoding='utf8').splitlines():
    if line.strip():items.append(line.split('\t'))
with (p/'Botanica.csv').open(encoding='utf-8-sig') as f:bank=list(csv.DictReader(f))
def save(name,rows):
    with (p/name).open('w',encoding='utf-8-sig',newline='') as f:
        w=csv.DictWriter(f,fieldnames=rows[0].keys(),lineterminator='\n')
        w.writeheader();w.writerows(rows)
heard=[]
for prefix,role,description in items:
    matches=[v for v in bank if v['编号']=='B4-'+prefix]
    assert len(matches)==1,prefix
    item=matches[0];end=min(4,float(item['秒']))
    heard.append(dict(编号=item['编号'],路径=item['相对路径'],建议用途=role,试听秒=f'0–{end:g}',听感及限制=description,
        版本='原库 v4 试听，未加工入库',真峰dBTP=item['真峰dBTP'],折单声道dB=item['降混能量差dB']))
save('选材试听.csv',heard)
risks=[]
for item in bank:
    issue=[]
    if float(item['真峰dBTP'])>0:issue.append('浮点保留余量再转定点')
    if item['降混能量差dB'] and float(item['降混能量差dB'])<-6:issue.append('检查立体声抵消，另选点声源或重做单声道')
    if issue:risks.append(dict(编号=item['编号'],路径=item['相对路径'],真峰dBTP=item['真峰dBTP'],
        折单声道dB=item['降混能量差dB'],复核原因=' | '.join(issue)))
if risks:save('转码复核.csv',risks)
print('Audition notes',len(heard),'QC flags',len(risks))
