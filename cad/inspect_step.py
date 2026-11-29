import sys, collections
from build123d import import_step, GeomType
for fn in sys.argv[1:]:
    s=import_step(fn)
    bb=s.bounding_box()
    print(f"\n=== {fn}\n solids={len(s.solids())} volume={s.volume:.0f} mm^3")
    print(f" bbox x {bb.min.X:.1f}..{bb.max.X:.1f} ({bb.size.X:.1f})  y {bb.min.Y:.1f}..{bb.max.Y:.1f} ({bb.size.Y:.1f})  z {bb.min.Z:.1f}..{bb.max.Z:.1f} ({bb.size.Z:.1f})")
    cyl=collections.Counter(); planes=collections.Counter()
    for f in s.faces():
        if f.geom_type==GeomType.CYLINDER:
            r=round(f.radius,2); c=f.center(); ax=f.axis_of_rotation.direction
            cyl[(r, tuple(round(v,1) for v in (ax.X,ax.Y,ax.Z)))]+=1
        elif f.geom_type==GeomType.PLANE:
            n=f.normal_at(); planes[tuple(round(v,2) for v in (n.X,n.Y,n.Z))]+=1
    print(" cylindrical faces (radius, axis) x count:")
    for k,v in sorted(cyl.items()): print("   ",k,v)
    print(" plane normals:",dict(planes))
    # cylinder centers for holes
    seen=set()
    for f in s.faces():
        if f.geom_type==GeomType.CYLINDER and f.radius<25:
            c=f.center(); key=(round(f.radius,1),round(c.X,0),round(c.Y,0),round(c.Z,0))
            if key in seen: continue
            seen.add(key)
            bbf=f.bounding_box()
            print(f"   cyl r={f.radius:.2f} center=({c.X:.1f},{c.Y:.1f},{c.Z:.1f}) extent=({bbf.size.X:.1f},{bbf.size.Y:.1f},{bbf.size.Z:.1f})")
