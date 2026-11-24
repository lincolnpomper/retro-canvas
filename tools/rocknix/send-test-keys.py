#!/usr/bin/env python3
"""Test aid: send SNES button bindings only while the specified RetroArch PID owns focus."""
import argparse,json,os,re,struct,subprocess,time
from pathlib import Path
KEYS={'start':28,'a':45,'b':44,'x':31,'y':30,'select':54,'up':103,'down':108,'left':105,'right':106,'l':16,'r':17}
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('--pid',type=int,required=True)
parser.add_argument('--hold',type=float,default=.12)
parser.add_argument('keys',nargs='+',choices=KEYS)
args=parser.parse_args()
if not .01<=args.hold<=3:parser.error('hold must be .01..3 seconds')
if Path(f'/proc/{args.pid}/comm').read_text().strip().lower()!='retroarch':raise SystemExit('Expected a running RetroArch process')
def focused():
    queue=[json.loads(subprocess.check_output(['swaymsg','-t','get_tree']))]
    while queue:
        node=queue.pop();queue+=node.get('nodes',[])+node.get('floating_nodes',[])
        if node.get('pid')==args.pid and node.get('focused'):return True
    return False
devices=Path('/proc/bus/input/devices').read_text().split('\n\n')
keyboard=[d for d in devices if 'Name="InputPlumber Keyboard"' in d]
if len(keyboard)!=1:raise SystemExit('Expected exactly one InputPlumber Keyboard')
event=re.search(r'\bevent\d+\b',keyboard[0]).group()
fd=os.open('/dev/input/'+event,os.O_WRONLY)
def send(code,value):
    os.write(fd,struct.pack('llHHi',0,0,1,code,value))
    os.write(fd,struct.pack('llHHi',0,0,0,0,0))
try:
    for key in args.keys:
        if not focused():raise SystemExit('RetroArch lost focus; refusing input')
        try:send(KEYS[key],1);time.sleep(args.hold)
        finally:send(KEYS[key],0)
        print(key,flush=True);time.sleep(.25)
finally:os.close(fd)
