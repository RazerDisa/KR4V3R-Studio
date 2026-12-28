"""Twitch device authorization for the native broadcaster only."""
import ctypes as c
import json
from pathlib import Path
import re
import sys
import time
from urllib.error import HTTPError
from urllib.parse import urlencode
from urllib.request import build_opener, HTTPRedirectHandler, Request

ID = 'https://id.twitch.tv/oauth2/'
SCOPE = 'channel:read:stream_key'
ROOT = Path(__file__).resolve().parents[1] / 'config' / 'twitch-broadcast'


class NoRedirect(HTTPRedirectHandler):
    def redirect_request(self, *args):
        return None


def request(url, form=None, headers=None):
    data = urlencode(form).encode() if form else None
    with build_opener(NoRedirect).open(Request(url, data, headers or {}), timeout=12) as res:
        return json.load(res)


class Blob(c.Structure):
    _fields_ = [('size', c.c_uint32), ('data', c.c_void_p)]


def protect(data, decrypt=False):
    buf = c.create_string_buffer(data)
    source = Blob(len(data), c.addressof(buf))
    out = Blob()
    api = c.windll.crypt32
    fn = api.CryptUnprotectData if decrypt else api.CryptProtectData
    if not fn(c.byref(source), None, None, None, None, 1, c.byref(out)):
        raise ValueError('storage')
    try:
        return c.string_at(out.data, out.size)
    finally:
        c.windll.kernel32.LocalFree(c.c_void_p(out.data))


def emit(**obj):
    print(json.dumps(obj), flush=True)


def save(path, state):
    path.parent.mkdir(parents=True, exist_ok=True)
    tmp = path.with_suffix('.tmp')
    tmp.write_bytes(protect(json.dumps(state).encode()))
    tmp.replace(path)


def authorize(client):
    dev = request(ID+'device', dict(client_id=client, scopes=SCOPE))
    emit(code=dev['user_code'])
    end = time.monotonic()+min(1800, int(dev['expires_in']))
    interval = max(1, int(dev.get('interval', 5)))
    while time.monotonic()+interval < end:
        time.sleep(interval)
        try:
            return request(ID+'token', dict(client_id=client, scopes=SCOPE,
                           device_code=dev['device_code'], grant_type='urn:ietf:params:oauth:grant-type:device_code'))
        except HTTPError as err:
            reason = json.load(err).get('message')
            if reason == 'slow_down':
                interval += 5
            elif reason != 'authorization_pending':
                raise ValueError('denied')
    raise ValueError('expired')


def run(action, slot, client=''):
    if not re.fullmatch('[a-f0-9]{32}', slot):
        raise ValueError('profile')
    path = ROOT / (slot+'.bin')
    if action == 'login':
        if not re.fullmatch('[a-zA-Z0-9]{10,64}', client):
            raise ValueError('client')
        state = dict(client=client, token=authorize(client))
    else:
        if action == 'logout':
            try:
                state = json.loads(protect(path.read_bytes(), True))
            finally:
                path.unlink(missing_ok=True)
            request(ID+'revoke', dict(client_id=state['client'], token=state['token']['access_token']))
            emit(done=True)
            return
        state = json.loads(protect(path.read_bytes(), True))
        client = state['client']
    def validate():
        return request(ID+'validate', headers={'Authorization':'OAuth '+state['token']['access_token']})
    try:
        account = validate()
    except HTTPError as err:
        if err.code != 401 or action != 'stream':
            raise
        state['token'] = request(ID+'token', dict(client_id=client, grant_type='refresh_token',
                                 refresh_token=state['token']['refresh_token']))
        save(path, state)
        account = validate()
    uid = account['user_id']
    if (not uid.isdigit() or account['client_id'] != client or SCOPE not in account['scopes']
            or state.get('uid', uid) != uid):
        raise ValueError('identity')
    if action == 'login':
        state['uid'] = uid
        save(path, state)
        emit(login=account['login'])
    elif action == 'stream':
        data = request('https://api.twitch.tv/helix/streams/key?broadcaster_id='+uid,
                       headers={'Authorization':'Bearer '+state['token']['access_token'], 'Client-Id':client})
        key = data['data'][0]['stream_key']
        if not key or len(key)>512 or not key.isprintable():
            raise ValueError('key')
        emit(key=key)
    else:
        emit(valid=True)


if __name__ == '__main__':
    try:
        run(*sys.argv[1:])
    except HTTPError as err:
        emit(error='access' if err.code in (400,401,403) else 'network')
    except (ValueError, KeyError, IndexError, FileNotFoundError):
        emit(error='account')
    except Exception:
        emit(error='network')
