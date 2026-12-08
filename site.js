const $=s=>document.querySelector(s);
const variant=Number(document.body.className.slice(1));
$('#caption').textContent=['I    /    Animus reconstruction','II    /    Venice · Concept art','III    /    Leonardo’s study','IV    /    The Codex · Concept art'][variant-1];
if(variant===2)$('#summary').textContent='Look down from the rooftops, climb with your hands and switch to a follow camera with a click. Explore Ezio’s Italy in native stereo OpenXR.';
if(variant===3)$('#summary').textContent='Leonardo’s Codex is your settings menu. Turn its pages by hand, calibrate your height and step into Ezio’s world in first or third person.';
if(variant===4)$('#summary').textContent='Bring the Animus into your headset. Follow Ezio through Renaissance Italy, then step into his place with tracked hands and a book of settings you can hold.';
const clips=[["full-body","VR body","Ezio in first person · 0:06"],["birth","Cutscene","The birth of Ezio · 0:28"],["hidden-blade","Hidden blade","Wrist blades · 0:04"],["ladder","Climbing","Hand over hand · 0:15"]];
const dialog=$('dialog'),video=$('dialog video');
clips.forEach(([slug,name,description],i)=>{
 const b=document.createElement('button');b.className='card';b.setAttribute('aria-label','Play '+name+' recording');
 b.innerHTML='<div><img src="assets/'+slug+'.jpg" alt=""><small>0'+(i+1)+'</small><span>▶</span></div><h3>'+name+'</h3><b class="description">'+description+'</b>';
 b.onclick=()=>{ $('#movieLabel').textContent=name; video.src='assets/'+slug+'.mp4';dialog.showModal();video.play().catch(()=>{}); };$('#clips').append(b);
});
$('#close').onclick=()=>dialog.close();
dialog.onclose=()=>{if(dialog.open)return;video.pause();video.removeAttribute('src');video.load()};
dialog.onclick=e=>{if(e.target===dialog)dialog.close()};
function options(sel,fn){let buttons=[...document.querySelectorAll(sel+' button')];buttons.forEach((b,i)=>b.onclick=()=>{buttons.forEach(c=>c.setAttribute('aria-pressed',String(b===c)));fn(i)});buttons[0].click()}
options('#codex .tabs',i=>{
 const [image,label,title,detail]=[
 ['ingame','XR Sim capture · Tuscany','Leonardo’s Codex','Click the right stick to open the book. If it appears closed, sweep left across the cover. Hold a free trigger at a page edge, turn across the spine and release.'],
 ['spread','Codex artwork · Camera','A page for your view','Use the left stick to choose a setting and adjust it. The Camera, Movement and Display spreads follow the illustrated guide. Ezio’s portrait changes as the story advances.'],
 ['wheel','XR Sim capture · Rome','The weapon wheel','Bring either hand to your chest and hold its trigger. Point either stick at an item, then release the trigger. The wheel uses AC2’s own inventory and artwork.']
 ][i];$('#plate').src='assets/'+image+'.webp';$('#plate').alt=title+' — '+label;$('#plateLabel').textContent=label;$('#title').textContent=title;$('#detail').textContent=detail;
});
options('.mode',i=>{let rows=[['Left stick','Move in any direction'],['Full forward','Run after 0.3 seconds with Auto Run'],['Left-stick click','Switch perspective'],['Right-stick click','Open or dismiss the Codex'],...(i?[['Right stick','Turn left or right'],['Left trigger','Draw or sheathe'],['Right trigger','Attack'],['Either grip','Guard while drawn']]:[['Right stick','Turn · hold down to lower the view'],['Trigger at chest','Open the weapon wheel'],['Melee','Swing to strike · intercept to block'],['Reach and pull','Climb with a free hand and trigger']])];$('dl').innerHTML=rows.map(([k,v])=>'<dt>'+k+'</dt><dd>'+v+'</dd>').join('')});
