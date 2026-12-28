// GummiMulti's way to Steam's network. Lua cannot call Steam, so the mod loads this library.
//
// build.ps1 compiles it.
//
// Steam comes from the steam_api64.dll that the game has already loaded, and the few functions of
// Lua from UE4SS. Nothing here touches the game's objects.
//
// Friends are known by the number of their Steam account, which Steam guarantees. The game listens
// and only answers the ones that the mod says. For tests, `mirror` makes a friend with the number 1:
// both ends are this same game, and everything goes out to a Steam relay and back.
#include <windows.h>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
#include <mutex>
#include <string>
#include <vector>
#include "saves.h"

struct Identity { int32_t type, size; char data[128]; };
struct Status { int32_t state, measuring, config, relay; char text[256]; };
struct Auth { int32_t state; char text[256]; };
struct Option { int32_t which, kind; int64_t value; };
struct Info {
    Identity remote; int64_t data; uint32_t listen; uint8_t address[18]; uint16_t pad;
    uint32_t remote_place, relay_place; int32_t state, reason; char why[128], name[128];
    int32_t flags; uint32_t reserved[63];
};
struct Live {
    int32_t state, ping; float near_end, far_end, out_packets, out_bytes, in_packets, in_bytes;
    int32_t rate, pending_unreliable, pending_reliable, unacked; int64_t queue; uint32_t reserved[16];
};
struct Message { void *data; int32_t size; };
static_assert(sizeof(Identity) == 136 && offsetof(Info, state) == 176 && sizeof(Info) == 696, "layout");

static HMODULE steam;
template <class R, class... A> static R call(const char *name, A... values) {
    auto found = reinterpret_cast<R (*)(A...)>(GetProcAddress(steam, name));
    return found ? found(values...) : R();
}
#define SOCKETS "SteamAPI_ISteamNetworkingSockets_"
#define UTILS "SteamAPI_ISteamNetworkingUtils_"
enum { FAKE_LOSS = 2, FAKE_LAG = 4, DIRECT_PATHS = 104, ON_CHANGE = 201 }; // options of Steam
enum { WHOLE = 1, POINTER = 5 };                                         // and their kinds
enum { UNRELIABLE = 5, RELIABLE = 9 };                    // sent at once, without grouping

static void *sockets, *utils;
static uint64_t me;
static std::atomic<const char *> phase{"off"};
static std::atomic<bool> running{false}, stopping{false};

// The addresses of both people never reach the other: everything goes through Steam's relays.
static const int32_t NO_DIRECT_PATHS = 0;
static const int PORT = 1325; // of ours, inside Steam: it opens nothing in the router
static const uint64_t MYSELF = 1;

enum State { CALLING, CONNECTED, GONE };
struct Peer { uint64_t who; uint32_t end, answers; bool ours; State state; };
struct Arrival { uint64_t who; uint32_t end; };
static std::mutex sharing; // of all that follows
static std::vector<Peer> peers;
static std::vector<uint64_t> friends;
static std::deque<uint64_t> calls;
static std::deque<std::string> inbox; // what was still to be read of whoever has gone
// Apart, because Steam is the one that calls.
static std::mutex arriving;
static std::deque<Arrival> arrivals;

static void close(uint32_t end) {
    // What has been sent still arrives.
    if (end) call<bool>(SOCKETS "CloseConnection", sockets, end, 0, "", true);
}
static Peer *peer_of(uint64_t who) {
    for (Peer &peer : peers) if (peer.who == who) return &peer;
    return nullptr;
}
// The eight bytes of who sends it and then the message.
static bool read(Peer &peer, std::string &out) {
    Message *got = nullptr;
    if (!peer.answers || call<int>(SOCKETS "ReceiveMessagesOnConnection", sockets, peer.answers, &got, 1) != 1) return false;
    out.assign(reinterpret_cast<const char *>(&peer.who), 8);
    if (got->size > 0 && got->size <= 1100) out.append(static_cast<const char *>(got->data), got->size);
    call<void>("SteamAPI_SteamNetworkingMessage_t_Release", got);
    return true;
}
static uint64_t person(const Identity &identity) {
    uint64_t who = 0;
    if (identity.type == 16) memcpy(&who, identity.data, 8);
    return who;
}
static int state_of(uint32_t connection, Info &info) {
    memset(&info, 0, sizeof info);
    return connection && call<bool>(SOCKETS "GetConnectionInfo", sockets, connection, &info) ? info.state : 0;
}

// Steam says that a connection has changed. Only the ones that arrive matter here: the state of the
// others is asked for.
struct Change { uint32_t end; Info info; int32_t before; };
static_assert(offsetof(Change, info) == 8 && offsetof(Change, before) == 704, "layout");
static void changed(Change *change) {
    if (change->info.state != 1 || !change->info.listen) return;
    std::lock_guard<std::mutex> lock(arriving);
    arrivals.push_back({person(change->info.remote), change->end});
}

static bool wait_for_steam() {
    phase = "steam";
    void *user = nullptr;
    for (; !stopping; Sleep(250)) {
        steam = GetModuleHandleA("steam_api64.dll");
        if (steam && call<int>("SteamAPI_GetHSteamUser")) user = call<void *>("SteamAPI_SteamUser_v021");
        if (!user) continue;
        sockets = call<void *>("SteamAPI_SteamNetworkingSockets_SteamAPI_v012");
        utils = call<void *>("SteamAPI_SteamNetworkingUtils_SteamAPI_v004");
        break;
    }
    if (!sockets || !utils) return false;
    me = call<uint64_t>("SteamAPI_ISteamUser_GetSteamID", user);
    phase = "relays";
    call<void>(UTILS "InitRelayNetworkAccess", utils);
    call<int>(SOCKETS "InitAuthentication", sockets);
    for (; !stopping; Sleep(100)) {
        Status status = {}; Auth auth = {};
        call<int>(UTILS "GetRelayNetworkStatus", utils, &status);
        call<int>(SOCKETS "GetAuthenticationStatus", sockets, &auth);
        if (status.state == 100 && auth.state == 100) return true;
    }
    return false;
}

static void answer(const Arrival &arrival) {
    bool known = false;
    for (uint64_t one : friends) known = known || one == arrival.who;
    Peer *peer = peer_of(arrival.who);
    // If both call at once, the call of the lower number stays.
    bool ours_stays = peer && peer->state != GONE && peer->ours && me < arrival.who;
    if (!known || ours_stays || call<int>(SOCKETS "AcceptConnection", sockets, arrival.end) != 1) {
        call<bool>(SOCKETS "CloseConnection", sockets, arrival.end, 0, "", false);
        return;
    }
    if (peer) close(peer->end), *peer = {arrival.who, arrival.end, arrival.end, false, CALLING};
    else peers.push_back({arrival.who, arrival.end, arrival.end, false, CALLING});
}

static void begin(uint64_t who) {
    Peer *peer = peer_of(who);
    if (peer && peer->state != GONE) return;
    Identity identity = {}; identity.type = 16; identity.size = 8; memcpy(identity.data, &who, 8);
    Option options[] = {{DIRECT_PATHS, WHOLE, NO_DIRECT_PATHS}};
    uint32_t end = call<uint32_t>(SOCKETS "ConnectP2P", sockets, static_cast<const Identity *>(&identity), PORT, 1, options);
    Peer next = {who, end, end, true, end ? CALLING : GONE};
    if (peer) *peer = next; else peers.push_back(next);
}

static DWORD WINAPI listen_work(void *) {
    if (!wait_for_steam()) { phase = "failed"; running = false; return 0; }
    Option options[] = {{DIRECT_PATHS, WHOLE, NO_DIRECT_PATHS}, {ON_CHANGE, POINTER, int64_t(&changed)}};
    uint32_t listening = call<uint32_t>(SOCKETS "CreateListenSocketP2P", sockets, PORT, 2, options);
    phase = listening ? "listening" : "failed";
    for (; !stopping && listening; Sleep(20)) {
        call<void>(SOCKETS "RunCallbacks", sockets);
        std::deque<Arrival> now_here;
        {
            std::lock_guard<std::mutex> lock(arriving);
            now_here.swap(arrivals);
        }
        std::lock_guard<std::mutex> lock(sharing);
        for (const Arrival &arrival : now_here) answer(arrival);
        for (; !calls.empty(); calls.pop_front()) begin(calls.front());
        for (Peer &peer : peers) {
            if (peer.state == GONE) continue;
            Info info;
            int now = state_of(peer.end, info);
            if (now == 3) peer.state = CONNECTED;
            else if (now > 3 || now == 0) {
                for (std::string last; read(peer, last);) inbox.push_back(last);
                close(peer.end), peer.end = peer.answers = 0, peer.state = GONE;
            }
        }
    }
    std::lock_guard<std::mutex> lock(sharing);
    for (Peer &peer : peers) close(peer.end);
    peers.clear();
    if (listening) call<bool>(SOCKETS "CloseListenSocket", sockets, listening);
    phase = "off";
    running = false;
    return 0;
}

// Steam would join two ends of the same account without leaving the computer. With its messages
// carried by hand, and direct paths forbidden, the only way left is its relays.
static std::mutex posting;
static std::deque<std::string> post;
static std::atomic<uint32_t> far_end{0};

struct Signaling final {
    virtual bool SendSignal(uint32_t, const Info &, const void *text, int size) {
        std::lock_guard<std::mutex> lock(posting);
        post.emplace_back(static_cast<const char *>(text), size);
        return true;
    }
    virtual void Release() { delete this; }
};
struct Context final {
    virtual Signaling *OnConnectRequest(uint32_t connection, const Identity &, int) {
        far_end = connection;
        return new Signaling;
    }
    virtual void SendRejectionSignal(const Identity &, const void *, int) {}
};

static DWORD WINAPI mirror_work(void *) {
    if (!wait_for_steam()) { phase = "failed"; running = false; return 0; }
    phase = "listening";
    Option options[] = {{DIRECT_PATHS, WHOLE, NO_DIRECT_PATHS}};
    uint32_t near_end = call<uint32_t>(SOCKETS "ConnectP2PCustomSignaling", sockets,
        static_cast<void *>(new Signaling), static_cast<const Identity *>(nullptr), 0, 1, options);
    Context context;
    uint32_t accepted = 0;
    // Steam keeps sending messages after connecting, when it changes to a better route.
    for (; !stopping; Sleep(5)) {
        for (;;) {
            std::string next;
            {
                std::lock_guard<std::mutex> lock(posting);
                if (post.empty()) break;
                next = std::move(post.front());
                post.pop_front();
            }
            call<bool>(SOCKETS "ReceivedP2PCustomSignal", sockets, next.data(), int(next.size()), static_cast<void *>(&context));
        }
        if (far_end && !accepted) {
            accepted = far_end;
            call<int>(UTILS "SetConnectionConfigValueInt32", utils, accepted, int(DIRECT_PATHS), NO_DIRECT_PATHS);
            call<int>(SOCKETS "AcceptConnection", sockets, accepted);
        }
        Info a, b;
        int one = state_of(near_end, a), other = state_of(accepted, b);
        State state = one == 3 && other == 3 ? CONNECTED : one > 3 || other > 3 || one == 0 ? GONE : CALLING;
        std::lock_guard<std::mutex> lock(sharing);
        peers = {{MYSELF, near_end, accepted, true, state}};
        if (state == GONE) break;
    }
    {
        std::lock_guard<std::mutex> lock(sharing);
        peers.clear();
    }
    close(near_end), close(far_end.exchange(0));
    { std::lock_guard<std::mutex> lock(posting); post.clear(); }
    phase = "off";
    running = false;
    return 0;
}

// What UE4SS lends: its functions only read the state of Lua, the first thing in its object, and
// take the argument away from the stack. So every argument is the first when its turn comes.
struct Text { const char *data; size_t size; };
struct Lua {
    void *state;
    template <class R, class... A> static R ask(const char *name, A... values) {
        static HMODULE from = GetModuleHandleA("UE4SS.dll");
        return reinterpret_cast<R (*)(A...)>(GetProcAddress(from, name))(values...);
    }
    int64_t integer() { return ask<int64_t>("?get_integer@Lua@LuaMadeSimple@RC@@QEBA_JH@Z", this, 1); }
    // The size that UE4SS gives stops at the first zero: the caller says the real one.
    const char *text() {
        Text got = {};
        ask<Text *>("?get_string@Lua@LuaMadeSimple@RC@@QEBA?AV?$basic_string_view@DU?$char_traits@D@std@@@std@@H@Z", this, &got, 1);
        return got.data;
    }
    int give(const char *data, size_t size) {
        ask<void>("?set_string@Lua@LuaMadeSimple@RC@@QEBAXPEBD_K@Z", this, data, size);
        return 1;
    }
};
#define FOR_LUA extern "C" __declspec(dllexport) int

// The game that the mod knows: Steam, build 14790811. After an update the mod does nothing until it has
// been tried with the new one, instead of closing the game or spoiling a saved game.
static bool known_game() {
    auto base = reinterpret_cast<const BYTE *>(GetModuleHandleW(nullptr));
    auto header = reinterpret_cast<const IMAGE_NT_HEADERS *>(base + reinterpret_cast<const IMAGE_DOS_HEADER *>(base)->e_lfanew);
    return header->FileHeader.TimeDateStamp == 0x66743f34 && header->OptionalHeader.SizeOfImage == 177639424;
}

// "ok" if this UE4SS has what the library needs, "game" if it is another version of the game. If not, nothing.
FOR_LUA net_check(void *state) {
    HMODULE from = GetModuleHandleA("UE4SS.dll");
    for (const char *name : {"?get_integer@Lua@LuaMadeSimple@RC@@QEBA_JH@Z",
            "?get_string@Lua@LuaMadeSimple@RC@@QEBA?AV?$basic_string_view@DU?$char_traits@D@std@@@std@@H@Z",
            "?set_string@Lua@LuaMadeSimple@RC@@QEBAXPEBD_K@Z"})
        if (!from || !GetProcAddress(from, name)) return 0;
    return known_game() ? Lua{state}.give("ok", 2) : Lua{state}.give("game", 4);
}

static int start(LPTHREAD_START_ROUTINE work) {
    if (running.exchange(true)) return 0;
    stopping = false;
    CloseHandle(CreateThread(nullptr, 0, work, nullptr, 0, nullptr));
    return 0;
}
FOR_LUA net_open(void *) { return start(listen_work); }
FOR_LUA net_mirror(void *) { return start(mirror_work); }
FOR_LUA net_stop(void *) { stopping = true; return 0; }

// know(who): one more that can call.
FOR_LUA net_know(void *state) {
    uint64_t who = uint64_t(Lua{state}.integer());
    std::lock_guard<std::mutex> lock(sharing);
    for (uint64_t one : friends) if (one == who) return 0;
    friends.push_back(who);
    return 0;
}

// Nobody can call from now on. Whoever is connected stays.
FOR_LUA net_forget(void *) {
    std::lock_guard<std::mutex> lock(sharing);
    friends.clear();
    return 0;
}

FOR_LUA net_call(void *state) {
    uint64_t who = uint64_t(Lua{state}.integer());
    std::lock_guard<std::mutex> lock(sharing);
    // Before the thread gets to it, it is already being called.
    Peer *peer = peer_of(who);
    if (peer && peer->state == GONE) peers.erase(peers.begin() + (peer - peers.data()));
    calls.push_back(who);
    return 0;
}

FOR_LUA net_hang_up(void *state) {
    uint64_t who = uint64_t(Lua{state}.integer());
    std::lock_guard<std::mutex> lock(sharing);
    Peer *peer = peer_of(who);
    if (!peer) return 0;
    close(peer->end);
    peers.erase(peers.begin() + (peer - peers.data()));
    return 0;
}

// send(who, reliable, size, data)
FOR_LUA net_send(void *state) {
    Lua lua{state};
    uint64_t who = uint64_t(lua.integer());
    bool reliable = lua.integer() != 0;
    int64_t size = lua.integer();
    const char *data = lua.text();
    std::lock_guard<std::mutex> lock(sharing);
    Peer *peer = peer_of(who);
    if (peer && peer->state == CONNECTED && data && size > 0 && size <= 1100)
        call<int>(SOCKETS "SendMessageToConnection", sockets, peer->end, static_cast<const void *>(data), uint32_t(size),
            int(reliable ? RELIABLE : UNRELIABLE), static_cast<int64_t *>(nullptr));
    return 0;
}

// The next message of anyone, after the eight bytes that say who sends it. Or nothing.
FOR_LUA net_receive(void *state) {
    std::string out;
    {
        std::lock_guard<std::mutex> lock(sharing);
        if (!inbox.empty()) out = std::move(inbox.front()), inbox.pop_front();
        else for (Peer &peer : peers) if (read(peer, out)) break;
    }
    return out.empty() ? 0 : Lua{state}.give(out.data(), out.size());
}

// "phase me", and then a line for each friend: "who state ping relayed place quality"
FOR_LUA net_status(void *state) {
    static const char *const NAMES[] = {"calling", "connected", "gone"};
    char line[160];
    std::string text = phase.load();
    snprintf(line, sizeof line, " %llu", static_cast<unsigned long long>(me)); text += line;
    {
        std::lock_guard<std::mutex> lock(sharing);
        for (Peer &peer : peers) {
            Live live = {}; Info info = {};
            if (peer.state == CONNECTED) {
                call<int>(SOCKETS "GetConnectionRealTimeStatus", sockets, peer.end, &live, 0, static_cast<void *>(nullptr));
                state_of(peer.end, info);
            }
            char place[5] = {};
            for (int i = 0, shift = 24; shift >= 0; shift -= 8) if (char c = char(info.relay_place >> shift)) place[i++] = c;
            snprintf(line, sizeof line, "\n%llu %s %d %d %s %.2f", static_cast<unsigned long long>(peer.who), NAMES[peer.state],
                live.ping, info.flags & 16 ? 1 : 0, place[0] ? place : "-", live.near_end);
            text += line;
        }
    }
    return Lua{state}.give(text.data(), text.size());
}

// worse(percent lost, extra milliseconds): makes the network bad on purpose, only for tests.
FOR_LUA net_worse(void *state) {
    Lua lua{state};
    float loss = float(lua.integer());
    int32_t lag = int32_t(lua.integer());
    if (!utils) return 0;
    call<bool>(UTILS "SetGlobalConfigValueFloat", utils, int(FAKE_LOSS), loss);
    call<bool>(UTILS "SetGlobalConfigValueInt32", utils, int(FAKE_LAG), lag);
    return 0;
}

// Its threads would go on without it if Lua let it go, so it stays until the game closes.
BOOL WINAPI DllMain(HINSTANCE module, DWORD why, void *) {
    HMODULE same;
    if (why == DLL_PROCESS_ATTACH)
        GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_PIN | GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
            reinterpret_cast<const char *>(&start), &same);
    return module != nullptr;
}
// Copies the saved games and changes to the ones of playing together; says how it went; and back to one's own.
FOR_LUA net_keep(void *) { saves::keep(); return 0; }
FOR_LUA net_kept(void *state) { const char *how = saves::state.load(); return Lua{state}.give(how, strlen(how)); }
