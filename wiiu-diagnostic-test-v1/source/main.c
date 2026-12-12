#include <whb/proc.h>
#include <whb/gfx.h>
#include <coreinit/debug.h>
#include <coreinit/time.h>
#include <coreinit/thread.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>
#include <errno.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#define PHONE_IP "10.197.195.254"
#define PHONE_PORT 47650
#define ACK_TIMEOUT_SEC 2
#define MAX_RETRIES 3

static const char *RUN_ID = "wiiu-netdiag-v1";
static int g_socket = -1;
static struct sockaddr_in g_phone;

static bool sendDiagnostic(unsigned int seq, const char *level,
                           const char *stage, const char *detail)
{
    char packet[512];
    char ack[512];
    char expected[160];

    int length = snprintf(packet, sizeof(packet),
        "{\"run_id\":\"%s\",\"seq\":%u,\"level\":\"%s\","
        "\"stage\":\"%s\",\"message\":\"%s\","
        "\"source\":\"wiiu-diagnostic-test-v1/source/main.c\"}",
        RUN_ID, seq, level, stage, detail);

    if (length < 0 || (size_t)length >= sizeof(packet)) {
        OSReport("[NETDIAG] packet format failed, seq=%u\n", seq);
        return false;
    }

    snprintf(expected, sizeof(expected),
             "\"run_id\": \"%s\", \"seq\": %u", RUN_ID, seq);

    for (int attempt = 1; attempt <= MAX_RETRIES; ++attempt) {
        ssize_t sent = sendto(g_socket, packet, (size_t)length, 0,
            (const struct sockaddr *)&g_phone, sizeof(g_phone));

        if (sent < 0) {
            OSReport("[NETDIAG] sendto failed seq=%u errno=%d attempt=%d\n",
                     seq, errno, attempt);
            continue;
        }

        struct sockaddr_in from;
        socklen_t fromLength = sizeof(from);
        ssize_t received = -1;
        OSTime waitStarted = OSGetTime();
        const OSTime waitLimit = OSSecondsToTicks(ACK_TIMEOUT_SEC);

        while ((OSGetTime() - waitStarted) < waitLimit) {
            fromLength = sizeof(from);
            received = recvfrom(g_socket, ack, sizeof(ack) - 1, MSG_DONTWAIT,
                (struct sockaddr *)&from, &fromLength);
            if (received >= 0)
                break;
            if (errno != EWOULDBLOCK && errno != EAGAIN) {
                OSReport("[NETDIAG] recvfrom failed seq=%u errno=%d attempt=%d\\n",
                         seq, errno, attempt);
                break;
            }
            OSYieldThread();
        }

        if (received < 0) {
            OSReport("[NETDIAG] ACK not received within %d seconds seq=%u attempt=%d errno=%d\\n",
                     ACK_TIMEOUT_SEC, seq, attempt, errno);
            continue;
        }

        ack[received] = '\\0';
        if (strstr(ack, "\\"type\\": \\"ack\\"") &&
            strstr(ack, expected)) {
            OSReport("[NETDIAG] ACK OK seq=%u attempt=%d\\n", seq, attempt);
            return true;
        }

        OSReport("[NETDIAG] unexpected reply seq=%u: %s\\n", seq, ack);
    }

    OSReport("[NETDIAG] DELIVERY FAILED seq=%u after %d attempts\n",
             seq, MAX_RETRIES);
    return false;
}

static bool startNetworkDiagnostic(void)
{
    OSReport("[NETDIAG] Stage 1: creating UDP socket\n");
    g_socket = socket(AF_INET, SOCK_DGRAM, 0);
    if (g_socket < 0) {
        OSReport("[NETDIAG] socket() failed errno=%d\n", errno);
        return false;
    }

    memset(&g_phone, 0, sizeof(g_phone));
    g_phone.sin_family = AF_INET;
    g_phone.sin_port = htons(PHONE_PORT);
    if (inet_aton(PHONE_IP, &g_phone.sin_addr) == 0) {
        OSReport("[NETDIAG] invalid receiver IPv4 address: %s\n", PHONE_IP);
        close(g_socket);
        g_socket = -1;
        return false;
    }

    OSReport("[NETDIAG] Stage 2: UDP socket ready; receiver=%s:%d\n",
             PHONE_IP, PHONE_PORT);
    return true;
}

int main(int argc, char **argv)
{
    (void)argc;
    (void)argv;

    WHBProcInit();
    WHBGfxInit();

    bool networkReady = startNetworkDiagnostic();
    bool allDelivered = false;

    if (networkReady) {
        OSReport("[NETDIAG] Stage 3: sending startup message\n");
        bool a = sendDiagnostic(1, "INFO", "startup",
                                "Wii U diagnostic test started");
        bool b = sendDiagnostic(2, "INFO", "network",
                                "UDP socket created; checking phone receiver");
        bool c = sendDiagnostic(3, "INFO", "complete",
                                "Wii U diagnostic test reached send stage");
        allDelivered = a && b && c;
        sendDiagnostic(4, allDelivered ? "INFO" : "ERROR", "summary",
                       allDelivered ? "All test messages acknowledged"
                                    : "One or more messages were not acknowledged");
    } else {
        OSReport("[NETDIAG] Network diagnostic could not start; see error above\n");
    }

    OSReport("[NETDIAG] Test result: %s\n",
             allDelivered ? "ALL ACKNOWLEDGED" : "NOT FULLY ACKNOWLEDGED");

    while (WHBProcIsRunning()) {
        WHBGfxBeginRender();
        WHBGfxBeginRenderTV();
        if (allDelivered)
            WHBGfxClearColor(0.02f, 0.35f, 0.08f, 1.0f);
        else
            WHBGfxClearColor(0.45f, 0.04f, 0.02f, 1.0f);
        WHBGfxFinishRenderTV();

        WHBGfxBeginRenderDRC();
        if (allDelivered)
            WHBGfxClearColor(0.02f, 0.35f, 0.08f, 1.0f);
        else
            WHBGfxClearColor(0.45f, 0.04f, 0.02f, 1.0f);
        WHBGfxFinishRenderDRC();
        WHBGfxFinishRender();
    }

    if (g_socket >= 0)
        close(g_socket);
    WHBGfxShutdown();
    WHBProcShutdown();
    return 0;
}
