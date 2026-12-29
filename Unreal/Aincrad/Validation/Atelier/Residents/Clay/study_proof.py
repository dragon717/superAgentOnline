"""Native, offscreen camera shared by the AF cloth validation tools."""
from pathlib import Path
import subprocess
HERE=Path(__file__).resolve().parent

def renderer(root):
    native=root/'Native'
    studio=native/'Build/Studio'
    # Compile inside this batch to keep other runs and imported assets intact.
    deps=[HERE/n for n in ('Camera.cpp','Clay.metal','build.zsh')]
    deps+=[HERE.parents[1]/'Forms'/n for n in ('Proof.metal','Render.mm','Render.h')]
    if not (studio/'Camera').exists() or any(p.stat().st_mtime>(studio/'Camera').stat().st_mtime for p in deps):
        subprocess.run(['zsh',HERE/'build.zsh',native],check=True)
    return studio

def camera(studio,source,shots,name):
    table=shots[0][0].parent/(name+'.txt')
    table.write_text(''.join(' '.join(map(str,shot))+'\n' for shot in shots))
    subprocess.run([studio/'Camera',source,table],cwd=studio,check=True)
