// Render the selected saved alert locally. No test event is sent.
(() => {
  const {getS,withS}=window.KR;
  const byId=id=>document.getElementById(id);
  const event=byId('studioEvent');
  let media=[];
  const samples={user:'Зритель',recipient:'Друг',tierName:'первого уровня',tier:'1',monthsText:'7 месяцев',months:'7',streak:'3',message:'Привет!',countText:'5 подписок',count:'5',viewersText:'42 зрителя',viewers:'42',bitsText:'500 битс',amount:'500'};
  function preview(){
    const settings=getS();
    const conf=settings?.alerts?.[event.value];
    const visible=byId('tab-main').classList.contains('active')&&!document.hidden;
    const art=byId('studioMedia');
    art.replaceChildren();
    if(!visible||!conf)return;
    const file=media.find(item=>item.name===conf.media);
    if(file&&['image','video'].includes(file.kind)){
      const el=document.createElement(file.kind==='image'?'img':'video');
      if(file.kind==='video'){el.muted=true;el.playsInline=true;el.preload='metadata';el.controls=true;}
      el.src=withS('/media/'+encodeURIComponent(file.name));
      art.append(el);
    }
    byId('studioText').textContent=(conf.text||'Без текста').replace(/\{(\w+)\}/g,(m,k)=>samples[k]??m);
    byId('studioFlag').textContent=conf.enabled?'Включено':'Выключено';
  }
  event.addEventListener('change',preview);
  document.addEventListener('visibilitychange',preview);
  new MutationObserver(preview).observe(byId('tab-main'),{attributes:true,attributeFilter:['class']});
  byId('studioEdit').onclick=()=>{
    document.querySelector('nav [data-tab="alerts"]').click();
    const card=document.querySelector('#alertEditors .alertCard[data-key="'+event.value+'"]');
    if(!card)return;
    if(!card.classList.contains('open'))card.querySelector('.titleBtn').click();
    card.scrollIntoView({block:'center'});
  };
  (window.KRHooks ||= []).push(m=>{
    if(m.type==='init')media=m.media||[];
    if(m.type==='media')media=m.list||[];
    if(['init','settings','media'].includes(m.type))preview();
  });
  preview();
})();
