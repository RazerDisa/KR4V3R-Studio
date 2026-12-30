// KR4V3R · Canvas 2D reference. Logical width 640. No external assets.
const ChatArt=(()=>{
const themes={
glass:['Стекло','#b7f4ff'],aurora:['Северное сияние','#7cffdf'],manga:['Манга','#fff44c'],console:['Терминал','#8cfb93'],sakura:['Сакура','#ffb9cf'],lunar:['Лунное золото','#ffdc90'],arcade:['Аркада','#ff98e6'],paper:['Блокнот','#294576'],ember:['Пламя','#ffb66c'],ocean:['Океан','#84faff'],minimal:['Минимализм','#f3f5ff'],berry:['Ягодный джем','#a52650'],cyber:['Киберпанк','#e7ff36'],broadcast:['Спорт','#cbff50']}
function draw(c,key,m,measure=false){
if(!Object.hasOwn(themes,key))throw Error(key)
c.save()
const a=themes[key][1],white='#fff',gold='#ffd890',ink='#161328',pink='#ff4978',light=['manga','paper','berry'].includes(key),body=light?ink:'#fcfdff',mono=key==='console'||key==='arcade',family=mono?'"Liberation Mono",monospace':'"Liberation Sans",Arial,sans-serif'
function font(s,b=false,f=family){c.font=(b?'bold ':'')+s+'px '+f}
function text(t,x,y,col,s,b=false,f){font(s,b,f);c.fillStyle=col;c.fillText(t,x,y)}
function width(t){return c.measureText(t).width}
function path(fill,stroke,l=1.6){if(fill){c.fillStyle=fill;c.fill()}if(stroke){c.lineWidth=l;c.strokeStyle=stroke;c.stroke()}}
function rect(x,y,w,h,r,f,s,l){c.beginPath();c.roundRect(x,y,w,h,r);path(f,s,l)}
function oval(x,y,r,f,s,l=1.5,ry=r,rot=0){c.beginPath();c.ellipse(x,y,r,ry,rot,0,Math.PI*2);path(f,s,l)}
function poly(p,f,s,l){c.beginPath();for(let i=0;i<p.length;i+=2)i?c.lineTo(p[i],p[i+1]):c.moveTo(...p.slice(0,2));if(f)c.closePath();path(f,s,l)}
function grad(x,y,X,Y,...colors){let g=c.createLinearGradient(x,y,X,Y);colors.forEach((v,i)=>g.addColorStop(i/(colors.length-1),v));return g}
function star(x,y,r,f=white){poly([x,y-r,x+r*.23,y-r*.22,x+r*.78,y,x+r*.2,y+r*.2,x,y+r,x-r*.22,y+r*.2,x-r*.78,y,x-r*.22,y-r*.2],f)}
function glow(s,f){c.shadowBlur=s;c.shadowColor=f||a}
function arc(x,y,r,start,end,s,l){c.beginPath();c.arc(x,y,r,start,end);path(null,s,l)}
function repeat(n,f){for(let i=0;i<n;i++)f(i)}
const X=119,T=39,S=24,L=31,lines=[]
font(S);let line=''
for(let para of String(m.text).split('\n')){
for(let word of para.split(/\s+/u)){let test=line?line+' '+word:word;if(width(test)<=454)line=test;else{if(line)lines.push(line);line='';for(let ch of word){if(width(line+ch)>454){lines.push(line);line=''}line+=ch}}}lines.push(line);line=''}
let name=String(m.name||'?'),role=String(m.role||'').slice(0,16).toUpperCase()
font(13,true,'"Liberation Sans",Arial,sans-serif');let rw=role?Math.ceil(width(role))+22:0
font(20,true);const reserve=['broadcast','manga'].includes(key)?65:0;let chars=Array.from(name);if(width(name)>430-rw-reserve){while(chars.length&&width(chars.join('')+'…')>430-rw-reserve)chars.pop();name=chars.join('')+'…'}
const nw=width(name),base=Math.max(210,nw+rw+18+reserve,...lines.map(x=>{font(S);return width(x)})),R=Math.ceil(X+base+34),B=T+63+L*lines.length,H=B+37,Y=T+44,M=(R+88)/2
if(measure){c.restore();return H}
c.translate(0,0)
const dark='#101328',box=(f,s,r=15,l=2)=>rect(87,T,R-87,B-T,r,f,s,l)
let av='#1c253c',edge=a,letter=a,nick=a,rad=32,shape=0,ny=T+30
switch(key){
case 'glass':{
glow(14,'#67c9f96b');box(grad(90,T,R,B,'#5785a7c9','#182942d9','#384964bd'),grad(110,T,R,B,white,'#8bd5fe55','#e7feff'),35);glow(0)
rect(93,T+5,R-99,B-T-10,30,null,'#eaffff47',1)
arc(121,74,25,3.43,4.73,white,3)
for(let [x,y,r] of [[R-36,T,15],[R-12,19,6],[R-7,B-5,10],[83,B-9,7],[64,45,9]]){
oval(x,y,r,grad(x-r,y-r,x+r,y+r,'#d7faffc7','#60c8f42a','#e7ccff9f'),'#ebffffcc',1);arc(x,y,r*.68,3.7,4.8,white,2)}
star(R-60,T,10);star(109,B,6);av=grad(30,52,75,116,'#90dcff','#23314d','#657e99');letter=white;break}
case 'aurora':{
box('#091d37f5','#4ccfb0',12)
for(let i=0;i<155;i++){let u=i/154,x=92+(R-99)*u,y=22+9*Math.sin(10*u)+5*Math.cos(17*u),co=u<.45?'#4efad5':u<.7?'#79cfff':'#c185ff';poly([x,y-9,x,49],null,grad(x,y-9,x,49,co+'00',co+'bb',co+'00'),3)}
repeat(19,i=>star(101+(R-130)*((i*37)%101)/101,14+(i*11)%26,i%4?2:5))
for(let i=0;i<11;i++){let x=88+i*(R-87)/11,w=(R-87)/11;poly([x,B+1,x+w*.52,B-9-i%3*3,x+w,B+1],'#488992');poly([x,B+1,x+w*.52,B-8-i%3*3,x+w*.43,B-1],'#c4faff')}
repeat(6,i=>{let x=R-74+i*14;let h=13+(i*7)%21;poly([x-9,B+8,x,B-h,x+9,B+8],'#092436','#549aaf',1)})
av='#0d2441';edge='#84f1dc';break}
case 'manga':{
poly([92,35,R+8,43,R-1,B+9,82,B+4,97,96,55,78,94,78],pink,ink,4)
poly([89,30,R+3,38,R-8,B+1,85,B-3,95,89,61,72,93,76],'#fffcf1','#080718',4)
repeat(6,i=>repeat(4,j=>oval(R-26-i*5+j,47+j*6,2-j*.35,'#201829')))
poly([101,32,X+nw+24,31,X+nw+13,76,108,76],ink)
repeat(5,i=>poly([R-65+i*10,33,R-67+i*14,12+Math.abs(i-2)*5],null,white,3))
av=a;letter=ink;edge=ink;shape=8;break}
case 'console':{
box('#061512',a,4,1);rect(87,21,R-87,24,4,'#164831')
repeat(3,i=>oval(103+i*15,33,4,[pink,gold,a][i]))
text('chat.sh   /   tty01',159,38,a,13,true)
repeat(5,i=>rect(R-49+i*7,37-2*i,4,3+2*i,0,a))
text('>',96,ny,a,19,true);text('$',96,T+61,a,19,true)
repeat(Math.floor((B-48)/4),i=>rect(88,48+i*4,R-89,1,0,'#83ffa312'))
shape=4;av='#092319';rect(15,Y+39,75,4,1,a);text('RUN',R-48,B+16,a,12,true);break}
case 'sakura':{
box('#341c32f7','#ee97bc',21);rect(93,T+6,R-99,B-T-12,16,null,'#ffc79464',1)
function blossom(x,y,r){repeat(5,i=>{let t=i*1.257;oval(x+r*.51*Math.cos(t),y+r*.51*Math.sin(t),r*.57,grad(x,y-r,x,y+r,white,'#ff88b1'),'#fcafc4',.7,r*.37,t)});oval(x,y,r*.23,gold)}
for(let j of [0,1]){c.save();c.translate(j?R:89,j?B:T);if(j)c.rotate(Math.PI)
poly([-11,20,7,0,37,-9,74,-9,104,-20],null,'#da9a80',3);poly([34,-9,43,-21,61,-27],null,gold,1.4)
for(let p of [[8,1,14],[34,-10,8],[55,-23,10],[75,-8,13],[104,-19,5]])blossom(...p);c.restore()}
repeat(6,i=>oval(R-26-i*25,19+i%3*7,6,'#ffb0ca',null,1,2.7,i*.7))
blossom(30,Y+28,12);av='#54283c';edge=gold;break}
case 'lunar':{
box(grad(88,T,R,B,'#30244e','#111631'),gold,29,1.3);rect(93,T+5,R-99,B-T-10,25,null,'#d3ad6d88',1)
for(let j of [-1,1]){poly([M+j*23,T,M+j*56,T-13,M+j*92,T,M+j*115,T-8],null,gold,1.5);star(M+j*56,T-13,6,gold);star(M+j*115,T-8,4,gold)}
oval(M,T-7,22,'#171632',gold);glow(9,gold);oval(M,T-7,16,gold);glow(0);oval(M+6,T-12,14,'#171632');star(M+9,T-8,6)
for(let i=-1;i<=1;i++){let x=M+i*28,y=B+(i?11:21);poly([x,B,x,y],null,gold,1);star(x,y,7,gold)}
av='#262047';arc(51,Y,39,0,6.28,gold,1);star(51,Y-39,7);break}
case 'arcade':{
function pix(x,y,w,h,f,s){poly([x+13,y,x+w-13,y,x+w-13,y+6,x+w-6,y+6,x+w-6,y+13,x+w,y+13,x+w,y+h-13,x+w-6,y+h-13,x+w-6,y+h-6,x+w-13,y+h-6,x+w-13,y+h,x+13,y+h,x+13,y+h-6,x+6,y+h-6,x+6,y+h-13,x,y+h-13,x,y+13,x+6,y+13,x+6,y+6,x+13,y+6],f,s,3)}
pix(93,46,R-87,B-T,'#5d27ae','#ee49b4');pix(87,T,R-87,B-T,'#211443','#66f4ff')
repeat(3,i=>['0110110','1111111','1111111','0111110','0011100','0001000'].forEach((row,j)=>[...row].forEach((q,k)=>{if(+q)rect(R-104+i*30+k*4,20+j*4,4,4,0,j===1&&k===1?white:'#ff5193')})))
text('1UP',111,31,gold,16,true);repeat(10,i=>rect(112+i*15,B-5,12,9,0,i<7?'#ffd43f':'#694888'));shape=4;av='#5b2187';edge='#67fcff';break}
case 'paper':{
rect(92,T+3,R-83,B-T+4,3,'#cf9b61')
rect(87,T,R-87,B-T,2,'#fff6dc')
repeat(lines.length,i=>rect(88,T+70+i*31,R-90,1,0,'#95b8cb'))
rect(110,T,1.5,B-T,0,'#f28a88')
repeat(Math.floor((B-T)/21),i=>{oval(97,T+16+i*21,4,'#74523c');rect(77,T+14+i*21,22,4,2,'#93a2b9','#252334',1)})
c.save();c.translate(R-54,T);c.rotate(.21);rect(-42,-12,84,24,1,'#ffb559cc');repeat(7,i=>poly([-41+i*12,10,-32+i*12,-10],null,'#fff9c3aa',4));c.restore()
poly([R-26,B,R-26,B-26,R,B-26],'#e9c791')
av='#ffdb81';shape=4;break}
case 'ember':{
poly([84,T+14,105,T,R-25,T,R,T+19,R-6,B-10,R-34,B,105,B,85,B-14],grad(90,T,90,B,'#4d2016','#1c1112','#441710'),'#ff7935',2)
for(let i=0;i<42;i++){let x=96+i*(R-115)/42;oval(x,T-4-(i*17)%26,1+i%2,i%2?gold:'#ee5c26',null,1,1+i%4,.54)}
for(let j of [0,1]){c.save();c.translate(j?R-10:96,B);if(j)c.scale(-1,1)
for(let i=0;i<5;i++){let x=i*14,y=-48/(i+1);glow(7,'#ff4a00');poly([x-9,1,x-10,y*.56,x-18,y,x+2,y*.61,x+10,-4,x+14,2], '#ff5c20');glow(0);poly([x-6,1,x-7,y*.45,x+7,1],gold)}c.restore()}
shape=6;av='#461c13';break}
case 'ocean':{
box(grad(110,T,R,B,'#12324f','#053549','#071d36'),a,25,1.3)
for(let i=0;i<3;i++){c.beginPath();c.moveTo(98,B-4);for(let x=98;x<R-11;x++)c.lineTo(x,B-4+Math.sin(x*.044+i)*5+i*4);c.lineTo(R-13,B+12);c.lineTo(99,B+12);path(['#0c9caf','#196094','#0a344e'][i],['#a8ffff','#46cdeb','#2780b5'][i],1.2)}
for(let j=0;j<7;j++){let x=R-27-j*9;poly([R-53,T+2,x-9,19+Math.abs(j-3)*4,x,16+Math.abs(j-3)*4],'#ffb399','#ffded2',1)}
oval(R-53,T,7,white,'#ffb399')
repeat(6,i=>oval(108+i*17,T-5-i*13%24,3+i%3*2,'#70ffff33',a,1))
arc(51,Y,38,0,6.28,'#65cada',5);repeat(4,i=>arc(51,Y,38,i*1.57-.22,i*1.57+.22,white,5));av='#0a3b54';break}
case 'minimal':{
rect(50,T,R-50,B-T,3,grad(50,T,R,B,'#14171dfc','#16181ddd'))
rect(100,T+17,2,B-T-34,1,'#c7cace')
rect(R-46,T,46,3,0,white);rect(R-3,T,3,18,0,white)
av=white;letter=ink;edge=white;rad=28;break}
case 'berry':{
box('#fff1dd','#d33463',30,3)
rect(93,T+6,R-99,B-T-12,24,null,'#ec91a3',1)
c.save();rect(87,T-9,R-87,18,8,'#f68daa');c.clip();repeat(50,i=>rect(88+i*16,T-10,8,21,0,'#fff6e2aa'));rect(87,T-4,R-87,6,0,'#cf295566');c.restore()
function fruit(x,y){poly([x,y-8,x-22,y-24,x-5,y-23,x+1,y-12,x+11,y-26,x+20,y-25,x+9,y-9],'#52a577','#286744',1)
oval(x,y,16,'#da2452','#ffbec6',2,18);repeat(7,i=>oval(x-8+i%3*8,y-7+Math.floor(i/3)*7,1.4,'#ffda82',null,1,2.4))}
fruit(R-34,T);fruit(95,B-3);av='#ffd3da';edge='#e05071';break}
case 'cyber':{
poly([85,T+12,100,T,R+7,T,R+7,B-18,R-20,B+7,85,B+7],'#fa2479')
poly([82,T+17,101,T,R,T,R,B-22,R-24,B,82,B],'#10111e',a,2)
poly([117,T,137,T-16,223,T-16,241,T],a);text('SYS // 07',144,T-3,ink,13,true)
repeat(8,i=>poly([R-99+i*10,T+7,R-93+i*10,T-6],null,a,5))
repeat(22,i=>rect(108+i*4,B-4,1+i%3,14,0,'#32f2ff'));shape=6;av='#1b1b2c';break}
case 'broadcast':{
poly([77,T-4,R-4,T-4,R-20,T+38,77,T+38],grad(80,0,R,0,'#135bed','#082586'))
poly([90,T+38,R+7,T+38,R-11,B,76,B],'#09152cf7')
poly([77,B,R-11,B,R-15,B+6,76,B+6],a)
repeat(3,i=>poly([R-82+i*19,T+30,R-63+i*19,T-13],null,i===2?a:white,11))
poly([21,Y-37,81,Y-37,81,Y+18,51,Y+45,21,Y+18],a)
shape=4;rad=26;av='#1137a8';edge=white;letter=white;break}
}
if(shape>4){let p=[];repeat(shape,i=>{let t=i*6.283185/shape;p.push(51+rad*Math.cos(t),Y+rad*Math.sin(t))});poly(p,av,edge,3)}
else if(shape===4)rect(51-rad,Y-rad,rad*2,rad*2,key==='paper'?5:1,av,edge,2)
else oval(51,Y,rad,av,edge,2)
if(m.avatar){c.save();c.clip();c.drawImage(m.avatar,51-rad,Y-rad,rad*2,rad*2);c.restore()}
else{font(27,true);let ch=Array.from(name)[0].toUpperCase();text(ch,51-width(ch)/2,Y+10,letter,27,true)}
text(name,X,ny,nick,20,true)
if(role){let x=X+nw+14,col=({VIP:'#ff97ec','МОДЕРАТОР':'#70ffe0','СТРИМЕР':'#ff91ac','ПОДПИСЧИК':'#c6c0ff'})[role]||'#e3e7ed'
rect(x,ny-18,rw,23,mono?1:6,'#221e35',col,1)
text(role,x+11,ny-2,col,13,true,'"Liberation Sans",Arial,sans-serif')}
lines.forEach((s,i)=>text(s,X,T+61+L*i,body,S))
c.restore();return H}
return {themes,draw}
})()
if(typeof module!=='undefined')module.exports=ChatArt
