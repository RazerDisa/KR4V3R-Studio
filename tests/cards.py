from playwright.sync_api import sync_playwright
from pathlib import Path
with sync_playwright() as pw:
 b=pw.chromium.launch(executable_path='/usr/bin/google-chrome')
 for tab in ['timers','goals','shout','category','deck']:
  p=b.new_page(viewport={'width':1050,'height':750})
  p.on('pageerror',lambda e: print(e))
  def route(r):
   f=Path('public/'+r.request.url.split('/')[-1].split('#')[0])
   if not f.is_file():return r.fulfill(status=404)
   s=f.read_text()
   if f.name=='app.js':
    s=s.replace('function rpc(msg) {',"""function rpc(msg) {
     if(msg.requestType==='GetSceneList')return Promise.resolve({scenes:[{sceneName:'A'},{sceneName:'B'}]});
     if(msg.requestType==='GetSceneItemList')return Promise.resolve({sceneItems:[{sourceName:msg.requestData.sceneName+' overlay'}]});
    """)+"\nwindow.openEditor=()=>openMacroEditor(null);window.renderStudioTest=()=>{S.settings={port:3000}; S.goals=[{name:\u0027Цель & 1\u0027}]; timersList=[{name:\u0027Перерыв #1\u0027}]; S.pollOverlay={layout:\u0027row\u0027};renderOverlays()};"
   r.fulfill(body=s,content_type={'js':'text/javascript','css':'text/css','html':'text/html'}.get(f.suffix[1:],'text/plain')+';charset=utf-8')
  p.route('**/*',route)
  p.goto('http://127.0.0.1:30877/index.html#studio-'+tab)
  p.wait_for_timeout(240)
  assert p.locator('#studio-page>.card').is_visible(),tab
  print(tab,p.locator('#studio-page>.card').is_visible(),p.locator('#studio-page').inner_text(timeout=1200)[:50])
  if tab=='deck':
   p.evaluate('window.openEditor()')
   p.select_option('#macro-add-type','source')
   p.click('#macro-add',timeout=2000)
   fields=p.locator('#macro-actions select')
   print(fields.all_text_contents())
   for name in ['A','B']:
    fields.first.select_option(name,timeout=2000)
    p.wait_for_timeout(200)
    print(fields.all_text_contents())
    assert name+' overlay' in fields.nth(1).inner_text()
  p.close()

 p=b.new_page()
 p.route('**/*',route)
 p.goto('http://127.0.0.1:3000/index.html')
 p.evaluate("""()=>{history.replaceState({},'','/');window.requests=[];window.confirm=v=>{window.requests.push(v);return false};window.renderStudioTest();document.body.prepend(document.querySelector('#overlays'))}""")
 p.add_script_tag(path='../native/MusicBridge.js')
 p.evaluate("""()=>{let box=document.querySelector('#overlays');box.style='display:block!important;position:fixed;inset:0;overflow:auto;background:black;z-index:2000';box.querySelectorAll('details').forEach(x=>x.open=true)}""")
 buttons=p.locator('#overlays button').filter(has_text='На сцену')
 assert buttons.count()==6,buttons.count()
 for i in range(6):buttons.nth(i).click(timeout=4000)
 requests=p.evaluate('window.requests')
 print(requests)
 assert len(requests)==6
 assert any('wide|' in v and '/poll.html' in v for v in requests)
 assert any('/goal.html?name=' in v and '%26' in v for v in requests)
 assert any('/timer.html?name=' in v and '%23' in v for v in requests)
 assert any('/player' in v for v in requests)
