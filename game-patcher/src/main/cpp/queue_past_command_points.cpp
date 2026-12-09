#include <windows.h>
#include <cstdint>

#include "queue_past_command_points.h"
#include "patch_set.h"

// Queue past the command point limit
//
// Problem: at the command point limit a player cannot queue units or hero revives; the button is greyed out and a click is
// refused, so the player has to wait for a unit to die and click again.
// Fix: human players may queue at the limit. The unit is paid for and queued as usual and starts building once there are command
// points for it. AI players keep the stock refusal.
//
// Every production goes through BuildAssistant::isPossibleToMakeUnit (0x00793ECB): the control bar (0x00942EA9, 0x00942F3F,
// 0x00940A3B, 0x00940B84), ProductionUpdate::queueCreateUnit (0x008A1205), and the AI's production check (0x009EDC25). Its
// last verdict asks hasEnoughCommandPoints (0x006A7F79) and answers 7 when the player is at the limit; units and
// revives share that site. The hook lets the check pass for a human player (Player + 0x5C, 0 human, 1 computer), so their units
// and revives are queued past the limit, while the skirmish AI, whose production choices weigh command points but rely on this
// refusal to stop at the limit, is unchanged. Holding a queued unit back is stock: ProductionUpdate::update (0x008A1E27) does
// not advance a queue head the player cannot afford in command points and plays the EVA cue to its owner, and 0x008A0669
// delays a revive's completion the same way. Command points are booked when a unit is created (0x006A7FDA), not when it is
// queued. Derived from pySAGE's queue-ignore-cp (https://github.com/ClementJ18/pySAGE), which does this only for buttons a
// DoCommandUpgrade presses and marks with a new INI field.

using namespace patching;

namespace {

    // mov ecx, edi / call Object::getControllingPlayer / mov ecx, [edi + 4] / mov esi, eax: esi is the player from here on
    constexpr uintptr_t PLAYER_LOAD = 0x00793F80;
    constexpr uintptr_t COMMAND_POINT_CHECK = 0x00794023;
    constexpr uintptr_t VERDICT = 0x0079402B;
    constexpr uintptr_t ACCEPT = 0x00794033;
    // pop eax: the function's exit with the code pushed before it
    constexpr uintptr_t REFUSE = 0x0079409E;

    constexpr BYTE PLAYER_TYPE = 0x5C;
    constexpr BYTE PLAYER_HUMAN = 0;
    constexpr BYTE NOT_ENOUGH_COMMAND_POINTS = 7;
}

bool applyQueuePastCommandPoints() {

    BYTE *caveMemory = allocateCave();
    if (caveMemory == nullptr) {
        return false;
    }

    // al is hasEnoughCommandPoints' answer, esi the controlling player.
    Cave cave(caveMemory);
    const BYTE testResult[2] = {0x84, 0xC0}; // test al, al
    cave.emit(testResult);
    cave.jcc(JNE, ACCEPT);
    const BYTE humanPlayer[4] = {0x83, 0x7E, PLAYER_TYPE, PLAYER_HUMAN}; // cmp dword [esi + 0x5C], 0
    cave.emit(humanPlayer);
    cave.jcc(JE, ACCEPT);
    const BYTE refusal[2] = {0x6A, NOT_ENOUGH_COMMAND_POINTS}; // push 7
    cave.emit(refusal);
    cave.jmp(REFUSE);

    static PatchSet set;
    set.reset();

    const BYTE playerLoad[12] = {0x8B, 0xCF, 0xE8, 0xF1, 0x76, 0xEF, 0xFF, 0x8B, 0x4F, 0x04, 0x8B, 0xF0};
    set.expect(PLAYER_LOAD, playerLoad);

    // lea ecx, [esi + 0x60] / call hasEnoughCommandPoints
    const BYTE commandPointCheck[8] = {0x8D, 0x4E, 0x60, 0xE8, 0x4E, 0x3F, 0xF1, 0xFF};
    set.expect(COMMAND_POINT_CHECK, commandPointCheck);

    // test al, al / jne ACCEPT / push 7 / jmp REFUSE
    const BYTE verdict[8] = {0x84, 0xC0, 0x75, 0x04, 0x6A, 0x07, 0xEB, 0x6B};
    set.hook(VERDICT, verdict, reinterpret_cast<uintptr_t>(caveMemory));

    // mov eax, [ebp + 0xC] / xor edi, edi
    const BYTE accept[5] = {0x8B, 0x45, 0x0C, 0x33, 0xFF};
    set.expect(ACCEPT, accept);

    // pop eax / pop ebx / pop edi / pop esi / leave / ret 0xC
    const BYTE refuse[8] = {0x58, 0x5B, 0x5F, 0x5E, 0xC9, 0xC2, 0x0C, 0x00};
    set.expect(REFUSE, refuse);

    if (!commit(set, cave)) {
        VirtualFree(caveMemory, 0, MEM_RELEASE);
        return false;
    }

    return true;
}
