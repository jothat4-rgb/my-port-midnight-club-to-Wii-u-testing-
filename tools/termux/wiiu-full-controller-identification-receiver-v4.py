#!/usr/bin/env python3
"""Wii U full button/axis identification receiver v4; plain-text UDP."""
import datetime
import socket
from pathlib import Path

HOST="0.0.0.0"
PORT=47650
DOWNLOAD=Path("/storage/emulated/0/Download")
PREFIX="wiiu-full-controller-identification-v4-"

# Values verified against devkitPro WUT include/vpad/input.h VPADButtons.
BUTTONS=[
 (0x8000,"A"),(0x4000,"B"),(0x2000,"X"),(0x1000,"Y"),
 (0x0800,"D_PAD_LEFT"),(0x0400,"D_PAD_RIGHT"),(0x0200,"D_PAD_UP"),(0x0100,"D_PAD_DOWN"),
 (0x0080,"ZL"),(0x0040,"ZR"),(0x0020,"L"),(0x0010,"R"),
 (0x0008,"PLUS"),(0x0004,"MINUS"),(0x0002,"HOME"),(0x0001,"SYNC"),
 (0x00020000,"RIGHT_STICK_CLICK"),(0x00040000,"LEFT_STICK_CLICK"),(0x00010000,"TV"),
 (0x04000000,"RIGHT_STICK_EMULATED_LEFT"),(0x02000000,"RIGHT_STICK_EMULATED_RIGHT"),
 (0x01000000,"RIGHT_STICK_EMULATED_UP"),(0x00800000,"RIGHT_STICK_EMULATED_DOWN"),
 (0x40000000,"LEFT_STICK_EMULATED_LEFT"),(0x20000000,"LEFT_STICK_EMULATED_RIGHT"),
 (0x10000000,"LEFT_STICK_EMULATED_UP"),(0x08000000,"LEFT_STICK_EMULATED_DOWN"),
 (0x80000000,"BUTTON_REPEAT"),
]
KNOWN_MASK=0
for bit,_ in BUTTONS:
 KNOWN_MASK |= bit

def stamp():
 return datetime.datetime.now().astimezone().isoformat(timespec="milliseconds")

def sign(value):
 try: v=float(value)
 except (TypeError,ValueError): return "UNREADABLE"
 if v>0.00001:return "POSITIVE"
 if v< -0.00001:return "NEGATIVE"
 return "ZERO/NEUTRAL"

def named_mask(value):
 try: mask=int(value,0) & 0xffffffff
 except (TypeError,ValueError): return "UNREADABLE"
 names=[name for bit,name in BUTTONS if mask & bit]
 unknown=mask & (~KNOWN_MASK & 0xffffffff)
 bit=0
 while unknown:
  if unknown & 1:names.append(f"UNKNOWN_BIT_{bit}")
  unknown >>= 1
  bit += 1
 return ", ".join(names) if names else "NONE"

def parse(raw):
 p=raw.decode("utf-8",errors="replace").strip().split()
 if len(p)<3 or p[0]!="WIIU4":return None
 fields={}
 for item in p[3:]:
  if "=" in item:
   k,v=item.split("=",1)
   fields[k]=v
 return p[1],p[2],fields

def axis_line(label,fields,key):
 value=fields.get(key,"missing")
 return f"  {label}: value={value} direction={sign(value)}"

def main():
 DOWNLOAD.mkdir(parents=True,exist_ok=True)
 sock=socket.socket(socket.AF_INET,socket.SOCK_DGRAM)
 sock.bind((HOST,PORT))
 print("Wii U V4 identification receiver listening on UDP",PORT)
 print("Report folder:",DOWNLOAD)
 print("HOME remains enabled: press HOME on Wii U to exit/finalize.")
 active=None
 out=None
 part=None
 final=None
 count=0
 try:
  while True:
   raw,addr=sock.recvfrom(8192)
   pkt=parse(raw)
   if pkt is None:
    print("Ignored unrelated packet from",addr)
    continue
   rid,kind,fields=pkt
   if not rid.startswith(PREFIX):continue
   if kind=="START":
    if out:
     out.write("\nINCOMPLETE: new session began before prior exit.\n")
     out.close()
    tag=datetime.datetime.now().strftime("%Y%m%d-%H%M%S")
    final=DOWNLOAD/f"WiiU_All_Buttons_All_Axes_V4_{tag}.txt"
    part=DOWNLOAD/(final.name+".part")
    try:out=part.open("w",encoding="utf-8")
    except OSError as e:
     out=None
     print("Cannot write Download:",e)
     print("If needed run termux-setup-storage.")
     continue
    active=rid
    count=0
    out.write("WII U FULL BUTTON + ALL AXES IDENTIFICATION REPORT V4\n")
    out.write(f"Session: {rid}\nStarted: {stamp()}\n")
    out.write("Button bit definitions verified against devkitPro WUT VPADButtons. Raw masks are retained.\n")
    out.write("Unknown set bits are reported individually as UNKNOWN_BIT_n.\n")
    out.write("HOME is not intercepted; the normal Wii U process exit is retained.\n\n")
    out.flush()
    print("Session started:",part)
    continue
   if rid!=active or out is None:continue
   if kind=="SAMPLE":
    count+=1
    held=named_mask(fields.get("hold","0"))
    pressed=named_mask(fields.get("trigger","0"))
    released=named_mask(fields.get("release","0"))
    out.write(f"{stamp()} SAMPLE {count} seq={fields.get('seq')}\n")
    out.write(f"  BUTTONS HELD: {held}\n")
    out.write(f"  BUTTONS PRESSED SINCE LAST REPORT: {pressed}\n")
    out.write(f"  BUTTONS RELEASED SINCE LAST REPORT: {released}\n")
    out.write(f"  RAW MASKS: hold={fields.get('hold')} trigger={fields.get('trigger')} release={fields.get('release')}\n")
    for label,key in [
     ("LEFT STICK X (+ right / - left)","left_stick_x"),
     ("LEFT STICK Y (+ up / - down)","left_stick_y"),
     ("RIGHT STICK X (+ right / - left)","right_stick_x"),
     ("RIGHT STICK Y (+ up / - down)","right_stick_y"),
     ("ACCELEROMETER X (+/-)","accel_x"),
     ("ACCELEROMETER Y (+/-)","accel_y"),
     ("ACCELEROMETER Z (+/-)","accel_z"),
     ("GYROSCOPE X (+/-)","gyro_x"),
     ("GYROSCOPE Y (+/-)","gyro_y"),
     ("GYROSCOPE Z (+/-)","gyro_z"),
     ("INTEGRATED ANGLE X (+/-)","angle_x"),
     ("INTEGRATED ANGLE Y (+/-)","angle_y"),
     ("INTEGRATED ANGLE Z (+/-)","angle_z"),
     ("MAGNETOMETER X (+/-)","mag_x"),
     ("MAGNETOMETER Y (+/-)","mag_y"),
     ("MAGNETOMETER Z (+/-)","mag_z"),
    ]:
     out.write(axis_line(label,fields,key)+"\n")
    out.write("  OTHER NAMED DATA: "+" ".join(f"{k}={v}" for k,v in fields.items() if k not in {
     "seq","samples","read_errors","hold","trigger","release","left_stick_x","left_stick_y",
     "right_stick_x","right_stick_y","accel_x","accel_y","accel_z","gyro_x","gyro_y","gyro_z",
     "angle_x","angle_y","angle_z","mag_x","mag_y","mag_z"})+"\n\n")
    out.flush()
    if count%10==0:print("Samples received:",count)
   elif kind=="EXIT":
    out.write("\nEXIT SUMMARY\n")
    out.write(f"Ended: {stamp()}\nSamples received by phone: {count}\n")
    out.write("FINAL BUTTON MASKS: "+" ".join(f"{k}={v}" for k,v in fields.items())+"\n")
    out.write("FINAL HOLD NAMES: "+named_mask(fields.get("final_hold","0"))+"\n")
    out.write("FINAL TRIGGER NAMES: "+named_mask(fields.get("final_trigger","0"))+"\n")
    out.write("FINAL RELEASE NAMES: "+named_mask(fields.get("final_release","0"))+"\n")
    out.write("END OF REPORT\n")
    out.flush()
    out.close()
    out=None
    part.replace(final)
    print("REPORT FINALIZED:",final)
    print("Samples received:",count)
    break
 except KeyboardInterrupt:
  print("Receiver stopped.")
  if out:
   out.write("\nINCOMPLETE: receiver stopped before Wii U exit packet.\n")
   out.flush()
   out.close()
   out=None
   print("Partial report:",part)
 finally:
  if out:
   out.write("\nINCOMPLETE: receiver ended unexpectedly.\n")
   out.flush()
   out.close()
  sock.close()

if __name__=="__main__":
 main()
