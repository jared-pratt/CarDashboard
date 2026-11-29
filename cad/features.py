from build123d import import_step, GeomType
for fn in ["Part Studio 1 - Part 1.step","Part Studio 2 - Part 1.step"]:
    s=import_step(fn); print("\n===",fn, "faces",len(s.faces()))
    for f in s.faces():
        n=f.normal_at() if f.geom_type==GeomType.PLANE else None
        inner=f.inner_wires()
        bb=f.bounding_box()
        if f.geom_type==GeomType.PLANE:
            print(f" PLANE n=({n.X:+.2f},{n.Y:+.2f},{n.Z:+.2f}) area={f.area:7.0f} bbox x[{bb.min.X:6.1f},{bb.max.X:6.1f}] y[{bb.min.Y:5.1f},{bb.max.Y:5.1f}] z[{bb.min.Z:6.1f},{bb.max.Z:6.1f}] holes={len(inner)}")
            for w in inner:
                wb=w.bounding_box(); print(f"     hole x[{wb.min.X:.1f},{wb.max.X:.1f}] y[{wb.min.Y:.1f},{wb.max.Y:.1f}] z[{wb.min.Z:.1f},{wb.max.Z:.1f}]")
        elif f.geom_type not in (GeomType.CYLINDER,):
            print(f" {f.geom_type.name} area={f.area:7.0f} bbox x[{bb.min.X:6.1f},{bb.max.X:6.1f}] y[{bb.min.Y:5.1f},{bb.max.Y:5.1f}] z[{bb.min.Z:6.1f},{bb.max.Z:6.1f}]")
