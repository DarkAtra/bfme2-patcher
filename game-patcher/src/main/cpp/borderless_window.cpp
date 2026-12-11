#include <windows.h>
#include <cstdint>
#include <cstring>

#include "borderless_window.h"
#include "game_memory.h"
#include "patch_set.h"

// Borderless window
//
// With -borderless on the game's command line the game runs in a window without a frame that always covers its whole monitor,
// whatever resolution the options set: Direct3D draws at that resolution and stretches the picture to the window when it presents.
// Alt-tab needs no device reset, as the game never holds the screen exclusively.
//
// The display's windowed flag (Display + 0x18, read by the device setup and Reset_D3D_Device) is GlobalData's Windowed (-win), read at
// 0x00446585; it is set instead. GlobalData's flag stays as it is, as it also turns edge scrolling off (0x00838EBA, 0x0083AC4A), and so
// does WinMain's (0x00DC3C68, -win): the window keeps the fullscreen style without caption and frame (0x0040239E), and the window
// procedure (0x004016F8) keeps holding back window moves, sizing and the screen saver.
//
// The display sizes the window to the resolution when it creates or resets the device in a window (Set_Render_Device 0x00524AEA,
// Set_Device_Resolution 0x005225C1) and the main menu when the resolution changes (ResetResolution 0x0091B18D); these SetWindowPos
// calls size it to its monitor instead. For a windowed display W3DDisplay::init sets the immediate present interval and leaves the
// cursor free (0x004466DC); it now keeps vsync and fits the window to its monitor, then clips the cursor to it as for fullscreen
// (0x004466E7). The window procedure clips it again on each activation, around Reset_D3D_Device (0x0040193B), which does nothing for
// a windowed display; deactivation frees it as before.
//
// The mouse's window coordinates are scaled to the resolution: those of the button and move messages where the window procedure hands
// them to the mouse (Win32Mouse::addWin32Event, 0x00401BEA), the wheel's where Win32Mouse::translateEvent converts them from the
// screen (0x00441286), and back where Win32Mouse::setPosition moves the cursor (0x00441458). Before WinMain creates the window
// (0x00402B68) the process is made DPI aware, so that the window covers the monitor's pixels when Windows scales the desktop.

using namespace patching;

namespace {

    constexpr uintptr_t APPLICATION_HWND = 0x00DC3C64;
    constexpr uintptr_t BACK_BUFFER_WIDTH = 0x00DD2FF8;
    constexpr uintptr_t BACK_BUFFER_HEIGHT = 0x00DD2FFC;
    constexpr uintptr_t INITIALIZE_APP_WINDOWS = 0x0040231B;
    constexpr uintptr_t CLIP_CURSOR_TO_CLIENT = 0x004429E2;
    constexpr uintptr_t RESET_D3D_DEVICE = 0x00442A44;
    constexpr uintptr_t ADD_WIN32_EVENT = 0x00441370;

    constexpr uintptr_t WINDOW_CREATION_CALL = 0x00402B68;
    constexpr uintptr_t WINDOWED_FLAG = 0x00446585;
    constexpr uintptr_t WINDOWED_BRANCH = 0x004466DC;
    constexpr uintptr_t CLIP_CURSOR_CALL = 0x004466E7;
    constexpr uintptr_t DEVICE_RESET_CALL = 0x0040193B;
    constexpr uintptr_t MOUSE_EVENT_CALL = 0x00401BEA;
    constexpr uintptr_t WHEEL_SCREEN_TO_CLIENT = 0x00441286;
    constexpr uintptr_t CURSOR_CLIENT_TO_SCREEN = 0x00441458;

    struct WindowPosCall {
        uintptr_t flagsPush;
        uintptr_t call;
    };

    // push SWP_NOMOVE | SWP_NOZORDER on the windowed branch, and its call [SetWindowPos]
    constexpr WindowPosCall SET_WINDOW_POS_CALLS[] = {{0x005225B6, 0x005225C1}, {0x00524AE2, 0x00524AEA}, {0x0091B17A, 0x0091B18D}};

    bool windowFitted;

    HWND gameWindow() {
        return read<HWND>(APPLICATION_HWND);
    }

    // the pixel of a line `to` pixels long that holds the centre of pixel `value` of a line `from` pixels long
    LONG rescale(const LONG value, const LONG from, const LONG to) {
        const long long numerator = (2LL * value + 1) * to;
        const long long denominator = 2LL * from;
        long long quotient = numerator / denominator;
        if (numerator % denominator != 0 && numerator < 0) {
            quotient--;
        }
        return static_cast<LONG>(quotient);
    }

    bool sizes(SIZE &window, SIZE &picture) {
        RECT client;
        if (!GetClientRect(gameWindow(), &client)) {
            return false;
        }
        window = {client.right - client.left, client.bottom - client.top};
        picture = {read<LONG>(BACK_BUFFER_WIDTH), read<LONG>(BACK_BUFFER_HEIGHT)};
        return window.cx > 0 && window.cy > 0 && picture.cx > 0 && picture.cy > 0;
    }

    void windowToPicture(POINT &point) {
        SIZE window;
        SIZE picture;
        if (sizes(window, picture)) {
            point.x = rescale(point.x, window.cx, picture.cx);
            point.y = rescale(point.y, window.cy, picture.cy);
        }
    }

    void pictureToWindow(POINT &point) {
        SIZE window;
        SIZE picture;
        if (sizes(window, picture)) {
            point.x = rescale(point.x, picture.cx, window.cx);
            point.y = rescale(point.y, picture.cy, window.cy);
        }
    }

    BOOL fitToMonitor(const HWND window, const HWND insertAfter, const UINT flags) {
        MONITORINFO monitor = {};
        monitor.cbSize = sizeof(monitor);
        if (!GetMonitorInfoW(MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST), &monitor)) {
            return FALSE;
        }
        const RECT &area = monitor.rcMonitor;
        return SetWindowPos(window, insertAfter, area.left, area.top, area.right - area.left, area.bottom - area.top,
                            flags & ~(SWP_NOMOVE | SWP_NOSIZE));
    }

    uint32_t __cdecl createWindow(const uint32_t showCommand, const uint32_t windowed) {
        SetProcessDPIAware();
        return reinterpret_cast<uint32_t (__cdecl *)(uint32_t, uint32_t)>(INITIALIZE_APP_WINDOWS)(showCommand, windowed);
    }

    BOOL WINAPI setWindowPos(const HWND window, const HWND insertAfter, int, int, int, int, const UINT flags) {
        return fitToMonitor(window, insertAfter, flags);
    }

    void __cdecl displayInitialised() {
        fitToMonitor(gameWindow(), nullptr, SWP_NOZORDER);
        windowFitted = true;
        reinterpret_cast<void (__cdecl *)()>(CLIP_CURSOR_TO_CLIENT)();
    }

    void __cdecl activationChanged(const uint32_t active) {
        reinterpret_cast<void (__cdecl *)(uint32_t)>(RESET_D3D_DEVICE)(active);
        if (windowFitted && static_cast<BYTE>(active) != 0) {
            reinterpret_cast<void (__cdecl *)()>(CLIP_CURSOR_TO_CLIENT)();
        }
    }

    void __fastcall addMouseEvent(void *mouse, void *, const UINT message, const WPARAM wParam, const LPARAM lParam, const DWORD time) {
        LPARAM position = lParam;
        if (message != WM_MOUSEWHEEL) {
            POINT point = {static_cast<short>(LOWORD(lParam)), static_cast<short>(HIWORD(lParam))};
            windowToPicture(point);
            position = MAKELPARAM(point.x, point.y);
        }
        reinterpret_cast<void (__thiscall *)(void *, UINT, WPARAM, LPARAM, DWORD)>(ADD_WIN32_EVENT)(mouse, message, wParam, position, time);
    }

    BOOL WINAPI screenToPicture(const HWND window, const LPPOINT point) {
        const BOOL converted = ScreenToClient(window, point);
        if (converted) {
            windowToPicture(*point);
        }
        return converted;
    }

    BOOL WINAPI pictureToScreen(const HWND window, const LPPOINT point) {
        pictureToWindow(*point);
        return ClientToScreen(window, point);
    }

    // call [import] -> call target / nop
    void callInstead(PatchSet &set, const uintptr_t address, const BYTE (&importCall)[6], const uintptr_t target) {
        BYTE replacement[6];
        replacement[0] = 0xE8;
        const auto displacement = static_cast<int32_t>(target - (address + 5));
        memcpy(replacement + 1, &displacement, sizeof(displacement));
        replacement[5] = 0x90;
        set.replace(address, importCall, replacement);
    }
}

bool applyBorderlessWindow() {
    static PatchSet set;
    set.reset();

    // mov al, [0x00DC3C68] (WinMain's windowed flag) / mov edi, [ebp + 8] / push eax / push [ebp + 0x14] (nCmdShow)
    const BYTE windowArguments[12] = {0xA0, 0x68, 0x3C, 0xDC, 0x00, 0x8B, 0x7D, 0x08, 0x50, 0xFF, 0x75, 0x14};
    set.expect(WINDOW_CREATION_CALL - 12, windowArguments);
    // call initializeAppWindows
    const BYTE windowCreation[5] = {0xE8, 0xAE, 0xF7, 0xFF, 0xFF};
    set.redirectCall(WINDOW_CREATION_CALL, windowCreation, reinterpret_cast<uintptr_t>(&createWindow));

    // mov ecx, [TheWritableGlobalData]
    const BYTE globalData[6] = {0x8B, 0x0D, 0x64, 0x43, 0xDE, 0x00};
    set.expect(WINDOWED_FLAG - 6, globalData);
    // mov cl, [ecx + 0x2C] (Windowed) -> mov cl, 1 / nop
    const BYTE windowedFlag[3] = {0x8A, 0x49, 0x2C};
    const BYTE windowed[3] = {0xB1, 0x01, 0x90};
    set.replace(WINDOWED_FLAG, windowedFlag, windowed);
    // push ecx / mov ecx, esi / call [eax + 0x50] (Display::setWindowed)
    const BYTE setWindowed[6] = {0x51, 0x8B, 0xCE, 0xFF, 0x50, 0x50};
    set.expect(WINDOWED_FLAG + 3, setWindowed);

    // test al, al (the display is windowed)
    const BYTE windowedTest[2] = {0x84, 0xC0};
    set.expect(WINDOWED_BRANCH - 2, windowedTest);
    // je 0x004466E7 (fullscreen: clip the cursor) -> jmp
    const BYTE windowedBranch[2] = {0x74, 0x09};
    const BYTE likeFullscreen[2] = {0xEB, 0x09};
    set.replace(WINDOWED_BRANCH, windowedBranch, likeFullscreen);
    // push ebx (0) / call Set_Swap_Interval / pop ecx / jmp 0x004466EC
    const BYTE swapInterval[9] = {0x53, 0xE8, 0x5C, 0x07, 0x0D, 0x00, 0x59, 0xEB, 0x05};
    set.expect(WINDOWED_BRANCH + 2, swapInterval);
    // call clipCursorToClient
    const BYTE clipCursor[5] = {0xE8, 0xF6, 0xC2, 0xFF, 0xFF};
    set.redirectCall(CLIP_CURSOR_CALL, clipCursor, reinterpret_cast<uintptr_t>(&displayInitialised));
    // or edi, -1
    const BYTE afterClip[3] = {0x83, 0xCF, 0xFF};
    set.expect(CLIP_CURSOR_CALL + 5, afterClip);

    const BYTE windowPosFlags[2] = {0x6A, SWP_NOMOVE | SWP_NOZORDER};
    const BYTE setWindowPosCall[6] = {0xFF, 0x15, 0xEC, 0x08, 0xBD, 0x00};
    for (const WindowPosCall &site : SET_WINDOW_POS_CALLS) {
        set.expect(site.flagsPush, windowPosFlags);
        callInstead(set, site.call, setWindowPosCall, reinterpret_cast<uintptr_t>(&setWindowPos));
    }

    // mov al, [0x00DC3C6A] (active) / push eax
    const BYTE activeArgument[6] = {0xA0, 0x6A, 0x3C, 0xDC, 0x00, 0x50};
    set.expect(DEVICE_RESET_CALL - 6, activeArgument);
    // call Reset_D3D_Device
    const BYTE deviceReset[5] = {0xE8, 0x04, 0x11, 0x04, 0x00};
    set.redirectCall(DEVICE_RESET_CALL, deviceReset, reinterpret_cast<uintptr_t>(&activationChanged));

    // push [ebp + 0x14] (lParam) / push [ebp + 0x10] (wParam) / push edi (message)
    const BYTE mouseEventArguments[7] = {0xFF, 0x75, 0x14, 0xFF, 0x75, 0x10, 0x57};
    set.expect(MOUSE_EVENT_CALL - 7, mouseEventArguments);
    // call Win32Mouse::addWin32Event
    const BYTE mouseEvent[5] = {0xE8, 0x81, 0xF7, 0x03, 0x00};
    set.redirectCall(MOUSE_EVENT_CALL, mouseEvent, reinterpret_cast<uintptr_t>(&addMouseEvent));

    // push [APPLICATION_HWND]
    const BYTE wheelWindow[6] = {0xFF, 0x35, 0x64, 0x3C, 0xDC, 0x00};
    set.expect(WHEEL_SCREEN_TO_CLIENT - 12, wheelWindow);
    // call [ScreenToClient]
    const BYTE screenToClient[6] = {0xFF, 0x15, 0x90, 0x08, 0xBD, 0x00};
    callInstead(set, WHEEL_SCREEN_TO_CLIENT, screenToClient, reinterpret_cast<uintptr_t>(&screenToPicture));

    // call [ClientToScreen]
    const BYTE clientToScreen[6] = {0xFF, 0x15, 0x9C, 0x08, 0xBD, 0x00};
    callInstead(set, CURSOR_CLIENT_TO_SCREEN, clientToScreen, reinterpret_cast<uintptr_t>(&pictureToScreen));
    // push [ebp - 4] / push [ebp - 8] / call [SetCursorPos]
    const BYTE setCursorPos[12] = {0xFF, 0x75, 0xFC, 0xFF, 0x75, 0xF8, 0xFF, 0x15, 0x98, 0x08, 0xBD, 0x00};
    set.expect(CURSOR_CLIENT_TO_SCREEN + 6, setCursorPos);

    return commit(set, Cave(nullptr));
}
