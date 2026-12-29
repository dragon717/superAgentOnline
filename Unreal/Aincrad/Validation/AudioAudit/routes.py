"""Cross-check project WAVs, editor properties, import records and an independently listed IoStore."""
import csv,json,hashlib,re,sys
from pathlib import Path
from collections import defaultdict

root=Path(__file__).resolve().parents[2]
dest=Path(sys.argv[1]).resolve()
src=dest/'Source/Aincrad'
pawn=(src/'FieldPawn.cpp').read_text()
def save(filename,rows):
    with (dest/filename).open('w',encoding='utf-8-sig',newline='') as f:
        w=csv.DictWriter(f,fieldnames=rows[0].keys(),lineterminator='\n')
        w.writeheader();w.writerows(rows)
def sha(f):return hashlib.sha256(f.read_bytes()).hexdigest()
enum=[v.strip() for v in re.search(r'enum class Sound:\w+\s*\{(.*?)\}',(src/'Play/Play.h').read_text(),re.S)[1].split(',')]
keys=re.findall(r'"(\w+)"',re.search(r'cueName\(Sound cue\).*?keys\[\]=\{(.*?)\}',(src/'Play/Play.cpp').read_text(),re.S)[1])
assert len(set(keys))==len(enum)==len(keys) and enum[-1]=='Foot'
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from field_foley import families
takes=families(src)
def filenames(key):
    return takes.get(key,[key])
catalog=(src/'Play/FieldSound.h').read_text()
legacy=re.findall(r'"(Legacy_\w+)"',catalog)
assert len(legacy)==9
mapped={k:legacy[int(i)] for k,i in re.findall(r'case Sound::(\w+):return (\d+);',catalog)}
mapped.update(Rumble='id == 4 → '+legacy[4]+' | 其他 → '+legacy[2],
              Splash='inPond(pos) → '+legacy[7]+' | 其他 → '+legacy[8])
assert len(mapped)==7
ui_start=pawn.index('if(event.cue==field::Sound::Enter')
flat=set(re.findall(r'event.cue==field::Sound::(\w+)',pawn[ui_start:pawn.index('UGameplayStatics::PlaySound2D',ui_start)]))
assert flat=={'Enter','Touch','Dismiss','Reveal'}
sites=defaultdict(list)
for file in sorted(src.rglob('*')):
    if file.suffix not in ['.cpp','.h','.inl','.mm']:continue
    for n,line in enumerate(file.read_text().splitlines(),1):
        if not re.search(r'\b(emit|cue)\(',line):continue
        for k in re.findall(r'Sound::(\w+)',line):
            sites[k].append(f'{file.relative_to(src)}:{n}')
labels='进场 揭示 点选或触物 关闭 抓握 放手 咬下 落地 换手 开试炼 预警或惊动 冲锋 格挡或盾击 受击 未中 硬面接触 伤害 胜利 解锁 拾取 拒绝 失败 蓄力 掠风或翻滚 引燃 蒸汽 结冰 花开 水花 风 雷闪或剑技 爆鸣 石块 木构件 劈裂 时停 时溯 恢复或复原 取消 云雨 雷击 居民 脚步或蹄步'.split()
assert len(labels)==len(keys)
events=[]
shared={'Swipe':'雷闪 → Legacy_sweep','Arc':'雷闪 → Legacy_ink','Wind':'奇点 → Legacy_lift','Rumble':'奇点 → Legacy_collapse'}
for index,(k,key,label) in enumerate(zip(enum,keys,labels)):
    events.append(dict(槽位=index,事件=k,语义=label,逻辑名=key,常规=' | '.join(filenames(key)),调用='2D' if k in flat else 'AtLocation',
        桌面优先=shared.get(k,'同常规'),
        visionOS优先=mapped.get(k,'同常规'),Legacy不可用=' | '.join(filenames(key)) if k in mapped else '不适用',
        例外={'Miss':'普通剑挥空只留事件，其他未中用轻风','Edge':'木构件用 timber，104 地震已有爆鸣，跳过刃击','Charge':'普通剑不触发','Touch':'同包按下攻击时不重复点选'}.get(k,''),
        常规不可用='组内换一条，全部缺失跳过',显式发声位置_静态检索=' | '.join(sites[k]) or '待查'))
save('事件双端路由.csv',events)
waves=json.loads((dest/'Audit/waves.json').read_text())
with (dest/'ios.csv').open(encoding='utf-8-sig') as file:
    chunks=defaultdict(dict)
    for r in csv.DictReader(file,skipinitialspace=True):
        if '/Runtime/Audio/' in r['Filename']:
            stem=Path(r['Filename']).stem
            assert r['ChunkType'] not in chunks[stem]
            chunks[stem][r['ChunkType']]=r
uassets={f.stem:f for f in (root/'Content/Runtime/Audio').glob('*.uasset')}
sources={f.stem:f for folder in ['Audio','LegacySound'] for f in (root/'Art'/folder).glob('*.wav')}
bound=set(legacy)|{name for key in keys for name in filenames(key)}
assert bound<=sources.keys()==waves.keys()==uassets.keys()
retired={'Legacy_edge','charge','touch','hurt','hit','miss','alert','block','rush','edge'}
assert not (retired&sources.keys())
delta={'only_in_package':sorted(chunks.keys()-sources.keys()),'missing_in_package':sorted(sources.keys()-chunks.keys())}
(dest/'package_delta.json').write_text(json.dumps(delta,indent=2)+'\n')
if any(delta.values()):print('Package differs from checkout. See package_delta.json',delta)
rows=[]
for k,p in sorted(sources.items()):
    u=uassets[k];raw=u.read_bytes()
    records=set(re.findall(rb'\[\{ "RelativeFilename".*?\}\s*\]',raw))
    assert len(records)==1 and b'/Script/Engine.SoundWave' in raw,k
    a=json.loads(records.pop())[0]
    assert (u.parent/a['RelativeFilename']).resolve()==p
    assert a['FileMD5'].lower()==hashlib.md5(p.read_bytes()).hexdigest()
    w=waves[k];assert 'UNREADABLE' not in str(w)
    if chunks[k]:assert 'ExportBundleData' in chunks[k]
    x=defaultdict(str,chunks[k].get('ExportBundleData',{}))
    b=defaultdict(str,chunks[k].get('BulkData',{}))
    legacy_source=k in legacy
    reference=dest/'generated'/p.name
    identical=sha(p)==sha(reference)
    assert identical,k
    combat=k.startswith(('guard_iron_','blade_bind_','boar_','strike_body_','armor_thump_'))
    if combat:assert w['attenuation_settings']=='/Game/Runtime/Acoustics/CombatNear.CombatNear',k
    rows.append(dict(名称=k,源=p.relative_to(root).as_posix(),SoundWave=u.relative_to(root).as_posix(),
        SHA256资产=sha(u),导入MD5与WAV一致=a['FileMD5'],来源对照='Design/Audio/render_legacy.py' if legacy_source else ('Design/Audio/Combat/render.py' if combat or k in ('gear_tap','grip_draw') else 'Validation/effects.py'),
        对照字节一致='是' if identical else '否',用途='Legacy' if legacy_source else ('常规事件' if k in bound else '无直接槽位'),
        衰减=w['attenuation_settings'] or '无',并发组数=len(w['concurrency_set']),覆盖并发=w['override_concurrency'],
        优先级=w['priority'],循环=w['looping'],虚拟化=w['virtualization_mode'],加载=w['loading_behavior'],
        显式类别=w['sound_class_object'] or '无',显式子混音=w['sound_submix_object'] or '无',
        包内标识=x['PackageId'],包内导出字节=x['CompressedSize'],包内Bulk字节=b['CompressedSize'],
        导出块Hash=x['Hash'],Bulk块Hash=b['Hash']))
save('导入与签名包.csv',rows)
files=[dest/'Tests/Play.cpp',src/'Wear/Protection.h',src/'FieldPawn.cpp',src/'FieldPawn.h',src/'Aincrad.Build.cs',root/'Native/SpatialInput/XRInput.swift',root/'Aincrad.uproject',
       root/'Config/DefaultGame.ini',root/'Editor/FieldMobile/build_field_mobile.py',root/'Editor/build_materials.py',
       root/'Validation/effects.py',root/'Design/Audio/render_legacy.py',root/'Design/Audio/Reference/sources.json',root/'Validation/field_foley.py',root/'Design/Audio/Combat/render.py',root/'Editor/Audio/import_combat.py',root/'Validation/record_reel.zsh',root/'Validation/mix_reel.py']
for folder in ['Play','Vision','Spatial']:
    files.extend(f for f in (src/folder).rglob('*') if f.suffix in ('.cpp','.inl','.h'))
save('取证版本.csv',[dict(相对工程路径=f.relative_to(dest if f.is_relative_to(dest) else root).as_posix(),SHA256=sha(f)) for f in sorted(files)])
print(len(events),'slots',len(mapped),'overrides',len(rows),'waves',sum(r['对照字节一致']=='是' for r in rows),'source matches')
print('Unresolved sites:',[r['事件'] for r in events if r['显式发声位置_静态检索']=='待查'])
