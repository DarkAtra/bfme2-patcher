#include <windows.h>
#include <d3d9.h>
#include <intrin.h>
#include <cstdint>
#include <cstdio>
#include <cstring>

#include "features.h"
#include "patch_set.h"
#include "terrain_textures.h"

// Terrain textures
//
// Problem: while a map loads, the game draws the ground into hundreds of textures (about 1,000 on most maps), one after another: it
// lays out the tiles of a patch, then D3DX compresses the picture (D3DXLoadSurfaceFromMemory) and makes its smaller levels
// (D3DXFilterTexture).
// With full size textures that is over 80 % of a map's loading time, nearly all of it inside D3DX, on one core.
// Fix: the game thread still lays out every patch; the two D3DX calls of each texture run on worker threads, several textures at a
// time. The idea of running D3DX on stand-in textures off the game thread, with the game thread's floating-point state, is from Ohad
// Baehr's BFME2 Accelerator (https://github.com/OhadBaehr/bfme2-accelerator, MIT, THIRD-PARTY-NOTICES.txt, aotr_texjobs.inc).
//
// The textures are the ones the game would have made, byte for byte: a worker makes the same calls of the same d3dx9_27.dll with
// the same arguments, the same source picture and the game thread's x87 control word and MXCSR, and no two textures share anything.
// D3DX gets a stand-in for the texture that answers its questions and hands out the memory of the real one, whose levels the game
// thread has locked, so no thread but the game's calls Direct3D. Whatever a stand-in cannot do is done again the game's way.
//
// The loading loop over all patches (0x004E09AE, slot 128 of the height map's vtable 0x00BE4770) returns only once every texture is
// finished and unlocked, so nothing outside it sees any of this. In updateFlatDXT1 (0x004EEE64) the two D3DX calls (0x004EEFB8,
// 0x004EEFDE) are redirected. Outside the loop (a building's foundation changes the ground) they do what they did.
//
// A worker reads a copy of the source picture, and the game frees its own right away as before: updateFlatDXT1 does not clear the
// picture, so tiles it leaves out (past the map's edge) show what the memory held, which depends on when the blocks are freed.

using namespace patching;

namespace {

    constexpr uintptr_t BUILD_ALL_SLOT = 0x00BE4970;
    constexpr uintptr_t BUILD_ALL = 0x004E09AE;
    constexpr uintptr_t LOAD_SURFACE_CALL = 0x004EEFB8;
    constexpr uintptr_t FILTER_TEXTURE_CALL = 0x004EEFDE;
    // the game's import slots, which the render thread hooks
    constexpr uintptr_t LOAD_SURFACE_IAT = 0x00BD0A1C;
    constexpr uintptr_t FILTER_TEXTURE_IAT = 0x00BD0A20;

    constexpr UINT MAX_LEVELS = 15;
    constexpr uint32_t MAX_WORKERS = 15;
    // the source pictures of this many textures are in memory at most
    constexpr uint32_t MAX_JOBS = 32;
    constexpr SIZE_T WORKER_STACK = 512 * 1024;

    using LoadSurface = HRESULT (WINAPI *)(IDirect3DSurface9 *, const PALETTEENTRY *, const RECT *, const void *, D3DFORMAT, UINT,
                                           const PALETTEENTRY *, const RECT *, DWORD, D3DCOLOR);
    using FilterTexture = HRESULT (WINAPI *)(IDirect3DBaseTexture9 *, const PALETTEENTRY *, UINT, DWORD);
    using BuildAll = void (__fastcall *)(void *terrain, void *);

    class StandInTexture;

    // a level of a stand-in texture
    class StandInSurface final : public IDirect3DSurface9 {
    public:
        StandInTexture *texture;
        UINT level;

        HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void **object) override;
        ULONG STDMETHODCALLTYPE AddRef() override { return 1; }
        ULONG STDMETHODCALLTYPE Release() override { return 1; }
        HRESULT STDMETHODCALLTYPE GetDevice(IDirect3DDevice9 **) override { return refuse(); }
        HRESULT STDMETHODCALLTYPE SetPrivateData(REFGUID, const void *, DWORD, DWORD) override { return refuse(); }
        HRESULT STDMETHODCALLTYPE GetPrivateData(REFGUID, void *, DWORD *) override { return refuse(); }
        HRESULT STDMETHODCALLTYPE FreePrivateData(REFGUID) override { return refuse(); }
        DWORD STDMETHODCALLTYPE SetPriority(DWORD) override { return refuse(); }
        DWORD STDMETHODCALLTYPE GetPriority() override { return refuse(); }
        void STDMETHODCALLTYPE PreLoad() override { refuse(); }
        D3DRESOURCETYPE STDMETHODCALLTYPE GetType() override { return D3DRTYPE_SURFACE; }
        HRESULT STDMETHODCALLTYPE GetContainer(REFIID id, void **container) override;
        HRESULT STDMETHODCALLTYPE GetDesc(D3DSURFACE_DESC *description) override;
        HRESULT STDMETHODCALLTYPE LockRect(D3DLOCKED_RECT *locked, const RECT *area, DWORD flags) override;
        HRESULT STDMETHODCALLTYPE UnlockRect() override { return D3D_OK; }
        HRESULT STDMETHODCALLTYPE GetDC(HDC *) override { return refuse(); }
        HRESULT STDMETHODCALLTYPE ReleaseDC(HDC) override { return refuse(); }

    private:
        HRESULT refuse();
    };

    // stands in for a texture whose levels are all locked; used by one thread at a time
    class StandInTexture final : public IDirect3DTexture9 {
    public:
        UINT levels = 0;
        D3DSURFACE_DESC descriptions[MAX_LEVELS] = {};
        D3DLOCKED_RECT memory[MAX_LEVELS] = {};
        StandInSurface surfaces[MAX_LEVELS];
        // D3DX asked for something the stand-in does not have
        bool refused = false;

        StandInTexture() {
            for (UINT level = 0; level < MAX_LEVELS; level++) {
                surfaces[level].texture = this;
                surfaces[level].level = level;
            }
        }

        HRESULT refuse() {
            refused = true;
            return E_NOTIMPL;
        }

        HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void **object) override {
            if (id == __uuidof(IUnknown) || id == __uuidof(IDirect3DResource9) || id == __uuidof(IDirect3DBaseTexture9)
                || id == __uuidof(IDirect3DTexture9)) {
                *object = this;
                return S_OK;
            }
            *object = nullptr;
            return E_NOINTERFACE;
        }
        ULONG STDMETHODCALLTYPE AddRef() override { return 1; }
        ULONG STDMETHODCALLTYPE Release() override { return 1; }
        HRESULT STDMETHODCALLTYPE GetDevice(IDirect3DDevice9 **) override { return refuse(); }
        HRESULT STDMETHODCALLTYPE SetPrivateData(REFGUID, const void *, DWORD, DWORD) override { return refuse(); }
        HRESULT STDMETHODCALLTYPE GetPrivateData(REFGUID, void *, DWORD *) override { return refuse(); }
        HRESULT STDMETHODCALLTYPE FreePrivateData(REFGUID) override { return refuse(); }
        DWORD STDMETHODCALLTYPE SetPriority(DWORD) override { return refuse(); }
        DWORD STDMETHODCALLTYPE GetPriority() override { return refuse(); }
        void STDMETHODCALLTYPE PreLoad() override { refuse(); }
        D3DRESOURCETYPE STDMETHODCALLTYPE GetType() override { return D3DRTYPE_TEXTURE; }
        DWORD STDMETHODCALLTYPE SetLOD(DWORD) override { return refuse(); }
        DWORD STDMETHODCALLTYPE GetLOD() override { return refuse(); }
        DWORD STDMETHODCALLTYPE GetLevelCount() override { return levels; }
        HRESULT STDMETHODCALLTYPE SetAutoGenFilterType(D3DTEXTUREFILTERTYPE) override { return refuse(); }
        D3DTEXTUREFILTERTYPE STDMETHODCALLTYPE GetAutoGenFilterType() override {
            refuse();
            return D3DTEXF_NONE;
        }
        void STDMETHODCALLTYPE GenerateMipSubLevels() override { refuse(); }
        HRESULT STDMETHODCALLTYPE GetLevelDesc(const UINT level, D3DSURFACE_DESC *description) override {
            if (level >= levels) {
                return D3DERR_INVALIDCALL;
            }
            *description = descriptions[level];
            return D3D_OK;
        }
        HRESULT STDMETHODCALLTYPE GetSurfaceLevel(const UINT level, IDirect3DSurface9 **surface) override {
            if (level >= levels) {
                return D3DERR_INVALIDCALL;
            }
            *surface = &surfaces[level];
            return D3D_OK;
        }
        HRESULT STDMETHODCALLTYPE LockRect(const UINT level, D3DLOCKED_RECT *locked, const RECT *area, DWORD) override {
            if (level >= levels) {
                return D3DERR_INVALIDCALL;
            }
            const D3DSURFACE_DESC &description = descriptions[level];
            if (area != nullptr
                && (area->left != 0 || area->top != 0 || area->right != static_cast<LONG>(description.Width)
                    || area->bottom != static_cast<LONG>(description.Height))) {
                return refuse();
            }
            *locked = memory[level];
            return D3D_OK;
        }
        HRESULT STDMETHODCALLTYPE UnlockRect(UINT) override { return D3D_OK; }
        HRESULT STDMETHODCALLTYPE AddDirtyRect(const RECT *) override { return refuse(); }
    };

    HRESULT StandInSurface::refuse() {
        return texture->refuse();
    }

    HRESULT StandInSurface::QueryInterface(REFIID id, void **object) {
        if (id == __uuidof(IUnknown) || id == __uuidof(IDirect3DResource9) || id == __uuidof(IDirect3DSurface9)) {
            *object = this;
            return S_OK;
        }
        *object = nullptr;
        return E_NOINTERFACE;
    }

    HRESULT StandInSurface::GetContainer(REFIID id, void **container) {
        return texture->QueryInterface(id, container);
    }

    HRESULT StandInSurface::GetDesc(D3DSURFACE_DESC *description) {
        return texture->GetLevelDesc(level, description);
    }

    HRESULT StandInSurface::LockRect(D3DLOCKED_RECT *locked, const RECT *area, const DWORD flags) {
        return texture->LockRect(level, locked, area, flags);
    }

    // the arguments of the game's two calls for one texture; the source rectangle lies in its caller's frame
    struct Calls {
        const void *source;
        D3DFORMAT format;
        UINT pitch;
        RECT area;
        DWORD loadFilter;
        D3DCOLOR colorKey;
        UINT sourceLevel;
        DWORD filter;
    };

    struct Job {
        IDirect3DTexture9 *texture;
        StandInTexture standIn;
        Calls calls;
        void *picture;
        size_t pictureSize;
        bool failed;
        bool done;
    };

    Job jobs[MAX_JOBS];
    // counted up by the jobs handed in, taken by a thread and finished in order; a job's place is its number modulo MAX_JOBS
    uint32_t submitted = 0;
    uint32_t taken = 0;
    uint32_t finished = 0;
    bool stopping = false;
    SRWLOCK lock = SRWLOCK_INIT;
    CONDITION_VARIABLE jobWaiting = CONDITION_VARIABLE_INIT;
    CONDITION_VARIABLE jobDone = CONDITION_VARIABLE_INIT;

    HANDLE workers[MAX_WORKERS];
    uint32_t workerCount = 0;
    uint32_t maxWaiting = 0;
    uint16_t controlWord = 0;
    uint32_t mxcsr = 0;
    LoadSurface d3dxLoadSurface = nullptr;
    FilterTexture d3dxFilterTexture = nullptr;

    // game thread: inside the loading loop, with workers
    bool building = false;
    DWORD gameThread = 0;
    // the load call was taken and the filter call is still to come
    bool loadPending = false;
    Calls pending = {};

    struct Tally {
        uint32_t textures;
        uint32_t redone;
        uint32_t levels;
        uint32_t differing;
        uint32_t outside;
        uint32_t largest;
    };

    Tally tally = {};

    template<typename Function>
    Function importedAt(const uintptr_t slot) {
        return *reinterpret_cast<const Function *>(slot);
    }

    HRESULT load(const LoadSurface function, IDirect3DSurface9 *surface, const Calls &calls) {
        return function(surface, nullptr, nullptr, calls.source, calls.format, calls.pitch, nullptr, &calls.area, calls.loadFilter,
                        calls.colorKey);
    }

    // the two calls as the game makes them, on the game thread
    HRESULT runStock(IDirect3DTexture9 *texture, const Calls &calls) {
        IDirect3DSurface9 *surface = nullptr;
        HRESULT result = texture->GetSurfaceLevel(0, &surface);
        if (FAILED(result)) {
            return result;
        }
        load(importedAt<LoadSurface>(LOAD_SURFACE_IAT), surface, calls);
        surface->Release();
        return importedAt<FilterTexture>(FILTER_TEXTURE_IAT)(texture, nullptr, calls.sourceLevel, calls.filter);
    }

    void run(Job &job) {
        StandInTexture &standIn = job.standIn;
        standIn.refused = false;
        job.failed = FAILED(load(d3dxLoadSurface, &standIn.surfaces[0], job.calls))
            || FAILED(d3dxFilterTexture(&standIn, nullptr, job.calls.sourceLevel, job.calls.filter)) || standIn.refused;
    }

    // with the lock held; runs the next job without it
    void runNext() {
        Job &job = jobs[taken++ % MAX_JOBS];
        ReleaseSRWLockExclusive(&lock);
        run(job);
        AcquireSRWLockExclusive(&lock);
        job.done = true;
        WakeConditionVariable(&jobDone);
    }

    DWORD WINAPI work(void *) {
        const uint16_t gameControlWord = controlWord;
        __asm fldcw gameControlWord
        _mm_setcsr(mxcsr);
        AcquireSRWLockExclusive(&lock);
        while (true) {
            if (taken != submitted) {
                runNext();
            } else if (stopping) {
                break;
            } else {
                SleepConditionVariableSRW(&jobWaiting, &lock, INFINITE, 0);
            }
        }
        ReleaseSRWLockExclusive(&lock);
        return 0;
    }

    void unlockLevels(IDirect3DTexture9 *texture, const UINT levels) {
        for (UINT level = 0; level < levels; level++) {
            texture->UnlockRect(level);
        }
    }

    // in a checking build: builds the texture again the game's way and compares
    void check(Job &job) {
        const StandInTexture &made = job.standIn;
        size_t bytes = 0;
        for (UINT level = 0; level < made.levels; level++) {
            bytes += static_cast<size_t>((made.descriptions[level].Width + 3) / 4 * 8) * ((made.descriptions[level].Height + 3) / 4);
        }
        BYTE *copy = static_cast<BYTE *>(HeapAlloc(GetProcessHeap(), 0, bytes));
        if (copy == nullptr) {
            tally.differing++;
            return;
        }
        for (int pass = 0; pass < 2; pass++) {
            if (pass == 1) {
                // what was made must not pass for the game's: the game's calls start from other bytes
                for (UINT level = 0; level < made.levels; level++) {
                    D3DLOCKED_RECT locked;
                    if (SUCCEEDED(job.texture->LockRect(level, &locked, nullptr, 0))) {
                        memset(locked.pBits, 0xA5, static_cast<size_t>(locked.Pitch) * ((made.descriptions[level].Height + 3) / 4));
                        job.texture->UnlockRect(level);
                    }
                }
                runStock(job.texture, job.calls);
            }
            BYTE *at = copy;
            for (UINT level = 0; level < made.levels; level++) {
                const size_t row = (made.descriptions[level].Width + 3) / 4 * 8;
                const UINT rows = (made.descriptions[level].Height + 3) / 4;
                D3DLOCKED_RECT locked;
                if (FAILED(job.texture->LockRect(level, &locked, nullptr, D3DLOCK_READONLY))) {
                    tally.differing++;
                    break;
                }
                bool same = true;
                for (UINT y = 0; y < rows; y++, at += row) {
                    const BYTE *line = static_cast<const BYTE *>(locked.pBits) + static_cast<size_t>(locked.Pitch) * y;
                    if (pass == 0) {
                        memcpy(at, line, row);
                    } else {
                        same &= memcmp(at, line, row) == 0;
                    }
                }
                job.texture->UnlockRect(level);
                if (pass == 1) {
                    tally.levels++;
                    tally.differing += same ? 0 : 1;
                }
            }
        }
        HeapFree(GetProcessHeap(), 0, copy);
    }

    // game thread: waits for the oldest job, helping with the next one while none of the workers has taken it
    void finishOldest() {
        Job &job = jobs[finished % MAX_JOBS];
        AcquireSRWLockExclusive(&lock);
        while (!job.done) {
            if (taken != submitted) {
                runNext();
            } else {
                SleepConditionVariableSRW(&jobDone, &lock, INFINITE, 0);
            }
        }
        ReleaseSRWLockExclusive(&lock);
        unlockLevels(job.texture, job.standIn.levels);
        if (job.failed) {
            runStock(job.texture, job.calls);
            tally.redone++;
        } else if (features::TERRAIN_TEXTURES_CHECK) {
            check(job);
        }
        job.texture->Release();
        finished++;
    }

    // outside the game's heap, which must see the same calls as without the patch
    bool copyPicture(Job &job, const Calls &calls) {
        const size_t size = static_cast<size_t>(calls.pitch) * calls.area.bottom;
        if (size > job.pictureSize) {
            if (job.picture != nullptr) {
                VirtualFree(job.picture, 0, MEM_RELEASE);
            }
            job.picture = VirtualAlloc(nullptr, size, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
            job.pictureSize = job.picture != nullptr ? size : 0;
        }
        if (job.picture == nullptr) {
            return false;
        }
        memcpy(job.picture, calls.source, size);
        job.calls = calls;
        job.calls.source = job.picture;
        return true;
    }

    void freePictures() {
        for (Job &job : jobs) {
            if (job.picture != nullptr) {
                VirtualFree(job.picture, 0, MEM_RELEASE);
                job.picture = nullptr;
                job.pictureSize = 0;
            }
        }
    }

    bool submit(IDirect3DTexture9 *texture, const Calls &calls) {
        if (submitted - finished == maxWaiting) {
            finishOldest();
        }
        Job &job = jobs[submitted % MAX_JOBS];
        StandInTexture &standIn = job.standIn;
        const DWORD levels = texture->GetLevelCount();
        if (levels == 0 || levels > MAX_LEVELS || !copyPicture(job, calls)) {
            return false;
        }
        for (UINT level = 0; level < levels; level++) {
            D3DSURFACE_DESC &description = standIn.descriptions[level];
            // a managed texture's memory is the system's, which D3D9 copies to the card at the first draw
            if (FAILED(texture->GetLevelDesc(level, &description)) || description.Format != D3DFMT_DXT1 || description.Pool != D3DPOOL_MANAGED
                || FAILED(texture->LockRect(level, &standIn.memory[level], nullptr, 0))) {
                unlockLevels(texture, level);
                return false;
            }
        }
        standIn.levels = levels;
        texture->AddRef();
        job.texture = texture;
        job.done = false;
        tally.textures++;
        tally.largest = standIn.descriptions[0].Width > tally.largest ? standIn.descriptions[0].Width : tally.largest;
        AcquireSRWLockExclusive(&lock);
        submitted++;
        ReleaseSRWLockExclusive(&lock);
        WakeConditionVariable(&jobWaiting);
        return true;
    }

    HRESULT WINAPI onLoadSurface(IDirect3DSurface9 *surface, const PALETTEENTRY *palette, const RECT *area, const void *source,
                                 const D3DFORMAT format, const UINT pitch, const PALETTEENTRY *sourcePalette, const RECT *sourceArea,
                                 const DWORD filter, const D3DCOLOR colorKey) {
        if (!building || GetCurrentThreadId() != gameThread || palette != nullptr || area != nullptr || sourcePalette != nullptr
            || sourceArea == nullptr) {
            if (features::TERRAIN_TEXTURES_CHECK) {
                tally.outside++;
            }
            return importedAt<LoadSurface>(LOAD_SURFACE_IAT)(surface, palette, area, source, format, pitch, sourcePalette, sourceArea, filter,
                                                             colorKey);
        }
        pending = {source, format, pitch, *sourceArea, filter, colorKey, 0, 0};
        loadPending = true;
        return D3D_OK;
    }

    HRESULT WINAPI onFilterTexture(IDirect3DBaseTexture9 *texture, const PALETTEENTRY *palette, const UINT sourceLevel, const DWORD filter) {
        if (!loadPending || GetCurrentThreadId() != gameThread) {
            return importedAt<FilterTexture>(FILTER_TEXTURE_IAT)(texture, palette, sourceLevel, filter);
        }
        loadPending = false;
        pending.sourceLevel = sourceLevel;
        pending.filter = filter;
        auto *flat = static_cast<IDirect3DTexture9 *>(texture);
        return submit(flat, pending) ? D3D_OK : runStock(flat, pending);
    }

    uint32_t processors() {
        DWORD_PTR process = 0;
        DWORD_PTR system = 0;
        uint32_t count = 0;
        if (GetProcessAffinityMask(GetCurrentProcess(), &process, &system)) {
            for (; process != 0; process &= process - 1) {
                count++;
            }
        }
        return count;
    }

    void startWorkers() {
        const HMODULE d3dx = GetModuleHandleW(L"d3dx9_27.dll");
        if (d3dx == nullptr) {
            return;
        }
        // past the game's import slots: the render thread's hooks there are for the game thread
        d3dxLoadSurface = reinterpret_cast<LoadSurface>(GetProcAddress(d3dx, "D3DXLoadSurfaceFromMemory"));
        d3dxFilterTexture = reinterpret_cast<FilterTexture>(GetProcAddress(d3dx, "D3DXFilterTexture"));
        if (d3dxLoadSurface == nullptr || d3dxFilterTexture == nullptr) {
            return;
        }
        uint16_t gameControlWord;
        __asm fnstcw gameControlWord
        controlWord = gameControlWord;
        mxcsr = _mm_getcsr();
        stopping = false;
        const uint32_t available = processors();
        const uint32_t wanted = available > MAX_WORKERS ? MAX_WORKERS : available - (available > 0 ? 1 : 0);
        for (workerCount = 0; workerCount < wanted; workerCount++) {
            const HANDLE worker = CreateThread(nullptr, WORKER_STACK, work, nullptr, STACK_SIZE_PARAM_IS_A_RESERVATION, nullptr);
            if (worker == nullptr) {
                break;
            }
            // the loading screen and the sound go first
            SetThreadPriority(worker, THREAD_PRIORITY_BELOW_NORMAL);
            workers[workerCount] = worker;
        }
        maxWaiting = workerCount * 2 > MAX_JOBS ? MAX_JOBS : workerCount * 2;
    }

    void stopWorkers() {
        AcquireSRWLockExclusive(&lock);
        stopping = true;
        ReleaseSRWLockExclusive(&lock);
        WakeAllConditionVariable(&jobWaiting);
        WaitForMultipleObjects(workerCount, workers, TRUE, INFINITE);
        for (uint32_t i = 0; i < workerCount; i++) {
            CloseHandle(workers[i]);
        }
        workerCount = 0;
    }

    void report(const DWORD milliseconds) {
        char path[MAX_PATH];
        const DWORD length = GetTempPathA(MAX_PATH, path);
        if (length == 0 || length + 32 > MAX_PATH) {
            return;
        }
        strcat_s(path, "bfme2-terrain-textures.txt");
        FILE *file = nullptr;
        if (fopen_s(&file, path, "a") != 0) {
            return;
        }
        fprintf(file, "%u textures up to %u wide in %lu ms, %u levels compared, %u differ, %u redone the game's way, %u load calls outside\n",
                tally.textures, tally.largest, milliseconds, tally.levels, tally.differing, tally.redone, tally.outside);
        fclose(file);
    }

    void __fastcall buildAll(void *terrain, void *) {
        const auto original = reinterpret_cast<BuildAll>(BUILD_ALL);
        if (building) {
            original(terrain, nullptr);
            return;
        }
        const DWORD start = GetTickCount();
        startWorkers();
        if (workerCount == 0) {
            original(terrain, nullptr);
            return;
        }
        gameThread = GetCurrentThreadId();
        building = true;
        original(terrain, nullptr);
        building = false;
        while (finished != submitted) {
            finishOldest();
        }
        stopWorkers();
        freePictures();
        if (features::TERRAIN_TEXTURES_CHECK) {
            report(GetTickCount() - start);
        }
    }
}

bool applyTerrainTextures() {
    static PatchSet set;
    set.reset();
    set.replaceSlot(BUILD_ALL_SLOT, BUILD_ALL, reinterpret_cast<uintptr_t>(&buildAll));
    const BYTE loadCall[5] = {0xE8, 0x1B, 0xFD, 0x54, 0x00};
    set.redirectCall(LOAD_SURFACE_CALL, loadCall, reinterpret_cast<uintptr_t>(&onLoadSurface));
    const BYTE filterCall[5] = {0xE8, 0xEF, 0xFC, 0x54, 0x00};
    set.redirectCall(FILTER_TEXTURE_CALL, filterCall, reinterpret_cast<uintptr_t>(&onFilterTexture));
    // the thunks the two D3DX calls went through: jmp [import slot]
    const BYTE loadThunk[6] = {0xFF, 0x25, 0x1C, 0x0A, 0xBD, 0x00};
    set.expect(0x00A3ECD8, loadThunk);
    const BYTE filterThunk[6] = {0xFF, 0x25, 0x20, 0x0A, 0xBD, 0x00};
    set.expect(0x00A3ECD2, filterThunk);
    // push ebp / mov ebp, esp / sub esp, 0x10 / push ebx / push esi / mov esi, ecx: takes only `this`
    const BYTE buildAllHead[10] = {0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x10, 0x53, 0x56, 0x8B, 0xF1};
    set.expect(BUILD_ALL, buildAllHead);
    return commit(set, Cave(nullptr));
}
