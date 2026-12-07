#include <windows.h>
#include <intrin.h>
#include <cstdint>
#include <cstring>

#include "command_line.h"
#include "instrumentation/auto_skirmish.h"
#include "instrumentation/call_timing.h"
#include "instrumentation/d3d_call_stats.h"
#include "instrumentation/demand_load_log.h"
#include "instrumentation/full_memory_dump.h"
#include "instrumentation/headless.h"
#include "instrumentation/instrumentation.h"
#include "instrumentation/lobby_refresh_test.h"
#include "instrumentation/logic_crc_log.h"
#include "instrumentation/move_order_log.h"
#include "instrumentation/move_test.h"
#include "instrumentation/network_stats.h"
#include "instrumentation/pathfinder_timing.h"
#include "instrumentation/stats.h"
#include "instrumentation/test_banner.h"
#include "instrumentation/ui_trace.h"
#include "patches.h"
#include "render_thread.h"

// The measuring tools, applied after the patches when the game is started with -debugmode (the updater adds it in debug mode).
// They record what the game does (the timers in a file mapping that the harness reads, the network stats in files) and change
// nothing about how it runs, except the test aids: the auto skirmish (only with -autoskirmish) sets up the game a -file start
// plays, the headless mode (only with -headless) draws nothing and ignores a minimised window, and the test banner (not with
// -headless) draws the harness's line on the screen. The logic CRC log (only with -logcrc) computes the logic's CRC every few
// seconds, which costs a moment each time; the demand load log (only with -loadlog) writes a line for every asset loaded on demand;
// the move order log (only with -movelog) follows the units of move orders through the pathfinder. The move test (only with -movetest
// <scenario>) is a test aid: it gives the local player's battalions scripted move orders and ends the game when they are done. The lobby
// refresh test (only with -lobbyrefresh) is one too: it makes a game setup screen rebuild its rows once a second.
// Their hooks sit on functions and call sites the patches leave alone. Without -debugmode none of this is applied.

namespace {

    instrumentation::Stats *statsBlock = nullptr;

    bool applyStats() {
        return instrumentation::createStats() != nullptr;
    }
}

instrumentation::Stats *instrumentation::createStats() {
    if (statsBlock != nullptr) {
        return statsBlock;
    }

    HANDLE mapping = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, STATS_BYTES, L"Local\\GamePatcherStats");
    if (mapping == nullptr) {
        return nullptr;
    }
    // another game on this machine (or the offline test) owns the block: leave it to that one, this game runs without the timers
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        CloseHandle(mapping);
        return nullptr;
    }
    void *view = MapViewOfFile(mapping, FILE_MAP_ALL_ACCESS, 0, 0, STATS_BYTES);
    if (view == nullptr) {
        CloseHandle(mapping);
        return nullptr;
    }

    statsBlock = static_cast<Stats *>(view);
    memset(statsBlock, 0, sizeof(Stats));

    LARGE_INTEGER frequency, before, after;
    QueryPerformanceFrequency(&frequency);
    QueryPerformanceCounter(&before);
    const uint64_t cyclesBefore = __rdtsc();
    Sleep(20);
    QueryPerformanceCounter(&after);
    const uint64_t cyclesAfter = __rdtsc();
    statsBlock->tscKHz = static_cast<uint32_t>((cyclesAfter - cyclesBefore) * frequency.QuadPart / ((after.QuadPart - before.QuadPart) * 1000));
    // last: a reader that finds the magic finds the block complete
    memcpy(statsBlock->magic, "GPSTATS1", sizeof(statsBlock->magic));
    return statsBlock;
}

instrumentation::Stats *instrumentation::stats() {
    return statsBlock;
}

void instrumentation::apply(const wchar_t *(&failed)[MAX_FAILED_PATCHES], size_t &count) {
    runPatch(true, L"Statistics block", applyStats, failed, count);
    const bool timers = stats() != nullptr;
    runPatch(timers, L"Scope timers", applyPathfinderTiming, failed, count);
    runPatch(timers, L"Call timers", applyCallTiming, failed, count);
    // the render thread is the D3D hooks' client when it is applied, and there is one at a time
    runPatch(timers && hasArgument(L"-d3dstats") && renderThreadGameThread() == 0, L"D3D call stats", applyD3dCallStats, failed, count);
    runPatch(true, L"Network stats", applyNetworkStats, failed, count);
    runPatch(fullMemoryDumpRequested(), L"Full memory dump", applyFullMemoryDump, failed, count);
    runPatch(hasArgument(L"-autoskirmish"), L"Auto skirmish", applyAutoSkirmish, failed, count);
    runPatch(hasArgument(L"-headless"), L"Headless", applyHeadless, failed, count);
    runPatch(hasArgument(L"-logcrc"), L"Logic CRC log", applyLogicCrcLog, failed, count);
    runPatch(hasArgument(L"-loadlog"), L"Demand load log", applyDemandLoadLog, failed, count);
    runPatch(hasArgument(L"-movelog"), L"Move order log", applyMoveOrderLog, failed, count);
    runPatch(hasArgument(L"-movetest"), L"Move test", applyMoveTest, failed, count);
    runPatch(hasArgument(L"-lobbyrefresh"), L"Lobby refresh test", applyLobbyRefreshTest, failed, count);
    runPatch(hasArgument(L"-uitrace"), L"UI trace", applyUiTrace, failed, count);
    runPatch(!hasArgument(L"-headless"), L"Test banner", applyTestBanner, failed, count);
}
