// The whole web page: HTML, CSS and JavaScript inline, no external files, works offline.
#pragma once
static const char WEB_PAGE[] = R"HTML(<!doctype html>
<html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>ODID Detector</title>
<style>
:root{--bg:#0f1418;--panel:#182027;--line:#2a3640;--text:#e6edf2;--muted:#8a9aa6;--accent:#4fb3ff;--ok:#4cd07d;--warn:#f0b43c;--bad:#ff5a5a}
@media (prefers-color-scheme:light){:root{--bg:#f3f5f7;--panel:#fff;--line:#d8dee4;--text:#18202a;--muted:#5d6b78;--accent:#0a72c2;--ok:#1d8f4e;--warn:#a86b00;--bad:#c62828}}
*{box-sizing:border-box}body{margin:0;background:var(--bg);color:var(--text);font:15px/1.4 system-ui,-apple-system,Segoe UI,Roboto,sans-serif}
header{position:sticky;top:0;background:var(--panel);border-bottom:1px solid var(--line);padding:10px 16px;z-index:2}
h1{font-size:18px;margin:0 0 4px}.stats{display:flex;flex-wrap:wrap;gap:6px 14px;color:var(--muted);font-size:13px}
.stats b{color:var(--text);font-variant-numeric:tabular-nums}
main{max-width:1100px;margin:0 auto;padding:12px 16px;display:grid;gap:12px;grid-template-columns:1fr}
@media (min-width:900px){main{grid-template-columns:minmax(0,1fr) 380px}#plotbox{grid-column:2;grid-row:1/span 9;position:sticky;top:80px;align-self:start}}
.panel{background:var(--panel);border:1px solid var(--line);border-radius:10px;padding:12px}
.banner{display:none;background:var(--bad);color:#fff;padding:8px 16px;font-weight:600}
.card h2{font-size:16px;margin:0;word-break:break-all}.sub{color:var(--muted);font-size:13px;margin:2px 0 8px}
.tags{display:flex;flex-wrap:wrap;gap:6px;margin-bottom:8px}.tag{border:1px solid var(--line);border-radius:99px;padding:1px 8px;font-size:12px}
.tag.st-airborne{border-color:var(--accent);color:var(--accent)}.tag.st-emergency,.tag.st-remote_id_system_failure{background:var(--bad);color:#fff;border-color:var(--bad)}
.tag.st-ground{border-color:var(--ok);color:var(--ok)}
dl{display:grid;grid-template-columns:max-content 1fr;gap:3px 12px;margin:0;font-size:14px}dt{color:var(--muted)}dd{margin:0;font-variant-numeric:tabular-nums;word-break:break-word}
.sec{grid-column:1/-1;margin-top:6px;font-weight:600;font-size:13px;color:var(--accent);border-top:1px solid var(--line);padding-top:6px}
a{color:var(--accent)}.empty{color:var(--muted);text-align:center;padding:30px 10px}
canvas{width:100%;aspect-ratio:1;display:block;border-radius:8px;background:var(--bg)}
.legend{font-size:12px;color:var(--muted);margin-top:6px}
footer{color:var(--muted);font-size:12px;text-align:center;padding:16px}
.old{opacity:.55}
</style></head><body>
<div class="banner" id="lost">Connection to the detector lost, retrying…</div>
<header><h1>Open Drone ID detector</h1>
<div class="stats"><span>Drones <b id="n">0</b>/<b id="max">16</b></span><span>Uptime <b id="up">–</b></span>
<span>BT4 <b id="c_bt4">0</b></span><span>BT5 <b id="c_bt5">0</b></span><span>Wi-Fi beacon <b id="c_wb">0</b></span><span>NAN <b id="c_nan">0</b></span><span>Dropped <b id="c_drop">0</b></span><span title="All Wi-Fi management frames and BLE adverts heard, Remote ID or not">Heard: Wi-Fi <b id="c_wf">0</b> · BLE <b id="c_ba">0</b></span></div></header>
<main><section id="plotbox" class="panel"><canvas id="plot" width="600" height="600"></canvas>
<div class="legend">● drone (line = heading) &nbsp; ■ pilot &nbsp; north is up. No map: the detector has no internet.</div></section>
<div id="list"><div class="panel empty">Listening for Remote ID on Bluetooth and Wi-Fi channel 6…</div></div></main>
<footer>Live only. Nothing is stored. Operator ID and pilot position are personal data (GDPR/AVG): use them only for their intended purpose.</footer>
<script>
const $=id=>document.getElementById(id);
const esc=s=>String(s).replace(/[&<>"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]));
const v=(x,unit='',dec=1)=>x===null||x===undefined?'–':(typeof x==='number'?x.toFixed(dec):esc(x))+(unit?' '+unit:'');
const T={wifi_beacon:'Wi-Fi beacon',nan:'Wi-Fi NAN',bt4:'BT4',bt5:'BT5 LR'};
const nice=s=>s===null||s===undefined?'–':esc(String(s).replace(/_/g,' '));
function dist(a1,o1,a2,o2){const R=6371e3,r=Math.PI/180,da=(a2-a1)*r,dn=(o2-o1)*r;const h=Math.sin(da/2)**2+Math.cos(a1*r)*Math.cos(a2*r)*Math.sin(dn/2)**2;return 2*R*Math.asin(Math.sqrt(h));}
function fmtDur(s){s=Math.round(s);if(s<60)return s+' s';if(s<3600)return Math.floor(s/60)+' min '+(s%60)+' s';return Math.floor(s/3600)+' h '+Math.floor(s%3600/60)+' min';}
function card(d){
  const id=d.id||('MAC '+d.mac);
  const hasPos=d.lat!==null, hasPilot=d.pilot_lat!==null;
  const dp=hasPos&&hasPilot?dist(d.lat,d.lon,d.pilot_lat,d.pilot_lon):null;
  const osm=hasPos?`<a href="https://www.openstreetmap.org/?mlat=${d.lat}&mlon=${d.lon}#map=17/${d.lat}/${d.lon}" target="_blank" rel="noopener">Open drone in OpenStreetMap</a>`:'';
  const osmP=hasPilot?` · <a href="https://www.openstreetmap.org/?mlat=${d.pilot_lat}&mlon=${d.pilot_lon}#map=17/${d.pilot_lat}/${d.pilot_lon}" target="_blank" rel="noopener">pilot</a>`:'';
  const ids=(d.ids||[]).map(i=>`<dt>${nice(i.type)}</dt><dd>${esc(i.id)}</dd>`).join('');
  return `<div class="panel card ${d.last_seen_s>10&&d.status!=='emergency'?'old':''}">
  <h2>${esc(id)}</h2><div class="sub">${nice(d.ua_type)} · ${d.id?nice(d.id_type):'Basic ID not received yet'}</div>
  <div class="tags"><span class="tag st-${esc(d.status||'none')}">${nice(d.status||'no location yet')}</span>
  ${(d.transports||[]).map(t=>`<span class="tag">${T[t]||t}</span>`).join('')}
  <span class="tag">${d.rssi} dBm</span><span class="tag">seen ${d.last_seen_s} s ago</span></div>
  <dl>
  <div class="sec">Drone position</div>
  <dt>Latitude, longitude</dt><dd>${hasPos?d.lat.toFixed(6)+', '+d.lon.toFixed(6):'–'}</dd>
  <dt>Height</dt><dd>${v(d.height_m,'m')} ${d.height_m!==null?'above '+nice(d.height_ref):''}</dd>
  <dt>Altitude (GPS / baro)</dt><dd>${v(d.alt_geo_m,'m')} / ${v(d.alt_baro_m,'m')}</dd>
  <dt>Speed</dt><dd>${v(d.speed_ms,'m/s')} ${d.speed_ms!==null?'('+(d.speed_ms*3.6).toFixed(0)+' km/h)':''}</dd>
  <dt>Vertical speed</dt><dd>${v(d.vspeed_ms,'m/s')}</dd>
  <dt>Direction</dt><dd>${v(d.direction_deg,'°',0)}</dd>
  <dt>Position age</dt><dd>${v(d.loc_age_s,'s',0)}</dd>
  <div class="sec">Pilot</div>
  <dt>Pilot position</dt><dd>${hasPilot?d.pilot_lat.toFixed(6)+', '+d.pilot_lon.toFixed(6):'–'} ${d.operator_location_type?'('+nice(d.operator_location_type)+')':''}</dd>
  <dt>Pilot altitude</dt><dd>${v(d.pilot_alt_m,'m')}</dd>
  <dt>Drone to pilot</dt><dd>${dp===null?'–':dp<1000?dp.toFixed(0)+' m':(dp/1000).toFixed(2)+' km'}</dd>
  <dt>Operator ID</dt><dd>${v(d.operator_id)}</dd>
  <div class="sec">Identity and class</div>
  ${ids||'<dt>Basic ID</dt><dd>–</dd>'}
  <dt>EU category / class</dt><dd>${nice(d.eu_category)} / ${d.eu_class?esc(d.eu_class):'–'}</dd>
  <dt>Self-ID</dt><dd>${v(d.self_id)} ${d.self_id_type&&d.self_id_type!=='text'?'('+nice(d.self_id_type)+')':''}</dd>
  <dt>Operating area</dt><dd>${d.area_count===null?'–':`${d.area_count} × radius ${d.area_radius_m} m, ceiling ${v(d.ceiling_m,'m')}, floor ${v(d.floor_m,'m')}`}</dd>
  <dt>Authentication</dt><dd>${d.auth?'present ('+d.auth_pages+' page'+(d.auth_pages>1?'s':'')+')':'none'}</dd>
  <div class="sec">Radio</div>
  <dt>MAC</dt><dd>${esc(d.mac)}</dd><dt>Last via</dt><dd>${T[d.last_transport]||'–'}</dd>
  <dt>Messages</dt><dd>${d.msgs}</dd><dt>First seen</dt><dd>${fmtDur(d.first_seen_s)} ago</dd>
  </dl><p>${osm}${osmP}</p></div>`;
}
function plot(drones){
  const c=$('plot'),g=c.getContext('2d'),W=c.width,cs=getComputedStyle(document.documentElement);
  const col=n=>cs.getPropertyValue(n).trim();
  g.clearRect(0,0,W,W);
  const pts=[];drones.forEach(d=>{if(d.lat!==null)pts.push([d.lat,d.lon]);if(d.pilot_lat!==null)pts.push([d.pilot_lat,d.pilot_lon]);});
  g.fillStyle=col('--muted');g.font='22px system-ui';g.textAlign='center';
  if(!pts.length){g.fillText('No positions yet',W/2,W/2);return;}
  const lat0=pts.reduce((a,p)=>a+p[0],0)/pts.length,lon0=pts.reduce((a,p)=>a+p[1],0)/pts.length;
  const kx=111320*Math.cos(lat0*Math.PI/180),ky=110540;
  const xy=(la,lo)=>[(lo-lon0)*kx,(la-lat0)*ky];
  let span=50;pts.forEach(p=>{const [x,y]=xy(p[0],p[1]);span=Math.max(span,Math.abs(x)*3,Math.abs(y)*3);});
  const s=W/span,P=(la,lo)=>{const [x,y]=xy(la,lo);return [W/2+x*s,W/2-y*s];};
  g.strokeStyle=col('--line');g.lineWidth=1;for(let i=1;i<4;i++){g.beginPath();g.arc(W/2,W/2,i*W/8,0,7);g.stroke();}
  g.fillStyle=col('--muted');g.fillText('N',W/2,24);
  const colors=['#4fb3ff','#f0b43c','#c77dff','#4cd07d','#ff8a5a','#5ad1d1'];
  drones.forEach((d,i)=>{const cl=d.status==='emergency'?col('--bad'):colors[i%colors.length];g.strokeStyle=cl;g.fillStyle=cl;g.lineWidth=2;
    let dpos=d.lat!==null?P(d.lat,d.lon):null,ppos=d.pilot_lat!==null?P(d.pilot_lat,d.pilot_lon):null;
    if(dpos&&ppos){g.setLineDash([6,6]);g.beginPath();g.moveTo(...dpos);g.lineTo(...ppos);g.stroke();g.setLineDash([]);}
    if(ppos){g.fillRect(ppos[0]-7,ppos[1]-7,14,14);}
    if(dpos){g.beginPath();g.arc(dpos[0],dpos[1],9,0,7);g.fill();
      if(d.direction_deg!==null){const a=d.direction_deg*Math.PI/180;g.beginPath();g.moveTo(...dpos);g.lineTo(dpos[0]+Math.sin(a)*30,dpos[1]-Math.cos(a)*30);g.stroke();}
      g.font='18px system-ui';const lbl=(d.id||d.mac).slice(-8),right=dpos[0]>W*0.6;g.textAlign=right?'right':'left';g.fillText(lbl,dpos[0]+(right?-12:12),Math.max(20,dpos[1]-12));}
  });
  // scale bar
  const nice10=x=>{const p=10**Math.floor(Math.log10(x));return [1,2,5,10].map(m=>m*p).filter(m=>m<=x).pop();};
  const m=nice10(span/4),px=m*s;g.strokeStyle=col('--text');g.fillStyle=col('--text');g.lineWidth=3;
  g.beginPath();g.moveTo(20,W-20);g.lineTo(20+px,W-20);g.stroke();g.textAlign='left';g.font='18px system-ui';
  g.fillText(m>=1000?(m/1000)+' km':m+' m',20,W-30);
}
let last=null;
async function poll(){
  try{
    const r=await fetch('/api/drones',{cache:'no-store'});const j=await r.json();last=j;$('lost').style.display='none';
    $('n').textContent=j.drones.length;$('max').textContent=j.max_drones;$('up').textContent=fmtDur(j.uptime_s);
    $('c_bt4').textContent=j.counts.bt4;$('c_bt5').textContent=j.counts.bt5;$('c_wb').textContent=j.counts.wifi_beacon;$('c_nan').textContent=j.counts.nan;$('c_drop').textContent=j.counts.dropped;$('c_wf').textContent=j.counts.wifi_frames;$('c_ba').textContent=j.counts.ble_adverts;
    const ds=j.drones.sort((a,b)=>a.last_seen_s-b.last_seen_s||a.uid-b.uid);
    $('list').innerHTML=ds.length?ds.map(card).join(''):'<div class="panel empty">Listening for Remote ID on Bluetooth and Wi-Fi channel 6…<br>No drones in range.</div>';
    plot(ds);
  }catch(e){$('lost').style.display='block';}
  setTimeout(poll,1000);
}
poll();
</script></body></html>)HTML";
