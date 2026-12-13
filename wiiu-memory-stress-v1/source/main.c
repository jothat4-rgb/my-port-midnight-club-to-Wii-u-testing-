#include <coreinit/debug.h>
#include <coreinit/time.h>
#include <coreinit/thread.h>
#include <coreinit/memdefaultheap.h>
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
#define PROBE_ID "wiiu-memory-stress-v1"
#define PHONE_IP "10.197.195.254"
#define PHONE_PORT 47650
#define ACK_TIMEOUT_MS 350
#define MAX_RETRIES 2
#define ALIGNMENT 64
#define MAX_LADDER_BYTES (4u * 1024u * 1024u)
#define MULTI_BLOCK_COUNT 8
#define MULTI_BLOCK_BYTES (256u * 1024u)
#define REPEAT_COUNT 32
#define REPEAT_BYTES (64u * 1024u)
static int g_socket=-1;
static struct sockaddr_in g_phone;
static unsigned int g_sequence,g_acknowledged,g_failed;
static void log_stage(const char *stage,const char *message){
 OSReport("[MEM-STRESS-V1] stage=%s message=%s\n",stage,message);
 WHBLogPrintf("[%s] %s",stage,message);
}
static bool start_network(void){
 g_socket=socket(AF_INET,SOCK_DGRAM,0);
 if(g_socket<0){char m[128];snprintf(m,sizeof(m),"socket FAILED errno=%d",errno);log_stage("network",m);return false;}
 memset(&g_phone,0,sizeof(g_phone));g_phone.sin_family=AF_INET;g_phone.sin_port=htons(PHONE_PORT);
 if(inet_aton(PHONE_IP,&g_phone.sin_addr)==0){log_stage("network","Invalid phone IPv4 address");close(g_socket);g_socket=-1;return false;}
 log_stage("network","UDP diagnostics ready for Black phone");return true;
}
static bool send_diag(const char *level,const char *stage,const char *detail){
 if(g_socket<0)return false;
 unsigned int seq=++g_sequence;char packet[640],ack[512],run_match[96],seq_match[48];
 int n=snprintf(packet,sizeof(packet),"{\"run_id\":\"%s\",\"seq\":%u,\"level\":\"%s\",\"stage\":\"%s\",\"message\":\"%s\",\"source\":\"wiiu-memory-stress-v1/source/main.c\"}",PROBE_ID,seq,level,stage,detail);
 if(n<0||(size_t)n>=sizeof(packet)){++g_failed;return false;}
 snprintf(run_match,sizeof(run_match),"\"run_id\": \"%s\"",PROBE_ID);
 snprintf(seq_match,sizeof(seq_match),"\"seq\": %u",seq);
 for(int attempt=0;attempt<MAX_RETRIES;++attempt){
  if(sendto(g_socket,packet,(size_t)n,0,(struct sockaddr*)&g_phone,sizeof(g_phone))<0)continue;
  OSTime started=OSGetTime(),limit=OSMillisecondsToTicks(ACK_TIMEOUT_MS);
  while(OSGetTime()-started<limit){
   struct sockaddr_in from;socklen_t fl=sizeof(from);
   ssize_t got=recvfrom(g_socket,ack,sizeof(ack)-1,MSG_DONTWAIT,(struct sockaddr*)&from,&fl);
   if(got>=0){ack[got]='\0';if(strstr(ack,"\"type\": \"ack\"")&&strstr(ack,run_match)&&strstr(ack,seq_match)){++g_acknowledged;return true;}}
   else if(errno!=EAGAIN&&errno!=EWOULDBLOCK)break;
   OSYieldThread();
  }
 }
 ++g_failed;char m[96];snprintf(m,sizeof(m),"ACK timeout seq=%u",seq);log_stage("network",m);return false;
}
static bool verify_memory(uint8_t *p,uint32_t bytes,uint8_t seed,uint32_t *bad){
 for(uint32_t i=0;i<bytes;++i)p[i]=(uint8_t)(seed+(i*29u)+(i>>8));
 for(uint32_t i=0;i<bytes;++i){uint8_t expected=(uint8_t)(seed+(i*29u)+(i>>8));if(p[i]!=expected){*bad=i;return false;}}
 return true;
}
static uint32_t test_size_ladder(void){
 static const uint32_t sizes[]={64u*1024u,128u*1024u,256u*1024u,512u*1024u,1024u*1024u,2u*1024u*1024u,MAX_LADDER_BYTES};
 uint32_t largest=0;
 for(unsigned int s=0;s<sizeof(sizes)/sizeof(sizes[0]);++s){
  uint32_t bytes=sizes[s];void *p=MEMAllocFromDefaultHeapEx(bytes,ALIGNMENT);
  if(!p){char m[160];snprintf(m,sizeof(m),"limit reached; allocation unavailable at %u bytes; larger steps skipped",bytes);log_stage("ladder_limit",m);send_diag("WARN","ladder_limit",m);break;}
  uint32_t bad=0;bool aligned=((uintptr_t)p%ALIGNMENT)==0;bool intact=aligned&&verify_memory((uint8_t*)p,bytes,(uint8_t)(0x31u+s),&bad);
  char m[192];
  if(!aligned)snprintf(m,sizeof(m),"size=%u alignment FAILED address_mod=%u",bytes,(unsigned)((uintptr_t)p%ALIGNMENT));
  else if(!intact)snprintf(m,sizeof(m),"size=%u verify FAILED offset=%u",bytes,bad);
  else snprintf(m,sizeof(m),"size=%u alignment=%u write_read=OK",bytes,ALIGNMENT);
  log_stage(intact?"ladder_step":"ladder_error",m);send_diag(intact?"INFO":"ERROR",intact?"ladder_step":"ladder_error",m);
  MEMFreeToDefaultHeap(p);if(!intact)break;largest=bytes;OSSleepTicks(OSMillisecondsToTicks(40));
 }
 return largest;
}
static bool test_simultaneous_blocks(void){
 void *blocks[MULTI_BLOCK_COUNT]={0};unsigned int allocated=0;bool ok=true;
 for(unsigned int i=0;i<MULTI_BLOCK_COUNT;++i){
  blocks[i]=MEMAllocFromDefaultHeapEx(MULTI_BLOCK_BYTES,ALIGNMENT);
  if(!blocks[i]){ok=false;break;}++allocated;uint32_t bad=0;
  if(((uintptr_t)blocks[i]%ALIGNMENT)!=0||!verify_memory((uint8_t*)blocks[i],MULTI_BLOCK_BYTES,(uint8_t)(0x60u+i),&bad)){
   char m[128];snprintf(m,sizeof(m),"block=%u verify/alignment FAILED offset=%u",i,bad);log_stage("multi_error",m);send_diag("ERROR","multi_error",m);ok=false;break;
  }
 }
 for(unsigned int i=0;i<allocated;++i)MEMFreeToDefaultHeap(blocks[i]);
 char m[160];snprintf(m,sizeof(m),"requested=%u blocks of %u bytes; allocated=%u; cleanup=OK",MULTI_BLOCK_COUNT,MULTI_BLOCK_BYTES,allocated);
 log_stage(ok?"multi_block":"multi_block_limit",m);send_diag(ok?"INFO":"WARN",ok?"multi_block":"multi_block_limit",m);return ok;
}
static bool test_repeated_cycles(void){
 for(unsigned int cycle=1;cycle<=REPEAT_COUNT;++cycle){
  uint8_t *p=(uint8_t*)MEMAllocFromDefaultHeapEx(REPEAT_BYTES,ALIGNMENT);
  if(!p){char m[128];snprintf(m,sizeof(m),"allocation unavailable at cycle=%u",cycle);log_stage("repeat_limit",m);send_diag("WARN","repeat_limit",m);return false;}
  uint32_t bad=0;bool ok=verify_memory(p,REPEAT_BYTES,(uint8_t)(cycle*7u),&bad);MEMFreeToDefaultHeap(p);
  if(!ok){char m[128];snprintf(m,sizeof(m),"verify FAILED cycle=%u offset=%u",cycle,bad);log_stage("repeat_error",m);send_diag("ERROR","repeat_error",m);return false;}
 }
 char m[128];snprintf(m,sizeof(m),"cycles=%u; bytes_per_cycle=%u; every block freed; verify=OK",REPEAT_COUNT,REPEAT_BYTES);
 log_stage("repeat_cycles",m);send_diag("INFO","repeat_cycles",m);return true;
}
int main(int argc,char **argv){
 (void)argc;(void)argv;WHBProcInit();WHBLogConsoleInit();
 log_stage("startup",PROBE_ID " started; conservative limits enabled");
 bool net=start_network();if(net)send_diag("INFO","startup","Memory stress test started");
 uint32_t largest=test_size_ladder();bool multi=test_simultaneous_blocks();bool repeat=test_repeated_cycles();
 char summary[192];snprintf(summary,sizeof(summary),"completed; largest_single_verified=%u bytes; simultaneous=%s; repeated=%s; ACKs=%u failed=%u",largest,multi?"PASS":"LIMIT/FAIL",repeat?"PASS":"LIMIT/FAIL",g_acknowledged,g_failed);
 log_stage("summary",summary);send_diag((multi&&repeat&&largest>0)?"INFO":"WARN","summary",summary);
 log_stage("cleanup","All test allocations released; no intentional heap exhaustion");send_diag("INFO","cleanup","All test allocations released");
 unsigned int beat=0;OSTime last=OSGetTime();
 while(WHBProcIsRunning()){OSTime now=OSGetTime();if(now-last>=OSSecondsToTicks(5)){char m[128];snprintf(m,sizeof(m),"heartbeat=%u ACKs=%u failed=%u",++beat,g_acknowledged,g_failed);log_stage("heartbeat",m);send_diag("INFO","heartbeat",m);last=now;}WHBLogConsoleDraw();OSSleepTicks(OSMillisecondsToTicks(16));}
 char m[128];snprintf(m,sizeof(m),"Exit requested; ACKs=%u failed=%u",g_acknowledged,g_failed);log_stage("shutdown",m);send_diag("INFO","shutdown",m);
 WHBLogConsoleDraw();OSSleepTicks(OSMillisecondsToTicks(50));if(g_socket>=0)close(g_socket);WHBLogConsoleFree();WHBProcShutdown();return 0;
}
