#include <windows.h>
#include <cstdint>

#include "patch_set.h"
#include "resolution_list.h"

// Resolution list
//
// Problem: the options screen offers only 4:3 resolutions, so a widescreen monitor's own resolution is missing (it can only be set by
// editing Resolution in Options.ini, as the updater's default 1920 1080 does, and the box then shows no selection). The screen fills
// its box from W3DDisplay::getDisplayModeCount (0x00445164) and getDisplayModeDescription (0x004451CE), and AptOptions::Save
// (0x0091FC9C) maps the chosen row back to a mode through them by index. Both walk the device's display modes and keep a mode only
// with a depth of at least 24, a width of at least 800 and |width / height - 1.3333| < 0.01 (0x004451A1, 0x0044520F).
// Fix: the jbe that skips a mode failing the aspect test (0x004451BB, 0x00445229) becomes two nops in both, so they keep every
// mode of any aspect that passes the other two tests and still agree on the order. Only the options screen changes.
//
// The test and its addresses are from pySAGE's address notes (https://github.com/ClementJ18/pySAGE, sage_patch/addresses/ui.py).

using namespace patching;

namespace {

    constexpr uintptr_t COUNT_ASPECT_SKIP = 0x004451BB;
    constexpr uintptr_t DESCRIPTION_ASPECT_SKIP = 0x00445229;
}

bool applyResolutionList() {

    static PatchSet set;
    set.reset();

    // fsub dword [0x00BD88BC] (4:3)
    const BYTE aspectTest[6] = {0xD8, 0x25, 0xBC, 0x88, 0xBD, 0x00};
    // fcomip st, st(1) / fstp st(0) / pop ecx: the difference against 1 %
    const BYTE aspectCompare[5] = {0xDF, 0xF1, 0xDD, 0xD8, 0x59};
    const BYTE keepEveryAspect[2] = {0x90, 0x90};

    set.expect(COUNT_ASPECT_SKIP - 0x1A, aspectTest);
    set.expect(COUNT_ASPECT_SKIP - 5, aspectCompare);
    // jbe over inc ebp (the count)
    const BYTE countSkip[2] = {0x76, 0x01};
    set.replace(COUNT_ASPECT_SKIP, countSkip, keepEveryAspect);
    // inc ebp / inc ebx
    const BYTE counted[2] = {0x45, 0x43};
    set.expect(COUNT_ASPECT_SKIP + 2, counted);

    set.expect(DESCRIPTION_ASPECT_SKIP - 0x1A, aspectTest);
    set.expect(DESCRIPTION_ASPECT_SKIP - 5, aspectCompare);
    // jbe over the index match
    const BYTE descriptionSkip[2] = {0x76, 0x0B};
    set.replace(DESCRIPTION_ASPECT_SKIP, descriptionSkip, keepEveryAspect);
    // mov eax, [ebp - 4] / cmp eax, [ebp + 8]: the kept mode's index against the asked one
    const BYTE indexMatch[6] = {0x8B, 0x45, 0xFC, 0x3B, 0x45, 0x08};
    set.expect(DESCRIPTION_ASPECT_SKIP + 2, indexMatch);

    return commit(set, Cave(nullptr));
}
