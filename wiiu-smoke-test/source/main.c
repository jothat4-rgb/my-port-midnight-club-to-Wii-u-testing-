#include <whb/proc.h>
#include <whb/gfx.h>
#include <whb/log.h>

int main(int argc, char **argv)
{
    (void)argc;
    (void)argv;

    WHBProcInit();
    WHBLogInit();
    WHBLogPrintf("Wii U GX2 graphics test starting.");

    if (!WHBGfxInit()) {
        WHBLogPrintf("ERROR: WHBGfxInit failed.");
        WHBLogDeinit();
        WHBProcShutdown();
        return 1;
    }

    WHBLogPrintf("GX2 graphics initialized. TV should be blue; GamePad should be magenta.");

    while (WHBProcIsRunning()) {
        WHBGfxBeginRender();

        WHBGfxBeginRenderTV();
        WHBGfxClearColor(0.0f, 0.0f, 1.0f, 1.0f);
        WHBGfxFinishRenderTV();

        WHBGfxBeginRenderDRC();
        WHBGfxClearColor(1.0f, 0.0f, 1.0f, 1.0f);
        WHBGfxFinishRenderDRC();

        WHBGfxFinishRender();
    }

    WHBLogPrintf("GX2 graphics test exiting.");
    WHBGfxShutdown();
    WHBLogDeinit();
    WHBProcShutdown();
    return 0;
}
