import os,sys,subprocess,numpy as np,struct,time
# carpeta del editor en Python, para comparar resultados: se puede pasar con EDITOR_PYTHON
sys.path.insert(0, os.environ.get('EDITOR_PYTHON', os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'OLProduccionesEditor')))
import model as M, engine as E
sr=44100;rng=np.random.default_rng(7)
def cpp(carpeta,master):
    args=["/tmp/bc/mezclar",carpeta,"/tmp/mx.bin","/tmp/pyproj3"]+(["m"] if master else [])
    t=time.time();r=subprocess.run(args,capture_output=True,text=True);dt=time.time()-t
    b=open("/tmp/mx.bin","rb").read();return np.frombuffer(b[12:],np.float32).reshape(-1,2),dt,r.stdout.strip()
def mk(fx=None,eq=(0,0,0),duck=False,n=sr*12,env=False):
    pr=M.Proyecto(sr)
    for i in range(3):
        pr.pistas.append(M.Pista("P%d"%i)); t=np.arange(n)/sr
        s=(0.35*np.sin(2*np.pi*(150+200*i)*t)*(0.5+0.5*np.sin(2*np.pi*0.7*t))+0.05*rng.standard_normal(n)).astype(np.float32)
        pr.añadir_clip(i,np.stack([s,s*0.8],1),sr*i,"c")
    pr.pistas[0].fx=fx; pr.pistas[1].eq=eq; pr.pistas[0].vol=3.0
    if duck: pr.duck.update(on=True,voz=0,musica=None,red=-12.0,umbral=-40.0)
    return pr
def prueba(nombre,pr,master):
    pr.guardar("/tmp/pyproj3"); R=pr.mezcla(master=master); X,dt,_=cpp("/tmp/pyproj3",master)
    d=float(np.abs(R-X).max()); print("%-34s dif max %.2e  (pico %.3f)  C++ %.2fs"%(nombre,d,float(np.abs(R).max()),dt)); return d
res=[]
res.append(prueba("sin efectos, sin maestro",mk(),False))
res.append(prueba("EQ de pista (+4,-3,+5 dB)",mk(eq=(4.0,-3.0,5.0)),False))
res.append(prueba("preajuste Voz de radio",mk(fx="Voz de radio"),False))
res.append(prueba("preajuste Música de radio",mk(fx="Música de radio"),False))
res.append(prueba("autoduck",mk(duck=True),False))
res.append(prueba("limitador maestro -1 dB",mk(),True))
res.append(prueba("todo junto",mk(fx="Voz fuerte (más compresión)",eq=(2.0,1.0,-2.0),duck=True),True))
print("MAX",max(res))
