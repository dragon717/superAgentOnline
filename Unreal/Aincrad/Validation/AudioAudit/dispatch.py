"""Exercise both platform branches with independently declared expectations."""
import sys,csv,subprocess
from pathlib import Path
p=Path(sys.argv[1]).resolve()
src=p/'Source/Aincrad'
pawn=(src/'FieldPawn.cpp').read_text()
a=pawn.index('for(const auto& event:S.events){\n        if(event.serial<=L.Heard)')
b=pawn.index('\n}\nvoid AFieldPawn::SaveJourney()',a)
(p/'dispatch.inl').write_text(pawn[a:b]+'\n')
subprocess.run(['clang++','-std=c++17','-O2','-I'+str(src),'-I'+str(src/'Play'),'-I'+str(p),
    *sorted((p/'obj').glob('*.o')),Path(__file__).with_suffix('.cpp'),'-o',p/'dispatch'],check=True)
with (p/'分支故障注入.csv').open('w') as out:
    subprocess.run([p/'dispatch'],stdout=out,check=True)
with (p/'分支故障注入.csv').open(encoding='utf-8-sig') as f:
    rows=list(csv.DictReader(f))
assert len(rows)==53
assert {r['cue'] for r in rows if r['shared']=='1'}=={'swipe','arc','wind','rumble'}
for r in rows:
    key=r['cue']
    ordinary={'block':'guard_iron_a','hit':'strike_body_a','hurt':'armor_thump_a','edge':'blade_bind_a',
        'miss':'swipe_light','rush':'boar_hooves_a','alert':'boar_warning','touch':'gear_tap','charge':'grip_draw'}.get(key,key)
    if key=='miss' and r['id']=='0' or key=='edge' and r['id']=='104':ordinary='-'
    legacy={'swipe':'sweep','ignition':'ash','ice':'rime','arc':'ink','wind':'lift',
            'rumble':'fault' if r['id']=='4' else 'collapse','splash':'plunge' if r['inPond']=='1' else 'pearls'}.get(key)
    expected='Legacy_'+legacy if legacy else None
    assert r['vision']==(expected or ordinary) and r['vision_no_regular']==(expected or '-'),r
    assert r['desktop']==(expected if r['shared']=='1' else ordinary),r
    assert r['desktop_no_regular']==(expected if r['shared']=='1' else '-'),r
    assert r['desktop_no_legacy']==r['vision_no_legacy']==ordinary,r
    assert r['vision_no_banks']==r['desktop_no_banks']=='-',r
print('Legacy choices',sum(r['vision'].startswith('Legacy_') for r in rows))
