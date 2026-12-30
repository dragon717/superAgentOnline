import os,tempfile,subprocess,shutil,time
from pathlib import Path as P
from hashlib import sha256
from outputs import busy

assert not busy(['zsh -c cat SAO.xcworkspace xcodebuild'],set())[0]
assert busy(['xcodebuild -workspace SAO.xcworkspace -scheme SAO'],set())[0]
assert busy(['zsh Apple/VisionPro/regions.zsh'],set())[0]
with tempfile.TemporaryDirectory() as t:
 h=P(t).resolve();env=dict(os.environ,HOME=str(h),PYTHONDONTWRITEBYTECODE='1')
 for key in list(env):
  if key.startswith('GIT_'):env.pop(key)
 tool=h/'Code/SAO/tools/acceptance';tool.mkdir(parents=True)
 for f in ('outputs.py','acceptance.py','一键清理验收工程.command'):shutil.copy(P(__file__).parent/f,tool)
 root=h/'Code/SAO';ue=root/'Unreal/Aincrad';root.mkdir(parents=True,exist_ok=True)
 def command(argv,must=True):
  r=subprocess.run(argv,cwd=tool,env=env,capture_output=True,text=True)
  assert (r.returncode==0)==must,(argv,r.stderr,r.stdout);return r.stdout.strip()
 def cli(*args,ok=True):return command(['/usr/bin/python3','-B','acceptance.py',*args],ok)
 def put(p,data='x'):
  p.parent.mkdir(parents=True,exist_ok=True);p.write_text(data);return p
 def git(*args):return command(['/usr/bin/git','-C',root,*args])
 git('init','-q')
 put(root/'.gitignore','build/\nUnreal/Aincrad/LocalProof/\nUnreal/Aincrad/Intermediate/\nUnreal/Aincrad/Saved/\nUnreal/Aincrad/Art/People/*.bin\n')
 put(ue/'Aincrad.uproject');put(ue/'Editor/prepare_assets.zsh')
 put(ue/'Editor/DerivedAssets.json','{"tree":{"Art/People/tree.bin":"'+sha256(b'x').hexdigest()+'","Art/People/manual.bin":"'+sha256(b'x').hexdigest()+'"}}')
 put(ue/'Editor/Packages.json','{}');put(ue/'Plugins/AetherForge/Tools/Giants/approved.json','{}')
 report=root/'build/report'
 good=[put(ue/'LocalProof/film/flight.mp4'),put(ue/'LocalProof/trace/welcome.csv'),put(ue/'LocalProof/bin/proof'),put(report/'sao-dec-review.html'),put(report/'verify.ABC123/w.o'),put(ue/'LocalProof/Reel/x.mkv'),put(ue/'LocalProof/Stream/Plants.bin'),put(ue/'Intermediate/Build/foo.o'),put(ue/'Art/People/tree.bin'),put(ue/'LocalProof/Atelier/Field-20261230-123456-1234/Current.mkv'),put(ue/'LocalProof/AF14/训练池/x.png')]
 bad=[put(ue/x) for x in ['LocalProof/data/model.bin','LocalProof/AF14/重建入场/交付/A02-rgba.mov','Saved/SaveGames/FirstFloor.v6','Saved/Config/ini','Intermediate/x.blend','Intermediate/y.p12','LocalProof/AF14/visionOS-111/Aincrad.app/Aincrad','LocalProof/DerivedAssets/Previous/bad/Art/People/x.bin','LocalProof/Reel/held.mkv','LocalProof/Reel/future.mkv','Intermediate/track.o']]
 bad.append(put(ue/'Art/People/manual.bin','hand edit'))
 bad.append(put(report/'user.html'))
 bad.append(put(ue/'LocalProof/film/user.mp4'))
 bad.append(put(report/'floor-one/only.png'))
 bad.append(put(h/'original.png'))
 target=ue/'LocalProof/Reel/symlink.png';target.symlink_to(bad[-1]);bad.append(target)
 os.utime(ue/'LocalProof/Reel/future.mkv',(time.time()+172800,)*2)
 git('add','-f','Unreal/Aincrad/Intermediate/track.o')
 runs=[P(cli('new',k)) for k in ['完成','活跃','变动','占用','保护','链接']]
 for r in runs:put(r/'a.mov')
 for i in [0,2,3]:cli('done',runs[i])
 put(runs[2]/'a.mov','edited')
 put(runs[4]/'source.blend')
 (runs[5]/'external').symlink_to(h/'original.png')
 for v in (runs[4],runs[5],h,'/'):cli('done',v,ok=False)
 cli('clean',h,ok=False)
 with (ue/'LocalProof/Reel/held.mkv').open() as a, (runs[3]/'a.mov').open() as b:
  foreign=put(runs[0].parent/'Other-live'/'.codex-acceptance','codex-v1 Other-live active')
  bad.append(foreign)
  print(cli('list'))
  assert all(p.exists() for p in good+bad+runs)
  print(command(['./一键清理验收工程.command']))
  print('unexpected deletions', [p for p in bad+runs[1:] if not p.exists()])
  assert all(p.exists() for p in bad+runs[1:])
  assert all(not p.exists() for p in good+[runs[0]]),[p for p in good+[runs[0]] if p.exists()]
 print(cli('clean').splitlines()[-1])
 assert not runs[3].exists() and not (ue/'LocalProof/Reel/held.mkv').exists()
 assert '可清理 0 个项目文件' in cli('list')
 print('PASS safe cleanup, active and tagged states, protected paths, future timestamps, digest mismatch, preview and repeat.')
