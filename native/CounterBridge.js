import {createInterface} from 'node:readline';
import fs from 'node:fs';
const pending=new Map(),clients=new Map();
let seq=0;
if(process.env.STUDIO_COUNTERS==='1'){
  createInterface({input:process.stdin,crlfDelay:Infinity}).on('line',line=>{
    if(!line.startsWith('COUNTERS '))return;
    const msg=JSON.parse(line.slice(9));
    const job=pending.get(msg.seq);
    if(job){pending.delete(msg.seq);clearTimeout(job.timeout)}
    if(msg.error){job?.reject(Error(msg.error));return}
    const client=clients.get(msg.page);
    if(client){
      client.list=msg.rows;
      if(msg.changed||job?.sync)client.onChange(client.public());
      for(const row of msg.events)client.notify(row);
    }
    if(job?.sync&&client&&process.env.GITHUB_ACTIONS&&process.env.KR4V3R_UI_CHECK==='1')process.stdout.write('COUNTER_READY '+msg.page+'\n');
    job?.resolve(msg.result);
  });
}
class Collection{
  constructor(opts,page){
    this.page=page;
    this.onChange=opts.onChange;
    this.notify=opts.onDone||opts.onReached;
    this.list=[];
    if(fs.existsSync(opts.path)){
      const rows=JSON.parse(fs.readFileSync(opts.path,'utf8'));
      if(Array.isArray(rows))this.list=rows;
    }
    clients.set(page,this);
    this.action('').catch(e=>console.error(e.message));
  }
  action(op,p={}){
    const id=++seq;
    return new Promise((resolve,reject)=>{
      const timeout=setTimeout(()=>{pending.delete(id);reject(Error('Нет ответа Studio'))},8000);
      pending.set(id,{resolve,reject,timeout,sync:!op});
      process.stdout.write('COUNTERS '+JSON.stringify({page:this.page,seq:id,op,p})+'\n');
    });
  }
}
export class NativeTimers extends Collection{
  constructor(opts){super(opts,'timers')}
  stop(){}
  public(){return this.list.map(t=>({...t,left:t.status==='running'?Math.max(0,t.endsAt-Date.now()):t.left}))}
  findByName(name){return this.list.find(t=>t.name.toLowerCase()===String(name).trim().toLowerCase())}
  add(p){return this.action('add',p)}
  update(timerId,p){return this.action('update',{...p,timerId})}
  start(timerId){return this.action('start',{timerId})}
  reset(timerId){return this.action('reset',{timerId})}
  adjust(timerId,delta){return this.action('adjust',{timerId,delta})}
}
export class NativeGoals extends Collection{
  constructor(opts){super(opts,'goals')}
  public(){return this.list.map(g=>({...g}))}
  needsTotals(){return this.list.some(g=>['followers','subscribers'].includes(g.source))}
  onEvent({kind,amount}){
    if(['follow','sub','resub','gift','cheer'].includes(kind))this.action('event',{kind,amount}).catch(e=>console.error(e.message));
  }
  applyTotals(p){this.action('totals',p).catch(e=>console.error(e.message))}
}
