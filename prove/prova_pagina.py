import ctypes,json,threading,time,re
from http.server import BaseHTTPRequestHandler,ThreadingHTTPServer
from urllib.parse import urlparse,parse_qs
from playwright.sync_api import sync_playwright
L=ctypes.CDLL('./libguida.so');D=ctypes.c_double
for f in('tx','ty','vv','gaz','gel'):getattr(L,f).restype=D
L.msg.restype=ctypes.c_char_p;L.azzera.argtypes=[D]*3;L.avanti.argtypes=[D];L.vai.argtypes=[ctypes.c_float]*2+[ctypes.c_int];L.piano.argtypes=[ctypes.c_char_p]
L.azzera(6,1,90);K=threading.Lock();VEL=[1];T={'x':700.,'y':700.,'tar':0};note=['']; rich=[]; agg=[0]
def tempo():
    p=time.time()
    while 1:
        time.sleep(.01);n=time.time()
        with K:L.avanti((n-p)*VEL[0])
        p=n
threading.Thread(target=tempo,daemon=True).start()
class H(BaseHTTPRequestHandler):
    def log_message(s,*a):pass
    def out(s,b,t='text/plain',c=200):
        b=b.encode() if isinstance(b,str) else b;s.send_response(c);s.send_header('Content-Type',t+'; charset=utf-8');s.send_header('Content-Length',str(len(b)));s.end_headers();s.wfile.write(b)
    def do_GET(s):
        u=urlparse(s.path);q={k:float(v[0]) for k,v in parse_qs(u.query).items()};p=u.path
        if p not in('/','/stato'):rich.append(s.path)
        if p=='/':return s.out(open('../pagina/index.html').read(),'text/html')
        with K:
            if p=='/stato':return s.out(json.dumps(dict(az=L.gaz(),el=L.gel(),ok=1,radio=1,st=L.st(),k=L.kk(),n=L.nn(),sc=L.sc(),v=L.vv(),x=int(-L.tx()*728),y=int(L.ty()*728),tx=T['x'],ty=T['y'],tar=T['tar'],ch=24,ix=L.quali()&1,iy=L.quali()>>1&1,sa=L.quali()>>2,mem=1,msg=L.msg().decode())),'application/json')
            if p=='/joy':L.joy(int(q['x']),int(q['y']))
            elif p=='/vai':L.vai(q['a'],q['e'],int(q['v']))
            elif p=='/tara':T.update(q,tar=1)
            elif p=='/assi':L.assi(int(q['ix']),int(q['iy']),int(q['sa']))
            elif p=='/piano':return s.out(note[0])
            elif p[1:] in('ferma','scatta','pausa','riprendi','annulla','zero'):getattr(L,p[1:])()
            else:return s.out('',c=404)
        s.out('ok')
    def do_POST(s):
        b=s.rfile.read(int(s.headers['Content-Length']))
        if s.path=='/aggiorna':agg[0]=len(b);return s.out('ok')
        a,r=b.decode().split('\n',1)
        with K:ok=L.piano(r.encode())
        if ok:note[0]=a
        s.out('ok' if ok else 'no',c=200 if ok else 400)
sv=ThreadingHTTPServer(('127.0.0.1',8123),H);threading.Thread(target=sv.serve_forever,daemon=True).start()
def ok(n,c,x=''):print('OK ' if c else 'NO ',n,x)
with sync_playwright() as pw:
    b=pw.chromium.launch();c=b.new_context(viewport={'width':390,'height':844},has_touch=True);g=c.new_page();err=[];g.on('pageerror',lambda e:err.append(str(e)));g.on('dialog',lambda d:d.accept())
    g.goto('http://127.0.0.1:8123/');g.wait_for_timeout(800);t=lambda i:g.inner_text('#'+i)
    ok('collegata',t('sim')=='Testa collegata');g.screenshot(path='p0.png')
    bb=g.locator('#joy').bounding_box();x,y=bb['x']+75,bb['y']+75
    g.mouse.move(x,y);g.mouse.down();g.mouse.move(x+55,y);g.wait_for_timeout(1500);g.mouse.up();g.wait_for_timeout(500);a=L.tx();g.wait_for_timeout(400)
    ok('joystick destra',a>1 and abs(L.tx()-a)<.05,round(a,2))
    g.click('[data-p="0,1"]');g.wait_for_timeout(2500);ok('passo su',abs(L.ty()-.5)<.1,round(L.ty(),2))
    g.click('#t3');g.wait_for_timeout(200);g.screenshot(path='p3.png')
    def freccia():
        x,y=L.tx(),L.ty();g.locator('#fr2 [data-p="1,0"]').click();g.wait_for_timeout(1800);return round(L.tx()-x,1),round(L.ty()-y,1)
    r1=freccia();g.click('#ix');g.wait_for_timeout(500);pr=g.get_attribute('#ix','aria-pressed');r2=freccia();g.click('#sa');g.wait_for_timeout(500);r3=freccia();g.screenshot(path='p3b.png')
    g.click('#ix');g.wait_for_timeout(400);g.click('#sa');g.wait_for_timeout(400);r4=freccia()
    ok('direzioni',r1[0]>.3 and r2[0]<-.3 and pr=='true' and abs(r3[1])>.3 and abs(r3[0])<.2 and r4[0]>.3,(r1,r2,r3,r4))
    ov=g.evaluate("[document.documentElement.scrollWidth,innerWidth]");ok('larghezza',ov[0]<=ov[1],ov)
    g.click('#zero');g.wait_for_timeout(600);ok('zero',abs(L.tx())<.1);VEL[0]=20
    g.click('#gx0');g.click('#gdx')
    while L.tx()<350:time.sleep(.01)
    VEL[0]=1
    while L.tx()<360:time.sleep(.005)
    g.click('#gx1');g.wait_for_timeout(1600);ok('taratura orizzontale',abs(T['x']-728)<25,round(T['x'],1))
    y0=L.ty();g.click('#gy0');g.click('#t0');VEL[0]=6;L.vai(L.tx(),20.,8);g.wait_for_timeout(2500);g.click('#t3');g.fill('#gyg',str(round(L.ty()-y0,1)));g.click('#gy1');g.wait_for_timeout(500);ok('taratura verticale',abs(T['y']-728)<6,round(T['y'],1))
    g.set_input_files('#file',{'name':'completo-zifon.bin','mimeType':'application/octet-stream','buffer':b'x'*50});g.click('#carica');g.wait_for_timeout(200);ok('file sbagliato rifiutato',agg[0]==0,t('nota'))
    g.set_input_files('#file',{'name':'aggiornamento-zifon.bin','mimeType':'application/octet-stream','buffer':b'x'*5000});g.click('#carica');g.wait_for_timeout(400);ok('aggiornamento',agg[0]>5000)
    with K:L.zero()
    VEL[0]=12;g.wait_for_timeout(400);g.click('#t0');n=int(re.match(r'\d+',t('n'))[0]);n0=L.nscatti();g.click('#vai');g.wait_for_timeout(5000);ok('in corsa',t('vai')=='Pausa',t('n'));g.screenshot(path='pc.png')
    g.click('#vai');g.wait_for_timeout(700);k=L.kk();g.wait_for_timeout(700);ok('pausa',L.kk()==k and t('vai')=='Riprendi')
    g.reload();g.wait_for_timeout(1000);ok('ricarico: ritrova la sequenza',t('vai')=='Riprendi' and g.locator('.c.ok').count()==k,t('n'))
    g.click('#vai');g.wait_for_timeout(400);g.close();VEL[0]=40;time.sleep(1.5);g=c.new_page();g.on('pageerror',lambda e:err.append(str(e)));g.goto('http://127.0.0.1:8123/')
    for _ in range(300):
        if L.st()==5:break
        time.sleep(.1)
    g.wait_for_timeout(800);ok('finita a pagina chiusa',L.st()==5 and t('n')=='Completato',(n,L.sc(),L.nscatti()-n0))
    g.locator('.c').nth(3).click();g.wait_for_timeout(1200);ok('rifai',t('vai')=='Rifai 1' and g.locator('.c.no').count()==1);g.click('#vai');g.wait_for_timeout(1500);ok('rifatto',g.locator('.c.ok').count()==n and L.nn()==1,(L.nn(),L.nscatti()-n0))
    g.click('[data-m=sfera]');g.wait_for_timeout(700);ok('cambio modo dopo la fine',t('vai')=='Avvia' and t('n')!='Completato',t('n'));g.click('#vai');g.wait_for_timeout(1500);ok('sferica parte',t('vai')=='Pausa',t('n'));g.click('#stop');g.wait_for_timeout(600);ok('ferma',L.st()==0 and t('vai')=='Avvia')
    ok('errori',not err,err)
    b.close()
