// CHANGELOG.md is the public development record. Keep the linked fallback offline.
const project = 'hngamers/AC2-VR-MOD';
const historyList = document.querySelector('#entries');
async function refreshChanges() {
  if (location.protocol === 'file:') return;
  try {
    const r = await fetch('https://raw.githubusercontent.com/'+project+'/main/CHANGELOG.md', {cache:'no-cache',credentials:'omit'});
    if (!r.ok) return;
    const markdown = await r.text();
    const sections = markdown.split(/^## /m).slice(1,5);
    const box = document.createDocumentFragment();
    for (const section of sections) {
      const [name,...lines] = section.trim().split(/\r?\n/);
      const article = document.createElement('article');
      const heading = document.createElement('h3');
      heading.textContent = name;
      article.append(heading);
      const list = document.createElement('ul');
      for (const line of lines.filter(l=>l.startsWith('- '))) {
        const item = document.createElement('li');
        item.textContent = line.slice(2);
        list.append(item);
      }
      if (list.childElementCount) { article.append(list); box.append(article); }
    }
    if (box.childElementCount) historyList.replaceChildren(box);
  } catch { /* The packaged entry and full changelog link remain visible. */ }
}
refreshChanges();
document.addEventListener('visibilitychange',()=>{if(!document.hidden)refreshChanges()});
const guides = ['first','third','gestures'];
const labels = ['First-person Quest 3 controls','Third-person Quest 3 controls','Hand gestures and equipment'];
const plate = document.querySelector('#guide-image');
document.querySelectorAll('.guide-switch button').forEach((button,index,all)=>{
  button.addEventListener('click',()=>{
    all.forEach(b=>b.setAttribute('aria-pressed',String(b===button)));
    if (index < 2) document.querySelectorAll('.mode button')[index].click();
    plate.src='assets/quest/'+guides[index]+'.png';
    plate.alt=labels[index];
    document.querySelector('#full-guide').href=plate.src;
    document.querySelector('.guide-view').scrollLeft=0;
  });
});
document.querySelectorAll('.mode button').forEach((button,index)=>{
  button.addEventListener('click',()=>{
    const target = document.querySelectorAll('.guide-switch button')[index];
    if (target.getAttribute('aria-pressed') !== 'true') target.click();
  });
});
