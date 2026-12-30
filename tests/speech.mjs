// The speech process against a local copy of the Edge protocol: node tests/speech.mjs path/to/studio-runtime
import assert from 'node:assert/strict';
import crypto from 'node:crypto';
import http from 'node:http';
import {spawn} from 'node:child_process';
import readline from 'node:readline';
const seen=[];let mode='ok',connections=0;
const frame=(data,op)=>{
  const body=Buffer.from(data),head=body.length<126?Buffer.from([0x80|op,body.length]):Buffer.from([0x80|op,126,body.length>>8,body.length&255]);
  return Buffer.concat([head,body]);
};
const server=http.createServer((q,r)=>r.end());
server.on('upgrade',(req,socket)=>{
  ++connections;
  socket.on('error',()=>{});
  if(mode==='clock'){mode='ok';socket.end(`HTTP/1.1 403 Forbidden\r\nDate: ${new Date(Date.now()+3600e3).toUTCString()}\r\n\r\n`);return;}
  const accept=crypto.createHash('sha1').update(req.headers['sec-websocket-key']+'258EAFA5-E914-47DA-95CA-C5AB0DC85B11').digest('base64');
  socket.write(`HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: ${accept}\r\n\r\n`);
  if(mode==='drop'){socket.end(frame(Buffer.from([3,246]),8));return;}
  let buf=Buffer.alloc(0);
  socket.on('data',(d)=>{
    buf=Buffer.concat([buf,d]);
    for(;;){
      if(buf.length<2)return;
      let n=buf[1]&127,at=2;
      if(n===126){if(buf.length<4)return;n=buf.readUInt16BE(2);at=4;}
      if(buf.length<at+4+n)return;
      const mask=buf.subarray(at,at+4),text=Buffer.from(buf.subarray(at+4,at+4+n)).map((b,i)=>b^mask[i%4]).toString();
      const op=buf[0]&15;buf=buf.subarray(at+4+n);
      if(op===10){seen.push('pong');continue;}
      if(!text.includes('Path:ssml'))continue;
      seen.push({text,url:req.url,ua:req.headers['user-agent']});
      const audio=(fill)=>{const h=Buffer.from('X-RequestId:1\r\nPath:audio\r\n');return Buffer.concat([Buffer.from([h.length>>8,h.length&255]),h,Buffer.alloc(400,fill)]);};
      socket.write(frame('ping',9));
      socket.write(frame('Path:turn.start\r\n\r\n{}',1));
      const first=frame(audio(1),2);
      socket.write(first.subarray(0,7));
      setTimeout(()=>{
        socket.write(first.subarray(7));
        // one message in two fragments
        const whole=audio(2),a=frame(whole.subarray(0,100),2),b=frame(whole.subarray(100),0);a[0]=2;
        socket.write(a);socket.write(b);
        socket.write(frame('X-RequestId:1\r\nPath:turn.end\r\n\r\n{}',1));
      },30);
    }
  });
});
await new Promise((r)=>server.listen(0,'127.0.0.1',r));
const child=spawn(process.argv[2],['speech'],{env:{...process.env,KR4V3R_EDGE_URL:`ws://127.0.0.1:${server.address().port}/edge/v1`},stdio:['pipe','pipe','inherit']});
const lines=readline.createInterface({input:child.stdout})[Symbol.asyncIterator]();
const ask=async(m)=>{child.stdin.write(JSON.stringify(m)+"\n");const {value}=await lines.next();if(process.env.SHOW)console.log(String(value).slice(0,200));return JSON.parse(value);};
const base={engine:'edge',fallback:'none',rate:10,pitch:-20,parts:[{text:'Привет <чат>',voice:'ru-RU-DmitryNeural'},{text:'hello',voice:'en-US-GuyNeural'}]};
let r=await ask({id:1,...base});if(r.error)console.error(r);
assert.equal(r.id,1);assert.equal(r.engine,'edge');
assert.deepEqual(r.data.map((x)=>Buffer.from(x,'base64').length),[800,800]);
const first=seen.find((x)=>x.text);
assert.ok(first.text.includes("<voice name='ru-RU-DmitryNeural'><prosody pitch='-20Hz' rate='+10%' volume='+0%'>Привет &lt;чат&gt;</prosody>"));
assert.match(first.url,/Sec-MS-GEC=[0-9A-F]{16}-[0-9A-F]{64}&Sec-MS-GEC-Version=2-/);assert.match(first.ua,/Edg\//);assert.ok(seen.includes('pong'));
mode='clock';connections=0;r=await ask({id:2,...base,parts:[base.parts[0]]});
assert.equal(r.data?.length,1);assert.equal(connections,2);
mode='drop';connections=0;r=await ask({id:3,...base});
assert.match(r.error,/код 1014/);assert.equal(connections,3);
r=await ask({id:4,engine:'azure',parts:[{text:'x',voice:'v'}]});assert.match(r.error,/ключ/);
r=await ask({id:5,engine:'piper',parts:[{text:'x',voice:'ru_RU-none-medium'}]});assert.match(r.error,/Piper/);
child.stdin.end();server.close();
await new Promise((r)=>child.on('exit',r));
console.log('Speech protocol, clock, retry and errors OK');
