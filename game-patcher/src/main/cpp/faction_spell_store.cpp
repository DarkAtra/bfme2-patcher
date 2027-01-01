#include <windows.h>
#include <cstdint>
#include <cstdio>
#include <cstring>

#include "faction_spell_store.h"
#include "game_memory.h"
#include "patch_set.h"

// Faction spell store
//
// Feature: a mod can give a faction its own spell store (the screen that sells spells). When the local player's faction has the Side
// "Ghalor", the game reads SpellStore_Ghalor.apt instead of SpellStore.apt if that file exists, and the stock file if not.
//
// The stock store has one layout for skirmish and multiplayer, _multiplayer, whatever the faction; elsewhere the game asks for
// _campaignGood or _campaignEvil (0x00822DD7), so a faction's file needs all three. Opening the store loads the movie
// "SpellStore" (0x00822BE3); the name also selects the C++ class behind it (the table entry at 0x00DA19E0), its constants, textures and
// geometry. So only the open of the .apt file is redirected (0x004A9F85), and the movie keeps its name: a faction's file has to fit the
// stock SpellStore.const, which holds the offset of its root. The file is read again each time the store opens.
// Only the local player's screen changes; the purchases stay the stock orders.

using namespace patching;

namespace {

    constexpr uintptr_t OPEN_ARGUMENT = 0x004A9F82;
    constexpr uintptr_t OPEN_CALL = 0x004A9F85;
    // eax: the AsciiString with the path
    constexpr uintptr_t OPEN_FILE = 0x004A994B;
    constexpr uintptr_t FILE_SYSTEM_CALL = 0x004A996E;
    // thiscall(path, access, buffer size)
    constexpr uintptr_t FILE_SYSTEM_OPEN = 0x00A149A2;
    constexpr uintptr_t THE_FILE_SYSTEM = 0x00DEC598;
    constexpr uintptr_t THE_PLAYER_LIST = 0x00DE4928;
    constexpr uintptr_t LOCAL_PLAYER_SIDE = 0x00819CEA;

    constexpr int READ_ACCESS = 1;
    constexpr uint32_t LOCAL_PLAYER = 0x10;
    constexpr uint32_t PLAYER_SIDE = 0x58;
    constexpr uint32_t STRING_TEXT = 0x08;

    const char *textOf(const uint8_t *string) {
        return string != nullptr ? reinterpret_cast<const char *>(string + STRING_TEXT) : "";
    }

    void *__stdcall openFactionSpellStore(const uint8_t *const *path) {
        const char *name = textOf(*path);
        const char *folderEnd = strrchr(name, '\\');
        if (_stricmp(folderEnd != nullptr ? folderEnd + 1 : name, "SpellStore.apt") != 0) {
            return nullptr;
        }
        const void *players = read<const void *>(THE_PLAYER_LIST);
        const void *player = players != nullptr ? field<const void *>(players, LOCAL_PLAYER) : nullptr;
        if (player == nullptr) {
            return nullptr;
        }
        char factionFile[128];
        const int length = snprintf(factionFile, sizeof(factionFile), "SpellStore_%s.apt", textOf(field<const uint8_t *>(player, PLAYER_SIDE)));
        if (length < 0 || length >= static_cast<int>(sizeof(factionFile))) {
            return nullptr;
        }
        return reinterpret_cast<void *(__thiscall *)(void *, const char *, int, int)>(FILE_SYSTEM_OPEN)(
            read<void *>(THE_FILE_SYSTEM), factionFile, READ_ACCESS, 0);
    }
}

bool applyFactionSpellStore() {

    BYTE *caveMemory = allocateCave();
    if (caveMemory == nullptr) {
        return false;
    }

    Cave cave(caveMemory);
    const BYTE arguments[2] = {
        0x50, // push eax: kept for the stock open
        0x50 // push eax: the path
    };
    cave.emit(arguments);
    cave.call(reinterpret_cast<uintptr_t>(&openFactionSpellStore));
    const BYTE result[6] = {
        0x59, // pop ecx: the path
        0x85, 0xC0, // test eax, eax
        0x74, 0x01, // jz stock
        0xC3 // ret
    };
    cave.emit(result);
    const BYTE stockPath[2] = {0x8B, 0xC1}; // stock: mov eax, ecx
    cave.emit(stockPath);
    cave.jmp(OPEN_FILE);

    static PatchSet set;
    set.reset();

    // lea eax, [ebp - 0x10]: the movie's name with ".apt"
    const BYTE openArgument[3] = {0x8D, 0x45, 0xF0};
    set.expect(OPEN_ARGUMENT, openArgument);
    const BYTE openCall[5] = {0xE8, 0xC1, 0xF9, 0xFF, 0xFF};
    set.redirectCall(OPEN_CALL, openCall, reinterpret_cast<uintptr_t>(caveMemory));

    // mov eax, [eax] / test eax, eax / push esi / lea esi, [eax + 8] / jne: the text behind the string
    const BYTE openFile[10] = {0x8B, 0x00, 0x85, 0xC0, 0x56, 0x8D, 0x70, 0x08, 0x75, 0x19};
    set.expect(OPEN_FILE, openFile);
    // mov ecx, [TheFileSystem] / push 0 / push 1 / push esi / call FileSystem::openFile
    const BYTE fileSystemCall[16] = {0x8B, 0x0D, 0x98, 0xC5, 0xDE, 0x00, 0x6A, 0x00, 0x6A, 0x01, 0x56, 0xE8, 0x24, 0xB0, 0x56, 0x00};
    set.expect(FILE_SYSTEM_CALL, fileSystemCall);
    // mov eax, [ThePlayerList] / mov eax, [eax + 0x10] / mov eax, [eax + 0x58]: the statistics' "Side:" line
    const BYTE localPlayerSide[11] = {0xA1, 0x28, 0x49, 0xDE, 0x00, 0x8B, 0x40, 0x10, 0x8B, 0x40, 0x58};
    set.expect(LOCAL_PLAYER_SIDE, localPlayerSide);

    return commit(set, cave);
}
