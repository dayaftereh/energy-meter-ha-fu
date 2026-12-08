import FreeCAD as A, Part, Mesh, pathlib, json
from FreeCAD import Vector as V
out=pathlib.Path(__file__).resolve().parents[1]
stem="Energy_Meter_HA_FU_DIN_Adapter_V3"
d=A.newDocument("DINAdapterV3")
p=d.addObject("Spreadsheet::Sheet","Parameters");p.Label="01 Parameter (mm)"
params=[("PlateWidth",80),("PlateHeight",60),("PlateThickness",4),("BossHeight",7),("CornerRadius",5.5),("HolePitchX",69),("HolePitchY",49),("InsertBore",4.0),("InsertDepth",5.8),("ClipPitch",42),("ClipHole",3.4),("CountersinkDiameter",6.4),("CountersinkDepth",1.5),("ClipLength",42.9),("ClipWidth",19.3),("ClipHeight",10),("ClipOverhang",5),("ClipScrewPitch",12.5),("ClipHoleOffset",0),("BossRadius",5.5)]
for i,(k,v) in enumerate(params,1):
 p.set("A"+str(i),k);p.set("B"+str(i),str(v)+" mm");p.setAlias("B"+str(i),k)
p.setColumnWidth("A",200);p.setColumnWidth("B",100)
P="Parameters."
def box(n,x,y,z,l,w,h):
 o=d.addObject("Part::Box",n)
 for prop,val in zip(("Length","Width","Height","Placement.Base.x","Placement.Base.y","Placement.Base.z"),(l,w,h,x,y,z)):o.setExpression(prop,val)
 return o
def cyl(n,r,h,x,y,z):
 o=d.addObject("Part::Cylinder",n)
 for prop,val in zip(("Radius","Height","Placement.Base.x","Placement.Base.y","Placement.Base.z"),(r,h,x,y,z)):o.setExpression(prop,val)
 return o
W=P+"PlateWidth";H=P+"PlateHeight";R=P+"CornerRadius";T=P+"PlateThickness";B=P+"BossHeight"
adds=[box("BaseCoreX","-"+W+"/2+"+R,"-"+H+"/2","0 mm",W+"-2*"+R,H,T),box("BaseCoreY","-"+W+"/2","-"+H+"/2+"+R,"0 mm",W,H+"-2*"+R,T)]
cuts=[]
for i,(sx,sy) in enumerate([(-1,1),(1,1),(-1,-1),(1,-1)],1):
 x=("-( " if sx<0 else "(")+W+"/2-"+R+")"
 y=("-( " if sy<0 else "(")+H+"/2-"+R+")"
 adds.append(cyl("BaseCorner"+str(i),R,T,x,y,"0 mm"))
 hx=("-" if sx<0 else "")+P+"HolePitchX/2";hy=("-" if sy<0 else "")+P+"HolePitchY/2"
 adds.append(cyl("RuthexBoss"+str(i),P+"BossRadius",B,hx,hy,T))
 cuts.append(cyl("Insert"+str(i),P+"InsertBore/2",P+"InsertDepth",hx,hy,T+"+"+B+"-"+P+"InsertDepth"))
# clip lower end beyond bottom edge by 5mm; two holes per clip on 12.5mm pitch.
cy="-"+H+"/2-"+P+"ClipOverhang+"+P+"ClipLength/2"
refs=[]
for i,s in enumerate(["-",""],1):
 x=s+P+"ClipPitch/2"
 # select center and upper pilot; actual middle pilot offset to be measured.
 for j in range(2):
  y=cy+"+"+P+"ClipHoleOffset"+("+"+P+"ClipScrewPitch" if j else "")
  cuts.append(cyl("ClipThrough%d%d"%(i,j),P+"ClipHole/2",T,x,y,"0 mm"))
  o=d.addObject("Part::Cone","Countersink%d%d"%(i,j))
  for prop,val in [("Radius1",P+"ClipHole/2"),("Radius2",P+"CountersinkDiameter/2"),("Height",P+"CountersinkDepth"),("Placement.Base.x",x),("Placement.Base.y",y),("Placement.Base.z",T+"-"+P+"CountersinkDepth")]:o.setExpression(prop,val)
  cuts.append(o)
 # transparent envelope, not exact vendor model
 o=box("ClipReference"+str(i),x+"-"+P+"ClipWidth/2","-"+H+"/2-"+P+"ClipOverhang","-"+P+"ClipHeight",P+"ClipWidth",P+"ClipLength",P+"ClipHeight")
 o.Label="Clip %d - Huellmodell, Riegel unten (nicht drucken)"%i;refs.append(o)
f=d.addObject("Part::MultiFuse","Positive");f.Shapes=adds
g=d.addObject("Part::MultiFuse","Tools");g.Shapes=cuts
final=d.addObject("Part::Cut","Adapter");final.Label="02 FERTIGTEIL - DIN Adapter V3";final.Base=f;final.Tool=g;final.Refine=True
d.recompute()
assert final.Shape.isValid() and len(final.Shape.Solids)==1
for o in d.Objects:
 if o.ViewObject:o.ViewObject.Visibility=(o==final)
d.recompute()
d.saveAs(str(out/(stem+".FCStd")))
Part.export([final],str(out/(stem+".step")));Mesh.export([final],str(out/(stem+".stl")))
b=final.Shape.BoundBox
report={"valid":final.Shape.isValid(),"solids":len(final.Shape.Solids),"bounds_mm":[b.XLength,b.YLength,b.ZLength],"volume_mm3":final.Shape.Volume,"mesh_closed":Mesh.Mesh(str(out/(stem+".stl"))).isSolid(),"clip_lower_edge_y":-35,"clip_upper_edge_y":7.9,"clip_screw_y_nominal":[-13.55,-1.05],"clip_screw_x":[-21,21],"clip_pilot_offset_verified":False}
assert report["mesh_closed"]
(out/"_intern"/(stem+"_QA.json")).write_text(json.dumps(report,indent=2))
print(json.dumps(report))
