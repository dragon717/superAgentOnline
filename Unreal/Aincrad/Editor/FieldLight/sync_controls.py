"""Update or check only the generated limits in the reviewer's world-light.js."""
import argparse, json, subprocess, tempfile
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('web',type=Path)
p.add_argument('--check',action='store_true')
args=p.parse_args()
with tempfile.TemporaryDirectory() as d:
    binary=Path(d)/'first-floor-controls'
    subprocess.run(['clang++','-std=c++17',str(Path(__file__).with_name('params.cpp')),'-o',str(binary)],check=True)
    schema=subprocess.check_output([binary],text=True).strip()
if len(json.loads(schema))!=9:raise RuntimeError('Review layout when changing the control count.')
old=args.web.read_text(encoding='utf-8')
marker='  const ranges='
start=old.index(marker)+len(marker)
end=old.index(';',start)
result=old[:start]+schema+old[end:]
if args.check and old!=result:raise RuntimeError('Run sync_controls.py without --check')
if old!=result:args.web.write_text(result,encoding='utf-8')
print('FieldLight',schema)
