#include <coreinit/debug.h>
#include <coreinit/time.h>
#include <coreinit/thread.h>
#include <vpad/input.h>
#include <whb/proc.h>
#include <whb/log.h>
#include <whb/log_console.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <unistd.h>
#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define RUN_ID_BASE "wiiu-full-controller-motion-v1"
#define PHONE_IP "10.197.195.254"
#define PHONE_PORT 47650
static int sockfd=-1; static struct sockaddr_in phone;
static char runid[96]; static unsigned seqno=0,sent=0,acks=0,samples_seen=0,read_errors=0;
static uint32_t pressed=0,released=0; static VPADStatus latest; static bool have=false;
static void ui(const char *s){WHBLogPrintf("%s",s);WHBLogConsoleDraw();}
static bool netstart(void){
 sockfd=socket(AF_INET,SOCK_DGRAM,0); if(sockfd<0)return false;
 memset(&phone,0,sizeof(phone));phone.sin_family=AF_INET;phone.sin_port=htons(PHONE_PORT);
 if(inet_aton(PHONE_IP,&phone.sin_addr)==0){close(sockfd);sockfd=-1;return false;}
 snprintf(runid,sizeof(runid),"%s-%08x",RUN_ID_BASE,(unsigned int)OSGetTime());return true;
}
static void drainacks(void){
 char b[512];for(;;){ssize_t n=recvfrom(sockfd,b,sizeof(b)-1,MSG_DONTWAIT,NULL,NULL);if(n<0){if(errno==EAGAIN||errno==EWOULDBLOCK)break;break;}b[n]=0;if(strstr(b,"\"type\": \"ack\"")&&strstr(b,runid))++acks;}
}
static void sendpkt(const char *kind,const char *extra){
 if(sockfd<0)return;char b[1500];unsigned s=++seqno;
 int n=snprintf(b,sizeof(b),"{\"run_id\":\"%s\",\"seq\":%u,\"kind\":\"%s\",%s\"source\":\"wiiu-full-controller-motion-v1/source/main.c\"}",runid,s,kind,extra?extra:"");
 if(n>0&&(size_t)n<sizeof(b)&&sendto(sockfd,b,(size_t)n,0,(struct sockaddr*)&phone,sizeof(phone))>=0)++sent;
}
static void pollpad(void){
 VPADStatus q[16];VPADReadError e=VPAD_READ_NO_SAMPLES;int n=VPADRead(VPAD_CHAN_0,q,16,&e);
 if(n>0){++samples_seen;for(int i=0;i<n;i++){pressed|=q[i].trigger;released|=q[i].release;}latest=q[0];have=true;}
 else if(e!=VPAD_READ_NO_SAMPLES)++read_errors;
}
static void sendsample(void){
 if(!have)return;VPADStatus *s=&latest;char x[1250];
 snprintf(x,sizeof(x),
 "\"sample_count\":%u,\"read_errors\":%u,\"hold\":\"0x%08x\",\"trigger_seen\":\"0x%08x\",\"release_seen\":\"0x%08x\","
 "\"lx\":%.4f,\"ly\":%.4f,\"rx\":%.4f,\"ry\":%.4f,"
 "\"acc_x\":%.5f,\"acc_y\":%.5f,\"acc_z\":%.5f,\"gyro_x\":%.5f,\"gyro_y\":%.5f,\"gyro_z\":%.5f,"
 "\"angle_x\":%.5f,\"angle_y\":%.5f,\"angle_z\":%.5f,\"mag_x\":%.5f,\"mag_y\":%.5f,\"mag_z\":%.5f,"
 "\"dir_xx\":%.5f,\"dir_xy\":%.5f,\"dir_xz\":%.5f,\"dir_yx\":%.5f,\"dir_yy\":%.5f,\"dir_yz\":%.5f,"
 "\"dir_zx\":%.5f,\"dir_zy\":%.5f,\"dir_zz\":%.5f,\"acc_magnitude\":%.5f,\"acc_variation\":%.5f,"
 "\"touch_x\":%u,\"touch_y\":%u,\"touch_down\":%u,\"touch_validity\":%u,"
 "\"touch_f1_x\":%u,\"touch_f1_y\":%u,\"touch_f1_down\":%u,\"touch_f2_x\":%u,\"touch_f2_y\":%u,\"touch_f2_down\":%u,"
 "\"battery\":%u,\"volume\":%u,\"headphones\":%u,\"mic_status\":%u",
 samples_seen,read_errors,s->hold,pressed,released,s->leftStick.x,s->leftStick.y,s->rightStick.x,s->rightStick.y,
 s->accelerometer.acc.x,s->accelerometer.acc.y,s->accelerometer.acc.z,s->gyro.x,s->gyro.y,s->gyro.z,
 s->angle.x,s->angle.y,s->angle.z,s->mag.x,s->mag.y,s->mag.z,
 s->direction.x.x,s->direction.x.y,s->direction.x.z,s->direction.y.x,s->direction.y.y,s->direction.y.z,
 s->direction.z.x,s->direction.z.y,s->direction.z.z,s->accelerometer.magnitude,s->accelerometer.variation,
 s->tpNormal.x,s->tpNormal.y,s->tpNormal.touched,s->tpNormal.validity,
 s->tpFiltered1.x,s->tpFiltered1.y,s->tpFiltered1.touched,s->tpFiltered2.x,s->tpFiltered2.y,s->tpFiltered2.touched,
 s->battery,s->slideVolume,s->usingHeadphones,s->micStatus);
 sendpkt("sample",x);pressed=0;released=0;
}
int main(int argc,char **argv){
 (void)argc;(void)argv;WHBProcInit();WHBLogConsoleInit();
 ui("FULL GAMEPAD + SIX-AXIS TEST - NO TIME LIMIT");
 ui("Press/release every button; click both sticks.");
 ui("Move both sticks fully; tilt, rotate and twist.");
 ui("Touch the screen. Exit with HOME when finished.");
 VPADSetButtonProcMode(VPAD_CHAN_0,VPAD_BUTTON_PROC_MODE_TIGHT);
 bool net=netstart();if(net)sendpkt("start","\"description\":\"Unlimited full button, stick, six-axis, touch and status capture\"");else ui("WARNING: phone receiver unavailable.");
 OSTime last=OSGetTime(),lastui=last;
 while(WHBProcIsRunning()){
  pollpad();OSTime now=OSGetTime();
  if(now-last>=OSMillisecondsToTicks(100)){sendsample();last=now;if(net)drainacks();}
  if(now-lastui>=OSSecondsToTicks(2)){char b[180];if(have)snprintf(b,sizeof(b),"Samples:%u Sent:%u ACK:%u ReadErr:%u L(%.2f,%.2f) R(%.2f,%.2f)",samples_seen,sent,acks,read_errors,latest.leftStick.x,latest.leftStick.y,latest.rightStick.x,latest.rightStick.y);else snprintf(b,sizeof(b),"Waiting for GamePad... errors=%u",read_errors);ui(b);lastui=now;}
  OSSleepTicks(OSMillisecondsToTicks(4));
 }
 if(net){char x[240];snprintf(x,sizeof(x),"\"samples\":%u,\"packets_sent\":%u,\"acks\":%u,\"read_errors\":%u,\"final_hold\":\"0x%08x\"",samples_seen,sent,acks,read_errors,have?latest.hold:0);sendpkt("exit",x);OSSleepTicks(OSMillisecondsToTicks(120));drainacks();close(sockfd);}
 ui("Exit report sent. Check Download on Black phone.");OSSleepTicks(OSMillisecondsToTicks(50));WHBLogConsoleFree();WHBProcShutdown();return 0;
}
