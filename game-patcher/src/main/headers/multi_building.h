#pragma once

#include <windows.h>
#include <cstdint>

#include "game_memory.h"
#include "patch_set.h"

// The buildings the multi-building selection patches let into a selection together with others of their kind
// (multi_building_select.cpp, multi_building_command_bar.cpp).

namespace multi_building {

    // thiscall(object): Object::isMassSelectable, which refuses every structure
    constexpr uintptr_t IS_MASS_SELECTABLE = 0x006937C0;
    constexpr uintptr_t IS_MASS_SELECTABLE_STRUCTURE_TEST = 0x00693802;
    // thiscall(object): Object::isSelectable
    constexpr uintptr_t IS_SELECTABLE = 0x0068DE58;
    constexpr uintptr_t IS_SELECTABLE_TAIL = 0x0068DE97;
    // thiscall(object, bit), ret 4: whether the bit is set in the object's status bits
    constexpr uintptr_t STATUS_TEST = 0x0044DDEC;
    // thiscall(template, other template), ret 4
    constexpr uintptr_t IS_EQUIVALENT_TO = 0x0073D5C2;

    constexpr uint32_t OBJECT_TEMPLATE = 0x04;
    constexpr uint32_t TEMPLATE_KIND_OF = 0x108;
    constexpr uint32_t UNDER_CONSTRUCTION = 2;

    // KindOf bits (the name table at 0x00DA0E68)
    constexpr int STRUCTURE = 7;
    constexpr int HERO = 90;
    constexpr int CREATE_A_HERO = 190;
    // Fortresses and camps, build plots and expansion pads, walls, wall hubs, wall towers and gates, bridges and rubble.
    // WALK_ON_TOP_OF_WALL is also the one KindOf for which isSelectable asks the local player's pending command; without it the
    // answer is the object's own selectable flag, the same on every machine.
    constexpr int EXCLUDED[] = {
        17, // COMMANDCENTER
        18, // CASTLE_CENTER
        22, // BRIDGE
        38, // REBUILD_HOLE
        60, // WALK_ON_TOP_OF_WALL
        61, // DEFENSIVE_WALL
        104, // BASE_FOUNDATION
        120, // BASE_SITE
        137, // BLOCKING_GATE
        150, // WALL_UPGRADE
        153, // BASE_DEFENSE_FOUNDATION
        156, // WALL_HUB
        177, // VITAL_FOR_BASE_SURVIVAL
        189, // WALL_SEGMENT
        201, // SCALEABLE_WALL
        203, // WALL_GATE
        216 // EXPANSION_PAD
    };

    typedef bool (__fastcall *ObjectTest)(const void *object, void *);
    typedef bool (__fastcall *StatusTest)(const void *object, void *, uint32_t bit);
    typedef bool (__fastcall *EquivalentTest)(const void *thingTemplate, void *, const void *other);

    inline const uint8_t *templateOf(const void *object) {
        return patching::field<const uint8_t *>(object, OBJECT_TEMPLATE);
    }

    inline bool hasKind(const uint8_t *thingTemplate, const int kind) {
        return (thingTemplate[TEMPLATE_KIND_OF + kind / 8] & (1 << (kind % 8))) != 0;
    }

    inline bool isHero(const uint8_t *thingTemplate) {
        return hasKind(thingTemplate, HERO) || hasKind(thingTemplate, CREATE_A_HERO);
    }

    inline bool underConstruction(const void *object) {
        return reinterpret_cast<StatusTest>(STATUS_TEST)(object, nullptr, UNDER_CONSTRUCTION);
    }

    inline bool isGroupBuilding(const void *object) {
        if (object == nullptr) {
            return false;
        }
        const uint8_t *thingTemplate = templateOf(object);
        if (!hasKind(thingTemplate, STRUCTURE)) {
            return false;
        }
        for (const int kind : EXCLUDED) {
            if (hasKind(thingTemplate, kind)) {
                return false;
            }
        }
        return reinterpret_cast<ObjectTest>(IS_SELECTABLE)(object, nullptr);
    }

    inline bool sameKind(const void *object, const void *other) {
        return reinterpret_cast<EquivalentTest>(IS_EQUIVALENT_TO)(templateOf(object), nullptr, templateOf(other));
    }

    // an STLport list: the list holds its head node, a node its next node at + 0 and its value at + 8
    inline const uint8_t *listHead(const void *list) {
        return *static_cast<const uint8_t *const *>(list);
    }

    inline const uint8_t *nextNode(const uint8_t *node) {
        return *reinterpret_cast<const uint8_t *const *>(node);
    }

    inline void *nodeValue(const uint8_t *node) {
        return *reinterpret_cast<void *const *>(node + 8);
    }

    constexpr uintptr_t THE_IN_GAME_UI = 0x00DE4830;
    constexpr uint32_t SELECTED_DRAWABLES_SLOT = 0x124;
    constexpr uint32_t DRAWABLE_OBJECT = 0xFC;
    // InGameUI::selectMatchingAcrossRegion asking for the selected drawables and walking them
    constexpr uintptr_t SELECTION_CALL = 0x006A440B;
    constexpr uintptr_t SELECTION_WALK = 0x006A442F;

    typedef const void *(__fastcall *SelectedDrawables)(void *ui, void *);

    // the head node of InGameUI's selected drawables, the newest first
    inline const uint8_t *selectedDrawables() {
        void *ui = patching::read<void *>(THE_IN_GAME_UI);
        return listHead(patching::slot<SelectedDrawables>(ui, SELECTED_DRAWABLES_SLOT)(ui, nullptr));
    }

    inline const void *objectOf(const void *drawable) {
        return drawable != nullptr ? patching::field<const void *>(drawable, DRAWABLE_OBJECT) : nullptr;
    }

    inline void expectSelectionWalk(patching::PatchSet &set) {
        // mov eax, [ecx] / push ebx / push esi / push edi / mov [ebp - 0x18], ecx / call [eax + 0x124]: the selected drawables
        const BYTE selectionCall[14] = {0x8B, 0x01, 0x53, 0x56, 0x57, 0x89, 0x4D, 0xE8, 0xFF, 0x90, 0x24, 0x01, 0x00, 0x00};
        set.expect(SELECTION_CALL, selectionCall);
        // mov eax, [ebx]: the head / mov edi, [eax]: the first node / cmp edi, eax / ... / mov eax, [edi + 8]: the drawable / ... /
        // mov esi, [eax + 0xFC]: its object
        const BYTE selectionWalk[33] = {
            0x8B, 0x03, 0x8B, 0x38, 0x3B, 0xF8, 0xC6, 0x45, 0xFC, 0x01, 0x0F, 0x84, 0xC9, 0x00, 0x00, 0x00, 0x8B, 0x47, 0x08, 0x85,
            0xC0, 0x0F, 0x84, 0xB4, 0x00, 0x00, 0x00, 0x8B, 0xB0, 0xFC, 0x00, 0x00, 0x00
        };
        set.expectBytes(SELECTION_WALK, selectionWalk);
    }

    // the bytes the helpers above rely on
    inline void expectBuildingCalls(patching::PatchSet &set) {
        // push esi / mov esi, ecx / mov eax, [esi + 0x78] / test eax, eax / je / mov ecx, [TheGameLogic]
        const BYTE isMassSelectable[16] = {0x56, 0x8B, 0xF1, 0x8B, 0x46, 0x78, 0x85, 0xC0, 0x74, 0x2D, 0x8B, 0x0D, 0x2C, 0x41, 0xDE, 0x00};
        set.expect(IS_MASS_SELECTABLE, isMassSelectable);
        // mov eax, [esi + 4]: the template / test byte [eax + 0x108], 0x80: STRUCTURE / jne refuse / xor eax, eax / inc eax
        const BYTE structureTest[15] = {0x8B, 0x46, 0x04, 0xF6, 0x80, 0x08, 0x01, 0x00, 0x00, 0x80, 0x75, 0x05, 0x33, 0xC0, 0x40};
        set.expect(IS_MASS_SELECTABLE_STRUCTURE_TEST, structureTest);
        // push esi / mov esi, ecx / push edi / mov edi, [esi + 4] / test byte [edi + 0x10F], 4: ALWAYS_SELECTABLE
        const BYTE isSelectable[14] = {0x56, 0x8B, 0xF1, 0x57, 0x8B, 0x7E, 0x04, 0xF6, 0x87, 0x0F, 0x01, 0x00, 0x00, 0x04};
        set.expect(IS_SELECTABLE, isSelectable);
        // mov ecx, [TheInGameUI] / ... / mov bl, [esi + 0x454]: the selectable flag / call [eax + 0xC0]: the pending command / ... /
        // cmp [eax + 0x14], 0x18 / ... / test byte [eax + 0x10F], 0x10: WALK_ON_TOP_OF_WALL / je / mov bl, 1 / mov al, bl
        const BYTE isSelectableTail[47] = {
            0x8B, 0x0D, 0x30, 0x48, 0xDE, 0x00, 0x8B, 0x01, 0x53, 0x8A, 0x9E, 0x54, 0x04, 0x00, 0x00, 0xFF, 0x90, 0xC0, 0x00, 0x00,
            0x00, 0x85, 0xC0, 0x74, 0x14, 0x83, 0x78, 0x14, 0x18, 0x75, 0x0E, 0x8B, 0x46, 0x04, 0xF6, 0x80, 0x0F, 0x01, 0x00, 0x00,
            0x10, 0x74, 0x02, 0xB3, 0x01, 0x8A, 0xC3
        };
        set.expectBytes(IS_SELECTABLE_TAIL, isSelectableTail);
        // mov edx, [esp + 4]: the bit / xor eax, eax / push esi / mov ecx, esi
        const BYTE statusTest[9] = {0x8B, 0x54, 0x24, 0x04, 0x33, 0xC0, 0x56, 0x8B, 0xF1};
        set.expect(STATUS_TEST, statusTest);
        const BYTE isEquivalentTo[12] = {0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x0C, 0x53, 0x56, 0x8B, 0xF1, 0x85, 0xF6};
        set.expect(IS_EQUIVALENT_TO, isEquivalentTo);
    }
}
