"""Lokalny rejestrator tylko do odczytu. Python 3.9+. Zakończ Ctrl+C."""
import argparse, base64, csv, datetime, getpass, http.client, ipaddress, json, pathlib, time

FIELDS='firmware bench mode temperature setpoint workingTarget relay physical cycles sensorOk timeOk rtcOk uptime heap psram aiProblem'.split()
NN='n m30 lag paths inside promotions rollbacks alarm stack us block'.split()
def read(ip,secret):
    auth=base64.b64encode(('admin:'+secret).encode()).decode()
    c=http.client.HTTPConnection(ip,timeout=8)
    try:
        c.request('GET','/api/state',headers={'Authorization':'Basic '+auth} if secret else {})
        r=c.getresponse()
        if r.status in (401,403): raise PermissionError()
        if r.status!=200:raise ValueError()
        a=json.loads(r.read(65536))
        if not isinstance(a,dict) or not isinstance(a.get('nn'),dict):raise ValueError()
        return [a.get(k) for k in FIELDS]+[a['nn'].get(k) for k in NN]
    finally:c.close()
def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('ip',type=ipaddress.IPv4Address)
    parser.add_argument('--csv',default='synapse-pomiary.csv',type=pathlib.Path)
    parser.add_argument('--once',action='store_true')
    args=parser.parse_args()
    if not any(args.ip in ipaddress.ip_network(cidr) for cidr in ['10.0.0.0/8','172.16.0.0/12','192.168.0.0/16']):parser.error('Podaj prywatny adres IPv4 termostatu.')
    key=getpass.getpass('Kod WebGUI (Enter przy wyłączonym logowaniu): ')
    with args.csv.open('a',newline='',encoding='utf-8') as out:
        w=csv.writer(out,delimiter=';')
        if not out.tell():w.writerow(['czas','wynik']+FIELDS+NN)
        while True:
            start=time.monotonic()
            stamp=datetime.datetime.now().astimezone().isoformat(timespec='seconds')
            try: row=['OK']+read(str(args.ip),key)
            except PermissionError:raise SystemExit('Sprawdź kod lub adres urządzenia.')
            except (OSError,ValueError,http.client.HTTPException):row=['brak danych']+['']*(len(FIELDS)+len(NN))
            w.writerow([stamp]+row);out.flush()
            print(stamp,row[0],flush=True)
            if args.once:return
            time.sleep(max(1,60-time.monotonic()+start))
if __name__=='__main__':
    try:main()
    except KeyboardInterrupt:pass
