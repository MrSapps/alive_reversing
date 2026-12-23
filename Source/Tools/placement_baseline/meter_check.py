import os,subprocess,sys
import numpy as np
from PIL import Image
D='/home/snake/dev/editor_game_data2'
engines=[('old','/home/snake/dev/alive_reversing-editor2/build-ui/old_relive/relive',D+'/ae'),('new','/home/snake/dev/alive_reversing-editor2/build-ui/Source/relive/relive',D+'/ae')]
out='/home/snake/dev/alive_reversing-editor2/build-ui/meter_check'
scripts={
  'mines6':open('/home/snake/dev/alive_reversing-editor/build-editor/meter_check/script.tmpl').read(),
 'bonewerkz_startfilled': '''start bonewerkz 11 10
wait_frames 20
dump_state OUT/state_a.json
screenshot OUT/a_switch_off.png
wait_frames 30
screenshot OUT/b_switch_off_later.png
switch 133 1
wait_frames 40
screenshot OUT/c_on40.png
wait_frames 60
screenshot OUT/d_on100.png
wait_frames 120
screenshot OUT/e_on220.png
dump_state OUT/state_e.json
quit
'''}
assert len({d for _, _, d in engines}) == 1, 'old and new must use the same data directory'
env=dict(os.environ,SDL_VIDEO_DRIVER='offscreen',SDL_AUDIO_DRIVER='dummy',ASAN_OPTIONS='detect_leaks=0')
for name,tmpl in scripts.items():
    for tag,binary,data in engines:
        d=os.path.join(out,name,tag); os.makedirs(d,exist_ok=True)
        s=os.path.join(d,'script.txt'); open(s,'w').write('timeout 150\n'+tmpl.replace('OUT',d))
        subprocess.run(['systemd-run','--user','--scope','-q','-p','MemoryMax=3G','-p','MemorySwapMax=0','timeout','200',binary,'-automation='+s],cwd=data,env=env,stdout=open(d+'/log.txt','w'),stderr=subprocess.STDOUT)
    tot=0
    for f in sorted(os.listdir(os.path.join(out,name,'old'))):
        if f.endswith('.png'):
            a=np.array(Image.open(os.path.join(out,name,'old',f)).convert('RGB')).astype(int); b=np.array(Image.open(os.path.join(out,name,'new',f)).convert('RGB')).astype(int)
            n=int((np.abs(a-b).sum(2)>0).sum()); tot+=n
            print(name,f,'differing pixels',n,flush=True)
