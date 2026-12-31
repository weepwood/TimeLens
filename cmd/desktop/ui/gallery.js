let hits=[],scope=0,requestNo=0,previewNo=0,pos=0,playing,hasMore=false;
function controls(){
 const names=view.Allowed.split(',').filter(Boolean);
 $('apps').replaceChildren(...names.map(n=>el('span',n)));
 if(!names.length)$('apps').textContent='还未添加应用';
 const on=!!view.ImageApp;
 $('indicator').textContent=on?'已授权':'已关闭';
 $('indicator').className=on?'push on':'push';
 $('configure').textContent=on?'关闭截图':'选择截图应用';
 $('configure').classList.toggle('danger',on);
 $('tip').textContent=on?view.ImageApp+' · '+view.Note+'\n已保存 '+view.Saved+' 张，去重 '+view.Skipped+' 张':view.Note||'默认只计时。开启截图后，可按画面文字搜索和回放。';
}
$('edit').onclick=()=>{$('allowed').value=view.Allowed;$('settings').showModal()};
$('settings').onclose=()=>{dirty=false;$('allowed').value=view.Allowed};
document.querySelectorAll('[data-close]').forEach(b=>b.onclick=()=>b.closest('dialog').close());
$('configure').onclick=async()=>{
 try{
 if(view.ImageApp){await api.Configure('',{});await load();return}
 if(!view.Active){toast('请先保存应用并开始记录');return}
 const supported=view.Supported.split(',');
 const names=view.Allowed.split(',').filter(n=>supported.includes(n));
 $('target').replaceChildren(...names.map(n=>el('option',n)));
 $('grant').disabled=!names.length;
 $('available').textContent=names.length?'仅保存到本机加密库。暂停或退出后需重新授权。':'请先在计时列表添加支持的应用，例如记事本、VS Code、画图或 Word。';
 $('privacy').showModal();
 }catch(e){toast(String(e))}
};
function rect(){return $('mask').checked?{X:+$('x').value,Y:+$('y').value,Width:+$('w').value,Height:+$('h').value}:{X:0,Y:0,Width:0,Height:0}}
function maskPreview(){
 $('coords').hidden=!$('mask').checked;
 const r=rect();Object.assign($('schema').firstElementChild.style,{left:r.X+'%',top:r.Y+'%',width:r.Width+'%',height:r.Height+'%'})
}
for(const id of ['mask','x','y','w','h'])$(id).oninput=maskPreview;
$('grant').onclick=async()=>{
 const r=rect();
 if($('mask').checked&&(!r.Width||!r.Height||r.X+r.Width>100||r.Y+r.Height>100||['x','y','w','h'].some(id=>!$(id).value||!$(id).checkValidity()))){$('available').textContent='遮挡范围无效，请填写 0 到 100 的整数并确保矩形位于窗口内。';return}
 try{await api.Configure($('target').value,r);$('privacy').close();await load()}
 catch(e){$('available').textContent=String(e)}
};
function changeDay(){scope=0;$('all').checked=false;purge();load()}
function purge(){
 ++requestNo;clearPreview();$('viewer').close();hits=[];$('hits').replaceChildren();$('matches').textContent='';$('more').hidden=true
}
async function mode(gallery,id=0){
 purge();scope=id;
 $('summary').hidden=$('activity').hidden=gallery;$('results').hidden=!gallery;
 $('heading').textContent=gallery?'画面检索':'活动时间轴';
 $('timeline').classList.toggle('selected',!gallery);$('gallery').classList.toggle('selected',gallery);
 if(id){$('query').value='';$('all').checked=false}
 if(gallery){$('query').focus();await search()}
}
$('timeline').onclick=()=>mode(false);$('gallery').onclick=()=>mode(true);
$('scope').onclick=()=>{scope=0;search()};
$('all').onchange=()=>{scope=0;search()};
$('find').onclick=()=>search();$('more').onclick=()=>search(true);
$('query').onkeydown=e=>{if(e.key==='Enter')search()};
let typing;
$('query').oninput=()=>{clearTimeout(typing);typing=setTimeout(()=>search(),300)};
async function search(append=false){
 if($('results').hidden)return;
 const n=++requestNo;
 try{
 const rows=await api.Search($('all').checked?'':$('date').value,$('query').value,scope,append&&hits.length?hits.at(-1).ID:0);
 if(n!==requestNo)return;
 hasMore=rows.length>100;hits=(append?hits:[]).concat(rows.slice(0,100));
 $('matches').textContent=($('all').checked?'全部日期':'当天')+' · '+hits.length+(hasMore?'+':'')+' 张画面';
 $('more').hidden=!hasMore;$('scope').hidden=!scope;
 $('hits').replaceChildren(...hits.map((s,i)=>{
 const b=el('button','');b.className='hit';b.onclick=()=>showFrame(i);
 const stamp=el('time',day(new Date(s.At))+'  '+clock(s.At));
 b.append(stamp,el('strong',s.App),el('span',s.Excerpt||'未识别到文字'),el('em','查看 ›'));return b
 }));
 if(!hits.length)$('hits').append(el('p',$('query').value?'没有匹配的画面。试试更短的词或全部日期。':'此范围内没有画面。请先授权截图，再切换到目标应用。'))
 }catch(e){if(n===requestNo){purge();toast(String(e))}}
}
function stop(){clearTimeout(playing);playing=null;$('play').textContent='自动回放'}
function clearPreview(){++previewNo;stop();$('image').removeAttribute('src');$('ocr').textContent='';$('caption').textContent=''}
$('viewer').onclose=clearPreview;
async function showFrame(i,auto=false){
 if(!auto)stop();
 if(!hits[i]){stop();return}
 ++requestNo;const n=++previewNo;
 const s=hits[i];pos=i;
 $('image').removeAttribute('src');$('ocr').textContent='';
 $('caption').textContent=s.App+'   ·   '+day(new Date(s.At))+' '+clock(s.At);
 $('position').textContent=(hits.length-i)+' / '+hits.length;
 $('back').disabled=i===hits.length-1;$('forward').disabled=i===0;
 $('play').disabled=hits.length<2;
 if(!$('viewer').open)$('viewer').showModal();
 try{
 const data=await api.Preview(s.ID);
 if(n!==previewNo||!$('viewer').open)return;
 $('image').src=data.Image;$('ocr').textContent=data.Text||'未识别到文字';
 if(auto&&playing){if(i>0)playing=setTimeout(()=>showFrame(i-1,true),2000);else stop()}
 }catch(e){clearPreview();$('viewer').close();toast(String(e))}
}
$('back').onclick=()=>showFrame(pos+1);
$('forward').onclick=()=>showFrame(pos-1);
$('play').onclick=()=>{if(playing){stop();return}$('play').textContent='暂停回放';playing=-1;showFrame(pos||hits.length-1,true)};
$('viewer').onkeydown=e=>{if(e.key==='ArrowLeft')showFrame(pos+1);if(e.key==='ArrowRight')showFrame(pos-1)};
$('remove').onclick=()=>{stop();confirmAction('删除此画面及识别文字？','remove',hits[pos].ID)};
document.addEventListener('visibilitychange',()=>{if(document.hidden){purge();$('query').value=''}else load()});
document.addEventListener('keydown',e=>{
 if(e.ctrlKey&&e.key.toLowerCase()==='f'&&!document.querySelector('dialog[open]')){e.preventDefault();mode(true)}
 if(e.ctrlKey&&e.shiftKey&&e.key.toLowerCase()==='p'&&view?.Active){e.preventDefault();act('pause')}
});
load();setInterval(()=>{if(!document.hidden)load()},3000);
