import sys
from build123d import import_step, Plane, Location, Axis, Vector
s=import_step("Part Studio 1 - Part 1.step")
def section(y):
    pl=Plane(origin=(0,y,0),z_dir=(0,1,0))
    sec=s.intersect(pl.to_local_coords(s) if False else None) if False else None
for y in [0.3,1.0,2.0,3.0,4.0,6.0,10.0,25.0,45.0]:
    pl=Plane(origin=(0,y,0),z_dir=(0,1,0))
    f=s.faces() 
    try:
        cut=s & pl.offset(0).location * __import__("build123d").Box(400,0.01,400)
    except Exception as e:
        cut=None
    from build123d import Box, Pos
    slab=Pos(0,y,0)*Box(400,0.02,400)
    sec=s & slab
    area=sum(ff.area for ff in sec.faces() if abs(ff.normal_at().Y)>0.9)/2
    # inner loops = holes
    holes=[]
    for ff in sec.faces():
        if abs(ff.normal_at().Y)<0.9 or ff.normal_at().Y<0: continue
        for w in ff.inner_wires():
            bb=w.bounding_box(); holes.append((round(bb.center().X,1),round(bb.center().Z,1),round(bb.size.X,2),round(bb.size.Z,2)))
        ob=ff.outer_wire().bounding_box()
        print(f"y={y:5.1f}: solid area {area:7.0f} mm2  outer x[{ob.min.X:.1f},{ob.max.X:.1f}] z[{ob.min.Z:.1f},{ob.max.Z:.1f}]  holes {holes}")
