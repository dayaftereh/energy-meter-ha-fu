import FreeCAD as A, Part, Mesh, pathlib, json
out=pathlib.Path(__file__).resolve().parents[1]
stem="Energy_Meter_HA_FU_DIN_Adapter_V4"
d=A.openDocument(str(out/"Energy_Meter_HA_FU_DIN_Adapter_V3.FCStd"))
old=d.Adapter
p=d.Parameters
p.set("A22","Outer chamfer (mm)");p.set("B22","0.5")
p.set("A23","Hole lead-in (mm)");p.set("B23","0.3")
def bevel(name,obj,indices,size):
 c=d.addObject("Part::Chamfer",name);c.Base=obj;c.Edges=[(i,size,size) for i in indices];d.recompute()
 assert c.Shape.isValid() and len(c.Shape.Solids)==1,name
 return c
base=d.addObject("Part::MultiFuse","RoundedBase");base.Shapes=[d.BaseCoreX,d.BaseCoreY]+[getattr(d,"BaseCorner"+str(i)) for i in range(1,5)];base.Refine=True
d.recompute()
bc=bevel("BaseChamfer",base,[i for i,e in enumerate(base.Shape.Edges,1) if abs(e.BoundBox.ZMax-e.BoundBox.ZMin)<1e-6],.5)
bosses=[]
for i in range(1,5):
 o=getattr(d,"RuthexBoss"+str(i))
 o.setExpression("Height","Parameters.BossHeight + 0.5 mm")
 o.setExpression("Placement.Base.z","Parameters.PlateThickness - 0.5 mm")
 d.recompute()
 bosses.append(bevel("BossChamfer"+str(i),o,[3],.5))
f=d.addObject("Part::MultiFuse","ChamferedPositive");f.Shapes=[bc]+bosses;f.Refine=True
c=d.addObject("Part::Cut","BoredAdapter");c.Base=f;c.Tool=d.Tools;c.Refine=True
d.recompute()
assert c.Shape.isValid()
ids=[]
for i,e in enumerate(c.Shape.Edges,1):
 b=e.BoundBox
 if abs(b.ZMax-b.ZMin)<1e-6 and type(e.Curve).__name__=="Circle" and ((abs(b.ZMin-11)<1e-6 and abs(b.XLength-4)<1e-5) or (abs(b.ZMin)<1e-6 and abs(b.XLength-3.4)<1e-5)):ids.append(i)
assert len(ids)==8
final=bevel("FinishedAdapterV4",c,ids,.3);final.Label="03 FERTIGTEIL - DIN Adapter V4"
d.removeObject(old.Name)
d.recompute()
for o in d.Objects:
 if o.ViewObject:o.ViewObject.Visibility=(o==final)
d.Label=stem
d.recompute()
d.saveAs(str(out/(stem+".FCStd")))
Part.export([final],str(out/(stem+".step")));Mesh.export([final],str(out/(stem+".stl")))
b=final.Shape.BoundBox
report={"valid":final.Shape.isValid(),"solids":len(final.Shape.Solids),"bounds_mm":[b.XLength,b.YLength,b.ZLength],"volume_mm3":final.Shape.Volume,"mesh_closed":Mesh.Mesh(str(out/(stem+".stl"))).isSolid(),"outer_chamfer_mm":.5,"hole_lead_in_mm":.3,"hole_edges":len(ids)}
assert report["mesh_closed"]
(out/"_intern"/(stem+"_QA.json")).write_text(json.dumps(report,indent=2))
print(json.dumps(report))
