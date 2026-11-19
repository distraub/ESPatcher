"""Back up all SD slots, then optionally install and read-verify a v7 bank over USB."""
import argparse,pathlib,re,time,zlib,hashlib,json
import serial
p=argparse.ArgumentParser(description=__doc__);p.add_argument('port');p.add_argument('bank',type=pathlib.Path);p.add_argument('backup',type=pathlib.Path);p.add_argument('--install',action='store_true');a=p.parse_args()
def valid(data):
 return len(data) in (116,140,152,184,192,204,208) and data[:7]==b'ES1AMPR' and zlib.crc32(data[:-4])==int.from_bytes(data[-4:],'little')
patches={i:(a.bank/f'slot-{i:02}.es1p').read_bytes() for i in range(1,9)}
assert all(valid(b) and len(b)==208 and b[:8]==b'ES1AMPR7' for b in patches.values())
a.backup.mkdir(parents=True,exist_ok=False)
s=serial.Serial();s.port=a.port;s.baudrate=115200;s.timeout=.25;s.dtr=False;s.rts=False;s.open()
def request(command,pattern):
 payload=(command+'\n').encode()
 # Pace long hex lines so the device's bounded serial/UI loop can drain RX.
 for offset in range(0,len(payload),32):
  s.write(payload[offset:offset+32]);s.flush();time.sleep(.025)
 end=time.monotonic()+12;recent=[]
 while time.monotonic()<end:
  line=s.readline().decode('ascii',errors='replace').strip();recent.append(line)
  m=re.fullmatch(pattern,line)
  if m:return m
  if 'Stop playback before transfer' in line or 'Preset export failed' in line:raise RuntimeError(line)
 raise TimeoutError(repr(recent[-8:]))
def export(slot):
 m=request(f'ESPATCHER PRESET EXPORT {slot}',rf'ESPATCHER PRESET (?:EMPTY slot=({slot})|DATA slot=({slot}) backup=([01]) bytes=(\d+) hex=([0-9a-f]+))')
 if m[1]:return None
 data=bytes.fromhex(m[5]);assert len(data)==int(m[4]) and valid(data)
 return data
report={'backup':str(a.backup),'installed':[],'occupied_before':[],'empty_before':[],'verified':[]}
try:
 # Complete backups of EVERY occupied slot before issuing any write command.
 previous={}
 for i in range(1,9):
  previous[i]=export(i)
  if previous[i] is None:report['empty_before'].append(i)
  else:
   report['occupied_before'].append(i)
   (a.backup/f'slot-{i:02}-before.es1p').write_bytes(previous[i])
  print(f'Slot {i}: '+('empty' if previous[i] is None else f'backed up {len(previous[i])} bytes'),flush=True)
 (a.backup/'backup-inventory.json').write_text(json.dumps(report,indent=2)+'\n')
 if a.install:
  for i,data in patches.items():
   if previous[i]!=data:
    ack=request(f'ESPATCHER PRESET IMPORT {i} {data.hex()}',rf'ESPATCHER PRESET IMPORT slot=({i}) ok=([01])')
    if ack[2]!='1':raise RuntimeError(f'Slot {i}: save/read verification failed')
    report['installed'].append(i)
   result=export(i);assert result==data,f'Slot {i}: byte readback mismatch'
   report['verified'].append({'slot':i,'sha256':hashlib.sha256(data).hexdigest()})
   (a.backup/'install-result.json').write_text(json.dumps(report,indent=2)+'\n')
   print(f'Slot {i}: installed and exact readback verified',flush=True)
finally:
 s.close();(a.backup/'install-result.json').write_text(json.dumps(report,indent=2)+'\n')
