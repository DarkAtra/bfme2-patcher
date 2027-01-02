#include <windows.h>
#include <cmath>
#include <cstdint>

#include "game_memory.h"
#include "patch_set.h"
#include "steady_shadows.h"

// Steady shadows
//
// Problem: the edges of shadows crawl and flicker while the camera moves, most visibly the toothed ones on large buildings.
// Fix: the shadow map only moves by whole texels and only changes its size in steps.
//
// W3DShadowMapManager::UpdateShadowCamera (0x0047C276) fits the one shadow map to what the camera sees, every frame: the map's axes
// depend on the light alone, its centre and its size on the view. So the map's texels lie somewhere else on the world in every picture
// of a moving camera, and with them the steps at every shadow's edge.
//
// The hook is the call that sets the fitted size on the shadow camera (0x0047D18F), right before its transform is set from the
// caller's stack. The size is rounded up to one of 16 steps per doubling and kept until the view needs more or two steps less, so
// that it does not go back and forth between two steps, and the centre is moved to a whole number of texels from the world's origin.
// The map still covers all of the view; its texels are at most 9 % larger. Only the picture changes, nothing the simulation reads.

using namespace patching;

namespace {

    constexpr uintptr_t SET_VIEW_PLANE_CALL = 0x0047D18F;
    constexpr uintptr_t SET_VIEW_PLANE = 0x00533AE0;
    constexpr uintptr_t SHADOW_MAP_SIZE = 0x00D9952C;

    constexpr double STEPS_PER_DOUBLING = 16.0;

    // half the map's width and height in world units
    double keptExtents[2];

    double steadyExtent(const double needed, double &kept) {
        if (needed > kept || needed <= kept * std::exp2(-2.0 / STEPS_PER_DOUBLING)) {
            kept = std::exp2(std::ceil(std::log2(needed) * STEPS_PER_DOUBLING) / STEPS_PER_DOUBLING);
        }
        return kept;
    }

    // `transform` is a Matrix3D: three rows of the x, y and z axis' component and the position's
    void steady(float *low, float *high, float *transform, const uint32_t texels) {
        for (int axis = 0; axis < 2; axis++) {
            const double fitted = (static_cast<double>(high[axis]) - low[axis]) / 2.0;
            if (texels < 4 || !std::isfinite(fitted) || fitted <= 0.0) {
                continue;
            }
            // the centre moves by up to a texel
            const double extent = steadyExtent(fitted * texels / (texels - 2.0), keptExtents[axis]);
            const double texel = 2.0 * extent / texels;
            double position = 0.0;
            for (int row = 0; row < 3; row++) {
                position += static_cast<double>(transform[row * 4 + 3]) * transform[row * 4 + axis];
            }
            const double move = std::floor(position / texel) * texel - position;
            for (int row = 0; row < 3; row++) {
                transform[row * 4 + 3] = static_cast<float>(transform[row * 4 + 3] + move * transform[row * 4 + axis]);
            }
            low[axis] = static_cast<float>(-extent);
            high[axis] = static_cast<float>(extent);
        }
    }

    void __fastcall setShadowViewPlane(void *camera, void *, float *low, float *high) {
        // the caller's locals: low at [ebp - 0x8C], high at [ebp - 0x84], the transform at [ebp - 0x7C]
        steady(low, high, high + 2, read<uint32_t>(SHADOW_MAP_SIZE));
        reinterpret_cast<void (__thiscall *)(void *, float *, float *)>(SET_VIEW_PLANE)(camera, low, high);
    }
}

bool applySteadyShadows() {

    static PatchSet set;
    set.reset();

    // mov ecx, [edi] (the shadow camera) / lea eax, [ebp - 0x84] / push eax / lea eax, [ebp - 0x8C] / push eax
    const BYTE arguments[16] = {0x8B, 0x0F, 0x8D, 0x85, 0x7C, 0xFF, 0xFF, 0xFF, 0x50, 0x8D, 0x85, 0x74, 0xFF, 0xFF, 0xFF, 0x50};
    set.expect(SET_VIEW_PLANE_CALL - 16, arguments);
    const BYTE setViewPlaneCall[5] = {0xE8, 0x4C, 0x69, 0x0B, 0x00};
    set.redirectCall(SET_VIEW_PLANE_CALL, setViewPlaneCall, reinterpret_cast<uintptr_t>(&setShadowViewPlane));
    // mov ecx, [edi] / mov eax, [ecx] / lea edx, [ebp - 0x7C] / push edx / call [eax + 0x54] (Set_Transform)
    const BYTE setTransform[11] = {0x8B, 0x0F, 0x8B, 0x01, 0x8D, 0x55, 0x84, 0x52, 0xFF, 0x50, 0x54};
    set.expect(SET_VIEW_PLANE_CALL + 5, setTransform);

    return commit(set, Cave(nullptr));
}
