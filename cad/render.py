"""Quick shaded renders of STEP/build123d shapes to PNG (matplotlib, no GPU)."""
import sys, numpy as np
import matplotlib; matplotlib.use("Agg")
import matplotlib.pyplot as plt
from mpl_toolkits.mplot3d.art3d import Poly3DCollection
from build123d import import_step

def tris(shape, tol=0.2):
    v, t = shape.tessellate(tol, 0.3)
    V = np.array([[p.X, p.Y, p.Z] for p in v]); return V[np.array(t)]

def render(shapes, out, views=((25,-60),(25,-120),(-20,-60),(80,-90)), colors=None, title=None):
    fig = plt.figure(figsize=(5.6*len(views), 5.0))
    light = np.array([0.4, -0.6, 0.7]); light /= np.linalg.norm(light)
    all_pts = np.concatenate([tris(s).reshape(-1,3) for s in shapes])
    lo, hi = all_pts.min(0), all_pts.max(0); c = (lo+hi)/2; r = (hi-lo).max()/2*0.78
    for i,(el,az) in enumerate(views):
        ax = fig.add_subplot(1, len(views), i+1, projection="3d")
        for k,s in enumerate(shapes):
            T = tris(s); n = np.cross(T[:,1]-T[:,0], T[:,2]-T[:,0])
            n /= (np.linalg.norm(n,axis=1,keepdims=True)+1e-9)
            shade = 0.35+0.65*np.clip(np.abs(n@light),0,1)
            base = np.array(colors[k] if colors else (0.55,0.6,0.7))
            fc = np.clip(shade[:,None]*base[None,:],0,1)
            pc = Poly3DCollection(T, facecolors=fc, edgecolors="none", linewidths=0); ax.add_collection3d(pc)
        ax.set_xlim(c[0]-r,c[0]+r); ax.set_ylim(c[1]-r,c[1]+r); ax.set_zlim(c[2]-r,c[2]+r)
        ax.view_init(el, az); ax.set_box_aspect((1,1,1)); ax.axis("off")
    if title: fig.suptitle(title)
    plt.tight_layout(); plt.savefig(out, dpi=110); plt.close(fig)

if __name__ == "__main__":
    out = sys.argv[1]; files = sys.argv[2:]
    render([import_step(f) for f in files], out, colors=[(0.55,0.6,0.7),(0.85,0.55,0.3)][:len(files)])
