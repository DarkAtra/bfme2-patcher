#include <windows.h>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cwchar>

#include "game_memory.h"
#include "patch_set.h"
#include "patcher_folder.h"
#include "random_faction_pool.h"

// Random faction pool
//
// Problem: a lobby seat on Random can be given any playable faction; a player cannot narrow that down to a pool of factions.
// Fix: a seat's template may name a pool (random_faction_pool.h). Derived from pySAGE's faction-variants patch ("Random pools",
// https://github.com/ClementJ18/pySAGE, sage_patch/docs/faction-variants.md), without its variants. This part is the engine's:
//
// - The draw: startNewGame (0x0062D6D8, ebx the seat) draws a Random seat's faction from a per-seat copy of the playable factions
//   that its start position allows ([ebp - 0x28] .. [ebp - 0x24], template indices). For a pool seat the copy is first narrowed to
//   the pool's factions, unless that leaves none; the stock draw then picks among what is left with the synchronised generator, so
//   every peer and every replay draws the same faction and the draw uses as many random numbers as before.
// - GameSlot::setPlayerTemplate (0x00802D50) cleared the start position for any template below -1 (an observer is -2); now only
//   for -2, so a pool keeps its seat's start position. The map preview's start position numbers (0x007053DE, 0x00705457) hid a
//   seat's number for any template below -1 too; now only for -2.
// - The lobby string parser (ParseAsciiStringToGameInfo, both seat kinds: 0x0080351C human, 0x0080385B computer) refused templates
//   below -2; it also takes a pool now, so lobby strings and replay headers holding one parse.
// - The faction box shows a pool seat as Random (the sync at 0x00843D7B reads the seat's template).
// - War of the Ring does not start through that draw: its setup (0x00932EB8) gives a seat on -1 a faction from 0x009326A3, which
//   draws GameLogicRandomValue(0, templates - 1) until it hits a playable template its start position allows, and makes every
//   other negative template an observer. At its test (0x00932F7E) a pool seat now draws the same way, also skipping the factions
//   outside its pool (plain Random when that leaves none), so every peer gets the same faction.
// - Skirmish.ini stays readable by the unpatched game: when the skirmish screen writes its lobby (0x00821D73) a pool is written as
//   Random (-1), and the pools go into <user data folder>\game-patcher\random-faction-pools.ini under the lobby's own key
//   (":<lobby>:<user>:", the screen's preferences + 0x14 and + 0x1C). After the screen has read its lobby back (0x00821D33),
//   a seat still on Random gets its pool back from that file.

using namespace patching;
using namespace random_faction_pool;

namespace {

    constexpr uintptr_t RANDOM_DRAW = 0x0062D6D8;
    constexpr uintptr_t RANDOM_DRAW_RESUME = 0x0062D6DE;
    constexpr uintptr_t SET_TEMPLATE_OBSERVER_TEST = 0x00802D50;
    constexpr uintptr_t PREVIEW_FIRST_OBSERVER_TEST = 0x007053DE;
    constexpr uintptr_t PREVIEW_SECOND_OBSERVER_TEST = 0x00705457;
    constexpr uintptr_t PARSE_HUMAN_TEMPLATE = 0x0080351C;
    constexpr uintptr_t PARSE_HUMAN_RESUME = 0x00803529;
    constexpr uintptr_t PARSE_HUMAN_REJECT = 0x008036B3;
    constexpr uintptr_t PARSE_COMPUTER_TEMPLATE = 0x0080385B;
    constexpr uintptr_t PARSE_COMPUTER_RESUME = 0x00803868;
    constexpr uintptr_t PARSE_COMPUTER_REJECT = 0x008039C5;
    constexpr uintptr_t SYNC_TEMPLATE = 0x00843D7B;
    constexpr uintptr_t SYNC_TEMPLATE_RESUME = 0x00843D81;
    constexpr uintptr_t SKIRMISH_SAVE = 0x00821D73;
    constexpr uintptr_t SKIRMISH_SAVE_RESUME = 0x00821D82;
    constexpr uintptr_t SKIRMISH_LOAD_DONE = 0x00821D33;
    constexpr uintptr_t SKIRMISH_LOAD_RESUME = 0x00821D3A;
    constexpr uintptr_t WAR_OF_THE_RING_SEAT = 0x00932F7E;
    constexpr uintptr_t WAR_OF_THE_RING_RANDOM = 0x00932F83;
    constexpr uintptr_t WAR_OF_THE_RING_TEMPLATE = 0x00932F96;
    constexpr uintptr_t WAR_OF_THE_RING_OBSERVER = 0x00932FB8;
    constexpr int32_t DRAW_RANDOM = -1;
    constexpr int32_t DRAW_OBSERVER = -2;
    // cdecl(int low, int high, const char *file, int line): the synchronised generator, low..high
    constexpr uintptr_t GAME_LOGIC_RANDOM_VALUE = 0x006D328E;
    constexpr uintptr_t WAR_OF_THE_RING_DRAW_FILE = 0x00C7F6D8;
    constexpr int WAR_OF_THE_RING_DRAW_LINE = 0xCF;
    // thiscall(PlayerTemplateStore, int), ret 4: the final override / thiscall(PlayerTemplate): its side's index
    constexpr uintptr_t FIND_TEMPLATE_BY_INDEX = 0x005FCAD9;
    constexpr uintptr_t TEMPLATE_SIDE = 0x005FC95B;
    // thiscall(sides, name part, name part), ret 8: the start position's allowed sides, a bit set
    constexpr uintptr_t START_POSITION_SIDES = 0x00619CE6;
    constexpr uintptr_t THE_START_POSITION_SIDES = 0x00DE3D84;
    constexpr uintptr_t THE_PLAYER_TEMPLATE_STORE = 0x00DE3B10;
    // GameInfoToAsciiString(AsciiString *out, GameInfo *, bool), cdecl
    constexpr uintptr_t GAME_INFO_TO_STRING = 0x008023C1;

    constexpr uintptr_t THE_GLOBAL_DATA = 0x00DE4364;
    constexpr uintptr_t THE_SKIRMISH_GAME_INFO = 0x00DE8930;
    // GlobalData::m_userDataLeafName, an AsciiString (the GameData field table's UserDataLeafName row, 0x00BFF6F0)
    constexpr int32_t USER_DATA_LEAF_NAME = 0x124C;
    constexpr int32_t GAME_INFO_SLOTS = 0x18;
    constexpr int SLOTS = 8;
    constexpr int32_t SLOT_TEMPLATE = 0x18;
    constexpr int32_t PREFERENCES_LOBBY = 0x14;
    constexpr int32_t PREFERENCES_USER = 0x1C;
    constexpr int32_t CANDIDATES_BEGIN = -0x28;
    constexpr int32_t CANDIDATES_END = -0x24;
    constexpr int32_t SLOT_HAS_START_POSITION_SIDES = 0x60;
    constexpr int32_t SLOT_START_POSITION_SIDES = 0x64;
    constexpr int32_t STORE_BEGIN = 0x0C;
    constexpr int32_t STORE_END = 0x10;
    constexpr int32_t TEMPLATE_SIZE = 0x1DC;
    constexpr int32_t TEMPLATE_PLAYABLE = 0x151;

    constexpr wchar_t POOL_FILE[] = L"random-faction-pools.ini";
    constexpr char POOL_KEY_NAME[] = "RandomFactionPools";
    constexpr size_t MAX_FILE = 64 * 1024;

    // an AsciiString is one pointer to a block whose characters start at +8, null for the empty string
    const char *asciiText(const void *string) {
        const auto *block = *static_cast<const char *const *>(string);
        return block == nullptr ? "" : block + 8;
    }

    uint8_t *skirmishSlot(const int index) {
        const auto *gameInfo = read<const uint8_t *>(THE_SKIRMISH_GAME_INFO);
        return gameInfo == nullptr ? nullptr : field<uint8_t *>(gameInfo, GAME_INFO_SLOTS + index * 4);
    }

    int32_t &slotTemplate(uint8_t *slot) {
        return *reinterpret_cast<int32_t *>(slot + SLOT_TEMPLATE);
    }

    typedef int (__cdecl *RandomValue)(int low, int high, const char *file, int line);
    typedef const uint8_t *(__fastcall *TemplateByIndex)(void *store, void *, int index);
    typedef int (__fastcall *TemplateSide)(const uint8_t *playerTemplate, void *);
    typedef const uint32_t *(__fastcall *PositionSides)(void *sides, void *, int32_t first, int32_t second);

    // as 0x009326A3 takes a template: playable, and of a side the start position allows (any side without a start position set)
    bool drawable(void *store, const int index, const uint32_t sides) {
        const uint8_t *playerTemplate = reinterpret_cast<TemplateByIndex>(FIND_TEMPLATE_BY_INDEX)(store, nullptr, index);
        if (playerTemplate == nullptr || playerTemplate[TEMPLATE_PLAYABLE] == 0) {
            return false;
        }
        if (sides == 0) {
            return true;
        }
        const int side = reinterpret_cast<TemplateSide>(TEMPLATE_SIDE)(playerTemplate, nullptr);
        return side >= 0 && side < 32 && (sides >> side & 1) != 0;
    }

    // a War of the Ring seat's faction (0x00932EB8): the template index for a pool seat, DRAW_RANDOM when its pool leaves nothing
    // to draw (the stock draw then), DRAW_OBSERVER for any other negative template (the stock path)
    int32_t __stdcall drawWarOfTheRingSeat(const uint8_t *slot, const int32_t playerTemplate) {
        const uint32_t mask = maskOf(playerTemplate);
        if (mask == 0) {
            return DRAW_OBSERVER;
        }
        void *store = read<void *>(THE_PLAYER_TEMPLATE_STORE);
        if (store == nullptr) {
            return DRAW_RANDOM;
        }
        const int count = (field<int32_t>(store, STORE_END) - field<int32_t>(store, STORE_BEGIN)) / TEMPLATE_SIZE;
        uint32_t sides = 0;
        if (slot[SLOT_HAS_START_POSITION_SIDES] != 0) {
            const uint8_t *position = slot + SLOT_START_POSITION_SIDES;
            sides = *reinterpret_cast<PositionSides>(START_POSITION_SIDES)(read<void *>(THE_START_POSITION_SIDES), nullptr,
                                                                           field<int32_t>(position, 0x0C), field<int32_t>(position, 0x10));
        }
        bool any = false;
        for (int index = 0; index < count && index < MASK_INDICES && !any; index++) {
            any = (mask >> index & 1) != 0 && drawable(store, index, sides);
        }
        if (!any) {
            return DRAW_RANDOM;
        }
        const auto random = reinterpret_cast<RandomValue>(GAME_LOGIC_RANDOM_VALUE);
        const auto *file = reinterpret_cast<const char *>(WAR_OF_THE_RING_DRAW_FILE);
        for (;;) {
            const int index = random(0, count - 1, file, WAR_OF_THE_RING_DRAW_LINE);
            if (index >= 0 && index < MASK_INDICES && (mask >> index & 1) != 0 && drawable(store, index, sides)) {
                return index;
            }
        }
    }

    void __stdcall keepPoolCandidates(uint8_t *slot, uint8_t *frame) {
        const uint32_t mask = maskOf(slotTemplate(slot));
        if (mask == 0) {
            return;
        }
        auto *begin = *reinterpret_cast<int32_t **>(frame + CANDIDATES_BEGIN);
        auto *&end = *reinterpret_cast<int32_t **>(frame + CANDIDATES_END);
        int32_t *kept = begin;
        for (const int32_t *candidate = begin; candidate < end; candidate++) {
            if (*candidate >= 0 && *candidate < MASK_INDICES && (mask >> *candidate & 1) != 0) {
                *kept++ = *candidate;
            }
        }
        if (kept != begin) {
            end = kept;
        }
    }

    // "<user data folder>\game-patcher\random-faction-pools.ini"; the folder is %APPDATA%\<UserDataLeafName>, as the game's own
    bool poolFilePath(wchar_t (&path)[MAX_PATH], const bool createFolder) {
        const auto *globalData = read<const uint8_t *>(THE_GLOBAL_DATA);
        if (globalData == nullptr) {
            return false;
        }
        const char *leaf = asciiText(globalData + USER_DATA_LEAF_NAME);
        wchar_t leafWide[MAX_PATH];
        if (leaf[0] == '\0' || MultiByteToWideChar(CP_ACP, 0, leaf, -1, leafWide, MAX_PATH) == 0) {
            return false;
        }
        const DWORD length = GetEnvironmentVariableW(L"APPDATA", path, MAX_PATH);
        if (length == 0 || length >= MAX_PATH || !appendToPath(path, L"\\") || !appendToPath(path, leafWide)
            || !appendToPath(path, L"\\game-patcher")) {
            return false;
        }
        if (createFolder && !CreateDirectoryW(path, nullptr) && GetLastError() != ERROR_ALREADY_EXISTS) {
            return false;
        }
        return appendToPath(path, L"\\") && appendToPath(path, POOL_FILE);
    }

    bool lobbyKey(const uint8_t *preferences, char (&key)[256]) {
        const int written = sprintf_s(key, ":%d:%s:%s", field<int32_t>(preferences, PREFERENCES_LOBBY),
                                      asciiText(preferences + PREFERENCES_USER), POOL_KEY_NAME);
        return written > 0;
    }

    // the whole file, null terminated; empty when it does not exist
    size_t readPoolFile(char (&text)[MAX_FILE + 1]) {
        text[0] = '\0';
        wchar_t path[MAX_PATH];
        if (!poolFilePath(path, false)) {
            return 0;
        }
        FILE *file = nullptr;
        if (_wfopen_s(&file, path, L"rb") != 0 || file == nullptr) {
            return 0;
        }
        const size_t length = fread(text, 1, MAX_FILE, file);
        fclose(file);
        text[length] = '\0';
        return length;
    }

    // the value after "<key> = " on a line of its own, or null
    const char *findValue(const char *text, const char *key) {
        const size_t keyLength = strlen(key);
        for (const char *line = text; *line != '\0';) {
            const char *lineEnd = strchr(line, '\n');
            if (strncmp(line, key, keyLength) == 0 && strncmp(line + keyLength, " = ", 3) == 0) {
                return line + keyLength + 3;
            }
            if (lineEnd == nullptr) {
                break;
            }
            line = lineEnd + 1;
        }
        return nullptr;
    }

    void writePoolLine(const char *key, const uint32_t (&masks)[SLOTS]) {
        static char text[MAX_FILE + 1];
        static char updated[MAX_FILE + 512];
        readPoolFile(text);
        size_t length = 0;
        bool anyPool = false;
        bool listed = false;
        for (const uint32_t mask : masks) {
            anyPool = anyPool || mask != 0;
        }
        const size_t keyLength = strlen(key);
        for (const char *line = text; *line != '\0';) {
            const char *lineEnd = strchr(line, '\n');
            const size_t lineLength = lineEnd == nullptr ? strlen(line) : static_cast<size_t>(lineEnd - line) + 1;
            const bool replaced = strncmp(line, key, keyLength) == 0 && strncmp(line + keyLength, " = ", 3) == 0;
            listed = listed || replaced;
            if (!replaced && length + lineLength < sizeof(updated)) {
                memcpy(updated + length, line, lineLength);
                length += lineLength;
            }
            line += lineLength;
        }
        if (!anyPool && !listed) {
            return;
        }
        if (length > 0 && updated[length - 1] != '\n' && length + 2 < sizeof(updated)) {
            updated[length++] = '\r';
            updated[length++] = '\n';
        }
        if (anyPool) {
            const int written = sprintf_s(updated + length, sizeof(updated) - length, "%s = %u:%u:%u:%u:%u:%u:%u:%u\r\n", key, masks[0],
                                          masks[1], masks[2], masks[3], masks[4], masks[5], masks[6], masks[7]);
            if (written <= 0) {
                return;
            }
            length += static_cast<size_t>(written);
        }
        wchar_t path[MAX_PATH];
        if (!poolFilePath(path, true)) {
            return;
        }
        FILE *file = nullptr;
        if (_wfopen_s(&file, path, L"wb") != 0 || file == nullptr) {
            return;
        }
        fwrite(updated, 1, length, file);
        fclose(file);
    }

    int32_t strippedTemplates[SLOTS];
    bool stripped[SLOTS];

    void __stdcall beforeSkirmishSave(const uint8_t *preferences) {
        uint32_t masks[SLOTS] = {};
        for (int index = 0; index < SLOTS; index++) {
            stripped[index] = false;
            uint8_t *slot = skirmishSlot(index);
            if (slot == nullptr) {
                continue;
            }
            masks[index] = maskOf(slotTemplate(slot));
            if (masks[index] != 0) {
                strippedTemplates[index] = slotTemplate(slot);
                stripped[index] = true;
                slotTemplate(slot) = -1;
            }
        }
        char key[256];
        if (lobbyKey(preferences, key)) {
            writePoolLine(key, masks);
        }
    }

    void __stdcall afterSkirmishSave() {
        for (int index = 0; index < SLOTS; index++) {
            uint8_t *slot = skirmishSlot(index);
            if (stripped[index] && slot != nullptr) {
                slotTemplate(slot) = strippedTemplates[index];
            }
            stripped[index] = false;
        }
    }

    void __stdcall afterSkirmishLoad(const uint8_t *preferences, const uint32_t parsed) {
        if ((parsed & 0xFF) == 0) {
            return;
        }
        char key[256];
        static char text[MAX_FILE + 1];
        if (!lobbyKey(preferences, key) || readPoolFile(text) == 0) {
            return;
        }
        const char *value = findValue(text, key);
        for (int index = 0; value != nullptr && index < SLOTS; index++) {
            char *end = nullptr;
            const unsigned long mask = strtoul(value, &end, 10);
            if (end == value) {
                break;
            }
            uint8_t *slot = skirmishSlot(index);
            if (slot != nullptr && slotTemplate(slot) == -1 && (mask & MASK_BITS) != 0) {
                slotTemplate(slot) = templateOf(static_cast<uint32_t>(mask));
            }
            value = *end == ':' ? end + 1 : nullptr;
        }
    }

    void emitPoolOrReject(Cave &cave, const uintptr_t resume, const uintptr_t reject) {
        const BYTE stored[4] = {0x59, 0x89, 0x45, 0xD8}; // pop ecx / mov [ebp - 0x28], eax
        cave.emit(stored);
        const BYTE aboveObserver[3] = {0x83, 0xF8, 0xFE}; // cmp eax, -2
        cave.emit(aboveObserver);
        cave.jcc(0x8D, resume); // jge
        const BYTE tag[14] = {
            0x8B, 0xD0, // mov edx, eax
            0x81, 0xE2, 0x00, 0x00, 0x00, 0xFF, // and edx, 0xFF000000
            0x81, 0xFA, 0x00, 0x00, 0x00, 0x80 // cmp edx, 0x80000000
        };
        cave.emit(tag);
        cave.jcc(JNE, reject);
        const BYTE anyIndex[5] = {0xA9, 0xFF, 0xFF, 0xFF, 0x00}; // test eax, 0x00FFFFFF
        cave.emit(anyIndex);
        cave.jcc(JE, reject);
        cave.jmp(resume);
    }
}

bool applyRandomFactionPool() {
    BYTE *caveMemory = allocateCave();
    if (caveMemory == nullptr) {
        return false;
    }
    Cave cave(caveMemory);

    static PatchSet set;
    set.reset();

    // the draw: mov esi, [ebp - 0x24] / mov edi, [ebp - 0x28], the candidates' end and begin
    const uintptr_t draw = cave.here();
    cave.emit8(0x60); // pushad
    cave.emit8(0x55); // push ebp
    cave.emit8(0x53); // push ebx: the seat
    cave.call(reinterpret_cast<uintptr_t>(&keepPoolCandidates));
    cave.emit8(0x61); // popad
    const BYTE candidates[6] = {0x8B, 0x75, 0xDC, 0x8B, 0x7D, 0xD8};
    cave.emit(candidates);
    cave.jmp(RANDOM_DRAW_RESUME);
    set.hook(RANDOM_DRAW, candidates, draw);
    // push 0x7C7 / push <GameLogic.cpp> / push 1000 / sub esi, edi / push 0 / sar esi, 2 / call GameLogicRandomValue
    const BYTE stockDraw[27] = {
        0x68, 0xC7, 0x07, 0x00, 0x00, 0x68, 0x00, 0xD4, 0xBF, 0x00, 0x68, 0xE8, 0x03, 0x00, 0x00, 0x2B, 0xF7, 0x6A, 0x00, 0xC1,
        0xFE, 0x02, 0xE8, 0x95, 0x5B, 0x0A, 0x00
    };
    set.expectBytes(RANDOM_DRAW_RESUME, stockDraw);
    // mov esi, [ebx + 0x18]: the seat's template, ebx the seat
    const BYTE seatTemplate[3] = {0x8B, 0x73, 0x18};
    set.expect(0x0062D52C, seatTemplate);
    // lea eax, [ebp - 0x58] / push eax / lea ecx, [ebp - 0x28] / call: the seat's copy of the playable factions
    const BYTE candidatesCopy[12] = {0x8D, 0x45, 0xA8, 0x50, 0x8D, 0x4D, 0xD8, 0xE8, 0xB3, 0xF4, 0x07, 0x00};
    set.expect(0x0062D57E, candidatesCopy);
    // push esi / mov ecx, ebx / call GameSlot::setPlayerTemplate: the draw given to the seat
    const BYTE drawToSeat[8] = {0x56, 0x8B, 0xCB, 0xE8, 0x36, 0x55, 0x1D, 0x00};
    set.expect(0x0062D71C, drawToSeat);

    // cmp dword [ebp + 8], -2 / pop edi / jg -> jne
    const BYTE observerTest[7] = {0x83, 0x7D, 0x08, 0xFE, 0x5F, 0x7F, 0x0D};
    const BYTE observerOnly[7] = {0x83, 0x7D, 0x08, 0xFE, 0x5F, 0x75, 0x0D};
    set.replace(SET_TEMPLATE_OBSERVER_TEST, observerTest, observerOnly);

    // cmp dword [esi + 0x18], -2 / jle -> je
    const BYTE previewFirst[10] = {0x83, 0x7E, 0x18, 0xFE, 0x0F, 0x8E, 0x1F, 0x01, 0x00, 0x00};
    const BYTE previewFirstObserver[10] = {0x83, 0x7E, 0x18, 0xFE, 0x0F, 0x84, 0x1F, 0x01, 0x00, 0x00};
    set.replace(PREVIEW_FIRST_OBSERVER_TEST, previewFirst, previewFirstObserver);
    const BYTE previewSecond[10] = {0x83, 0x7E, 0x18, 0xFE, 0x0F, 0x8E, 0x9A, 0x00, 0x00, 0x00};
    const BYTE previewSecondObserver[10] = {0x83, 0x7E, 0x18, 0xFE, 0x0F, 0x84, 0x9A, 0x00, 0x00, 0x00};
    set.replace(PREVIEW_SECOND_OBSERVER_TEST, previewSecond, previewSecondObserver);

    // cmp eax, -2 / pop ecx / mov [ebp - 0x28], eax / jl reject; the resume reloads the template from [ebp - 0x28]
    const uintptr_t parseHuman = cave.here();
    emitPoolOrReject(cave, PARSE_HUMAN_RESUME, PARSE_HUMAN_REJECT);
    const BYTE humanTemplate[13] = {0x83, 0xF8, 0xFE, 0x59, 0x89, 0x45, 0xD8, 0x0F, 0x8C, 0x8A, 0x01, 0x00, 0x00};
    set.hook(PARSE_HUMAN_TEMPLATE, humanTemplate, parseHuman);
    const uintptr_t parseComputer = cave.here();
    emitPoolOrReject(cave, PARSE_COMPUTER_RESUME, PARSE_COMPUTER_REJECT);
    const BYTE computerTemplate[13] = {0x83, 0xF8, 0xFE, 0x59, 0x89, 0x45, 0xD8, 0x0F, 0x8C, 0x5D, 0x01, 0x00, 0x00};
    set.hook(PARSE_COMPUTER_TEMPLATE, computerTemplate, parseComputer);
    // mov ecx, [ThePlayerTemplateStore] / mov eax, [ecx + 0x10] / sub eax, [ecx + 0xC] / mov ecx, 0x1DC / cdq / idiv ecx /
    // cmp [ebp - 0x28], eax / jge reject: the upper bound, signed
    const BYTE humanUpperBound[25] = {
        0x8B, 0x0D, 0x10, 0x3B, 0xDE, 0x00, 0x8B, 0x41, 0x10, 0x2B, 0x41, 0x0C, 0xB9, 0xDC, 0x01, 0x00, 0x00, 0x99, 0xF7, 0xF9,
        0x39, 0x45, 0xD8, 0x0F, 0x8D
    };
    set.expectBytes(PARSE_HUMAN_RESUME, humanUpperBound);
    set.expectBytes(PARSE_COMPUTER_RESUME, humanUpperBound);

    // mov eax, [edi + 0x18] / mov [ebp - 0x14], eax: the seat's template, shown as Random when it is a pool
    const uintptr_t sync = cave.here();
    const BYTE syncCode[27] = {
        0x8B, 0x47, 0x18, // mov eax, [edi + 0x18]
        0x52, // push edx
        0x8B, 0xD0, // mov edx, eax
        0x81, 0xE2, 0x00, 0x00, 0x00, 0xFF, // and edx, 0xFF000000
        0x81, 0xFA, 0x00, 0x00, 0x00, 0x80, // cmp edx, 0x80000000
        0x5A, // pop edx
        0x75, 0x03, // jne the store
        0x83, 0xC8, 0xFF, // or eax, -1
        0x89, 0x45, 0xEC // mov [ebp - 0x14], eax
    };
    cave.emit(syncCode);
    cave.jmp(SYNC_TEMPLATE_RESUME);
    const BYTE syncTemplate[6] = {0x8B, 0x47, 0x18, 0x89, 0x45, 0xEC};
    set.hook(SYNC_TEMPLATE, syncTemplate, sync);

    // push 1 / push eax / lea eax, [ebp - 0x10] / push eax / call GameInfoToAsciiString / add esp, 0xC; esi the preferences
    const uintptr_t save = cave.here();
    cave.emit8(0x60); // pushad
    cave.emit8(0x56); // push esi
    cave.call(reinterpret_cast<uintptr_t>(&beforeSkirmishSave));
    cave.emit8(0x61); // popad
    const BYTE saveArguments[7] = {0x6A, 0x01, 0x50, 0x8D, 0x45, 0xF0, 0x50};
    cave.emit(saveArguments);
    cave.call(GAME_INFO_TO_STRING);
    const BYTE saveCleanup[3] = {0x83, 0xC4, 0x0C};
    cave.emit(saveCleanup);
    cave.emit8(0x60); // pushad
    cave.call(reinterpret_cast<uintptr_t>(&afterSkirmishSave));
    cave.emit8(0x61); // popad
    cave.jmp(SKIRMISH_SAVE_RESUME);
    const BYTE skirmishSave[15] = {0x6A, 0x01, 0x50, 0x8D, 0x45, 0xF0, 0x50, 0xE8, 0x42, 0x06, 0xFE, 0xFF, 0x83, 0xC4, 0x0C};
    set.hook(SKIRMISH_SAVE, skirmishSave, save);
    // mov eax, [TheSkirmishGameInfo] / test eax, eax / push esi / mov esi, ecx: the preferences in esi
    const BYTE saveHead[11] = {0xA1, 0x30, 0x89, 0xDE, 0x00, 0x85, 0xC0, 0x56, 0x8B, 0xF1, 0x0F};
    set.expect(0x00821D62, saveHead);

    // or dword [ebp - 4], -1 / add esp, 0xC, right after the parse into TheSkirmishGameInfo; al its result, esi the preferences
    const uintptr_t load = cave.here();
    const BYTE loadDone[7] = {0x83, 0x4D, 0xFC, 0xFF, 0x83, 0xC4, 0x0C};
    cave.emit(loadDone);
    cave.emit8(0x60); // pushad
    cave.emit8(0x50); // push eax
    cave.emit8(0x56); // push esi
    cave.call(reinterpret_cast<uintptr_t>(&afterSkirmishLoad));
    cave.emit8(0x61); // popad
    cave.jmp(SKIRMISH_LOAD_RESUME);
    set.hook(SKIRMISH_LOAD_DONE, loadDone, load);
    // push dword [TheSkirmishGameInfo] / call ParseAsciiStringToGameInfo
    const BYTE loadParse[11] = {0xFF, 0x35, 0x30, 0x89, 0xDE, 0x00, 0xE8, 0x87, 0x10, 0xFE, 0xFF};
    set.expect(0x00821D28, loadParse);
    // push ebx / push esi / push edi / mov esi, ecx: the preferences in esi
    const BYTE loadHead[6] = {0x53, 0x56, 0x57, 0x8B, 0xF1, 0x75};
    set.expect(0x00821C3D, loadHead);

    // cmp eax, -1 / jne observer: eax the seat's negative template, esi the seat; a pool's faction goes on as -1's does, into ebx
    const uintptr_t warOfTheRing = cave.here();
    const BYTE isRandom[3] = {0x83, 0xF8, 0xFF};
    cave.emit(isRandom);
    cave.jcc(0x84, WAR_OF_THE_RING_RANDOM); // je
    cave.emit8(0x50); // push eax
    cave.emit8(0x56); // push esi
    cave.call(reinterpret_cast<uintptr_t>(&drawWarOfTheRingSeat));
    cave.emit(isRandom);
    cave.jcc(0x84, WAR_OF_THE_RING_RANDOM); // je
    const BYTE isObserver[3] = {0x83, 0xF8, 0xFE};
    cave.emit(isObserver);
    cave.jcc(0x84, WAR_OF_THE_RING_OBSERVER); // je
    const BYTE toEbx[2] = {0x8B, 0xD8};
    cave.emit(toEbx);
    cave.jmp(WAR_OF_THE_RING_TEMPLATE);
    const BYTE seatTest[5] = {0x83, 0xF8, 0xFF, 0x75, 0x35};
    set.hook(WAR_OF_THE_RING_SEAT, seatTest, warOfTheRing);
    // mov eax, [esi + 0x18] / test eax, eax / jl: the seat's template, esi the seat
    const BYTE warOfTheRingTemplate[7] = {0x8B, 0x46, 0x18, 0x85, 0xC0, 0x7C, 0x03};
    set.expect(0x00932F74, warOfTheRingTemplate);
    // the start position's sides from [esi + 0x64] when [esi + 0x60], the stock draw, ebx its faction, push ebx / mov ecx, esi / call
    // GameSlot::setPlayerTemplate
    const BYTE warOfTheRingRandom[27] = {
        0x8A, 0x46, 0x60, 0xF6, 0xD8, 0x8D, 0x4E, 0x64, 0x1B, 0xC0, 0x23, 0xC1, 0xE8, 0x0F, 0xF7, 0xFF, 0xFF, 0x8B, 0xD8, 0x53,
        0x8B, 0xCE, 0xE8, 0xBC, 0xFC, 0xEC, 0xFF
    };
    set.expectBytes(WAR_OF_THE_RING_RANDOM, warOfTheRingRandom);
    // mov ecx, [TheNameKeyGenerator] / push <"FactionObserver">: the observer path
    const BYTE warOfTheRingObserver[11] = {0x8B, 0x0D, 0xE4, 0x90, 0xDD, 0x00, 0x68, 0x84, 0xD4, 0xBF, 0x00};
    set.expect(WAR_OF_THE_RING_OBSERVER, warOfTheRingObserver);
    // 0x009326A3: mov eax, [esi + 0x10] / mov ecx, [esi + 0xC] / push eax / push ecx / mov ecx, [0x00DE3D84] / call: the sides
    const BYTE drawSides[19] = {0x8B, 0x46, 0x10, 0x8B, 0x4E, 0x0C, 0x50, 0x51, 0x8B, 0x0D, 0x84, 0x3D, 0xDE, 0x00, 0xE8, 0x14, 0x76, 0xCE, 0xFF};
    set.expect(0x009326BF, drawSides);
    // push 0xCF / push <file> / dec eax / push eax / push 0 / call GameLogicRandomValue: the draw
    const BYTE drawRandom[19] = {0x68, 0xCF, 0x00, 0x00, 0x00, 0x68, 0xD8, 0xF6, 0xC7, 0x00, 0x48, 0x50, 0x6A, 0x00, 0xE8, 0x7F, 0x0B, 0xDA, 0xFF};
    set.expect(0x009326FC, drawRandom);
    // mov ecx, eax / call: the drawn template's side
    const BYTE drawSide[7] = {0x8B, 0xC8, 0xE8, 0x23, 0xA2, 0xCC, 0xFF};
    set.expect(0x00932731, drawSide);

    if (!commit(set, cave)) {
        VirtualFree(caveMemory, 0, MEM_RELEASE);
        return false;
    }
    return true;
}
