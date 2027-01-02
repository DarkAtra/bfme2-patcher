#include <windows.h>
#include <cstdint>

#include "construction_initial_health.h"
#include "game_memory.h"
#include "patch_set.h"
#include "spellbook_building_placement.h"

// Spellbook building placement
//
// Feature: a spell button (Command = SPELL_BOOK) that also names a building (Object = ...) lets the player place that building the way
// a porter does, with the same preview, rotation and checks. The building costs its normal price and builds itself in its normal
// build time. Buttons without Object are untouched; the stock INIs have no such spell button.
// The building needs a GettingBuiltBehavior; without one it is paid for and stays a site forever.
//
// The engine's placement asks for a builder everywhere. Here the builder is the player's spellbook object, which takes no part in the
// path test (only for DOZER) and passes the others once it is let in:
// * the spellbook bar's availability call (0x00931370) also asks BuildAssistant::canMakeUnit, so the button is greyed out without the
//   money, the prerequisites or below MaxSimultaneousOfType;
// * canMakeUnit refuses a dead builder (0x00793EEF), which a spellbook always is: it has no body in the INI, and the InactiveBody it gets
//   instead marks it as dead. It is let through;
// * canMakeUnit looks for the building in the builder's command set (0x00794F38) and now accepts a spell button for it;
// * a click on the button (processCommandUI, 0x00941423) starts the placement instead of casting the power;
// * the cursor of the placement is the red Target (0x0069C67A); a selected porter covers it with the one of its move order, here Move is
//   set instead;
// * the preview follows the mouse only for DOZER and WALL_HUB (InGameUI::handleBuildPlacements, 0x006A2B3F), now for SPELL_BOOK too;
// * the order is the stock MSG_DOZER_CONSTRUCT with the spellbook's object id as a fourth argument (0x0083E9FC). The stock order has
//   three and takes the builder from the sender's selection.
//
// The order's handler (0x0077B011) checks everything again on every machine, from the logic's state only: the sender's own spellbook,
// the spell button in its command set, the spell's sciences, cooldown and requirements, canMakeUnit and the location. It then
// does what DozerAIUpdate does between the order and the first stroke (createPhantomStructure 0x0088D272, makePhantomStructureReal
// 0x0088D44F) and hands the site to GettingBuiltBehavior, which builds it without a worker as it does for walls. The flag set after
// that (interface + 0x16) is the one Player::onStructureCreated sets for every site of a porter or a plot: damage does not stop the
// construction. The engine clears it on completion. The spell itself is cast last, for its cooldown, sound and effects.
//
// placement_zones.cpp adds its rule to the availability, the preview, the click and the order through the same functions.
//
// A site that builds itself skips Player::onStructureConstructionComplete, the only place that gives a building's command points
// after construction (0x0068E0C2); they are given at GettingBuiltBehavior's own completion (0x00856AEE) instead. That hook sees every
// site that builds itself for the first time; a building that already has its points is not given them twice (+0x4A0).

using namespace patching;

namespace {

    constexpr uintptr_t THE_IN_GAME_UI = 0x00DE4830;
    constexpr uintptr_t THE_PLAYER_LIST = 0x00DE4928;
    constexpr uintptr_t THE_CONTROL_BAR = 0x00DE7744;
    constexpr uintptr_t THE_THING_FACTORY = 0x00DE4A40;
    constexpr uintptr_t THE_BUILD_ASSISTANT = 0x00DE8200;
    constexpr uintptr_t THE_SPECIAL_POWER_STORE = 0x00DE878C;
    constexpr uintptr_t THE_TERRAIN_LOGIC = 0x00DE4690;
    constexpr uintptr_t THE_AI = 0x00DE4B40;

    constexpr uintptr_t BUILD_ASSISTANT_VTABLE = 0x00C307D8;
    constexpr uintptr_t IN_GAME_UI_VTABLE = 0x00BDD9B0;
    constexpr uintptr_t PLACE_BUILD_AVAILABLE = 0x0069C5E6;
    constexpr uintptr_t TERRAIN_LOGIC_VTABLE = 0x00BDB810;
    constexpr uintptr_t GROUND_HEIGHT = 0x00462355;
    constexpr uintptr_t IS_LOCATION_LEGAL_TO_BUILD = 0x00796810;
    constexpr uintptr_t CAN_MAKE_UNIT = 0x00793ECB;
    constexpr uintptr_t GETTING_BUILT_VTABLE = 0x00C56BF0;
    constexpr uintptr_t SPECIAL_POWER_MODULE_VTABLE = 0x00C64FF0;
    constexpr uintptr_t START_SELF_CONSTRUCTION = 0x008566DF;
    constexpr uintptr_t SET_FIRST_CONSTRUCTION = 0x0085745F;

    constexpr uint32_t PLACE_BUILD_AVAILABLE_SLOT = 0xDC;
    constexpr uint32_t IS_LOCATION_LEGAL_SLOT = 0x44;
    constexpr uint32_t CAN_MAKE_UNIT_SLOT = 0x64;
    constexpr uint32_t START_SELF_CONSTRUCTION_SLOT = 0x10;
    constexpr uint32_t SET_FIRST_CONSTRUCTION_SLOT = 0x28;
    constexpr uint32_t IS_READY_SLOT = 0x04;
    constexpr uint32_t GROUND_HEIGHT_SLOT = 0x18;
    constexpr uint32_t BODY_HEALTH_SLOT = 0x10;
    constexpr uint32_t BODY_MAXIMUM_HEALTH_SLOT = 0x1C;
    constexpr uint32_t BODY_CHANGE_HEALTH_SLOT = 0x84;

    constexpr uintptr_t GET_SPELL_BOOK = 0x006AD0F8;
    constexpr uintptr_t FIND_TEMPLATE_BY_ID = 0x006CFE6C;
    constexpr uintptr_t COMMAND_SET_NAME = 0x0069156B;
    constexpr uintptr_t FIND_COMMAND_SET = 0x0071EFA2;
    constexpr uintptr_t COMMAND_SET_BUTTON = 0x0080C837;
    constexpr uintptr_t BUTTON_TEMPLATE = 0x0075D1DC;
    constexpr uintptr_t IS_EQUIVALENT_TO = 0x0073D5C2;
    constexpr uintptr_t CAN_USE_SPECIAL_POWER = 0x007B1D79;
    constexpr uintptr_t GET_SPECIAL_POWER_MODULE = 0x0068C26D;
    constexpr uintptr_t IS_READY = 0x00896C72;
    constexpr uintptr_t DO_SPECIAL_POWER_AT_LOCATION = 0x0068E754;
    constexpr uintptr_t NEW_OBJECT = 0x006D165E;
    constexpr uintptr_t LEAVE_WORLD = 0x0068C18F;
    constexpr uintptr_t ENTER_WORLD = 0x0068E31F;
    constexpr uintptr_t SET_PRODUCER = 0x0068B6A1;
    constexpr uintptr_t COST_TO_BUILD = 0x0073C25F;
    constexpr uintptr_t WITHDRAW = 0x007B17EF;
    constexpr uintptr_t SCORE_MONEY_SPENT = 0x0079DFC2;
    constexpr uintptr_t SET_POSITION = 0x0070C201;
    constexpr uintptr_t SET_ORIENTATION = 0x0070C31E;
    constexpr uintptr_t CLEAR_REMOVABLES = 0x00796576;
    constexpr uintptr_t MOVE_OBJECTS_AWAY = 0x00797465;
    constexpr uintptr_t CLEAR_TREES = 0x00684BCA;
    constexpr uintptr_t FLATTEN_TERRAIN = 0x00684CBA;
    constexpr uintptr_t ADD_TO_PATHFIND_MAP = 0x006E85E9;
    constexpr uintptr_t GETTING_BUILT_BEHAVIOR = 0x0068C3E6;
    constexpr uintptr_t ADD_COMMAND_POINTS = 0x0068E0C2;
    constexpr uintptr_t GET_ARGUMENT = 0x00710C9E;
    constexpr uintptr_t APPEND_OBJECT_ID = 0x0071111A;
    constexpr uintptr_t COMMAND_AVAILABILITY = 0x00942733;
    constexpr uintptr_t SET_MOUSE_CURSOR = 0x0069B06D;
    constexpr uintptr_t PLACEMENT_CURSOR = 0x0069C687;
    constexpr uintptr_t PLACEMENT_CURSOR_REFRESH = 0x0069FD86;

    constexpr uintptr_t AVAILABILITY_CALL = 0x00931370;
    constexpr uintptr_t DEAD_BUILDER_TEST = 0x00793EEF;
    constexpr uintptr_t BUILDER_ACCEPT = 0x00793EF8;
    constexpr uintptr_t BUILDER_REFUSE = 0x00793F2D;
    constexpr uintptr_t COMMAND_TYPE_TEST = 0x00795008;
    constexpr uintptr_t COMMAND_TYPE_ACCEPT = 0x00795011;
    constexpr uintptr_t COMMAND_TYPE_NEXT = 0x007950DF;
    constexpr uintptr_t SPELL_CLICK = 0x00941423;
    constexpr uintptr_t SPELL_CLICK_RESUME = 0x00941429;
    constexpr uintptr_t COMMAND_DONE = 0x00941ABB;
    constexpr uintptr_t PREVIEW_BUILDER_TEST = 0x006A2B48;
    constexpr uintptr_t PREVIEW_CONTINUE = 0x006A2B55;
    constexpr uintptr_t PREVIEW_SKIP = 0x006A3B26;
    constexpr uintptr_t ORDER_BUILDER_LOAD = 0x0083E8FC;
    constexpr uintptr_t ORDER_CREATE = 0x0083E9CA;
    constexpr uintptr_t ORDER_APPENDED = 0x0083E9FC;
    constexpr uintptr_t ORDER_RESUME = 0x0083EA05;
    constexpr uintptr_t ORDER_HANDLER = 0x0077B011;
    constexpr uintptr_t ORDER_HANDLER_RESUME = 0x0077B019;
    constexpr uintptr_t ORDER_DONE = 0x0077CFE6;
    constexpr uintptr_t SELECTED_OBJECT = 0x00779A21;
    constexpr uintptr_t SELF_COMPLETION = 0x00856AEE;
    constexpr uintptr_t SELF_COMPLETION_RESUME = 0x00856AF5;
    constexpr uintptr_t ON_BUILD_COMPLETE = 0x006902F5;
    constexpr uintptr_t FIRST_CONSTRUCTION_CLEAR = 0x00857DD7;

    constexpr uint32_t UI_MODE_CURSOR = 0x800;
    constexpr uint32_t LOCAL_PLAYER = 0x10;
    constexpr uint32_t PLAYER_MONEY = 0x90;
    constexpr uint32_t PLAYER_TEAM = 0x30C;
    constexpr uint32_t PLAYER_SCORE = 0x3DC;
    constexpr uint32_t PLAYER_DEFEATED = 0x770;
    constexpr uint32_t OBJECT_TEMPLATE = 0x04;
    constexpr uint32_t OBJECT_POSITION = 0x38;
    constexpr uint32_t OBJECT_ID = 0x74;
    constexpr uint32_t OBJECT_DRAWABLE = 0x84;
    constexpr uint32_t OBJECT_GEOMETRY = 0xA8;
    constexpr uint32_t OBJECT_BODY = 0x25C;
    constexpr uint32_t OBJECT_CONSTRUCTION_PERCENT = 0x288;
    constexpr uint32_t OBJECT_BUILD_COST = 0x33C;
    constexpr uint32_t TEMPLATE_KIND_OF = 0x108;
    constexpr uint32_t BUTTON_COMMAND = 0x14;
    constexpr uint32_t BUTTON_SPECIAL_POWER = 0x44;
    constexpr uint32_t MESSAGE_FIRST_ARGUMENT = 0x1C;
    constexpr uint32_t ARGUMENT_NEXT = 0x04;
    constexpr uint32_t AI_PATHFINDER = 0x10;

    constexpr int SPELL_BOOK = 123;
    // makePhantomStructureReal does not clear the site of these two
    constexpr int KEEPS_GROUND[2] = {30, 149};
    constexpr uint32_t SPELL_BOOK_COMMAND = 0x26;
    constexpr int COMMAND_SET_SLOTS = 33;
    constexpr int MOVE_CURSOR = 5;
    constexpr uint32_t UNDER_CONSTRUCTION = 2;
    constexpr int CAN_MAKE = 0;
    constexpr int NOT_AVAILABLE = 0;
    constexpr int ENABLED[2] = {1, 2};
    // the tests DozerAIUpdate::construct and the preview ask for
    constexpr uint32_t LOCATION_TESTS = 0x49F;

    struct Position {
        float x;
        float y;
        float z;
    };

    template<typename Result, typename... Arguments>
    Result call(const uintptr_t function, const void *self, Arguments... arguments) {
        return reinterpret_cast<Result (__thiscall *)(const void *, Arguments...)>(function)(self, arguments...);
    }

    template<typename Result, typename... Arguments>
    Result callSlot(const void *self, const uint32_t offset, Arguments... arguments) {
        return slot<Result (__thiscall *)(const void *, Arguments...)>(self, offset)(self, arguments...);
    }

    bool hasKind(const void *thingTemplate, const int kind) {
        return (field<uint8_t>(thingTemplate, TEMPLATE_KIND_OF + kind / 8) & (1 << (kind % 8))) != 0;
    }

    // the building a spell button places, null for every other button
    const void *buildingOf(const void *button) {
        if (button == nullptr || field<uint32_t>(button, BUTTON_COMMAND) != SPELL_BOOK_COMMAND) {
            return nullptr;
        }
        return call<const void *>(BUTTON_TEMPLATE, button);
    }

    const void *spellBookOf(const void *player) {
        return player != nullptr ? call<const void *>(GET_SPELL_BOOK, player) : nullptr;
    }

    const void *localSpellBook() {
        return spellBookOf(field<const void *>(read<const void *>(THE_PLAYER_LIST), LOCAL_PLAYER));
    }

    bool canMake(const void *spellBook, const void *building) {
        return callSlot<int>(read<const void *>(THE_BUILD_ASSISTANT), CAN_MAKE_UNIT_SLOT, spellBook, building, -1) == CAN_MAKE;
    }

    int __fastcall spellAvailability(const void *controlBar, void *, const void *button, const void *window, const void *object,
                                     float *percent, const uint32_t flag) {
        const int availability = call<int>(COMMAND_AVAILABILITY, controlBar, button, window, object, percent, flag);
        if (availability != ENABLED[0] && availability != ENABLED[1]) {
            return availability;
        }
        const void *building = buildingOf(button);
        if (building == nullptr) {
            return availability;
        }
        const void *spellBook = localSpellBook();
        return spellBook == nullptr || canMake(spellBook, building) ? availability : NOT_AVAILABLE;
    }

    bool __stdcall startPlacement(const void *button) {
        const void *building = buildingOf(button);
        if (building == nullptr) {
            return false;
        }
        const void *spellBook = localSpellBook();
        const void *drawable = spellBook != nullptr ? field<const void *>(spellBook, OBJECT_DRAWABLE) : nullptr;
        if (drawable != nullptr) {
            auto *ui = read<uint8_t *>(THE_IN_GAME_UI);
            callSlot<void>(ui, PLACE_BUILD_AVAILABLE_SLOT, building, drawable);
            *reinterpret_cast<int *>(ui + UI_MODE_CURSOR) = MOVE_CURSOR;
            call<void>(SET_MOUSE_CURSOR, ui, MOVE_CURSOR);
        }
        return true;
    }

    void __stdcall appendSpellBook(const void *message, const void *builder) {
        if (builder != nullptr && hasKind(field<const void *>(builder, OBJECT_TEMPLATE), SPELL_BOOK)) {
            call<void>(APPEND_OBJECT_ID, message, field<uint32_t>(builder, OBJECT_ID));
        }
    }

    bool hasFourthArgument(const void *message) {
        const void *argument = field<const void *>(message, MESSAGE_FIRST_ARGUMENT);
        for (int index = 0; index < 3 && argument != nullptr; index++) {
            argument = field<const void *>(argument, ARGUMENT_NEXT);
        }
        return argument != nullptr;
    }

    // the power of the spell button that places the building, null when the spellbook has none
    const void *powerFor(const void *spellBook, const void *building) {
        const void *name = call<const void *>(COMMAND_SET_NAME, spellBook);
        const void *commandSet = call<const void *>(FIND_COMMAND_SET, read<const void *>(THE_CONTROL_BAR), name);
        if (commandSet == nullptr) {
            return nullptr;
        }
        for (int index = 0; index < COMMAND_SET_SLOTS; index++) {
            const void *button = call<const void *>(COMMAND_SET_BUTTON, commandSet, index);
            const void *placed = buildingOf(button);
            if (placed != nullptr && call<bool>(IS_EQUIVALENT_TO, placed, building)) {
                return field<const void *>(button, BUTTON_SPECIAL_POWER);
            }
        }
        return nullptr;
    }

    // CAN_USE_SPECIAL_POWER leaves the cooldown to the button
    bool isReady(const void *spellBook, const void *power) {
        const void *module = call<const void *>(GET_SPECIAL_POWER_MODULE, spellBook, power);
        return module != nullptr && callSlot<bool>(module, IS_READY_SLOT);
    }

    void pay(uint8_t *player, const void *spellBook, const void *building, uint8_t *site) {
        const auto cost = call<uint32_t>(COST_TO_BUILD, building, static_cast<const void *>(player), spellBook, -1);
        call<uint32_t>(WITHDRAW, player + PLAYER_MONEY, cost, static_cast<const void *>(player + PLAYER_SCORE), 1);
        call<void>(SCORE_MONEY_SPENT, player + PLAYER_SCORE, building, cost);
        *reinterpret_cast<float *>(site + OBJECT_BUILD_COST) = static_cast<float>(cost);
    }

    void prepareGround(const uint8_t *player, const void *building, const uint8_t *site, const float angle) {
        if (hasKind(building, KEEPS_GROUND[0]) || hasKind(building, KEEPS_GROUND[1])) {
            return;
        }
        const void *buildAssistant = read<const void *>(THE_BUILD_ASSISTANT);
        const void *position = site + OBJECT_POSITION;
        call<void>(CLEAR_REMOVABLES, buildAssistant, building, position, angle);
        call<bool>(MOVE_OBJECTS_AWAY, buildAssistant, building, position, angle, static_cast<const void *>(player));
        call<void>(CLEAR_TREES, read<const void *>(THE_TERRAIN_LOGIC), position, static_cast<const void *>(site + OBJECT_GEOMETRY), angle);
    }

    void build(uint8_t *player, const void *spellBook, const void *building, const Position &position, const float angle) {
        const uint32_t status[4] = {1u << UNDER_CONSTRUCTION, 0, 0, 0};
        auto *site = call<uint8_t *>(NEW_OBJECT, read<const void *>(THE_THING_FACTORY), building, field<const void *>(player, PLAYER_TEAM),
                                     static_cast<const uint32_t *>(status), 0);
        if (site == nullptr) {
            return;
        }
        const void *gettingBuilt = call<const void *>(GETTING_BUILT_BEHAVIOR, site);

        call<void>(LEAVE_WORLD, site);
        call<void>(SET_PRODUCER, site, spellBook);
        pay(player, spellBook, building, site);
        call<void>(SET_POSITION, site, &position);
        call<void>(SET_ORIENTATION, site, angle);
        call<void>(ENTER_WORLD, site);
        prepareGround(player, building, site, angle);

        const void *terrain = read<const void *>(THE_TERRAIN_LOGIC);
        call<void>(FLATTEN_TERRAIN, terrain, static_cast<const void *>(site));
        Position ground = position;
        ground.z = callSlot<float>(terrain, GROUND_HEIGHT_SLOT, position.x, position.y, 0);
        call<void>(SET_POSITION, site, static_cast<const Position *>(&ground));
        call<void>(ADD_TO_PATHFIND_MAP, field<const void *>(read<const void *>(THE_AI), AI_PATHFINDER), static_cast<const void *>(site));

        if (gettingBuilt == nullptr) {
            return;
        }
        *reinterpret_cast<float *>(site + OBJECT_CONSTRUCTION_PERCENT) = 0.0f;
        const void *body = field<const void *>(site, OBJECT_BODY);
        const float start = constructionStartHealth(callSlot<float>(body, BODY_MAXIMUM_HEALTH_SLOT));
        callSlot<void>(body, BODY_CHANGE_HEALTH_SLOT, start - callSlot<float>(body, BODY_HEALTH_SLOT), static_cast<const void *>(nullptr));
        callSlot<void>(gettingBuilt, START_SELF_CONSTRUCTION_SLOT, 1);
        callSlot<void>(gettingBuilt, SET_FIRST_CONSTRUCTION_SLOT, 1);
    }

    // Whether the order came from a spellbook, and is dealt with here.
    bool __stdcall handleOrder(const void *message, uint8_t *player) {
        if (!hasFourthArgument(message)) {
            return false;
        }
        const void *spellBook = spellBookOf(player);
        if (spellBook == nullptr || field<uint32_t>(player, PLAYER_DEFEATED) != 0
            || field<uint32_t>(spellBook, OBJECT_ID) != *call<const uint32_t *>(GET_ARGUMENT, message, 3)) {
            return true;
        }
        const uint32_t templateId = *call<const uint32_t *>(GET_ARGUMENT, message, 0);
        const Position position = *call<const Position *>(GET_ARGUMENT, message, 1);
        const float angle = *call<const float *>(GET_ARGUMENT, message, 2);

        const void *building = call<const void *>(FIND_TEMPLATE_BY_ID, read<const void *>(THE_THING_FACTORY), templateId);
        const void *power = building != nullptr ? powerFor(spellBook, building) : nullptr;
        if (power == nullptr || !call<bool>(CAN_USE_SPECIAL_POWER, read<const void *>(THE_SPECIAL_POWER_STORE), spellBook, power)
            || !isReady(spellBook, power) || !canMake(spellBook, building)) {
            return true;
        }
        const int legal = callSlot<int>(read<const void *>(THE_BUILD_ASSISTANT), IS_LOCATION_LEGAL_SLOT, &position, building, angle,
                                        LOCATION_TESTS, spellBook, static_cast<const void *>(nullptr));
        if (legal != 0) {
            return true;
        }
        build(player, spellBook, building, position, angle);
        call<void>(DO_SPECIAL_POWER_AT_LOCATION, spellBook, power, &position, 0, 1);
        return true;
    }

    // The engine functions called above, by their first bytes.
    void expectEngineCalls(PatchSet &set) {
        const BYTE getSpellBook[16] = {0x55, 0x8B, 0xEC, 0x51, 0x51, 0x56, 0x8B, 0xF1, 0x83, 0xBE, 0x10, 0x07, 0x00, 0x00, 0x00, 0x75};
        set.expect(GET_SPELL_BOOK, getSpellBook);
        const BYTE findTemplateById[12] = {0x8B, 0x41, 0x0C, 0xEB, 0x14, 0x66, 0x8B, 0x88, 0xE8, 0x05, 0x00, 0x00};
        set.expect(FIND_TEMPLATE_BY_ID, findTemplateById);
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
        const BYTE canUseSpecialPower[13] = {0xB8, 0x71, 0x65, 0xB9, 0x00, 0xE8, 0x6D, 0xB1, 0x28, 0x00, 0x83, 0xEC, 0x0C};
        set.expect(CAN_USE_SPECIAL_POWER, canUseSpecialPower);
        const BYTE getSpecialPowerModule[12] = {0x83, 0x7C, 0x24, 0x04, 0x00, 0x75, 0x04, 0x33, 0xC0, 0xEB, 0x31, 0x56};
        set.expect(GET_SPECIAL_POWER_MODULE, getSpecialPowerModule);
        const BYTE isReadyEntry[13] = {0x56, 0x8B, 0xF1, 0x80, 0x7E, 0x18, 0x00, 0x74, 0x04, 0x32, 0xC0, 0x5E, 0xC3};
        set.expect(IS_READY, isReadyEntry);
        const BYTE doSpecialPowerAtLocation[14] = {0x55, 0x8B, 0xEC, 0x57, 0x8B, 0xF9, 0x8D, 0x8F, 0xC8, 0x01, 0x00, 0x00, 0xE8, 0x4F};
        set.expect(DO_SPECIAL_POWER_AT_LOCATION, doSpecialPowerAtLocation);
        const BYTE newObject[12] = {0x55, 0x8B, 0xEC, 0x53, 0x56, 0x57, 0x8B, 0x7D, 0x08, 0x33, 0xDB, 0x3B};
        set.expect(NEW_OBJECT, newObject);
        const BYTE leaveWorld[11] = {0x56, 0x8B, 0xF1, 0x8B, 0x8E, 0xE4, 0x04, 0x00, 0x00, 0x85, 0xC9};
        set.expect(LEAVE_WORLD, leaveWorld);
        const BYTE enterWorld[12] = {0x56, 0x8B, 0xF1, 0x8B, 0x46, 0x04, 0xB9, 0x00, 0x00, 0x00, 0x02, 0x85};
        set.expect(ENTER_WORLD, enterWorld);
        const BYTE setProducer[12] = {0x8B, 0x44, 0x24, 0x04, 0x85, 0xC0, 0x74, 0x05, 0x8B, 0x40, 0x74, 0xEB};
        set.expect(SET_PRODUCER, setProducer);
        const BYTE costToBuild[12] = {0x55, 0x8B, 0xEC, 0x51, 0x53, 0x56, 0x8B, 0x75, 0x10, 0x83, 0xFE, 0xFF};
        set.expect(COST_TO_BUILD, costToBuild);
        const BYTE withdraw[13] = {0xB8, 0xB7, 0x64, 0xB9, 0x00, 0xE8, 0xF7, 0xB6, 0x28, 0x00, 0x81, 0xEC, 0x88};
        set.expect(WITHDRAW, withdraw);
        const BYTE scoreMoneySpent[12] = {0x8B, 0x44, 0x24, 0x04, 0x85, 0xC0, 0x74, 0x20, 0xF6, 0x80, 0x13, 0x01};
        set.expect(SCORE_MONEY_SPENT, scoreMoneySpent);
        const BYTE setPosition[12] = {0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x40, 0x53, 0x8B, 0xD9, 0x8B, 0x43, 0x04};
        set.expect(SET_POSITION, setPosition);
        const BYTE setOrientation[12] = {0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x58, 0x53, 0xD9, 0x45, 0x08, 0x8B, 0xD9};
        set.expect(SET_ORIENTATION, setOrientation);
        const BYTE clearRemovables[13] = {0xB8, 0x1B, 0x51, 0xB9, 0x00, 0xE8, 0x70, 0x69, 0x2A, 0x00, 0x83, 0xEC, 0x20};
        set.expect(CLEAR_REMOVABLES, clearRemovables);
        const BYTE moveObjectsAway[13] = {0xB8, 0xF0, 0x51, 0xB9, 0x00, 0xE8, 0x81, 0x5A, 0x2A, 0x00, 0x81, 0xEC, 0x28};
        set.expect(MOVE_OBJECTS_AWAY, moveObjectsAway);
        const BYTE clearTrees[13] = {0xB8, 0x29, 0x82, 0xB8, 0x00, 0xE8, 0x1C, 0x83, 0x3B, 0x00, 0x83, 0xEC, 0x5C};
        set.expect(CLEAR_TREES, clearTrees);
        const BYTE flattenTerrain[13] = {0xB8, 0x56, 0x82, 0xB8, 0x00, 0xE8, 0x2C, 0x82, 0x3B, 0x00, 0x81, 0xEC, 0x18};
        set.expect(FLATTEN_TERRAIN, flattenTerrain);
        const BYTE addToPathfindMap[10] = {0x6A, 0x00, 0x6A, 0x00, 0x6A, 0x01, 0xFF, 0x74, 0x24, 0x10};
        set.expect(ADD_TO_PATHFIND_MAP, addToPathfindMap);
        const BYTE gettingBuiltBehavior[12] = {0x56, 0x8B, 0xB1, 0x4C, 0x02, 0x00, 0x00, 0xEB, 0x12, 0x8D, 0x48, 0x0C};
        set.expect(GETTING_BUILT_BEHAVIOR, gettingBuiltBehavior);
        const BYTE addCommandPoints[12] = {0x56, 0x8B, 0xF1, 0x33, 0xC9, 0x38, 0x8E, 0xA0, 0x04, 0x00, 0x00, 0x75};
        set.expect(ADD_COMMAND_POINTS, addCommandPoints);
        const BYTE getArgument[12] = {0x8B, 0x41, 0x1C, 0x33, 0xD2, 0xEB, 0x0A, 0x3B, 0x54, 0x24, 0x04, 0x74};
        set.expect(GET_ARGUMENT, getArgument);
        const BYTE appendObjectId[12] = {0xE8, 0x94, 0xFF, 0xFF, 0xFF, 0x8B, 0x4C, 0x24, 0x04, 0x89, 0x48, 0x08};
        set.expect(APPEND_OBJECT_ID, appendObjectId);
        const BYTE commandAvailability[13] = {0xB8, 0x1E, 0xC4, 0xBA, 0x00, 0xE8, 0xB3, 0xA7, 0x0F, 0x00, 0x83, 0xEC, 0x5C};
        set.expect(COMMAND_AVAILABILITY, commandAvailability);
        const BYTE setMouseCursor[9] = {0x56, 0x8B, 0xF1, 0x8B, 0x0D, 0xE0, 0x36, 0xDE, 0x00};
        set.expect(SET_MOUSE_CURSOR, setMouseCursor);
        // mov [esi + 0x800], edi
        const BYTE placementCursor[6] = {0x89, 0xBE, 0x00, 0x08, 0x00, 0x00};
        set.expect(PLACEMENT_CURSOR, placementCursor);
        // push [esi + 0x800]: the cursor set again while the mouse moves
        const BYTE placementCursorRefresh[6] = {0xFF, 0xB6, 0x00, 0x08, 0x00, 0x00};
        set.expect(PLACEMENT_CURSOR_REFRESH, placementCursorRefresh);
        const BYTE selectedObject[4] = {0x85, 0xC9, 0x74, 0x15};
        set.expect(SELECTED_OBJECT, selectedObject);
        set.expectSlot(IN_GAME_UI_VTABLE + PLACE_BUILD_AVAILABLE_SLOT, PLACE_BUILD_AVAILABLE);
        set.expectSlot(TERRAIN_LOGIC_VTABLE + GROUND_HEIGHT_SLOT, GROUND_HEIGHT);
        set.expectSlot(BUILD_ASSISTANT_VTABLE + IS_LOCATION_LEGAL_SLOT, IS_LOCATION_LEGAL_TO_BUILD);
        set.expectSlot(BUILD_ASSISTANT_VTABLE + CAN_MAKE_UNIT_SLOT, CAN_MAKE_UNIT);
        set.expectSlot(GETTING_BUILT_VTABLE + START_SELF_CONSTRUCTION_SLOT, START_SELF_CONSTRUCTION);
        set.expectSlot(GETTING_BUILT_VTABLE + SET_FIRST_CONSTRUCTION_SLOT, SET_FIRST_CONSTRUCTION);
        set.expectSlot(SPECIAL_POWER_MODULE_VTABLE + IS_READY_SLOT, IS_READY);
        // mov al, [esp + 4] / mov [ecx + 0x16], al / ret 4
        const BYTE setFirstConstruction[10] = {0x8A, 0x44, 0x24, 0x04, 0x88, 0x41, 0x16, 0xC2, 0x04, 0x00};
        set.expect(SET_FIRST_CONSTRUCTION, setFirstConstruction);
    }
}

bool applySpellbookBuildingPlacement() {

    BYTE *caveMemory = allocateCave();
    if (caveMemory == nullptr) {
        return false;
    }
    Cave cave(caveMemory);

    // edi is the builder
    const uintptr_t deadBuilder = cave.here();
    const BYTE testDead[7] = {0xF6, 0x87, 0x58, 0x04, 0x00, 0x00, 0x01}; // test byte [edi + 0x458], 1
    cave.emit(testDead);
    cave.jcc(JE, BUILDER_ACCEPT);
    const BYTE testSpellBookBuilder[10] = {0x8B, 0x4F, 0x04, 0xF6, 0x81, 0x17, 0x01, 0x00, 0x00, 0x08}; // mov ecx, [edi + 4] / test byte [ecx + 0x117], 8
    cave.emit(testSpellBookBuilder);
    cave.jcc(JNE, BUILDER_ACCEPT);
    cave.jmp(BUILDER_REFUSE);

    // esi is the command button, eax its command type
    const uintptr_t commandType = cave.here();
    const BYTE compareUnitBuild[3] = {0x83, 0xF8, 0x01}; // cmp eax, 1
    cave.emit(compareUnitBuild);
    cave.jcc(JE, COMMAND_TYPE_ACCEPT);
    const BYTE compareSpellBook[3] = {0x83, 0xF8, static_cast<BYTE>(SPELL_BOOK_COMMAND)}; // cmp eax, 0x26
    cave.emit(compareSpellBook);
    cave.jcc(JNE, COMMAND_TYPE_NEXT);
    const BYTE loadButton[2] = {0x8B, 0xCE}; // mov ecx, esi
    cave.emit(loadButton);
    cave.call(BUTTON_TEMPLATE);
    const BYTE testTemplate[2] = {0x85, 0xC0}; // test eax, eax
    cave.emit(testTemplate);
    cave.jcc(JE, COMMAND_TYPE_NEXT);
    cave.jmp(COMMAND_TYPE_ACCEPT);

    // esi is the command button
    const uintptr_t spellClick = cave.here();
    cave.emit8(0x56); // push esi
    cave.call(reinterpret_cast<uintptr_t>(&startPlacement));
    const BYTE testResult[2] = {0x84, 0xC0}; // test al, al
    cave.emit(testResult);
    cave.jcc(JNE, COMMAND_DONE);
    const BYTE loadMessageStream[6] = {0x8B, 0x0D, 0x98, 0x63, 0xDE, 0x00}; // mov ecx, [TheMessageStream]
    cave.emit(loadMessageStream);
    cave.jmp(SPELL_CLICK_RESUME);

    // eax is the builder's template
    const uintptr_t previewBuilder = cave.here();
    const BYTE testWallHub[7] = {0xF6, 0x80, 0x1B, 0x01, 0x00, 0x00, 0x10}; // test byte [eax + 0x11B], 0x10
    cave.emit(testWallHub);
    cave.jcc(JNE, PREVIEW_CONTINUE);
    const BYTE testSpellBook[7] = {0xF6, 0x80, 0x17, 0x01, 0x00, 0x00, 0x08}; // test byte [eax + 0x117], 8
    cave.emit(testSpellBook);
    cave.jcc(JNE, PREVIEW_CONTINUE);
    cave.jmp(PREVIEW_SKIP);

    // edi is the order, [ebp - 0x20] the builder
    const uintptr_t orderAppended = cave.here();
    const BYTE pushBuilderAndOrder[4] = {0xFF, 0x75, 0xE0, 0x57}; // push [ebp - 0x20] / push edi
    cave.emit(pushBuilderAndOrder);
    cave.call(reinterpret_cast<uintptr_t>(&appendSpellBook));
    const BYTE orderTail[9] = {0x8B, 0x7F, 0x10, 0x8B, 0x0D, 0x30, 0x48, 0xDE, 0x00}; // mov edi, [edi + 0x10] / mov ecx, [TheInGameUI]
    cave.emit(orderTail);
    cave.jmp(ORDER_RESUME);

    // esi is the order, [ebp - 0x14] the player who sent it
    const uintptr_t order = cave.here();
    const BYTE pushPlayerAndOrder[4] = {0xFF, 0x75, 0xEC, 0x56}; // push [ebp - 0x14] / push esi
    cave.emit(pushPlayerAndOrder);
    cave.call(reinterpret_cast<uintptr_t>(&handleOrder));
    cave.emit(testResult);
    cave.jcc(JNE, ORDER_DONE);
    const BYTE loadSelection[3] = {0x8B, 0x4D, 0xF0}; // mov ecx, [ebp - 0x10]
    cave.emit(loadSelection);
    cave.call(SELECTED_OBJECT);
    cave.jmp(ORDER_HANDLER_RESUME);

    // edi is GettingBuiltBehavior's interface, esi the building
    const uintptr_t selfCompletion = cave.here();
    const BYTE testFirstConstruction[4] = {0x80, 0x7F, 0x16, 0x00}; // cmp byte [edi + 0x16], 0
    cave.emit(testFirstConstruction);
    const size_t notFirst = forwardJcc(cave, JE);
    const BYTE testOwnBuilder[6] = {0x8B, 0x46, 0x7C, 0x3B, 0x46, 0x74}; // mov eax, [esi + 0x7C] / cmp eax, [esi + 0x74]
    cave.emit(testOwnBuilder);
    const size_t otherBuilder = forwardJcc(cave, JNE);
    const BYTE loadSite[2] = {0x8B, 0xCE}; // mov ecx, esi
    cave.emit(loadSite);
    cave.call(ADD_COMMAND_POINTS);
    cave.resolveJcc(notFirst, cave.here());
    cave.resolveJcc(otherBuilder, cave.here());
    cave.emit(loadSite);
    cave.call(ON_BUILD_COMPLETE);
    cave.jmp(SELF_COMPLETION_RESUME);

    static PatchSet set;
    set.reset();

    expectEngineCalls(set);

    // push eax / lea ecx, [ebp - 0x24] / push ecx / mov ecx, [TheControlBar] / push eax / push eax / push esi: the five arguments
    const BYTE availabilityArguments[14] = {0x50, 0x8D, 0x4D, 0xDC, 0x51, 0x8B, 0x0D, 0x44, 0x77, 0xDE, 0x00, 0x50, 0x50, 0x56};
    set.expect(AVAILABILITY_CALL - 14, availabilityArguments);
    const BYTE availabilityCall[5] = {0xE8, 0xBE, 0x13, 0x01, 0x00};
    set.redirectCall(AVAILABILITY_CALL, availabilityCall, reinterpret_cast<uintptr_t>(&spellAvailability));

    // test byte [edi + 0x458], 1 / jne BUILDER_REFUSE
    const BYTE deadBuilderTest[9] = {0xF6, 0x87, 0x58, 0x04, 0x00, 0x00, 0x01, 0x75, 0x35};
    set.hook(DEAD_BUILDER_TEST, deadBuilderTest, deadBuilder);
    // mov ecx, edi
    const BYTE builderAccept[2] = {0x8B, 0xCF};
    set.expect(BUILDER_ACCEPT, builderAccept);
    // push 3 / pop eax
    const BYTE builderRefuse[3] = {0x6A, 0x03, 0x58};
    set.expect(BUILDER_REFUSE, builderRefuse);

    // cmp eax, 1 / jne COMMAND_TYPE_NEXT
    const BYTE commandTypeTest[9] = {0x83, 0xF8, 0x01, 0x0F, 0x85, 0xCE, 0x00, 0x00, 0x00};
    set.hook(COMMAND_TYPE_TEST, commandTypeTest, commandType);
    // push [ebp + 0xC] / mov ecx, esi
    const BYTE commandTypeAccept[5] = {0xFF, 0x75, 0x0C, 0x8B, 0xCE};
    set.expect(COMMAND_TYPE_ACCEPT, commandTypeAccept);
    // inc [ebp - 8] / cmp [ebp - 8], 0x21
    const BYTE commandTypeNext[7] = {0xFF, 0x45, 0xF8, 0x83, 0x7D, 0xF8, 0x21};
    set.expect(COMMAND_TYPE_NEXT, commandTypeNext);

    set.hook(SPELL_CLICK, loadMessageStream, spellClick);
    // mov eax, [ecx] / mov edi, 0x456: the order that casts an untargeted spell
    const BYTE castOrder[7] = {0x8B, 0x01, 0xBF, 0x56, 0x04, 0x00, 0x00};
    set.expect(SPELL_CLICK_RESUME, castOrder);
    // xor eax, eax / inc eax / jmp
    const BYTE commandDone[4] = {0x33, 0xC0, 0x40, 0xE9};
    set.expect(COMMAND_DONE, commandDone);

    // test byte [eax + 0x11B], 0x10 / je PREVIEW_SKIP
    const BYTE previewBuilderTest[13] = {0xF6, 0x80, 0x1B, 0x01, 0x00, 0x00, 0x10, 0x0F, 0x84, 0xD1, 0x0F, 0x00, 0x00};
    set.hook(PREVIEW_BUILDER_TEST, previewBuilderTest, previewBuilder);
    // mov eax, [ebx + 0x53C]: the building being placed
    const BYTE previewContinue[6] = {0x8B, 0x83, 0x3C, 0x05, 0x00, 0x00};
    set.expect(PREVIEW_CONTINUE, previewContinue);
    const BYTE previewSkip[6] = {0x8B, 0x4D, 0xF4, 0x5F, 0x5E, 0x64};
    set.expect(PREVIEW_SKIP, previewSkip);

    // mov esi, [ebp - 0x1C] / mov edi, [ebp - 0x20]: the building and the builder
    const BYTE builderLoad[6] = {0x8B, 0x75, 0xE4, 0x8B, 0x7D, 0xE0};
    set.expect(ORDER_BUILDER_LOAD, builderLoad);
    // push 0x41A / call [eax + 0x48] / mov edi, eax: the order
    const BYTE orderCreate[10] = {0x68, 0x1A, 0x04, 0x00, 0x00, 0xFF, 0x50, 0x48, 0x8B, 0xF8};
    set.expect(ORDER_CREATE, orderCreate);
    set.hook(ORDER_APPENDED, orderTail, orderAppended);
    const BYTE orderResume[4] = {0x8B, 0x01, 0x53, 0x57};
    set.expect(ORDER_RESUME, orderResume);

    // mov ecx, [ebp - 0x10] / call SELECTED_OBJECT
    const BYTE orderHandler[8] = {0x8B, 0x4D, 0xF0, 0xE8, 0x08, 0xEA, 0xFF, 0xFF};
    set.hook(ORDER_HANDLER, orderHandler, order);
    // push ebx / mov ecx, esi / mov edi, eax
    const BYTE orderHandlerResume[5] = {0x53, 0x8B, 0xCE, 0x8B, 0xF8};
    set.expect(ORDER_HANDLER_RESUME, orderHandlerResume);
    // cmp [ebp - 0x10], ebx / je
    const BYTE orderDone[5] = {0x39, 0x5D, 0xF0, 0x0F, 0x84};
    set.expect(ORDER_DONE, orderDone);

    // mov ecx, esi / call ON_BUILD_COMPLETE
    const BYTE selfCompletionCall[7] = {0x8B, 0xCE, 0xE8, 0x00, 0x98, 0xE3, 0xFF};
    set.hook(SELF_COMPLETION, selfCompletionCall, selfCompletion);
    // mov eax, [edi] / mov ecx, edi / call [eax + 8]
    const BYTE selfCompletionResume[7] = {0x8B, 0x07, 0x8B, 0xCF, 0xFF, 0x50, 0x08};
    set.expect(SELF_COMPLETION_RESUME, selfCompletionResume);
    // mov byte [edi + 0x36], 0: the engine clears the flag after the completion
    const BYTE clearFirstConstruction[4] = {0xC6, 0x47, 0x36, 0x00};
    set.expect(FIRST_CONSTRUCTION_CLEAR, clearFirstConstruction);

    if (!commit(set, cave)) {
        VirtualFree(caveMemory, 0, MEM_RELEASE);
        return false;
    }

    return true;
}
