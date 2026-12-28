import http.server, threading
server=http.server.ThreadingHTTPServer(('127.0.0.1',0),http.server.SimpleHTTPRequestHandler)
threading.Thread(target=server.serve_forever,daemon=True).start()
from playwright.sync_api import sync_playwright
with sync_playwright() as p:
 b=p.chromium.launch(executable_path='/usr/bin/google-chrome',args=['--no-sandbox'])
 page=b.new_page(viewport={'width':1050,'height':750})
 page.on('pageerror',lambda e: print(e))
 page.route('**/*',lambda r:r.continue_() if r.request.url.startswith('http://127.0.0.1') else r.abort())
 page.goto(f'http://127.0.0.1:{server.server_port}/native/glass/settings.html')
 page.set_default_timeout(3000)
 page.evaluate("window.kr4StudioOverlay=(url)=>window.target=url")
 page.locator('#f-channel').fill('Live_el')
 page.click('#addChat')
 assert page.evaluate('window.target')==f'http://127.0.0.1:{server.server_port}/glass/index.html'
 f=page.frames[1]
 f.wait_for_selector('.bubble')
 skins=set()
 for key in page.locator('#f-theme option').evaluate_all('os=>os.map(o=>o.value)'):
  page.select_option('#f-theme',key)
  f.wait_for_function('t=>document.body.dataset.skin===t',arg=key)
  skins.add(f.eval_on_selector('.bubble','e=>getComputedStyle(e).background'))
 print(len(skins))
 assert len(skins)==15
 page.screenshot(path='/tmp/g.png')
 page.reload()
 assert page.locator('#f-theme').input_value()=='broadcast'
 assert page.locator('#f-channel').input_value()=='live_el'
 b.close()