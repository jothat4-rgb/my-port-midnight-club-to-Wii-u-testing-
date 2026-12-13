#include <coreinit/time.h>
#include <coreinit/thread.h>
#include <vpad/input.h>
#include <whb/proc.h>
#include <whb/log.h>
#include <whb/log_console.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <unistd.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define PHONE_IP "10.197.195.254"
#define PHONE_PORT 47650
#define PREFIX "wiiu-full-controller-motion-v3-fast"
static int sockfd=-1; static struct sockaddr_in phone; static char runid[96];
static unsigned seqno=0,sent=0,samples=0,read_errors=0;
static uint32_t pressed=0,released=0; static VPADStatus latest; static bool have=false;
static void ui(const char*s){WHBLogPrintf("%s",s);WHBLogConsoleDraw();}
/* Transport intentionally mirrors the proven button-test: UDP sendto, plain text, no JSON or ACK protocol. */
static bool netstart(void){
 sockfd=socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP); if(sockfd<0)return false;
 memset(&phone,0,sizeof(phone)); phone.sin_family=AF_INET; phone.sin_port=htons(PHONE_PORT);
 phone.sin_addr.s_addr=inet_addr(PHONE_IP);
 if(phone.sin_addr.s_addr==INADDR_NONE){close(sockfd);sockfd=-1;return false;}
 snprintf(runid,sizeof(runid),"%s-%08x",PREFIX,(unsigned)OSGetTime()); return true;
}
static void sendline(const char*kind,const char*fields){
 if(sockfd<0)return; char packet[2048];
 int n=snprintf(packet,sizeof(packet),"WIIU2 %s %s seq=%u %s",runid,kind,++seqno,fields?fields:"");
 if(n>0&&(size_t)n<sizeof(packet)&&sendto(sockfd,packet,(size_t)n,0,(struct sockaddr*)&phone,sizeof(phone))>=0)sent++;
}
static void readpad(void){
 VPADStatus s; VPADReadError e=VPAD_READ_NO_SAMPLES;
 int n=VPADRead(VPAD_CHAN_0,&s,1,&e);
 if(n>0&&e==VPAD_READ_SUCCESS){latest=s;have=true;samples++;pressed|=s.trigger;released|=s.release;}
 else if(e!=VPAD_READ_NO_SAMPLES)read_errors++;
}
static void sendsample(void){
 if(!have)return; const VPADStatus*s=&latest; char f[1800];
 int n=snprintf(f,sizeof(f),
 "samples=%u read_errors=%u hold=0x%08x trigger=0x%08x release=0x%08x "
 "lx=%.4f ly=%.4f rx=%.4f ry=%.4f "
 "acc_x=%.5f acc_y=%.5f acc_z=%.5f acc_mag=%.5f acc_var=%.5f "
 "gyro_x=%.5f gyro_y=%.5f gyro_z=%.5f angle_x=%.5f angle_y=%.5f angle_z=%.5f "
 "mag_x=%.5f mag_y=%.5f mag_z=%.5f "
 "dir_xx=%.5f dir_xy=%.5f dir_xz=%.5f dir_yx=%.5f dir_yy=%.5f dir_yz=%.5f dir_zx=%.5f dir_zy=%.5f dir_zz=%.5f "
 "touch_x=%u touch_y=%u touch_down=%u touch_validity=%u touch1_x=%u touch1_y=%u touch1_down=%u touch2_x=%u touch2_y=%u touch2_down=%u "
 "battery=%u volume=%u headphones=%u mic=%u",
 samples,read_errors,(unsigned)s->hold,pressed,released,
 (double)s->leftStick.x,(double)s->leftStick.y,(double)s->rightStick.x,(double)s->rightStick.y,
 (double)s->accelerometer.acc.x,(double)s->accelerometer.acc.y,(double)s->accelerometer.acc.z,
 (double)s->accelerometer.magnitude,(double)s->accelerometer.variation,
 (double)s->gyro.x,(double)s->gyro.y,(double)s->gyro.z,
 (double)s->angle.x,(double)s->angle.y,(double)s->angle.z,
 (double)s->mag.x,(double)s->mag.y,(double)s->mag.z,
 (double)s->direction.x.x,(double)s->direction.x.y,(double)s->direction.x.z,
 (double)s->direction.y.x,(double)s->direction.y.y,(double)s->direction.y.z,
 (double)s->direction.z.x,(double)s->direction.z.y,(double)s->direction.z.z,
 (unsigned)s->tpNormal.x,(unsigned)s->tpNormal.y,(unsigned)s->tpNormal.touched,(unsigned)s->tpNormal.validity,
 (unsigned)s->tpFiltered1.x,(unsigned)s->tpFiltered1.y,(unsigned)s->tpFiltered1.touched,
 (unsigned)s->tpFiltered2.x,(unsigned)s->tpFiltered2.y,(unsigned)s->tpFiltered2.touched,
 (unsigned)s->battery,(unsigned)s->slideVolume,(unsigned)s->usingHeadphones,(unsigned)s->micStatus);
 if(n>0&&(size_t)n<sizeof(f)){sendline("SAMPLE",f);pressed=0;released=0;}else read_errors++;
}
int main(int argc,char**argv){
 (void)argc;(void)argv; WHBProcInit(); WHBLogConsoleInit();
 ui("FULL GAMEPAD + SIX-AXIS TEST v3 FAST - NO TIME LIMIT");
 ui("Press/release every button; click both sticks.");
 ui("Move both sticks; tilt, rotate and twist the GamePad.");
 ui("Touch screen. Press HOME when finished.");
 bool net=netstart(); if(net)sendline("START","description=full_controller_motion_capture"); else ui("WARNING: UDP socket unavailable.");
 OSTime last=OSGetTime(),lastui=last;
 while(WHBProcIsRunning()){
  readpad(); OSTime now=OSGetTime();
  if(now-last>=OSMillisecondsToTicks(50)){sendsample();last=now;}
  if(now-lastui>=OSSecondsToTicks(2)){
   char b[220];
   if(have)snprintf(b,sizeof(b),"Samples:%u Sent:%u Errors:%u L(%.2f,%.2f) R(%.2f,%.2f)",samples,sent,read_errors,(double)latest.leftStick.x,(double)latest.leftStick.y,(double)latest.rightStick.x,(double)latest.rightStick.y);
   else snprintf(b,sizeof(b),"Waiting for GamePad... errors=%u",read_errors);
   ui(b);lastui=now;
  }
  OSSleepTicks(OSMillisecondsToTicks(4));
 }
 if(net){
  char f[180];snprintf(f,sizeof(f),"samples=%u packets_sent=%u read_errors=%u final_hold=0x%08x",samples,sent,read_errors,have?(unsigned)latest.hold:0);
  sendline("EXIT",f);OSSleepTicks(OSMillisecondsToTicks(60));sendline("EXIT",f);OSSleepTicks(OSMillisecondsToTicks(60));sendline("EXIT",f);close(sockfd);
 }
 ui("Exit report sent. Check Download on Black phone.");
 OSSleepTicks(OSMillisecondsToTicks(50)); WHBLogConsoleFree(); WHBProcShutdown(); return 0;
}
