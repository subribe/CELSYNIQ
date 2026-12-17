from playwright.sync_api import sync_playwright
from pathlib import Path
import json
with sync_playwright() as p:
 b=p.chromium.launch(executable_path=__import__('os').environ.get('CHROMIUM'),args=['--no-sandbox','--disable-gpu'])
 page=b.new_page(viewport={'width':390,'height':860},color_scheme='dark')
 page.on("pageerror",lambda e: print("ERROR",e))
 n=dict(online=True,seq=480,age=25,p15=21.125,p30=21.21,examples=0,n=420,cap=49152,samples=420,m15=.133,m30=.236,flat=.535,fs=True,saved=7,us=2310,stack=4752)
 errors=[]
 page.on('pageerror',lambda e:errors.append(str(e)))
 calls=[]
 from urllib.parse import parse_qs
 info=dict(nn=n,clockTime='06:20',wifi=True,timeOk=True,sensorOk=True,temperature=21.43,forecast=[],uncertainty=[],schedule='',token="a",mode="Inteligentny",commandSeq=1)
 def route(r):
  if r.request.url.endswith('/api/set'):
   args=parse_qs(r.request.post_data);key=args['key'][0];calls.append(key);info[key]=args['value'][0];info['commandSeq']+=1
   r.fulfill(json={'queued':True});return
  if '/api/' not in r.request.url:r.fulfill(content_type='text/html',body=Path('web/index.html').read_text());return
  r.fulfill(json=info)
 page.route('**/*',route);page.goto('http://test.local/')
 page.click('button[data-tab=neuron]');page.wait_for_timeout(400)
 
 print(page.evaluate("document.body.scrollWidth"))
 page.screenshot(path='/tmp/ui.png')
 for width in [320,360,412,1280]:
  page.set_viewport_size(dict(width=width,height=820))
  print(width,page.evaluate('document.documentElement.scrollWidth'))
  assert page.evaluate('document.documentElement.scrollWidth')<=width
 assert '21,21' in page.locator('#nn30').inner_text()
 page.evaluate("renderNeuron({nn:{online:true,age:151,seq:1,p30:21.3}})")
 assert page.locator('#nn30').inner_text()=='—'
 assert page.locator('#nnReset').is_disabled()
 page.on("dialog",lambda d:d.accept())
 page.click('button[data-tab=schedule]')
 page.click('#quickPlan')
 page.wait_for_timeout(1200)
 assert calls==['schedule','mode'],calls
 assert info['schedule']=='08:00-20:00,22,1\n20:00-08:00,19,1'
 assert not errors,errors
 print('PASS mobile widths, stale forecasts, reset lock, setup wizard and plan (mock)')
 b.close()
