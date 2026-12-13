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
#define PREFIX "wiiu-full-controller-identification-v4"
static int sockfd=-1;
static struct sockaddr_in phone;
static char runid[96];
static unsigned seqno=0,sent=0,samples=0,read_errors=0;
static uint32_t pressed=0,released=0;
static VPADStatus latest;
static bool have=false;

static void ui(const char *s){ WHBLogPrintf("%s",s); WHBLogConsoleDraw(); }

static bool netstart(void){
 sockfd=socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP);
 if(sockfd<0)return false;
 memset(&phone,0,sizeof(phone));
 phone.sin_family=AF_INET;
 phone.sin_port=htons(PHONE_PORT);
 phone.sin_addr.s_addr=inet_addr(PHONE_IP);
 if(phone.sin_addr.s_addr==INADDR_NONE){close(sockfd);sockfd=-1;return false;}
 snprintf(runid,sizeof(runid),"%s-%08x",PREFIX,(unsigned)OSGetTime());
 return true;
}
static void sendline(const char *kind,const char *fields){
 if(sockfd<0)return;
 char packet[4096];
 int n=snprintf(packet,sizeof(packet),"WIIU4 %s %s seq=%u %s",runid,kind,++seqno,fields?fields:"");
 if(n>0&&(size_t)n<sizeof(packet)&&sendto(sockfd,packet,(size_t)n,0,(struct sockaddr*)&phone,sizeof(phone))>=0)sent++;
}
static void readpad(void){
 VPADStatus s;
 VPADReadError e=VPAD_READ_NO_SAMPLES;
 int n=VPADRead(VPAD_CHAN_0,&s,1,&e);
 if(n>0&&e==VPAD_READ_SUCCESS){
  latest=s;have=true;samples++;
  pressed|=s.trigger;
  released|=s.release;
 }else if(e!=VPAD_READ_NO_SAMPLES)read_errors++;
}
static void sendsample(void){
 if(!have)return;
 const VPADStatus *s=&latest;
 char f[3500];
 int n=snprintf(f,sizeof(f),
  "samples=%u read_errors=%u hold=0x%08x trigger=0x%08x release=0x%08x "
  "left_stick_x=%.5f left_stick_y=%.5f right_stick_x=%.5f right_stick_y=%.5f "
  "accel_x=%.5f accel_y=%.5f accel_z=%.5f accel_magnitude=%.5f accel_variation=%.5f accel_vertical_x=%.5f accel_vertical_y=%.5f "
  "gyro_x=%.5f gyro_y=%.5f gyro_z=%.5f angle_x=%.5f angle_y=%.5f angle_z=%.5f "
  "mag_x=%.5f mag_y=%.5f mag_z=%.5f "
  "dir_x_x=%.5f dir_x_y=%.5f dir_x_z=%.5f dir_y_x=%.5f dir_y_y=%.5f dir_y_z=%.5f dir_z_x=%.5f dir_z_y=%.5f dir_z_z=%.5f "
  "touch_x=%u touch_y=%u touch_touched=%u touch_validity=%u "
  "touch1_x=%u touch1_y=%u touch1_touched=%u touch1_validity=%u "
  "touch2_x=%u touch2_y=%u touch2_touched=%u touch2_validity=%u "
  "battery=%u volume=%u volume_ex=%u headphones=%u mic_status=%u controller_error=%u",
  samples,read_errors,(unsigned)s->hold,(unsigned)pressed,(unsigned)released,
  (double)s->leftStick.x,(double)s->leftStick.y,(double)s->rightStick.x,(double)s->rightStick.y,
  (double)s->accelerometer.acc.x,(double)s->accelerometer.acc.y,(double)s->accelerometer.acc.z,
  (double)s->accelerometer.magnitude,(double)s->accelerometer.variation,
  (double)s->accelerometer.vertical.x,(double)s->accelerometer.vertical.y,
  (double)s->gyro.x,(double)s->gyro.y,(double)s->gyro.z,
  (double)s->angle.x,(double)s->angle.y,(double)s->angle.z,
  (double)s->mag.x,(double)s->mag.y,(double)s->mag.z,
  (double)s->direction.x.x,(double)s->direction.x.y,(double)s->direction.x.z,
  (double)s->direction.y.x,(double)s->direction.y.y,(double)s->direction.y.z,
  (double)s->direction.z.x,(double)s->direction.z.y,(double)s->direction.z.z,
  (unsigned)s->tpNormal.x,(unsigned)s->tpNormal.y,(unsigned)s->tpNormal.touched,(unsigned)s->tpNormal.validity,
  (unsigned)s->tpFiltered1.x,(unsigned)s->tpFiltered1.y,(unsigned)s->tpFiltered1.touched,(unsigned)s->tpFiltered1.validity,
  (unsigned)s->tpFiltered2.x,(unsigned)s->tpFiltered2.y,(unsigned)s->tpFiltered2.touched,(unsigned)s->tpFiltered2.validity,
  (unsigned)s->battery,(unsigned)s->slideVolume,(unsigned)s->slideVolumeEx,
  (unsigned)s->usingHeadphones,(unsigned)s->micStatus,(unsigned)s->error);
 if(n>0&&(size_t)n<sizeof(f)){
  sendline("SAMPLE",f);
  pressed=0;released=0;
 }else read_errors++;
}
int main(int argc,char **argv){
 (void)argc;(void)argv;
 WHBProcInit();
 WHBLogConsoleInit();
 ui("FULL GAMEPAD IDENTIFICATION TEST V4");
 ui("BUTTONS: A B X Y | D-PAD | L R ZL ZR | L/R STICK CLICK");
 ui("PLUS MINUS HOME SYNC TV | stick emulation | repeat | unknown bits");
 ui("STICKS: LEFT X/Y and RIGHT X/Y (+ and - values)");
 ui("SIX MOTION AXES: ACCEL X/Y/Z and GYRO X/Y/Z (+ and - values)");
 ui("Also logs angles, magnetometer, direction, touch, battery, volume, mic.");
 ui("HOME EXIT IS ENABLED. Press HOME normally when finished.");
 bool net=netstart();
 if(net)sendline("START","description=all_buttons_all_axes_identification_v4");
 else ui("WARNING: phone UDP socket unavailable; local test still runs.");
 OSTime last=OSGetTime(),lastui=last;
 while(WHBProcIsRunning()){
  readpad();
  OSTime now=OSGetTime();
  if(now-last>=OSMillisecondsToTicks(50)){sendsample();last=now;}
  if(now-lastui>=OSSecondsToTicks(2)){
   char b[320];
   if(have)snprintf(b,sizeof(b),
    "Samples:%u Sent:%u Errors:%u | LS X:%+.2f Y:%+.2f | RS X:%+.2f Y:%+.2f | ACC X:%+.2f Y:%+.2f Z:%+.2f | GYRO X:%+.2f Y:%+.2f Z:%+.2f",
    samples,sent,read_errors,(double)latest.leftStick.x,(double)latest.leftStick.y,
    (double)latest.rightStick.x,(double)latest.rightStick.y,
    (double)latest.accelerometer.acc.x,(double)latest.accelerometer.acc.y,(double)latest.accelerometer.acc.z,
    (double)latest.gyro.x,(double)latest.gyro.y,(double)latest.gyro.z);
   else snprintf(b,sizeof(b),"Waiting for GamePad... read errors=%u",read_errors);
   ui(b);lastui=now;
  }
  OSSleepTicks(OSMillisecondsToTicks(4));
 }
 if(net){
  char f[220];
  snprintf(f,sizeof(f),"samples=%u packets_sent=%u read_errors=%u final_hold=0x%08x final_trigger=0x%08x final_release=0x%08x",
   samples,sent,read_errors,have?(unsigned)latest.hold:0,(unsigned)pressed,(unsigned)released);
  sendline("EXIT",f);
  OSSleepTicks(OSMillisecondsToTicks(60));
  sendline("EXIT",f);
  OSSleepTicks(OSMillisecondsToTicks(60));
  sendline("EXIT",f);
  close(sockfd);
 }
 ui("Exit report sent. HOME exit was not blocked.");
 OSSleepTicks(OSMillisecondsToTicks(50));
 WHBLogConsoleFree();
 WHBProcShutdown();
 return 0;
}
