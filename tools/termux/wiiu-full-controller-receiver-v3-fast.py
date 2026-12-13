#!/usr/bin/env python3
"""Plain-text UDP receiver for Wii U fast full controller and motion test v3."""
import datetime, socket
from pathlib import Path
HOST="0.0.0.0"; PORT=47650
DOWNLOAD=Path("/storage/emulated/0/Download")
PREFIX="wiiu-full-controller-motion-v3-fast-"
BUTTONS=[(0x8000,"A"),(0x4000,"B"),(0x2000,"X"),(0x1000,"Y"),(0x0800,"LEFT"),(0x0400,"RIGHT"),(0x0200,"UP"),(0x0100,"DOWN"),(0x80,"ZL"),(0x40,"ZR"),(0x20,"L"),(0x10,"R"),(8,"PLUS"),(4,"MINUS"),(2,"HOME"),(1,"SYNC"),(0x20000,"RIGHT_STICK_CLICK"),(0x40000,"LEFT_STICK_CLICK"),(0x10000,"TV")]
def stamp(): return datetime.datetime.now().astimezone().isoformat(timespec="milliseconds")
def names(value):
 try: mask=int(value,0)
 except (TypeError,ValueError): return "unreadable"
 return ",".join(name for bit,name in BUTTONS if mask&bit) or "none"
def parse(raw):
 p=raw.decode("utf-8",errors="replace").strip().split()
 if len(p)<3 or p[0]!="WIIU2": return None
 f={}
 for item in p[3:]:
  if "=" in item:
   k,v=item.split("=",1);f[k]=v
 return p[1],p[2],f
def main():
 DOWNLOAD.mkdir(parents=True,exist_ok=True)
 sock=socket.socket(socket.AF_INET,socket.SOCK_DGRAM);sock.bind((HOST,PORT))
 print("Wii U controller receiver v2 listening on UDP",PORT)
 print("Reports saved in",DOWNLOAD);print("Exit Wii U app with HOME to finalize.")
 active=None;out=None;part=None;final=None;count=0
 try:
  while True:
   raw,addr=sock.recvfrom(4096);pkt=parse(raw)
   if pkt is None: print("Ignored unrelated packet from",addr);continue
   rid,kind,fields=pkt
   if not rid.startswith(PREFIX):continue
   if kind=="START":
    if out: out.write("\nINCOMPLETE: new session began before prior exit.\n");out.close()
    stampfile=datetime.datetime.now().strftime("%Y%m%d-%H%M%S")
    final=DOWNLOAD/f"WiiU_Full_Controller_Fast_Report_{stampfile}.txt";part=DOWNLOAD/(final.name+".part")
    try:out=part.open("w",encoding="utf-8")
    except OSError as e: out=None;print("Cannot write Download:",e);print("If needed run termux-setup-storage.");continue
    active=rid;count=0
    out.write("WII U FULL CONTROLLER AND SIX-AXIS MOTION REPORT v3 FAST (50 ms target)\n")
    out.write(f"Session: {rid}\nStarted: {stamp()}\n")
    out.write("Plain-text UDP protocol based on the known-working button-test sender. Target report interval: 50 ms.\n")
    out.write("Button masks, both sticks, accelerometer, gyro, angles, magnetometer, direction vectors, touchscreen, battery, volume, headphones and mic.\n\n")
    out.flush();print("Session started:",part);continue
   if rid!=active or out is None:continue
   if kind=="SAMPLE":
    count+=1
    out.write(f"{stamp()} sample={count} seq={fields.get('seq')} held=[{names(fields.get('hold','0'))}] pressed=[{names(fields.get('trigger','0'))}] released=[{names(fields.get('release','0'))}]\n")
    out.write("  "+" ".join(f"{k}={v}" for k,v in fields.items())+"\n")
    out.flush()
    if count%10==0:print("Samples received:",count,"(about 0.5 seconds of reports)")
   elif kind=="EXIT":
    out.write(f"\nEXIT SUMMARY\nEnded: {stamp()}\nSamples received by phone: {count}\n")
    out.write("Wii U final values: "+" ".join(f"{k}={v}" for k,v in fields.items())+"\nEND OF REPORT\n")
    out.flush();out.close();out=None;part.replace(final)
    print("REPORT FINALIZED:",final);print("Samples received:",count);break
 except KeyboardInterrupt:
  print("Receiver stopped.")
  if out:out.write("\nINCOMPLETE: stopped before Wii U exit packet.\n");out.flush();out.close();out=None;print("Partial report:",part)
 finally:
  if out:out.write("\nINCOMPLETE: receiver ended unexpectedly.\n");out.flush();out.close()
  sock.close()
if __name__=="__main__":main()
