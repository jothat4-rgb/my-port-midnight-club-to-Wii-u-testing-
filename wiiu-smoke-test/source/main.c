#include <whb/proc.h>
#include <whb/gfx.h>

int main(int argc, char **argv)
{
    (void)argc;
    (void)argv;

    WHBProcInit();
    WHBGfxInit();

    while (WHBProcIsRunning()) {
        WHBGfxBeginRender();

        /* TV screen: YELLOW */
        WHBGfxBeginRenderTV();
        WHBGfxClearColor(1.0f, 1.0f, 0.0f, 1.0f);
        WHBGfxFinishRenderTV();

        /* Wii U GamePad screen: BLUE */
        WHBGfxBeginRenderDRC();
        WHBGfxClearColor(0.0f, 0.0f, 1.0f, 1.0f);
        WHBGfxFinishRenderDRC();

        WHBGfxFinishRender();
    }

    WHBGfxShutdown();
    WHBProcShutdown();
    return 0;
}
