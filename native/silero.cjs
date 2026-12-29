const {spawn}=require('node:child_process');
const {createInterface}=require('node:readline');
const path=require('node:path');
const fs=require('node:fs');
let child, idle, queue=Promise.resolve();
function stop(p){
  if(child===p)child=null;
  p.kill();
}
function speak(text,voice){
  const python=path.join(process.env.LOCALAPPDATA||'','KR4V3R-Silero','Scripts','python.exe');
  if(!path.isAbsolute(python)||!fs.existsSync(python))throw Error('Сначала запустите Install-Silero.cmd');
  clearTimeout(idle);
  if(!child){
    child=spawn(python,['-I','-u',path.join(__dirname,'silero-worker.py')],{windowsHide:true,stdio:['pipe','pipe','ignore']});
    const p=child;
    p.lines=createInterface({input:p.stdout});
    p.on('close',()=>{if(child===p)child=null});
    p.stdin.on('error',()=>stop(p));
  }
  const p=child;
  return new Promise((resolve,reject)=>{
    const timer=setTimeout(fail,60000);
    function clean(){
      clearTimeout(timer);
      p.off('error',fail);p.off('close',fail);p.lines.off('line',reply);
    }
    function fail(){clean();stop(p);reject(Error('Проверьте установку Silero и текст'))}
    function reply(line){
      const wav=Buffer.from(line,'base64');
      if(wav.length<=44||wav.toString('ascii',0,4)!=='RIFF')return fail();
      clean();idle=setTimeout(()=>stop(p),120000);idle.unref();resolve(wav);
    }
    p.once('error',fail);p.once('close',fail);p.lines.once('line',reply);
    p.stdin.write(JSON.stringify({text,voice})+'\n');
  });
}
module.exports=(text,voice)=>{
  const task=queue.then(()=>speak(text,voice));
  queue=task.catch(()=>{});
  return task;
};
