"""Decode one reference with Pillow and pass RGB bytes to the C++ feature extractor."""
import argparse
import subprocess
import tempfile
from pathlib import Path
from PIL import Image

p=argparse.ArgumentParser(description=__doc__)
p.add_argument("bench",type=Path)
p.add_argument("reference",type=Path)
p.add_argument("destination",type=Path)
p.add_argument("--size",type=int,default=4096)
p.add_argument("--kind",choices=("character","monster"),required=True)
args=p.parse_args()
with tempfile.TemporaryDirectory(prefix="af-ppm-") as directory:
    path=Path(directory)/"ref.ppm"
    with Image.open(args.reference) as im:
        if min(im.size)<20 or max(im.size)>16384:
            raise SystemExit("Input must be 20 to 16384 pixels on each side")
        path.write_bytes(("P6\n%d %d\n255\n"%im.size).encode("ascii")+im.convert("RGB").tobytes())
    subprocess.run([str(args.bench.resolve()),"--kind",args.kind,"--mode","texture","--ref",str(path),
                    "--out",str(args.destination),"--size",str(args.size)],check=True)
