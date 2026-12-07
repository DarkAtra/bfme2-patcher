#include <windows.h>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "game_memory.h"
#include "patch_set.h"
#include "random_faction_pool.h"
#include "random_faction_pool_picker.h"

// Random faction pool picker
//
// Problem: the lobby needs a picker for a seat's Random pool (random_faction_pool.cpp).
// Fix: the game setup screen (MpGameSetup: the skirmish, LAN and online lobbies) gets commands and externs for a pool panel in its
// movie, filed by its constructor in front of the stock OnSortName block (0x00845C2B, ebx the screen), after pySAGE's
// faction-variants patch (https://github.com/ClementJ18/pySAGE, sage_patch/docs/faction-variants.md, "Random pools"). The panel's
// state lives here, so the movie only shows it and reports clicks:
//
// - MpGameSetup::RandomPoolOpen "<seat>" opens the panel on a seat the player may change (its faction box shown and enabled),
//   ticked as its pool, or every faction for a seat on anything else. RandomPoolToggle "<template name>" ticks or clears a faction,
//   RandomPoolPreset "all" / "good" / "evil" ticks those (Evil = No / Yes), RandomPoolCancel closes it, and RandomPoolAccept asks
//   for the ticked pool (every faction: plain Random) the way a pick in the faction box does (0x00844177): through the screen's
//   strategy object (+0x58, vtable +0x28), which sets it in skirmish and for the host and sends a request from a client; then the
//   seat is redrawn (0x00843B4C). Nothing ticked: Accept does nothing.
// - externs MpGameSetup::RandomPoolShown ("1" while open), RandomPoolAcceptable ("1" with something ticked),
//   RandomPoolChecked:<template name> ("1" ticked), RandomPoolSeat<seat> ("2" the faction box is shown and enabled, "1" shown and
//   disabled, "0" hidden or missing).
// - The movie's panel blocks the lobby's windows the way the stock popups do, with _root.DisableComponents() while open and
//   EnableComponents() when closed; without a path these only set and clear the engine's "no window input" flag (0x00DE8A04),
//   so no window's enabled state changes.
// - The movie runs no script every frame (clips looping over a frame script broke leaving a LAN game lobby about every second
//   time: notes/25). Its buttons sync it after their command (_root.RandomPoolSync()); the patcher calls into it the way the
//   stock SetReadyState (0x0084211D) does, through the engine's movie call (0x0062279C) on the level the screen's strategy names
//   (vtable +0x58): _root.RandomPoolSeat("<seat>", "<RandomPoolSeat value>") when a seat's value changes, checked after the setup
//   screen's update (0x00846A2C; its calls from the LAN 0x008493F9, skirmish 0x00928D56 and online 0x009AFDCD screens come
//   through here) under the update's own condition, and _root.RandomPoolSync() after Escape closed the panel.
// - Escape: the lobby screens take it in their key method, which leaves the screen: AptSkirmish 0x00929551 and AptLanLobby
//   0x00847E55 (thiscall(message, key, state)), the online screens 0x009AFDEC (thiscall(window, message, key, state); in one
//   state it hands Escape to the movie's EscapeKeyPressed). While the panel is open (only ever on the lobby that is up, which
//   gets the key), Escape is used up there and its release closes the panel, as Cancel does.

using namespace patching;
using namespace random_faction_pool;

namespace {

    constexpr uintptr_t COMMAND_BLOCK = 0x00845C2B;
    constexpr uintptr_t COMMAND_BLOCK_RESUME = 0x00845C30;
    // thiscall(int message, int key, int state), ret 0xC / thiscall(window, int message, int key, int state), ret 0x10; 1: used
    constexpr uintptr_t SKIRMISH_KEY_SLOT = 0x00C7E868;
    constexpr uintptr_t SKIRMISH_KEY = 0x00929551;
    constexpr uintptr_t LAN_KEY_SLOT = 0x00C54710;
    constexpr uintptr_t LAN_KEY = 0x00847E55;
    constexpr uintptr_t ONLINE_KEY_SLOTS[3] = {0x00C88AC8, 0x00C8BCE8, 0x00C8BD80};
    constexpr uintptr_t ONLINE_KEY = 0x009AFDEC;
    constexpr int MESSAGE_KEY = 0x15;
    constexpr uint8_t KEY_ESCAPE = 0x01;
    constexpr int KEY_STATE_UP = 0x01;

    constexpr uintptr_t THE_PLAYER_TEMPLATE_STORE = 0x00DE3B10;
    constexpr uintptr_t THE_NAME_KEY_GENERATOR = 0x00DD90E4;

    // thiscall(AsciiString *, const char *), ret 4 / thiscall(AsciiString *)
    constexpr uintptr_t ASCII_STRING_CONSTRUCT = 0x004374E0;
    constexpr uintptr_t ASCII_STRING_RELEASE = 0x00435D50;
    // thiscall(functor *, const uint32_t (&)[4] {object, -, member, 0}), ret 4
    constexpr uintptr_t FUNCTOR_CONSTRUCT = 0x00A02F80;
    // thiscall(map, AsciiString *name, functor), ret 8 / thiscall(map, AsciiString *name, int index, functor), ret 0xC
    constexpr uintptr_t COMMAND_INSERT = 0x0092B062;
    constexpr uintptr_t EXTERN_INSERT = 0x0092B0C7;
    constexpr int32_t SCREEN_COMMANDS = 0x04;
    constexpr int32_t SCREEN_EXTERNS = 0x10;

    // thiscall(screen's game info holder), the game info or null / thiscall(GameInfo, int), ret 4
    constexpr uintptr_t GET_GAME_INFO = 0x0083FF11;
    constexpr uintptr_t GAME_INFO_GET_SLOT = 0x00800B55;
    // thiscall(PlayerTemplateStore, int), ret 4: the final override / thiscall(NameKeyGenerator, key), ret 4: the name
    constexpr uintptr_t FIND_TEMPLATE_BY_INDEX = 0x005FCAD9;
    constexpr uintptr_t KEY_TO_NAME = 0x00548700;
    // thiscall(screen, GameSlot *, int seat, bool), ret 0xC
    constexpr uintptr_t REDRAW_SEAT = 0x00843B4C;
    constexpr uintptr_t WAR_OF_THE_RING_IS_HISTORICAL = 0x00975942;
    // thiscall(screen), the "something changed" bool
    constexpr uintptr_t SETUP_UPDATE = 0x00846A2C;
    constexpr uintptr_t SETUP_UPDATE_CALLS[3] = {0x008493F9, 0x00928D56, 0x009AFDCD};
    // stdcall(int level, const char *name, int count, const char *arguments[5]), ret 0x20: calls _level<level>.<name>(arguments...)
    constexpr uintptr_t MOVIE_CALL = 0x0062279C;

    constexpr int32_t SCREEN_GAME_INFO = 0x5C;
    constexpr int32_t SCREEN_STRATEGY = 0x58;
    constexpr int32_t STRATEGY_REQUEST_TEMPLATE = 0x28;
    constexpr int32_t STRATEGY_MOVIE_LEVEL = 0x58;
    // while set, the setup screen's update leaves its seats and the movie alone
    constexpr int32_t SCREEN_UPDATE_HELD = 0x2C3;
    constexpr int32_t SCREEN_MODE = 0x7C;
    constexpr int32_t SCREEN_WAR_OF_THE_RING = 0x60;
    constexpr int32_t SCREEN_FACTION_REQUEST_PENDING = 0x2C4;
    constexpr int32_t SCREEN_HISTORICAL_FLAGS[4] = {0x2BF, 0x2C2, 0x2B9, 0x2BE};
    constexpr int32_t SCREEN_FACTION_BOXES = 0x334;
    constexpr int32_t WINDOW_STATUS = 0x08;
    constexpr uint32_t WINDOW_ENABLED = 0x08;
    constexpr uint32_t WINDOW_HIDDEN = 0x10;
    constexpr int32_t SLOT_TEMPLATE = 0x18;
    constexpr int SEATS = 8;

    constexpr int32_t STORE_BEGIN = 0x0C;
    constexpr int32_t STORE_END = 0x10;
    constexpr int32_t TEMPLATE_SIZE = 0x1DC;
    constexpr int32_t TEMPLATE_NAME_KEY = 0x10;
    constexpr int32_t TEMPLATE_IS_OBSERVER = 0x150;
    constexpr int32_t TEMPLATE_PLAYABLE = 0x151;
    constexpr int32_t TEMPLATE_EVIL = 0x1BC;

    uintptr_t panelScreen = 0;
    int panelSeat = -1;
    uint32_t panelMask = 0;
    uintptr_t seatsScreen = 0;
    int seatsShown[SEATS] = {};

    typedef void (__fastcall *AsciiStringConstruct)(void **string, void *, const char *text);
    typedef void (__fastcall *AsciiStringRelease)(void **string, void *);
    typedef void (__fastcall *FunctorConstruct)(void **functor, void *, const uint32_t *data);
    typedef void (__fastcall *CommandInsert)(void *map, void *, void **name, void *functor);
    typedef void (__fastcall *ExternInsert)(void *map, void *, void **name, int index, void *functor);
    typedef void *(__fastcall *ThisGetter)(void *object, void *);
    typedef void *(__fastcall *IndexGetter)(void *object, void *, int index);
    typedef bool (__fastcall *RequestTemplate)(void *strategy, void *, void *slot, int playerTemplate);
    typedef void (__fastcall *RedrawSeat)(void *screen, void *, void *slot, int seat, int force);
    typedef bool (__fastcall *IsHistorical)(void *warOfTheRing, void *);
    typedef int (__fastcall *ScreenKey)(uint8_t *screen, void *, int message, int key, int state);
    typedef int (__fastcall *OnlineScreenKey)(uint8_t *screen, void *, void *window, int message, int key, int state);
    typedef bool (__fastcall *SetupUpdate)(uint8_t *screen, void *);
    typedef int (__fastcall *MovieLevel)(void *strategy, void *);
    typedef void *(__stdcall *MovieCall)(int level, const char *name, int count, const char *, const char *, const char *, const char *,
                                         const char *);

    void *makeFunctor(uint8_t *screen, const uintptr_t handler) {
        const uint32_t data[4] = {reinterpret_cast<uint32_t>(screen), 0, static_cast<uint32_t>(handler), 0};
        void *functor = nullptr;
        reinterpret_cast<FunctorConstruct>(FUNCTOR_CONSTRUCT)(&functor, nullptr, data);
        return functor;
    }

    void fileCommand(uint8_t *screen, const char *name, const uintptr_t handler) {
        void *string = nullptr;
        reinterpret_cast<AsciiStringConstruct>(ASCII_STRING_CONSTRUCT)(&string, nullptr, name);
        reinterpret_cast<CommandInsert>(COMMAND_INSERT)(screen + SCREEN_COMMANDS, nullptr, &string, makeFunctor(screen, handler));
        reinterpret_cast<AsciiStringRelease>(ASCII_STRING_RELEASE)(&string, nullptr);
    }

    void fileExtern(uint8_t *screen, const char *name, const uintptr_t handler, const int index) {
        void *string = nullptr;
        reinterpret_cast<AsciiStringConstruct>(ASCII_STRING_CONSTRUCT)(&string, nullptr, name);
        reinterpret_cast<ExternInsert>(EXTERN_INSERT)(screen + SCREEN_EXTERNS, nullptr, &string, index, makeFunctor(screen, handler));
        reinterpret_cast<AsciiStringRelease>(ASCII_STRING_RELEASE)(&string, nullptr);
    }

    void *gameInfoOf(uint8_t *screen) {
        return reinterpret_cast<ThisGetter>(GET_GAME_INFO)(field<void *>(screen, SCREEN_GAME_INFO), nullptr);
    }

    void *seatSlot(uint8_t *screen, const int seat) {
        void *gameInfo = gameInfoOf(screen);
        return gameInfo == nullptr ? nullptr : reinterpret_cast<IndexGetter>(GAME_INFO_GET_SLOT)(gameInfo, nullptr, seat);
    }

    uint32_t factionBoxStatus(const uint8_t *screen, const int seat) {
        const auto *box = field<const uint8_t *>(screen, SCREEN_FACTION_BOXES + seat * 4);
        return box == nullptr ? WINDOW_HIDDEN : field<uint32_t>(box, WINDOW_STATUS);
    }

    // 2: the faction box shown and enabled, 1: shown and disabled, 0: hidden or missing
    int seatValue(const uint8_t *screen, const int seat) {
        const uint32_t status = factionBoxStatus(screen, seat);
        if ((status & WINDOW_HIDDEN) != 0) {
            return 0;
        }
        return (status & WINDOW_ENABLED) != 0 ? 2 : 1;
    }

    void callMovie(uint8_t *screen, const char *name, const int count, const char *first, const char *second) {
        void *strategy = field<void *>(screen, SCREEN_STRATEGY);
        if (strategy == nullptr) {
            return;
        }
        const int level = slot<MovieLevel>(strategy, STRATEGY_MOVIE_LEVEL)(strategy, nullptr);
        reinterpret_cast<MovieCall>(MOVIE_CALL)(level, name, count, first, second, nullptr, nullptr, nullptr);
    }

    int templateCount() {
        const auto *store = read<const uint8_t *>(THE_PLAYER_TEMPLATE_STORE);
        return store == nullptr ? 0 : (field<int32_t>(store, STORE_END) - field<int32_t>(store, STORE_BEGIN)) / TEMPLATE_SIZE;
    }

    // the final override of template `index` when it is a playable side, else null
    const uint8_t *playableTemplate(const int index) {
        void *store = read<void *>(THE_PLAYER_TEMPLATE_STORE);
        if (store == nullptr || index < 0 || index >= templateCount()) {
            return nullptr;
        }
        const auto *playerTemplate = static_cast<const uint8_t *>(reinterpret_cast<IndexGetter>(FIND_TEMPLATE_BY_INDEX)(store, nullptr, index));
        if (playerTemplate == nullptr || field<uint8_t>(playerTemplate, TEMPLATE_PLAYABLE) == 0
            || field<uint8_t>(playerTemplate, TEMPLATE_IS_OBSERVER) != 0) {
            return nullptr;
        }
        return playerTemplate;
    }

    const char *templateName(const uint8_t *playerTemplate) {
        void *generator = read<void *>(THE_NAME_KEY_GENERATOR);
        if (generator == nullptr) {
            return "";
        }
        const auto *name = static_cast<char *const *>(reinterpret_cast<IndexGetter>(KEY_TO_NAME)(
            generator, nullptr, field<int32_t>(playerTemplate, TEMPLATE_NAME_KEY)));
        return name == nullptr || *name == nullptr ? "" : *name + 8;
    }

    bool parseSeat(const char *params, int &seat) {
        if (params == nullptr) {
            return false;
        }
        char *end = nullptr;
        const unsigned long parsed = strtoul(params, &end, 10);
        if (end == params || *end != '\0' || parsed >= SEATS) {
            return false;
        }
        seat = static_cast<int>(parsed);
        return true;
    }

    bool seatEditable(const uint8_t *screen, const int seat) {
        const uint32_t status = factionBoxStatus(screen, seat);
        return (status & WINDOW_ENABLED) != 0 && (status & WINDOW_HIDDEN) == 0;
    }

    // the pool bits of the playable templates; with `side` 0 or 1 only those whose Evil is that
    uint32_t playableMask(const int side) {
        uint32_t mask = 0;
        const int count = templateCount();
        for (int index = 0; index < count && index < MASK_INDICES; index++) {
            const uint8_t *playerTemplate = playableTemplate(index);
            if (playerTemplate != nullptr && (side < 0 || (field<uint8_t>(playerTemplate, TEMPLATE_EVIL) != 0 ? 1 : 0) == side)) {
                mask |= 1u << index;
            }
        }
        return mask;
    }

    int templateIndexByName(const char *name) {
        const int count = templateCount();
        for (int index = 0; name != nullptr && index < count && index < MASK_INDICES; index++) {
            const uint8_t *playerTemplate = playableTemplate(index);
            if (playerTemplate != nullptr && strcmp(templateName(playerTemplate), name) == 0) {
                return index;
            }
        }
        return -1;
    }

    bool panelOpenOn(const uint8_t *screen) {
        return panelScreen != 0 && panelScreen == reinterpret_cast<uintptr_t>(screen);
    }

    void closePanel() {
        panelScreen = 0;
        panelSeat = -1;
        panelMask = 0;
    }

    void requestTemplate(uint8_t *screen, const int seat, const int32_t playerTemplate) {
        screen[SCREEN_FACTION_REQUEST_PENDING] = 0;
        void *gameSlot = seatSlot(screen, seat);
        if (gameSlot == nullptr) {
            return;
        }
        if (playerTemplate != field<int32_t>(gameSlot, SLOT_TEMPLATE)) {
            void *strategy = field<void *>(screen, SCREEN_STRATEGY);
            const auto request = slot<RequestTemplate>(strategy, STRATEGY_REQUEST_TEMPLATE);
            if (!request(strategy, nullptr, gameSlot, playerTemplate)) {
                return;
            }
            if (field<int32_t>(screen, SCREEN_MODE) == 1
                && reinterpret_cast<IsHistorical>(WAR_OF_THE_RING_IS_HISTORICAL)(screen + SCREEN_WAR_OF_THE_RING, nullptr)) {
                for (const int32_t flag : SCREEN_HISTORICAL_FLAGS) {
                    screen[flag] = 1;
                }
            }
        }
        reinterpret_cast<RedrawSeat>(REDRAW_SEAT)(screen, nullptr, gameSlot, seat, 1);
    }

    void __fastcall openPanel(uint8_t *screen, void *, const char *params) {
        int seat;
        if (!parseSeat(params, seat) || !seatEditable(screen, seat)) {
            return;
        }
        void *gameSlot = seatSlot(screen, seat);
        if (gameSlot == nullptr) {
            return;
        }
        const uint32_t all = playableMask(-1);
        const uint32_t pool = maskOf(field<int32_t>(gameSlot, SLOT_TEMPLATE)) & all;
        panelScreen = reinterpret_cast<uintptr_t>(screen);
        panelSeat = seat;
        panelMask = pool != 0 ? pool : all;
    }

    void __fastcall togglePanelFaction(uint8_t *screen, void *, const char *params) {
        const int index = templateIndexByName(params);
        if (panelOpenOn(screen) && index >= 0) {
            panelMask ^= 1u << index;
        }
    }

    void __fastcall presetPanel(uint8_t *screen, void *, const char *params) {
        if (!panelOpenOn(screen) || params == nullptr) {
            return;
        }
        if (strcmp(params, "all") == 0) {
            panelMask = playableMask(-1);
        } else if (strcmp(params, "good") == 0) {
            panelMask = playableMask(0);
        } else if (strcmp(params, "evil") == 0) {
            panelMask = playableMask(1);
        }
    }

    void __fastcall acceptPanel(uint8_t *screen, void *, const char *) {
        if (!panelOpenOn(screen) || panelMask == 0) {
            return;
        }
        const int seat = panelSeat;
        const uint32_t mask = panelMask;
        closePanel();
        if (seatEditable(screen, seat)) {
            requestTemplate(screen, seat, mask == playableMask(-1) ? -1 : templateOf(mask));
        }
    }

    void __fastcall cancelPanel(uint8_t *screen, void *, const char *) {
        if (panelOpenOn(screen)) {
            closePanel();
        }
    }

    bool escapeClosesPanel(const int message, const int key, const int state) {
        if (message != MESSAGE_KEY || static_cast<uint8_t>(key) != KEY_ESCAPE || panelScreen == 0) {
            return false;
        }
        if ((state & KEY_STATE_UP) != 0) {
            auto *screen = reinterpret_cast<uint8_t *>(panelScreen);
            closePanel();
            callMovie(screen, "RandomPoolSync", 0, nullptr, nullptr);
        }
        return true;
    }

    int __fastcall skirmishKey(uint8_t *screen, void *edx, const int message, const int key, const int state) {
        return escapeClosesPanel(message, key, state)
                   ? 1
                   : reinterpret_cast<ScreenKey>(SKIRMISH_KEY)(screen, edx, message, key, state);
    }

    int __fastcall lanKey(uint8_t *screen, void *edx, const int message, const int key, const int state) {
        return escapeClosesPanel(message, key, state)
                   ? 1
                   : reinterpret_cast<ScreenKey>(LAN_KEY)(screen, edx, message, key, state);
    }

    int __fastcall onlineKey(uint8_t *screen, void *edx, void *window, const int message, const int key, const int state) {
        return escapeClosesPanel(message, key, state)
                   ? 1
                   : reinterpret_cast<OnlineScreenKey>(ONLINE_KEY)(screen, edx, window, message, key, state);
    }

    // seatsShown: what the movie last got for each seat, from the call below or from a row button reading the extern when it is
    // placed (the lobby movie is built again, e.g. after a War of the Ring game, while the screen stays the same)
    void followScreen(const uint8_t *screen) {
        if (seatsScreen != reinterpret_cast<uintptr_t>(screen)) {
            seatsScreen = reinterpret_cast<uintptr_t>(screen);
            for (int &shown : seatsShown) {
                shown = -1;
            }
        }
    }

    bool __fastcall setupUpdate(uint8_t *screen, void *edx) {
        const bool changed = reinterpret_cast<SetupUpdate>(SETUP_UPDATE)(screen, edx);
        if (screen[SCREEN_UPDATE_HELD] != 0 || gameInfoOf(screen) == nullptr) {
            return changed;
        }
        followScreen(screen);
        for (int seat = 0; seat < SEATS; seat++) {
            const int value = seatValue(screen, seat);
            if (value != seatsShown[seat]) {
                seatsShown[seat] = value;
                char seatText[4];
                char valueText[4];
                sprintf_s(seatText, "%d", seat);
                sprintf_s(valueText, "%d", value);
                callMovie(screen, "RandomPoolSeat", 2, seatText, valueText);
            }
        }
        return changed;
    }

    bool externWanted(char *out, const int flag) {
        return out != nullptr && (flag & 0xFF) == 0;
    }

    void __fastcall getPanelOpen(uint8_t *screen, void *, int, char *out, const int flag) {
        if (externWanted(out, flag)) {
            sprintf_s(out, 16, "%d", panelOpenOn(screen) ? 1 : 0);
        }
    }

    void __fastcall getPanelChecked(uint8_t *screen, void *, const int index, char *out, const int flag) {
        if (externWanted(out, flag)) {
            sprintf_s(out, 16, "%d", panelOpenOn(screen) && (panelMask >> index & 1) != 0 ? 1 : 0);
        }
    }

    void __fastcall getPanelAcceptable(uint8_t *screen, void *, int, char *out, const int flag) {
        if (externWanted(out, flag)) {
            sprintf_s(out, 16, "%d", panelOpenOn(screen) && panelMask != 0 ? 1 : 0);
        }
    }

    void __fastcall getSeat(uint8_t *screen, void *, const int seat, char *out, const int flag) {
        if (!externWanted(out, flag)) {
            return;
        }
        if (seat < 0 || seat >= SEATS) {
            sprintf_s(out, 16, "0");
            return;
        }
        const int value = seatValue(screen, seat);
        followScreen(screen);
        seatsShown[seat] = value;
        sprintf_s(out, 16, "%d", value);
    }

    void __stdcall registerPicker(uint8_t *screen) {
        closePanel();
        fileCommand(screen, "MpGameSetup::RandomPoolOpen", reinterpret_cast<uintptr_t>(&openPanel));
        fileCommand(screen, "MpGameSetup::RandomPoolToggle", reinterpret_cast<uintptr_t>(&togglePanelFaction));
        fileCommand(screen, "MpGameSetup::RandomPoolPreset", reinterpret_cast<uintptr_t>(&presetPanel));
        fileCommand(screen, "MpGameSetup::RandomPoolAccept", reinterpret_cast<uintptr_t>(&acceptPanel));
        fileCommand(screen, "MpGameSetup::RandomPoolCancel", reinterpret_cast<uintptr_t>(&cancelPanel));
        fileExtern(screen, "MpGameSetup::RandomPoolShown", reinterpret_cast<uintptr_t>(&getPanelOpen), 0);
        fileExtern(screen, "MpGameSetup::RandomPoolAcceptable", reinterpret_cast<uintptr_t>(&getPanelAcceptable), 0);
        char name[128];
        for (int seat = 0; seat < SEATS; seat++) {
            sprintf_s(name, "MpGameSetup::RandomPoolSeat%d", seat);
            fileExtern(screen, name, reinterpret_cast<uintptr_t>(&getSeat), seat);
        }
        const int count = templateCount();
        for (int index = 0; index < count && index < MASK_INDICES; index++) {
            const uint8_t *playerTemplate = playableTemplate(index);
            if (playerTemplate != nullptr && sprintf_s(name, "MpGameSetup::RandomPoolChecked:%s", templateName(playerTemplate)) > 0) {
                fileExtern(screen, name, reinterpret_cast<uintptr_t>(&getPanelChecked), index);
            }
        }
    }
}

bool applyRandomFactionPoolPicker() {
    BYTE *caveMemory = allocateCave();
    if (caveMemory == nullptr) {
        return false;
    }
    Cave cave(caveMemory);

    static PatchSet set;
    set.reset();

    // push <"MpGameSetup::OnSortName">, the start of the constructor's OnSortName block; ebx the screen
    const uintptr_t registration = cave.here();
    cave.emit8(0x60); // pushad
    cave.emit8(0x53); // push ebx
    cave.call(reinterpret_cast<uintptr_t>(&registerPicker));
    cave.emit8(0x61); // popad
    const BYTE onSortName[5] = {0x68, 0x68, 0x44, 0xC5, 0x00};
    cave.emit(onSortName);
    cave.jmp(COMMAND_BLOCK_RESUME);
    set.hook(COMMAND_BLOCK, onSortName, registration);
    // the rest of the block: the name, the functor {screen, -, handler, 0}, its construction and the command map insert
    const BYTE commandBlock[80] = {
        0x8D, 0x4D, 0xF0, 0xBE, 0x43, 0x01, 0x84, 0x00, 0x33, 0xFF, 0xE8, 0xA1, 0x18, 0xBF, 0xFF, 0x89, 0x75, 0xE0, 0x89, 0x7D,
        0xE4, 0x89, 0x5D, 0xD8, 0x8D, 0x75, 0xD8, 0x8D, 0x7D, 0xC8, 0xA5, 0xA5, 0x51, 0xA5, 0x8D, 0x45, 0xC8, 0x89, 0x65, 0xE8,
        0x8B, 0xCC, 0x50, 0xC7, 0x45, 0xFC, 0x01, 0x00, 0x00, 0x00, 0xA5, 0xE8, 0x18, 0xD3, 0x1B, 0x00, 0x8D, 0x45, 0xF0, 0x50,
        0x8D, 0x4B, 0x04, 0xE8, 0xEE, 0x53, 0x0E, 0x00, 0x83, 0x4D, 0xFC, 0xFF, 0x8D, 0x4D, 0xF0, 0xE8, 0xD0, 0x00, 0xBF, 0xFF
    };
    set.expectBytes(COMMAND_BLOCK_RESUME, commandBlock);
    // xor edi, edi / push edi / lea eax, [ebp - 0x10] / lea ecx, [ebx + 0x10] / push eax / call: the stock HostMode extern's insert
    const BYTE externInsert[15] = {0x33, 0xFF, 0x57, 0x8D, 0x45, 0xF0, 0x8D, 0x4B, 0x10, 0x50, 0xE8, 0xA7, 0x52, 0x0E, 0x00};
    set.expect(0x00845E11, externInsert);
    // the faction box's pick: mov ecx, [esi + 0x58] / mov eax, [ecx] / push ebx / push edi / call [eax + 0x28]
    const BYTE strategyRequest[10] = {0x8B, 0x4E, 0x58, 0x8B, 0x01, 0x53, 0x57, 0xFF, 0x50, 0x28};
    set.expect(0x008441BC, strategyRequest);
    // push 1 / push ebp / push edi / mov ecx, esi / call: the seat redrawn
    const BYTE redrawSeat[11] = {0x6A, 0x01, 0x55, 0x57, 0x8B, 0xCE, 0xE8, 0x45, 0xF9, 0xFF, 0xFF};
    set.expect(0x008441FC, redrawSeat);
    // mov ecx, [esi + 0x5C] / push edi / call: the screen's game info
    const BYTE gameInfo[9] = {0x8B, 0x4E, 0x5C, 0x57, 0xE8, 0x8E, 0xBD, 0xFF, 0xFF};
    set.expect(0x0084417A, gameInfo);
    // push dword [ecx + 0x10] / mov ecx, [TheNameKeyGenerator] / and dword [ebp - 4], 0 / call: PlayerTemplate::getName's lookup
    const BYTE nameLookup[18] = {0xFF, 0x71, 0x10, 0x8B, 0x0D, 0xE4, 0x90, 0xDD, 0x00, 0x83, 0x65, 0xFC, 0x00, 0xE8, 0xE3, 0x0F, 0xF2, 0xFF};
    set.expect(0x0062770B, nameLookup);
    set.replaceSlot(SKIRMISH_KEY_SLOT, SKIRMISH_KEY, reinterpret_cast<uintptr_t>(&skirmishKey));
    set.replaceSlot(LAN_KEY_SLOT, LAN_KEY, reinterpret_cast<uintptr_t>(&lanKey));
    for (const uintptr_t onlineSlot : ONLINE_KEY_SLOTS) {
        set.replaceSlot(onlineSlot, ONLINE_KEY, reinterpret_cast<uintptr_t>(&onlineKey));
    }
    for (const uintptr_t call : SETUP_UPDATE_CALLS) {
        BYTE stock[5] = {0xE8};
        const auto displacement = static_cast<int32_t>(SETUP_UPDATE - (call + 5));
        memcpy(stock + 1, &displacement, sizeof(displacement));
        set.redirectCall(call, stock, reinterpret_cast<uintptr_t>(&setupUpdate));
    }

    if (!commit(set, cave)) {
        VirtualFree(caveMemory, 0, MEM_RELEASE);
        return false;
    }
    return true;
}
