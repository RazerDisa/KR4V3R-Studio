import pathlib
from playwright.sync_api import sync_playwright
with sync_playwright() as pw:
    browser=pw.chromium.launch(executable_path='/usr/bin/google-chrome')
    page=browser.new_page(viewport={'width':800,'height':350})
    page.add_init_script('window.WebSocket=class {constructor(){window.socket=this}}')
    page.goto(pathlib.Path('native/goal.html').resolve().as_uri())
    page.evaluate("""() => {window.progress=value=>window.socket.onmessage({data:JSON.stringify({type:'goals',goals:[
      {kind:'goal',id:'a',name:'Сабы',value,target:10},
      {kind:'goal',id:'b',name:'Фолловеры',value:1,target:20},
      {kind:'counter',id:'c',name:'Счётчик',value:90}
    ]})}); }""")
    first=page.locator('.goal').first
    assert page.locator(".goal").count()==0
    page.evaluate("progress(10)")
    assert first.is_hidden()
    page.evaluate("progress(8);progress(10);progress(11)")
    assert first.is_visible()
    assert page.locator('.done').count()==1
    page.wait_for_timeout(1100)
    assert 'выполнена' in first.evaluate("el=>getComputedStyle(el,'::after').content")
    page.evaluate("progress(0)")
    page.wait_for_timeout(1900)
    assert first.is_visible()
    page.evaluate("progress(12)")
    first.wait_for(state='hidden',timeout=4000)
    page.evaluate("progress(13)")
    assert first.is_hidden() and page.locator('.goal').last.is_visible() and page.locator('.counter').is_visible()
    browser.close()
