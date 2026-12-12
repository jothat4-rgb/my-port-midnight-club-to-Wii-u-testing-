#include <coreinit/debug.h>
#include <coreinit/mutex.h>
#include <coreinit/thread.h>
#include <coreinit/time.h>
#include <whb/proc.h>
#include <whb/log.h>
#include <whb/log_console.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>

#define PROBE_ID "wiiu-platform-probe-v1"
#define CONTENT_TEST_PATH "/vol/content/PORT_PROBE.txt"

static OSMutex g_probe_mutex;

static void log_stage(const char *stage, const char *message)
{
    OSReport("[PORT-PROBE] stage=%s message=%s\n", stage, message);
    WHBLogPrintf("[%s] %s", stage, message);
}

static void test_clock(void)
{
    OSTime start = OSGetTime();
    OSSleepTicks(OSMillisecondsToTicks(20));
    OSTime elapsed = OSGetTime() - start;
    unsigned long long elapsed_ms =
        (unsigned long long)OSTicksToMilliseconds(elapsed);
    char message[128];
    snprintf(message, sizeof(message),
             "OSGetTime/OSSleepTicks OK; elapsed=%llu ms", elapsed_ms);
    log_stage("clock", message);
}

static void test_mutex(void)
{
    OSInitMutexEx(&g_probe_mutex, "MC3_WiiU_PortProbe");
    OSLockMutex(&g_probe_mutex);
    OSUnlockMutex(&g_probe_mutex);
    log_stage("mutex", "OSInitMutexEx, OSLockMutex and OSUnlockMutex OK");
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
}

int main(int argc, char **argv)
{
    (void)argc;
    (void)argv;

    WHBProcInit();
    WHBLogConsoleInit();

    log_stage("startup", PROBE_ID " started");
    log_stage("debug", "On-screen WHB log console and OSReport are active");

    test_clock();
    test_mutex();
    test_content_file();

    log_stage("ready", "Probe checks complete; leave this screen using the normal Wii U exit control");

    unsigned int heartbeat = 0;
    OSTime last_report = OSGetTime();

    while (WHBProcIsRunning()) {
        OSTime now = OSGetTime();
        if (now - last_report >= OSSecondsToTicks(5)) {
            char message[96];
            ++heartbeat;
            snprintf(message, sizeof(message),
                     "heartbeat=%u; elapsed=%llu seconds",
                     heartbeat,
                     (unsigned long long)OSTicksToSeconds(now - last_report));
            log_stage("heartbeat", message);
            last_report = now;
        }
        WHBLogConsoleDraw();
        OSSleepTicks(OSMillisecondsToTicks(16));
    }

    log_stage("shutdown", "Application exit requested; beginning orderly cleanup");
    WHBLogConsoleDraw();
    OSSleepTicks(OSMillisecondsToTicks(100));

    WHBLogConsoleFree();
    WHBProcShutdown();
    return 0;
}
