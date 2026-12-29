"""UnrealEditor-Cmd PythonScript on a content-only audit copy. Never save or reimport."""
import json
from pathlib import Path
import unreal

base=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
def prop(obj,key):
    value=obj.get_editor_property(key)
    if isinstance(value,unreal.Object):return value.get_path_name()
    if value is None or isinstance(value,(int,float,str,bool)):return value
    if key=='concurrency_set':return sorted(x.get_path_name() for x in value)
    return str(value)
data={}
for file in sorted((base/'Content/Runtime/Audio').glob('*.uasset')):
    obj=unreal.load_asset('/Game/Runtime/Audio/'+file.stem)
    assert isinstance(obj,unreal.SoundWave),file.stem
    fields=['attenuation_settings','concurrency_set','override_concurrency','looping',
            'sound_class_object','sound_submix_object','virtualization_mode','priority','loading_behavior']
    row={}
    for name in fields:
        try:row[name]=prop(obj,name)
        except Exception as error:row[name]='UNREADABLE '+str(error)
    data[file.stem]=row
(base/'waves.json').write_text(json.dumps(data,indent=2,ensure_ascii=False)+'\n',encoding='utf8')
unreal.log('SAO_WAVES_READ '+str(len(data)))
