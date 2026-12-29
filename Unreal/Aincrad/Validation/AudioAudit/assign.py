"""Create a new balanced code sheet for one 12-person block. Never put the answer key on the player."""
from pathlib import Path
from collections import Counter
from itertools import permutations
import secrets, csv, sys

def allocate():
    random=secrets.SystemRandom()
    music=['固定','动态','仅环境与动作']
    takes=['路线一','路线二','路线三']
    random.shuffle(music);random.shuffle(takes)
    rows=[(order,tuple((x+order[0]+r)%3 for x in order)) for order in permutations(range(3)) for r in range(2)]
    random.shuffle(rows)
    for column in (0,1):
        assert sorted(Counter(row[column] for row in rows).values())==[2]*6
        for pos in range(3):
            assert sorted(Counter(row[column][pos] for row in rows).values())==[4]*3
    assert sorted(Counter(pair for order,tape in rows for pair in zip(order,tape)).values())==[4]*9
    assignments=[]
    for person,(order,tape) in enumerate(rows,1):
        for n,(x,y) in enumerate(zip(order,tape),1):
            assignments.append([f'P{person:02}',n,secrets.token_hex(5).upper(),music[x],takes[y]])
    assert len(set(r[2] for r in assignments))==36
    return assignments

if __name__=='__main__':
    dest=Path(sys.argv[1]).resolve()
    dest.mkdir(mode=0o700,parents=True,exist_ok=False)
    rows=allocate()
    for filename,col in [('播放单',3),('仅组织者-解盲表',5)]:
        with (dest/(filename+'.csv')).open('x',encoding='utf-8-sig',newline='') as f:
            w=csv.writer(f,lineterminator='\n')
            w.writerow(['匿名受试号','当人顺序','盲码','条件','事件带'][:col])
            w.writerows(r[:col] for r in rows)
    print('12 subjects, 36 trials. Assignments only. No listening data collected.')
