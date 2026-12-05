"""V2: add four native, expression-driven D8 corner drill reliefs to the existing fixture."""
from pathlib import Path
import os,sys,json,math,hashlib,zipfile
BIN=r'C:\ASH\Tools\FreeCAD\bin'
sys.path.insert(0,BIN);os.add_dll_directory(BIN)
import FreeCAD as A, Part, Mesh, MeshPart
R=Path(r'C:\ASH\Workspace\Projects\energie-meter-rp2040')
C=R/'CAD'; I=C/'_intern'
src=C/'Energy_Meter_RP2040_Stencilaufnahme.FCStd'
stem='Energy_Meter_RP2040_Stencilaufnahme_V2'
fc=C/(stem+'.FCStd'); stl=C/(stem+'.stl'); step=C/(stem+'.step')
H=lambda x:hashlib.sha256(x.read_bytes()).hexdigest()
board_sha='9b5d81a95021fd1fca7186fa66c07da915918114514773dc202f83695b51850a'
assert H(R/'ASH_Energy_Meter_RP2040.kicad_pcb')==board_sha
v1sha=H(src)
assert v1sha==json.loads((I/'Pruefbericht.json').read_text('utf8'))['final_files'][src.name]['sha256']
assert not any(x.exists() for x in (fc,stl,step))
d=A.openDocument(str(src)); d.recompute()
p=d.getObject('Parameters')
final=d.getObject('StencilFixture')
before=final.Shape.copy()
assert before.isValid() and len(before.Solids)==1
p.set('A34','Eckfreistellung Durchmesser')
p.set('B34','8 mm'); p.setAlias('B34','CornerReliefDiameter')
p.set('C34','4 Durchgangsbohrungen, Mittelpunkte exakt auf PCB-Ecken')
p.setBackground('B34',(0.87,0.95,1.0))
holes=[]
for ix,sx in [('L',-1),('R',1)]:
 for iy,sy in [('V',-1),('H',1)]:
  o=d.addObject('Part::Cylinder','CornerRelief'+ix+iy)
  o.Label='Eckfreistellung '+ix+iy+' - D8'
  o.setExpression('Radius','Parameters.CornerReliefDiameter / 2')
  o.setExpression('Height','Parameters.TotalZ + 2 mm')
  o.setExpression('Placement.Base.x',('-' if sx<0 else '')+'Parameters.PCBWidth / 2')
  o.setExpression('Placement.Base.y',('-' if sy<0 else '')+'Parameters.PCBDepth / 2')
  o.setExpression('Placement.Base.z','-1 mm')
  holes.append(o)
tools=d.addObject('Part::Compound','CornerReliefTools')
tools.Label='Werkzeug: 4 Eckbohrungen'
tools.Links=holes
cut=d.addObject('Part::Cut','PlateWithCornerReliefs')
cut.Label='Platte mit vier Eckfreistellungen'
cut.Base=d.getObject('FlexiblePlate');cut.Tool=tools;cut.Refine=True
children=list(final.Shapes)
assert children[0].Name=='FlexiblePlate'
final.Shapes=[cut]+children[1:]
final.Label='04 FERTIGTEIL V2 - Stencilaufnahme D8'
d.Label='Energy Meter RP2040 - Stencilaufnahme V2 - 4 x D8'
d.recompute()
def verify():
 d.recompute()
 s=final.Shape
 assert s.isValid() and len(s.Solids)==1 and not s.isNull()
 return s
s=verify()
assert all(abs(a-b)<1e-6 for a,b in zip((s.BoundBox.XLength,s.BoundBox.YLength,s.BoundBox.ZLength),(118.5,108.5,6.0)))
centers=[(float(o.Placement.Base.x),float(o.Placement.Base.y)) for o in holes]
assert set(centers)=={(-40.,-30.),(-40.,30.),(40.,-30.),(40.,30.)}
assert all(abs(o.Radius.Value-4)<1e-7 for o in holes)
for x,y in centers:
 test=Part.makeCylinder(3.999,8,A.Vector(x,y,-1))
 assert s.common(test).Volume<1e-6,(x,y,'hole not through')
assert s.cut(before).Volume<1e-5,'V2 added material'
expected=before.cut(Part.makeCompound([o.Shape for o in holes]))
assert abs(expected.Volume-s.Volume)<1e-5,'Unexpected change outside holes'
pcb=d.getObject('PCBPreview').Shape
stencil=d.getObject('StencilPreview').Shape
pcb_inter=s.common(pcb).Volume
assert 0.005<pcb_inter<1.0
assert s.common(stencil).Volume<1e-6
v=s.Volume
p.set('B34','6 mm');s6=verify();assert s6.Volume>v
assert all(abs(o.Radius.Value-3)<1e-7 for o in holes)
p.set('B3','81 mm');verify()
assert {round(o.Placement.Base.x,4) for o in holes}=={-40.5,40.5}
p.set('B3','80 mm');p.set('B34','8 mm');s=verify()
assert abs(s.Volume-v)<1e-6
d.recompute();d.saveAs(str(fc))
Part.export([final],str(step))
m=MeshPart.meshFromShape(Shape=s,LinearDeflection=0.05,AngularDeflection=0.12,Relative=False)
assert m.isSolid()
m.write(str(stl))
assert Part.read(str(step)).isValid()
assert abs(Part.read(str(step)).Volume-v)<0.001
assert Mesh.Mesh(str(stl)).isSolid()
dname=d.Name;A.closeDocument(dname)
re=A.openDocument(str(fc));re.recompute()
rs=re.getObject('StencilFixture').Shape
assert rs.isValid() and len(rs.Solids)==1 and abs(rs.Volume-v)<1e-5
A.closeDocument(re.Name)
assert H(src)==v1sha and H(R/'ASH_Energy_Meter_RP2040.kicad_pcb')==board_sha
report={'result':'PASS','version':'V2','source_V1_sha256':v1sha,'board_sha256':board_sha,
 'corner_reliefs':{'count':4,'diameter_mm':8,'center_xy_mm':centers,'through':True,'parametric_alias':'CornerReliefDiameter'},
 'outer_mm':[118.5,108.5,6.0],'pcb_mm':[80,60,1.6],'stencil_mm':[110,100],
 'remaining_solid_count':1,'volume_mm3':v,'removed_volume_mm3':before.Volume-v,
 'only_corner_material_removed':True,'stencil_overlap_mm3':0,'pcb_grip_intersection_mm3':pcb_inter,
 'parametric_edit_test':'D8->D6->D8 and PCB80->81->80 passed','stl_closed':True,'stl_facets':m.CountFacets,
 'files':{f.name:{'bytes':f.stat().st_size,'sha256':H(f)} for f in (fc,stl,step)}}
(I/'Pruefbericht_V2.json').write_text(json.dumps(report,indent=2)+'\n','utf8')
print(json.dumps(report),flush=True)
