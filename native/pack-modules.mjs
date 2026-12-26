import fs from 'node:fs';
import {filename,pack,revision} from './updates.mjs';
const version=Number(process.argv[2]||revision);
if(!Number.isSafeInteger(version)||version<revision||version>999999999)throw Error('Invalid revision');
fs.mkdirSync('modules',{recursive:true});
for(const mode of ['panel','donate']){
  fs.writeFileSync('modules/'+filename(mode,version),pack('package/services/'+mode,mode,version));
}
