"""Read the plugin's numeric controls. There is no second set of UI limits."""
import json,re
from pathlib import Path
file=Path(__file__).resolve().parents[2]/'CoreLib/include/af/CharacterControls.def'
def controls():
    for line in file.read_text(encoding='utf-8').splitlines():
        if not line.startswith('AF_CONTROL('):continue
        key,rest=line[11:-1].split(',',1)
        token,values=rest.split(',',1)
        if not re.fullmatch(r'(body\.)?[a-zA-Z][a-zA-Z0-9]*',token):raise ValueError(token)
        yield json.loads('['+key+','+values+']')
FIELDS=list(controls())
DEFAULTS={k:v for k,name,lo,hi,step,v,unit,section in FIELDS}
GEOMETRY={k:(lo,hi) for k,name,lo,hi,step,v,unit,section in FIELDS if section!='motion' and k!='mood'}
MOTION={k:(lo,hi) for k,name,lo,hi,step,v,unit,section in FIELDS if section=='motion'}
assert len(DEFAULTS)==len(FIELDS) and len(GEOMETRY)>5
