# Native FreeCAD stencil jig for the frozen Energy Meter RP2040 RC0.6.58.
# Run using FreeCAD 1.1 bundled python.exe. All modeling objects are native.
import os,sys,json,hashlib,math
from pathlib import Path
BIN=r'C:\ASH\Tools\FreeCAD\bin'
sys.path.insert(0,BIN)
os.add_dll_directory(BIN)
import FreeCAD as A
import Part, Mesh, MeshPart
R=Path(r'C:\ASH\Workspace\Projects\energie-meter-rp2040')
OUT=R/'CAD'
OUT.mkdir(exist_ok=True)
PCB=R/'ASH_Energy_Meter_RP2040.kicad_pcb'
h=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
EXPECTED='9b5d81a95021fd1fca7186fa66c07da915918114514773dc202f83695b51850a'
assert h(PCB)==EXPECTED
FILE=OUT/'Energy_Meter_RP2040_Stencilaufnahme.FCStd'
STL=OUT/'Energy_Meter_RP2040_Stencilaufnahme.stl'
STEP=OUT/'Energy_Meter_RP2040_Stencilaufnahme.step'
assert not any(f.exists() for f in (FILE,STL,STEP))
doc=A.newDocument('EnergyMeterStencilJig')
doc.Label='Energy Meter RP2040 - Stencilaufnahme 80 x 60 / 110 x 100'
P=doc.addObject('Spreadsheet::Sheet','Parameters')
P.Label='01 Parameter - Abmessungen und Passungen'
P.set('A1','PARAMETRIK | STENCILAUFNAHME')
P.mergeCells('A1:C1')
P.setBackground('A1:C1',(0.12,0.23,0.34))
P.setForeground('A1:C1',(1.0,1.0,1.0))
P.setStyle('A1:C1','bold','add')
for c,v in [('A2','Parameter'),('B2','Wert'),('C2','Beschreibung')]: P.set(c,v)
P.setBackground('A2:C2',(0.84,0.89,0.93))
P.setColumnWidth('A',260);P.setColumnWidth('B',115);P.setColumnWidth('C',440)
params=[
 ('PCB-Breite X','PCBWidth','80 mm','Kontur aus KiCad Edge.Cuts'),
 ('PCB-Tiefe Y','PCBDepth','60 mm','Kontur aus KiCad Edge.Cuts'),
 ('PCB-Dicke','PCBThickness','1.6 mm','Nennmass FR4; tatsaechliche Dicke messen'),
 ('PCB-Spiel je Seite','PCBGap','0.20 mm','FDM-Passung; 0.4 mm gesamtes Spiel'),
 ('Grundboden','Floor','3.2 mm','Dicke unter PCB; Oberseite buendig'),
 ('Stencil-Breite X','StencilWidth','110 mm','Blech-Nennmass'),
 ('Stencil-Tiefe Y','StencilDepth','100 mm','Blech-Nennmass'),
 ('Stencil-Spiel je Seite','StencilGap','0.25 mm','0.5 mm gesamtes Spiel'),
 ('Rahmenbreite','Rail','3 mm','Materialstaerke ausserhalb Stencil'),
 ('Aussenrand','Margin','1 mm','Rand hinter Fuehrungen'),
 ('Fuehrungshoehe','GuideHeight','1.2 mm','Ueber der Stencil-Auflage; Rakel innerhalb'),
 ('Eckanschlaglaenge','StopLength','10 mm','Freie mittlere Kante zum Anheben'),
 ('Ausdrueckloch Durchmesser','PushHole','32 mm','Mittig; Finger von unten'),
 ('Federlaenge','FlexLength','18 mm','Zwei U-foermig freigeschnittene Klemmzungen'),
 ('Federbreite','FlexWidth','1.6 mm','Klemmzunge in X, PETG'),
 ('Federspalt','FlexGap','1.2 mm','Durchgehender Schlitz um Zunge'),
 ('Klemmnase Radius','NubRadius','0.8 mm','Bogenfoermiger Druckpunkt an PCB-Kante'),
 ('Klemmnase Vorsprung','NubProtrusion','0.30 mm','0.10 mm nominale Klemmung je Seite'),
 ('Einlauf Radius oben','NubTopRadius','0.42 mm','Einlaufschraege fuer Einsetzen'),
 ('Einlauf Hoehe','LeadHeight','0.8 mm','Konisch zulaufende Klemmnase'),
]
for i,(label,alias,value,desc) in enumerate(params,3):
 P.set('A'+str(i),label);P.set('B'+str(i),value);P.setAlias('B'+str(i),alias);P.set('C'+str(i),desc)
 P.setBackground('B'+str(i),(0.87,0.95,1.0))
# Derived expressions in sheet, so the native part recalculates when editable values change.
derived=[
 ('PCB-Aufnahme X','PocketWidth','=B3+2*B6'),
 ('PCB-Aufnahme Y','PocketDepth','=B4+2*B6'),
 ('Stencil-Fuehrung X','StencilOpeningX','=B8+2*B10'),
 ('Stencil-Fuehrung Y','StencilOpeningY','=B9+2*B10'),
 ('Grundplatte X','OuterWidth','=B25+2*(B11+B12)'),
 ('Grundplatte Y','OuterDepth','=B26+2*(B11+B12)'),
 ('Auflagehoehe','TopZ','=B7+B5'),
 ('Gesamthoehe','TotalZ','=B29+B13'),
 ('Klemminterferenz je Seite','Interference','=B20-B6'),
]
# 20 input rows B3:B22, derived rows B23:B31.
for i,(label,alias,value) in enumerate(derived,23):
 P.set('A'+str(i),label);P.set('B'+str(i),value);P.setAlias('B'+str(i),alias);P.setBackground('B'+str(i),(0.93,0.93,0.93))
P.set('C23','Abgeleitet, nicht aendern')
P.set('C31','0.10 mm Standard; auf 0 fuer lose Passung')
doc.recompute()
Q=lambda n:'Parameters.'+n
W=Q('PocketWidth');D=Q('PocketDepth');T=Q('TopZ');F=Q('Floor');TH=Q('PCBThickness')
OX=Q('OuterWidth');OY=Q('OuterDepth');SX=Q('StencilOpeningX');SY=Q('StencilOpeningY')
RLS=Q('Rail');GH=Q('GuideHeight');STOP=Q('StopLength')
FL=Q('FlexLength');FW=Q('FlexWidth');FG=Q('FlexGap');NR=Q('NubRadius');NP=Q('NubProtrusion');NT=Q('NubTopRadius');LH=Q('LeadHeight')
def expr(obj,prop,v):
 if isinstance(v,(int,float)):setattr(obj,prop,v)
 else:obj.setExpression(prop,v)
def position(obj,x,y,z):
 for axis,v in zip('xyz',(x,y,z)):obj.setExpression('Placement.Base.'+axis,str(v)+' mm' if isinstance(v,(int,float)) else v)
 return obj
def box(name,label,l,w,z,x,y,zz):
 o=doc.addObject('Part::Box',name);o.Label=label
 expr(o,'Length',l);expr(o,'Width',w);expr(o,'Height',z);position(o,x,y,zz)
 return o
def cylinder(name,label,r,ht,x,y,z):
 o=doc.addObject('Part::Cylinder',name);o.Label=label;expr(o,'Radius',r);expr(o,'Height',ht);position(o,x,y,z);return o
def cone(name,label,r1,r2,ht,x,y,z):
 o=doc.addObject('Part::Cone',name);o.Label=label;expr(o,'Radius1',r1);expr(o,'Radius2',r2);expr(o,'Height',ht);position(o,x,y,z);return o
def fuse(name,label,objs):
 o=doc.addObject('Part::MultiFuse',name);o.Label=label;o.Shapes=objs
 if 'Refine' in o.PropertiesList:o.Refine=True
 return o
def cut(name,label,b,t):
 o=doc.addObject('Part::Cut',name);o.Label=label;o.Base=b;o.Tool=t
 if 'Refine' in o.PropertiesList:o.Refine=True
 return o
base=box('BasePlate','Grundplatte',OX,OY,T,'-'+OX+'/2','-'+OY+'/2',0)
pocket=box('PCBRecess','PCB-Tasche - 80.4 x 60.4',W,D,TH+'+ 1 mm','-'+W+'/2','-'+D+'/2',F)
push=cylinder('EjectHole','Ausdrueckloch',Q('PushHole')+'/2',T+'+ 2 mm',0,0,-1)
plate=cut('PocketedPlate','02 Platte mit PCB-Tasche und Durchgang',cut('PCBSeat','Platine vertieft und oben buendig',base,pocket),push)
# U-shaped through-slots on both sides of the PCB. Round reliefs at roots.
slots=[];nubs=[]
for suffix,sign,label in [('L',-1,'Links'),('R',1,'Rechts')]:
 edge=('-' if sign<0 else '')+W+'/2'
 # Outer and inner cut positions. x grows right.
 outerx=(edge+'-'+FW+'-'+FG) if sign<0 else (edge+'+'+FW)
 innerx=edge if sign<0 else (edge+'-'+FG)
 bridgeX=(edge+'-'+FW+'-'+FG) if sign<0 else (edge+'-'+FG)
 ystart='-'+FL+'/2'
 slotlen=FL+'+'+FG
 for typ,x in [('Aussen',outerx),('Innen',innerx)]:
  s=box('Slot'+typ+suffix,'Federschlitz '+label+' '+typ,FG,slotlen,T+'+2 mm',x,ystart,-1);slots.append(s)
  slots.append(cylinder('Relief'+typ+suffix,'Runder Federansatz '+label+' '+typ,FG+'/2',T+'+2 mm',x+'+'+FG+'/2',ystart,-1))
 slots.append(box('SlotEnd'+suffix,'Federende '+label,FW+'+2*'+FG,FG,T+'+2 mm',bridgeX,FL+'/2',-1))
 center=(edge+'-('+NR+'-'+NP+')') if sign<0 else (edge+'+('+NR+'-'+NP+')')
 y=FL+'/2 - 2.6 mm'
 # Native cone gives an entry ramp. Top edge stays at PCB/stencil plane.
 nubs.append(cylinder('Grip'+suffix,'Klemmpunkt '+label,NR,TH+'-'+LH+'+0.04 mm',center,y,F+'-0.04 mm'))
 nubs.append(cone('Lead'+suffix,'Einlaufschraege '+label,NR,NT,LH+'+0.04 mm',center,y,F+'+'+TH+'-'+LH+'-0.04 mm'))
flex=cut('FlexiblePlate','03 Federzungen freigeschnitten',plate,fuse('FlexSlotTools','Werkzeuge - Federfreischnitte',slots))
# Rail is outside the nominal 110x100 sheet. Four short stops retain Y without blocking the central squeegee path.
rails=[]
for sgn,side in [(-1,'L'),(1,'R')]:
 x='-'+SX+'/2-'+RLS if sgn<0 else SX+'/2'
 rails.append(box('Guide'+side,'Stencil-Seitenfuehrung '+side,RLS,SY,GH+'+0.2 mm',x,'-'+SY+'/2',T+'-0.2 mm'))
 for back,sd in [(-1,'V'),(1,'H')]:
  xx='-'+SX+'/2-'+RLS if sgn<0 else SX+'/2-'+STOP
  yy='-'+SY+'/2-'+RLS if back<0 else SY+'/2'
  rails.append(box('Stop'+side+sd,'Stencil-Eckanschlag '+side+sd,RLS+'+'+STOP,RLS,GH+'+0.2 mm',xx,yy,T+'-0.2 mm'))
final=fuse('StencilFixture','04 FERTIGTEIL - Stencilaufnahme', [flex]+nubs+rails)
doc.recompute()
def val(a):return float(P.get(a).Value) if hasattr(P.get(a),'Value') else float(P.get(a))
def check():
 doc.recompute()
 shape=final.Shape
 assert not shape.isNull() and shape.isValid(), 'Invalid solid'
 assert len(shape.Solids)==1, 'Expected one connected printable part: '+str(len(shape.Solids))
 assert shape.Volume>10000
 bb=shape.BoundBox
 return [bb.XLength,bb.YLength,bb.ZLength],shape.Volume
bbox,vol=check()
print('INITIAL_BBOX',bbox,'VOLUME',vol,flush=True)
assert all(abs(a-b)<1e-5 for a,b in zip(bbox,[118.5,108.5,6.0])),bbox
# Validate fits: nominal bare PCB touches only the two spring nubs; sheet has no volumetric overlap.
b=Part.makeBox(80,60,1.6,A.Vector(-40,-30,3.2))
sheet=Part.makeBox(110,100,0.15,A.Vector(-55,-50,4.8))
inter=final.Shape.common(b).Volume
st=final.Shape.common(sheet).Volume
print('PCB_GRIP_INTERFERENCE_MM3',inter,'STENCIL_OVERLAP_MM3',st,flush=True)
assert 0.005<inter<1.0,inter
assert st<1e-6,st
# Check that parameters are genuine expression-driven model input, not static geometry.
P.set('B3','81 mm');P.set('B8','112 mm')
bbox_edit,_=check()
assert abs(bbox_edit[0]-120.5)<1e-5,bbox_edit
assert abs(pocket.Length.Value-81.4)<1e-5,pocket.Length
P.set('B3','80 mm');P.set('B8','110 mm')
bbox,vol=check()
assert all(abs(a-b)<1e-5 for a,b in zip(bbox,[118.5,108.5,6.0]))
doc.recompute()
# Only final shape shown when Gui is available; headless native file remains editable.
doc.recompute()
doc.saveAs(str(FILE))
Part.export([final],str(STEP))
mesh=MeshPart.meshFromShape(Shape=final.Shape,LinearDeflection=0.06,AngularDeflection=0.15,Relative=False)
assert mesh.isSolid(), 'Mesh not closed'
mesh.write(str(STL))
assert STL.exists() and STEP.exists()
A.closeDocument(doc.Name)
re=A.openDocument(str(FILE));re.recompute()
s=re.getObject('StencilFixture').Shape
assert s.isValid() and len(s.Solids)==1
assert abs(s.Volume-vol)<1e-6*vol
assert h(PCB)==EXPECTED
report={'PCB_RC':'RC0.6.58','pcb_sha256':EXPECTED,'pcb_nominal_mm':[80,60,1.6],
 'stencil_nominal_mm':[110,100],'pocket_mm':[80.4,60.4,1.6],'stencil_guide_opening_mm':[110.5,100.5],
 'outer_mm':bbox,'floor_mm':3.2,'push_hole_mm':32,'guide_height_mm':1.2,
 'retention':'2 planar spring tongues, 0.10 mm nominal edge interference per side, tapered lead-in',
 'nominal_pcb_contact_volume_mm3':inter,'stencil_interference_volume_mm3':st,
 'solid_count':len(s.Solids),'valid_brep':s.isValid(),'part_volume_mm3':vol,
 'stl_closed':mesh.isSolid(),'stl_facets':mesh.CountFacets,
 'parametric_test':'PCB width 81 and stencil width 112, recompute passed, restored nominal',
 'files':{f.name:f.stat().st_size for f in [FILE,STL,STEP]}}
(OUT/'Pruefbericht.json').write_text(json.dumps(report,indent=2,ensure_ascii=False)+'\n','utf8')
print(json.dumps(report,ensure_ascii=False),flush=True)
A.closeDocument(re.Name)
