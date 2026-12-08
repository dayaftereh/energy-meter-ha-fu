import FreeCAD as A, Part, Mesh, pathlib, json
from FreeCAD import Vector as V
out=pathlib.Path(__file__).resolve().parents[1]
stem="Energy_Meter_HA_FU_DIN_Adapter_V2"
d=A.newDocument("DINAdapterV2")
p=d.addObject("Spreadsheet::Sheet","Parameters");p.Label="01 Parameter (mm)"
params=[("PlateWidth",80),("PlateHeight",60),("PlateThickness",4),("BossHeight",7),("CornerRadius",5.5),("HolePitchX",69),("HolePitchY",49),("InsertBore",4.0),("InsertDepth",5.8),("ClipPitch",42),("ClipHole",3.4),("CountersinkDiameter",6.4),("CountersinkDepth",1.5),("RailWidth",11)]
for i,(k,v) in enumerate(params,1):
 p.set("A"+str(i),k);p.set("B"+str(i),str(v)+" mm");p.setAlias("B"+str(i),k)
p.setColumnWidth("A",190);p.setColumnWidth("B",100)
P="Parameters."
def box(n,x,y,z,l,w,h):
 o=d.addObject("Part::Box",n)
 for prop,val in zip(("Length","Width","Height","Placement.Base.x","Placement.Base.y","Placement.Base.z"),(l,w,h,x,y,z)):o.setExpression(prop,val)
 return o
def cyl(n,r,h,x,y,z):
 o=d.addObject("Part::Cylinder",n)
 for prop,val in zip(("Radius","Height","Placement.Base.x","Placement.Base.y","Placement.Base.z"),(r,h,x,y,z)):o.setExpression(prop,val)
 return o
# Rounded rectangle using two overlapping boxes and four corner cylinders.
W=P+"PlateWidth";H=P+"PlateHeight";R=P+"CornerRadius";T=P+"PlateThickness";B=P+"BossHeight";L=P+"RailWidth"
adds=[box("BaseCoreX","-"+W+"/2+"+R,"-"+H+"/2","0 mm",W+"-2*"+R,H,T),box("BaseCoreY","-"+W+"/2","-"+H+"/2+"+R,"0 mm",W,H+"-2*"+R,T)]
cuts=[]
for i,(sx,sy) in enumerate([(-1,1),(1,1),(-1,-1),(1,-1)],1):
 x=("-( " if sx<0 else "(")+W+"/2-"+R+")"
 y=("-( " if sy<0 else "(")+H+"/2-"+R+")"
 adds.append(cyl("BaseCorner"+str(i),R,T,x,y,"0 mm"))
 # Full-width raised supports at top and bottom, rounded outer corners aligned to base.
 adds.append(cyl("RailCorner"+str(i),R,B,x,y,T))
 hx=("-" if sx<0 else "")+P+"HolePitchX/2";hy=("-" if sy<0 else "")+P+"HolePitchY/2"
 cuts.append(cyl("Insert"+str(i),P+"InsertBore/2",P+"InsertDepth",hx,hy,T+"+"+B+"-"+P+"InsertDepth"))
for i,s in enumerate(["-",""],1):
 # Each rail spans the board width, with rounded ends matching base outline.
 y="-"+H+"/2" if i==1 else H+"/2-"+L
 adds.append(box("RailCore"+str(i),"-"+W+"/2+"+R,y,T,W+"-2*"+R,L,B))
 # side extensions below/above the corner radius; straight inner rail edge
 for j,side in enumerate(["-",""],1):
  x="-"+W+"/2" if j==1 else W+"/2-"+R
  yy="-"+H+"/2+"+R if i==1 else H+"/2-"+L
  adds.append(box("RailSide%d%d"%(i,j),x,yy,T,R,L+"-"+R,B))
 x=s+P+"ClipPitch/2"
 cuts.append(cyl("ClipThrough"+str(i),P+"ClipHole/2",T,x,"0 mm","0 mm"))
 o=d.addObject("Part::Cone","Countersink"+str(i))
 for prop,val in [("Radius1",P+"ClipHole/2"),("Radius2",P+"CountersinkDiameter/2"),("Height",P+"CountersinkDepth"),("Placement.Base.x",x),("Placement.Base.z",T+"-"+P+"CountersinkDepth")]:o.setExpression(prop,val)
 cuts.append(o)
f=d.addObject("Part::MultiFuse","Positive");f.Shapes=adds
g=d.addObject("Part::MultiFuse","Tools");g.Shapes=cuts
final=d.addObject("Part::Cut","Adapter");final.Label="02 FERTIGTEIL - DIN Adapter V2";final.Base=f;final.Tool=g;final.Refine=True
d.recompute()
assert final.Shape.isValid() and len(final.Shape.Solids)==1
# Reference geometry, excluded from print: clip long axis Y, rail axis X.
for i,x in enumerate([-21,21],1):
 o=d.addObject("Part::Feature","ClipReference"+str(i));o.Label="Clip %d - Referenz hochkant (nicht drucken)"%i
 o.Shape=Part.makeBox(19.3,43,10,V(x-19.3/2,-43/2,-10))
o=d.addObject("Part::Feature","PCBReference");o.Label="PCB 80x60 - RJ45 +Y / Modbus -Y (Referenz)"
o.Shape=Part.makeBox(80,60,1.6,V(-40,-30,11))
for o in d.Objects:
 if o.ViewObject:o.ViewObject.Visibility=(o==final)
d.recompute()
d.saveAs(str(out/(stem+".FCStd")))
Part.export([final],str(out/(stem+".step")));Mesh.export([final],str(out/(stem+".stl")))
b=final.Shape.BoundBox
report={"valid":final.Shape.isValid(),"solids":len(final.Shape.Solids),"bounds_mm":[b.XLength,b.YLength,b.ZLength],"volume_mm3":final.Shape.Volume,"mesh_closed":Mesh.Mesh(str(out/(stem+".stl"))).isSolid(),"rail_axis":"X","clip_long_axis":"Y","RJ45":"+Y","Modbus":"-Y"}
assert report["mesh_closed"]
(out/"_intern"/(stem+"_QA.json")).write_text(json.dumps(report,indent=2))
print(json.dumps(report))
