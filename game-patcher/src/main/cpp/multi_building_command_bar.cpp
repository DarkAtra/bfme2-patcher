#include <windows.h>
#include <cstdint>

#include "game_memory.h"
#include "multi_building.h"
#include "multi_building_command_bar.h"
#include "patch_set.h"

// Multi-building command bar
//
// Problem: with several buildings of one kind selected (multi_building_select.cpp) the command bar shows the multi-select bar, which
// keeps only buttons marked OK_FOR_MULTI_SELECT; no unit, revive or upgrade button of a building has that option, so the bar is empty.
// Fix: such a selection shows the bar of its first building that is not under construction, as if that building were selected alone;
// what its buttons send reaches the whole selection (multi_building_select.cpp). Marking the buildings' buttons OK_FOR_MULTI_SELECT in
// the INI does the same without this patch, through the multi-select bar.
//
// ControlBar::evaluateContextUI (0x0071EBDA) takes the single-object bar for a selection of more than one only when InGameUI names a
// solo nexus (a horde); otherwise it takes the multi-select context (7). The lookup of that nexus's drawable (0x0071ECF2) goes through a
// cave that, when there is none, asks sameBuildingsDrawable for the drawable to show: when every selected object is a building of one
// kind (multi_building.h), the oldest selected one that is not under construction (InGameUI adds a drawable at the front, 0x006A41CF, so
// the oldest one is the logic's first). Only the client's display changes.

using namespace patching;
using namespace multi_building;

namespace {

    constexpr uintptr_t NEXUS_LOOKUP = 0x0071ECC4;
    constexpr uintptr_t NEXUS_HOOK = 0x0071ECF2;
    constexpr uintptr_t NEXUS_RESULT = 0x0071ECFC;
    constexpr uintptr_t CONTEXT_CHOICE = 0x0071ED96;
    // InGameUI::selectDrawable: insert at the front of the selected drawables (+ 0x20)
    constexpr uintptr_t SELECT_DRAWABLE_INSERT = 0x006A41C8;
    // thiscall(list, value *), ret 4: insert before the first node
    constexpr uintptr_t FRONT_INSERT = 0x006A251E;

    // the drawable whose bar a selection of buildings of one kind shows, or null for any other selection
    void *__stdcall sameBuildingsDrawable() {
        const uint8_t *head = selectedDrawables();
        const void *kind = nullptr;
        void *oldest = nullptr;
        void *shown = nullptr;
        for (const uint8_t *node = nextNode(head); node != head; node = nextNode(node)) {
            void *drawable = nodeValue(node);
            const void *object = objectOf(drawable);
            if (kind == nullptr) {
                kind = object;
            }
            if (!isGroupBuilding(object) || !sameKind(object, kind)) {
                return nullptr;
            }
            oldest = drawable;
            if (!underConstruction(object)) {
                shown = drawable;
            }
        }
        return shown != nullptr ? shown : oldest;
    }
}

bool applyMultiBuildingCommandBar() {

    BYTE *caveMemory = allocateCave();
    if (caveMemory == nullptr) {
        return false;
    }

    // mov ecx, [TheGameClient] / push eax / call [esi + 0x40]: the nexus's drawable, else sameBuildingsDrawable()
    Cave cave(caveMemory);
    const uintptr_t lookup = cave.here();
    const BYTE displaced[10] = {0x8B, 0x0D, 0x88, 0x43, 0xDE, 0x00, 0x50, 0xFF, 0x56, 0x40};
    cave.emit(displaced);
    const BYTE found[2] = {0x85, 0xC0}; // test eax, eax
    cave.emit(found);
    cave.jcc(JNE, NEXUS_RESULT);
    cave.call(reinterpret_cast<uintptr_t>(&sameBuildingsDrawable));
    cave.jmp(NEXUS_RESULT);

    static PatchSet set;
    set.reset();

    expectBuildingCalls(set);
    expectSelectionWalk(set);

    // mov ecx, [TheInGameUI] / mov eax, [ecx] / xor bl, bl / call [eax + 0x118]: the count / cmp eax, 1 / jle the single one /
    // mov eax, [TheGameClient] / mov ecx, [TheInGameUI] / mov esi, [eax] / mov eax, [ecx] / call [eax + 0x130]: the nexus's id
    const BYTE nexusLookup[46] = {
        0x8B, 0x0D, 0x30, 0x48, 0xDE, 0x00, 0x8B, 0x01, 0x32, 0xDB, 0xFF, 0x90, 0x18, 0x01, 0x00, 0x00, 0x83, 0xF8, 0x01, 0x0F,
        0x8E, 0xAD, 0x00, 0x00, 0x00, 0xA1, 0x88, 0x43, 0xDE, 0x00, 0x8B, 0x0D, 0x30, 0x48, 0xDE, 0x00, 0x8B, 0x30, 0x8B, 0x01,
        0xFF, 0x90, 0x30, 0x01, 0x00, 0x00
    };
    set.expectBytes(NEXUS_LOOKUP, nexusLookup);
    set.hook(NEXUS_HOOK, displaced, lookup);
    // xor edi, edi / cmp eax, edi / sete bl: multi-select without a drawable / jmp the choice
    const BYTE nexusResult[12] = {0x33, 0xFF, 0x3B, 0xC7, 0x0F, 0x94, 0xC3, 0xE9, 0x8E, 0x00, 0x00, 0x00};
    set.expect(NEXUS_RESULT, nexusResult);
    // test bl, bl / mov [ebp - 0x14], eax: the drawable to show / je the single-object contexts
    const BYTE contextChoice[7] = {0x84, 0xDB, 0x89, 0x45, 0xEC, 0x74, 0x08};
    set.expect(CONTEXT_CHOICE, contextChoice);
    // lea eax, [ebp + 8] / push eax / lea ecx, [esi + 0x20] / call insert at the front
    const BYTE selectDrawableInsert[12] = {0x8D, 0x45, 0x08, 0x50, 0x8D, 0x4E, 0x20, 0xE8, 0x4A, 0xE3, 0xFF, 0xFF};
    set.expect(SELECT_DRAWABLE_INSERT, selectDrawableInsert);
    // mov edx, [ecx]: the head / mov edx, [edx]: its first node, the insert position
    const BYTE frontInsert[13] = {0x55, 0x8B, 0xEC, 0xFF, 0x75, 0x08, 0x8B, 0x11, 0x8B, 0x12, 0x51, 0x8B, 0xC4};
    set.expect(FRONT_INSERT, frontInsert);

    if (!commit(set, cave)) {
        VirtualFree(caveMemory, 0, MEM_RELEASE);
        return false;
    }

    return true;
}
