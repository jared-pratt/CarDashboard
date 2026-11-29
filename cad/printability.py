"""Overhang analysis: area that faces downward steeper than 45° (needs support) per orientation."""
import sys, numpy as np
from build123d import import_step
def analyse(shape, up, tol=0.15, limit_deg=45.0):
    v, t = shape.tessellate(tol, 0.2)
    V = np.array([[p.X, p.Y, p.Z] for p in v]); T = V[np.array(t)]
    up = np.array(up, float); up /= np.linalg.norm(up)
    n = np.cross(T[:,1]-T[:,0], T[:,2]-T[:,0]); area = np.linalg.norm(n, axis=1) / 2
    n /= (np.linalg.norm(n, axis=1, keepdims=True) + 1e-12)
    h = T @ up; hmin = h.min()
    on_bed = (np.abs(h - hmin).max(axis=1) < 0.3)
    down = n @ up
    over = (down < -np.sin(np.radians(limit_deg))) & ~on_bed               # overhang angle from vertical > limit
    bed_area = area[on_bed & (down < -0.99)].sum()
    return area[over].sum(), bed_area, (h.max() - hmin)
if __name__ == "__main__":
    s = import_step(sys.argv[1])
    n = np.array([0, 0.7604, 0.6494])
    for name, up in [("front face down", (0, 1, 0)), ("back (sloped rim) down", tuple(-n)),
                     ("bottom down (upright)", (0, 0, 1)), ("top down", (0, 0, -1))]:
        a, bed, hgt = analyse(s, up)
        print(f"  {name:24s} overhang needing support: {a:7.0f} mm²   on bed: {bed:6.0f} mm²   height {hgt:5.1f} mm")
