"""Public Studio updater. Keep the same JSON protocol as the Qt update dialog."""
import hashlib,json,re,sys,time,uuid
from pathlib import Path
from urllib.request import build_opener,Request,HTTPRedirectHandler
from urllib.error import HTTPError,URLError
from urllib.parse import urlsplit
CURRENT='0.8.18'
API='https://api.github.com/repos/RazerDisa/KR4V3R-Studio/releases'
NAME='KR4V3R-Studio-Setup-x64.exe'

class Failure(Exception):pass
class NoRedirect(HTTPRedirectHandler):
    def redirect_request(self,*args):return None
def emit(**data):print(json.dumps(data),flush=True)
def version(tag):
    if re.fullmatch(r'v(?:0|[1-9]\d{0,6})(?:\.(?:0|[1-9]\d{0,6})){2}',tag):
        return tuple(map(int,tag[1:].split('.')))
def select(rows):
    if not isinstance(rows,list):raise Failure('format')
    releases=[r for r in rows if not r.get('draft') and not r.get('prerelease') and version(r['tag_name'])]
    if not releases:raise Failure('empty')
    latest=max(releases,key=lambda r:version(r['tag_name']))
    if version(latest['tag_name'])<=version('v'+CURRENT):return dict(current=CURRENT)
    asset=next((x for x in latest['assets'] if x['name']==NAME and x['state']=='uploaded'),None)
    if not asset or type(asset['id'])!=int or asset['id']<=0 or type(asset['size'])!=int or not 1<=asset['size']<=2**30 or not re.fullmatch('sha256:[a-f0-9]{64}',asset.get('digest') or ''):raise Failure('format')
    return dict(current=CURRENT,tag=latest['tag_name'],notes=(latest.get('body') or '')[:10000],id=asset['id'],size=asset['size'],digest=asset['digest'])
def fetch(url,binary=False,follow=True):
    try:
        headers={'User-Agent':'KR4V3R-Studio','Accept':'application/octet-stream' if binary else 'application/vnd.github+json'}
        return build_opener(NoRedirect).open(Request(url,headers=headers),timeout=120 if binary else 20)
    except HTTPError as exc:
        if binary and follow and exc.code in (301,302,303,307,308):
            dest=exc.headers.get('Location','')
            parsed=urlsplit(dest)
            if parsed.scheme!='https' or not (parsed.hostname or '').endswith('.githubusercontent.com') or parsed.username or parsed.password or parsed.port:raise Failure('format')
            return fetch(dest,True,False)
        if exc.code==429 or exc.headers.get('X-RateLimit-Remaining')=='0':raise Failure('rate')
        if exc.code in (401,403,404):raise Failure('access')
        raise Failure('network')
def run(directory,tag='',digest=''):
    with fetch(API+'?per_page=100') as response:
        data=response.read(8388609)
        if len(data)>8388608:raise Failure('format')
        release=select(json.loads(data))
    if not tag:return release
    if release.get('tag')!=tag or release.get('digest')!=digest:raise Failure('changed')
    directory.mkdir(exist_ok=True,parents=True)
    name=str(uuid.uuid4())+'.exe'
    partial=directory/(name+'.part')
    try:
        for attempt in range(3):
            url=API+'/assets/'+str(release['id']) if not attempt else 'https://github.com/RazerDisa/KR4V3R-Studio/releases/download/'+tag+'/'+NAME
            try:
                h=hashlib.sha256();size=0;last=-1
                with fetch(url,True) as res,partial.open('xb') as out:
                    while block:=res.read(262144):
                        size+=len(block)
                        if size>release['size']:raise Failure('integrity')
                        h.update(block);out.write(block)
                        pct=size*100//release['size']
                        if pct!=last:emit(progress=pct);last=pct
                if size!=release['size'] or 'sha256:'+h.hexdigest()!=digest:raise Failure('integrity')
                partial.rename(directory/name)
                return dict(release,name=name)
            except (Failure,URLError,TimeoutError) as err:
                if str(err) in ('format','integrity') or attempt==2:raise
                partial.unlink(missing_ok=True)
                time.sleep(attempt+1)
    finally:partial.unlink(missing_ok=True)
if __name__=='__main__':
    try:emit(**run(Path(sys.argv[1]),*sys.argv[2:]))
    except Failure as err:emit(error=str(err))
    except (PermissionError,FileExistsError):emit(error='disk')
    except Exception:emit(error='download' if len(sys.argv)>2 else 'network')
