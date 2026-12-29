"""Recorded variants shared with the UE cue table. Keep logical names stable in film event CSVs."""
import re
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]
def families(source=ROOT/'Source/Aincrad'):
    text=(source/'Play/FieldSound.h').read_text(encoding='utf-8')
    table={name.lower():re.findall(r'"(\w+)"',clips)
           for name,clips in re.findall(r'\{Sound::(\w+),\s*\{([^}]+)\}\}',text)}
    assert all(table.values()) and len(table)==9
    return table

TAKES=families()
def clip(key,count=0):
    options=TAKES.get(key)
    return options[count%len(options)] if options else key

def silent(key,identity):
    return (key=='miss' and identity==0) or (key=='edge' and identity==104)
