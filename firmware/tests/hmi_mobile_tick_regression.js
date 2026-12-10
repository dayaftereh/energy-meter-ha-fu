// Run with Node.js: node firmware/tests/hmi_mobile_tick_regression.js
// Regresses the exact browser tick function extracted from firmware/src/main.cpp.
const fs=require('fs');
const vm=require('vm');
const assert=require('assert');
const source=fs.readFileSync(require('path').join(__dirname,'..','src','main.cpp'),'utf8');
const start=source.indexOf('let tickBusy=false,lastInventoryAt=0,measurementFailures=0;');
const end=source.indexOf('function mdInline',start);
assert(start>0&&end>start,'HMI tick implementation missing');
const tickCode=source.slice(start,end);

function fixture(getJSON,initialLast=null,configRev=2){
 const calls=[],statuses=[],renders=[];
 const ctx=vm.createContext({
  getJSON:async path=>{calls.push(path);return getJSON(path);},
  last:initialLast,configRev,
  render:result=>renders.push(result),
  setStatus:(state,main,sub)=>statuses.push(state),
  t:(key)=>key,Date,Promise
 });
 vm.runInContext(tickCode,ctx);
 return {ctx,calls,statuses,renders,tick:()=>vm.runInContext('tick()',ctx)};
}
const devices={devices:[{device_id:'m8'}]},config={revision:2,active_count:8},measurements={devices:[{device_id:'m8'}],polling:true,uptime_ms:1000};
(async()=>{
 // A config request failing once must not signal 'offline' when live data works.
 let f=fixture(async path=>path.endsWith('devices')?Promise.reject(new Error('mobile slow WiFi')):path.endsWith('config')?config:measurements);
 await f.tick();
 assert.deepStrictEqual(f.statuses,['stale']);
 assert(f.ctx.last[1]===measurements);
 // On the next cycle, recovered inventory must render the live data.
 f=fixture(async path=>path.endsWith('devices')?devices:path.endsWith('config')?config:measurements);
 await f.tick();assert.strictEqual(f.renders.length,1);
 f.calls.length=0;await f.tick();
 assert.deepStrictEqual(f.calls,['/api/v1/measurements'],'steady-state polls only measurements');
 // Keep previous view through one transient timeout, but mark offline on three consecutive failures.
 let fails=0;
 f=fixture(async()=>{fails++;throw new Error('timeout')},[devices,measurements,config]);
 await f.tick();assert.deepStrictEqual(f.statuses,['stale']);
 await f.tick();assert.deepStrictEqual(f.statuses,['stale','stale']);
 await f.tick();assert.deepStrictEqual(f.statuses,['stale','stale','offline']);
 console.log('HMI_MOBILE_TICK_PASS 3 scenarios');
})().catch(err=>{console.error(err);process.exit(1)});
