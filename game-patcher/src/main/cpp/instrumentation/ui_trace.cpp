#include <windows.h>
#include <share.h>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>

#include "game_memory.h"
#include "instrumentation/ui_trace.h"
#include "patch_set.h"
#include "patcher_folder.h"

// UI trace (debug mode, with -uitrace on the game's command line)
//
// Writes the shell's input and the calls between its movies and the engine to %TEMP%\bfme2-ui-trace.txt, to follow what a click
// or a hover sets off. Each line starts with the milliseconds since the trace started:
// - "in": a mouse or key message the shell's input translator (0x00812C89, slot 0x00C046DC) gets, its first argument (a mouse
//   position, a key and its state), the "no window input" flag (0x00DE8A04) and whether it was used (then nothing else sees it);
// - "wm": the window manager's mouse handling (slot 0xB8, 0x006C23AD): whether a window used the event;
// - "sys" / "input": a system or input message the window manager sends a window (slots 0xE8 / 0xEC), with the window (status,
//   position, size);
// - "name": a name the engine looks up for a movie (0x006C033A: commands, externs, the root methods);
// - "movie": an engine call of a movie function (0x0062279C);
// - "disable" / "enable": a movie's DisableComponents / EnableComponents (0x0081456F / 0x00814511) and its path.
// - "apt": APT's debug print (slot 0x00DFD494, a bare ret in the game, set at 0x004AB45C): the movies' ActionScript trace() calls
//   ("AptTrace: ...", 0x00B15DC0) and APT's own warnings (0x00AE0270).
// - "goto": a sprite's frame jump (0x00AF6EE0, thiscall(clip, frame), used by the GotoLabel action 0x00B18BC0): the clip, its frame
//   count, the frame before and after and the state flags ([clip + 0x4C]: +0x0C character, its frame count at +8, +0x18 frame,
//   +0x1C flags).

using namespace patching;

namespace {

    constexpr uintptr_t TRANSLATOR_SLOT = 0x00C046DC;
    constexpr uintptr_t TRANSLATE = 0x00812C89;
    constexpr uintptr_t WINDOW_MANAGER_VTABLE = 0x00BDDBB8;
    constexpr uintptr_t MOUSE_SLOT = WINDOW_MANAGER_VTABLE + 0xB8;
    constexpr uintptr_t MOUSE = 0x006C23AD;
    constexpr uintptr_t SYSTEM_SLOT = WINDOW_MANAGER_VTABLE + 0xE8;
    constexpr uintptr_t SEND_SYSTEM = 0x006C1A06;
    constexpr uintptr_t INPUT_SLOT = WINDOW_MANAGER_VTABLE + 0xEC;
    constexpr uintptr_t SEND_INPUT = 0x006C1A32;
    constexpr uintptr_t NAME_LOOKUP = 0x006C033A;
    constexpr uintptr_t MOVIE_CALL = 0x0062279C;
    constexpr uintptr_t DISABLE_COMPONENTS = 0x0081456F;
    constexpr uintptr_t ENABLE_COMPONENTS = 0x00814511;
    constexpr uintptr_t NO_WINDOW_INPUT = 0x00DE8A04;
    constexpr uintptr_t APT_PRINT_INIT = 0x004AB462;
    constexpr uintptr_t APT_PRINT_STUB = 0x0063F3BF;
    constexpr uintptr_t GOTO_FRAME = 0x00AF6EE0;

    constexpr int32_t MESSAGE_TYPE = 0x10;
    constexpr int32_t MESSAGE_ARGUMENTS = 0x1C;
    constexpr int32_t ARGUMENT_NEXT = 0x04;
    constexpr int32_t ARGUMENT_DATA = 0x08;

    typedef int (__fastcall *Translate)(void *translator, void *, uint8_t *message);
    typedef int (__fastcall *Mouse)(void *manager, void *, int message, const int32_t *position, const int32_t *delta);
    typedef int (__fastcall *Send)(void *manager, void *, const uint8_t *window, int message, uintptr_t first, uintptr_t second);

    LARGE_INTEGER startedAt = {};
    LARGE_INTEGER frequency = {};
    FILE *file = nullptr;
    bool failed = false;

    void line(const char *format, ...) {
        if (file == nullptr && !failed) {
            wchar_t path[MAX_PATH];
            // shared, so the trace can be read while the game runs
            failed = !tempFilePath(path, L"bfme2-ui-trace.txt") || (file = _wfsopen(path, L"w", _SH_DENYNO)) == nullptr;
        }
        if (file == nullptr) {
            return;
        }
        LARGE_INTEGER now;
        QueryPerformanceCounter(&now);
        fprintf(file, "%9.1f ", static_cast<double>(now.QuadPart - startedAt.QuadPart) * 1000.0 / static_cast<double>(frequency.QuadPart));
        va_list arguments;
        va_start(arguments, format);
        vfprintf(file, format, arguments);
        va_end(arguments);
        fputc('\n', file);
        fflush(file);
    }

    const uint8_t *argument(const uint8_t *message, const int index) {
        const auto *node = field<const uint8_t *>(message, MESSAGE_ARGUMENTS);
        for (int i = 0; node != nullptr; i++) {
            if (i == index) {
                return node + ARGUMENT_DATA;
            }
            node = field<const uint8_t *>(node, ARGUMENT_NEXT);
        }
        return nullptr;
    }

    bool inputMessage(const int type) {
        return (type >= 3 && type <= 0x16) && type != 7 && type != 9 && type != 0x11 && type != 0x14;
    }

    int __fastcall translate(void *translator, void *edx, uint8_t *message) {
        const int type = message != nullptr ? field<int32_t>(message, MESSAGE_TYPE) : -1;
        const int used = reinterpret_cast<Translate>(TRANSLATE)(translator, edx, message);
        if (inputMessage(type)) {
            const uint8_t *first = argument(message, 0);
            const uint8_t *second = argument(message, 1);
            if (type == 0x15 || type == 0x16) {
                line("in   type %02X key %02X state %02X flag %u used %d", type, first != nullptr ? *first : 0, second != nullptr ? *second : 0,
                     read<uint32_t>(NO_WINDOW_INPUT), used);
            } else {
                line("in   type %02X at %d,%d flag %u used %d", type, first != nullptr ? field<int32_t>(first, 0) : -1,
                     first != nullptr ? field<int32_t>(first, 4) : -1, read<uint32_t>(NO_WINDOW_INPUT), used);
            }
        }
        return used;
    }

    int __fastcall mouse(void *manager, void *edx, const int message, const int32_t *position, const int32_t *delta) {
        const int used = reinterpret_cast<Mouse>(MOUSE)(manager, edx, message, position, delta);
        line("wm   mouse %d at %d,%d used %d", message, position != nullptr ? position[0] : -1, position != nullptr ? position[1] : -1, used);
        return used;
    }

    void window(const char *kind, const uint8_t *window, const int message, const uintptr_t first, const uintptr_t second, const int result) {
        if (window == nullptr) {
            line("%-5s %04X to null %08X %08X -> %d", kind, message, static_cast<unsigned>(first), static_cast<unsigned>(second), result);
            return;
        }
        line("%-5s %04X to %p st %08X @%d,%d %dx%d %08X %08X -> %d", kind, message, window, field<uint32_t>(window, 0x08),
             field<int32_t>(window, 0x14), field<int32_t>(window, 0x18), field<int32_t>(window, 0x0C), field<int32_t>(window, 0x10),
             static_cast<unsigned>(first), static_cast<unsigned>(second), result);
    }

    int __fastcall sendSystem(void *manager, void *edx, const uint8_t *target, const int message, const uintptr_t first, const uintptr_t second) {
        const int result = reinterpret_cast<Send>(SEND_SYSTEM)(manager, edx, target, message, first, second);
        window("sys", target, message, first, second, result);
        return result;
    }

    int __fastcall sendInput(void *manager, void *edx, const uint8_t *target, const int message, const uintptr_t first, const uintptr_t second) {
        const int result = reinterpret_cast<Send>(SEND_INPUT)(manager, edx, target, message, first, second);
        window("input", target, message, first, second, result);
        return result;
    }

    void __stdcall nameLookup(char *const *name) {
        line("name %s", name != nullptr && *name != nullptr ? *name + 8 : "(null)");
    }

    void __stdcall movieCall(const int level, const char *name) {
        line("movie %d %s", level, name != nullptr ? name : "(null)");
    }

    void __stdcall components(const int enable, const char *path) {
        line("%s \"%s\" flag %u", enable != 0 ? "enable" : "disable", path != nullptr ? path : "(null)", read<uint32_t>(NO_WINDOW_INPUT));
    }

    void __cdecl aptPrint(const char *format, ...) {
        if (format == nullptr) {
            return;
        }
        char text[4096];
        va_list arguments;
        va_start(arguments, format);
        vsnprintf(text, sizeof(text), format, arguments);
        va_end(arguments);
        size_t length = strlen(text);
        while (length > 0 && (text[length - 1] == '\n' || text[length - 1] == '\r')) {
            text[--length] = '\0';
        }
        line("apt  %s", text);
    }

    void __stdcall gotoFrame(const uint8_t *clip, const int frame) {
        const uint8_t *state = clip != nullptr ? field<const uint8_t *>(clip, 0x4C) : nullptr;
        if (state == nullptr || frame < 0) {
            line("goto %p to %d", clip, frame);
            return;
        }
        const uint8_t *character = field<const uint8_t *>(state, 0x0C);
        line("goto %p of %d frames %d -> %d flags %08X", clip, character != nullptr ? field<int32_t>(character, 8) : -1, field<int32_t>(state, 0x18),
             frame, field<uint32_t>(state, 0x1C));
    }

    // pushad / push dword [esp + offset] ... / call / popad, then the hooked instruction bytes and a jump back
    template<size_t N>
    uintptr_t logCave(Cave &cave, const BYTE (&pushes)[N], const uintptr_t logger) {
        const uintptr_t entry = cave.here();
        cave.emit8(0x60);
        cave.emit(pushes);
        cave.call(logger);
        cave.emit8(0x61);
        return entry;
    }
}

bool instrumentation::applyUiTrace() {
    BYTE *caveMemory = allocateCave();
    if (caveMemory == nullptr) {
        return false;
    }
    Cave cave(caveMemory);

    static PatchSet set;
    set.reset();

    // push esi / push dword [esp + 8]: the lookup's name (an AsciiString *) is its only argument
    const BYTE lookupHead[5] = {0x56, 0xFF, 0x74, 0x24, 0x08};
    const BYTE pushName[4] = {0xFF, 0x74, 0x24, 0x24};
    const uintptr_t lookup = logCave(cave, pushName, reinterpret_cast<uintptr_t>(&nameLookup));
    cave.emit(lookupHead);
    cave.jmp(NAME_LOOKUP + sizeof(lookupHead));
    set.hook(NAME_LOOKUP, lookupHead, lookup);

    // mov eax, 0x00B834E6 (its frame's handler); stdcall(level, name, count, five arguments), ret 0x20
    const BYTE movieHead[5] = {0xB8, 0xE6, 0x34, 0xB8, 0x00};
    const BYTE pushLevelName[8] = {0xFF, 0x74, 0x24, 0x28, 0xFF, 0x74, 0x24, 0x28};
    const uintptr_t movie = logCave(cave, pushLevelName, reinterpret_cast<uintptr_t>(&movieCall));
    cave.emit(movieHead);
    cave.jmp(MOVIE_CALL + sizeof(movieHead));
    set.hook(MOVIE_CALL, movieHead, movie);

    // push ebp / mov ebp, esp / push ecx / push ecx; cdecl(path)
    const BYTE componentsHead[5] = {0x55, 0x8B, 0xEC, 0x51, 0x51};
    const BYTE pushDisable[6] = {0xFF, 0x74, 0x24, 0x24, 0x6A, 0x00};
    const uintptr_t disable = logCave(cave, pushDisable, reinterpret_cast<uintptr_t>(&components));
    cave.emit(componentsHead);
    cave.jmp(DISABLE_COMPONENTS + sizeof(componentsHead));
    set.hook(DISABLE_COMPONENTS, componentsHead, disable);
    const BYTE pushEnable[6] = {0xFF, 0x74, 0x24, 0x24, 0x6A, 0x01};
    const uintptr_t enable = logCave(cave, pushEnable, reinterpret_cast<uintptr_t>(&components));
    cave.emit(componentsHead);
    cave.jmp(ENABLE_COMPONENTS + sizeof(componentsHead));
    set.hook(ENABLE_COMPONENTS, componentsHead, enable);

    // push -1 / push 0x00BBE4CF (its frame's handler); thiscall(clip, frame)
    const BYTE gotoHead[7] = {0x6A, 0xFF, 0x68, 0xCF, 0xE4, 0xBB, 0x00};
    const BYTE pushClipFrame[5] = {0xFF, 0x74, 0x24, 0x24, 0x51};
    const uintptr_t jump = logCave(cave, pushClipFrame, reinterpret_cast<uintptr_t>(&gotoFrame));
    cave.emit(gotoHead);
    cave.jmp(GOTO_FRAME + sizeof(gotoHead));
    set.hook(GOTO_FRAME, gotoHead, jump);

    set.replaceSlot(TRANSLATOR_SLOT, TRANSLATE, reinterpret_cast<uintptr_t>(&translate));
    set.replaceSlot(MOUSE_SLOT, MOUSE, reinterpret_cast<uintptr_t>(&mouse));
    set.replaceSlot(SYSTEM_SLOT, SEND_SYSTEM, reinterpret_cast<uintptr_t>(&sendSystem));
    set.replaceSlot(INPUT_SLOT, SEND_INPUT, reinterpret_cast<uintptr_t>(&sendInput));
    set.replaceSlot(APT_PRINT_INIT, APT_PRINT_STUB, reinterpret_cast<uintptr_t>(&aptPrint));

    static bool prepared = false;
    if (!prepared) {
        prepared = true;
        QueryPerformanceFrequency(&frequency);
        QueryPerformanceCounter(&startedAt);
    }
    if (!commit(set, cave)) {
        VirtualFree(caveMemory, 0, MEM_RELEASE);
        return false;
    }
    return true;
}
