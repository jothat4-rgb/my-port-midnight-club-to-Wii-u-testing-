#!/usr/bin/env python3
"""Receive Wii U GamePad telemetry and finalize a readable report in Android Download."""
import datetime,json,socket
from pathlib import Path
HOST="0.0.0.0"; PORT=47650; DOWNLOAD=Path("/storage/emulated/0/Download")
BUTTONS=[(0x8000,"A"),(0x4000,"B"),(0x2000,"X"),(0x1000,"Y"),(0x800,"DPAD_LEFT"),(0x400,"DPAD_RIGHT"),(0x200,"DPAD_UP"),(0x100,"DPAD_DOWN"),(0x80,"ZL"),(0x40,"ZR"),(0x20,"L"),(0x10,"R"),(8,"PLUS"),(4,"MINUS"),(2,"HOME"),(1,"SYNC"),(0x20000,"R3"),(0x40000,"L3"),(0x10000,"TV")]
def names(v):
 try:n=int(str(v),0)
 except:n=0
 return ",".join(label for bit,label in BUTTONS if n&bit) or "none"
def stamp():return datetime.datetime.now().astimezone().isoformat(timespec="milliseconds")
def main():
 DOWNLOAD.mkdir(parents=True,exist_ok=True); sock=socket.socket(socket.AF_INET,socket.SOCK_DGRAM);sock.bind((HOST,PORT))
 print("Wii U full controller receiver on UDP",PORT);print("TXT reports will be saved in",DOWNLOAD);print("Exit Wii U app with HOME to finalize.")
 active=None; f=None; part=None; final=None; count=0
 try:
  while True:
   raw,addr=sock.recvfrom(4096)
   try:m=json.loads(raw.decode("utf-8"))
   except Exception as e:print("Bad packet",e);continue
   if not isinstance(m,dict) or not str(m.get("run_id","")).startswith("wiiu-full-controller-motion-v1-"):continue
   rid=m["run_id"];kind=m.get("kind")
   if kind=="start":
    if f:f.write("\nINCOMPLETE: another session started before exit.\n");f.close()
    ts=datetime.datetime.now().strftime("%Y%m%d-%H%M%S")
    final=DOWNLOAD/f"WiiU_Full_Controller_Report_{ts}.txt";part=DOWNLOAD/(final.name+".part")
    try:f=part.open("w",encoding="utf-8")
    except OSError as e:print("Cannot write Download:",e,"Run termux-setup-storage and grant permission.");f=None;continue
    active=rid;count=0
    f.write("WII U FULL CONTROLLER AND SIX-AXIS MOTION REPORT\nSession: "+rid+"\nStarted: "+stamp()+"\n")
    f.write("Captures button held/press/release, both sticks and stick clicks, accelerometer XYZ, gyro XYZ, angles, magnetometer, direction vectors, touch, battery, volume, headphone and mic status.\n\n");f.flush()
    print("Session started; writing temporary report:",part)
   if rid!=active or f is None:continue
   if kind=="sample":
    count+=1
    line=(f"{stamp()} sample={count} seq={m.get('seq')} held=[{names(m.get('hold'))}] pressed=[{names(m.get('trigger_seen'))}] released=[{names(m.get('release_seen'))}] "
    f"sticks L=({m.get('lx')},{m.get('ly')}) R=({m.get('rx')},{m.get('ry')}) "
    f"ACC=({m.get('acc_x')},{m.get('acc_y')},{m.get('acc_z')}) GYRO=({m.get('gyro_x')},{m.get('gyro_y')},{m.get('gyro_z')}) "
    f"ANGLE=({m.get('angle_x')},{m.get('angle_y')},{m.get('angle_z')}) MAG=({m.get('mag_x')},{m.get('mag_y')},{m.get('mag_z')}) "
    f"DIR=({m.get('dir_xx')},{m.get('dir_xy')},{m.get('dir_xz')};{m.get('dir_yx')},{m.get('dir_yy')},{m.get('dir_yz')};{m.get('dir_zx')},{m.get('dir_zy')},{m.get('dir_zz')}) "
    f"touch=({m.get('touch_x')},{m.get('touch_y')},down={m.get('touch_down')},valid={m.get('touch_validity')}) "
    f"touch1=({m.get('touch_f1_x')},{m.get('touch_f1_y')},{m.get('touch_f1_down')}) touch2=({m.get('touch_f2_x')},{m.get('touch_f2_y')},{m.get('touch_f2_down')}) "
    f"battery={m.get('battery')} volume={m.get('volume')} headphones={m.get('headphones')} mic={m.get('mic_status')} acc_mag={m.get('acc_magnitude')} acc_var={m.get('acc_variation')} read_errors={m.get('read_errors')}\n")
    f.write(line)
    if count%10==0:f.flush();print("Samples received:",count,"left/right sticks:",m.get("lx"),m.get("ly"),m.get("rx"),m.get("ry"))
   elif kind=="exit":
    f.write("\nEXIT SUMMARY\nEnded: "+stamp()+f"\nSamples received by phone: {count}\nWii U summary: {m}\nEND OF REPORT\n")
    f.flush();f.close();f=None;part.replace(final);print("REPORT FINALIZED:",final);print("Samples received:",count);break
   try:sock.sendto(json.dumps({"type":"ack","run_id":rid,"seq":m.get("seq")}).encode(),addr)
   except OSError:pass
 except KeyboardInterrupt:
  print("Receiver stopped.")
  if f:f.write("\nINCOMPLETE: receiver stopped before Wii U exit packet.\n");f.flush();f.close();print("Partial report remains:",part)
 finally:sock.close()
if __name__=="__main__":main()
