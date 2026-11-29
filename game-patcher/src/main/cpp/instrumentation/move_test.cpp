#include <windows.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <vector>

#include "instrumentation/move_test.h"
#include "patch_set.h"
#include "patcher_folder.h"

// Move test (debug mode, with -movetest <scenario> on the game's command line; for the auto skirmish with its fixed seed)
//
// Gives the local player's battalions scripted move orders at fixed logic frames, follows them and then ends the game, so that two
// runs of the same build play the same orders in the same match. Each order goes the way a player's order does once the dispatcher
// (0x00779A3D) has the selection: a group from TheAI (0x0070042A), the units added (0x00770917), their temporary weapon locks
// released (0x0076FB64), and with the order queue on (GlobalData + 0x11CA) the orders manager (0x0075748C, the call the plain move
// 0x42F and the attack-move 0x430 make at 0x0077BB0F and 0x0077AAD7), then the group destroyed (0x006FFB68). Hooked right before the
// logic frame's command list is dispatched (0x0062E8DF), where a player's orders of that frame arrive.
//
// The units are picked from the logic's object hash: the local player's battalions (HORDE, with an AI, not contained), sorted by id.
// Their centre is the army's centre, the enemy battalions' centre the enemy's. The army's flanks lie across the line to the enemy: a
// battalion's flank position is its distance from the centre along that cross axis, and "behind the army" for a flank is FLANK_MARGIN
// beyond the army's widest point on the other flank, on open ground beside the battle rather than in the enemy. Scenarios, all
// ordered at START_FRAME:
//   single      the battalion farthest out on one flank moves behind the army on the other flank (one unit blocked by an army)
//   many        that flank's half of the battalions does the same (many units blocked by an army)
//   cancel      as many, CANCEL_DELAY frames later a new order back behind their own flank
//   attackmove  the half farthest from the army's centre attack-moves to the enemy's centre
//   single-edge as single, the goal only EDGE_MARGIN beyond the army's widest point: open, but with allied battalions right beside it
//   many-edge   as many, the same goal
//   single-inner as single with the second battalion from the flank's edge (with a low -pathlimit the outermost one gets no path: every
//               cell its search reaches is beside allied battalions)
// Lines in %TEMP%\bfme2-move-test.csv: the orders, every ordered unit's position once a second ("track") and at the end ("final", with
// its AI state); at END_FRAME the game is ended. Use it with -movelog for the pathfinder's side.

using namespace patching;

namespace {

    constexpr uintptr_t TICK = 0x0062E8DF;
    constexpr uintptr_t TICK_RESUME = 0x0062E8E5;
    constexpr uintptr_t COMMAND_LIST = 0x00DE639C;

    constexpr uintptr_t GAME_LOGIC = 0x00DE412C;
    constexpr uintptr_t THE_AI = 0x00DE4B40;
    constexpr uintptr_t PLAYER_LIST = 0x00DE4928;
    constexpr uintptr_t ORDERS_MANAGER = 0x00DE7860;
    constexpr uintptr_t GLOBAL_DATA = 0x00DE4364;

    constexpr uintptr_t CREATE_GROUP = 0x0070042A;
    constexpr uintptr_t GROUP_ADD = 0x00770917;
    constexpr uintptr_t DESTROY_GROUP = 0x006FFB68;
    constexpr uintptr_t RELEASE_WEAPON_LOCKS = 0x0076FB64;
    constexpr uintptr_t ORDER = 0x0075748C;
    constexpr uintptr_t CONTROLLING_PLAYER = 0x0068B678;
    constexpr uintptr_t RELATIONSHIP = 0x0068D7AB;
    constexpr uintptr_t CURRENT_STATE = 0x00660AC1;

    constexpr size_t LOGIC_FRAME = 0x40;
    constexpr size_t LOGIC_FIRST_BUCKET = 0xB8;
    constexpr size_t LOGIC_BUCKETS_END = 0xBC;
    constexpr size_t PLAYER_LIST_LOCAL = 0x10;
    constexpr size_t PLAYER_ORDER_MODE = 0x770;
    constexpr size_t ORDER_QUEUE = 0x11CA;
    constexpr size_t OBJECT_TEMPLATE = 0x04;
    constexpr size_t OBJECT_POSITION = 0x38;
    constexpr size_t OBJECT_ID = 0x74;
    constexpr size_t OBJECT_AI = 0x260;
    constexpr size_t OBJECT_CONTAINED_BY = 0x27C;
    constexpr size_t TEMPLATE_KINDS = 0x114;
    constexpr uint32_t KIND_HORDE = 0x2000;
    constexpr uint32_t ENEMIES = 0;
    constexpr uint32_t TEMPORARY_LOCK = 1;

    constexpr uint32_t START_FRAME = 15;
    constexpr uint32_t CANCEL_DELAY = 15;
    constexpr uint32_t TRACK_INTERVAL = 5;
    constexpr uint32_t END_FRAME = START_FRAME + 200;
    constexpr float FLANK_MARGIN = 150.0f;
    constexpr float EDGE_MARGIN = 40.0f;

    enum class Scenario { None, Single, Many, Cancel, AttackMove, SingleEdge, ManyEdge, SingleInner };

    struct Unit {
        uint32_t id;
        uint8_t *object;
        float x;
        float y;
        float distance;
    };

    struct Ordered {
        uint32_t id;
        float goalX;
        float goalY;
    };

    Scenario scenario = Scenario::None;
    const char *scenarioName = "";
    std::vector<Ordered> *ordered = nullptr;
    float cancelX = 0;
    float cancelY = 0;
    FILE *file = nullptr;
    bool failed = false;

    template<typename T>
    T read(const void *base, const size_t offset) {
        return *reinterpret_cast<const T *>(static_cast<const uint8_t *>(base) + offset);
    }

    void line(const uint32_t frame, const char *kind, const uint32_t id, const float x, const float y, const float goalX, const float goalY,
              const uint32_t state, const char *detail) {
        if (file == nullptr) {
            if (failed) {
                return;
            }
            wchar_t path[MAX_PATH];
            if (!tempFilePath(path, L"bfme2-move-test.csv") || _wfopen_s(&file, path, L"w") != 0 || file == nullptr) {
                failed = true;
                return;
            }
            fprintf(file, "frame,kind,scenario,object,x,y,goal_x,goal_y,state,detail\n");
        }
        fprintf(file, "%u,%s,%s,%u,%.1f,%.1f,%.1f,%.1f,%u,%s\n", frame, kind, scenarioName, id, x, y, goalX, goalY, state, detail);
        fflush(file);
    }

    uint8_t *localPlayer() {
        return read<uint8_t *>(*reinterpret_cast<uint8_t **>(PLAYER_LIST), PLAYER_LIST_LOCAL);
    }

    uint8_t *controllingPlayer(uint8_t *object) {
        return reinterpret_cast<uint8_t *(__thiscall *)(uint8_t *)>(CONTROLLING_PLAYER)(object);
    }

    bool isBattalion(const uint8_t *object) {
        const auto *thing = read<const uint8_t *>(object, OBJECT_TEMPLATE);
        return thing != nullptr && (read<uint32_t>(thing, TEMPLATE_KINDS) & KIND_HORDE) != 0 && read<const void *>(object, OBJECT_AI) != nullptr
            && read<const void *>(object, OBJECT_CONTAINED_BY) == nullptr;
    }

    uint8_t *findObject(const uint8_t *logic, const uint32_t id) {
        for (auto *bucket = read<uint8_t *const *>(logic, LOGIC_FIRST_BUCKET); bucket < read<uint8_t *const *>(logic, LOGIC_BUCKETS_END); bucket++) {
            for (const uint8_t *entry = *bucket; entry != nullptr; entry = read<const uint8_t *>(entry, 0)) {
                auto *object = read<uint8_t *>(entry, 8);
                if (object != nullptr && read<uint32_t>(object, OBJECT_ID) == id) {
                    return object;
                }
            }
        }
        return nullptr;
    }

    // The local player's battalions and the centre of the enemy battalions, in id order.
    void collect(const uint8_t *logic, std::vector<Unit> &own, float &enemyX, float &enemyY) {
        uint8_t *player = localPlayer();
        std::vector<Unit> others;
        for (auto *bucket = read<uint8_t *const *>(logic, LOGIC_FIRST_BUCKET); bucket < read<uint8_t *const *>(logic, LOGIC_BUCKETS_END); bucket++) {
            for (const uint8_t *entry = *bucket; entry != nullptr; entry = read<const uint8_t *>(entry, 0)) {
                auto *object = read<uint8_t *>(entry, 8);
                if (object == nullptr || !isBattalion(object)) {
                    continue;
                }
                const auto *position = reinterpret_cast<const float *>(object + OBJECT_POSITION);
                Unit unit = {read<uint32_t>(object, OBJECT_ID), object, position[0], position[1], 0};
                (controllingPlayer(object) == player ? own : others).push_back(unit);
            }
        }
        const auto byId = [](const Unit &a, const Unit &b) { return a.id < b.id; };
        std::sort(own.begin(), own.end(), byId);
        std::sort(others.begin(), others.end(), byId);
        enemyX = 0;
        enemyY = 0;
        uint32_t enemies = 0;
        const auto relationship = reinterpret_cast<uint32_t (__thiscall *)(uint8_t *, uint8_t *)>(RELATIONSHIP);
        for (const Unit &other : others) {
            if (!own.empty() && relationship(own.front().object, other.object) == ENEMIES) {
                enemyX += other.x;
                enemyY += other.y;
                enemies++;
            }
        }
        if (enemies > 0) {
            enemyX /= static_cast<float>(enemies);
            enemyY /= static_cast<float>(enemies);
        }
    }

    // The units farthest out along (axisX, axisY) from (x, y) first, the lower id first among equal positions.
    std::vector<Unit> outermostFirst(std::vector<Unit> units, const float x, const float y, const float axisX, const float axisY) {
        for (Unit &unit : units) {
            unit.distance = (unit.x - x) * axisX + (unit.y - y) * axisY;
        }
        std::stable_sort(units.begin(), units.end(), [](const Unit &a, const Unit &b) { return a.distance > b.distance; });
        return units;
    }

    // The units farthest from (x, y) first, the lower id first among equal distances.
    std::vector<Unit> farthestFirst(std::vector<Unit> units, const float x, const float y) {
        for (Unit &unit : units) {
            unit.distance = std::sqrt((unit.x - x) * (unit.x - x) + (unit.y - y) * (unit.y - y));
        }
        std::stable_sort(units.begin(), units.end(), [](const Unit &a, const Unit &b) { return a.distance > b.distance; });
        return units;
    }

    void order(const uint32_t frame, const std::vector<Unit> &units, const float x, const float y, const bool attack, const char *what) {
        if (units.empty()) {
            return;
        }
        uint8_t *player = localPlayer();
        if (read<uint8_t>(*reinterpret_cast<uint8_t **>(GLOBAL_DATA), ORDER_QUEUE) == 0 || player == nullptr) {
            line(frame, "skipped", 0, 0, 0, x, y, 0, "order queue off or no local player");
            return;
        }
        void *ai = *reinterpret_cast<void **>(THE_AI);
        auto *group = reinterpret_cast<uint8_t *(__thiscall *)(void *)>(CREATE_GROUP)(ai);
        const auto add = reinterpret_cast<void (__thiscall *)(uint8_t *, uint8_t *)>(GROUP_ADD);
        for (const Unit &unit : units) {
            add(group, unit.object);
            line(frame, "order", unit.id, unit.x, unit.y, x, y, 0, what);
            const auto known = std::find_if(ordered->begin(), ordered->end(), [&](const Ordered &o) { return o.id == unit.id; });
            if (known != ordered->end()) {
                known->goalX = x;
                known->goalY = y;
            } else {
                ordered->push_back({unit.id, x, y});
            }
        }
        reinterpret_cast<void (__thiscall *)(uint8_t *, uint32_t)>(RELEASE_WEAPON_LOCKS)(group, TEMPORARY_LOCK);
        float destination[3] = {x, y, 0};
        void *manager = *reinterpret_cast<void **>(ORDERS_MANAGER);
        reinterpret_cast<void (__thiscall *)(void *, uint32_t, uint8_t *, float *, uint32_t, uint32_t)>(ORDER)(
            manager, read<uint32_t>(player, PLAYER_ORDER_MODE), group, destination, attack ? 1u : 0u, 0u);
        reinterpret_cast<void (__thiscall *)(void *, uint8_t *)>(DESTROY_GROUP)(ai, group);
    }

    void track(const uint8_t *logic, const uint32_t frame, const char *kind) {
        const auto currentState = reinterpret_cast<uint32_t (__thiscall *)(void *)>(CURRENT_STATE);
        for (const Ordered &unit : *ordered) {
            uint8_t *object = findObject(logic, unit.id);
            if (object == nullptr) {
                line(frame, kind, unit.id, 0, 0, unit.goalX, unit.goalY, 0, "gone");
                continue;
            }
            const auto *position = reinterpret_cast<const float *>(object + OBJECT_POSITION);
            void *ai = read<void *>(object, OBJECT_AI);
            line(frame, kind, unit.id, position[0], position[1], unit.goalX, unit.goalY, ai != nullptr ? currentState(ai) : 0, "");
        }
    }

    void __stdcall tick(const uint8_t *logic) {
        if (scenario == Scenario::None) {
            return;
        }
        const uint32_t frame = read<uint32_t>(logic, LOGIC_FRAME);
        if (frame == START_FRAME) {
            std::vector<Unit> own;
            float enemyX = 0;
            float enemyY = 0;
            collect(logic, own, enemyX, enemyY);
            if (own.empty()) {
                line(frame, "skipped", 0, 0, 0, 0, 0, 0, "no battalions");
                return;
            }
            float centreX = 0;
            float centreY = 0;
            for (const Unit &unit : own) {
                centreX += unit.x;
                centreY += unit.y;
            }
            centreX /= static_cast<float>(own.size());
            centreY /= static_cast<float>(own.size());
            // the cross axis: perpendicular to the line from the army to the enemy (the x axis without an enemy)
            float towardsX = enemyX - centreX;
            float towardsY = enemyY - centreY;
            const float length = std::sqrt(towardsX * towardsX + towardsY * towardsY);
            float axisX = 1;
            float axisY = 0;
            if (length > 1) {
                axisX = -towardsY / length;
                axisY = towardsX / length;
            }
            std::vector<Unit> flank = outermostFirst(own, centreX, centreY, axisX, axisY);
            float width = 0;
            for (const Unit &unit : flank) {
                const float offset = std::fabs(unit.distance);
                if (offset > width) {
                    width = offset;
                }
            }
            const float behindX = centreX - axisX * (width + FLANK_MARGIN);
            const float behindY = centreY - axisY * (width + FLANK_MARGIN);
            const float edgeX = centreX - axisX * (width + EDGE_MARGIN);
            const float edgeY = centreY - axisY * (width + EDGE_MARGIN);
            std::vector<Unit> flankHalf(flank.begin(), flank.begin() + (flank.size() + 1) / 2);
            std::vector<Unit> farthest = farthestFirst(own, centreX, centreY);
            std::vector<Unit> farHalf(farthest.begin(), farthest.begin() + (farthest.size() + 1) / 2);
            switch (scenario) {
                case Scenario::Single:
                    order(frame, {flank.front()}, behindX, behindY, false, "behind the army");
                    break;
                case Scenario::Many:
                    order(frame, flankHalf, behindX, behindY, false, "behind the army");
                    break;
                case Scenario::Cancel:
                    order(frame, flankHalf, behindX, behindY, false, "behind the army");
                    cancelX = centreX + axisX * (width + FLANK_MARGIN);
                    cancelY = centreY + axisY * (width + FLANK_MARGIN);
                    break;
                case Scenario::AttackMove:
                    order(frame, farHalf, enemyX, enemyY, true, "attack-move to the enemy");
                    break;
                case Scenario::SingleEdge:
                    order(frame, {flank.front()}, edgeX, edgeY, false, "just behind the army");
                    break;
                case Scenario::ManyEdge:
                    order(frame, flankHalf, edgeX, edgeY, false, "just behind the army");
                    break;
                case Scenario::SingleInner:
                    order(frame, {flank[flank.size() > 1 ? 1 : 0]}, behindX, behindY, false, "behind the army");
                    break;
                default:
                    break;
            }
        }
        if (scenario == Scenario::Cancel && frame == START_FRAME + CANCEL_DELAY) {
            std::vector<Unit> units;
            for (const Ordered &unit : *ordered) {
                uint8_t *object = findObject(logic, unit.id);
                if (object != nullptr) {
                    const auto *position = reinterpret_cast<const float *>(object + OBJECT_POSITION);
                    units.push_back({unit.id, object, position[0], position[1], 0});
                }
            }
            order(frame, units, cancelX, cancelY, false, "new order back behind their own flank");
        }
        if (frame > START_FRAME && frame < END_FRAME && (frame - START_FRAME) % TRACK_INTERVAL == 0) {
            track(logic, frame, "track");
        }
        if (frame == END_FRAME) {
            track(logic, frame, "final");
            if (file != nullptr) {
                fclose(file);
                file = nullptr;
            }
            TerminateProcess(GetCurrentProcess(), 0);
        }
    }

    Scenario parseScenario() {
        const wchar_t *line = GetCommandLineW();
        const wchar_t *found = wcsstr(line, L"-movetest ");
        if (found == nullptr) {
            return Scenario::None;
        }
        const wchar_t *name = found + wcslen(L"-movetest ");
        const struct { const wchar_t *name; const char *ascii; Scenario scenario; } names[] = {
            {L"single", "single", Scenario::Single},
            {L"many", "many", Scenario::Many},
            {L"cancel", "cancel", Scenario::Cancel},
            {L"attackmove", "attackmove", Scenario::AttackMove},
            {L"single-edge", "single-edge", Scenario::SingleEdge},
            {L"many-edge", "many-edge", Scenario::ManyEdge},
            {L"single-inner", "single-inner", Scenario::SingleInner},
        };
        for (const auto &entry : names) {
            const size_t length = wcslen(entry.name);
            if (_wcsnicmp(name, entry.name, length) == 0 && (name[length] == L'\0' || name[length] == L' ')) {
                scenarioName = entry.ascii;
                return entry.scenario;
            }
        }
        return Scenario::None;
    }
}

bool instrumentation::applyMoveTest() {
    scenario = parseScenario();
    if (scenario == Scenario::None) {
        return false;
    }

    BYTE *caveMemory = allocateCave();
    if (caveMemory == nullptr) {
        return false;
    }
    Cave cave(caveMemory);

    // pushad / push esi (TheGameLogic) / call tick / popad / the replaced mov ecx, [TheCommandList] / jmp back
    const uintptr_t entry = cave.here();
    cave.emit8(0x60);
    cave.emit8(0x56);
    cave.call(reinterpret_cast<uintptr_t>(&tick));
    cave.emit8(0x61);
    const BYTE commandList[6] = {0x8B, 0x0D, 0x9C, 0x63, 0xDE, 0x00};
    cave.emit(commandList);
    cave.jmp(TICK_RESUME);

    static PatchSet set;
    set.reset();

    set.hook(TICK, commandList, entry);
    // mov ebx, [ecx + 0xC] / test ebx, ebx / je: the command list's first message
    const BYTE firstMessage[7] = {0x8B, 0x59, 0x0C, 0x85, 0xDB, 0x74, 0x17};
    set.expect(TICK_RESUME, firstMessage);
    // the plain move's call: mov eax, [GlobalData] / cmp [eax + 0x11CA], bl / je / mov ecx, [TheAiOrdersManager] / cmp edi, 0x442 /
    // sete al / push eax / push ebx / lea eax, [ebp - 0x24] / push eax / mov eax, [ebp - 0x14] / push esi / push [eax + 0x770] /
    // call ORDER
    const BYTE moveOrder[48] = {0xA1, 0x64, 0x43, 0xDE, 0x00, 0x38, 0x98, 0xCA, 0x11, 0x00, 0x00, 0x74, 0x29, 0x8B, 0x0D, 0x60,
                                0x78, 0xDE, 0x00, 0x81, 0xFF, 0x42, 0x04, 0x00, 0x00, 0x0F, 0x94, 0xC0, 0x50, 0x53, 0x8D, 0x45,
                                0xDC, 0x50, 0x8B, 0x45, 0xEC, 0x56, 0xFF, 0xB0, 0x70, 0x07, 0x00, 0x00, 0xE8, 0x78, 0xB9, 0xFD};
    set.expectBytes(0x0077BAE3, moveOrder);
    // the attack-move's call: push 1 / push eax (the destination) / mov eax, [ebp - 0x14] / push esi / push [eax + 0x770] / call ORDER
    const BYTE attackOrder[20] = {0x6A, 0x01, 0x50, 0x8B, 0x45, 0xEC, 0x56, 0xFF, 0xB0, 0x70, 0x07, 0x00, 0x00, 0xE8, 0xB0, 0xC9, 0xFD, 0xFF,
                                  0xEB, 0x0D};
    set.expect(0x0077AACA, attackOrder);
    const BYTE orderReturn[3] = {0xC2, 0x14, 0x00};
    set.expect(0x007574F5, orderReturn);
    // mov eax, 0x00B8D689 / call ... / push ecx / push esi / push 0x3C / mov esi, ecx: TheAI's createGroup allocates a 0x3C group
    const BYTE createGroup[16] = {0xB8, 0x89, 0xD6, 0xB8, 0x00, 0xE8, 0xBC, 0xCA, 0x33, 0x00, 0x51, 0x56, 0x6A, 0x3C, 0x8B, 0xF1};
    set.expect(CREATE_GROUP, createGroup);
    const BYTE groupAdd[16] = {0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x1C, 0x53, 0x57, 0x8B, 0x7D, 0x08, 0x85, 0xFF, 0x8B, 0xD9, 0x74};
    set.expect(GROUP_ADD, groupAdd);
    const BYTE destroyGroup[16] = {0x55, 0x8B, 0xEC, 0x51, 0x56, 0x8D, 0x45, 0x08, 0x50, 0x51, 0x8D, 0x71, 0x14, 0x8B, 0x0E, 0x8B};
    set.expect(DESTROY_GROUP, destroyGroup);
    const BYTE releaseLocks[16] = {0x56, 0x57, 0x8B, 0xF9, 0x8B, 0x47, 0x04, 0x8B, 0x30, 0x3B, 0xF0, 0x74, 0x13, 0xFF, 0x74, 0x24};
    set.expect(RELEASE_WEAPON_LOCKS, releaseLocks);
    // mov ecx, [object + 0x31C] (the team) / test ecx, ecx / je / jmp: the controlling player
    const BYTE controllingPlayer[10] = {0x8B, 0x89, 0x1C, 0x03, 0x00, 0x00, 0x85, 0xC9, 0x74, 0x05};
    set.expect(CONTROLLING_PLAYER, controllingPlayer);
    // mov ecx, [ThePlayerList] / mov ecx, [ecx + 0x10]: the local player
    const BYTE localPlayerRead[9] = {0x8B, 0x0D, 0x28, 0x49, 0xDE, 0x00, 0x8B, 0x49, 0x10};
    set.expect(0x0044869F, localPlayerRead);
    // mov eax, [ecx + 0x30] / mov eax, [eax + 4] / test eax, eax / je / mov eax, [eax + 4] / ret: the current state's id
    const BYTE currentState[14] = {0x8B, 0x41, 0x30, 0x8B, 0x40, 0x04, 0x85, 0xC0, 0x74, 0x04, 0x8B, 0x40, 0x04, 0xC3};
    set.expect(CURRENT_STATE, currentState);
    const BYTE relationshipReturn[3] = {0xC2, 0x04, 0x00};
    set.expect(0x0068D8A5, relationshipReturn);

    static std::vector<Ordered> units;
    ordered = &units;
    if (!commit(set, cave)) {
        VirtualFree(caveMemory, 0, MEM_RELEASE);
        return false;
    }
    return true;
}
