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

#define PROBE_ID "wiiu-memory-probe-v1"
#define PHONE_IP "10.197.195.254"
#define PHONE_PORT 47650
#define ACK_TIMEOUT_MS 350
#define MAX_RETRIES 2

static int g_socket = -1;
static struct sockaddr_in g_phone;
static unsigned int g_sequence, g_acknowledged, g_failed;

static void log_stage(const char *stage, const char *message)
{
    OSReport("[MEM-PROBE] stage=%s message=%s\n", stage, message);
    WHBLogPrintf("[%s] %s", stage, message);
}

static bool start_network(void)
{
    g_socket = socket(AF_INET, SOCK_DGRAM, 0);
    if (g_socket < 0) {
        char m[128]; snprintf(m,sizeof(m),"socket FAILED errno=%d",errno);
        log_stage("network",m); return false;
    }
    memset(&g_phone,0,sizeof(g_phone));
    g_phone.sin_family=AF_INET; g_phone.sin_port=htons(PHONE_PORT);
    if (inet_aton(PHONE_IP,&g_phone.sin_addr)==0) {
        log_stage("network","Invalid phone IPv4 address");
        close(g_socket); g_socket=-1; return false;
    }
    log_stage("network","UDP diagnostics ready for Black phone");
    return true;
}

static bool send_diag(const char *level,const char *stage,const char *detail)
{
    if(g_socket<0) return false;
    unsigned int seq=++g_sequence;
    char packet[640],ack[512],run_match[96],seq_match[48];
    int n=snprintf(packet,sizeof(packet),
      "{\"run_id\":\"%s\",\"seq\":%u,\"level\":\"%s\",\"stage\":\"%s\",\"message\":\"%s\",\"source\":\"wiiu-memory-probe-v1/source/main.c\"}",
      PROBE_ID,seq,level,stage,detail);
    if(n<0||(size_t)n>=sizeof(packet)){++g_failed;return false;}
    snprintf(run_match,sizeof(run_match),"\"run_id\": \"%s\"",PROBE_ID);
    snprintf(seq_match,sizeof(seq_match),"\"seq\": %u",seq);
    for(int attempt=0;attempt<MAX_RETRIES;++attempt){
      if(sendto(g_socket,packet,(size_t)n,0,(struct sockaddr*)&g_phone,sizeof(g_phone))<0) continue;
      OSTime start=OSGetTime(),limit=OSMillisecondsToTicks(ACK_TIMEOUT_MS);
      while(OSGetTime()-start<limit){
        struct sockaddr_in from; socklen_t fl=sizeof(from);
        ssize_t got=recvfrom(g_socket,ack,sizeof(ack)-1,MSG_DONTWAIT,(struct sockaddr*)&from,&fl);
        if(got>=0){
          ack[got]='\0';
          if(strstr(ack,"\"type\": \"ack\"")&&strstr(ack,run_match)&&strstr(ack,seq_match)){
            ++g_acknowledged; return true;
          }
        } else if(errno!=EAGAIN&&errno!=EWOULDBLOCK) break;
        OSYieldThread();
      }
    }
    ++g_failed;
    char m[128];snprintf(m,sizeof(m),"ACK timeout seq=%u",seq);
    WHBLogPrintf("[network] %s",m);OSReport("[MEM-PROBE] %s\n",m);
    return false;
}

static bool check_block(uint32_t size,int32_t alignment,uint8_t pattern)
{
    void *p=MEMAllocFromDefaultHeapEx(size,alignment);
    if(!p){
      char m[160];snprintf(m,sizeof(m),"allocation FAILED size=%u alignment=%d",size,alignment);
      log_stage("allocation",m);send_diag("ERROR","allocation",m);return false;
    }
    uintptr_t address=(uintptr_t)p;
    bool aligned=(address%(uintptr_t)alignment)==0;
    if(aligned){
      uint8_t *bytes=(uint8_t*)p;
      for(uint32_t i=0;i<size;i++) bytes[i]=(uint8_t)(pattern+(i*17u));
      for(uint32_t i=0;i<size;i++){
        if(bytes[i]!=(uint8_t)(pattern+(i*17u))){
          char m[128];snprintf(m,sizeof(m),"memory verify FAILED offset=%u",i);
          log_stage("verify",m);send_diag("ERROR","verify",m);
          MEMFreeToDefaultHeap(p);return false;
        }
      }
    }
    char m[192];
    snprintf(m,sizeof(m),"size=%u alignment=%d address_mod_alignment=%u write_read=%s",
      size,alignment,(unsigned)(address%(uintptr_t)alignment),aligned?"OK":"FAILED");
    log_stage(aligned?"allocation":"alignment",m);
    send_diag(aligned?"INFO":"ERROR",aligned?"memory_block":"alignment",m);
    MEMFreeToDefaultHeap(p);
    return aligned;
}

int main(int argc,char **argv)
{
    (void)argc;(void)argv;
    WHBProcInit();WHBLogConsoleInit();
    log_stage("startup",PROBE_ID " started");
    bool net=start_network();
    if(net)send_diag("INFO","startup","Wii U memory probe started");
    bool ok=true;
    ok &= check_block(256,4,0x31);
    ok &= check_block(4096,0x40,0x52);
    ok &= check_block(16384,0x100,0x73);
    ok &= check_block(65536,0x1000,0x94);
    log_stage("cleanup","All successfully allocated test blocks were released");
    send_diag("INFO","cleanup","Test allocations freed to Wii U default heap");
    char summary[160];
    snprintf(summary,sizeof(summary),"memory tests %s; phone ACKs=%u failed=%u",
      ok?"PASSED":"FAILED",g_acknowledged,g_failed);
    log_stage("summary",summary);
    send_diag(ok?"INFO":"ERROR","summary",summary);
    unsigned int beat=0;OSTime last=OSGetTime();
    while(WHBProcIsRunning()){
      OSTime now=OSGetTime();
      if(now-last>=OSSecondsToTicks(5)){
        char m[128];snprintf(m,sizeof(m),"heartbeat=%u ACKs=%u failed=%u",++beat,g_acknowledged,g_failed);
        log_stage("heartbeat",m);send_diag("INFO","heartbeat",m);last=now;
      }
      WHBLogConsoleDraw();OSSleepTicks(OSMillisecondsToTicks(16));
    }
    char m[128];snprintf(m,sizeof(m),"Exit requested; ACKs=%u failed=%u",g_acknowledged,g_failed);
    log_stage("shutdown",m);send_diag("INFO","shutdown",m);
    WHBLogConsoleDraw();OSSleepTicks(OSMillisecondsToTicks(50));
    if(g_socket>=0)close(g_socket);
    WHBLogConsoleFree();WHBProcShutdown();return 0;
}
