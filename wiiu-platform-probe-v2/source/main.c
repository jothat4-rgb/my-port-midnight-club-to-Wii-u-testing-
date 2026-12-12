#include <coreinit/debug.h>
#include <coreinit/mutex.h>
#include <coreinit/thread.h>
#include <coreinit/time.h>
#include <whb/proc.h>
#include <whb/log.h>
#include <whb/log_console.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <unistd.h>
#include <errno.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#define PROBE_ID "wiiu-platform-probe-v2"
#define PHONE_IP "10.197.195.254"
#define PHONE_PORT 47650
#define ACK_TIMEOUT_MS 350
#define MAX_RETRIES 2
#define CONTENT_TEST_PATH "/vol/content/PORT_PROBE.txt"

static OSMutex g_probe_mutex;
static int g_socket = -1;
static struct sockaddr_in g_phone;
static unsigned int g_sequence = 0;
static unsigned int g_acknowledged = 0;
static unsigned int g_failed = 0;

static void log_stage(const char *stage, const char *message)
{
    OSReport("[PORT-PROBE-V2] stage=%s message=%s\n", stage, message);
    WHBLogPrintf("[%s] %s", stage, message);
}

static bool start_network(void)
{
    g_socket = socket(AF_INET, SOCK_DGRAM, 0);
    if (g_socket < 0) {
        char message[128];
        snprintf(message, sizeof(message), "UDP socket FAILED errno=%d (%s)",
                 errno, strerror(errno));
        log_stage("network", message);
        return false;
    }

    memset(&g_phone, 0, sizeof(g_phone));
    g_phone.sin_family = AF_INET;
    g_phone.sin_port = htons(PHONE_PORT);
    if (inet_aton(PHONE_IP, &g_phone.sin_addr) == 0) {
        log_stage("network", "Invalid configured phone IPv4 address");
        close(g_socket);
        g_socket = -1;
        return false;
    }

    char message[128];
    snprintf(message, sizeof(message), "UDP socket ready; receiver=%s:%d",
             PHONE_IP, PHONE_PORT);
    log_stage("network", message);
    return true;
}

static bool send_diagnostic(const char *level, const char *stage,
                            const char *detail)
{
    if (g_socket < 0)
        return false;

    const unsigned int seq = ++g_sequence;
    char packet[640];
    char ack[512];

    int length = snprintf(packet, sizeof(packet),
        "{\"run_id\":\"%s\",\"seq\":%u,\"level\":\"%s\","
        "\"stage\":\"%s\",\"message\":\"%s\","
        "\"source\":\"wiiu-platform-probe-v2/source/main.c\"}",
        PROBE_ID, seq, level, stage, detail);

    if (length < 0 || (size_t)length >= sizeof(packet)) {
        log_stage("network", "Diagnostic packet formatting failed");
        ++g_failed;
        return false;
    }

    for (int attempt = 1; attempt <= MAX_RETRIES; ++attempt) {
        ssize_t sent = sendto(g_socket, packet, (size_t)length, 0,
            (const struct sockaddr *)&g_phone, sizeof(g_phone));
        if (sent < 0) {
            char message[128];
            snprintf(message, sizeof(message),
                     "sendto FAILED seq=%u errno=%d attempt=%d",
                     seq, errno, attempt);
            log_stage("network", message);
            continue;
        }

        OSTime started = OSGetTime();
        const OSTime limit = OSMillisecondsToTicks(ACK_TIMEOUT_MS);
        bool got_ack = false;

        while ((OSGetTime() - started) < limit) {
            struct sockaddr_in from;
            socklen_t from_length = sizeof(from);
            ssize_t received = recvfrom(g_socket, ack, sizeof(ack) - 1,
                MSG_DONTWAIT, (struct sockaddr *)&from, &from_length);

            if (received >= 0) {
                ack[received] = '\0';
                char run_match[96];
                char seq_match[48];
                snprintf(run_match, sizeof(run_match),
                         "\"run_id\": \"%s\"", PROBE_ID);
                snprintf(seq_match, sizeof(seq_match),
                         "\"seq\": %u", seq);
                if (strstr(ack, "\"type\": \"ack\"") &&
                    strstr(ack, run_match) && strstr(ack, seq_match)) {
                    got_ack = true;
                    break;
                }
            } else if (errno != EWOULDBLOCK && errno != EAGAIN) {
                break;
            }
            OSYieldThread();
        }

        if (got_ack) {
            ++g_acknowledged;
            return true;
        }
    }

    ++g_failed;
    char message[128];
    snprintf(message, sizeof(message),
             "ACK TIMEOUT seq=%u; receiver may be off or unreachable", seq);
    OSReport("[PORT-PROBE-V2] %s\n", message);
    WHBLogPrintf("[network] %s", message);
    return false;
}

static void test_clock(void)
{
    OSTime start = OSGetTime();
    OSSleepTicks(OSMillisecondsToTicks(20));
    OSTime elapsed = OSGetTime() - start;
    char message[128];
    snprintf(message, sizeof(message),
             "OSGetTime/OSSleepTicks OK; elapsed=%llu ms",
             (unsigned long long)OSTicksToMilliseconds(elapsed));
    log_stage("clock", message);
    send_diagnostic("INFO", "clock", message);
}

static void test_mutex(void)
{
    OSInitMutexEx(&g_probe_mutex, "MC3_WiiU_PortProbe_v2");
    OSLockMutex(&g_probe_mutex);
    OSUnlockMutex(&g_probe_mutex);
    log_stage("mutex", "OSInitMutexEx, OSLockMutex and OSUnlockMutex OK");
    send_diagnostic("INFO", "mutex",
                    "OSInitMutexEx, OSLockMutex and OSUnlockMutex OK");
}

static void test_content_file(void)
{
    FILE *file = fopen(CONTENT_TEST_PATH, "rb");
    if (!file) {
        char message[192];
        snprintf(message, sizeof(message),
                 "OPEN FAILED path=%s errno=%d (%s)",
                 CONTENT_TEST_PATH, errno, strerror(errno));
        log_stage("content_file", message);
        send_diagnostic("ERROR", "content_file", message);
        return;
    }

    char data[128];
    size_t count = fread(data, 1, sizeof(data) - 1, file);
    data[count] = '\0';
    int read_error = ferror(file);
    fclose(file);

    char message[192];
    snprintf(message, sizeof(message),
             "OPEN OK; bytes_read=%u; read_error=%d",
             (unsigned int)count, read_error);
    log_stage("content_file", message);
    WHBLogPrintf("[content_text] %.100s", data);
    send_diagnostic("INFO", "content_file", message);
}

int main(int argc, char **argv)
{
    (void)argc;
    (void)argv;

    WHBProcInit();
    WHBLogConsoleInit();

    log_stage("startup", PROBE_ID " started");
    log_stage("debug", "On-screen log and OSReport are active");

    bool network_ready = start_network();
    if (network_ready)
        send_diagnostic("INFO", "startup",
                        "Platform probe started; Termux receiver reached by UDP if ACK returns");

    test_clock();
    test_mutex();
    test_content_file();

    char ready_message[160];
    snprintf(ready_message, sizeof(ready_message),
             "Checks complete; phone ACKs=%u failed=%u",
             g_acknowledged, g_failed);
    log_stage("ready", ready_message);
    send_diagnostic("INFO", "ready", ready_message);

    unsigned int heartbeat = 0;
    OSTime last_report = OSGetTime();

    while (WHBProcIsRunning()) {
        OSTime now = OSGetTime();
        if (now - last_report >= OSSecondsToTicks(5)) {
            char message[128];
            ++heartbeat;
            snprintf(message, sizeof(message),
                     "heartbeat=%u; phone ACKs=%u failed=%u",
                     heartbeat, g_acknowledged, g_failed);
            log_stage("heartbeat", message);
            send_diagnostic("INFO", "heartbeat", message);
            last_report = now;
        }
        WHBLogConsoleDraw();
        OSSleepTicks(OSMillisecondsToTicks(16));
    }

    char shutdown_message[128];
    snprintf(shutdown_message, sizeof(shutdown_message),
             "Exit requested; phone ACKs=%u failed=%u",
             g_acknowledged, g_failed);
    log_stage("shutdown", shutdown_message);
    send_diagnostic("INFO", "shutdown", shutdown_message);

    WHBLogConsoleDraw();
    OSSleepTicks(OSMillisecondsToTicks(50));
    if (g_socket >= 0)
        close(g_socket);
    WHBLogConsoleFree();
    WHBProcShutdown();
    return 0;
}
