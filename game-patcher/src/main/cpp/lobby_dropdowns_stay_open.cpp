#include <windows.h>
#include <cstdint>

#include "lobby_dropdowns_stay_open.h"
#include "patch_set.h"

// Lobby dropdowns stay open
//
// Problem: in a LAN or online lobby an open dropdown (a seat's player, faction, team, handicap or hero box) closes whenever any player changes
// anything. A change marks the game setup screen's seats dirty (+0x2BF); the screen's update (0x00846A2C) then rebuilds all eight rows
// (0x00844F8A), and every fill reselects its row through GadgetComboBoxSetSelectedPos(box, row, dontHide) (0x0072437D, message 0x402D)
// with dontHide 0. The list box answers a selection with GLM_SELECTED (0x4014), and the combo box closes its drop-down (0x00724411)
// unless dontHide was 1 while the drop-down was open.
// Fix: the setup screen's own reselections pass dontHide 1, as other screens' already do (e.g. 0x0084A0AA). With the drop-down closed
// the flag changes nothing. A player's own pick closes the drop-down before the screen hears of it (0x00724A41), as before.

using namespace patching;

namespace {

    // cdecl (window, row, dontHide), dontHide read as a byte
    constexpr uintptr_t COMBO_BOX_SET_SELECTED_POS = 0x0072437D;

    void __cdecl setSelectedPosKeepingOpen(void *comboBox, const int row, int) {
        reinterpret_cast<void (__cdecl *)(void *, int, int)>(COMBO_BOX_SET_SELECTED_POS)(comboBox, row, 1);
    }
}

bool applyLobbyDropdownsStayOpen() {

    static PatchSet set;
    set.reset();

    const auto keepingOpen = reinterpret_cast<uintptr_t>(&setSelectedPosKeepingOpen);

    // cmp dword [esp + 4], 0 / je / movzx edx, byte [esp + 0xC] / mov ecx, [TheWindowManager] / mov eax, [ecx] / push edx /
    // push dword [esp + 0xC] / push 0x402D / push dword [esp + 0x10] / call [eax + 0xE8] / ret
    const BYTE setSelectedPos[41] = {
        0x83, 0x7C, 0x24, 0x04, 0x00, 0x74, 0x21, 0x0F, 0xB6, 0x54, 0x24, 0x0C, 0x8B, 0x0D, 0x5C, 0x49, 0xDE, 0x00, 0x8B, 0x01,
        0x52, 0xFF, 0x74, 0x24, 0x0C, 0x68, 0x2D, 0x40, 0x00, 0x00, 0xFF, 0x74, 0x24, 0x10, 0xFF, 0x90, 0xE8, 0x00, 0x00, 0x00,
        0xC3
    };
    set.expectBytes(COMBO_BOX_SET_SELECTED_POS, setSelectedPos);

    // the team box (0x008413D0): push 0 / push 0 / push [esi]
    const BYTE teamFirstPushes[6] = {0x6A, 0x00, 0x6A, 0x00, 0xFF, 0x36};
    set.expect(0x008414AC, teamFirstPushes);
    const BYTE teamFirstCall[5] = {0xE8, 0xC6, 0x2E, 0xEE, 0xFF};
    set.redirectCall(0x008414B2, teamFirstCall, keepingOpen);
    // push 0 / push [ebp + 0xC] / push [esi]
    const BYTE teamPushes[7] = {0x6A, 0x00, 0xFF, 0x75, 0x0C, 0xFF, 0x36};
    set.expect(0x008415B0, teamPushes);
    const BYTE teamCall[5] = {0xE8, 0xC1, 0x2D, 0xEE, 0xFF};
    set.redirectCall(0x008415B7, teamCall, keepingOpen);
    // push 0 / push eax / push [esi]
    const BYTE teamLockedPushes[5] = {0x6A, 0x00, 0x50, 0xFF, 0x36};
    set.expect(0x008415E5, teamLockedPushes);
    const BYTE teamLockedCall[5] = {0xE8, 0x8E, 0x2D, 0xEE, 0xFF};
    set.redirectCall(0x008415EA, teamLockedCall, keepingOpen);

    // the player box (0x0084160F): push ebx / push ebx / push [esi]
    const BYTE playerPushes[4] = {0x53, 0x53, 0xFF, 0x36};
    set.expect(0x00841A5B, playerPushes);
    const BYTE playerCall[5] = {0xE8, 0x19, 0x29, 0xEE, 0xFF};
    set.redirectCall(0x00841A5F, playerCall, keepingOpen);

    // the hero box (0x00842C93): push 0 / push eax / push ebx
    const BYTE heroFirstPushes[4] = {0x6A, 0x00, 0x50, 0x53};
    set.expect(0x00842D35, heroFirstPushes);
    const BYTE heroFirstCall[5] = {0xE8, 0x3F, 0x16, 0xEE, 0xFF};
    set.redirectCall(0x00842D39, heroFirstCall, keepingOpen);
    // push 0 / push [ebp - 0x18] / push ebx
    const BYTE heroPushes[6] = {0x6A, 0x00, 0xFF, 0x75, 0xE8, 0x53};
    set.expect(0x00842F6F, heroPushes);
    const BYTE heroCall[5] = {0xE8, 0x03, 0x14, 0xEE, 0xFF};
    set.redirectCall(0x00842F75, heroCall, keepingOpen);

    // the faction box (0x00844BD4): push 0 / push 0 / push edi
    const BYTE factionClosedPushes[5] = {0x6A, 0x00, 0x6A, 0x00, 0x57};
    set.expect(0x00844CEC, factionClosedPushes);
    const BYTE factionClosedCall[5] = {0xE8, 0x87, 0xF6, 0xED, 0xFF};
    set.redirectCall(0x00844CF1, factionClosedCall, keepingOpen);
    // push esi / push [ebp - 0x28] / push edi
    const BYTE factionPushes[5] = {0x56, 0xFF, 0x75, 0xD8, 0x57};
    set.expect(0x00844F28, factionPushes);
    const BYTE factionCall[5] = {0xE8, 0x4B, 0xF4, 0xED, 0xFF};
    set.redirectCall(0x00844F2D, factionCall, keepingOpen);
    // the faction box's sync (0x00843D43): push 0 / push [ebp - 0x18] / push [ebp - 0x1C]
    const BYTE factionSyncPushes[8] = {0x6A, 0x00, 0xFF, 0x75, 0xE8, 0xFF, 0x75, 0xE4};
    set.expect(0x00843F62, factionSyncPushes);
    const BYTE factionSyncCall[5] = {0xE8, 0x0E, 0x04, 0xEE, 0xFF};
    set.redirectCall(0x00843F6A, factionSyncCall, keepingOpen);

    // the handicap box (0x00840B9D): push 0 / push 0 / push [esi]
    const BYTE handicapPushes[6] = {0x6A, 0x00, 0x6A, 0x00, 0xFF, 0x36};
    set.expect(0x00840C2A, handicapPushes);
    const BYTE handicapCall[5] = {0xE8, 0x48, 0x37, 0xEE, 0xFF};
    set.redirectCall(0x00840C30, handicapCall, keepingOpen);
    // the player box's row for a seat state (0x00840C59): push 0 / push ebx / push edi
    const BYTE playerStatePushes[4] = {0x6A, 0x00, 0x53, 0x57};
    set.expect(0x00840CC5, playerStatePushes);
    const BYTE playerStateCall[5] = {0xE8, 0xAF, 0x36, 0xEE, 0xFF};
    set.redirectCall(0x00840CC9, playerStateCall, keepingOpen);

    // the per-seat control update (0x00842A85): push 0 / push 0 / push ebx, the hero box
    const BYTE controlPushes[5] = {0x6A, 0x00, 0x6A, 0x00, 0x53};
    set.expect(0x00842B8E, controlPushes);
    const BYTE controlCall[5] = {0xE8, 0xE5, 0x17, 0xEE, 0xFF};
    set.redirectCall(0x00842B93, controlCall, keepingOpen);

    return commit(set, Cave(nullptr));
}
