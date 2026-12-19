from pathlib import Path
import base64,collections,re,csv,hashlib,subprocess,tempfile
import yaml
html=Path('web/index.html').read_text(); app=Path('CELSYNIQ/App.cpp').read_text(); hdr=Path('CELSYNIQ/BuildConfig.h').read_text()
ids=re.findall(r'\bid="([^"]+)"',html);assert not [k for k,n in collections.Counter(ids).items() if n>1]
assert not (set(re.findall(r"\$\('([^']+)'\)",html))-set(ids))
with tempfile.TemporaryDirectory() as d:
 js=Path(d)/'web.js';js.write_text(html.split('<script>',1)[1].split('</script>',1)[0]);subprocess.run(['node','--check',str(js)],check=True)
imgs=re.findall(r'<img class="brandLogo [^"]+" src="data:image/png;base64,([^"]+)" alt="CELSYNIQ">',html)
assert len(imgs)==2
for x,name in zip(imgs,['dark','light']):assert base64.b64decode(x,validate=True)==Path('assets/logo-celsyniq-'+name+'.png').read_bytes()
assert 'HYST-2.0-RC1' in hdr and 'PIN_RELAY=16' in hdr
assert 'serviceCode(http.header("X-Celsyniq-Service"))' in app
assert 'rules::hysteresis(' in app and 'rules::relayAllowed(' in app
assert 'safe&&cfg.ventEnable' in app and 'on&&!CELSYNIQ_BENCH_ONLY' in app
assert 'options.add("Harmonogram");options.add("Manualny");options.add("OFF")' in app
assert 'modes.add("auto");modes.add("heat");modes.add("off")' in app
assert html in Path('CELSYNIQ/WebPage.h').read_text()
# Verify actual partition offsets and alignments, known V3 hash; does not compile esp-idf image.
p=Path('CELSYNIQ/partitions.csv');rows=list(csv.reader(x for x in p.read_text().splitlines() if x.strip() and not x.startswith('#')))
last=0x9000
for r in rows:
 name,kind,sub,offset,size,*_=map(str.strip,r);off=int(offset,0);sz=int(size,0);assert off>=last and off%0x1000==0 and sz%0x1000==0;assert kind!='app' or off%0x10000==0;last=off+sz
assert last==0x1000000 and len([r for r in rows if r[1].strip()=='app'])==1
assert hashlib.sha256(p.read_bytes()).hexdigest()==Path('tests/fixtures/v3_partition.sha256').read_text().strip()
for p in Path('home-assistant').glob('*.yaml'):yaml.safe_load(p.read_text())
# CSV header vs actual appends and docs.
header=re.search(r'http\.sendContent\("(epoch;.*?)\\n"\)',app).group(1).split(';');block=app.split('void exportHistory()',1)[1].split('void setupHttp()',1)[0];assert len(header)==len(re.findall(r'\bappend\(',block)),(len(header),len(re.findall(r'\bappend\(',block)))
assert len(header)==len(set(header));doc=Path('docs/CSV_KOLUMNY.md').read_text();assert all('`'+h+'`' in doc for h in header)
print('PASS: JS, HTML ids/logo, HA YAML syntax, CSV schema, firmware contracts, V3 unchanged partition offsets/hash.')
