#include <gfd.h>
#include <gx2/draw.h>
#include <gx2/shaders.h>
#include <gx2r/draw.h>
#include <gx2r/buffer.h>
#include <whb/proc.h>
#include <whb/gfx.h>
#include <coreinit/debug.h>
#include <math.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CUBE_VERTICES 36
#define FACE_COUNT 6

typedef struct {
    int face;
    float depth;
} FaceOrder;

static const float cubeCorners[8][3] = {
    {-0.75f, -0.75f, -0.75f},
    { 0.75f, -0.75f, -0.75f},
    { 0.75f,  0.75f, -0.75f},
    {-0.75f,  0.75f, -0.75f},
    {-0.75f, -0.75f,  0.75f},
    { 0.75f, -0.75f,  0.75f},
    { 0.75f,  0.75f,  0.75f},
    {-0.75f,  0.75f,  0.75f}
};

static const int faceCorners[FACE_COUNT][6] = {
    {4, 5, 6, 4, 6, 7}, /* front */
    {1, 0, 3, 1, 3, 2}, /* back */
    {0, 4, 7, 0, 7, 3}, /* left */
    {5, 1, 2, 5, 2, 6}, /* right */
    {3, 7, 6, 3, 6, 2}, /* top */
    {0, 1, 5, 0, 5, 4}  /* bottom */
};

static const float faceColours[FACE_COUNT][4] = {
    {1.0f, 0.15f, 0.12f, 1.0f},
    {0.15f, 0.75f, 1.0f, 1.0f},
    {0.20f, 1.0f, 0.35f, 1.0f},
    {1.0f, 0.75f, 0.12f, 1.0f},
    {0.75f, 0.25f, 1.0f, 1.0f},
    {1.0f, 0.35f, 0.70f, 1.0f}
};

static void rotatePoint(const float in[3], float angleX, float angleY,
                        float out[3])
{
    float cx = cosf(angleX);
    float sx = sinf(angleX);
    float cy = cosf(angleY);
    float sy = sinf(angleY);

    float y = in[1] * cx - in[2] * sx;
    float z = in[1] * sx + in[2] * cx;

    out[0] = in[0] * cy + z * sy;
    out[1] = y;
    out[2] = -in[0] * sy + z * cy;
}

static void buildCube(float angle, float positions[CUBE_VERTICES * 4],
                      float colours[CUBE_VERTICES * 4])
{
    float rotated[8][3];
    FaceOrder order[FACE_COUNT];

    for (int i = 0; i < 8; ++i) {
        rotatePoint(cubeCorners[i], angle * 0.73f, angle, rotated[i]);
    }

    for (int face = 0; face < FACE_COUNT; ++face) {
        float depth = 0.0f;
        for (int corner = 0; corner < 6; ++corner) {
            depth += rotated[faceCorners[face][corner]][2];
        }
        order[face].face = face;
        order[face].depth = depth / 6.0f;
    }

    /* Draw far faces first because this simple demo does not use a depth buffer. */
    for (int i = 0; i < FACE_COUNT - 1; ++i) {
        for (int j = i + 1; j < FACE_COUNT; ++j) {
            if (order[i].depth < order[j].depth) {
                FaceOrder temp = order[i];
                order[i] = order[j];
                order[j] = temp;
            }
        }
    }

    int vertex = 0;
    for (int sortedFace = 0; sortedFace < FACE_COUNT; ++sortedFace) {
        int face = order[sortedFace].face;
        for (int corner = 0; corner < 6; ++corner) {
            int index = faceCorners[face][corner];
            float x = rotated[index][0];
            float y = rotated[index][1];
            float z = rotated[index][2];
            float cameraDepth = z + 3.2f;
            float scale = 1.8f / cameraDepth;

            positions[vertex * 4 + 0] = x * scale;
            positions[vertex * 4 + 1] = y * scale;
            positions[vertex * 4 + 2] = 0.5f;
            positions[vertex * 4 + 3] = 1.0f;

            memcpy(&colours[vertex * 4], faceColours[face],
                   sizeof(faceColours[face]));
            ++vertex;
        }
    }
}

static bool loadShader(WHBGfxShaderGroup *group)
{
    FILE *file = fopen("/vol/content/pos_col_shader.gsh", "rb");
    if (!file)
        return false;

    if (fseek(file, 0, SEEK_END) != 0) {
        fclose(file);
        return false;
    }

    long size = ftell(file);
    if (size <= 0 || fseek(file, 0, SEEK_SET) != 0) {
        fclose(file);
        return false;
    }

    void *data = malloc((size_t)size);
    if (!data) {
        fclose(file);
        return false;
    }

    bool readOk = fread(data, 1, (size_t)size, file) == (size_t)size;
    fclose(file);

    bool loaded = false;
    if (readOk) {
        loaded = WHBGfxLoadGFDShaderGroup(group, 0, data);
    }
    free(data);

    if (!loaded)
        return false;

    WHBGfxInitShaderAttribute(group, "aPosition", 0, 0,
                              GX2_ATTRIB_FORMAT_FLOAT_32_32_32_32);
    WHBGfxInitShaderAttribute(group, "aColour", 1, 0,
                              GX2_ATTRIB_FORMAT_FLOAT_32_32_32_32);
    WHBGfxInitFetchShader(group);
    return true;
}

int main(int argc, char **argv)
{
    (void)argc;
    (void)argv;

    WHBProcInit();
    WHBGfxInit();

    WHBGfxShaderGroup shader = {0};
    if (!loadShader(&shader)) {
        OSFatal("Cube test: could not load GX2 shader from /vol/content");
        WHBGfxShutdown();
        WHBProcShutdown();
        return 1;
    }

    GX2RBuffer positionBuffer = {0};
    positionBuffer.flags = GX2R_RESOURCE_BIND_VERTEX_BUFFER |
                           GX2R_RESOURCE_USAGE_CPU_READ |
                           GX2R_RESOURCE_USAGE_CPU_WRITE |
                           GX2R_RESOURCE_USAGE_GPU_READ;
    positionBuffer.elemSize = 4 * sizeof(float);
    positionBuffer.elemCount = CUBE_VERTICES;
    GX2RCreateBuffer(&positionBuffer);

    GX2RBuffer colourBuffer = {0};
    colourBuffer.flags = GX2R_RESOURCE_BIND_VERTEX_BUFFER |
                         GX2R_RESOURCE_USAGE_CPU_READ |
                         GX2R_RESOURCE_USAGE_CPU_WRITE |
                         GX2R_RESOURCE_USAGE_GPU_READ;
    colourBuffer.elemSize = 4 * sizeof(float);
    colourBuffer.elemCount = CUBE_VERTICES;
    GX2RCreateBuffer(&colourBuffer);

    float positions[CUBE_VERTICES * 4];
    float colours[CUBE_VERTICES * 4];
    float angle = 0.0f;

    while (WHBProcIsRunning()) {
        buildCube(angle, positions, colours);
        angle += 0.018f;

        void *buffer = GX2RLockBufferEx(&positionBuffer, 0);
        memcpy(buffer, positions, sizeof(positions));
        GX2RUnlockBufferEx(&positionBuffer, 0);

        buffer = GX2RLockBufferEx(&colourBuffer, 0);
        memcpy(buffer, colours, sizeof(colours));
        GX2RUnlockBufferEx(&colourBuffer, 0);

        WHBGfxBeginRender();

        WHBGfxBeginRenderTV();
        WHBGfxClearColor(0.025f, 0.035f, 0.075f, 1.0f);
        GX2SetFetchShader(&shader.fetchShader);
        GX2SetVertexShader(shader.vertexShader);
        GX2SetPixelShader(shader.pixelShader);
        GX2RSetAttributeBuffer(&positionBuffer, 0, positionBuffer.elemSize, 0);
        GX2RSetAttributeBuffer(&colourBuffer, 1, colourBuffer.elemSize, 0);
        GX2DrawEx(GX2_PRIMITIVE_MODE_TRIANGLES, CUBE_VERTICES, 0, 1);
        WHBGfxFinishRenderTV();

        WHBGfxBeginRenderDRC();
        WHBGfxClearColor(0.035f, 0.025f, 0.065f, 1.0f);
        GX2SetFetchShader(&shader.fetchShader);
        GX2SetVertexShader(shader.vertexShader);
        GX2SetPixelShader(shader.pixelShader);
        GX2RSetAttributeBuffer(&positionBuffer, 0, positionBuffer.elemSize, 0);
        GX2RSetAttributeBuffer(&colourBuffer, 1, colourBuffer.elemSize, 0);
        GX2DrawEx(GX2_PRIMITIVE_MODE_TRIANGLES, CUBE_VERTICES, 0, 1);
        WHBGfxFinishRenderDRC();

        WHBGfxFinishRender();
    }

    GX2RDestroyBufferEx(&positionBuffer, 0);
    GX2RDestroyBufferEx(&colourBuffer, 0);
    WHBGfxShutdown();
    WHBProcShutdown();
    return 0;
}
