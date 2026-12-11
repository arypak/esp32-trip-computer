// ESP32 Trip Computer - https://github.com/arypak/esp32-trip-computer
// Copyright (C) 2026 Arda
// SPDX-License-Identifier: GPL-3.0-or-later

// Surus grafigi sayfasi (kayit.ino: GET /kayit/grafik?no=N[&us=1]). Sayfa sabit; telefon ham kaydi
// /kayit/ham?no=N ile ikili indirir (baslik 32 + satir 39 bayt: KayitBaslik / KayitSatir, little-endian) ve
// kendisi cizer: internet gerekmez, TRIP agina bagli telefonda da calisir. Ozetin kurallari kayit.ino
// kayitOzetHesapla ile ayni: satirlar arasi 0..2 sn ise yol (hiz >= 2 km/h) ve yakit toplanir.
// Grafik her piksel sutununda en kucuk ve en buyuk degeri cizer: sicramalar seyreltmede kaybolmaz.
// Masada denemek: araclar/grafik_deneme.py bu dosyadaki sayfayi sahte bir kayitla Mac'te sunar.
#pragma once

static const char GRAFIK_HTML[] PROGMEM = R"SAYFA(<!DOCTYPE html><html lang=tr><head><meta charset=utf-8>
<meta name=viewport content="width=device-width,initial-scale=1"><title>Sürüş grafiği</title><style>
body{font-family:-apple-system,"Segoe UI",sans-serif;background:#0b0d10;color:#eee;margin:0 auto;padding:10px 14px 30px;max-width:760px}
a{color:#4a9eff}h2{font-size:19px;margin:4px 0 2px}h3{font-size:15px;margin:18px 0 6px;color:#c8ced5}
.alt{color:#8a929b;font-size:13px}p{color:#8a929b;font-size:13px}
.oz{display:grid;grid-template-columns:repeat(auto-fill,minmax(104px,1fr));gap:7px;margin:12px 0}
.oz div{background:#15191d;border-radius:10px;padding:7px 10px}
.oz span{display:block;color:#8a929b;font-size:10.5px;letter-spacing:.05em}.oz b{font-size:17px;font-weight:600}
.ch{display:flex;flex-wrap:wrap;gap:6px;margin:8px 0}
.ch button{background:#15191d;color:#8a929b;border:1px solid #2a3038;border-radius:15px;padding:6px 11px;font-size:13px}
.ch button.on{color:#eee;border-color:var(--r)}
.g{background:#15191d;border-radius:12px;margin:7px 0;overflow:hidden}
canvas{display:block;width:100%;touch-action:pan-y}
#im{position:sticky;top:0;background:rgba(11,13,16,.94);padding:8px 2px;font-size:14px;z-index:2;min-height:20px}
</style></head><body>
<p><a href="/kayit">&larr; Kayıtlar</a></p>
<h2 id=bs>Sürüş</h2><div class=alt id=alt>Yükleniyor…</div>
<div class=oz id=oz></div>
<div id=im>Grafiğe ya da ize dokun: o anki değerler</div>
<div class=ch id=ch></div>
<div id=gr></div>
<h3>GPS izi</h3><div class=g><canvas id=iz></canvas></div>
<p id=in></p>
<script>
"use strict";
const q=new URLSearchParams(location.search),NO=q.get("no")|0,US=q.get("us")=="1",$=i=>document.getElementById(i);
const KM=US?0.621371:1,KMB=US?"mph":"km/h",MB=US?"mi":"km",SB=US?"°F":"°C",LB=US?"gal":"L";
const sic=v=>US?v*1.8+32:v,lt=v=>US?v*0.264172:v,p2=v=>String(v).padStart(2,"0");
const fx=(v,d)=>{const s=v.toFixed(d);return US?s:s.replace(".",",")};
const zs=s=>{s=Math.max(0,Math.floor(s+1e-6));const h=s/3600|0,m=(s/60|0)%60,x=s%60;return(h?h+":"+p2(m):m)+":"+p2(x)};
let D=null,SEC=-1,IZ=null,bek=0;
const SL=46,SR=10,ST=20,SB2=18,GH=120;
const K=[
{a:"Devir",b:"rpm",r:"#ff5a5f",f:i=>D.rpm[i],z:1,d:0,on:1},
{a:"Hız",b:KMB,r:"#4a9eff",f:i=>D.hiz[i]*KM,z:1,d:0,on:1},
{a:"CLT",b:SB,r:"#ffb020",f:i=>sic(D.clt[i]),d:0,on:1},
{a:"MAP",b:"kPa",r:"#b47cff",f:i=>D.map[i],d:0},
{a:"TPS",b:"%",r:"#3ddc97",f:i=>D.tps[i],z:1,d:0},
{a:"IAT",b:SB,r:"#ff8a3d",f:i=>sic(D.iat[i]),d:0},
{a:"Akü",b:"V",r:"#d7dbe0",f:i=>D.aku[i],d:1},
{a:"Avans",b:"°",r:"#5ce1e6",f:i=>D.av[i],d:1},
{a:"Yakıt",b:US?"gal/h":"L/h",r:"#9be15d",f:i=>lt(D.yk[i]),z:1,d:1}];

function coz(buf){
 const v=new DataView(buf);
 if(buf.byteLength<32||String.fromCharCode(v.getUint8(0),v.getUint8(1),v.getUint8(2),v.getUint8(3))!="SRK1")throw"tanınmayan kayıt";
 const sb=v.getUint8(5),n=sb?Math.max(0,Math.floor((buf.byteLength-32)/sb)):0,F=()=>new Float32Array(n);
 const d={n,demo:v.getUint8(6),zv:v.getUint8(7),yil:v.getUint16(8,1),ay:v.getUint8(10),gun:v.getUint8(11),sa:v.getUint8(12),
  dk:v.getUint8(13),sn:v.getUint8(14),zms:v.getUint32(15,1),parca:v.getUint8(19),t:F(),rpm:F(),map:F(),clt:F(),iat:F(),tps:F(),
  aku:F(),av:F(),yk:F(),hiz:F(),lat:new Float64Array(n),lon:new Float64Array(n)};
 for(let i=0,o=32;i<n;i++,o+=sb){
  d.t[i]=v.getUint32(o,1)/1e3;d.rpm[i]=v.getUint16(o+4,1);d.map[i]=v.getUint16(o+6,1)/10;d.clt[i]=v.getInt16(o+8,1);
  d.iat[i]=v.getInt8(o+10);d.tps[i]=v.getUint8(o+11);d.aku[i]=v.getUint8(o+12)/10;d.av[i]=v.getInt16(o+17,1)/10;
  const y=v.getUint16(o+24,1),h=v.getUint16(o+26,1),la=v.getInt32(o+28,1),lo=v.getInt32(o+32,1);
  d.yk[i]=y==65535?NaN:y/100;d.hiz[i]=h==65535?NaN:h/10;d.lat[i]=la||lo?la/1e7:NaN;d.lon[i]=la||lo?lo/1e7:NaN}
 return d}

// Turkiye saati (UTC+3): kayit basindan t sn sonrasi; saat yoksa null
function saat(t){if(!D.zv)return null;return new Date(Date.UTC(D.yil,D.ay-1,D.gun,D.sa,D.dk,D.sn)-D.zms+t*1e3+3*3600e3)}

function ozet(){
 let km=0,L=0,mr=0,mh=-1,mc=-1e9,mm=0;
 for(let i=0;i<D.n;i++){
  if(i){const dt=(D.t[i]-D.t[i-1])*1e3;if(dt>0&&dt<=2000){if(D.hiz[i]>=2)km+=D.hiz[i]*dt/3.6e6;if(D.yk[i]>=0)L+=D.yk[i]*dt/3.6e6}}
  if(D.rpm[i]>mr)mr=D.rpm[i];if(D.hiz[i]>mh)mh=D.hiz[i];if(D.clt[i]>mc)mc=D.clt[i];if(D.map[i]>mm)mm=D.map[i]}
 const sure=D.t[D.n-1],a=[["SÜRE",zs(sure)]];
 if(mh>=0){a.push(["MESAFE",fx(km*KM,1)+" "+MB]);if(sure>=60&&km>0)a.push(["ORT. HIZ",fx(km/(sure/3600)*KM,0)+" "+KMB]);
  a.push(["EN YÜKSEK HIZ",fx(mh*KM,0)+" "+KMB])}
 a.push(["EN YÜKSEK DEVİR",mr+" rpm"],["EN YÜKSEK CLT",fx(sic(mc),0)+" "+SB]);
 if(mm>106)a.push(["EN YÜKSEK BOOST",US?fx((mm-101.3)*0.145038,1)+" psi":fx((mm-101.3)/100,2)+" bar"]);
 if(L>0){a.push(["YAKIT",fx(lt(L),L<10?2:1)+" "+LB]);
  if(km>=1)a.push(["TÜKETİM",US?fx(km*0.621371/(L*0.264172),1)+" MPG":fx(L/km*100,1)+" L/100"])}
 $("oz").innerHTML=a.map(x=>"<div><span>"+x[0]+"</span><b>"+x[1]+"</b></div>").join("")}

function baslik(){
 $("bs").textContent="Sürüş "+String(NO).padStart(5,"0")+(D.parca?" (devam)":"")+(D.demo?" (demo)":"");
 const s=saat(0);
 $("alt").textContent=(s?p2(s.getUTCDate())+"."+p2(s.getUTCMonth()+1)+"."+s.getUTCFullYear()+" "+p2(s.getUTCHours())+":"+p2(s.getUTCMinutes()):"saat yok")+
  " · "+(D.n>=600?Math.round(D.n/600)+" dk kayıt":D.n+" satır");
 const u="/kayit/indir?no="+NO+"&bicim=";
 $("in").innerHTML="İndir: <a href='"+u+"csv'>Excel</a> · <a href='"+u+"msl'>MegaLogViewer</a>"+
  (IZ?" · <a href='"+u+"gpx'>GPX</a> (izi harita uygulamasında açmak için)":"")}

function kur(){
 for(const k of K){
  const b=document.createElement("button");b.textContent=k.a;b.style.setProperty("--r",k.r);b.className=k.on?"on":"";
  const w=document.createElement("div");w.className="g";const c=document.createElement("canvas");w.appendChild(c);
  if(!k.on)w.style.display="none";
  b.onclick=()=>{k.on=!k.on;b.className=k.on?"on":"";w.style.display=k.on?"":"none";k.yol=null;hepsi()};
  $("ch").appendChild(b);$("gr").appendChild(w);k.g=c;
  let mn=Infinity,mx=-Infinity;for(let i=0;i<D.n;i++){const v=k.f(i);if(v<mn)mn=v;if(v>mx)mx=v}
  if(mn>mx){mn=0;mx=1;k.bos=1}
  if(k.z&&mn>0)mn=0;if(mx-mn<1e-6){mx+=1;if(!k.z)mn-=1}
  const s=Math.pow(10,Math.floor(Math.log10(mx-mn)))/5;k.mx=Math.ceil(mx*1.02/s)*s;k.mn=Math.floor(mn/s)*s;
  c.addEventListener("pointerdown",e=>zSec(e,c));c.addEventListener("pointermove",e=>zSec(e,c))}}

// Grafik cizgisi Path2D olarak bir kez (genislik degisince yeniden); imlec her seferinde ustune
function cizG(k){
 const c=k.g,dpr=devicePixelRatio||1,W=c.clientWidth||600;
 if(c.width!=Math.round(W*dpr)){c.width=Math.round(W*dpr);c.height=Math.round(GH*dpr);c.style.height=GH+"px";k.yol=null}
 const x=c.getContext("2d"),pw=W-SL-SR,ph=GH-ST-SB2,t0=D.t[0],tt=(D.t[D.n-1]-t0)||1;
 const X=t=>SL+(t-t0)/tt*pw,Y=v=>ST+ph-(v-k.mn)/(k.mx-k.mn)*ph;
 x.setTransform(dpr,0,0,dpr,0,0);x.clearRect(0,0,W,GH);
 x.font="600 12px -apple-system,sans-serif";x.fillStyle=k.r;x.textAlign="left";x.fillText(k.a+" ("+k.b+")",SL,13);
 x.font="11px -apple-system,sans-serif";x.fillStyle="#8a929b";x.textAlign="right";
 x.fillText(fx(k.mx,k.d),SL-5,ST+8);x.fillText(fx(k.mn,k.d),SL-5,ST+ph);
 x.textAlign="center";const ad=[10,30,60,120,300,600,900,1800,3600,7200].find(a=>tt/a<=6)||14400;
 for(let s=Math.ceil(t0/ad)*ad;s<=t0+tt;s+=ad)x.fillText(zs(s),Math.min(Math.max(X(s),SL+12),SL+pw-12),GH-4);
 x.strokeStyle="#232a31";x.lineWidth=1;x.beginPath();x.moveTo(SL,ST+.5);x.lineTo(SL+pw,ST+.5);
 x.moveTo(SL,ST+ph+.5);x.lineTo(SL+pw,ST+ph+.5);x.stroke();
 if(k.bos){x.fillStyle="#8a929b";x.textAlign="left";x.fillText("veri yok",SL+8,ST+ph/2+4);return}
 if(!k.yol){
  const y=new Path2D();let i=0,ac=0;
  for(let px=0;px<pw;px++){
   const te=t0+(px+1)/pw*tt;let lo=Infinity,hi=-Infinity,say=0;
   while(i<D.n&&D.t[i]<=te){const v=k.f(i);if(v<lo)lo=v;if(v>hi)hi=v;i++;say++}
   if(!say)continue;if(hi<lo){ac=0;continue}
   if(!ac){y.moveTo(SL+px,Y(hi));ac=1}else y.lineTo(SL+px,Y(hi));if(lo<hi)y.lineTo(SL+px,Y(lo))}
  k.yol=y}
 x.strokeStyle=k.r;x.lineWidth=1.4;x.lineJoin="round";x.stroke(k.yol);
 if(SEC>=0){const sx=X(D.t[SEC]);x.strokeStyle="rgba(255,255,255,.55)";x.lineWidth=1;x.beginPath();x.moveTo(sx+.5,ST);
  x.lineTo(sx+.5,ST+ph);x.stroke();const v=k.f(SEC);if(v==v){x.fillStyle=k.r;x.beginPath();x.arc(sx,Y(v),3.5,0,7);x.fill()}}}

function izHazirla(){
 let la=0,n=0;for(let i=0;i<D.n;i++)if(D.lat[i]==D.lat[i]){la+=D.lat[i];n++}
 if(n<2)return null;const cs=Math.cos(la/n*Math.PI/180);
 let x0=Infinity,x1=-Infinity,y0=Infinity,y1=-Infinity,mh=1;
 for(let i=0;i<D.n;i++){if(D.hiz[i]>mh)mh=D.hiz[i];if(D.lat[i]!=D.lat[i])continue;const X=D.lon[i]*cs,Y=D.lat[i];
  if(X<x0)x0=X;if(X>x1)x1=X;if(Y<y0)y0=Y;if(Y>y1)y1=Y}
 return{cs,x0,x1,y0,y1,mh}}

// Iz: hiza gore 12 renk kovasi (mavi yavas, kirmizi hizli), her kova bir Path2D; olcek cubugu
function cizIz(){
 const c=$("iz"),dpr=devicePixelRatio||1,W=c.clientWidth||600,Hh=IZ?Math.round(Math.min(440,Math.max(220,W*.7))):48;
 if(c.width!=Math.round(W*dpr)||c.height!=Math.round(Hh*dpr)){c.width=Math.round(W*dpr);c.height=Math.round(Hh*dpr);
  c.style.height=Hh+"px";if(IZ)IZ.kova=null}
 const x=c.getContext("2d");x.setTransform(dpr,0,0,dpr,0,0);x.clearRect(0,0,W,Hh);
 if(!IZ){x.fillStyle="#8a929b";x.font="13px -apple-system,sans-serif";x.textAlign="left";x.fillText("Bu kayıtta GPS konumu yok",16,29);return}
 if(!IZ.kova){
  const P=18,dx=(IZ.x1-IZ.x0)||1e-6,dy=(IZ.y1-IZ.y0)||1e-6,s=Math.min((W-2*P)/dx,(Hh-2*P)/dy),ox=(W-dx*s)/2,oy=(Hh-dy*s)/2;
  IZ.PX=i=>ox+(D.lon[i]*IZ.cs-IZ.x0)*s;IZ.PY=i=>Hh-oy-(D.lat[i]-IZ.y0)*s;IZ.s=s;
  IZ.kova=[];for(let j=0;j<12;j++)IZ.kova.push(new Path2D());IZ.pts=[];
  let px=NaN,py=NaN;
  for(let i=0;i<D.n;i++){
   if(D.lat[i]!=D.lat[i]){px=NaN;continue}const X=IZ.PX(i),Y=IZ.PY(i);
   if(px==px&&Math.abs(X-px)+Math.abs(Y-py)<1.5)continue;
   if(px==px){const h=D.hiz[i]==D.hiz[i]?D.hiz[i]:0,j=Math.min(11,Math.floor(h/IZ.mh*12));IZ.kova[j].moveTo(px,py);IZ.kova[j].lineTo(X,Y)}
   px=X;py=Y;IZ.pts.push(i)}}
 x.lineWidth=3;x.lineCap="round";
 for(let j=0;j<12;j++){x.strokeStyle="hsl("+(210-210*j/11)+",85%,55%)";x.stroke(IZ.kova[j])}
 const a=IZ.pts[0],b=IZ.pts[IZ.pts.length-1];nokta(x,IZ.PX(a),IZ.PY(a),"#3ddc97");nokta(x,IZ.PX(b),IZ.PY(b),"#ff5a5f");
 const mpp=111320/IZ.s,hd=mpp*W*.25,ad=(US?[30.48,60.96,152.4,304.8,804.67,1609.34,3218.69,8046.72,16093.4,32186.9,80467.2]:
  [20,50,100,200,500,1e3,2e3,5e3,1e4,2e4,5e4,1e5]).filter(v=>v<=hd).pop()||(US?30.48:20),L=ad/mpp;
 x.strokeStyle="#c8ced5";x.lineWidth=2;x.lineCap="butt";x.beginPath();x.moveTo(14,Hh-14);x.lineTo(14+L,Hh-14);x.stroke();
 x.fillStyle="#c8ced5";x.font="11px -apple-system,sans-serif";x.textAlign="left";
 x.fillText(US?(ad>=800?+(ad/1609.34).toFixed(1)+" mi":Math.round(ad*3.28084)+" ft"):(ad>=1e3?ad/1e3+" km":ad+" m"),14,Hh-20);
 if(SEC>=0&&D.lat[SEC]==D.lat[SEC])nokta(x,IZ.PX(SEC),IZ.PY(SEC),"#fff",1)}
function nokta(x,X,Y,r,h){x.fillStyle=r;x.beginPath();x.arc(X,Y,h?6:5,0,7);x.fill();if(h){x.strokeStyle="#0b0d10";x.lineWidth=2;x.stroke()}}

function sec(i){if(i==SEC)return;SEC=i;hepsi();oku()}
function zSec(e,c){
 const r=c.getBoundingClientRect(),pw=r.width-SL-SR,t=D.t[0]+(e.clientX-r.left-SL)/pw*(D.t[D.n-1]-D.t[0]);
 let lo=0,hi=D.n-1;while(lo<hi){const m=(lo+hi)>>1;if(D.t[m]<t)lo=m+1;else hi=m}sec(lo)}
function izSec(e){
 if(!IZ||!IZ.pts)return;const r=$("iz").getBoundingClientRect(),X=e.clientX-r.left,Y=e.clientY-r.top;let b=-1,bd=900;
 for(const i of IZ.pts){const d=(IZ.PX(i)-X)**2+(IZ.PY(i)-Y)**2;if(d<bd){bd=d;b=i}}if(b>=0)sec(b)}
function oku(){
 let s="<b>"+zs(D.t[SEC])+"</b>";const c=saat(D.t[SEC]);
 if(c)s+=" ("+p2(c.getUTCHours())+":"+p2(c.getUTCMinutes())+":"+p2(c.getUTCSeconds())+")";
 for(const k of K)if(k.on){const v=k.f(SEC);s+=" · <span style='color:"+k.r+"'>"+(v==v?fx(v,k.d):"–")+" "+k.b+"</span>"}
 $("im").innerHTML=s}
function hepsi(){if(bek)return;bek=1;requestAnimationFrame(()=>{bek=0;for(const k of K)if(k.on)cizG(k);cizIz()})}
addEventListener("resize",()=>{for(const k of K)k.yol=null;if(IZ)IZ.kova=null;hepsi()});
$("iz").addEventListener("pointerdown",izSec);$("iz").addEventListener("pointermove",izSec);

const xh=new XMLHttpRequest();xh.open("GET","/kayit/ham?no="+NO);xh.responseType="arraybuffer";
xh.onprogress=e=>{$("alt").textContent="Yükleniyor… "+(e.loaded/1024|0)+" KB"+(e.total?" / "+(e.total/1024|0)+" KB":"")};
xh.onerror=()=>{$("alt").textContent="Bağlantı hatası"};
xh.onload=()=>{
 if(xh.status!=200){$("alt").textContent="Kayıt alınamadı ("+xh.status+")";return}
 try{D=coz(xh.response)}catch(e){$("alt").textContent="Hata: "+e;return}
 if(D.n<2){$("alt").textContent="Kayıt boş";return}
 IZ=izHazirla();baslik();ozet();kur();hepsi()};
xh.send();
</script></body></html>
)SAYFA";
