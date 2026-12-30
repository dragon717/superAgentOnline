"""macOS local acceptance runs. No arbitrary deletion paths."""
import argparse, datetime, hashlib, os, re, shutil, stat, subprocess, tempfile
from pathlib import Path
import outputs

ROOT = Path.home() / 'Library/Caches/Codex/Acceptance'
LOG = Path(__file__).resolve().parent / '清理记录.tsv'
MARK = '.codex-acceptance'
# A repository launcher must never reap another checkout's runs.
PREFIX = '' if outputs.GLOBAL else 'SAO-' + hashlib.sha256(os.fsencode(outputs.SAO)).hexdigest()[:12] + '-'

def check_root():
    if ROOT.resolve() != ROOT or ROOT.is_symlink():
        raise ValueError('缓存路径包含链接')
    ROOT.mkdir(parents=True, exist_ok=True, mode=0o700)
    if ROOT.stat().st_uid != os.getuid():
        raise ValueError('目录属主异常')

def snapshot(run,cutoff=float("inf")):
    digest = hashlib.sha256()
    total = 0
    device = run.stat().st_dev
    def fail(e):
        raise e
    for base, dirs, files in os.walk(run, onerror=fail):
        dirs.sort()
        for name in sorted(dirs + files):
            path = Path(base) / name
            if path == run / MARK:
                continue
            s = path.lstat()
            if max(s.st_birthtime, s.st_mtime) >= cutoff:
                raise ValueError('含截止日后的文件')
            if (s.st_dev != device or s.st_uid != os.getuid()
                or not (stat.S_ISDIR(s.st_mode) or stat.S_ISREG(s.st_mode))
                or name in outputs.PROTECTED | {'母版'}
                or path.suffix.lower() in outputs.PRIVATE or '.matter.' in name or name=='Local.xcconfig'):
                raise ValueError('受保护或特殊文件 ' + str(path))
            digest.update(repr((str(path),s.st_ino,s.st_size,s.st_mtime_ns,s.st_ctime_ns)).encode())
            total += s.st_blocks * 512
    return digest.hexdigest(), total

def read_run(run):
    if not run.name.startswith(PREFIX) or run.parent != ROOT or run.is_symlink() or not run.is_dir() or os.path.ismount(run):
        raise ValueError('非托管目录')
    marker = run / MARK
    if run.stat().st_uid != os.getuid() or marker.is_symlink() or not marker.is_file() or marker.stat().st_nlink != 1:
        raise ValueError('缺少有效标记')
    prefix = 'codex-v1 ' + run.name + ' '
    state = marker.read_text(encoding='utf-8')
    if not state.startswith(prefix):
        raise ValueError('标记不匹配')
    return prefix, state[len(prefix):]

def idle(run):
    r = subprocess.run(['/usr/sbin/lsof','-nP','-t','+D',str(run)],capture_output=True)
    if r.returncode != 1 or r.stdout or r.stderr:
        raise ValueError('正在使用或无法确认占用')

def main():
    p = argparse.ArgumentParser()
    p.add_argument('action',choices=['new','done','list','clean'],nargs='?',default='list')
    p.add_argument('value',nargs='?')
    p.add_argument('--details', action='store_true', help='列出具体路径与判断依据')
    args = p.parse_args()
    if not outputs.GLOBAL and not (outputs.UE/'Aincrad.uproject').is_file():
        p.error('找不到当前检出的 UE 工程')
    check_root()
    if args.action == 'new':
        if not re.fullmatch(r'[\w-]{1,48}',args.value or ''):
            p.error('请提供项目简称')
        run = Path(tempfile.mkdtemp(prefix=PREFIX+args.value+'-',dir=str(ROOT)))
        (run/MARK).write_text('codex-v1 '+run.name+' active',encoding='utf-8')
        print(run)
        return
    if args.action == 'done':
        run = Path(args.value or '')
        prefix, _ = read_run(run)
        idle(run)
        digest, _ = snapshot(run)
        (run/MARK).write_text(prefix+digest,encoding='utf-8')
        print('已完成',run.name)
        return
    if args.value:
        p.error('清理不接受自定义路径')
    day = datetime.date.today()
    cutoff = datetime.datetime.combine(day + datetime.timedelta(days=1),datetime.time()).timestamp()
    outputs.scan(day, args.action=='clean', args.details)
    print('受管验收批次')
    count = size = skipped = 0
    for run in sorted(ROOT.iterdir()):
        if not run.name.startswith(PREFIX):
            continue
        try:
            _, state = read_run(run)
            if state == 'active':
                raise ValueError('未结束')
            if any(max(st.st_birthtime,st.st_mtime)>=cutoff for st in (run.stat(),(run/MARK).stat())):
                raise ValueError('含截止日后的文件')
            digest, n = snapshot(run,cutoff)
            if digest != state:
                raise ValueError('结束后发生变化')
            idle(run)
            if args.action == 'clean':
                if LOG.is_symlink():raise ValueError('记录文件不可使用链接')
                with LOG.open('a',encoding='utf-8') as log:
                    if read_run(run)[1] != state or snapshot(run)[0] != state:
                        raise ValueError('清理前发生变化')
                    shutil.rmtree(run)
                    print(datetime.datetime.now().isoformat(),run.name,n,sep='\t',file=log)
            count += 1
            size += n
            print(run.name,round(n/1048576,2),'MiB')
        except (ValueError,OSError) as e:
            skipped += 1
            print('保留',run.name,e)
    print('已清理' if args.action=='clean' else '可清理',count,'批，共',round(size/1048576,2),'MiB，保留',skipped,'批')
if __name__ == '__main__':
    main()
