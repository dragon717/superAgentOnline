"""Known macOS project outputs. Inspect files only, never execute code from a checkout."""
from pathlib import Path
from collections import Counter, defaultdict
import csv
import datetime as dt
import hashlib
import json
import os
import plistlib
import re
import stat
import subprocess

HOME = Path.home()
CODE = HOME / 'Code'
TOOL = Path(__file__).resolve().parent
GLOBAL = TOOL == HOME / 'Documents/Codex/验收管理'
SAO = CODE / 'SAO' if GLOBAL else TOOL.parent.parent
UE = SAO / 'Unreal/Aincrad'
LOGS = TOOL / '清理清单'
PROTECTED = {'.git', '.asset-gm', '参考', '手工', '存档', '原件', '交付', '发布', 'SaveGames', 'Autosaves', 'Backups'}
PRIVATE = {'.mobileprovision','.provisionprofile','.key','.p12','.pfx','.cer','.pem','.keystore',
           '.sav','.save','.v6','.matter','.blend','.blend1','.psd','.kra','.xcarchive','.ipa','.entitlements'}
MEDIA = {'.mp4','.m4v','.mov','.mkv','.webm','.avi','.gif','.png','.jpg','.jpeg','.webp','.exr','.wav'}
PROOF = MEDIA | {'.txt','.json','.csv','.tsv','.log','.html','.htm','.xml','.trace','.profraw','.stats'}
CACHE = {'.pyc','.pyo','.nbc','.nbi'}
UE_BUILD = ('Binaries','Intermediate','DerivedDataCache','Plugins/AetherForge/Binaries',
            'Plugins/AetherForge/Intermediate','Saved/Cooked','Saved/StagedBuilds','Saved/Shaders',
            'Saved/ShaderDebugInfo','Saved/Temp','Saved/MaterialStats','Saved/ToolsetDevManifests',
            'Saved/UnrealBuildTool','Saved/Logs','Build/IOS/UBTGenerated','Build/VisionOS/FileOpenOrder')
VERIFY = {'VisionTests','DesktopUI','EnvironmentTests','Avatar','FirstFloorSpells','Reel','Cut','Grove'}
AF_SHOTS = {'前版实录','肩颈排查','握持排查','训练池','尺度GM','职业装试身','果摊','类人蜥蜴','野猪眼位','卫队长','重建入场'}
AF_TEST_EXPORTS = {'A02长镜头','A02长镜头-落脚与衣摆修正','八位居民-透明母版与预览','居民剪辑素材'}

def digest(p):
    h = hashlib.sha256()
    with p.open('rb') as stream:
        for block in iter(lambda:stream.read(1024*1024),b''):
            h.update(block)
    return h.hexdigest()

def signature(st):
    return st.st_dev,st.st_ino,st.st_size,st.st_ctime_ns,st.st_mtime_ns

def environment():
    opened = subprocess.run(['/usr/sbin/lsof','-nP','-Fn'],capture_output=True)
    names = {os.fsdecode(x[1:]) for x in opened.stdout.splitlines() if x.startswith(b'n/')}
    if opened.returncode or len(names)<10:
        raise RuntimeError('无法可靠读取文件占用，停止清理')
    ps = subprocess.check_output(['/bin/ps','-axo','pid=,args='],text=True,errors='replace')
    commands = [row.strip().split(None,1)[-1] for row in ps.splitlines()
                if row.strip() and int(row.split()[0]) not in (os.getpid(),os.getppid())]
    return names, commands

def protected(p,verify_build=False):
    suffixes=('.xcarchive','.xcworkspace','.xcodeproj')
    if not verify_build:
        suffixes+=('.dsym',)
    return (p.suffix.lower() in PRIVATE or '.matter.' in p.name or
            any(s in PROTECTED or s.lower().endswith(suffixes)
                or s.startswith(('.env','.gitignore')) or s in ('Local.xcconfig','母版','原始素材','用户数据') for s in p.parts))

def ignored(repo):
    """Git's ignored, untracked leaves only. Do not trust repository hooks or external fsmonitor."""
    if repo.is_symlink() or repo.resolve()!=repo or not (repo/'.git').exists():
        raise ValueError('工程根目录不匹配')
    cmd=['/usr/bin/git','-c','core.fsmonitor=false','-C',str(repo)]
    if Path(os.fsdecode(subprocess.check_output(cmd+['rev-parse','--show-toplevel'])).strip())!=repo:
        raise ValueError('Git 根目录不匹配')
    files = subprocess.check_output(cmd+['ls-files','--others','--ignored','--exclude-standard','-z'])
    return {repo/os.fsdecode(f) for f in files.split(b'\0') if f}

class Plan:
    def __init__(self, day):
        self.limit=dt.datetime.combine(day+dt.timedelta(days=1),dt.time()).timestamp()
        self.opened,self.commands=environment()
        self.jobs={}
        self.skips=Counter()
        self.git={}
        self.source_checks={}
        self.review=[]
    def skip(self,path,reason):
        self.skips[reason]+=1
        self.review.append((str(path),reason))
    def project(self,repo):
        self.git[repo]=ignored(repo)
        return sorted(self.git[repo])
    def add(self,p,group,reason,root,repo=None,*,expected=None,verify_build=False):
        if p in self.jobs:return
        if p==root or not p.is_relative_to(root) or '..' in p.parts or p.resolve()!=p or protected(p.relative_to(root),verify_build):
            self.skip(p,'路径或文件受保护');return
        if repo and p not in self.git[repo]:
            self.skip(p,'不在 Git 忽略产物内');return
        if str(p) in self.opened:
            self.skip(p,'文件正被使用');return
        s=p.lstat()
        if not stat.S_ISREG(s.st_mode) or s.st_uid!=os.getuid() or s.st_dev!=root.stat().st_dev:
            self.skip(p,'特殊文件或属主异常');return
        if max(s.st_birthtime,s.st_mtime)>=self.limit:
            self.skip(p,'晚于截止日');return
        if expected is not None and digest(p) not in expected:
            self.skip(p,'校验不同，可能有手改');return
        self.jobs[p]=(group,reason,root,repo,signature(s),s.st_blocks*512)
    def summary(self):
        sums=defaultdict(lambda:[0,0])
        for group,_,_,_,_,size in self.jobs.values():
            sums[group][0]+=1;sums[group][1]+=size
        for name,(n,size) in sorted(sums.items()):
            print('  %-18s %5d 个 %10.2f MiB'%(name,n,size/1048576))
        for reason,n in self.skips.items():print('  保留',n,reason)
        return sum(v[-1] for v in self.jobs.values())

    def details(self):
        for path, (group, reason, *_) in self.jobs.items():
            print('可清理', path, group, reason, sep='\t')
        for path, reason in self.review:
            print('保留', path, reason, sep='\t')

    def apply(self):
        # Refresh activity, Git eligibility and source manifests after the potentially slow scan.
        opened,commands=environment()
        current={r:ignored(r) for r in self.git}
        if any(signature(p.lstat())!=sig or p.resolve()!=p for p,sig in self.source_checks.items()):
            raise RuntimeError('重建清单发生变动，请重新预览')
        build,gm=busy(commands,opened)
        if LOGS.resolve()!=LOGS:
            raise ValueError('清单目录不可指向其他位置')
        LOGS.mkdir(exist_ok=True,mode=0o700)
        log=LOGS/(dt.datetime.now().strftime('%Y%m%d-%H%M%S-%f')+'.tsv')
        dirs=set(); size=count=0
        # Only empty directories in generator-owned trees, never their parents.
        sweep=[SAO/'build/report',*(UE/k for k in UE_BUILD),UE/'LocalProof/Atelier',UE/'LocalProof/Reel',
               UE/'LocalProof/FirstFloorSpells',UE/'LocalProof/AF-Reconstruction',UE/'LocalProof/Avatar']
        if not build and SAO in current and any(job[3]==SAO for job in self.jobs.values()):
            for base in sweep:
                if base.is_dir() and base.resolve()==base:
                    dirs.add(base)
                    for root,subdirs,files in os.walk(base):
                        subdirs[:]=[name for name in subdirs if not protected(Path(name)) and not (Path(root)/name).is_symlink()]
                        dirs.update(Path(root)/d for d in subdirs)
        with log.open('x',encoding='utf-8',newline='') as f:
            rows=csv.writer(f,delimiter='\t')
            rows.writerow(('处理','类别','分配字节','路径','判断依据'))
            for path,reason in self.review:rows.writerow(('保留','',0,path,reason))
            for p,(group,reason,root,repo,sig,n) in self.jobs.items():
                try:
                    if (str(p) in opened or (repo and p not in current[repo]) or p.resolve()!=p
                            or (group==XCODE and (build or any(f.startswith(str(root)+'/') for f in opened)))
                            or signature(p.lstat())!=sig or (repo==SAO and (build or (gm and uses_gm(p))))):
                        rows.writerow(('跳过',group,0,p,'使用中、Git 状态或文件已变'));continue
                    p.unlink()
                    count+=1;size+=n
                    rows.writerow(('已删',group,n,p,reason))
                    parent=p.parent
                    while parent!=root:
                        dirs.add(parent);parent=parent.parent
                except OSError as e:
                    rows.writerow(('跳过',group,0,p,str(e)))
            for p in sorted(dirs,key=lambda x:len(x.parts),reverse=True):
                if str(p) not in opened and p.resolve()==p:
                    try:p.rmdir()
                    except OSError:pass
        print('项目产物实际删除',count,'个，分配大小 %.2f MiB'%(size/1048576))
        print('清单',log)
        if count!=len(self.jobs):print('有',len(self.jobs)-count,'个变动或未能清理的文件，详见清单')
        return count

def busy(commands,opened):
    # Shell -c and Python -c arguments may contain examples of build commands.
    # Their actual workers are separate processes and remain visible to ps.
    commands=[c for c in commands if not re.match(r'^(?:[^ ]*/)?(?:[zb]?sh|bash|python[0-9.]*) +-[a-zA-Z]*c(?: |$)',c)]
    build=any(re.search(r'(UnrealEditor|UnrealBuildTool|RunUAT|xcodebuild|AutomationTool|prepare_assets|regions\.zsh|derived_assets\.py|/Residents/cache\.py|/MakingOf/reconstruct\.py|/Validation/|/ScaleRoom/roster\.py|[ /]clang\+\+)',s)
              and (str(UE) in s or 'Aincrad.uproject' in s or 'SAO.xcworkspace' in s or 'Validation/check_' in s or 'Validation/run.zsh' in s or 'Apple/VisionPro/regions.zsh' in s or 'Editor/derived_assets.py' in s)
              and 'ScaleGM/server.py' not in s for s in commands)
    build=build or any(x.startswith(str(UE)+'/') and x.endswith(('.lock','/Editor.log','/Aincrad.log')) for x in opened)
    gm=any(('/ScaleGM/server.py' in s or '/CharacterRoom/room.py' in s) and (str(UE) in s or 'AetherForge' in s or 'Validation/Atelier' in s) for s in commands)
    return build,gm

def uses_gm(p):
    return p.is_relative_to(UE/'ScaleGM') or (p.is_relative_to(UE/'LocalProof') and
        p.relative_to(UE/'LocalProof').parts[0].startswith('CharacterRoom-') and p.suffix not in {'.o','.d','.a'})

def catalog(plan):
    """A catalog entry authorizes only the expected digest at an independently scoped path."""
    refs={}
    def read(path):
        p=UE/path
        if p.resolve()!=p or not p.is_file():raise ValueError(path)
        plan.source_checks[p]=signature(p.stat())
        return json.loads(p.read_bytes())
    def insert(name,keys):
        if not re.fullmatch(r'(?:Art/(?:People|Showroom|Tide|Score)|Content/(?:Runtime|Desktop)|Editor/(?:Landscape|Volumetrics)|Design/MetaHuman/Forge|ScaleGM)/[^\n]+',name) or '..' in Path(name).parts:
            return
        refs[UE/name]=set(keys)
    for group,items in read('Editor/DerivedAssets.json').items():
        for name,entry in items.items():
            if isinstance(entry,str):insert(name,[entry]);continue
            insert(name,[entry.get('file'),entry.get('baked')])
            if Path(name).is_absolute() or '..' in Path(name).parts:continue
            for h in entry.get('previous',[]):
                if re.fullmatch('[a-f0-9]{64}',h):refs[UE/'LocalProof/DerivedAssets/Previous'/h/name]={h}
    for name,obj in read('Editor/Packages.json').items():insert(name,[obj['sha256']])
    for name,h in read('Plugins/AetherForge/Tools/Giants/approved.json').items():insert(name,[h])
    for path,target in [('LocalProof/Wayfinder/source.json','Art/People/Wayfinder.bin'),('Art/People/Saurian.af.json','Art/People/Saurian.bin')]:
        if (UE/path).is_file():
            obj=read(path)
            insert(target,[obj[1] if isinstance(obj,list) else obj['sha256']])
            if (UE/target).is_file() and (UE/target).resolve()==UE/target and digest(UE/target) in refs[UE/target]:
                refs[UE/path]={digest(UE/path)}
    for path in ['ScaleGM/.resident-cache.json','ScaleGM/actors/index.json']:
        if not (UE/path).is_file():continue
        obj=read(path); checksum=obj.pop('checksum',None)
        actors='actors/' in path
        raw=json.dumps(obj,ensure_ascii=False,allow_nan=False,sort_keys=actors,separators=(',',':'))+('\n' if actors else '')
        if hashlib.sha256(raw.encode()).hexdigest()!=checksum:
            plan.skip(UE/path,'角色清单校验失败');continue
        before=set(refs)
        if actors:
            for g in obj['groups'].values():
                for name,h in g['outputs'].items():insert('ScaleGM/actors/'+name,[h])
        else:
            for name,h in obj['assets'].items():
                if name in ('ResidentHeads.bin','ResidentForms.bin'):insert('Art/People/'+name,[h])
                elif name.startswith(('residents/','cloth/')):insert('ScaleGM/'+name,[h])
        # Preserve the whole related set when a locally changed member was detected.
        added=set(refs)-before
        if any(p.is_file() and (p.resolve()!=p or digest(p) not in refs[p]) for p in added):
            for p in added:del refs[p]
            plan.skip(UE/path,'角色输出有手改，整组保留')
        else:refs[UE/path]={digest(UE/path)}
    return refs

def historical_copies(paths):
    copies={}
    for p in paths:
        if p.resolve()!=p or not p.is_file():continue
        key=hashlib.sha1(b'blob %d\0'%p.stat().st_size+p.read_bytes()).hexdigest()
        copies[p]=key
    if not copies:return set()
    raw=('\n'.join(set(copies.values()))+'\n').encode()
    result=subprocess.check_output(['/usr/bin/git','-C',str(SAO),'cat-file','--batch-check'],input=raw)
    available={row.split()[0] for row in result.decode().splitlines() if ' blob ' in row}
    return {p for p,key in copies.items() if key in available}

def proof_type(p,old):
    if p.name=='.DS_Store' and len(p.relative_to(UE/'LocalProof').parts)<=4:return '验收目录元数据','Finder 可重建'
    rel=p.relative_to(UE/'LocalProof')
    parts=rel.parts
    name=parts[0]
    ext=p.suffix.lower()
    if len(parts)==1 and p.name in ('view.mp4','clock.wav','welcome.mp4'):
        return '进场取景','Validation/run.zsh 与 Validation/sound.py'
    # Validation/run.zsh also emits directly under LocalProof in a normal checkout.
    if len(parts)==2:
        checks={'stand','welcome','shore','south','south_alt','market','north','north_alt','full'}
        if name=='bin' and (ext=='.o' or p.name in {'record','inspect','spatial','recovery','proof'}):
            return '离线验收构建','Validation/run.zsh'
        if (name=='trace' and ext=='.csv' and p.stem in checks or
            name=='checks' and ext=='.txt' and p.stem in checks|{'spatial'} or
            name=='film' and ext=='.mp4' and p.stem in {'flight','arrive','south','north','traverse'} or
            name=='stills' and ext=='.png' and p.stem in {'whole','under','angle','rear','outer','inside','city','shore','wharf','bank','birds','start','back','iron','stone','market','north','maze','stair','landing','high','cross','well','cut'}):
            return '离线验收输出','Validation/run.zsh'
    if name=='Stream' and len(parts)==2 and p.name in ('Field.regions','Plants.bin','Vines.bin','Vines.sha256'):
        return '地图与植被','Apple/VisionPro/regions.zsh'
    if name=='DerivedAssets' and len(parts)==2 and ext=='.lock':
        return '派生锁文件','Editor/derived_assets.py'
    if name=='Wayfinder' and p.name=='lock':
        return '派生锁文件','Wayfinder 构建锁'
    if name=='ResidentNative' and p.name in ('af_character','af_cloth','inputs.json','Reduce.dylib'):
        return 'AF 工具编译','Residents/cache.py'
    if re.fullmatch('CharacterRoom-(arm64|x86_64)',name) and (
        ext in {'.o','.d','.a','.wasm','.dylib'} or p.name in {'af_character','af_cloth','groom'}):
        return '角色工具编译','打开角色编辑器.command'
    if name=='AF-Reconstruction' and len(parts)==3 and re.fullmatch('[0-9a-f]{64}',parts[1]) and p.name in ('Render','Woven.metal'):
        return 'AF 创生编译','MakingOf/reconstruct.py'
    if name=='Atelier':
        if len(parts)>=3 and re.fullmatch(r'Field-\d{8}-\d{6}-\d+',parts[1]):
            if parts[2]=='Old' and p not in old:return
            if p in old or ext in PROOF or p.name in ('Previous','Current','GustFilm','Woven.metal'):
                return '试装验收工程','Validation/Atelier/Forms/Fitting/plates.zsh'
        if len(parts)==2 and (ext=='.o' or (UE/'Validation/Atelier'/(p.name+'.cpp')).is_file()):
            return '试装工具编译','Validation/Atelier/build.zsh'
    if name in VERIFY or re.fullmatch(r'RenderLab-\d{8}-\d{6}',name):
        if ext in PROOF|{'.o','.air','.metallib','.d','.a','.dylib'} or (not ext and os.access(p,os.X_OK)):
            return '场景与单项验收','Validation 检查、录制与合成'
    if name=='AF14' and len(parts)==2 and p.name.startswith('AF14-') and ext in PROOF:return 'AF 历史验收','AF14 验收输出'
    if name=='AF14' and len(parts)>2 and parts[1] in AF_SHOTS:
        if parts[1]=='重建入场' and parts[2] in AF_TEST_EXPORTS:
            official=p.parents[len(parts)-3]/'交付'
            if not official.is_dir() or not any(official.glob('*/timeline.json')):return
        if parts[1]=='重建入场' and parts[2] not in AF_TEST_EXPORTS|{'首轮实景','巨物实景'}:return
        if ext in PROOF or p.name in ('SHA256SUMS','验收.md'):
            return 'AF 历史验收','AF 试拍、对照与旧版导出，有独立正式交付目录'

def sao(plan):
    if SAO.resolve()!=SAO or UE.resolve()!=UE or not (UE/'Aincrad.uproject').is_file() or not (UE/'Editor/prepare_assets.zsh').is_file():return
    build,gm=busy(plan.commands,plan.opened)
    if build:
        plan.skip(SAO,'SAO 正在构建或验收，结束后再清理');return
    files=plan.project(SAO)
    old=historical_copies(p for p in files if p.is_relative_to(UE/'LocalProof/Atelier') and 'Old' in p.parts)
    try:refs=catalog(plan)
    except (OSError,KeyError,ValueError,TypeError,IndexError,AttributeError) as e:
        refs={};plan.skip(UE,'重建清单不可用，暂不清派生资源 '+str(e))
    for p in files:
        if p.is_symlink() or p.resolve()!=p or not p.is_file():
            plan.skip(p,'非普通文件或路径含链接')
            continue
        group=None
        sub=p.relative_to(SAO)
        if sub.parts[0]=='build':
            # This old report contained copies of concept originals. Require an identical source.
            parts=sub.parts
            if (p.name=='.DS_Store' and (len(parts)==2 or parts[1]=='report')) or (len(parts)==3 and parts[1]=='report' and p.name in ('aincrad-field-report.html','first-floor-choices.html','sao-dec-review.html')):
                group=('旧验收报告','build/report 报告与目录元数据')
            elif len(parts)>=4 and parts[1]=='report' and re.fullmatch(r'(verify|retest)\.[\w-]+',parts[2]):
                if p.suffix in {'.o','.d','.log','.txt','.json','.csv'} or (not p.suffix and os.access(p,os.X_OK)) or (
                        p.name=='run.zsh' and str(p.parent).encode() in p.read_bytes()):
                    group=('旧验收工程','报告目录内的临时编译与复测')
            elif parts[1:3]==('report','floor-one') and p.suffix in {'.png','.import'}:
                image=p if p.suffix=='.png' else p.with_suffix('')
                if image.is_symlink():continue
                if image.is_file():
                    n=image.stat().st_size
                    copies=[SAO/'docs/浮游城/首层初筛'/image.name,*(SAO/'参考/首层概念原稿-1226').glob('*.png')]
                    source=next((x for x in copies if x.is_file() and x.resolve()==x and x.stat().st_size==n and digest(x)==digest(image)),None)
                    if not source:
                        plan.skip(p,'未找到相同首层原图');continue
                    plan.source_checks[source]=signature(source.stat())
                group=('首层图像副本','核对原图与导入元数据')
            if group:plan.add(p,*group,SAO,SAO)
            else:plan.skip(p,'未识别的 build 内容')
            continue
        if not p.is_relative_to(UE):continue
        rel=p.relative_to(UE)
        first=rel.parts[0]
        if gm and uses_gm(p):
            plan.skip(p,'尺度 GM 或角色服务运行依赖');continue
        if p in refs:
            plan.add(p,'校验通过的派生资源','项目重建清单与 SHA-256 一致',UE,SAO,expected=refs[p]);continue
        if first=='LocalProof':
            if '交付' in rel.parts or any(t.endswith(('.app','.dSYM','.xcarchive')) or re.fullmatch('visionOS-[0-9]+',t) for t in rel.parts):
                plan.skip(p,'正式交付或签名包与配套符号');continue
            group=proof_type(p,old)
            if not group:plan.skip(p,'未识别的 LocalProof 内容')
        elif any(rel.is_relative_to(d) for d in UE_BUILD):
            if first=='Saved' and rel.parts[1]=='Logs' and p.suffix not in {'.log','.txt','.gz'}:continue
            group=('UE 编译、烘焙与暂存','UE 5.9 构建输出，保留签名配置、原件和用户状态')
        elif rel.as_posix() in {'Native/SpatialInput/'+x for x in ('XRInput.o','libXRInput.a','smoke.o','smoke')}:
            group=('原生输入编译','Native/SpatialInput/verify.sh')
        elif rel.is_relative_to('Saved/QA/GM') and (p.name.startswith('居民入场.') or p.name=='PanelTest.ini'):
            group=('GM 临时复验','Saved/QA/GM 测试文件')
        elif rel.as_posix() in ('ScaleGM/.resident-cache.lock','ScaleGM/actors/.lock'):
            group=('派生锁文件','居民与量体工具')
        elif first in ('Build','Saved') and p.name=='.DS_Store' and len(rel.parts)==2:
            group=('构建目录元数据','Finder 可重建')
        elif '__pycache__' in rel.parts and p.suffix in CACHE:
            group=('Python 与 Numba 缓存','Python / Numba 自动生成')
        if group:plan.add(p,*group,UE,SAO)

XCODE = '项目专用 Xcode 缓存'

def xcode(plan):
    """Only derived indexes for this exact workspace. Keep products, archives and symbols."""
    root=HOME/'Library/Developer/Xcode/DerivedData'
    workspace=UE/'SAO.xcworkspace'
    if not workspace.is_dir() or busy(plan.commands,plan.opened)[0]:return
    for folder in root.glob('SAO-*'):
        info=folder/'info.plist'
        if info.resolve()!=info or not info.is_file():continue
        try:
            meta=plistlib.loads(info.read_bytes())
        except (OSError,plistlib.InvalidFileException,ValueError):
            continue
        if meta.get('WorkspacePath')!=str(workspace):continue
        if any(f.startswith(str(folder)+'/') for f in plan.opened):
            plan.skip(folder,'Xcode 或调试器正在使用')
            continue
        plan.source_checks[info]=signature(info.stat())
        for name in ('Build/Intermediates.noindex','Index.noindex','Logs/Build','TextIndex','CompilationCache.noindex'):
            tree=folder/name
            if tree.resolve()!=tree:continue
            for path in tree.rglob('*'):
                if path.is_file():
                    plan.add(path,XCODE,'Xcode 工作区与 info.plist 匹配',folder)

def scan(day,clean,verbose=False):
    plan=Plan(day)
    sao(plan)
    xcode(plan)
    if GLOBAL and (TOOL/'local_profiles.py').is_file():
        from local_profiles import other_projects
        other_projects(plan)
    print('项目构建和验收产物，截至本机',day,'含当日')
    if verbose:plan.details()
    n=plan.summary()
    print('可清理',len(plan.jobs),'个项目文件，分配大小 %.2f MiB'%(n/1048576))
    if clean and plan.jobs:plan.apply()
    return plan
