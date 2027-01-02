#include <windows.h>
#include <d3d9.h>
#include <cstdint>
#include <cstring>

#include "anti_aliasing.h"
#include "game_memory.h"
#include "patch_set.h"
#include "smaa/AreaTex.h"
#include "smaa/SearchTex.h"
#include "smaa/shaders.h"

// Anti-aliasing
//
// The edges of the finished 3D view are smoothed with SMAA 1x (https://github.com/iryoku/smaa, shaders/smaa), unless the game is
// started with -noantialiasing. The control bar and the menus are drawn afterwards and stay sharp; the health bars and group numbers
// above units are part of the view (W3DView::draw 0x004876C6) and are smoothed with it.
//
// W3DDisplay's frame function (0x00449CF8) draws the views inside the render scope "RenderViews" and ends the scope at 0x0044A008,
// before the static images and the scope "RenderUI". The hook there copies the back buffer into a texture and runs the three
// passes: edges, blending weights, and the blend back into the back buffer, which only writes the pixels at an edge. Multisampling
// would not do: while heat haze is on screen the game draws the scene into a texture of its own (0x004754C3), with the back buffer's
// depth buffer.
//
// The game caches the device's state (DX8Wrapper), so a state block puts it back after the passes, all but the offset of stream 0,
// which a state block leaves at 0 like the game does. Nothing here asks the device for anything while drawing and nothing is drawn
// from user memory: the render thread would have to wait for that (render_recorder.cpp).
//
// What lives in video memory is released before the device is reset (Reset_Device 0x00522000, which always gets to the call at
// 0x005220EA) and made again by the next frame, everything before the device is released (Shutdown, 0x005257B6).

using namespace patching;

namespace {

    constexpr uintptr_t DEVICE = 0x00DD3474;
    // the surface Set_Render_Target bound in place of the back buffer
    constexpr uintptr_t CURRENT_RENDER_TARGET = 0x00DD3478;
    constexpr uintptr_t END_SCOPE = 0x00517740;
    constexpr uintptr_t RELEASE_DYNAMIC_VERTEX_BUFFERS = 0x0053A320;
    constexpr uintptr_t RELEASE_DEVICE = 0x00521140;

    constexpr uintptr_t RENDER_VIEWS_END_CALL = 0x0044A008;
    constexpr uintptr_t DEVICE_RESET_CALL = 0x005220EA;
    constexpr uintptr_t DEVICE_RELEASE_CALL = 0x005257B6;

    constexpr DWORD EVERY_COLOR = D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE | D3DCOLORWRITEENABLE_ALPHA;
    constexpr DWORD NO_ALPHA = EVERY_COLOR & ~D3DCOLORWRITEENABLE_ALPHA;

    template<typename Interface>
    void release(Interface *&object) {
        if (object != nullptr) {
            object->Release();
            object = nullptr;
        }
    }

    struct Target {
        IDirect3DTexture9 *texture;
        IDirect3DSurface9 *surface;

        bool create(IDirect3DDevice9 *device, const UINT width, const UINT height, const D3DFORMAT format) {
            return SUCCEEDED(device->CreateTexture(width, height, 1, D3DUSAGE_RENDERTARGET, format, D3DPOOL_DEFAULT, &texture, nullptr))
                && SUCCEEDED(texture->GetSurfaceLevel(0, &surface));
        }

        void destroy() {
            release(surface);
            release(texture);
        }
    };

    struct Pass {
        IDirect3DVertexShader9 *vertexShader;
        IDirect3DPixelShader9 *pixelShader;

        bool create(IDirect3DDevice9 *device, const unsigned char *vertexCode, const unsigned char *pixelCode) {
            return SUCCEEDED(device->CreateVertexShader(reinterpret_cast<const DWORD *>(vertexCode), &vertexShader))
                && SUCCEEDED(device->CreatePixelShader(reinterpret_cast<const DWORD *>(pixelCode), &pixelShader));
        }

        void destroy() {
            release(vertexShader);
            release(pixelShader);
        }
    };

    enum class State {
        NONE, READY, FAILED
    };

    // outlives a device reset
    State programState = State::NONE;
    Pass edgesPass;
    Pass weightsPass;
    Pass blendPass;
    IDirect3DTexture9 *areaTexture;
    IDirect3DTexture9 *searchTexture;
    IDirect3DVertexBuffer9 *triangle;
    IDirect3DVertexDeclaration9 *declaration;

    // in video memory
    State targetState = State::NONE;
    IDirect3DSurface9 *backBuffer;
    IDirect3DStateBlock9 *gameState;
    Target picture;
    Target edges;
    Target weights;
    float metrics[4];

    void releaseTargets() {
        release(gameState);
        picture.destroy();
        edges.destroy();
        weights.destroy();
        release(backBuffer);
        targetState = State::NONE;
    }

    void releasePrograms() {
        edgesPass.destroy();
        weightsPass.destroy();
        blendPass.destroy();
        release(areaTexture);
        release(searchTexture);
        release(triangle);
        release(declaration);
        programState = State::NONE;
    }

    IDirect3DTexture9 *createLookup(IDirect3DDevice9 *device, const UINT width, const UINT height, const D3DFORMAT format, const BYTE *bytes,
                                    const size_t pitch) {
        IDirect3DTexture9 *texture = nullptr;
        if (FAILED(device->CreateTexture(width, height, 1, 0, format, D3DPOOL_MANAGED, &texture, nullptr))) {
            return nullptr;
        }
        D3DLOCKED_RECT locked;
        if (FAILED(texture->LockRect(0, &locked, nullptr, 0))) {
            release(texture);
            return nullptr;
        }
        for (UINT row = 0; row < height; row++) {
            memcpy(static_cast<BYTE *>(locked.pBits) + row * locked.Pitch, bytes + row * pitch, pitch);
        }
        texture->UnlockRect(0);
        return texture;
    }

    bool createTriangle(IDirect3DDevice9 *device) {
        // covers the whole picture
        constexpr float CORNERS[3][2] = {{-1.0f, 1.0f}, {3.0f, 1.0f}, {-1.0f, -3.0f}};
        constexpr D3DVERTEXELEMENT9 ELEMENTS[] = {
            {0, 0, D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0},
            D3DDECL_END(),
        };
        if (FAILED(device->CreateVertexDeclaration(ELEMENTS, &declaration))
            || FAILED(device->CreateVertexBuffer(sizeof(CORNERS), D3DUSAGE_WRITEONLY, 0, D3DPOOL_MANAGED, &triangle, nullptr))) {
            return false;
        }
        void *vertices;
        if (FAILED(triangle->Lock(0, 0, &vertices, 0))) {
            return false;
        }
        memcpy(vertices, CORNERS, sizeof(CORNERS));
        return SUCCEEDED(triangle->Unlock());
    }

    bool createPrograms(IDirect3DDevice9 *device) {
        areaTexture = createLookup(device, AREATEX_WIDTH, AREATEX_HEIGHT, D3DFMT_A8L8, areaTexBytes, AREATEX_PITCH);
        searchTexture = createLookup(device, SEARCHTEX_WIDTH, SEARCHTEX_HEIGHT, D3DFMT_L8, searchTexBytes, SEARCHTEX_PITCH);
        return areaTexture != nullptr
            && searchTexture != nullptr
            && edgesPass.create(device, smaa_shaders::edgesVertex, smaa_shaders::edgesPixel)
            && weightsPass.create(device, smaa_shaders::weightsVertex, smaa_shaders::weightsPixel)
            && blendPass.create(device, smaa_shaders::blendVertex, smaa_shaders::blendPixel)
            && createTriangle(device);
    }

    bool createTargets(IDirect3DDevice9 *device) {
        D3DSURFACE_DESC description;
        if (FAILED(device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &backBuffer)) || FAILED(backBuffer->GetDesc(&description))) {
            return false;
        }
        const UINT width = description.Width;
        const UINT height = description.Height;
        metrics[0] = 1.0f / static_cast<float>(width);
        metrics[1] = 1.0f / static_cast<float>(height);
        metrics[2] = static_cast<float>(width);
        metrics[3] = static_cast<float>(height);
        return picture.create(device, width, height, description.Format)
            && edges.create(device, width, height, D3DFMT_A8R8G8B8)
            && weights.create(device, width, height, D3DFMT_A8R8G8B8)
            && SUCCEEDED(device->CreateStateBlock(D3DSBT_ALL, &gameState));
    }

    // A set that could not be made whole is not tried again every frame: the programs not at all, the targets after the next reset.
    bool prepare(IDirect3DDevice9 *device) {
        if (programState == State::NONE) {
            const bool created = createPrograms(device);
            if (!created) {
                releasePrograms();
            }
            programState = created ? State::READY : State::FAILED;
        }
        if (programState == State::READY && targetState == State::NONE) {
            const bool created = createTargets(device);
            if (!created) {
                releaseTargets();
            }
            targetState = created ? State::READY : State::FAILED;
        }
        return programState == State::READY && targetState == State::READY;
    }

    void bindTexture(IDirect3DDevice9 *device, const DWORD sampler, IDirect3DTexture9 *texture, const D3DTEXTUREFILTERTYPE filter, const BOOL srgb) {
        device->SetTexture(sampler, texture);
        device->SetSamplerState(sampler, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
        device->SetSamplerState(sampler, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
        device->SetSamplerState(sampler, D3DSAMP_MINFILTER, filter);
        device->SetSamplerState(sampler, D3DSAMP_MAGFILTER, filter);
        device->SetSamplerState(sampler, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
        device->SetSamplerState(sampler, D3DSAMP_SRGBTEXTURE, srgb);
    }

    void setCommonState(IDirect3DDevice9 *device) {
        constexpr DWORD STATES[][2] = {
            {D3DRS_ZENABLE, D3DZB_FALSE},
            {D3DRS_ZWRITEENABLE, FALSE},
            {D3DRS_STENCILENABLE, FALSE},
            {D3DRS_ALPHATESTENABLE, FALSE},
            {D3DRS_ALPHABLENDENABLE, FALSE},
            {D3DRS_SCISSORTESTENABLE, FALSE},
            {D3DRS_CLIPPLANEENABLE, 0},
            {D3DRS_CULLMODE, D3DCULL_NONE},
            {D3DRS_FILLMODE, D3DFILL_SOLID},
            {D3DRS_FOGENABLE, FALSE},
            {D3DRS_WRAP0, 0},
            {D3DRS_WRAP1, 0},
            {D3DRS_WRAP2, 0},
            {D3DRS_WRAP3, 0},
            {D3DRS_WRAP4, 0},
            {D3DRS_SRGBWRITEENABLE, FALSE},
            {D3DRS_COLORWRITEENABLE, EVERY_COLOR},
        };
        for (const DWORD (&state)[2] : STATES) {
            device->SetRenderState(static_cast<D3DRENDERSTATETYPE>(state[0]), state[1]);
        }
        device->SetVertexDeclaration(declaration);
        device->SetStreamSource(0, triangle, 0, 2 * sizeof(float));
        device->SetStreamSourceFreq(0, 1);
        device->SetVertexShaderConstantF(0, metrics, 1);
        device->SetPixelShaderConstantF(0, metrics, 1);
    }

    void draw(IDirect3DDevice9 *device, const Pass &pass) {
        device->SetVertexShader(pass.vertexShader);
        device->SetPixelShader(pass.pixelShader);
        device->DrawPrimitive(D3DPT_TRIANGLELIST, 0, 1);
    }

    void smoothEdges(IDirect3DDevice9 *device) {
        if (!prepare(device)) {
            return;
        }
        gameState->Capture();
        device->StretchRect(backBuffer, nullptr, picture.surface, nullptr, D3DTEXF_NONE);
        setCommonState(device);

        // binding a target also sets the viewport to all of it
        device->SetRenderTarget(0, edges.surface);
        device->Clear(0, nullptr, D3DCLEAR_TARGET, 0, 1.0f, 0);
        bindTexture(device, 0, picture.texture, D3DTEXF_POINT, FALSE);
        draw(device, edgesPass);

        device->SetRenderTarget(0, weights.surface);
        device->Clear(0, nullptr, D3DCLEAR_TARGET, 0, 1.0f, 0);
        bindTexture(device, 0, edges.texture, D3DTEXF_LINEAR, FALSE);
        bindTexture(device, 1, areaTexture, D3DTEXF_LINEAR, FALSE);
        bindTexture(device, 2, searchTexture, D3DTEXF_POINT, FALSE);
        draw(device, weightsPass);

        device->SetRenderTarget(0, backBuffer);
        // neighbours are mixed in linear light
        bindTexture(device, 0, picture.texture, D3DTEXF_LINEAR, TRUE);
        bindTexture(device, 1, weights.texture, D3DTEXF_POINT, FALSE);
        device->SetRenderState(D3DRS_SRGBWRITEENABLE, TRUE);
        device->SetRenderState(D3DRS_COLORWRITEENABLE, NO_ALPHA);
        draw(device, blendPass);

        gameState->Apply();
    }

    void __fastcall renderViewsEnded(void *scope) {
        reinterpret_cast<void (__thiscall *)(void *)>(END_SCOPE)(scope);
        auto *device = read<IDirect3DDevice9 *>(DEVICE);
        if (device != nullptr && read<void *>(CURRENT_RENDER_TARGET) == nullptr) {
            smoothEdges(device);
        }
    }

    void __cdecl deviceResets() {
        releaseTargets();
        reinterpret_cast<void (__cdecl *)()>(RELEASE_DYNAMIC_VERTEX_BUFFERS)();
    }

    void __cdecl deviceGoes() {
        releaseTargets();
        releasePrograms();
        reinterpret_cast<void (__cdecl *)()>(RELEASE_DEVICE)();
    }
}

bool applyAntiAliasing() {

    static PatchSet set;
    set.reset();

    // lea ecx, [ebp - 0x158] (the scope) / mov [ebp - 4], bl
    const BYTE scopeEnd[9] = {0x8D, 0x8D, 0xA8, 0xFE, 0xFF, 0xFF, 0x88, 0x5D, 0xFC};
    set.expect(RENDER_VIEWS_END_CALL - 9, scopeEnd);
    const BYTE scopeEndCall[5] = {0xE8, 0x33, 0xD7, 0x0C, 0x00};
    set.redirectCall(RENDER_VIEWS_END_CALL, scopeEndCall, reinterpret_cast<uintptr_t>(&renderViewsEnded));

    // mov eax, [ecx] / call [eax]: the device resources' release before it
    const BYTE beforeReset[4] = {0x8B, 0x01, 0xFF, 0x10};
    set.expect(DEVICE_RESET_CALL - 4, beforeReset);
    const BYTE deviceResetCall[5] = {0xE8, 0x31, 0x82, 0x01, 0x00};
    set.redirectCall(DEVICE_RESET_CALL, deviceResetCall, reinterpret_cast<uintptr_t>(&deviceResets));

    // add esp, 8 (Set_Render_Target(null) before it)
    const BYTE beforeRelease[3] = {0x83, 0xC4, 0x08};
    set.expect(DEVICE_RELEASE_CALL - 3, beforeRelease);
    const BYTE deviceReleaseCall[5] = {0xE8, 0x85, 0xB9, 0xFF, 0xFF};
    set.redirectCall(DEVICE_RELEASE_CALL, deviceReleaseCall, reinterpret_cast<uintptr_t>(&deviceGoes));

    return commit(set, Cave(nullptr));
}
