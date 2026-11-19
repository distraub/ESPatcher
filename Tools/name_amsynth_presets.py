"""Set SD preset names without changing sound files; SLOT=NAME arguments."""
import argparse,serial,time,re
p=argparse.ArgumentParser(description=__doc__);p.add_argument('port');p.add_argument('names',nargs='+');a=p.parse_args()
items=[]
for item in a.names:
 slot,text=item.split('=',1);slot=int(slot);encoded=text.encode('ascii');assert 1<=slot<=64 and 1<=len(encoded)<=32 and all(32<=b<=126 for b in encoded);items.append((slot,text,encoded))
s=serial.Serial();s.port=a.port;s.baudrate=115200;s.timeout=.25;s.dtr=False;s.rts=False;s.open()
try:
 for slot,text,encoded in items:
  payload=f'ESPATCHER PRESET NAME {slot} {encoded.hex()}\n'.encode()
  for at in range(0,len(payload),32):s.write(payload[at:at+32]);s.flush();time.sleep(.025)
  deadline=time.monotonic()+12
  while time.monotonic()<deadline:
   line=s.readline().decode('ascii',errors='replace').strip()
   if line.startswith(f'ESPATCHER PRESET NAME slot={slot} '):
    if line!=f'ESPATCHER PRESET NAME slot={slot} ok=1 name={text}':raise RuntimeError(line)
    print(f'{slot:02}: {text} — stored and verified',flush=True);break
   if 'Stop playback before transfer' in line:raise RuntimeError(line)
  else:raise TimeoutError(f'Slot {slot}: no verified name acknowledgement')
finally:s.close()
