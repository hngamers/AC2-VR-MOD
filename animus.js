// Coordinates follow the 1672 × 941 wardrobe plate. Only the Ivory hero is animated.
(() => {
  const stage = document.querySelector('.v1 .hero');
  if (!stage) return;
  const model = stage.querySelector('.art');
  model.innerHTML = `<svg viewBox="1020 0 556 941" aria-hidden="true">
    <defs>
      <radialGradient id="contact"><stop stop-color="#46372c" stop-opacity=".48"/><stop offset="1" stop-color="#46372c" stop-opacity="0"/></radialGradient>
    </defs>
    <g fill="none" stroke="white"><path class="platform" d="M1042 805L1296 753 1550 803 1296 878Z" stroke-width="3.5"/><path d="M1054 805L1296 757 1538 803 1296 873Z" opacity=".7"/></g>
    <ellipse cx="1303" cy="808" rx="173" ry="35" fill="url(#contact)"/>
  </svg>
    <img class="ezio-poster" src="assets/ezio-idle.webp" alt="Ezio Auditore in his white Assassin robes and leather bracers">
    <video class="ezio-idle" muted playsinline loop preload="none" aria-hidden="true" hidden></video>`;
  const video=model.querySelector('video');
  const poster=model.querySelector('img');
  video.muted=true;
  let visible=true, supported=true;
  function syncPlayback(){
    if (!supported || !visible || document.hidden || stage.classList.contains('still')) {
      video.pause();
      return;
    }
    if(!video.src) video.src='assets/ezio-idle.webm';
    video.play().catch(()=>{ if(video.paused && !video.currentTime){video.hidden=true;poster.hidden=false;} });
  }
  // Some browsers decode VP9 but discard alpha. Keep the still instead of a black rectangle.
  video.addEventListener('loadeddata',()=>{
    const probe=document.createElement('canvas').getContext('2d');
    try {
      probe.drawImage(video,0,0,1,1,0,0,1,1);
      if(probe.getImageData(0,0,1,1).data[3]!==0) {
        supported=false;
        video.pause();
        video.removeAttribute('src');
        video.load();
        return;
      }
    } catch { supported=false;video.pause();return; }
    poster.hidden=true;
    video.hidden=false;
  },{once:true});
  video.addEventListener('error',()=>{video.hidden=true;poster.hidden=false;});
  document.addEventListener('visibilitychange',syncPlayback);
  new IntersectionObserver(([entry])=>{visible=entry.isIntersecting;syncPlayback()}).observe(stage);
  const field=document.createElement('div');
  field.className='light-field';
  field.setAttribute('aria-hidden','true');
  const rays=[[-4,39,12],[5,54,-12],[17,80,-7],[36,17,8],[14,92,-17],[47,73,4],[91,-8,87],[76,-13,91],[49,-10,87],[61,-20,90],[22,-10,89],[4,-10,92]];
  field.innerHTML=rays.map(([x,y,r],i)=>`<i style="left:${x}%;top:${y}%;--tilt:${r}deg;--phase:-${(i*3.71)%11}s;--time:${7+i%5}s"></i>`).join('')+
   Array.from({length:17},(_,i)=>`<b style="left:${3+(i*37)%94}%;top:${6+(i*29)%88}%;--phase:-${i*.79}s"></b>`).join('');
  stage.prepend(field);
  const pause=document.createElement('button');
  pause.className='motion-switch';
  stage.querySelector('.wrap').append(pause);
  const reduced=matchMedia('(prefers-reduced-motion: reduce)');
  function setPaused(value){
    stage.classList.toggle('still',value);
    syncPlayback();
    pause.textContent=value?'▷  Play motion':'Ⅱ  Pause motion';
    pause.setAttribute('aria-label',value?'Play Animus motion':'Pause Animus motion');
  }
  setPaused(reduced.matches);
  reduced.addEventListener('change',e=>setPaused(e.matches));
  pause.onclick=()=>setPaused(!stage.classList.contains('still'));
  stage.classList.add('awake');
})();
