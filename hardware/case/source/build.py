import pickle, sys, time, numpy as np
from case import *
import engine

def parts(th):
    out={}
    for nm,b in (('front',front_shell(th)),('back',back_shell(th))):
        for c in ['body','white','accent','glitter']:
            names=[c,'lamp'] if c=='white' else [c]
            tr=b.mesh(names)
            if len(tr): out[(nm,c)]=tr
        out[(nm,'built')]=b
        if nm=='front': out['lamps']=b.mesh(['lamp'])
    for i,(x,y) in enumerate(BUTTONS):
        col=th.cap_colours()[i]
        out[('cap%d'%i,col)]=button_cap(th,col).mesh(col)+np.array([x,y,0])
    out[('slider','accent')]=slider().mesh('accent')
    return out

if __name__=='__main__':
    for th in THEMES:
        if len(sys.argv)>1 and th.key[0] not in sys.argv[1:]: continue
        t=time.time(); P=parts(th)
        issues={}
        for k,v in P.items():
            if isinstance(k,tuple) and k[1]!='built':
                w=engine.watertight(v)
                if w!=(0,0): issues[k]=w
        pickle.dump(P,open(f'{th.key}.pkl','wb'))
        print(th.key,round(time.time()-t,1),'s  mesh issues:',issues)
