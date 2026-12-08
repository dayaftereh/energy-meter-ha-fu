import FreeCAD as A, Part, Mesh, pathlib, json
from FreeCAD import Vector as V
out=pathlib.Path(__file__).resolve().parents[1]
stem="Energy_Meter_HA_FU_DIN_Adapter_V1"
d=A.newDocument("DINAdapter")
p=d.addObject("Spreadsheet::Sheet","Parameters");p.Label="01 Parameter (mm)"
params=[("PlateWidth",80),("PlateHeight",60),("PlateThickness",4),("BossHeight",7),("BossDiameter",9),("HolePitchX",69),("HolePitchY",49),("InsertBore",4.0),("InsertDepth",5.8),("ClipPitch",42),("ClipHole",3.4),("CountersinkDiameter",6.4),("CountersinkDepth",1.5)]
for i,(k,v) in enumerate(params,1):
 p.set("A"+str(i),k);p.set("B"+str(i),str(v)+" mm");p.setAlias("B"+str(i),k)
p.setColumnWidth("A",190);p.setColumnWidth("B",100)
def expr(o,prop,s):o.setExpression(prop,s)
def box(n,x,y,z,l,w,h):
 o=d.addObject("Part::Box",n)
 for prop,val in zip(("Length","Width","Height","Placement.Base.x","Placement.Base.y","Placement.Base.z"),(l,w,h,x,y,z)):
  if isinstance(val,str):expr(o,prop,val)
  else:setattr(o,prop,val) if "." not in prop else None
 return o
def cyl(n,r,h,x,y,z):
 o=d.addObject("Part::Cylinder",n)
 for prop,val in zip(("Radius","Height","Placement.Base.x","Placement.Base.y","Placement.Base.z"),(r,h,x,y,z)):expr(o,prop,val)
 return o
P="Parameters."
base=box("Base","-"+P+"PlateWidth/2","-"+P+"PlateHeight/2","0 mm",P+"PlateWidth",P+"PlateHeight",P+"PlateThickness")
adds=[base];cuts=[]
for i,(sx,sy) in enumerate([(-1,1),(1,1),(-1,-1),(1,-1)],1):
 x=("-" if sx<0 else "")+P+"HolePitchX/2";y=("-" if sy<0 else "")+P+"HolePitchY/2"
 adds.append(cyl("Boss"+str(i),P+"BossDiameter/2",P+"BossHeight",x,y,P+"PlateThickness"))
 cuts.append(cyl("Insert"+str(i),P+"InsertBore/2",P+"InsertDepth",x,y,P+"PlateThickness+"+P+"BossHeight-"+P+"InsertDepth"))
for i,s in enumerate(["-",""],1):
 x=s+P+"ClipPitch/2"
 cuts.append(cyl("ClipThrough"+str(i),P+"ClipHole/2",P+"PlateThickness",x,"0 mm","0 mm"))
 o=d.addObject("Part::Cone","Countersink"+str(i))
 for prop,val in [("Radius1",P+"ClipHole/2"),("Radius2",P+"CountersinkDiameter/2"),("Height",P+"CountersinkDepth"),("Placement.Base.x",x),("Placement.Base.z",P+"PlateThickness-"+P+"CountersinkDepth")]:expr(o,prop,val)
 cuts.append(o)
f=d.addObject("Part::MultiFuse","Positive");f.Shapes=adds
g=d.addObject("Part::MultiFuse","Tools");g.Shapes=cuts
final=d.addObject("Part::Cut","Adapter");final.Label="02 FERTIGTEIL - DIN Adapter";final.Base=f;final.Tool=g;final.Refine=True
d.recompute()
assert final.Shape.isValid() and len(final.Shape.Solids)==1
for o in adds+cuts+[f,g]:
 if o.ViewObject:o.ViewObject.Visibility=False
if final.ViewObject:final.ViewObject.Visibility=True
d.recompute()
d.saveAs(str(out/(stem+".FCStd")))
Part.export([final],str(out/(stem+".step")));Mesh.export([final],str(out/(stem+".stl")))
b=final.Shape.BoundBox
report={"valid":final.Shape.isValid(),"solids":len(final.Shape.Solids),"bounds_mm":[b.XLength,b.YLength,b.ZLength],"volume_mm3":final.Shape.Volume,"mesh_closed":Mesh.Mesh(str(out/(stem+".stl"))).isSolid()}
assert report["mesh_closed"]
(out/"_intern"/(stem+"_QA.json")).write_text(json.dumps(report,indent=2))
print(json.dumps(report))
