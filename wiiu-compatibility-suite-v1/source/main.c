#include <coreinit/debug.h>
#include <coreinit/time.h>
#include <coreinit/thread.h>
#include <coreinit/memdefaultheap.h>
#include <coreinit/filesystem.h>
#include <sndcore2/core.h>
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

#define RUN_ID "wiiu-compatibility-suite-v1"
#define PHONE_IP "10.197.195.254"
#define PHONE_PORT 47650
#define ACK_MS 350
#define RETRIES 2
#define ALIGNMENT 64
#define SD_MOUNT "/vol/external01"

static int g_sock=-1;
static struct sockaddr_in g_phone;
static unsigned int g_seq,g_acks,g_failed;

static void log_stage(const char *stage,const char *message){
 OSReport("[COMPAT-V1] stage=%s message=%s\n",stage,message);
 WHBLogPrintf("[%s] %s",stage,message);
}
static bool net_start(void){
 g_sock=socket(AF_INET,SOCK_DGRAM,0);
 if(g_sock<0){char m[96];snprintf(m,sizeof(m),"socket failed errno=%d",errno);log_stage("network",m);return false;}
 memset(&g_phone,0,sizeof(g_phone));g_phone.sin_family=AF_INET;g_phone.sin_port=htons(PHONE_PORT);
 if(inet_aton(PHONE_IP,&g_phone.sin_addr)==0){close(g_sock);g_sock=-1;return false;}
 log_stage("network","UDP diagnostics ready");return true;
}
static void diag(const char *level,const char *stage,const char *detail){
 if(g_sock<0)return;
 unsigned int seq=++g_seq;char packet[640],ack[512],rm[96],sm[48];
 int n=snprintf(packet,sizeof(packet),"{\"run_id\":\"%s\",\"seq\":%u,\"level\":\"%s\",\"stage\":\"%s\",\"message\":\"%s\",\"source\":\"wiiu-compatibility-suite-v1/source/main.c\"}",RUN_ID,seq,level,stage,detail);
 if(n<0||(size_t)n>=sizeof(packet)){++g_failed;return;}
 snprintf(rm,sizeof(rm),"\"run_id\": \"%s\"",RUN_ID);snprintf(sm,sizeof(sm),"\"seq\": %u",seq);
 for(int a=0;a<RETRIES;++a){
  if(sendto(g_sock,packet,(size_t)n,0,(struct sockaddr*)&g_phone,sizeof(g_phone))<0)continue;
  OSTime start=OSGetTime(),limit=OSMillisecondsToTicks(ACK_MS);
  while(OSGetTime()-start<limit){
   struct sockaddr_in from;socklen_t fl=sizeof(from);
   ssize_t got=recvfrom(g_sock,ack,sizeof(ack)-1,MSG_DONTWAIT,(struct sockaddr*)&from,&fl);
   if(got>=0){ack[got]='\0';if(strstr(ack,"\"type\": \"ack\"")&&strstr(ack,rm)&&strstr(ack,sm)){++g_acks;return;}}
   else if(errno!=EAGAIN&&errno!=EWOULDBLOCK)break;
   OSYieldThread();
  }
 }
 ++g_failed;
}
static bool verify(uint8_t *p,uint32_t n,uint8_t seed,uint32_t *bad){
 for(uint32_t i=0;i<n;++i)p[i]=(uint8_t)(seed+i*17u+(i>>7));
 for(uint32_t i=0;i<n;++i)if(p[i]!=(uint8_t)(seed+i*17u+(i>>7))){*bad=i;return false;}
 return true;
}
static void test_memory(void){
 static const uint32_t sizes[]={65536,131072,262144,524288,1048576,2097152,4194304};
 uint32_t largest=0;
 for(unsigned i=0;i<sizeof(sizes)/sizeof(sizes[0]);++i){
  uint32_t n=sizes[i],bad=0;uint8_t *p=MEMAllocFromDefaultHeapEx(n,ALIGNMENT);
  if(!p){char m[128];snprintf(m,sizeof(m),"allocation limit at %u bytes",n);log_stage("memory_limit",m);diag("WARN","memory_limit",m);break;}
  bool ok=((uintptr_t)p%ALIGNMENT)==0&&verify(p,n,(uint8_t)(0x30+i),&bad);
  char m[160];snprintf(m,sizeof(m),"size=%u alignment=%s integrity=%s",n,((uintptr_t)p%ALIGNMENT)==0?"OK":"FAIL",ok?"OK":"FAIL");
  log_stage(ok?"memory_ladder":"memory_error",m);diag(ok?"INFO":"ERROR",ok?"memory_ladder":"memory_error",m);
  MEMFreeToDefaultHeap(p);if(!ok)break;largest=n;
 }
 void *blocks[8]={0};unsigned count=0;bool multi=true;
 for(unsigned i=0;i<8;++i){blocks[i]=MEMAllocFromDefaultHeapEx(262144,ALIGNMENT);if(!blocks[i]){multi=false;break;}++count;uint32_t bad=0;if(!verify(blocks[i],262144,(uint8_t)(i+1),&bad))multi=false;}
 for(unsigned i=0;i<count;++i)MEMFreeToDefaultHeap(blocks[i]);
 char m[160];snprintf(m,sizeof(m),"largest_single=%u bytes; simultaneous=%u/8; cleanup=OK",largest,count);log_stage(multi?"memory_multi":"memory_multi_limit",m);diag(multi?"INFO":"WARN","memory_multi",m);
 bool repeat=true;for(unsigned i=0;i<32;++i){uint8_t *p=MEMAllocFromDefaultHeapEx(65536,ALIGNMENT);if(!p){repeat=false;break;}uint32_t bad=0;repeat=verify(p,65536,(uint8_t)i,&bad);MEMFreeToDefaultHeap(p);if(!repeat)break;}
 log_stage(repeat?"memory_repeat":"memory_repeat_error",repeat?"32 allocate/verify/free cycles passed":"repeat cycle allocation or verification failed");diag(repeat?"INFO":"ERROR","memory_repeat",repeat?"32 cycles passed":"repeat cycle failed");
}
static void test_sd(void){
 static FSClient client __attribute__((aligned(64)));
 static FSCmdBlock cmd __attribute__((aligned(64)));
 static FSMountSource source __attribute__((aligned(64)));
 FSInit();FSInitCmdBlock(&cmd);
 FSStatus st=FSAddClient(&client,FS_ERROR_FLAG_ALL);
 if(st!=FS_STATUS_OK){char m[128];snprintf(m,sizeof(m),"FSAddClient status=%d",(int)st);log_stage("sd_client_error",m);diag("ERROR","sd_client",m);return;}
 st=FSGetMountSource(&client,&cmd,FS_MOUNT_SOURCE_SD,&source,FS_ERROR_FLAG_ALL);
 if(st!=FS_STATUS_OK){char m[128];snprintf(m,sizeof(m),"SD source unavailable status=%d",(int)st);log_stage("sd_not_ready",m);diag("WARN","sd_source",m);FSDelClient(&client,FS_ERROR_FLAG_ALL);return;}
 st=FSMount(&client,&cmd,&source,SD_MOUNT,0,FS_ERROR_FLAG_ALL);
 if(st!=FS_STATUS_OK){char m[128];snprintf(m,sizeof(m),"SD mount failed status=%d", (int)st);log_stage("sd_mount_error",m);diag("ERROR","sd_mount",m);FSDelClient(&client,FS_ERROR_FLAG_ALL);return;}
 FSDirectoryHandle dir;st=FSOpenDir(&client,&cmd,SD_MOUNT,&dir,FS_ERROR_FLAG_ALL);
 if(st==FS_STATUS_OK){
  FSDirectoryEntry entry;FSStatus rs=FSReadDir(&client,&cmd,dir,&entry,FS_ERROR_FLAG_ALL);
  char m[192];if(rs==FS_STATUS_OK)snprintf(m,sizeof(m),"SD mounted; first_entry=%s; directory read OK",entry.name);
  else snprintf(m,sizeof(m),"SD mounted; directory read status=%d",(int)rs);
  log_stage(rs==FS_STATUS_OK?"sd_read":"sd_read_warning",m);diag(rs==FS_STATUS_OK?"INFO":"WARN","sd_read",m);
  FSCloseDir(&client,&cmd,dir,FS_ERROR_FLAG_ALL);
 }else{char m[128];snprintf(m,sizeof(m),"SD mounted but root open failed status=%d",(int)st);log_stage("sd_open_error",m);diag("ERROR","sd_open",m);}
 FSUnmount(&client,&cmd,SD_MOUNT,FS_ERROR_FLAG_ALL);FSDelClient(&client,FS_ERROR_FLAG_ALL);FSShutdown();
}
static void test_controller(void){
 log_stage("controller","For the next 12 seconds, press GamePad buttons and move both sticks");
 diag("INFO","controller","12-second input sampling started");
 unsigned int samples=0,button_events=0;float lx=0,ly=0,rx=0,ry=0;OSTime start=OSGetTime();
 while(OSGetTime()-start<OSSecondsToTicks(12)){
  VPADStatus status;VPADReadError err;int got=VPADRead((VPADChan)0,&status,1,&err);
  if(got>0){++samples;if(status.trigger)++button_events;lx=status.leftStick.x;ly=status.leftStick.y;rx=status.rightStick.x;ry=status.rightStick.y;}
  WHBLogConsoleDraw();OSSleepTicks(OSMillisecondsToTicks(16));
 }
 char m[192];snprintf(m,sizeof(m),"samples=%u button_events=%u left=(%.2f,%.2f) right=(%.2f,%.2f)",samples,button_events,lx,ly,rx,ry);
 log_stage(samples?"controller_sampled":"controller_no_samples",m);diag(samples?"INFO":"WARN","controller",m);
}
static volatile int g_worker_done=0;static volatile uint32_t g_worker_count=0;
static OSThread g_worker;static uint8_t g_worker_stack[16*1024] __attribute__((aligned(16)));
static int worker_entry(int argc,void *argv){(void)argc;(void)argv;for(uint32_t i=0;i<2000;++i){++g_worker_count;OSYieldThread();}g_worker_done=1;return 0;}
static void test_thread(void){
 g_worker_done=0;g_worker_count=0;
 BOOL made=OSCreateThread(&g_worker,worker_entry,0,NULL,g_worker_stack+sizeof(g_worker_stack),sizeof(g_worker_stack),16,OS_THREAD_ATTRIB_AFFINITY_ANY);
 if(!made){log_stage("thread_create_error","OSCreateThread returned FALSE");diag("ERROR","thread","create failed");return;}
 OSResumeThread(&g_worker);OSTime start=OSGetTime();
 while(!g_worker_done&&OSGetTime()-start<OSSecondsToTicks(3)){OSYieldThread();OSSleepTicks(OSMillisecondsToTicks(1));}
 if(g_worker_done){int result=-1;OSJoinThread(&g_worker,&result);char m[128];snprintf(m,sizeof(m),"worker completed; count=%u exit=%d",g_worker_count,result);log_stage("thread_pass",m);diag("INFO","thread",m);}
 else{log_stage("thread_timeout","worker did not finish within 3 seconds");diag("ERROR","thread","worker timeout; not joining unfinished thread");}
}
static void test_audio(void){
 AXInit();bool ok=AXIsInit();
 log_stage(ok?"audio_init":"audio_init_error",ok?"AXInit/AXIsInit OK; audio service active":"AXIsInit reports audio service inactive");
 diag(ok?"INFO":"ERROR","audio",ok?"AX audio service initialized":"AX audio initialization failed");
 if(ok){AXQuit();log_stage("audio_shutdown","AXQuit called");diag("INFO","audio_shutdown","AXQuit called");}
}
int main(int argc,char **argv){
 (void)argc;(void)argv;WHBProcInit();WHBLogConsoleInit();
 log_stage("startup",RUN_ID " started; tests are isolated and bounded");
 bool net=net_start();if(net)diag("INFO","startup","Compatibility suite started");
 test_memory();test_sd();test_controller();test_thread();test_audio();
 log_stage("summary","Memory, SD filesystem, GamePad input, thread, and audio service checks finished");diag("INFO","summary","All compatibility stages finished; inspect individual PASS/WARN/ERROR results");
 unsigned int beat=0;OSTime last=OSGetTime();
 while(WHBProcIsRunning()){OSTime now=OSGetTime();if(now-last>=OSSecondsToTicks(5)){char m[96];snprintf(m,sizeof(m),"heartbeat=%u ACKs=%u failed=%u",++beat,g_acks,g_failed);log_stage("heartbeat",m);diag("INFO","heartbeat",m);last=now;}WHBLogConsoleDraw();OSSleepTicks(OSMillisecondsToTicks(16));}
 char m[128];snprintf(m,sizeof(m),"Exit requested; ACKs=%u failed=%u",g_acks,g_failed);log_stage("shutdown",m);diag("INFO","shutdown",m);
 WHBLogConsoleDraw();OSSleepTicks(OSMillisecondsToTicks(50));if(g_sock>=0)close(g_sock);WHBLogConsoleFree();WHBProcShutdown();return 0;
}
