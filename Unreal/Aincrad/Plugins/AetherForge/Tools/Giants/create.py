from sanctuary import *
from chisel import chisel
from finish import finish
if __name__=='__main__':
    for id in sys.argv[1:] or ['A','B']:
        t=time.time();m=Sculpture(id)
        body(m,1.)
        if id=='A':
            pilgrim_head(m,1.)
            pilgrim_shell(m)
            ruins(m)
        else:
            warden_head(m,1.)
            warden_shell(m)
        refinement(m)
        chisel(m)
        finish(m)
        m.save()
        print('t',round(time.time()-t,2),'s',flush=True)
