// Run from the project root. Uses an ephemeral profile, never an existing browser.
const {chromium}=require('playwright-core');
const fs=require('fs'),path=require('path'),{execFileSync}=require('child_process');
const ext=path.resolve('extensions/chromium');
const edge=/msedge\.exe$/i.test(process.argv[2]);
const key='HKCU\\Software\\'+(edge?'Microsoft\\Edge':'Google\\Chrome')+'\\NativeMessagingHosts\\dev.timelens.m0';
const reg=(...args)=>execFileSync('reg.exe',args,{stdio:'pipe',windowsHide:true});
(async()=>{
 const ctx=await chromium.launchPersistentContext('',{executablePath:process.argv[2],headless:false,
 args:['--disable-extensions-except='+ext,'--load-extension='+ext,'--no-first-run','--disable-sync']});
 let added=false;
 const file=path.resolve('build/host-'+process.pid+'.json');
 try{
 const worker=ctx.serviceWorkers()[0]||await ctx.waitForEvent('serviceworker',{timeout:10000});
 const id=new URL(worker.url()).hostname;
 if(!/^[a-p]{32}$/.test(id))throw Error('invalid id');
 let exists=true;try{reg('query',key)}catch(e){if(e.status!==1)throw e;exists=false}
 if(exists)throw Error('host already registered');
 fs.writeFileSync(file,JSON.stringify({name:'dev.timelens.m0',description:'M0',type:'stdio',
 path:path.resolve('build/browserhost.exe'),allowed_origins:['chrome-extension://'+id+'/']}),{flag:'wx'});
 reg('add',key,'/ve','/t','REG_SZ','/d',file);added=true;
 const result=await worker.evaluate(async()=>{
 const snap=async()=>{
 const [t]=await chrome.tabs.query({active:true,lastFocusedWindow:true});
 if(!t||t.incognito)throw Error('no normal tab');
 return {Session:'fixture',Window:t.windowId,Tab:t.id,Generation:1,Connected:true,Focused:true,Allowed:true,ConfirmedNormal:!t.incognito};
 };
 const a=await snap(),b=await snap();
 await chrome.tabs.create({url:'about:blank',active:true});
 const c=await snap();
 if(c.Tab===a.Tab)throw Error('tab did not change');
 const tests=[b,c,{...a,Generation:2},{...a,ConfirmedNormal:false},{...a,Connected:false}];
 for(const [i,after] of tests.entries()){
 const reply=await chrome.runtime.sendNativeMessage('dev.timelens.m0',{before:a,after});
 if(reply.match!==(i===0))throw Error('policy mismatch '+i);
 }
 return 'real tab switch + native messaging 5/5';
 });
 console.log(edge?'Edge':'Chrome',result);
 }finally{
 try{if(added){reg('delete',key,'/f');fs.unlinkSync(file)}}finally{await ctx.close()}
 }
})().catch(e=>{console.error(e.message);process.exitCode=1});
