// Node + sharp. Generate two 720px leaves per spread.
const fs=require('fs'), sharp=require('sharp'),path=require('path');
const out=path.resolve(__dirname,'../assets/quest');
fs.mkdirSync(out,{recursive:true});
const red='#99251e',ink='#2d2824';
const t=(x,y,v,size=24,c=ink,w=400,a='start',font='Segoe UI')=>`<text x="${x}" y="${y}" font-family="${font}" font-size="${size}" font-weight="${w}" fill="${c}" text-anchor="${a}">${v.replaceAll('&','&amp;')}</text>`;
const line=(d,c='#beafa0')=>`<path d="${d}" fill="none" stroke="${c}" stroke-width="1.5"/>`;
const defs=`<defs>
<linearGradient id="iv"><stop stop-color="#e5dfd5"/><stop offset=".08" stop-color="#f8f5ed"/><stop offset=".88" stop-color="#fbf9f3"/><stop offset="1" stop-color="#d5cdc1"/></linearGradient>
<linearGradient id="case"><stop stop-color="#b7b2aa"/><stop offset=".35" stop-color="white"/><stop offset=".7" stop-color="#efede9"/><stop offset="1" stop-color="#b4b0ac"/></linearGradient>
<pattern id="mesh" width="82" height="78" patternUnits="userSpaceOnUse"><path d="M0 0V78M0 0L82 16M0 78L82 62" stroke="white" opacity=".8"/></pattern></defs>`;
function controller(right){
 const flip=right?-1:1;
 let s=`<g transform="translate(360 244) scale(${flip} 1)">
 <circle r="112" stroke="#cebbab" fill="none" stroke-dasharray="2 5" stroke-width="2"/>
 <path d="M-26-2Q-115 90-82 118Q-54 143-29 110L44 21Z" fill="url(#case)" stroke="#9d9994"/>
 <path d="M-8 31Q-15 61 4 65L24 33Z" fill="#bfbcb8" stroke="#989490"/>
 <path d="M-49-78Q-91-59-66-4Q-19 51 44 31Q83 26 85-26Z" fill="url(#case)" stroke="#b8b2a8"/>
 <ellipse cx="3" cy="-47" rx="88" ry="55" transform="rotate(17 3 -47)" fill="#262525" stroke="#bbb6ae" stroke-width="2"/>
 <circle cx="-35" cy="-59" r="23" fill="#171716" stroke="#68655e"/>
 <path d="M-42-60V-79H-28V-60" fill="#272625"/>
 <ellipse cx="-35" cy="-80" rx="23" ry="16" fill="#201f1e" stroke="#706e69" stroke-width="2"/>
 <ellipse cx="-35" cy="-83" rx="18" ry="11" fill="#393938" stroke="#555"/>
 <circle cx="-8" cy="-26" r="10" fill="#3c3a39" stroke="#625f5a"/>
 <path d="M21 14Q27 47 50 34L67 9" fill="#d7d4ce" stroke="#aba59d"/>`;
 for(const [x,y,label] of [[16,-62,right?'B':'Y'],[44,-28,right?'A':'X']]){
  s+=`<circle cx="${x}" cy="${y}" r="16" fill="#474441" stroke="#111" stroke-width="2"/><g transform="translate(${x} ${y+6}) scale(${flip} 1)">`+t(0,0,label,20,'white',700,'middle')+'</g>';
 }
 for(const [x,y,u,v,label] of [[-55,-81,-146,-81,'Stick'],[33,-62,145,-62,right?'B':'Y'],[61,-28,145,-22,right?'A':'X'],[46,30,145,38,'Trigger'],[1,53,145,85,'Grip']]){
  s+=line(`M${x} ${y}L${u*.73} ${v}H${u}`,red)+`<circle cx="${x}" cy="${y}" r="4" fill="${red}"/><g transform="translate(${u+Math.sign(u)*10} ${v+7}) scale(${flip} 1)">`+t(0,0,label,22,red,600,u*flip>0?'start':'end')+'</g>';
 }
 return s+'</g>';
}
const pages=require('./bindings.json');
async function build(index){
 let svg='<svg width="1440" height="880" viewBox="0 0 1440 880" xmlns="http://www.w3.org/2000/svg">'+defs;
 for(let side=0;side<2;side++){
  svg+='<g transform="translate('+side*720+' 0)"><rect width="720" height="880" fill="url(#iv)"/><rect width="720" height="880" fill="url(#mesh)"/><path d="M0 0H230L213 10H0Z" fill="'+red+'"/>';
  svg+=t(56,54,'AC II   /   QUEST 3    ·    TOUCH PLUS',17,red,700)+t(664,54,'0'+(index*2+side+1)+'   /   06',17,red,600,'end')+line('M56 70H664');
  const label=index===2?['Hands & movement','Equipment & Codex'][side]:['First person','Third person'][index];
  svg+=t(56,122,label,45,ink,400,'start','Georgia');
  if(index<2){
   svg+='<path d="M472 86H671L657 126H458Z" fill="'+red+'"/>'+t(565,113,side?'RIGHT HAND':'LEFT HAND',19,'white',700,'middle')+controller(side);
   pages[index*2+side].forEach(([k,v],i)=>{let y=410+i*55;svg+=line('M56 '+(y-35)+'H664')+t(56,y,k,23,red,650)+t(252,y,v,23);});
  }else pages[4+side].forEach(([k,a,b],i)=>{let y=183+130*i;svg+=line('M56 '+(y-35)+'H664')+t(56,y,k,27,red,650)+t(56,y+34,a,24)+t(56,y+66,b,24)});
  svg+=line('M56 810H664')+t(56,844,'ANIMUS  /  '+(index==2?'GESTURES':'CONTROLS'),16,red,700)+t(664,844,'H_ngamers    /    AC II VR',16,ink,600,'end')+'</g>';
 }
 svg+='</svg>';
 let name=path.join(out,['first','third','gestures'][index]);
 await sharp(Buffer.from(svg)).png().toFile(name+'.png');
}
(async()=>{for(let i=0;i<3;i++)await build(i)})().catch(error=>{console.error(error);process.exitCode=1});
