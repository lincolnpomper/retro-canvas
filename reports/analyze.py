"""Summarize bounded test intervals. GPU stdout may precede older CSV headers."""
import csv
import json
from pathlib import Path

root=Path(__file__).resolve().parent

def read_csv(name):
    lines=(root/name).read_text().splitlines()
    start=next(i for i,line in enumerate(lines) if line.startswith('seconds,panel,frames,'))
    return list(csv.DictReader(lines[start:]))

rows=read_csv('benchmark-console.csv')
results=[]
for start,end in [(1900,2650),(2800,3500),(3700,4450)]:
    samples=[]
    for before,after in zip(rows,rows[1:]):
        if int(before['frames'])>=start and int(after['frames'])<=end and before['panel']==after['panel']:
            dt=float(after['seconds'])-float(before['seconds'])
            n=int(after['frames'])-int(before['frames'])
            samples.append((dt,n,float(after['core_ms_per_frame'])*n,float(after['cpu_seconds'])-float(before['cpu_seconds'])))
    wall=sum(x[0] for x in samples)
    frames=sum(x[1] for x in samples)
    results.append({'frame_window':[start,end],'panel':start!=2800,'seconds':round(wall,3),
        'frames':frames,'emulation_percent':round(frames*(280896/16777216)/wall*100,2),
        'core_ms_per_frame':round(sum(x[2] for x in samples)/frames,3),
        'process_cpu_percent_one_core':round(sum(x[3] for x in samples)/wall*100,2)})
assert max(int(x['audio_resets']) for x in rows)==0
assert any(x['valid']=='1' and x['energy']=='499' and x['missiles']=='70' for x in rows)
fire=read_csv('fire-and-pause-console.csv')
missiles=[int(x['missiles']) for x in fire if x['valid']=='1']
assert [x for i,x in enumerate(missiles) if i==0 or missiles[i-1]!=x]==[70,69,68,67]
assert any(x['mode']=='3' and x['valid']=='0' for x in fire)
keys=('name','active','power','rect')
def minimal(name):
    return sorted([{k:x[k] for k in keys} for x in json.loads((root/name).read_text())],key=lambda x:x['name'])
assert minimal('outputs-before.json')==minimal('outputs-after.json')
summary={'benchmark':results,'audio_resets':0,
    'peak_rss_mib':round(max(int(x['maxrss_native']) for x in rows)/1024,2),
    'audio_queue_bytes_min':min(int(x['audio_queue_bytes']) for x in rows if int(x['frames'])>=1900),
    'audio_queue_bytes_max':max(int(x['audio_queue_bytes']) for x in rows if int(x['frames'])>=1900),
    'layout_restored':True,'missile_sequence':[70,69,68,67]}
(root/'summary.json').write_text(json.dumps(summary,indent=2)+'\n')
print(json.dumps(summary,indent=2))
