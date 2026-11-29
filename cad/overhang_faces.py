import sys, numpy as np
from build123d import import_step, GeomType
s = import_step(sys.argv[1]); up = np.array([float(v) for v in sys.argv[2].split(",")]); up /= np.linalg.norm(up)
rows=[]
for f in s.faces():
    v,t=f.tessellate(0.15,0.2); 
    if not t: continue
    V=np.array([[p.X,p.Y,p.Z] for p in v]); T=V[np.array(t)]
    n=np.cross(T[:,1]-T[:,0],T[:,2]-T[:,0]); a=np.linalg.norm(n,axis=1)/2; n/= (np.linalg.norm(n,axis=1,keepdims=True)+1e-12)
    d=n@up; over=d<-np.sin(np.radians(50.5)); A=a[over].sum()
    if A>1.0:
        bb=f.bounding_box(); rows.append((A,f.geom_type.name,bb))
rows.sort(key=lambda r:-r[0])
for A,g,bb in rows[:14]:
    print(f"  {A:6.0f} mm²  {g:8s} x[{bb.min.X:6.1f},{bb.max.X:6.1f}] y[{bb.min.Y:5.1f},{bb.max.Y:5.1f}] z[{bb.min.Z:6.1f},{bb.max.Z:6.1f}]")
