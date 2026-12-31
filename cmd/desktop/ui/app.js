const $=id=>document.getElementById(id),api=window.go.main.Desktop;
const day=d=>[d.getFullYear(),String(d.getMonth()+1).padStart(2,'0'),String(d.getDate()).padStart(2,'0')].join('-');
const clock=t=>new Date(t).toTimeString().slice(0,8);
function duration(ms){let s=Math.floor(ms/1000);return s>=3600?Math.floor(s/3600)+' 小时 '+Math.floor(s/60)%60+' 分':s>=60?Math.floor(s/60)+' 分 '+s%60+' 秒':s+' 秒'}
let view,seq=0,timer,dirty=false,runningTest=false;
function toast(t){$('notice').textContent=t;clearTimeout(timer);timer=setTimeout(()=>$('notice').textContent='',3500)}
function el(type,text){const node=document.createElement(type);node.textContent=text;return node}
function render(){
 const needle=$('filter').value.toLowerCase().trim();
 const rows=(view.Rows||[]).filter(s=>s.App.includes(needle));
 $('status').textContent=view.Status;$('status').classList.toggle('on',!!view.Active);
 $('toggle').textContent=view.Active?'暂停记录':'开始记录';
 $('total').textContent=duration(rows.reduce((t,r)=>t+r.End-r.Start,0));
 $('stats').textContent=new Set(rows.map(s=>s.App)).size+' 个应用  ·  '+rows.length+' 个时段';
 $('volume').textContent='加密库 '+(view.Bytes/1048576).toFixed(2)+' MiB · 保留 14 天';
 controls();
 if(!dirty)$('allowed').value=view.Allowed;
 const bins=Array(48).fill(0);
 for(const r of rows){
  for(let p=r.Start;p<r.End;){
   const d=new Date(p),next=Math.min(r.End,p+1800000-(d.getMinutes()%30*60000+d.getSeconds()*1000+d.getMilliseconds()));
   bins[d.getHours()*2+Math.floor(d.getMinutes()/30)]+=next-p;p=next;
  }
 }
 $('bars').replaceChildren(...bins.map((v,i)=>{
  const bar=el('i',''),fill=el('b','');
  bar.title=String(i>>1).padStart(2,'0')+':'+(i%2?'30':'00')+' · '+duration(v);
  fill.style.height=(v?Math.min(100,Math.max(9,100*v/1800000)):0)+'%';bar.append(fill);return bar;
 }));
 $('empty').classList.toggle('hidden',!!rows.length);
 $('emptyTitle').textContent=needle?'没有匹配的应用':view.Active?'等待所选应用出现在前台':'这一天还没有记录';
 $('emptyText').textContent=needle?'换一个应用名试试。':'在右侧编辑应用，保存并开启记录，然后切换到所选应用。';
 const list=$('list');const pos=list.scrollTop;
 list.replaceChildren(...rows.map(s=>{
  const row=el('div','');row.className='row';
  const len=el('span',duration(s.End-s.Start));len.className='push';
  const del=el('button','删除');del.onclick=()=>confirmAction('删除整个时段及其所有画面？','delete',s.ID);
  const name=el('b',s.App);name.title=s.App;
  row.append(el('time',clock(s.Start)+' – '+clock(s.End)),el('em',s.App[0].toUpperCase()),name,len);
  if(s.Frames){const jump=el('button',s.Frames+' 帧');jump.className='jump';jump.onclick=()=>mode(true,s.ID);row.append(jump)}
  row.append(del);return row
 }));list.scrollTop=pos
}
async function load(){
 const id=++seq;
 try{const v=await api.Read($('date').value);if(id!==seq)return;
 if(view&&view.Revision!==v.Revision)purge();
 view=v;render();
 if(!document.hidden&&!$('results').hidden&&!$('viewer').open&&hits.length<=100)await search();
 if(v.Smoke&&!runningTest){runningTest=true;smoke()}}
 catch(e){toast(String(e))}
}
async function act(op,id=0){
 try{
 if(op==='start'&&dirty){toast('请先保存应用列表');return}
 await api.Action(op,$('allowed').value,id);
 if(op==='save'){dirty=false;$('settings').close();toast('已保存，记录已暂停')}
 await load()
 }catch(e){toast(String(e))}
}
function confirmAction(label,op,id=0){
 $('question').textContent=label;$('yes').onclick=()=>{$('confirm').close();act(op,id)};$('confirm').showModal();
}
$('cancel').onclick=()=>$('confirm').close();
$('toggle').onclick=()=>act(view?.Active?'pause':'start');
$('allowed').oninput=()=>dirty=true;
$('save').onclick=()=>act('save');
$('forget').onclick=()=>confirmAction('删除最近 5 分钟的活动？','forget');
$('clear').onclick=()=>confirmAction('暂停并删除全部活动记录？','clear');
$('filter').oninput=()=>view&&render();
$('date').value=day(new Date());$('date').onchange=changeDay;
for(const [id,step] of [['prev',-1],['next',1],['today',0]])$(id).onclick=()=>{
 const d=new Date($('date').value+'T12:00:00');d.setDate(d.getDate()+step);
 $('date').value=day(step?d:new Date());changeDay()
}
for(const b of document.querySelectorAll('.chips button'))b.onclick=()=>{
 const names=new Set($('allowed').value.split(',').map(v=>v.trim()).filter(Boolean));
 names.add(b.dataset.name);$('allowed').value=[...names].join(',');dirty=true;
};
async function smoke(){
 try{
 $('allowed').value='sample.exe';dirty=true;await act('save');await act('start');
 await new Promise(r=>setTimeout(r,4600));await api.SmokeFrame();await act('pause');
 if(view.Active||view.Rows.length!==1||view.Rows[0].End<=view.Rows[0].Start||!$('list').textContent.includes('sample.exe'))throw Error('span');
 $('filter').value='unknown';render();if($('list').children.length)throw Error('filter');
 $('filter').value='';$('query').value='TIMELENS 时光机';await mode(true);
 if(hits.length!==2)throw Error('query');await showFrame(0);
 await $('image').decode();
 if(!$('image').naturalWidth||!$('ocr').textContent)throw Error('replay');
 const first=$('image').src;await showFrame(1);await $('image').decode();
 if(first===$('image').src)throw Error('same frame');
 $('play').click();await new Promise(r=>setTimeout(r,2400));
 if(pos!==0||$('image').src!==first)throw Error('playback');
 $('viewer').close();await act('forget');if(view.Rows.length||hits.length)throw Error('forget');
 await api.SmokeDone('PASS')
 }catch(e){await api.Action('pause','',0);await api.SmokeDone('FAIL '+String(e))}
}
