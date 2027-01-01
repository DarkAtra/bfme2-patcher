#include <windows.h>
#include <cstdint>
#include <cstring>

#include "game_memory.h"
#include "patch_set.h"
#include "placement_zones.h"

// Placement zones
//
// Feature: two new INI properties tie buildings to an area, e.g. the fog around a fortress:
// * CreatesPlacementZone = <name> in an AttributeModifierAuraUpdate: the aura's Range around its object is a source of that zone;
// * RequiresPlacementZone = <name> in a CommandButton: a porter or a spellbook (spellbook_building_placement.cpp) can only place the
//   button's building with its centre within a source of that zone that belongs to the same player. The button is greyed out while the
//   player has no source. Without the property nothing changes.
// The name is free and case sensitive. An unpatched game and the Worldbuilder refuse an INI with either property ("Unknown field").
//
// A source counts while its aura is active (StartsActive or its upgrade) and its object is neither dead nor under construction. The distance
// is the aura's own: between the centres, without the height.
//
// The engine parses both blocks through tables of {name, parser, user data, offset}. Both tables are copied with one more row. The value is
// one byte, the number of the zone's name, in the padding behind a bool of the stock objects, so neither grows: the constructors and the
// copy a map.ini override starts from handle that bool as a byte, and now as the dword that holds the padding too.
//
// The rule is added to two engine functions:
// * ControlBar::getCommandAvailability (0x00942733), which every button asks for its state; only the local player's screen;
// * BuildAssistant::isLocationLegalToBuild (0x00796810), through its vtable slot: the preview, the click, a porter's order
//   (0x0088C2A5) and its arrival at the site (0x0088D4DC), which cancels the building if the zone is gone by then. The zone is that of
//   the button for the building in the builder's command set. Not restricted: calls without a builder, as the AI's search for a spot, and
//   the porters of a skirmish AI, for which the game skips both of their checks.
// Both read the logic's state only, and whether any source matches does not depend on the order of the objects.

using namespace patching;

namespace {

    constexpr uintptr_t BUTTON_TABLE = 0x00C2BAC8;
    constexpr uintptr_t AURA_TABLE = 0x00C67640;
    constexpr size_t BUTTON_ROWS = 55;
    constexpr size_t AURA_ROWS = 17;
    // the operands of the pushes that pass the tables on
    constexpr uintptr_t BUTTON_TABLE_USES[2] = {0x005DA7B7, 0x005DA7D1};
    constexpr uintptr_t AURA_TABLE_USE = 0x0089F355;
    constexpr uintptr_t BUTTON_CONSTRUCTOR = 0x0075D688;
    constexpr uintptr_t BUTTON_COPY = 0x00720094;
    constexpr uintptr_t AURA_CONSTRUCTOR = 0x0089F413;
    constexpr uintptr_t LOCATION_SLOT = 0x00C3081C;
    constexpr uintptr_t IS_LOCATION_LEGAL_TO_BUILD = 0x00796810;
    constexpr uintptr_t COMMAND_AVAILABILITY = 0x00942733;
    constexpr uintptr_t COMMAND_AVAILABILITY_RESUME = 0x00942738;

    constexpr uintptr_t THE_PLAYER_LIST = 0x00DE4928;
    constexpr uintptr_t THE_CONTROL_BAR = 0x00DE7744;
    constexpr uintptr_t CONTROLLING_PLAYER = 0x0068B678;
    constexpr uintptr_t COMMAND_SET_NAME = 0x0069156B;
    constexpr uintptr_t FIND_COMMAND_SET = 0x0071EFA2;
    constexpr uintptr_t COMMAND_SET_BUTTON = 0x0080C837;
    constexpr uintptr_t BUTTON_TEMPLATE = 0x0075D1DC;
    constexpr uintptr_t IS_EQUIVALENT_TO = 0x0073D5C2;

    // cdecl(ini, object, destination, user data): the next token as a NameKeyType
    constexpr uintptr_t PARSE_NAME_KEY = 0x00548990;
    // thiscall(int (__cdecl *)(Object *, void *), void *), until the callback returns 0
    constexpr uintptr_t FOR_EACH_OBJECT = 0x006ABABD;
    constexpr uintptr_t AURA_VTABLE = 0x00C675A4;
    constexpr uintptr_t AURA_UPGRADE_VTABLE = 0x00C67550;
    constexpr uintptr_t IS_ACTIVE = 0x004986C4;
    constexpr uintptr_t STORE_AURA_VTABLE = 0x0089ED8E;
    constexpr uintptr_t STORE_AURA_UPGRADE_VTABLE = 0x0089EDA2;

    constexpr uint32_t BUTTON_ZONE = 0x10D;
    constexpr uint32_t AURA_ZONE = 0x16D;
    constexpr uint32_t AURA_RANGE = 0x1C;
    constexpr uint32_t LOCAL_PLAYER = 0x10;
    constexpr uint32_t MODULE_DATA = 0x04;
    constexpr uint32_t MODULE_UPGRADE = 0x20;
    constexpr uint32_t OBJECT_POSITION = 0x38;
    constexpr uint32_t OBJECT_STATUS = 0x94;
    constexpr uint32_t OBJECT_MODULES = 0x24C;
    constexpr uint32_t OBJECT_FLAGS = 0x458;
    constexpr uint32_t UNDER_CONSTRUCTION = 1u << 2;
    constexpr uint8_t DEAD = 1;
    constexpr int COMMAND_SET_SLOTS = 33;
    constexpr uint8_t NO_ZONE = 0;
    constexpr int NOT_AVAILABLE = 0;
    constexpr int ENABLED[2] = {1, 2};
    constexpr int LEGAL = 0;
    // the stock code for a castle wall too far from its fortress; the game shows GUI:CantBuildThere for it
    constexpr int TOO_FAR_AWAY = 9;

    struct Position {
        float x;
        float y;
        float z;
    };

    struct FieldParse {
        const char *name;
        uintptr_t parser;
        const void *userData;
        uint32_t offset;
    };

    struct Search {
        uint8_t zone;
        // null: anywhere
        const Position *position;
        bool found;
    };

    // with room for the new row and the empty one that ends a table
    FieldParse buttonTable[BUTTON_ROWS + 2];
    FieldParse auraTable[AURA_ROWS + 2];

    uint32_t zoneNames[UINT8_MAX];
    uint8_t zoneCount = 0;

    template<typename Result, typename... Arguments>
    Result call(const uintptr_t function, const void *self, Arguments... arguments) {
        return reinterpret_cast<Result (__thiscall *)(const void *, Arguments...)>(function)(self, arguments...);
    }

    uint8_t zoneOf(const uint32_t name) {
        for (uint8_t index = 0; index < zoneCount; index++) {
            if (zoneNames[index] == name) {
                return index + 1;
            }
        }
        if (zoneCount == UINT8_MAX) {
            return NO_ZONE;
        }
        zoneNames[zoneCount++] = name;
        return zoneCount;
    }

    void __cdecl parseZone(void *ini, void *object, void *destination, const void *userData) {
        uint32_t name = 0;
        reinterpret_cast<void (__cdecl *)(void *, void *, void *, const void *)>(PARSE_NAME_KEY)(ini, object, &name, userData);
        *static_cast<uint8_t *>(destination) = zoneOf(name);
    }

    bool isSource(const void *module, const Search &search, const void *object) {
        if (field<uintptr_t>(module, 0) != AURA_VTABLE) {
            return false;
        }
        const void *data = field<const void *>(module, MODULE_DATA);
        const void *upgrade = static_cast<const uint8_t *>(module) + MODULE_UPGRADE;
        if (field<uint8_t>(data, AURA_ZONE) != search.zone || !slot<bool (__thiscall *)(const void *)>(upgrade, 0)(upgrade)) {
            return false;
        }
        if (search.position == nullptr) {
            return true;
        }
        const auto centre = field<Position>(object, OBJECT_POSITION);
        const float range = field<float>(data, AURA_RANGE);
        const float x = centre.x - search.position->x;
        const float y = centre.y - search.position->y;
        return x * x + y * y <= range * range;
    }

    int __cdecl searchObject(const void *object, void *context) {
        auto &search = *static_cast<Search *>(context);
        if ((field<uint32_t>(object, OBJECT_STATUS) & UNDER_CONSTRUCTION) != 0 || (field<uint8_t>(object, OBJECT_FLAGS) & DEAD) != 0) {
            return 1;
        }
        for (auto module = field<const void *const *>(object, OBJECT_MODULES); *module != nullptr; module++) {
            if (isSource(*module, search, object)) {
                search.found = true;
                return 0;
            }
        }
        return 1;
    }

    const void *ownerOf(const void *object) {
        return call<const void *>(CONTROLLING_PLAYER, object);
    }

    bool ownsSource(const void *player, const uint8_t zone, const Position *position) {
        if (player == nullptr) {
            return false;
        }
        Search search = {zone, position, false};
        call<int>(FOR_EACH_OBJECT, player, &searchObject, static_cast<void *>(&search));
        return search.found;
    }

    uint8_t requiredZone(const void *builder, const void *building) {
        const void *name = call<const void *>(COMMAND_SET_NAME, builder);
        const void *commandSet = call<const void *>(FIND_COMMAND_SET, read<const void *>(THE_CONTROL_BAR), name);
        if (commandSet == nullptr) {
            return NO_ZONE;
        }
        for (int index = 0; index < COMMAND_SET_SLOTS; index++) {
            const void *button = call<const void *>(COMMAND_SET_BUTTON, commandSet, index);
            if (button == nullptr || field<uint8_t>(button, BUTTON_ZONE) == NO_ZONE) {
                continue;
            }
            const void *placed = call<const void *>(BUTTON_TEMPLATE, button);
            if (placed != nullptr && call<bool>(IS_EQUIVALENT_TO, placed, building)) {
                return field<uint8_t>(button, BUTTON_ZONE);
            }
        }
        return NO_ZONE;
    }

    int __fastcall isLocationLegal(const void *buildAssistant, void *, const Position *position, const void *building, const float angle,
                                   const uint32_t tests, const void *builder, const void *player) {
        const int legal = call<int>(IS_LOCATION_LEGAL_TO_BUILD, buildAssistant, position, building, angle, tests, builder, player);
        if (legal != LEGAL || zoneCount == 0 || builder == nullptr) {
            return legal;
        }
        const uint8_t zone = requiredZone(builder, building);
        return zone == NO_ZONE || ownsSource(ownerOf(builder), zone, position) ? LEGAL : TOO_FAR_AWAY;
    }

    using Availability = int (__thiscall *)(const void *, const void *, const void *, const void *, float *, uint32_t);
    Availability stockAvailability = nullptr;

    int __fastcall commandAvailability(const void *controlBar, void *, const void *button, const void *window, const void *object,
                                       float *percent, const uint32_t flag) {
        const int availability = stockAvailability(controlBar, button, window, object, percent, flag);
        if ((availability != ENABLED[0] && availability != ENABLED[1]) || button == nullptr) {
            return availability;
        }
        const uint8_t zone = field<uint8_t>(button, BUTTON_ZONE);
        if (zone == NO_ZONE) {
            return availability;
        }
        // the spellbook's bar passes no object
        const void *player = object != nullptr ? ownerOf(object) : field<const void *>(read<const void *>(THE_PLAYER_LIST), LOCAL_PLAYER);
        return ownsSource(player, zone, nullptr) ? availability : NOT_AVAILABLE;
    }

    void extend(FieldParse *table, const uintptr_t stock, const size_t rows, const char *name, const uint32_t offset) {
        memcpy(table, reinterpret_cast<const void *>(stock), rows * sizeof(FieldParse));
        table[rows] = {name, reinterpret_cast<uintptr_t>(&parseZone), nullptr, offset};
        table[rows + 1] = {};
    }
}

bool applyPlacementZones() {

    BYTE *caveMemory = allocateCave();
    if (caveMemory == nullptr) {
        return false;
    }
    Cave cave(caveMemory);
    const BYTE availabilityStart[5] = {0xB8, 0x1E, 0xC4, 0xBA, 0x00}; // stock: mov eax, the exception handler
    cave.emit(availabilityStart);
    cave.jmp(COMMAND_AVAILABILITY_RESUME);

    static PatchSet set;
    set.reset();

    for (const uintptr_t use : BUTTON_TABLE_USES) {
        set.replaceSlot(use, BUTTON_TABLE, reinterpret_cast<uintptr_t>(buttonTable));
    }
    set.replaceSlot(AURA_TABLE_USE, AURA_TABLE, reinterpret_cast<uintptr_t>(auraTable));
    const BYTE tableEnd[16] = {};
    set.expect(BUTTON_TABLE + BUTTON_ROWS * sizeof(FieldParse), tableEnd);
    set.expect(AURA_TABLE + AURA_ROWS * sizeof(FieldParse), tableEnd);

    // mov byte [esi + 0x10C], bl, then mov dword [esi + 0x10C], ebx; ebx is 0
    const BYTE buttonConstructor[6] = {0x88, 0x9E, 0x0C, 0x01, 0x00, 0x00};
    const BYTE buttonConstructorWide[6] = {0x89, 0x9E, 0x0C, 0x01, 0x00, 0x00};
    set.replace(BUTTON_CONSTRUCTOR, buttonConstructor, buttonConstructorWide);
    // mov al, [ebp + 0x10C] / mov [ebx + 0x10C], al, then the same with eax
    const BYTE buttonCopy[12] = {0x8A, 0x85, 0x0C, 0x01, 0x00, 0x00, 0x88, 0x83, 0x0C, 0x01, 0x00, 0x00};
    const BYTE buttonCopyWide[12] = {0x8B, 0x85, 0x0C, 0x01, 0x00, 0x00, 0x89, 0x83, 0x0C, 0x01, 0x00, 0x00};
    set.replace(BUTTON_COPY, buttonCopy, buttonCopyWide);
    // mov byte [esi + 0x16C], bl, then mov dword [esi + 0x16C], ebx; ebx is 0
    const BYTE auraConstructor[6] = {0x88, 0x9E, 0x6C, 0x01, 0x00, 0x00};
    const BYTE auraConstructorWide[6] = {0x89, 0x9E, 0x6C, 0x01, 0x00, 0x00};
    set.replace(AURA_CONSTRUCTOR, auraConstructor, auraConstructorWide);

    set.replaceSlot(LOCATION_SLOT, IS_LOCATION_LEGAL_TO_BUILD, reinterpret_cast<uintptr_t>(&isLocationLegal));
    set.hook(COMMAND_AVAILABILITY, availabilityStart, reinterpret_cast<uintptr_t>(&commandAvailability));
    // call __EH_prolog / sub esp, 0x5C
    const BYTE availabilityResume[8] = {0xE8, 0xB3, 0xA7, 0x0F, 0x00, 0x83, 0xEC, 0x5C};
    set.expect(COMMAND_AVAILABILITY_RESUME, availabilityResume);

    const BYTE controllingPlayer[10] = {0x8B, 0x89, 0x1C, 0x03, 0x00, 0x00, 0x85, 0xC9, 0x74, 0x05};
    set.expect(CONTROLLING_PLAYER, controllingPlayer);
    const BYTE commandSetName[12] = {0x56, 0x8B, 0xF1, 0x57, 0x8D, 0xBE, 0x38, 0x04, 0x00, 0x00, 0x8B, 0xCF};
    set.expect(COMMAND_SET_NAME, commandSetName);
    const BYTE findCommandSet[12] = {0x55, 0x8B, 0xEC, 0x51, 0x51, 0xFF, 0x75, 0x08, 0x8D, 0x45, 0xF8, 0x50};
    set.expect(FIND_COMMAND_SET, findCommandSet);
    const BYTE commandSetButton[12] = {0x55, 0x8B, 0xEC, 0x56, 0x8B, 0xF1, 0x8B, 0x0D, 0x2C, 0x41, 0xDE, 0x00};
    set.expect(COMMAND_SET_BUTTON, commandSetButton);
    const BYTE buttonTemplate[12] = {0x56, 0x8D, 0x71, 0x20, 0x8B, 0xCE, 0xE8, 0x02, 0xFC, 0xFF, 0xFF, 0x85};
    set.expect(BUTTON_TEMPLATE, buttonTemplate);
    const BYTE isEquivalentTo[12] = {0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x0C, 0x53, 0x56, 0x8B, 0xF1, 0x85, 0xF6};
    set.expect(IS_EQUIVALENT_TO, isEquivalentTo);
    const BYTE parseNameKey[12] = {0xB8, 0x6B, 0xA8, 0xB7, 0x00, 0xE8, 0x56, 0x45, 0x4F, 0x00, 0x51, 0x8B};
    set.expect(PARSE_NAME_KEY, parseNameKey);
    const BYTE forEachObject[12] = {0x56, 0x57, 0x8B, 0xF9, 0x8B, 0x87, 0x4C, 0x03, 0x00, 0x00, 0x8B, 0x30};
    set.expect(FOR_EACH_OBJECT, forEachObject);
    // mov dword [esi], AURA_VTABLE
    const BYTE storeAuraVtable[6] = {0xC7, 0x06, 0xA4, 0x75, 0xC6, 0x00};
    set.expect(STORE_AURA_VTABLE, storeAuraVtable);
    // mov dword [edi], AURA_UPGRADE_VTABLE: edi is the module + MODULE_UPGRADE
    const BYTE storeAuraUpgradeVtable[6] = {0xC7, 0x07, 0x50, 0x75, 0xC6, 0x00};
    set.expect(STORE_AURA_UPGRADE_VTABLE, storeAuraUpgradeVtable);
    set.expectSlot(AURA_UPGRADE_VTABLE, IS_ACTIVE);
    // mov al, [ecx + 4] / ret
    const BYTE isActive[4] = {0x8A, 0x41, 0x04, 0xC3};
    set.expect(IS_ACTIVE, isActive);

    if (!verify(set)) {
        VirtualFree(caveMemory, 0, MEM_RELEASE);
        return false;
    }
    stockAvailability = reinterpret_cast<Availability>(caveMemory);
    extend(buttonTable, BUTTON_TABLE, BUTTON_ROWS, "RequiresPlacementZone", BUTTON_ZONE);
    extend(auraTable, AURA_TABLE, AURA_ROWS, "CreatesPlacementZone", AURA_ZONE);

    if (!commit(set, cave)) {
        VirtualFree(caveMemory, 0, MEM_RELEASE);
        return false;
    }

    return true;
}
