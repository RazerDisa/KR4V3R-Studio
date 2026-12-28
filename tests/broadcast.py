import importlib.util
import tempfile
from pathlib import Path
from unittest.mock import patch
spec=importlib.util.spec_from_file_location('broadcast','native/twitch-broadcast.py')
m=importlib.util.module_from_spec(spec)
spec.loader.exec_module(m)
slot='a'*32
client='studio12345678'
uid='123'
account=dict(user_id=uid,client_id=client,login='fixture',scopes=[m.SCOPE])
token=dict(access_token='fixtureAccess',refresh_token='fixtureRefresh')
def fake(url,form=None,headers=None):
    if url.endswith('/device'):
        assert form==dict(client_id=client,scopes=m.SCOPE)
        return dict(device_code='hidden',user_code='visible',expires_in=300)
    if url.endswith('/token'):
        assert form['client_id']==client
        return token
    if url.endswith('/validate'):
        assert headers['Authorization']=='OAuth fixtureAccess'
        return account
    if url.endswith('/revoke'):return {}
    assert url=='https://api.twitch.tv/helix/streams/key?broadcaster_id=123'
    assert headers=={'Authorization':'Bearer fixtureAccess','Client-Id':client}
    return {'data':[{'stream_key':'test-key'}]}
with tempfile.TemporaryDirectory() as tmp, patch.object(m,'emit') as emit, patch.object(m.time,'sleep'):
    m.ROOT=Path(tmp)
    m.request=fake
    m.run('login',slot,client)
    emit.assert_called_with(login='fixture')
    saved=m.ROOT/(slot+'.bin')
    assert b'fixture' not in saved.read_bytes()
    m.run('validate',slot)
    emit.assert_called_with(valid=True)
    m.run('stream',slot)
    emit.assert_called_with(key='test-key')
    with patch.object(m,'request',side_effect=[m.HTTPError('validate',401,'expired',{},None),token,account,{'data':[{'stream_key':'renewed'}]}]) as req:
        m.run('stream',slot)
        assert req.call_args_list[1].args[1]['grant_type']=='refresh_token'
        emit.assert_called_with(key='renewed')
    account['user_id']='456'
    try:m.run('stream',slot)
    except ValueError as e:assert str(e)=='identity'
    else:raise AssertionError('Changed broadcaster accepted')
    account['user_id']=uid
    account['scopes']=[]
    try:m.run('stream',slot)
    except ValueError as e:assert str(e)=='identity'
    else:raise AssertionError('Missing scope accepted')
    m.run('logout',slot)
    assert not saved.exists()
