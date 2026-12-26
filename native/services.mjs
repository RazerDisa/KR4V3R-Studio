// Optional local workers. Credentials stay in the user's private Studio data folder.
import fs from 'node:fs';
import path from 'node:path';
import {fileURLToPath} from 'node:url';
const base = path.dirname(fileURLToPath(import.meta.url));
const root = path.resolve(base, '../config/studio-services');
const mode = process.argv[2];
if (!['panel','donate'].includes(mode)) throw Error('Unknown module');
const dir = path.join(root, mode);
fs.mkdirSync(dir,{recursive:true});
delete process.env.PORT;
delete process.env.HOST;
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
try {
    if (mode === 'panel') {
        const {startPanel} = await import('./panel/lib/panel-server.js');
        service = await startPanel({dataDir:path.join(dir,'data'),configPath:path.join(dir,'config.json')});
        const publish=()=>{ const s=service.twitch.publicState(); process.stdout.write("ACCOUNT "+JSON.stringify({name:s.loggedIn?s.user?.displayName:"",online:!!(s.loggedIn&&s.eventsub==="connected"),viewers:s.stream?.live?s.stream.viewers:null})+"\n"); };
        service.twitch.on("state",publish); publish();
    } else {
        const {startServer} = await import('./donate/lib/app.js');
        service = await startServer({dataDir:dir,host:'127.0.0.1',port:3777});
    }
    process.stdout.write('STUDIO_READY\n');
} catch (error) {
    process.stdout.write(error.code === 'EADDRINUSE' ? 'STUDIO_BUSY\n' : 'STUDIO_ERROR\n');
    process.exitCode = 1;
    setTimeout(()=>process.exit(1),100);
}
