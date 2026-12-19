from playwright.sync_api import sync_playwright
from pathlib import Path
import json
with sync_playwright() as p:
 b=p.chromium.launch(executable_path=__import__('os').environ.get('CHROMIUM'),args=['--no-sandbox','--disable-gpu'])
 page=b.new_page(viewport={'width':390,'height':860},color_scheme='dark')
 page.on("pageerror",lambda e: print("ERROR",e))
 errors=[]
 page.on('pageerror',lambda e:errors.append(str(e)))
 calls=[]
 from urllib.parse import parse_qs
 info=dict(activeHysteresis=0.5,setpoint=22,base="home/thermostat/celsyniq_hyst_DEAD01",clockTime='06:20',wifi=True,timeOk=True,sensorOk=True,temperature=21.43,schedule='',token="a",mode="Manualny",commandSeq=1)
 def route(r):
  if r.request.url.endswith('/api/set'):
   args=parse_qs(r.request.post_data);key=args['key'][0];calls.append(key);info[key]=args['value'][0];info['commandSeq']+=1
   r.fulfill(json={'queued':True});return
  if '/api/' not in r.request.url:r.fulfill(content_type='text/html',body=Path('web/index.html').read_text());return
  r.fulfill(json=info)
 page.route('**/*',route);page.goto('http://test.local/')
 page.set_default_timeout(4000)
 page.wait_for_timeout(400)
 assert '21,50' in page.inner_text('#startAt'),page.inner_text('#startAt')
 assert page.locator('#mode option').all_text_contents()==['Harmonogram','Manualny','OFF']
 for tab in ['overview','settings','control','schedule','diagnostics','info']:
  page.click('button[data-tab='+tab+']')
  for width in [320,390,1280]:
   page.set_viewport_size(dict(width=width,height=820))
   assert page.evaluate('document.documentElement.scrollWidth')<=width,(tab,width)
 assert 'celsyniq_hyst_DEAD01/ha/heartbeat' in page.evaluate("heartbeatYamlFor(state)")
 page.on("dialog",lambda d:d.accept())
 page.click('button[data-tab=schedule]')
 page.click('#quickPlan')
 page.wait_for_timeout(1200)
 assert calls==['schedule','mode'],calls
 assert info['schedule']=='08:00-20:00,22,1\n20:00-08:00,19,1'
 assert info['mode']=='Harmonogram'
 page.click('button[data-tab=overview]')
 page.select_option('#mode',label='OFF')
 page.click('#setMode')
 page.wait_for_timeout(500)
 assert info['mode']=='OFF' and page.is_disabled('#plus')
 assert not errors,errors
 print('PASS mobile widths, three modes, heartbeat, OFF, setup wizard and plan (mock)')
 b.close()
