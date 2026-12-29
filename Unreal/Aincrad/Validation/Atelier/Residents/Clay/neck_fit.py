"""Write a deformed AF mesh for the native studio proof."""
from atelier import gl

def mesh_writer(code,path,parts):
    gl.OUT=path.parent
    doc=gl.Doc(code)
    mat=doc.mat('Porcelain grey',.79)
    for name,a,t in parts:
        attrs={key:doc.acc(value,'VEC'+str(value.shape[1]),bounds=key=='POSITION')
               for key,value in a.items()}
        p=dict(attributes=attrs,indices=doc.acc(t,'SCALAR',34963),material=mat)
        idx=doc.add('meshes',dict(name=name,primitives=[p]))
        doc.node(name,mesh=idx)
    doc.save(path.stem)
