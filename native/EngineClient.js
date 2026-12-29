// The Studio launcher owns stdin and stdout. Never dial an external OBS instance.
import {EventEmitter} from 'node:events';
import {createInterface} from 'node:readline';
export class ObsClient extends EventEmitter {
  constructor() {
    super();
    this.connected=false;
    this.url='KR4V3R Studio';
    this.error=null;
    this.pending=new Map();
    this.seq=0;
    this.meters=false;
  }
  status(){return {connected:this.connected,url:this.url,error:this.error}}
  async start(){
    if(this.input)return;
    this.input=createInterface({input:process.stdin,crlfDelay:Infinity});
    this.input.on('line',line=>{
      let msg;
      try{msg=JSON.parse(line)}catch{return}
      if(msg.event){
        if(this.connected)this.emit('event',msg.event,msg.data||{});
        return;
      }
      const job=this.pending.get(msg.id);
      if(!job)return;
      clearTimeout(job.timer);
      this.pending.delete(msg.id);
      if(msg.error)job.reject(new Error(msg.error));
      else job.resolve(msg.data||{});
    });
    this.input.on('close',()=>this.stop());
    try{
      await this.request('StudioHello');
      await this.request('GetVersion');
      this.connected=true;
      this.error=null;
      this.emit('status');
      await this.request('StudioMeters',{active:this.meters});
      if(process.env.GITHUB_ACTIONS && process.env.KR4V3R_UI_CHECK==='1'){
        const [snapshot,program,list,stream]=await Promise.all(['StudioCaptures','GetCurrentProgramScene','GetSceneList','GetStreamStatus'].map(type=>this.request(type)));
        if(!snapshot.scene || snapshot.scene!==program.currentProgramSceneName || !list.scenes.length || typeof stream.outputActive!=='boolean')throw Error('Scene mismatch');
        await this.request('GetSceneItemList',{sceneName:snapshot.scene});
        process.stdout.write('STUDIO_ENGINE_OK\n');
      }
    }catch(e){
      if(!this.input)return;
      if(process.env.GITHUB_ACTIONS)process.stdout.write('ENGINE_FAIL '+e.message+'\n');
      this.connected=false;
      this.error=e.message;
      this.emit('status');
      this.retry=setTimeout(()=>{this.stop();this.start()},2500);
    }
  }
  stop(){
    clearTimeout(this.retry);
    const input=this.input;
    this.input=null;
    input?.removeAllListeners();
    input?.close();
    this.connected=false;
    for(const job of this.pending.values()){
      clearTimeout(job.timer);
      job.reject(Error('Studio остановлена'));
    }
    this.pending.clear();
  }
  reconfigure(){}
  setMeters(on){
    if(!!on===this.meters)return;
    this.meters=!!on;
    if(this.connected)this.request('StudioMeters',{active:this.meters}).catch(()=>{});
  }
  studioMoment(data){return this.request('StudioMoment',data)}
  studioCategory(cfg){return this.request('StudioCategory',cfg)}
  call(type,data){
    if(!this.connected)return Promise.reject(Error('Studio не подключена'));
    if(typeof type!=='string'||type.startsWith('Studio')&&type!=='StudioCaptures')
      return Promise.reject(Error('Недоступная команда'));
    return this.request(type,data);
  }
  request(type,data={}){
    return new Promise((resolve,reject)=>{
      if(this.pending.size>=256)throw Error('Studio занята');
      const id=++this.seq;
      const timer=setTimeout(()=>{this.pending.delete(id);reject(Error('Нет ответа Studio: '+type))},10000);
      this.pending.set(id,{resolve,reject,timer});
      process.stdout.write('ENGINE '+JSON.stringify({id,type,data})+'\n');
    });
  }
}
