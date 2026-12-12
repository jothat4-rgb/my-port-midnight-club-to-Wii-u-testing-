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

        WHBGfxBeginRenderTV();
        WHBGfxClearColor(0.0f, 0.0f, 1.0f, 1.0f);
        WHBGfxFinishRenderTV();

        WHBGfxBeginRenderDRC();
        WHBGfxClearColor(1.0f, 0.0f, 1.0f, 1.0f);
        WHBGfxFinishRenderDRC();

        WHBGfxFinishRender();
    }

    WHBGfxShutdown();
    WHBProcShutdown();
    return 0;
}
