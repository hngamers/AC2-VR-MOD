// Animus Ivory | articulated wardrobe study. Coordinates in original plate pixels.
(() => {
  const stage = document.querySelector('.v1 .hero.awake');
  if (!stage || !window.THREE) return;
  const art = stage.querySelector('.art');
  const T = THREE, pi = Math.PI, sin = Math.sin, cos = Math.cos;
  const canvas = document.createElement('canvas');
  const gl = canvas.getContext('webgl2',{alpha:true,antialias:true,premultipliedAlpha:true});
  if (!gl) return;
  const renderer = new T.WebGLRenderer({canvas,context:gl,alpha:true,antialias:true});
  const scene = new T.Scene(), camera = new T.OrthographicCamera(-80,476,0,-941,1,2500);
  camera.position.z = 1200;
  const sun = new T.DirectionalLight(0xfff6eb,1.25);
  sun.position.set(-4,6,7);
  scene.add(sun,new T.HemisphereLight(0xfffaf5,0xf1dbcc,2.48));
  const plate = new T.TextureLoader().load('assets/animus.webp',start);
  plate.colorSpace = T.SRGBColorSpace;
  plate.anisotropy = Math.min(4,renderer.capabilities.getMaxAnisotropy());
  const silk = new T.MeshLambertMaterial({map:plate,side:T.DoubleSide});
  const colors = new Map();
  function solid(color) {
    if (!colors.has(color)) colors.set(color,new T.MeshPhongMaterial({color,shininess:18}));
    return colors.get(color);
  }
  function joint(parent,x,y,z=0) {
    const bone = new T.Bone();
    bone.bindAt = [x,y,z];
    const [a,b,c] = parent.bindAt || [0,0,0];
    bone.position.set(x-a,b-y,z-c);
    parent.add(bone);
    return bone;
  }
  function oval(bone,x,y,z,w,h,d,color) {
    const mesh = new T.Mesh(new T.SphereGeometry(1,20,14),solid(color));
    mesh.position.set(x,y,z);
    mesh.scale.set(w,h,d);
    bone.add(mesh);
    return mesh;
  }
  // Elliptical cross sections with independent depth and UV seams.
  function form(bone,rows,warp,material=silk) {
    const verts=[], uv=[], index=[], N=40;
    const [a,b,c]=bone.bindAt;
    rows.forEach(([y,l,r,d,z=0],j)=>{
      for (let i=0;i<=N;i++) {
        const f=i*2*pi/N, u=sin(f), v=cos(f), x=(l+r+(r-l)*u)/2;
        const p={x,y,z:z+d*v,s:x,t:y};
        if(warp) warp(p,u,v,j);
        verts.push(p.x-a,b-p.y,p.z-c);
        uv.push((1100+p.s)/1672,1-p.t/941);
        const k=j*(N+1)+i;
        if(i<N && j)index.push(k-N-1,k,k+1,k-N-1,k+1,k-N);
      }
    });
    const g=new T.BufferGeometry();
    g.setAttribute('position',new T.Float32BufferAttribute(verts,3));
    g.setAttribute('uv',new T.Float32BufferAttribute(uv,2));
    g.setIndex(index);
    g.computeVertexNormals();
    const obj=new T.Mesh(g,material);
    bone.add(obj);
    return obj;
  }
  const pelvis=joint(scene,200,340), torso=joint(pelvis,200,338);
  const head=joint(torso,195,148), cloak=joint(torso,275,185,-42);
  const legs=[], arms=[];
  form(torso,[[139,176,217,24],[151,160,240,37],[166,127,293,49],[184,110,302,56],[213,122,281,64],[254,134,264,59],[292,140,259,52],[313,137,260,55],[340,137,261,56],[345,138,260,54]]);
  form(head,[[40,194,198,3],[43,182,210,17],[52,170,222,29],[65,164,228,37],[85,160,232,40],[111,154,237,40],[136,148,243,39],[153,143,249,37],[165,165,229,34],[196,195,197,1]],(p,u,v,j)=>{
    if(j>=6)p.z+=Math.max(0,v)*(j===9?63:32);
    if(j===9)p.z=63;
  });
  // The visor and three recessed lenses inherit the head pose.
  oval(head,0,49,38,30,14,9,0x322c28);
  oval(head,0,52,42,29,12,9,0xc6c0b5);
  for(const x of [-15,0,15]){
    const z=51-x*x*.005;
    oval(head,x,51,z,2.55,5.9,1.3,0x282625);
    oval(head,x-.5,52,z+1.15,.85,1,.3,0xb8cece);
  }
  // The long back lining, folded mantle and split front panels are separate volumes.
  form(pelvis,[[346,143,253,38,-30],[449,111,286,43,-35],[584,93,315,36,-37],[610,100,310,29,-41],[670,202,207,1,-45]],p=>{p.s=114+Math.sin(p.x)*2;p.t=550+(p.y%25)},solid(0x401010));
  form(cloak,[[171,274,295,4,-40],[212,279,324,10,-44],[281,297,362,15,-52],[342,316,390,20,-58],[411,335,413,22,-64],[453,339,386,21,-64],[507,325,388,13,-61],[553,322,345,7,-60],[575,317,321,1,-60]],(p,u,v,j)=>{
    p.x-=(1-u)*j*6+Math.max(0,21-j*5);
    p.z+=sin(8*u+j*.25)*j*3.5;
  },solid(0x481412));
  form(torso,[[148,254,259,3,30],[156,240,279,21,31],[173,222,307,45,31],[192,214,312,49,30],[217,220,328,43,29],[239,275,342,32,25],[275,331,352,13,16],[309,366,368,1,10]]);
  for (const side of [-1,1]) {
    const left=side<0;
    const leg=joint(pelvis,left?157:247,374);
    legs.push(leg);
    form(leg,left?[[373,135,186,26],[520,124,181,34],[588,117,178,35],[611,120,171,32],[651,111,178,31],[668,120,173,28],[742,118,160,23],[781,110,159,28,12],[801,88,159,34,28],[814,86,139,25,40],[817,94,126,1,41]]:
    [[374,215,264,27],[522,225,281,35],[584,232,290,35],[610,233,289,32],[649,230,300,34],[670,236,294,31],[742,248,291,23],[781,254,296,29,12],[805,257,312,35,27],[820,264,312,24,41],[824,270,303,1,42]]);
    form(pelvis,left?[[341,143,197,20,37],[379,132,195,32,34],[418,117,192,38,34],[477,104,190,42,33],[532,96,188,43,34]]:
    [[341,198,257,20,37],[378,200,276,33,34],[418,207,286,37,34],[477,211,298,44,33],[532,214,314,43,34]],(p,u,v,j)=>{
      const drop=(1-side*u)/2*82*(j===4?1:j===3?.45:0);
      p.y+=drop;p.t+=drop;p.z+=7*sin(6*u)+12*(1-v*v);
      if(j===4) p.t-=4;
    });
    const shoulder=joint(torso,left?117:285,206,0);
    const elbow=joint(shoulder,left?88:314,330,4);
    const hand=joint(elbow,left?65:334,416,9);
    arms.push({side,shoulder,elbow,hand});
    form(shoulder,left?[[171,124,129,2],[185,98,132,19],[210,86,128,25],[221,101,131,24],[263,90,133,24],[296,79,125,25],[326,65,122,30],[345,65,117,27],[355,82,107,16],[358,96,98,1]]:
    [[193,284,286,1],[217,270,301,20],[260,272,317,25],[298,282,334,28],[327,284,341,30],[344,286,340,28],[356,295,320,16],[360,303,305,1]]);
    form(elbow,left?[[322,84,86,2,4],[333,72,103,18,4],[342,64,110,24,4],[361,62,104,22,6],[399,54,86,18,8],[413,50,83,18,9],[421,59,77,10,9]]:
    [[322,313,315,2,4],[333,300,329,19,4],[343,293,341,25,4],[363,298,344,23,6],[398,312,349,20,8],[415,316,351,19,9],[421,324,343,10,9]]);
    oval(hand,0,-14,0,14,22,10,0xe1cdb9);
    for(let i=0;i<4;i++){
      const digit=joint(hand,hand.bindAt[0]+side*(i-1.5)*6,442,9);
      oval(digit,0,-8,0,3.7,13,4,0xe1cdb9);
      const tip=joint(digit,digit.bindAt[0],460,9);
      oval(tip,0,-6,0,3.3,10-i,3.5,0xdbc5af);
      tip.rotation.x=.92;
      digit.rotation.z=-side*(.24+i*.027);
      digit.rotation.x=.37+i*.095;
    }
    oval(hand,-side*13,-21,5,5,16,5,0xe5d2bd).rotation.z=-side*.36;
    // Narrow silver costume detail visible when the bracer turns toward the viewer.
    const accent=joint(elbow,hand.bindAt[0]-side*17,405,25);
    form(accent,[[382,-5,5,2],[413,-5,5,3],[461,-4,4,1.5],[503,0,0,0]],p=>{
      p.x+=accent.bindAt[0];p.z+=25;
    },solid(0xd7dcdf));
    arms.at(-1).accent=accent;
  }
  const smooth = x => (1-cos(pi*Math.min(1,Math.max(0,x))))/2;
  function pose(seconds) {
    const t=seconds%16, sway=sin(pi*t/4), breath=sin(pi*t/2);
    const ramp=(a,b,c,d)=>smooth((t-a)/(b-a))-smooth((t-c)/(d-c));
    const first=ramp(1.6,3.2,5,6.7), second=ramp(8.3,10,12.1,13.8);
    const glance=ramp(1.15,2.9,5.2,6.5), other=ramp(7.9,9.7,12.25,13.65);
    pelvis.position.x=200+4*sway;
    pelvis.position.y=-340+1.7*breath;
    for(const [i,leg] of legs.entries()){
      leg.rotation.z=-.009*sway;
      leg.scale.y=1+.0038*breath;
    }
    torso.rotation.set(-.02*breath+.046*(first+second),.09*sway-.115*first+.115*second,.018*sway,'YXZ');
    torso.scale.y=1+.012*breath;
    head.rotation.set(-.05+.028*breath+.48*(glance+other),-.13*sway-.12*glance+.12*other,.07*(glance-other),'YXZ');
    cloak.rotation.set(.07+.05*sin(t*pi/2-.7),.12*sway,.048*sin(t*pi/4-.4));
    for(const {side,shoulder,elbow,hand,accent} of arms){
      const lift=side<0?first:second;
      const bend=side<0?ramp(1.86,3.22,4.94,6.29):ramp(8.56,10.02,12.1,13.45);
      const roll=side<0?ramp(3.05,3.86,4.42,5.35):ramp(9.95,10.8,11.53,12.35);
      shoulder.rotation.set(-.045-.05*sway*side-.55*lift-.06*roll,-side*.57*lift,side*(.03*breath+.16*lift),'YXZ');
      elbow.rotation.set(-.065-1.54*bend,-side*(.12+.94*roll),-side*.34*bend,'ZXY');
      hand.rotation.set(.06+.17*roll,side*.45*roll,-side*(.12+.17*lift));
      accent.scale.y=.025+.975*roll;
    }
    renderer.render(scene,camera);
  }
  function start() {
    const resize=()=>{
      const w=Math.min(1100,Math.ceil(art.clientWidth*Math.max(1.7,devicePixelRatio)));
      renderer.setSize(w,Math.round(w*941/556),false);
      pose(elapsed);
    };
    let elapsed=0, frame=0, previous=0, visible=true;
    function loop(now){
      if(previous)elapsed+=Math.min(.06,(now-previous)/1000);
      previous=now;
      pose(elapsed);
      frame=requestAnimationFrame(loop);
    }
    function sync(){
      cancelAnimationFrame(frame);
      previous=0;
      if(visible && !document.hidden && !stage.classList.contains('still') && !gl.isContextLost()) frame=requestAnimationFrame(loop);
    }
    canvas.setAttribute('aria-hidden','true');
    art.append(canvas);
    resize();
    art.classList.add('volume');
    new ResizeObserver(resize).observe(art);
    new IntersectionObserver(([entry])=>{visible=entry.isIntersecting;sync()}).observe(art);
    new MutationObserver(sync).observe(stage,{attributes:true,attributeFilter:['class']});
    document.addEventListener('visibilitychange',sync);
    canvas.addEventListener('webglcontextlost',()=>{art.classList.remove('volume');sync()});
    canvas.addEventListener('webglcontextrestored',()=>{resize();art.classList.add('volume');sync()});
    sync();
  }
})();
