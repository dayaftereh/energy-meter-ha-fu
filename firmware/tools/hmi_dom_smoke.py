from pathlib import Path
import json
import urllib.request
from tempfile import gettempdir

src=Path("src/main.cpp").read_text("utf-8")
html=src.split('R"html(',1)[1].split(')html"',1)[0]
base="http://192.168.5.200"
fixtures={}
for ep in ("devices","measurements","config","network","info","ota"):
    with urllib.request.urlopen(base+"/api/v1/"+ep,timeout=5) as r:
        fixtures["/api/v1/"+ep]=json.load(r)
inject="""window.__fixtures=__FIXTURES__;
window.fetch=async (path,options)=>{if(options && options.method && options.method!=='GET')throw Error('Mock HMI: writes forbidden');const x=window.__fixtures[path];if(!x)throw Error('Missing fixture '+path);return {ok:true,status:200,json:async()=>x}};
setTimeout(()=>document.getElementById('tab-settings').click(),120);
setTimeout(()=>{
 const row=document.querySelector('#cfg-rows tr[data-slot="1"]');
 const save=row.querySelector('button.save');
 const before=save.disabled;
 const name=row.querySelector('input.name');name.value=name.value+' TEST';
 name.dispatchEvent(new Event('input',{bubbles:true}));
 const enabled=!save.disabled && row.classList.contains('is-dirty');
 row.querySelector('button.delete').click();
 const dialog=!document.getElementById('delete-modal').hidden;
 document.getElementById('modal-cancel').click();
 const closed=document.getElementById('delete-modal').hidden;
 window.confirm=()=>false;
 document.getElementById('cfg-refresh').click();
 const preserved=name.value.endsWith(' TEST');
 document.body.dataset.hmiSmoke=(before&&enabled&&dialog&&closed&&preserved)?'PASS':'FAIL';
},450);
""".replace("__FIXTURES__",json.dumps(fixtures,ensure_ascii=False))
needle="translate();tick();setInterval(tick,10000);"
assert html.count(needle)==1
html=html.replace(needle,inject+"\n"+needle)
dest=Path(gettempdir())/"energy-meter-hmi-readonly.html"
dest.write_text(html,"utf-8")
print("SMOKE_FILE",dest)
