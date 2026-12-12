#include <gfd.h>
#include <gx2/draw.h>
#include <gx2/shaders.h>
#include <gx2r/draw.h>
#include <gx2r/buffer.h>
#include <whb/proc.h>
#include <whb/gfx.h>
#include <coreinit/debug.h>
#include <coreinit/time.h>
#include <coreinit/thread.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <unistd.h>
#include <errno.h>
#include <math.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pos_col_shader.h"

#define PHONE_IP "10.197.195.254"
#define PHONE_PORT 47650
#define ACK_TIMEOUT_SEC 2
#define MAX_RETRIES 3
#define CUBE_VERTICES 36
#define FACE_COUNT 6

static const char *RUN_ID = "wiiu-cube-netdiag-v1";
static int g_socket = -1;
static struct sockaddr_in g_phone;
static unsigned int g_sequence = 0;
static bool g_network_ok = false;

typedef struct { int face; float depth; } FaceOrder;

static const float cubeCorners[8][3] = {
    {-0.75f,-0.75f,-0.75f},{0.75f,-0.75f,-0.75f},
    {0.75f,0.75f,-0.75f},{-0.75f,0.75f,-0.75f},
    {-0.75f,-0.75f,0.75f},{0.75f,-0.75f,0.75f},
    {0.75f,0.75f,0.75f},{-0.75f,0.75f,0.75f}
};
static const int faceCorners[FACE_COUNT][6] = {
    {4,5,6,4,6,7},{1,0,3,1,3,2},{0,4,7,0,7,3},
    {5,1,2,5,2,6},{3,7,6,3,6,2},{0,1,5,0,5,4}
};
static const float faceColours[FACE_COUNT][4] = {
    {1.0f,0.15f,0.12f,1.0f},{0.15f,0.75f,1.0f,1.0f},
    {0.20f,1.0f,0.35f,1.0f},{1.0f,0.75f,0.12f,1.0f},
    {0.75f,0.25f,1.0f,1.0f},{1.0f,0.35f,0.70f,1.0f}
};

static bool sendDiagnostic(const char *level, const char *stage, const char *detail)
{
    if (g_socket < 0) return false;
    unsigned int seq = ++g_sequence;
    char packet[768], ack[768], expected[160];
    int length = snprintf(packet, sizeof(packet),
        "{\"run_id\":\"%s\",\"seq\":%u,\"level\":\"%s\","
        "\"stage\":\"%s\",\"message\":\"%s\","
        "\"source\":\"wiiu-cube-netdiag-v1/source/main.c\"}",
        RUN_ID, seq, level, stage, detail);
    if (length < 0 || (size_t)length >= sizeof(packet)) {
        OSReport("[CUBE-DIAG] packet formatting failed at %s\n", stage);
        return false;
    }
    snprintf(expected, sizeof(expected), "\"run_id\": \"%s\", \"seq\": %u", RUN_ID, seq);

    for (int attempt = 1; attempt <= MAX_RETRIES; ++attempt) {
        ssize_t sent = sendto(g_socket, packet, (size_t)length, 0,
            (const struct sockaddr *)&g_phone, sizeof(g_phone));
        if (sent < 0) {
            OSReport("[CUBE-DIAG] sendto failed stage=%s errno=%d attempt=%d\n",
                     stage, errno, attempt);
            continue;
        }
        char fromBuffer[768];
        struct sockaddr_in from;
        socklen_t fromLength = sizeof(from);
        ssize_t received = -1;
        OSTime started = OSGetTime();
        OSTime limit = OSSecondsToTicks(ACK_TIMEOUT_SEC);
        while ((OSGetTime() - started) < limit) {
            fromLength = sizeof(from);
            received = recvfrom(g_socket, fromBuffer, sizeof(fromBuffer)-1,
                MSG_DONTWAIT, (struct sockaddr *)&from, &fromLength);
            if (received >= 0) break;
            if (errno != EWOULDBLOCK && errno != EAGAIN) {
                OSReport("[CUBE-DIAG] recvfrom failed stage=%s errno=%d\n",
                         stage, errno);
                break;
            }
            OSYieldThread();
        }
        if (received < 0) {
            OSReport("[CUBE-DIAG] ACK timeout stage=%s attempt=%d errno=%d\n",
                     stage, attempt, errno);
            continue;
        }
        fromBuffer[received] = '\0';
        if (strstr(fromBuffer, "\"type\": \"ack\"") &&
            strstr(fromBuffer, expected)) {
            OSReport("[CUBE-DIAG] ACK seq=%u stage=%s\n", seq, stage);
            return true;
        }
        OSReport("[CUBE-DIAG] unexpected ACK stage=%s data=%s\n", stage, fromBuffer);
    }
    OSReport("[CUBE-DIAG] delivery failed seq=%u stage=%s\n", seq, stage);
    return false;
}

static bool beginNetwork(void)
{
    OSReport("[CUBE-DIAG] creating UDP socket\n");
    g_socket = socket(AF_INET, SOCK_DGRAM, 0);
    if (g_socket < 0) {
        OSReport("[CUBE-DIAG] socket() failed errno=%d\n", errno);
        return false;
    }
    memset(&g_phone, 0, sizeof(g_phone));
    g_phone.sin_family = AF_INET;
    g_phone.sin_port = htons(PHONE_PORT);
    if (inet_aton(PHONE_IP, &g_phone.sin_addr) == 0) {
        OSReport("[CUBE-DIAG] invalid receiver address %s\n", PHONE_IP);
        close(g_socket); g_socket = -1;
        return false;
    }
    OSReport("[CUBE-DIAG] socket ready; receiver=%s:%d\n", PHONE_IP, PHONE_PORT);
    return true;
}

static void rotatePoint(const float in[3], float ax, float ay, float out[3])
{
    float cx=cosf(ax), sx=sinf(ax), cy=cosf(ay), sy=sinf(ay);
    float y=in[1]*cx-in[2]*sx, z=in[1]*sx+in[2]*cx;
    out[0]=in[0]*cy+z*sy; out[1]=y; out[2]=-in[0]*sy+z*cy;
}

static void buildCube(float angle, float positions[CUBE_VERTICES*4],
                      float colours[CUBE_VERTICES*4])
{
    float rotated[8][3]; FaceOrder order[FACE_COUNT];
    for (int i=0;i<8;i++) rotatePoint(cubeCorners[i],angle*0.73f,angle,rotated[i]);
    for (int f=0;f<FACE_COUNT;f++) {
        float depth=0.0f;
        for (int c=0;c<6;c++) depth+=rotated[faceCorners[f][c]][2];
        order[f].face=f; order[f].depth=depth/6.0f;
    }
    for (int i=0;i<FACE_COUNT-1;i++) for (int j=i+1;j<FACE_COUNT;j++)
        if (order[i].depth<order[j].depth) {
            FaceOrder t=order[i]; order[i]=order[j]; order[j]=t;
        }
    int v=0;
    for (int sf=0;sf<FACE_COUNT;sf++) {
        int f=order[sf].face;
        for (int c=0;c<6;c++) {
            int idx=faceCorners[f][c];
            float z=rotated[idx][2], depth=z+3.2f, scale=1.8f/depth;
            positions[v*4+0]=rotated[idx][0]*scale;
            positions[v*4+1]=rotated[idx][1]*scale;
            positions[v*4+2]=0.5f; positions[v*4+3]=1.0f;
            memcpy(&colours[v*4],faceColours[f],sizeof(faceColours[f]));
            ++v;
        }
    }
}

static bool loadCubeShader(WHBGfxShaderGroup *shader)
{
    if (pos_col_shader_gsh_size < 4 ||
        memcmp(pos_col_shader_gsh, "Gfx2", 4) != 0) {
        OSReport("[CUBE-DIAG] embedded shader header invalid; bytes=%u\n",
                 (unsigned int)pos_col_shader_gsh_size);
        return false;
    }
    OSReport("[CUBE-DIAG] embedded shader header valid; bytes=%u\n",
             (unsigned int)pos_col_shader_gsh_size);
    if (!WHBGfxLoadGFDShaderGroup(shader, 0, pos_col_shader_gsh)) {
        OSReport("[CUBE-DIAG] WHBGfxLoadGFDShaderGroup returned false\n");
        return false;
    }
    WHBGfxInitShaderAttribute(shader,"aPosition",0,0,
                              GX2_ATTRIB_FORMAT_FLOAT_32_32_32_32);
    WHBGfxInitShaderAttribute(shader,"aColour",1,0,
                              GX2_ATTRIB_FORMAT_FLOAT_32_32_32_32);
    WHBGfxInitFetchShader(shader);
    return true;
}

int main(int argc, char **argv)
{
    (void)argc; (void)argv;
    WHBProcInit();
    WHBGfxInit();

    bool networkReady=beginNetwork();
    if (networkReady) {
        g_network_ok = sendDiagnostic("INFO","startup","Combined network and GX2 cube diagnostic started");
        g_network_ok &= sendDiagnostic("INFO","network","UDP socket created; phone receiver acknowledged");
    } else {
        OSReport("[CUBE-DIAG] network unavailable; continuing graphics checks locally\n");
    }

    WHBGfxShaderGroup shader={0};
    bool shaderReady=loadCubeShader(&shader);
    if (networkReady)
        g_network_ok &= sendDiagnostic(shaderReady?"INFO":"ERROR","shader_load",
            shaderReady?"Embedded GX2 shader loaded successfully":"Embedded shader validation or GX2 shader load failed");

    GX2RBuffer positionBuffer={0}, colourBuffer={0};
    bool buffersReady=false;
    if (shaderReady) {
        positionBuffer.flags=GX2R_RESOURCE_BIND_VERTEX_BUFFER|
            GX2R_RESOURCE_USAGE_CPU_READ|GX2R_RESOURCE_USAGE_CPU_WRITE|
            GX2R_RESOURCE_USAGE_GPU_READ;
        positionBuffer.elemSize=4*sizeof(float);
        positionBuffer.elemCount=CUBE_VERTICES;
        bool positionCreated=GX2RCreateBuffer(&positionBuffer);
        if (networkReady)
            g_network_ok &= sendDiagnostic(positionCreated?"INFO":"ERROR","position_buffer",
                positionCreated?"Position vertex buffer created":"Position vertex buffer creation failed");
        bool colourCreated=false;
        if (positionCreated) {
            colourBuffer.flags=GX2R_RESOURCE_BIND_VERTEX_BUFFER|
                GX2R_RESOURCE_USAGE_CPU_READ|GX2R_RESOURCE_USAGE_CPU_WRITE|
                GX2R_RESOURCE_USAGE_GPU_READ;
            colourBuffer.elemSize=4*sizeof(float);
            colourBuffer.elemCount=CUBE_VERTICES;
            colourCreated=GX2RCreateBuffer(&colourBuffer);
        }
        if (networkReady)
            g_network_ok &= sendDiagnostic(colourCreated?"INFO":"ERROR","colour_buffer",
                colourCreated?"Colour vertex buffer created":"Colour vertex buffer creation failed");
        buffersReady=positionCreated && colourCreated;
    }

    bool graphicsReady=shaderReady && buffersReady;
    if (networkReady)
        g_network_ok &= sendDiagnostic(graphicsReady?"INFO":"ERROR","graphics_setup",
            graphicsReady?"Shader and both vertex buffers are ready":"Graphics setup stopped before cube drawing");

    if (graphicsReady) {
        float positions[CUBE_VERTICES*4], colours[CUBE_VERTICES*4];
        float angle=0.0f;
        bool firstFrame=true;
        while (WHBProcIsRunning()) {
            buildCube(angle,positions,colours); angle+=0.018f;
            void *p=GX2RLockBufferEx(&positionBuffer,0);
            void *c=GX2RLockBufferEx(&colourBuffer,0);
            if (!p || !c) {
                OSReport("[CUBE-DIAG] GX2RLockBufferEx failed position=%p colour=%p\n",p,c);
                if (networkReady && firstFrame)
                    sendDiagnostic("ERROR","buffer_lock","GX2RLockBufferEx returned a null pointer");
                graphicsReady=false;
                break;
            }
            memcpy(p,positions,sizeof(positions));
            memcpy(c,colours,sizeof(colours));
            GX2RUnlockBufferEx(&positionBuffer,0);
            GX2RUnlockBufferEx(&colourBuffer,0);
            if (firstFrame) {
                OSReport("[CUBE-DIAG] first frame buffers populated; entering GX2 draw calls\n");
                if (networkReady)
                    g_network_ok &= sendDiagnostic("INFO","first_frame","Vertex buffers populated; issuing TV and GamePad draw calls");
                firstFrame=false;
            }
            WHBGfxBeginRender();
            WHBGfxBeginRenderTV();
            WHBGfxClearColor(0.025f,0.035f,0.075f,1.0f);
            GX2SetFetchShader(&shader.fetchShader);
            GX2SetVertexShader(shader.vertexShader);
            GX2SetPixelShader(shader.pixelShader);
            GX2RSetAttributeBuffer(&positionBuffer,0,positionBuffer.elemSize,0);
            GX2RSetAttributeBuffer(&colourBuffer,1,colourBuffer.elemSize,0);
            GX2DrawEx(GX2_PRIMITIVE_MODE_TRIANGLES,CUBE_VERTICES,0,1);
            WHBGfxFinishRenderTV();
            WHBGfxBeginRenderDRC();
            WHBGfxClearColor(0.035f,0.025f,0.065f,1.0f);
            GX2SetFetchShader(&shader.fetchShader);
            GX2SetVertexShader(shader.vertexShader);
            GX2SetPixelShader(shader.pixelShader);
            GX2RSetAttributeBuffer(&positionBuffer,0,positionBuffer.elemSize,0);
            GX2RSetAttributeBuffer(&colourBuffer,1,colourBuffer.elemSize,0);
            GX2DrawEx(GX2_PRIMITIVE_MODE_TRIANGLES,CUBE_VERTICES,0,1);
            WHBGfxFinishRenderDRC();
            WHBGfxFinishRender();
        }
    }

    bool overall=networkReady && g_network_ok && graphicsReady;
    OSReport("[CUBE-DIAG] final result network=%s shader=%s buffers=%s graphics=%s\n",
        networkReady?"OK":"FAILED",shaderReady?"OK":"FAILED",
        buffersReady?"OK":"FAILED",graphicsReady?"OK":"FAILED");
    if (networkReady)
        sendDiagnostic(overall?"INFO":"ERROR","summary",
            overall?"Network acknowledged and GX2 cube rendered":"Diagnostic finished; inspect stage messages for first graphics or network failure");

    while (WHBProcIsRunning()) {
        WHBGfxBeginRender();
        WHBGfxBeginRenderTV();
        if (overall) WHBGfxClearColor(0.02f,0.35f,0.08f,1.0f);
        else if (networkReady && shaderReady && buffersReady)
            WHBGfxClearColor(0.35f,0.22f,0.02f,1.0f);
        else WHBGfxClearColor(0.45f,0.04f,0.02f,1.0f);
        WHBGfxFinishRenderTV();
        WHBGfxBeginRenderDRC();
        if (overall) WHBGfxClearColor(0.02f,0.35f,0.08f,1.0f);
        else if (networkReady && shaderReady && buffersReady)
            WHBGfxClearColor(0.35f,0.22f,0.02f,1.0f);
        else WHBGfxClearColor(0.45f,0.04f,0.02f,1.0f);
        WHBGfxFinishRenderDRC();
        WHBGfxFinishRender();
    }

    if (positionBuffer.buffer) GX2RDestroyBufferEx(&positionBuffer,0);
    if (colourBuffer.buffer) GX2RDestroyBufferEx(&colourBuffer,0);
    if (g_socket>=0) close(g_socket);
    WHBGfxShutdown();
    WHBProcShutdown();
    return overall?0:1;
}
