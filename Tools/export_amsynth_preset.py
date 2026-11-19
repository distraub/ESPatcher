"""Read-only USB export of one SD slot; requires pyserial and export-capable firmware."""
import argparse, pathlib, re, time, zlib, hashlib, struct, json
import serial
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('port');p.add_argument('output',type=pathlib.Path);p.add_argument('--slot',type=int,choices=range(1,65),default=1)
a=p.parse_args()
if a.output.exists():p.error('output already exists; choose a new backup path')
s=serial.Serial();s.port=a.port;s.baudrate=115200;s.timeout=.25;s.dtr=False;s.rts=False;s.open()
lines=[];deadline=time.monotonic()+30;next_request=0
try:
 while time.monotonic()<deadline:
  now=time.monotonic()
  if now>=next_request:s.write(f'ESPATCHER PRESET EXPORT {a.slot}\n'.encode());s.flush();next_request=now+5
  line=s.readline().decode('ascii',errors='replace').strip();lines.append(line)
  match=re.fullmatch(r'ESPATCHER PRESET DATA slot=(\d+) backup=([01]) bytes=(\d+) hex=([0-9a-f]+)',line)
  if not match:continue
  if int(match[1])!=a.slot:continue
  data=bytes.fromhex(match[4]);assert len(data)==int(match[3])
  assert data[:7]==b'ES1AMPR' and zlib.crc32(data[:-4])==int.from_bytes(data[-4:],'little')
  counts={116:19,140:25,152:28,184:36,192:38,204:41,208:42};count=counts[len(data)]
  a.output.parent.mkdir(parents=True,exist_ok=True)
  with a.output.open('xb') as f:f.write(data)
  metadata={'slot':a.slot,'from_fallback_backup':bool(int(match[2])),'bytes':len(data),'sha256':hashlib.sha256(data).hexdigest(),'version':int.from_bytes(data[8:12],'little'),'parameters':list(struct.unpack_from('<'+str(count)+'f',data,12)),'settings':list(struct.unpack_from('<6I',data,12+count*4)),'SD_modified':False}
  a.output.with_suffix('.json').write_text(json.dumps(metadata,indent=2)+'\n')
  print(json.dumps(metadata,indent=2));break
 else:raise SystemExit('No valid export received. Stop playback/arp, close preset menu, and retry. Recent lines: '+repr(lines[-8:]))
finally:s.close()
