import assert from 'node:assert/strict';
import path from 'node:path';
import {pathToFileURL} from 'node:url';
const {ClipRequests}=await import(pathToFileURL(path.resolve(process.argv[2],'lib/clip-requests.js')));
let now=100000,active=true;
const calls=[];
const obs={connected:true,async call(){return {outputActive:active,outputDuration:55000}}};
const twitch={publicState:()=>({loggedIn:true}),async action(type,args){
  if(type==='createClip'){calls.push(args.duration);throw Error('mock');}
  return {};
}};
const clips=new ClipRequests({obs,twitch,settings:{clip:false,clipDuration:25},onChange(){},now:()=>now});
const p={source:'voice',phrase:'клип',studioClip:true};
await clips.add(p);
await clips.add(p);
assert.deepEqual(calls,[25]);
now+=16000;
await clips.add({source:'chat',phrase:'клип'});
now+=16000;
active=false;
await clips.add(p);
assert.deepEqual(calls,[25]);
console.log('Native clip, duration, cooldown, offline and chat preferences OK');
