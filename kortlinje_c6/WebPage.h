#pragma once
// 內建控制頁（不需要額外函式庫），透過 /api/status 與 /api/set 操作。
const char WEB_PAGE[] PROGMEM = R"HTML(<!doctype html>
<html lang="zh-Hant"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>KORTLINJE</title>
<style>
:root{color-scheme:light dark;--bg:#f4f4f2;--card:#fff;--fg:#1b1b1b;--mute:#6b6b6b;--acc:#0058a3;--line:#ddd}
@media (prefers-color-scheme:dark){:root{--bg:#121212;--card:#1d1d1d;--fg:#eee;--mute:#9a9a9a;--acc:#5aa0e6;--line:#333}}
body{margin:0;background:var(--bg);color:var(--fg);font:15px/1.5 system-ui,sans-serif}
main{max-width:520px;margin:0 auto;padding:16px}
h1{font-size:20px;margin:4px 0 12px}
.card{background:var(--card);border:1px solid var(--line);border-radius:10px;padding:14px;margin-bottom:12px}
.big{font-size:34px;font-variant-numeric:tabular-nums;font-weight:600}
.row{display:flex;gap:10px;align-items:center;justify-content:space-between;margin:8px 0}
.mute{color:var(--mute);font-size:13px}
input,select,button{font:inherit;padding:6px 8px;border-radius:6px;border:1px solid var(--line);background:var(--card);color:var(--fg)}
input[type=text]{flex:1;min-width:0}
input[type=range]{flex:1}
button{background:var(--acc);border-color:var(--acc);color:#fff;cursor:pointer}
</style></head><body><main>
<h1>KORTLINJE · ESP32-C6</h1>
<div class="card">
 <div class="big" id="time">--:--</div>
 <div class="row"><span id="lunar">農曆 --</span></div>
 <div class="row"><span id="climate">室內 -- · 濕度 --</span><span class="mute" id="net"></span></div>
 <div class="row"><span id="weather">室外 --</span></div>
</div>
<div class="card">
 <div class="row"><label>顯示</label><select id="power"><option value="1">開</option><option value="0">關</option></select></div>
 <div class="row"><label>亮度</label><input type="range" id="brightness" min="0" max="7"><span id="bv"></span></div>
 <div class="row"><label>頁面</label><select id="page">
  <option value="0">自動輪播</option><option value="1">時間</option><option value="2">日期</option>
  <option value="3">星期</option><option value="7">農曆</option><option value="4">室內溫度</option><option value="5">天氣</option><option value="6">濕度</option><option value="8">自訂文字</option><option value="9">紀念日</option></select></div>
 <div class="row"><label>環境變暗時</label><select id="night">
  <option value="0">不動作</option><option value="1">調到最暗</option><option value="2">關閉顯示</option></select></div>
 <div class="row"><label>24 小時制</label><input type="checkbox" id="use24h"></div>
 <div class="row"><label>音量</label><input type="range" id="volume" min="0" max="10"><span id="vv"></span></div>
 <div class="row"><label>按鍵聲</label><input type="checkbox" id="keyClick"></div>
 <div class="row"><label>整點報時聲</label><input type="checkbox" id="hourlyChime"></div>
 <div class="row"><label>整點動畫</label><input type="checkbox" id="hourlyScene"></div>
 <div class="row"><label>預覽整點動畫</label><select id="sceneHour"></select><button id="playScene">播放</button></div>
</div>
<div class="card">
 <div class="row"><label>鬧鐘 1</label><input type="checkbox" id="alarmOn"><input type="time" id="alarm"></div>
 <div class="row"><label>鬧鐘 2</label><input type="checkbox" id="alarm2On"><input type="time" id="alarm2"></div>
</div>
<div class="card">
 <div class="row"><input type="text" id="message" placeholder="立即顯示一則訊息（可輸入中文）"><button id="send">顯示</button></div>
 <div class="row"><input type="text" id="text" placeholder="自訂文字頁（會存起來，輪播時顯示）"><button id="saveText">儲存</button></div>
 <div class="mute" id="tlen"></div>
</div>
<div class="card">
 <div class="row"><b>紀念日</b><span class="mute">最多 8 筆</span></div>
 <div id="annList"></div>
 <div class="row"><input type="number" id="annM" min="1" max="12" placeholder="月"><input type="number" id="annD" min="1" max="31" placeholder="日"><input type="number" id="annY" min="1900" max="2200" placeholder="起始年（選填）"></div>
 <div class="row"><label><input type="checkbox" id="annLunar"> 農曆月日</label><span class="mute">填起始年會顯示「N 週年」（僅國曆）</span></div>
 <div class="row"><input type="text" id="annName" placeholder="名稱（例如：結婚紀念日）"><button id="annAdd">新增</button></div>
 <div class="row"><label>提前提醒</label><select id="annDays"><option value="0">只有當天</option><option value="1">前 1 天</option><option value="3">前 3 天</option><option value="7">前 7 天</option><option value="14">前 14 天</option></select></div>
</div>
<p class="mute">按鍵：MODE 切頁 · 亮度鍵開關顯示（長按切換夜間行為）· +/− 亮度 · SET 設定鬧鐘 1/2（長按切換 12/24h）· ALARM 切換鬧鐘 關→1→2→1+2（長按開關整點報時聲）· 貪睡鍵長按開關整點動畫</p>
</main><script>
const $=id=>document.getElementById(id);let editing=0;
async function set(p){await fetch('/api/set',{method:'POST',body:new URLSearchParams(p)});load();}
async function load(){
 const s=await (await fetch('/api/status')).json();
 $('time').textContent=s.time;
 $('lunar').textContent='農曆 '+(s.lunar||'--');
 $('climate').textContent='室內 '+(s.temperature==null?'--':s.temperature.toFixed(1)+' °C')+' · 濕度 '+(s.humidity<0?'--':s.humidity+' %');
 const c=s.weather,wx=c<0?'--':c<=1?(s.isDay?'☀️ 晴':'🌙 晴'):c==2?'⛅ 多雲':c==3?'☁️ 陰':c<50?'🌫️ 霧':c>=95?'⛈️ 雷雨':(c>=71&&c<=77)||c>=85?'❄️ 雪':'🌧️ 雨';
 $('weather').textContent='室外 '+wx+(s.outdoor==null?'':' '+s.outdoor.toFixed(1)+' °C')+(s.city?' · '+s.city:'');
 $('net').textContent=s.ip+' · RSSI '+s.rssi+(s.night?' · 夜間':'');
 if(editing)return;
 $('power').value=s.power?1:0;$('brightness').value=s.brightness;$('bv').textContent=s.brightness;
 $('volume').value=s.volume;$('vv').textContent=s.volume;
 $('page').value=s.page;$('night').value=s.nightMode;
 for(const k of ['use24h','keyClick','hourlyChime','hourlyScene','alarmOn','alarm2On'])$(k).checked=s[k];
 $('alarm').value=s.alarm;$('alarm2').value=s.alarm2;
 if(document.activeElement!==$('text'))$('text').value=s.text||'';
}
for(const k of ['power','page','night'])$(k).onchange=e=>set({[k]:e.target.value});
$('brightness').oninput=e=>{editing=1;$('bv').textContent=e.target.value};
$('brightness').onchange=e=>{editing=0;set({brightness:e.target.value})};
$('volume').oninput=e=>{editing=1;$('vv').textContent=e.target.value};
$('volume').onchange=e=>{editing=0;set({volume:e.target.value})};
for(const k of ['use24h','keyClick','hourlyChime','hourlyScene','alarmOn','alarm2On'])$(k).onchange=e=>set({[k]:e.target.checked?1:0});
for(const k of ['alarm','alarm2'])$(k).onchange=e=>set({[k]:e.target.value});
const MAXB=191,enc=new TextEncoder();
function clipB(el,max=MAXB){let a=Array.from(el.value);while(enc.encode(a.join('')).length>max)a.pop();el.value=a.join('');return enc.encode(el.value).length}
for(const k of ['message','text'])$(k).oninput=()=>{const n=clipB($(k));$('tlen').textContent=n+' / '+MAXB+' 位元組（中文字 3 位元組，約 '+Math.floor(MAXB/3)+' 字）'};
$('send').onclick=()=>{set({message:$('message').value});$('message').value='';};
$('saveText').onclick=()=>set({text:$('text').value});
const SCENES=['煙火','睡覺','睡覺','睡覺','睡覺','日出','日出','起床','上班','工作','咖啡','工作','午餐','工作','工作','下午茶','運動','下班','日落','晚餐','跳舞','跳舞','星空','睡覺'];
SCENES.forEach((n,h)=>$('sceneHour').add(new Option(String(h).padStart(2,'0')+':00 '+n,h)));
$('sceneHour').value=new Date().getHours();
$('playScene').onclick=()=>set({scene:$('sceneHour').value});
$('annName').oninput=()=>clipB($('annName'),31);
async function loadAnniv(){
 const a=await (await fetch('/api/anniv')).json();
 $('annDays').value=a.days;
 const box=$('annList');box.textContent='';
 for(const it of a.items){
  const r=document.createElement('div');r.className='row';
  const t=document.createElement('span');
  t.textContent=(it.lunar?'農曆 ':'')+it.m+'/'+it.d+(it.y?' ('+it.y+' 起)':'')+'　'+it.name;
  const b=document.createElement('button');b.textContent='刪除';
  b.onclick=async()=>{await fetch('/api/anniv',{method:'POST',body:new URLSearchParams({del:it.i})});loadAnniv();};
  r.append(t,b);box.append(r);
 }
}
$('annAdd').onclick=async()=>{
 const p={m:$('annM').value,d:$('annD').value,name:$('annName').value,lunar:$('annLunar').checked?1:0};
 if($('annY').value)p.y=$('annY').value;
 const r=await fetch('/api/anniv',{method:'POST',body:new URLSearchParams(p)});
 if(r.status==409)return alert('已經有 8 筆，請先刪除一筆');
 if(!r.ok)return alert('請輸入正確的月、日與名稱');
 for(const k of ['annM','annD','annY','annName'])$(k).value='';
 loadAnniv();
};
$('annDays').onchange=async e=>{await fetch('/api/anniv',{method:'POST',body:new URLSearchParams({days:e.target.value})});};
load();loadAnniv();setInterval(load,2000);
</script></body></html>)HTML";
