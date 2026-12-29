"""Transport for Studio native mode. Credentials remain in the Windows vault."""
import asyncio, json, os, re, sys, time, threading, runpy
from pathlib import Path
from urllib.parse import urlencode,urlsplit
from urllib.request import build_opener,Request
from urllib.error import HTTPError
from websockets.asyncio.client import connect

base=Path(__file__).resolve().parent
oauth=runpy.run_path(str(base/'twitch-broadcast.py'))
send=oauth['emit']
client='hqdrqrfpns9xf36wmmtau0r95eyg89'
scopes='clips:edit channel:manage:broadcast moderator:manage:shoutouts moderator:read:followers channel:read:subscriptions bits:read user:read:chat user:write:chat'
extra_scopes='moderator:manage:announcements moderator:manage:chat_settings moderator:manage:chat_messages channel:edit:commercial channel:manage:redemptions'
path=oauth['ROOT']/'automation.bin'
oauth['authorize'].__globals__['SCOPE']=scopes+(' '+extra_scopes if sys.argv[-1]=='extended' else '')
state={}
lock=threading.RLock()
seen={}
previous=None
def session(login=False):
    with lock:
        if login:
            state.update(client=client,token=oauth['authorize'](client))
        else:
            state.update(json.loads(oauth['protect'](path.read_bytes(),True)))
        def validate():
            return oauth['request'](oauth['ID']+'validate',headers={'Authorization':'OAuth '+state['token']['access_token']})
        try:
            user=validate()
        except HTTPError as exc:
            if exc.code!=401 or login: raise
            state['token']=oauth['request'](oauth['ID']+'token',dict(client_id=client,grant_type='refresh_token',refresh_token=state['token']['refresh_token']))
            oauth['save'](path,state)
            user=validate()
        if user['client_id']!=client or not user['user_id'].isdigit() or not set(scopes.split())<=set(user['scopes']):raise ValueError()
        if not login and user['user_id']!=state['uid']:raise ValueError()
        state.update(uid=user['user_id'],login=user['login'],grants=user['scopes'])
        if login:oauth['save'](path,state)
        return user['login']

def api(route,query=None,body=None,method='GET',retry=True):
    url='https://api.twitch.tv/helix/'+route+('?'+urlencode(query) if query else '')
    headers={'Client-Id':client,'Authorization':'Bearer '+state['token']['access_token'],'Content-Type':'application/json'}
    req=Request(url,json.dumps(body).encode() if body is not None else None,headers,method=method)
    try:
        with build_opener(oauth['NoRedirect']).open(req,timeout=10) as res:return json.loads(res.read() or b'{}')
    except HTTPError as exc:
        if exc.code!=401 or not retry:raise
        session()
        return api(route,query,body,method,False)

def action(msg):
    global previous
    op=msg.get('op')
    uid=state['uid']
    try:
        if op!='totals' and time.time()-msg.get('created',time.time())>15:
            raise TimeoutError()
        if op=='clip':
            result=api('clips',{'broadcaster_id':uid,'duration':max(5,min(60,int(msg.get('duration') or 30)))},method='POST')
            if not result.get('data'):raise ValueError()
        elif op=='marker':api('streams/markers',body={'user_id':uid,'description':msg.get('text','')[:140] or 'KR4V3R Studio'},method='POST')
        elif op=='title':
            api('channels',{'broadcaster_id':uid},{'title':msg['text'].strip()[:140]},'PATCH')
        elif op=='ad':
            length=int(msg.get('length') or 30)
            if length not in (30,60,90,120,150,180):raise ValueError()
            api('channels/commercial',body=dict(broadcaster_id=uid,length=length),method='POST')
        elif op=='notice':
            api('chat/announcements',dict(broadcaster_id=uid,moderator_id=uid),
                dict(message=msg['text'][:450],color=msg.get('color') or 'primary'),'POST')
        elif op=='clearChat':
            api('moderation/chat',dict(broadcaster_id=uid,moderator_id=uid),method='DELETE')
        elif op=='chatMode':
            params=dict(broadcaster_id=uid,moderator_id=uid)
            key={'emote':'emote_mode','followers':'follower_mode','slow':'slow_mode','subs':'subscriber_mode','unique':'unique_chat_mode'}[msg['mode']]
            active=api('chat/settings',params)['data'][0][key]
            on={'on':True,'off':False,'toggle':not active}[msg.get('choice') or 'toggle']
            patch={key:on}
            if on and key=='slow_mode':patch['slow_mode_wait_time']=min(120,max(3,int(msg.get('seconds') or 30)))
            if on and key=='follower_mode':patch['follower_mode_duration']=min(129600,max(0,int(msg.get('minutes') or 0)))
            api('chat/settings',params,patch,'PATCH')
        elif op=='reward':
            route='channel_points/custom_rewards'
            rows=api(route,dict(broadcaster_id=uid,only_manageable_rewards='true'))['data']
            reward=next(x for x in rows if (x['id']==msg['rewardId'] if msg.get('rewardId') else x['title'].casefold()==msg['reward'].casefold()))
            choice=msg.get('choice') or 'toggle'
            field='is_paused' if choice in ('pause','unpause','togglePause') else 'is_enabled'
            value={'pause':True,'unpause':False,'on':True,'off':False,'toggle':not reward[field],'togglePause':not reward[field]}[choice]
            api(route,dict(broadcaster_id=uid,id=reward['id']),{field:value},'PATCH')
        elif op=='shout':
            login=msg['login']
            if not re.fullmatch('[a-z0-9_]{1,25}',login):raise ValueError()
            target=api('users',{'login':login})['data'][0]['id']
            api('chat/shoutouts',dict(from_broadcaster_id=uid,moderator_id=uid,to_broadcaster_id=target),method='POST')
        elif op=='announce':
            result=api('chat/messages',body=dict(broadcaster_id=uid,sender_id=uid,message=msg['text'][:450]),method='POST')
            if not result['data'][0].get('is_sent'):raise ValueError()
        elif op in ('category','undo'):
            game=previous if op=='undo' else msg.get('game')
            if not game and op=='category':
                found=api('games',{'name':msg['title']})['data']
                if found:game=found[0]['id']
            if not game or not game.isdigit():raise ValueError()
            before=api('channels',{'broadcaster_id':uid})['data'][0]['game_id']
            if before!=game:
                api('channels',{'broadcaster_id':uid},dict(game_id=game),method='PATCH')
                previous=before
        elif op=='totals':
            values={}
            for key,route in [('followers','channels/followers'),('subscribers','subscriptions')]:
                try:values[key]=api(route,dict(broadcaster_id=uid,first=1))['total']
                except HTTPError:pass
            send(totals=values)
            return
        else:return
        send(done=op,tag=msg.get('tag',''))
    except Exception as exc:send(failed=op,status=getattr(exc,'code',0),tag=msg.get('tag',''))

def event(packet):
    meta=packet['metadata']
    key=meta['message_id']
    if key in seen:return
    seen[key]=True
    if len(seen)>2048:seen.pop(next(iter(seen)))
    item=packet['payload']['event']
    kind=meta['subscription_type']
    if kind.startswith('channel.chat.') and item.get('source_broadcaster_user_id') not in (None,'',state['uid']):return
    if kind=='channel.chat.message_delete':send(deleted=item['message_id'])
    elif kind=='channel.chat.clear_user_messages':send(purged=item['target_user_login'])
    elif kind=='channel.chat.clear':send(clearChat=True)
    elif kind=='channel.chat.message':
        if item.get('channel_points_custom_reward_id') or item.get('source_broadcaster_user_id') not in (None,'',state['uid']):return
        badges={b['set_id'] for b in item.get('badges',[])}
        fragments=item['message'].get('fragments',[])
        clean=''.join(f['text'] for f in fragments if f['type']!='emote') if fragments else item['message']['text']
        send(chat=item['message']['text'][:500],clean=clean[:500],id=item.get('message_id',''),user=item['chatter_user_login'],
             mod=bool(badges & {'broadcaster','moderator'}),sub=bool(badges & {'subscriber','founder'}),vip='vip' in badges)
    elif kind=='channel.raid':send(raid=item['from_broadcaster_user_login'])
    elif kind=='channel.subscribe' and item.get('is_gift'):return
    else:
        label={'channel.follow':'follow','channel.subscribe':'sub','channel.subscription.gift':'gift','channel.subscription.message':'resub','channel.cheer':'cheer'}.get(kind)
        if label:send(kind=label,amount=item.get('total') or item.get('bits') or 1)

async def subscribe(sid):
    uid=state['uid']
    for name in ['chat.message','chat.message_delete','chat.clear','chat.clear_user_messages','follow','subscribe','subscription.gift','subscription.message','cheer','raid']:
        cond={'broadcaster_user_id':uid}
        if name=='follow':cond['moderator_user_id']=uid
        if name.startswith('chat.'):cond['user_id']=uid
        if name=='raid':cond={'to_broadcaster_user_id':uid}
        data=dict(type='channel.'+name,version='2' if name=='follow' else '1',condition=cond,transport=dict(method='websocket',session_id=sid))
        try:await asyncio.to_thread(api,'eventsub/subscriptions',None,data,'POST')
        except HTTPError as exc:
            if name=='chat.message' or exc.code not in (400,403):raise
            send(missing=name)
    send(connected=state['login'],grants=state.get('grants',[]))

async def start(url):
    endpoint=urlsplit(url)
    if endpoint.scheme!='wss' or endpoint.hostname!='eventsub.wss.twitch.tv' or endpoint.port not in (None,443):raise ValueError()
    ws=await connect(url,ping_interval=None,open_timeout=12,close_timeout=3)
    try:
        hello=json.loads(await asyncio.wait_for(ws.recv(),12))
        return ws,hello['payload']['session']['id']
    except Exception:
        await ws.close()
        raise

async def events():
    while True:
        ws=None
        try:
            ws,sid=await start('wss://eventsub.wss.twitch.tv/ws')
            await subscribe(sid)
            while True:
                data=json.loads(await asyncio.wait_for(ws.recv(),25))
                kind=data['metadata']['message_type']
                if kind=='notification':event(data)
                elif kind=='session_reconnect':
                    old=ws
                    ws,sid=await start(data['payload']['session']['reconnect_url'])
                    await old.close()
                elif kind=='revocation':raise ValueError()
        except Exception:send(disconnected=True)
        finally:
            if ws:await ws.close()
        await asyncio.sleep(10)

async def main():
    await asyncio.to_thread(session,sys.argv[-1] in ('login','extended'))
    jobs=asyncio.Queue(64)
    loop=asyncio.get_running_loop()
    def read():
        for line in sys.stdin:
            try:asyncio.run_coroutine_threadsafe(jobs.put(json.loads(line)),loop).result()
            except Exception:break
        os._exit(0)
    threading.Thread(target=read,daemon=True).start()
    async def commands():
        while True:
            msg=await jobs.get()
            if msg.get('op')=='logout':
                with lock:
                    path.unlink(missing_ok=True)
                    try:oauth['request'](oauth['ID']+'revoke',dict(client_id=client,token=state['token']['access_token']))
                    except Exception:send(revokeFailed=True)
                os._exit(0)
            await asyncio.to_thread(action,msg)
    async def check():
        while True:
            await asyncio.sleep(3300)
            await asyncio.to_thread(session)
    await asyncio.gather(events(),commands(),check())

if __name__=='__main__':
    try:
        if sys.argv[-1]=='test':
            state['uid']='1'
            output=[]
            send=lambda **kw:output.append(kw)
            def fixture(name,key,**kw):
                event(dict(metadata=dict(subscription_type='channel.'+name,message_id=key),payload=dict(event=kw)))
            fixture('follow','1')
            fixture('follow','1')
            fixture('subscribe','2',is_gift=True)
            fixture('subscription.gift','3',total=5)
            fixture('chat.message','4',channel_points_custom_reward_id='x')
            fixture('chat.message','5',source_broadcaster_user_id='2')
            fixture('chat.message','6',message={'text':'!!! hello'},chatter_user_login='viewer',badges=[])
            assert output==[dict(kind='follow',amount=1),dict(kind='gift',amount=5),dict(chat='!!! hello',clean='!!! hello',user='viewer',mod=False,sub=False,vip=False,id='')]
            fixture('chat.message_delete','7',message_id='abc')
            fixture('chat.clear_user_messages','8',target_user_login='viewer')
            assert output[-2:]==[{'deleted':'abc'},{'purged':'viewer'}]
            requests=[]
            def mock_api(route,query=None,body=None,method='GET',**kw):
                requests.append((route,query,body,method))
                return {'data':[{'slow_mode':False,'id':'9','is_enabled':False,'is_paused':False}]}
            api=mock_api
            action(dict(op='chatMode',mode='slow',seconds=999))
            assert requests[-1][2]==dict(slow_mode=True,slow_mode_wait_time=120)
            action(dict(op='reward',choice='pause',rewardId='9'))
            assert requests[-1][2]==dict(is_paused=True)
            action(dict(op='ad',length=31))
            assert output[-1]['failed']=='ad'
            action(dict(op='clearChat',created=1))
            assert output[-1]['failed']=='clearChat' and len(requests)==4
            print('Studio EventSub deduplication, gift and reward tests passed')
        else:asyncio.run(main())
    except Exception:
        send(error='account')
        sys.exit(1)
