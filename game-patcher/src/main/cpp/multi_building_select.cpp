#include <windows.h>
#include <cstdint>

#include "game_memory.h"
#include "multi_building.h"
#include "multi_building_select.h"
#include "patch_set.h"

// Multi-building selection
//
// Problem: the key that selects every unit of the selected kind (E by default) leaves buildings out, and the game lets no more than one
// building into a selection, so units can only be queued in one building at a time.
// Fix: with only buildings of one kind selected, the key also selects the other buildings of that kind (on the screen, or across the
// map when there are none on the screen), and a unit queued or cancelled with such a selection is queued or cancelled in each of its
// buildings. Heroes and revives stay with the first building of the selection. Fortresses and camps, walls, wall hubs, wall towers and
// gates, build plots and expansion pads are never selected this way (multi_building.h), nor are buildings under construction; one the
// key started from is dropped once it has found finished ones.
//
// Selecting: the key's callback (0x006A27F9, run by InGameUI::selectMatchingAcrossRegion 0x006A43FE for the drawables in the region)
// only takes what Object::isMassSelectable (0x006937C0) accepts, which refuses every structure. Its call goes through matchSelectable,
// which also takes a building when everything selected is a building of its kind. The callback sends what it selected in
// MSG_CREATE_SELECTED_GROUP_NO_SOUND, and the logic adds each object with GameLogic::selectObject (0x00625685), which refuses a
// structure unless it starts a new selection. Its call goes through logicSelectable, which also takes a building when the player's
// selection holds only buildings of its kind. When the key has selected buildings and the selection also holds buildings of the
// kind still under construction (the one it started from), those are dropped: after both passes (0x006A461A) dropConstructionSites
// deselects them and sends the finished ones as a new selection, in place of the callback's message. Upgrades, cancelled upgrades
// and rally points already reach the whole selection (AIGroup::doObjectUpgrade 0x0076FBFB and its cancel 0x0076FC86, the client's
// MSG_SET_RALLY_POINT for each selected drawable at 0x0081F58E), and queueUpgrade (0x008A0FDA) refuses a player upgrade the player
// already has or researches, so that one is queued once.
//
// Production: MSG_QUEUE_UNIT_CREATE and MSG_CANCEL_UNIT_CREATE name no building; the logic dispatcher's cases (0x0077A764, 0x0077A844)
// run them on the first object of the player's selection (0x00779A21). The queue case is hooked after it has read the order, the
// cancel case at its start. When that first object is such a building, a unit is queued (cancelled) in each building of its kind in the
// selection that is not under construction; queueCreateUnit checks the cost, the queue and the limits for each. A hero or a revive goes
// to the first of those buildings, anything else to the first object as before.
//
// The logic side reads logic state only (the selection, templates, status bits), walked in the selection's order, the same on every
// machine; the client side only decides what the player's selection orders say.

using namespace patching;
using namespace multi_building;

namespace {

    constexpr uintptr_t MATCH_OBJECT = 0x006A281E;
    constexpr uintptr_t MATCH_TESTS = 0x006A2940;
    constexpr uintptr_t MATCH_CALL = 0x006A2955;
    constexpr uintptr_t MATCH_RESULT = 0x006A295A;
    // selectMatchingAcrossRegion after both passes: when it selected something, it sends the new drawables' objects in
    // MSG_CREATE_SELECTED_GROUP_NO_SOUND (0x006A4620); its cleanup follows (0x006A4666)
    constexpr uintptr_t MATCH_MESSAGE = 0x006A461A;
    constexpr uintptr_t MATCH_MESSAGE_BUILD = 0x006A4620;
    constexpr uintptr_t MATCH_DONE = 0x006A4666;
    // GameLogic::deselectObject asking InGameUI to deselect a drawable (+ 0x10C)
    constexpr uintptr_t DESELECT_DRAWABLE_CALL = 0x006257DC;
    constexpr uintptr_t SELECT_OBJECT = 0x00625685;
    constexpr uintptr_t SELECT_OBJECT_CALL = 0x00625696;
    constexpr uintptr_t SELECT_OBJECT_RESULT = 0x0062569B;
    constexpr uintptr_t QUEUE_CASE = 0x0077A764;
    constexpr uintptr_t QUEUE_HOOK = 0x0077A7F9;
    constexpr uintptr_t QUEUE_TAIL = 0x0077A800;
    constexpr uintptr_t CANCEL_CASE = 0x0077A844;
    constexpr uintptr_t CANCEL_TAIL = 0x0077A84C;
    constexpr uintptr_t QUEUE_CASE_SLOT = 0x0077D0AF;
    constexpr uintptr_t CANCEL_CASE_SLOT = 0x0077D0B3;
    // the dispatcher's shared break (it releases the selection group) and its return
    constexpr uintptr_t DISPATCH_BREAK = 0x0077CFE6;
    constexpr uintptr_t DISPATCH_RETURN = 0x0077D076;

    // thiscall(GameLogic, ObjectID), ret 4
    constexpr uintptr_t FIND_OBJECT_BY_ID = 0x00449681;
    constexpr uintptr_t GET_CONTROLLING_PLAYER = 0x0068B678;
    // thiscall(PlayerList, mask *), ret 4: the first player in the mask, which it takes out of the mask
    constexpr uintptr_t EACH_PLAYER_FROM_MASK = 0x006A85EE;
    // thiscall(object, secondary), ret 4: the object's production interface
    constexpr uintptr_t PRODUCTION_INTERFACE = 0x0068C327;
    // thiscall(group): the object of its first member, as the dispatcher's cases ask it
    constexpr uintptr_t GROUP_FIRST_OBJECT = 0x00779A21;
    // thiscall(message, index), ret 4: the argument's value
    constexpr uintptr_t GET_ARGUMENT = 0x00710C9E;
    // thiscall(ThingFactory, id), ret 4
    constexpr uintptr_t FIND_TEMPLATE_BY_ID = 0x006CFE6C;
    // thiscall(message, value), ret 4
    constexpr uintptr_t APPEND_BOOLEAN = 0x00711104;
    constexpr uintptr_t APPEND_OBJECT_ID = 0x0071111A;
    // Player::getCurrentSelectionAsAIGroup: the selection is a team at Player + 0x750
    constexpr uintptr_t SELECTION_AS_GROUP = 0x006AAB85;
    // the team's object cache, rebuilt from its ids at + 4 .. + 8
    constexpr uintptr_t TEAM_OBJECTS = 0x008DB078;
    // AIGroup::doObjectUpgrade walking the group's members, the list at + 4
    constexpr uintptr_t GROUP_MEMBERS_WALK = 0x0076FC0A;

    constexpr uintptr_t THE_GAME_LOGIC = 0x00DE412C;
    constexpr uintptr_t THE_PLAYER_LIST = 0x00DE4928;
    constexpr uintptr_t THE_THING_FACTORY = 0x00DE4A40;
    constexpr uintptr_t EMPTY_ASCII_STRING = 0x00DC62B8;
    constexpr uintptr_t THE_MESSAGE_STREAM = 0x00DE6398;

    constexpr uint32_t PLAYER_SELECTION = 0x750;
    constexpr uint32_t TEAM_IDS_BEGIN = 0x04;
    constexpr uint32_t TEAM_IDS_END = 0x08;
    constexpr uint32_t GROUP_MEMBERS = 0x04;
    constexpr uint32_t REQUEST_UNIQUE_ID_SLOT = 0x08;
    constexpr uint32_t CANCEL_UNIT_SLOT = 0x14;
    constexpr uint32_t QUEUE_CREATE_UNIT_SLOT = 0x20;
    constexpr uint32_t CANCEL_REVIVE_SLOT = 0x30;
    constexpr uint32_t APPEND_MESSAGE_SLOT = 0x48;
    constexpr uint32_t DESELECT_DRAWABLE_SLOT = 0x10C;
    constexpr uint32_t OBJECT_ID = 0x74;
    constexpr uint32_t MSG_CREATE_SELECTED_GROUP_NO_SOUND = 0x3EA;
    constexpr size_t MAX_DROPPED_SELECTION = 512;
    constexpr BYTE JLE = 0x8E;

    typedef void *(__fastcall *FindObjectById)(void *logic, void *, uint32_t id);
    typedef const void *(__fastcall *ObjectPlayer)(const void *object, void *);
    typedef const uint8_t *(__fastcall *EachPlayerFromMask)(void *list, void *, uint32_t *mask);
    typedef void *(__fastcall *ProductionInterface)(const void *object, void *, uint32_t secondary);
    typedef const void *(__fastcall *GroupFirstObject)(const void *group, void *);
    typedef const void *(__fastcall *GetArgument)(void *message, void *, uint32_t index);
    typedef const uint8_t *(__fastcall *FindTemplateById)(void *factory, void *, uint32_t id);
    typedef uint32_t (__fastcall *RequestUniqueId)(void *production, void *);
    typedef bool (__fastcall *QueueCreateUnit)(void *production, void *, const uint8_t *thingTemplate, int32_t reviveIndex, uint32_t id,
                                               int32_t slot, uint32_t five, const void *name, uint32_t flag);
    typedef void (__fastcall *CancelUnit)(void *production, void *, const uint8_t *thingTemplate, uint32_t all);
    typedef void (__fastcall *CancelRevive)(void *production, void *, int32_t reviveIndex);
    typedef void *(__fastcall *AppendMessage)(void *stream, void *, uint32_t type);
    typedef void (__fastcall *AppendArgument)(void *message, void *, uint32_t value);
    typedef void (__fastcall *DeselectDrawable)(void *ui, void *, void *drawable);

    bool massSelectable(const void *object) {
        return reinterpret_cast<ObjectTest>(IS_MASS_SELECTABLE)(object, nullptr);
    }

    bool sameBuilding(const void *object, const void *building) {
        return isGroupBuilding(object) && sameKind(object, building);
    }

    // the key's callback: also a building when everything selected is a building of its kind
    bool __fastcall matchSelectable(const void *object) {
        if (massSelectable(object)) {
            return true;
        }
        if (!isGroupBuilding(object) || underConstruction(object)) {
            return false;
        }
        const uint8_t *head = selectedDrawables();
        for (const uint8_t *node = nextNode(head); node != head; node = nextNode(node)) {
            if (!sameBuilding(objectOf(nodeValue(node)), object)) {
                return false;
            }
        }
        return true;
    }

    // after the key's passes: with only buildings of one kind selected, some finished and some under construction, deselects those
    // under construction and sends the finished ones, oldest first, as a new selection; false leaves the callback's message to it
    bool __stdcall dropConstructionSites() {
        void *finished[MAX_DROPPED_SELECTION];
        void *building[MAX_DROPPED_SELECTION];
        size_t finishedCount = 0;
        size_t buildingCount = 0;
        const void *kind = nullptr;
        const uint8_t *head = selectedDrawables();
        for (const uint8_t *node = nextNode(head); node != head; node = nextNode(node)) {
            void *drawable = nodeValue(node);
            const void *object = objectOf(drawable);
            if (kind == nullptr) {
                kind = object;
            }
            if (!sameBuilding(object, kind) || finishedCount + buildingCount == MAX_DROPPED_SELECTION) {
                return false;
            }
            if (underConstruction(object)) {
                building[buildingCount++] = drawable;
            } else {
                finished[finishedCount++] = drawable;
            }
        }
        if (finishedCount == 0 || buildingCount == 0) {
            return false;
        }
        void *ui = read<void *>(THE_IN_GAME_UI);
        for (size_t i = 0; i < buildingCount; i++) {
            slot<DeselectDrawable>(ui, DESELECT_DRAWABLE_SLOT)(ui, nullptr, building[i]);
        }
        void *stream = read<void *>(THE_MESSAGE_STREAM);
        void *message = slot<AppendMessage>(stream, APPEND_MESSAGE_SLOT)(stream, nullptr, MSG_CREATE_SELECTED_GROUP_NO_SOUND);
        reinterpret_cast<AppendArgument>(APPEND_BOOLEAN)(message, nullptr, 1);
        for (size_t i = finishedCount; i > 0; i--) {
            const uint32_t id = field<uint32_t>(objectOf(finished[i - 1]), OBJECT_ID);
            reinterpret_cast<AppendArgument>(APPEND_OBJECT_ID)(message, nullptr, id);
        }
        return true;
    }

    // GameLogic::selectObject: also a building when the player's selection holds only buildings of its kind
    bool __fastcall logicSelectable(const void *object, const uint32_t playerMask) {
        if (massSelectable(object)) {
            return true;
        }
        if (!isGroupBuilding(object) || underConstruction(object)) {
            return false;
        }
        uint32_t mask = playerMask;
        const uint8_t *player = reinterpret_cast<EachPlayerFromMask>(EACH_PLAYER_FROM_MASK)(read<void *>(THE_PLAYER_LIST), nullptr, &mask);
        if (player == nullptr) {
            return false;
        }
        const uint8_t *selection = field<const uint8_t *>(player, PLAYER_SELECTION);
        if (selection == nullptr) {
            return true;
        }
        const auto *end = field<const uint32_t *>(selection, TEAM_IDS_END);
        for (const auto *id = field<const uint32_t *>(selection, TEAM_IDS_BEGIN); id != end; ++id) {
            const void *selected = reinterpret_cast<FindObjectById>(FIND_OBJECT_BY_ID)(read<void *>(THE_GAME_LOGIC), nullptr, *id);
            if (selected != nullptr && !sameBuilding(selected, object)) {
                return false;
            }
        }
        return true;
    }

    // the buildings of the first object's kind in the group that are not under construction, in the group's order
    template<typename Visit>
    void forEachBuilding(const void *group, const void *first, Visit visit) {
        const uint8_t *head = listHead(static_cast<const uint8_t *>(group) + GROUP_MEMBERS);
        for (const uint8_t *node = nextNode(head); node != head; node = nextNode(node)) {
            const void *member = nodeValue(node);
            if (sameBuilding(member, first) && !underConstruction(member)) {
                if (!visit(member)) {
                    return;
                }
            }
        }
    }

    // where a hero, a revive or a selection that is no such building goes: the first building of the first object's kind that is not
    // under construction, or else the first object
    const void *firstProducer(const void *group, const void *first) {
        if (!isGroupBuilding(first) || !underConstruction(first)) {
            return first;
        }
        const void *producer = first;
        forEachBuilding(group, first, [&producer](const void *building) {
            producer = building;
            return false;
        });
        return producer;
    }

    struct Order {
        const uint8_t *thingTemplate;
        int32_t reviveIndex;
        int32_t slot;
        uint32_t five;
        uint32_t secondary;
    };

    // the queue case's own steps from 0x0077A7F9 on
    void queueIn(const void *producer, const Order &order) {
        const auto production = reinterpret_cast<ProductionInterface>(PRODUCTION_INTERFACE);
        void *queue = order.secondary != 0 ? production(producer, nullptr, 1) : nullptr;
        if (queue == nullptr) {
            queue = production(producer, nullptr, 0);
        }
        if (queue == nullptr) {
            return;
        }
        const uint32_t id = slot<RequestUniqueId>(queue, REQUEST_UNIQUE_ID_SLOT)(queue, nullptr);
        slot<QueueCreateUnit>(queue, QUEUE_CREATE_UNIT_SLOT)(queue, nullptr, order.thingTemplate, order.reviveIndex, id, order.slot,
                                                             order.five, reinterpret_cast<const void *>(EMPTY_ASCII_STRING), 0);
    }

    void __stdcall onQueue(const void *group, const void *first, const uint8_t *thingTemplate, const int32_t reviveIndex,
                           const int32_t slot, const uint32_t five, const uint32_t secondary) {
        const Order order = {thingTemplate, reviveIndex, slot, five, secondary};
        if (thingTemplate == nullptr || isHero(thingTemplate) || !isGroupBuilding(first)) {
            queueIn(firstProducer(group, first), order);
            return;
        }
        forEachBuilding(group, first, [&order](const void *building) {
            queueIn(building, order);
            return true;
        });
    }

    enum CancelExit : uint32_t {
        CANCEL_BREAK = 0,
        CANCEL_RETURN = 1
    };

    void cancelIn(const void *producer, const uint8_t *thingTemplate, const uint32_t all) {
        void *queue = reinterpret_cast<ProductionInterface>(PRODUCTION_INTERFACE)(producer, nullptr, 0);
        if (queue != nullptr) {
            slot<CancelUnit>(queue, CANCEL_UNIT_SLOT)(queue, nullptr, thingTemplate, all);
        }
    }

    // the cancel case, from 0x0077A844 on: how it ends (the shared break, or the bare return the stock case takes when its first object
    // has no production)
    uint32_t __stdcall onCancel(const void *group, const void *player, void *message) {
        const void *first = reinterpret_cast<GroupFirstObject>(GROUP_FIRST_OBJECT)(group, nullptr);
        const auto controllingPlayer = reinterpret_cast<ObjectPlayer>(GET_CONTROLLING_PLAYER);
        if (first == nullptr || controllingPlayer(first, nullptr) != player) {
            return CANCEL_BREAK;
        }
        const auto production = reinterpret_cast<ProductionInterface>(PRODUCTION_INTERFACE);
        if (production(first, nullptr, 0) == nullptr) {
            return CANCEL_RETURN;
        }
        const auto argument = reinterpret_cast<GetArgument>(GET_ARGUMENT);
        if (*static_cast<const uint8_t *>(argument(message, nullptr, 0)) != 0) {
            const int32_t reviveIndex = *static_cast<const int32_t *>(argument(message, nullptr, 1));
            void *queue = production(firstProducer(group, first), nullptr, 0);
            if (queue != nullptr) {
                slot<CancelRevive>(queue, CANCEL_REVIVE_SLOT)(queue, nullptr, reviveIndex);
            }
            return CANCEL_BREAK;
        }
        const uint16_t templateId = *static_cast<const uint16_t *>(argument(message, nullptr, 1));
        const uint8_t *thingTemplate = reinterpret_cast<FindTemplateById>(FIND_TEMPLATE_BY_ID)(read<void *>(THE_THING_FACTORY), nullptr, templateId);
        const uint32_t all = *static_cast<const uint8_t *>(argument(message, nullptr, 2));
        if (thingTemplate == nullptr || isHero(thingTemplate) || !isGroupBuilding(first)) {
            cancelIn(firstProducer(group, first), thingTemplate, all);
            return CANCEL_BREAK;
        }
        forEachBuilding(group, first, [&](const void *building) {
            if (controllingPlayer(building, nullptr) == player) {
                cancelIn(building, thingTemplate, all);
            }
            return true;
        });
        return CANCEL_BREAK;
    }
}

bool applyMultiBuildingSelect() {

    BYTE *caveMemory = allocateCave();
    if (caveMemory == nullptr) {
        return false;
    }

    Cave cave(caveMemory);

    // in place of the call to isMassSelectable in GameLogic::selectObject: logicSelectable(object, the player mask at [ebp + 0x10])
    const uintptr_t selectShim = cave.here();
    const BYTE playerMask[3] = {0x8B, 0x55, 0x10}; // mov edx, [ebp + 0x10]
    cave.emit(playerMask);
    cave.jmp(reinterpret_cast<uintptr_t>(&logicSelectable));

    // after the key's passes: dropConstructionSites(), else the stock "anything selected?" test and message
    const uintptr_t matchMessage = cave.here();
    cave.call(reinterpret_cast<uintptr_t>(&dropConstructionSites));
    const BYTE dropped[2] = {0x84, 0xC0}; // test al, al
    cave.emit(dropped);
    cave.jcc(JNE, MATCH_DONE);
    const BYTE anythingSelected[4] = {0x83, 0x7D, 0xF0, 0x00}; // cmp dword [ebp - 0x10], 0
    cave.emit(anythingSelected);
    cave.jcc(JLE, MATCH_DONE);
    cave.jmp(MATCH_MESSAGE_BUILD);

    // the queue case once it has read the order: onQueue(group, first, template, revive index, slot, five, secondary)
    const uintptr_t queue = cave.here();
    const BYTE queueArguments[22] = {
        0x0F, 0xB6, 0xC0, // movzx eax, al: secondary
        0x50, // push eax
        0x0F, 0xB6, 0x4D, 0xD8, // movzx ecx, byte [ebp - 0x28]: five
        0x51, // push ecx
        0x57, // push edi: the slot
        0xFF, 0x75, 0x0C, // push [ebp + 0xC]: the revive index
        0xFF, 0x75, 0xE8, // push [ebp - 0x18]: the template
        0xFF, 0x75, 0x08, // push [ebp + 8]: the first object
        0xFF, 0x75, 0xF0 // push [ebp - 0x10]: the selection group
    };
    cave.emit(queueArguments);
    cave.call(reinterpret_cast<uintptr_t>(&onQueue));
    cave.jmp(DISPATCH_BREAK);

    // the cancel case: onCancel(group, player, message), then the exit it names
    const uintptr_t cancel = cave.here();
    const BYTE cancelArguments[7] = {
        0x56, // push esi: the message
        0xFF, 0x75, 0xEC, // push [ebp - 0x14]: the player
        0xFF, 0x75, 0xF0 // push [ebp - 0x10]: the selection group
    };
    cave.emit(cancelArguments);
    cave.call(reinterpret_cast<uintptr_t>(&onCancel));
    const BYTE cancelResult[2] = {0x85, 0xC0}; // test eax, eax
    cave.emit(cancelResult);
    cave.jcc(JNE, DISPATCH_RETURN);
    cave.jmp(DISPATCH_BREAK);

    static PatchSet set;
    set.reset();

    expectBuildingCalls(set);
    expectSelectionWalk(set);

    // mov esi, [eax + 0xFC]: the callback's object
    const BYTE matchObject[6] = {0x8B, 0xB0, 0xFC, 0x00, 0x00, 0x00};
    set.expect(MATCH_OBJECT, matchObject);
    // mov ecx, esi / call the drawable getter / cmp [eax + 0x43C], bl: already selected / jne skip / mov ecx, esi
    const BYTE matchTests[21] = {
        0x8B, 0xCE, 0xE8, 0xCC, 0xB6, 0x06, 0x00, 0x38, 0x98, 0x3C, 0x04, 0x00, 0x00, 0x0F, 0x85, 0xF0, 0x00, 0x00, 0x00, 0x8B, 0xCE
    };
    set.expect(MATCH_TESTS, matchTests);
    const BYTE matchCall[5] = {0xE8, 0x66, 0x0E, 0xFF, 0xFF};
    set.redirectCall(MATCH_CALL, matchCall, reinterpret_cast<uintptr_t>(&matchSelectable));
    // test al, al / je skip
    const BYTE matchResult[8] = {0x84, 0xC0, 0x0F, 0x84, 0xE1, 0x00, 0x00, 0x00};
    set.expect(MATCH_RESULT, matchResult);

    // cmp dword [ebp - 0x10], 0: what the passes selected / jle the cleanup
    const BYTE matchMessage6[6] = {0x83, 0x7D, 0xF0, 0x00, 0x7E, 0x46};
    set.hook(MATCH_MESSAGE, matchMessage6, matchMessage);
    // mov ecx, [TheMessageStream] / mov eax, [ecx] / push 0x3EA / call [eax + 0x48] / mov edi, eax / push 0 / mov ecx, edi /
    // call appendBoolean / ... / push [eax + 0x74]: the object's id / mov ecx, edi / call appendObjectId
    const BYTE matchMessageBuild[70] = {
        0x8B, 0x0D, 0x98, 0x63, 0xDE, 0x00, 0x8B, 0x01, 0x68, 0xEA, 0x03, 0x00, 0x00, 0xFF, 0x50, 0x48, 0x8B, 0xF8, 0x6A, 0x00,
        0x8B, 0xCF, 0xE8, 0xC9, 0xCA, 0x06, 0x00, 0x8B, 0x45, 0xD8, 0x8B, 0x30, 0x3B, 0xF0, 0x74, 0x22, 0x8B, 0x46, 0x08, 0x85,
        0xC0, 0x74, 0x14, 0x8B, 0x80, 0xFC, 0x00, 0x00, 0x00, 0x85, 0xC0, 0x74, 0x0A, 0xFF, 0x70, 0x74, 0x8B, 0xCF, 0xE8, 0xBB,
        0xCA, 0x06, 0x00, 0x8B, 0x36, 0x3B, 0x75, 0xD8, 0x75, 0xDE
    };
    set.expectBytes(MATCH_MESSAGE_BUILD, matchMessageBuild);
    // mov ecx, [TheInGameUI] / mov edx, [ecx] / push eax: the drawable / call [edx + 0x10C]
    const BYTE deselectDrawable[15] = {0x8B, 0x0D, 0x30, 0x48, 0xDE, 0x00, 0x8B, 0x11, 0x50, 0xFF, 0x92, 0x0C, 0x01, 0x00, 0x00};
    set.expect(DESELECT_DRAWABLE_CALL, deselectDrawable);
    // call / mov cl, [esp + 4] / mov [eax + 8], cl: appendBoolean; call / mov ecx, [esp + 4] / mov [eax + 8], ecx: appendObjectId
    const BYTE appendBoolean[12] = {0xE8, 0xAA, 0xFF, 0xFF, 0xFF, 0x8A, 0x4C, 0x24, 0x04, 0x88, 0x48, 0x08};
    set.expect(APPEND_BOOLEAN, appendBoolean);
    const BYTE appendObjectId[12] = {0xE8, 0x94, 0xFF, 0xFF, 0xFF, 0x8B, 0x4C, 0x24, 0x04, 0x89, 0x48, 0x08};
    set.expect(APPEND_OBJECT_ID, appendObjectId);

    // push ebp / mov ebp, esp / push edi / mov edi, [ebp + 8]: the object / test edi, edi / je / mov ecx, edi
    const BYTE selectObject[17] = {0x55, 0x8B, 0xEC, 0x57, 0x8B, 0x7D, 0x08, 0x85, 0xFF, 0x0F, 0x84, 0xC0, 0x00, 0x00, 0x00, 0x8B, 0xCF};
    set.expect(SELECT_OBJECT, selectObject);
    const BYTE selectObjectCall[5] = {0xE8, 0x25, 0xE1, 0x06, 0x00};
    set.redirectCall(SELECT_OBJECT_CALL, selectObjectCall, selectShim);
    // test al, al / jne / cmp [ebp + 0xC], al: a new selection / je refuse / cmp dword [ebp + 0x10], 0: the player mask
    const BYTE selectObjectResult[17] = {0x84, 0xC0, 0x75, 0x09, 0x38, 0x45, 0x0C, 0x0F, 0x84, 0xAC, 0x00, 0x00, 0x00, 0x83, 0x7D, 0x10, 0x00};
    set.expect(SELECT_OBJECT_RESULT, selectObjectResult);

    // mov ecx, [ecx + 0x750]: the selection / test ecx, ecx / je / jmp the team's group fill
    const BYTE selectionAsGroup[10] = {0x8B, 0x89, 0x50, 0x07, 0x00, 0x00, 0x85, 0xC9, 0x74, 0x05};
    set.expect(SELECTION_AS_GROUP, selectionAsGroup);
    // mov esi, [edi + 4]: the first id / jmp / push [esi] / mov ecx, [TheGameLogic] / call findObjectById / ...
    const BYTE teamObjects[18] = {0x8B, 0x77, 0x04, 0xEB, 0x22, 0xFF, 0x36, 0x8B, 0x0D, 0x2C, 0x41, 0xDE, 0x00, 0xE8, 0xF7, 0xE5, 0xB6, 0xFF};
    set.expect(TEAM_OBJECTS, teamObjects);
    // add esi, 4 / cmp esi, [edi + 8]: the end of the ids / jne
    const BYTE teamObjectsEnd[7] = {0x83, 0xC6, 0x04, 0x3B, 0x77, 0x08, 0x75};
    set.expect(TEAM_OBJECTS + 0x24, teamObjectsEnd);
    // mov eax, [ecx + 4]: the member list / push esi / mov esi, [eax]: its first node / cmp esi, eax
    const BYTE groupMembers[8] = {0x8B, 0x41, 0x04, 0x56, 0x8B, 0x30, 0x3B, 0xF0};
    set.expect(GROUP_MEMBERS_WALK, groupMembers);
    // mov edi, [esi + 8]: a member
    const BYTE groupMember[3] = {0x8B, 0x7E, 0x08};
    set.expect(GROUP_MEMBERS_WALK + 0x0B, groupMember);

    // cmp dword [esp + 4], 0 / je / lea eax, [esp + 4] / push eax
    const BYTE findObjectById[12] = {0x83, 0x7C, 0x24, 0x04, 0x00, 0x74, 0x14, 0x8D, 0x44, 0x24, 0x04, 0x50};
    set.expect(FIND_OBJECT_BY_ID, findObjectById);
    // mov ecx, [ecx + 0x31C] / test ecx, ecx / je
    const BYTE controllingPlayer[10] = {0x8B, 0x89, 0x1C, 0x03, 0x00, 0x00, 0x85, 0xC9, 0x74, 0x05};
    set.expect(GET_CONTROLLING_PLAYER, controllingPlayer);
    // mov edx, [esp + 4]: the mask / push ebx / push esi / push edi / mov edi, ecx
    const BYTE eachPlayerFromMask[9] = {0x8B, 0x54, 0x24, 0x04, 0x53, 0x56, 0x57, 0x8B, 0xF9};
    set.expect(EACH_PLAYER_FROM_MASK, eachPlayerFromMask);
    // push esi / mov esi, [ecx + 0x24C]: the modules / push edi
    const BYTE productionInterface[8] = {0x56, 0x8B, 0xB1, 0x4C, 0x02, 0x00, 0x00, 0x57};
    set.expect(PRODUCTION_INTERFACE, productionInterface);
    // test ecx, ecx / je / call the ids / mov eax, [eax] / push [eax] / mov ecx, [TheGameLogic] / call findObjectById / ret
    const BYTE groupFirstObject[25] = {
        0x85, 0xC9, 0x74, 0x15, 0xE8, 0x0C, 0x80, 0xFF, 0xFF, 0x8B, 0x00, 0xFF, 0x30, 0x8B, 0x0D, 0x2C, 0x41, 0xDE, 0x00, 0xE8,
        0x48, 0xFC, 0xCC, 0xFF, 0xC3
    };
    set.expectBytes(GROUP_FIRST_OBJECT, groupFirstObject);
    // mov eax, [ecx + 0x1C] / xor edx, edx / jmp / cmp edx, [esp + 4]
    const BYTE getArgument[11] = {0x8B, 0x41, 0x1C, 0x33, 0xD2, 0xEB, 0x0A, 0x3B, 0x54, 0x24, 0x04};
    set.expect(GET_ARGUMENT, getArgument);
    // mov eax, [ecx + 0xC] / jmp / mov cx, [eax + 0x5E8] / cmp cx, [esp + 4]
    const BYTE findTemplateById[16] = {0x8B, 0x41, 0x0C, 0xEB, 0x14, 0x66, 0x8B, 0x88, 0xE8, 0x05, 0x00, 0x00, 0x66, 0x3B, 0x4C, 0x24};
    set.expect(FIND_TEMPLATE_BY_ID, findTemplateById);

    set.expectSlot(QUEUE_CASE_SLOT, QUEUE_CASE);
    set.expectSlot(CANCEL_CASE_SLOT, CANCEL_CASE);
    // the queue case up to the hook: the first object into [ebp + 8], the revive flag, index or template into [ebp + 0xC] /
    // [ebp - 0x18], the slot into edi, five into [ebp - 0x28], secondary into al, and the tests for nothing to make
    const BYTE queueCase[149] = {
        0x8B, 0x4D, 0xF0, 0xE8, 0xB5, 0xF2, 0xFF, 0xFF, 0x53, 0x8B, 0xCE, 0x89, 0x45, 0x08, 0xE8, 0x27, 0x65, 0xF9, 0xFF, 0x38,
        0x18, 0x8B, 0xCE, 0x6A, 0x01, 0x74, 0x0F, 0xE8, 0x1A, 0x65, 0xF9, 0xFF, 0x8B, 0x00, 0x89, 0x45, 0x0C, 0x89, 0x5D, 0xE8,
        0xEB, 0x2F, 0x83, 0x4D, 0x0C, 0xFF, 0xE8, 0x07, 0x65, 0xF9, 0xFF, 0x66, 0x8B, 0x00, 0x8B, 0x0D, 0x40, 0x4A, 0xDE, 0x00,
        0x50, 0xE8, 0xC6, 0x56, 0xF5, 0xFF, 0x3B, 0xC3, 0x74, 0x0E, 0x8B, 0x48, 0x04, 0x3B, 0xCB, 0x74, 0x09, 0xE8, 0x3E, 0xB3,
        0xCE, 0xFF, 0xEB, 0x02, 0x33, 0xC0, 0x89, 0x45, 0xE8, 0x6A, 0x02, 0x8B, 0xCE, 0xE8, 0xD8, 0x64, 0xF9, 0xFF, 0x8B, 0x38,
        0x6A, 0x03, 0x8B, 0xCE, 0xE8, 0xCD, 0x64, 0xF9, 0xFF, 0x8A, 0x00, 0x6A, 0x04, 0x8B, 0xCE, 0x88, 0x45, 0xD8, 0xE8, 0xBF,
        0x64, 0xF9, 0xFF, 0x39, 0x5D, 0x08, 0x8A, 0x00, 0x0F, 0x84, 0xFC, 0x27, 0x00, 0x00, 0x39, 0x5D, 0xE8, 0x75, 0x0A, 0x83,
        0x7D, 0x0C, 0xFF, 0x0F, 0x84, 0xED, 0x27, 0x00, 0x00
    };
    set.expectBytes(QUEUE_CASE, queueCase);
    // cmp al, bl / je / mov ecx, [ebp + 8]
    const BYTE queueHook[7] = {0x3A, 0xC3, 0x74, 0x10, 0x8B, 0x4D, 0x08};
    set.hook(QUEUE_HOOK, queueHook, queue);
    // the steps queueIn repeats: the secondary queue or the first, requestUniqueUnitID (+ 8) and
    // queueCreateUnit(template, revive index, id, slot, five, "", 0) (+ 0x20)
    const BYTE queueTail[63] = {
        0x6A, 0x01, 0xE8, 0x20, 0x1B, 0xF1, 0xFF, 0x8B, 0xF0, 0x3B, 0xF3, 0x75, 0x13, 0x8B, 0x4D, 0x08, 0x53, 0xE8, 0x11, 0x1B,
        0xF1, 0xFF, 0x8B, 0xF0, 0x3B, 0xF3, 0x0F, 0x84, 0xC6, 0x27, 0x00, 0x00, 0x8B, 0x06, 0x8B, 0xCE, 0xFF, 0x50, 0x08, 0x8B,
        0x16, 0x53, 0x68, 0xB8, 0x62, 0xDC, 0x00, 0xFF, 0x75, 0xD8, 0x8B, 0xCE, 0x57, 0x50, 0xFF, 0x75, 0x0C, 0xFF, 0x75, 0xE8,
        0xFF, 0x52, 0x20
    };
    set.expectBytes(QUEUE_TAIL, queueTail);

    // mov ecx, [ebp - 0x10] / call the group's first object
    const BYTE cancelHook[8] = {0x8B, 0x4D, 0xF0, 0xE8, 0xD5, 0xF1, 0xFF, 0xFF};
    set.hook(CANCEL_CASE, cancelHook, cancel);
    // what onCancel repeats: the controlling player against [ebp - 0x14], the production interface (0), then for a revive (argument
    // 0) cancel revive (+ 0x30) with argument 1, else the template of argument 1 and cancelUnit(template, argument 2) (+ 0x14)
    const BYTE cancelTail[135] = {
        0x8B, 0xF8, 0x3B, 0xFB, 0x0F, 0x84, 0x90, 0x27, 0x00, 0x00, 0x8B, 0xCF, 0xE8, 0x1B, 0x0E, 0xF1, 0xFF, 0x3B, 0x45, 0xEC,
        0x0F, 0x85, 0x80, 0x27, 0x00, 0x00, 0x53, 0x8B, 0xCF, 0xE8, 0xB9, 0x1A, 0xF1, 0xFF, 0x8B, 0xF8, 0x3B, 0xFB, 0x0F, 0x84,
        0xFE, 0x27, 0x00, 0x00, 0x53, 0x8B, 0xCE, 0xE8, 0x1E, 0x64, 0xF9, 0xFF, 0x38, 0x18, 0x8B, 0xCE, 0x6A, 0x01, 0x74, 0x14,
        0xE8, 0x11, 0x64, 0xF9, 0xFF, 0x8B, 0x00, 0x8B, 0x17, 0x50, 0x8B, 0xCF, 0xFF, 0x52, 0x30, 0xE9, 0x4A, 0x27, 0x00, 0x00,
        0xE8, 0xFD, 0x63, 0xF9, 0xFF, 0x66, 0x8B, 0x00, 0x8B, 0x0D, 0x40, 0x4A, 0xDE, 0x00, 0x50, 0xE8, 0xBC, 0x55, 0xF5, 0xFF,
        0x6A, 0x02, 0x8B, 0xCE, 0x89, 0x45, 0x0C, 0xE8, 0xE2, 0x63, 0xF9, 0xFF, 0x8A, 0x00, 0x88, 0x45, 0x08, 0xFF, 0x75, 0x08,
        0x8B, 0x07, 0xFF, 0x75, 0x0C, 0x8B, 0xCF, 0xFF, 0x50, 0x14, 0xE9, 0x13, 0x27, 0x00, 0x00
    };
    set.expectBytes(CANCEL_TAIL, cancelTail);

    // cmp [ebp - 0x10], ebx: the selection group / je the return
    const BYTE dispatchBreak[9] = {0x39, 0x5D, 0xF0, 0x0F, 0x84, 0x87, 0x00, 0x00, 0x00};
    set.expect(DISPATCH_BREAK, dispatchBreak);
    // mov ecx, [ebp - 0xC] / pop edi / pop esi / mov fs:[0], ecx / pop ebx / leave / ret 8
    const BYTE dispatchReturn[17] = {0x8B, 0x4D, 0xF4, 0x5F, 0x5E, 0x64, 0x89, 0x0D, 0x00, 0x00, 0x00, 0x00, 0x5B, 0xC9, 0xC2, 0x08, 0x00};
    set.expect(DISPATCH_RETURN, dispatchReturn);

    if (!commit(set, cave)) {
        VirtualFree(caveMemory, 0, MEM_RELEASE);
        return false;
    }

    return true;
}
