import {createInterface} from 'node:readline';
const field=(key,label,value,options)=>({key,label,value,options});
const button=(key,label)=>({key,label});
const save=button('save','Сохранить');
const sources={manual:'Вручную',follows:'Новые фолловеры',subs:'Подписки',bits:'Биты',followers:'Всего фолловеров',subscribers:'Всего подписчиков'};
export async function section(s,page,op='',id='',p={}){
 const cards=[];
 const card=(title,fields,actions,extra={})=>cards.push({title,fields,actions,...extra});
 const text=(key,label)=>field(key,label,'');
 const options=(obj,names)=>Object.entries(names).map(([k,label])=>field(k,label,obj[k]));
 const update=(names)=>Object.fromEntries(Object.keys(names).filter(k=>Object.hasOwn(p,k)).map(k=>[k,p[k]]));
 const link=(route,name)=>'http://127.0.0.1:3000/'+route+(name?'?name='+encodeURIComponent(name):'');
 if(page==='timers'){
   if(op)s.timers.action(op,{...p,timerId:id,delta:op==='adjust'?1:0});
   card('Новый таймер',[text('name','Название'),field('minutes','Минуты',5),field('start','Запустить сразу',true)],[button('add','Создать')]);
   for(const t of s.timers.public())card(t.name,[],[button('toggle',t.status==='running'?'Пауза':'Старт'),button('adjust','+1 мин'),button('reset','Сбросить'),button('remove','Удалить')],{id:t.id,link:link('timer.html',t.name),left:t.left,running:t.status==='running'});
 }else if(page==='goals'){
   if(op)s.goals.action(op,{...p,goalId:id,step:1,patch:p});
   card('Новая цель или счётчик',[text('name','Название'),field('kind','Тип','goal',{goal:'Цель',counter:'Счётчик'}),field('source','Источник','manual',sources),field('target','План',100),field('value','Начальное значение',0)],[button('create','Создать')]);
   for(const g of s.goals.public())card(g.name+'   ·   '+g.value+(g.kind==='goal'?' / '+g.target:''),[field('value','Значение',g.value),...(g.kind==='goal'?[field('target','План',g.target)]:[])],[button('update','Применить'),button('add','+1'),button('reset','Сбросить'),button('delete','Удалить')],{id:g.id,link:link('goal.html',g.name)});
 }else if(page==='category'){
   const names={enabled:'Автосмена категории',onlyLive:'Только в эфире',gameSeconds:'Задержка игры, с',desktopSeconds:'До «Общения», с',useProcesses:'Учитывать процессы',announce:'Объявлять в чате',announceText:'Текст сообщения'};
   if(op==='save')s.autoCategory.setSettings(update(names));
   if(op==='check')await s.autoCategory.tick();
   if(op==='undo')await s.autoCategory.undo();
   const st=s.autoCategory.public();
   card(st.current?.title||st.current?.exe||'Категория Twitch',options(st.settings,names),[save,button('check','Проверить'),button('undo','Отменить смену')]);
 }else if(page==='shout'){
   const names={autoRaid:'После рейда',announce:'Писать в чат',command:'Команда',text:'Текст сообщения'};
   if(op==='save')s.saveNative('shoutout',{...s.config.shoutout,...update(names)});
   if(op==='send'&&!p.login?.trim())throw Error('Введите логин Twitch');
   if(op==='send'&&p.login?.trim())await s.shoutout({login:p.login.trim().replace(/^@/,'')});
   card('Рекомендовать канал',[text('login','Логин Twitch')],[button('send','Отправить')]);
   card('Автоматические шаут-ауты',options(s.config.shoutout,names),[save]);
 }else if(page==='clips'){
   const names={enabled:'Автомоменты',clip:'Публиковать клипы Twitch',clipDuration:'Длина клипа, с',marker:'Добавлять маркер',replay:'Сохранять повтор',useMic:'Учитывать микрофон',sensitivity:'Чувствительность 1–10',cooldown:'Интервал, с',maxPerStream:'Лимит за эфир'};
   if(op==='save')s.saveNative('highlights',s.highlights.setSettings({...s.highlights.settings,...update(names)}));
   card('Автоклипы и моменты',options(s.highlights.settings,names),[save]);
 }else if(page==='tts'){
   const t=s.tts,settings=t.settings;
   const names={enabled:'Озвучивать сообщения',volume:'Громкость, %',prefix:'Префикс',voiceCommand:'Команда голоса',maxDuration:'Длительность, с'};
   if(op==='save')settings.update({...update(names),defaultVoice:p.defaultVoice});
   if(['skip','clear','togglePause','say'].includes(op))t.control(op,p);
   const st=t.summary(),v=settings.data;
   card('Очередь · '+st.queue+'    Плееры · '+st.players,[],[button('togglePause',st.paused?'Продолжить':'Пауза'),button('skip','Пропустить'),button('clear','Очистить')],{link:link('player')});
   const voices=Object.fromEntries(v.voices.filter(x=>x.enabled).map(x=>[x.id,x.id]));
   card('Озвучка чата',[...options(v,names),field('defaultVoice','Голос',v.defaultVoice,voices)],[save]);
   card('Проверка в эфире',[text('text','Фраза'),field('voiceId','Голос',v.defaultVoice,voices)],[button('say','В очередь')]);
 }else if(page==='deck'){
   if(op==='run')await s.runMacro(id);
   for(const m of s.macros.list)card(m.name,[],[button('run','Выполнить')],{id:m.id});
 }else if(page==='donate'){
   if(op==='save')s.editNativeGoal(id,p);
   for(const g of s.nativeGoals())card(g.title+'   ·   '+g.total+' / '+g.target+' '+g.currency,[field('title','Название',g.title),field('target','План',g.target)],[save],{id:g.goalId,link:'http://localhost:3777/overlay?goal='+encodeURIComponent(g.goalId)});
 }
 return cards;
}
export function attachSections(service,mode){
 const input=createInterface({input:process.stdin,crlfDelay:Infinity});
 input.on('line',async line=>{
   if(!line.startsWith('SECTION '))return;
   let req;
   try{req=JSON.parse(line.slice(8))}catch{return}
   const {page,op,id,fields}=req;
   if((mode==='donate')!==(page==='donate'))return;
   const reply=data=>process.stdout.write('SECTION '+JSON.stringify({page,...data})+'\n');
   try{reply({cards:await section(service,page,op,id,fields)})}
   catch(e){reply({error:String(e.message).slice(0,200)})}
 });
}
