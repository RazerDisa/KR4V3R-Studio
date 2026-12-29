import {attachSections} from './sections.mjs';
// Optional local workers. Credentials stay in the user's private Studio data folder.
import fs from 'node:fs';
import path from 'node:path';
import {choose,check,revision} from './updates.mjs';
import {pathToFileURL,fileURLToPath} from 'node:url';
const base = path.dirname(fileURLToPath(import.meta.url));
const root = path.resolve(base, '../config/studio-services');
const mode = process.argv[2];
if (!['panel','donate'].includes(mode)) throw Error('Unknown module');
const dir = path.join(root, mode);
fs.mkdirSync(dir,{recursive:true});
delete process.env.PORT;
delete process.env.HOST;
const bundled=path.join(base,mode);
const enabled=process.argv[3]!=='bundled';
let selected=choose(bundled,mode,enabled);
if(mode==='panel'&&process.env.STUDIO_COUNTERS==='1'&&!fs.existsSync(path.join(selected.folder,'lib/counter-bridge.js')))selected=choose(bundled,mode,false);
const moduleUrl=rel=>pathToFileURL(path.join(selected.folder,rel)).href;
let service, closing = false;
async function quit() {
    if (closing) return;
    closing = true;
    setTimeout(()=>process.exit(0),2000).unref();
    try { await service?.close(); } finally { process.exit(0); }
}
process.stdin.once('end',quit);
process.stdin.resume();
process.on('SIGTERM',quit);
function rejectUpdate(){
    try { fs.writeFileSync(path.join(selected.folder,'.rejected'),'startup'); } catch {}
    process.exit(42);
}
const guard=selected.v>revision ? setTimeout(rejectUpdate,20000) : null;
try {
    if (mode === 'panel') {
        const {startPanel} = await import(moduleUrl('lib/panel-server.js'));
        service = await startPanel({dataDir:path.join(dir,'data'),configPath:path.join(dir,'config.json')});
        const publish=()=>{ const s=service.twitch.publicState(); process.stdout.write("ACCOUNT "+JSON.stringify({name:s.loggedIn?s.user?.displayName:"",online:!!(s.loggedIn&&s.eventsub==="connected"),viewers:s.stream?.live?s.stream.viewers:null})+"\n"); };
        service.twitch.on("state",publish); publish();
    } else {
        const {startServer} = await import(moduleUrl('lib/app.js'));
        service = await startServer({dataDir:dir,host:'127.0.0.1',port:3777});
    }
    attachSections(service,mode);
    clearTimeout(guard);
    process.stdout.write('STUDIO_READY\n');
    if(enabled){
        const report=status=>{if(!closing)process.stdout.write('UPDATE '+status+' r'+selected.v+'\n')};
        check(bundled,mode).then(report,e=>report(e.message==='Access'?'ACCESS':'FAILED'));
    }
} catch (error) {
    clearTimeout(guard);
    if(guard && error.code!=='EADDRINUSE')rejectUpdate();
    process.stdout.write(error.code === 'EADDRINUSE' ? 'STUDIO_BUSY\n' : 'STUDIO_ERROR\n');
    process.exitCode = 1;
    setTimeout(()=>process.exit(1),100);
}
