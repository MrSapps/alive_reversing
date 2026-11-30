import sys, os, json; sys.path.insert(0,'.'); from tl import *
e = Ed('ae','tdbg')
e.call(cmd='open_path', path=os.path.join(SCRATCH,'dbg/levels/feeco_depot/3/path.json'))
r = e.call(cmd='links', mode='all', scale=1.0)
l=[x for x in r['drawn'] if x['switch'] and x['writer']['tlv']=='lever' and x['reader']['tlv']=='door'][0]
print(l['line'])
ln=l['line']; px=ln[0][0]*0.8+ln[-1][0]*0.2; py=ln[0][1]*0.8+ln[-1][1]*0.2
print(e.call(cmd='link_route_drag', from_x=px, from_y=py, to_x=px, to_y=py-150))
r = e.call(cmd='links', mode='all', scale=1.0)
l=[x for x in r['drawn'] if x['switch'] and x['writer']['tlv']=='lever' and x['reader']['tlv']=='door'][0]
print(l['manualRoute'], l['line'], l['labelBox'], l['label']); print([ (x['line'],x['labelBox']) for x in r['drawn']]); print(r['tagBoxes'], r['objectBoxes'])
j=e.call(cmd='get_model_json')['json']; j=json.loads(j) if isinstance(j,str) else j; print(json.dumps(j.get('editor')))
e.close()
