import base64, json, os, socket, struct, subprocess, sys, time
# The tour of the editor: screenshots of what exists, on real converted data (see EDITOR_GUIDE.md).
# Run from anywhere: TOUR_BUILD (default <repo>/build-ui), TOUR_AE_DATA and TOUR_AO_DATA (directories that have relive_data in them).
# Screenshots go to <build>/shots/tour_*.png; scratch files (sockets, logs, recovery copies) to <build>/tour. Everything runs offscreen.
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '..'))
BUILD = os.environ.get('TOUR_BUILD', os.path.join(ROOT, 'build-ui'))
ED = os.environ.get('TOUR_ED', os.path.join(BUILD, 'Source/Tools/editor/relive-editor'))
DATA = {'ae': os.environ['TOUR_AE_DATA'], 'ao': os.environ['TOUR_AO_DATA']}
SHOTS = os.path.join(BUILD, 'shots')
SCRATCH = os.path.join(BUILD, 'tour')
os.makedirs(SHOTS, exist_ok=True); os.makedirs(SCRATCH, exist_ok=True)
class Ed:
    def __init__(s, game, tag):
        s.game = game; s.data = DATA[game]; s.sock = os.path.join(SCRATCH, '%s.sock' % tag)
        if os.path.exists(s.sock): os.remove(s.sock)
        rec = os.path.join(SCRATCH, 'rec_' + tag); os.makedirs(rec, exist_ok=True)
        env = dict(os.environ, QT_QPA_PLATFORM='offscreen', ASAN_OPTIONS=os.environ.get('TOUR_ASAN_OPTIONS','detect_leaks=0'))
        s.p = subprocess.Popen(['systemd-run','--user','--scope','-q','-p','MemoryMax=3G','-p','MemorySwapMax=0',ED,'--automation-socket='+s.sock,'--recovery-dir='+rec,'--game-data-dir='+s.data], cwd=SCRATCH, env=env, stdout=open(os.path.join(SCRATCH, '%s.log' % tag),'w'), stderr=subprocess.STDOUT)
        s.s = socket.socket(socket.AF_UNIX)
        for _ in range(300):
            try: s.s.connect(s.sock); break
            except OSError: time.sleep(0.1)
        s.n = 0
    def call(s, **cmd):
        s.n += 1; cmd['id'] = s.n; b = json.dumps(cmd).encode(); s.s.sendall(struct.pack('<I', len(b)) + b)
        while True:
            h = b''
            while len(h) < 4: h += s.s.recv(4 - len(h))
            n = struct.unpack('<I', h)[0]; d = b''
            while len(d) < n: d += s.s.recv(min(1 << 20, n - len(d)))
            m = json.loads(d)
            if m.get('id') == s.n:
                if not m.get('ok'): raise RuntimeError(str(m))
                return m.get('result')
    def acts(s): return {a['objectName']: a for a in s.call(cmd='list_actions')}
    def setact(s, name, on):
        if s.acts()[name]['checked'] != on: s.call(cmd='click', target=name)
    def open(s, level, path):
        s.call(cmd='open_path', path=os.path.join(s.data,'relive_data',s.game,'levels',level,str(path),'path.json'))
        s.items = s.call(cmd='get_scene_items')['items']
    def cam(s, name):
        return [i for i in s.items if i['kind']=='camera' and i['camName']==name][0]
    def shot(s, name, target=None, x=None, y=None, scale=3.0, w=1500, h=900):
        if x is not None: s.call(cmd='center_view', x=x, y=y, scale=scale, width=w, height=h)
        time.sleep(0.4); s.call(cmd='ping'); time.sleep(0.3)
        kw = {'target': target} if target else {}
        png = base64.b64decode(s.call(cmd='screenshot', **kw)['png_base64'])
        f = os.path.join(SHOTS, 'tour_%s.png' % name); open(f,'wb').write(png); print('SHOT', f, flush=True); return f
    def camshot(s, name, camname, scale=3.0, w=1500, h=900, view='@visible:graphicsView'):
        c = s.cam(camname); off = (256,120) if c['width']>=1024 else (0,0)
        return s.shot(name, view, c['sceneX']+off[0]+184, c['sceneY']+off[1]+120, scale, w, h)
    def close(s):
        s.p.terminate()
        for l in subprocess.run(['ps','-eo','pid,args'],capture_output=True,text=True).stdout.splitlines():
            if s.sock in l and 'ps -eo' not in l: os.kill(int(l.split()[0]), 15)

def objs(e, tlv): return [i for i in e.items if i['kind']=='map_object' and i['tlvName']==tlv]
def cam_at(e, o):
    for c in e.items:
        if c['kind']=='camera' and c['sceneX']<=o['xpos']<c['sceneX']+c['width'] and c['sceneY']<=o['ypos']<c['sceneY']+(480 if c['width']>=1024 else 260): return c
def shot_at(e, name, o, scale=3.0, w=1500, h=900, view='@visible:graphicsView', cx=None, cy=None):
    c = cam_at(e, o); off = (256,120) if c['width']>=1024 else (0,0)
    return e.shot(name, view, (cx if cx is not None else c['sceneX']+off[0]+184), (cy if cy is not None else c['sceneY']+off[1]+120), scale, w, h), c
def busy(e, game):
    # camera with most objects
    from collections import Counter
    cn = Counter()
    for o in e.items:
        if o['kind']=='map_object':
            c = cam_at(e, o)
            if c: cn[(c['sceneX'], c['sceneY'])]+=1
    return cn.most_common(5)

def select_at(e, o):
    r = e.call(cmd='scene_to_view', x=o['xpos']+o.get('width',10)/2, y=o['ypos']+o.get('height',10)/2)
    for ph in ('down','up'): e.call(cmd='mouse_event', target='@visible:graphicsView', phase=ph, x=int(r['x']), y=int(r['y']))
def win(e, name):
    time.sleep(0.4); e.call(cmd='ping'); time.sleep(0.3)
    png = base64.b64decode(e.call(cmd='screenshot')['png_base64'])
    f = os.path.join(SHOTS, 'tour_%s.png' % name); open(f,'wb').write(png); print('SHOT', f, flush=True)
