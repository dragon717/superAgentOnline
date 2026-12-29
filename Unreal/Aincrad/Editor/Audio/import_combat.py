"""Import the curated combat WAVs in an isolated project with the same Art and Content layout."""
from pathlib import Path
import unreal as ue

base=Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
tools=ue.AssetToolsHelpers.get_asset_tools()
ed=ue.EditorAssetLibrary
target='/Game/Runtime/Audio'
folder='/Game/Runtime/Acoustics'
name='CombatNear'
atten=ed.load_asset(folder+'/'+name) if ed.does_asset_exist(folder+'/'+name) else tools.create_asset(
    name,folder,ue.SoundAttenuation,ue.SoundAttenuationFactory())
assert atten
settings=atten.get_editor_property('attenuation')
for k,v in [('attenuate',True),('spatialize',True),('attenuation_shape_extents',ue.Vector(150,0,0)),
            ('falloff_distance',2500.),('non_spatialized_radius_start',35.),('non_spatialized_radius_end',125.),
            ('enable_reverb_send',False),('enable_occlusion',False)]:
    settings.set_editor_property(k,v)
atten.set_editor_property('attenuation',settings)
assert ed.save_loaded_asset(atten,False)
tasks=[]
for wav in sorted((base/'Art/Audio').glob('*.wav')):
    if not wav.stem.startswith(('guard_iron_', 'blade_bind_', 'armor_thump_', 'strike_body_', 'boar_','grip_draw','gear_tap')):continue
    task=ue.AssetImportTask()
    for k,v in dict(filename=str(wav),destination_path=target,automated=True,replace_existing=True,save=False).items():
        task.set_editor_property(k,v)
    tasks.append(task)
assert len(tasks)==18
tools.import_asset_tasks(tasks)
for task in tasks:
    path=task.get_editor_property('imported_object_paths')[0]
    wave=ed.load_asset(path)
    assert isinstance(wave,ue.SoundWave)
    if wave.get_name() not in ('grip_draw','gear_tap'):
        wave.set_editor_property('attenuation_settings',atten)
    assert ed.save_loaded_asset(wave,False)
ue.log('SAO_FOLEY_IMPORTED '+str(len(tasks)))
