#include <windows.h>
#include <cstdint>

#include "instrumentation/lobby_refresh_test.h"
#include "patch_set.h"

// Lobby refresh test (debug mode, with -lobbyrefresh on the game's command line)
//
// A test aid for lobby_dropdowns_stay_open.cpp: once a second it marks the game setup screen's seats dirty (+0x2BF), as another
// player's seat change does in a LAN or online lobby, so the screen's update (0x00846A2C, every frame while a setup screen is up)
// rebuilds all eight rows. In a skirmish lobby on one machine an open dropdown then meets what a networked lobby does to it.

using namespace patching;

namespace {

    constexpr uintptr_t SETUP_UPDATE = 0x00846A2C;
    constexpr uintptr_t SETUP_UPDATE_RESUME = 0x00846A31;
    constexpr uintptr_t SEATS_DIRTY = 0x2BF;

    DWORD lastMarked = 0;

    void __stdcall markSeatsDirty(uint8_t *screen) {
        const DWORD now = GetTickCount();
        if (now - lastMarked >= 1000) {
            lastMarked = now;
            screen[SEATS_DIRTY] = 1;
        }
    }
}

bool instrumentation::applyLobbyRefreshTest() {
    BYTE *caveMemory = allocateCave();
    if (caveMemory == nullptr) {
        return false;
    }
    Cave cave(caveMemory);

    static PatchSet set;
    set.reset();

    // ecx: the setup screen (fastcall); edx is kept as well
    const uintptr_t entry = cave.here();
    cave.emit8(0x51); // push ecx
    cave.emit8(0x52); // push edx
    cave.emit8(0x51); // push ecx: the screen
    cave.call(reinterpret_cast<uintptr_t>(&markSeatsDirty));
    cave.emit8(0x5A); // pop edx
    cave.emit8(0x59); // pop ecx
    // push ebp / mov ebp, esp / push ecx / push ecx
    const BYTE prologue[5] = {0x55, 0x8B, 0xEC, 0x51, 0x51};
    cave.emit(prologue);
    cave.jmp(SETUP_UPDATE_RESUME);

    set.hook(SETUP_UPDATE, prologue, entry);
    // push ebx / push esi / mov esi, ecx: the screen
    const BYTE screenInEsi[4] = {0x53, 0x56, 0x8B, 0xF1};
    set.expect(SETUP_UPDATE_RESUME, screenInEsi);
    // cmp byte [esi + 0x2BF], bl / je / cmp [ebp - 1], bl / je / mov ecx, esi / mov [esi + 0x2BF], bl / call 0x00844F8A: every row
    const BYTE seatsDirty[26] = {
        0x38, 0x9E, 0xBF, 0x02, 0x00, 0x00, 0x74, 0x16, 0x38, 0x5D, 0xFF, 0x74, 0x11, 0x8B, 0xCE, 0x88, 0x9E, 0xBF, 0x02, 0x00,
        0x00, 0xE8, 0xCC, 0xE4, 0xFF, 0xFF
    };
    set.expectBytes(0x00846AA4, seatsDirty);

    if (!commit(set, cave)) {
        VirtualFree(caveMemory, 0, MEM_RELEASE);
        return false;
    }
    return true;
}
