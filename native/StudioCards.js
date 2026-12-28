// Dedicated Studio pages use the same live state, actions and dialogs as Stream Panel.
const studioCard = {
  '#studio-clips':'#hl',
  '#studio-deck':'#studio-deck-card',
  '#studio-timers':'#timers-card',
  '#studio-goals':'#goals-card',
  '#studio-shout':'#mod-card',
  '#studio-category':'#autocat-card'
}[location.hash];
if (studioCard) {
  const target = document.querySelector(studioCard);
  const section = target?.closest('section.card');
  if(section && studioCard==='#hl'){
    section.querySelector('h2').textContent='Автоклипы и моменты';
    section.querySelector('#hl-more').open=true;
    section.querySelector('h2').after(target);
  }
  if(section){
    const idx=CARDS.findIndex(c=>c.el===section);
    if(idx>=0)CARDS.splice(idx,1);
    const frame=document.createElement('div');
    frame.id='studio-page';
    frame.append(section);
    document.body.prepend(frame);
    const style=document.createElement('style');
    style.textContent='body{display:block!important;overflow:auto!important;padding:0!important;background:#0d1116}body>main,body>.tabbar{display:none!important}#studio-page{padding:16px;max-width:1550px;margin:auto}#studio-page>.card{display:block!important;width:100%;margin:0}#studio-page select{max-width:100%}';
    document.head.append(style);
  }
}
