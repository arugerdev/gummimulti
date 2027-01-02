// The way to the other game: Steam's network, always through its relays, so nobody sees the address of the other.
//
// Friends are invited from the menu of the game: whoever is playing sees it there, and the others in Steam. If the
// player opens the game to all friends, they also see "Join game" in Steam. Who is joined is the host.
#pragma once
#include <winsock2.h>
#include <ws2tcpip.h>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
#include <mutex>
#include <string>
#include <vector>
#include <algorithm>

namespace wire {
static const int PROTOCOL = 16; // both need the same one
static const int PORT = 1325;  // of ours, inside Steam: it opens nothing in the router
static const double RETRY = 3, GIVE_UP = 120; // seconds, after a cut
static const char INVITATION[] = "gummimulti-kh1:";

inline std::atomic<bool> host{true};
inline std::atomic<bool> playing{false};  // there is a game to join
inline std::atomic<uint32_t> turn{0};     // grows with each friend
inline void (*say)(const char *, ...);
inline char my_name[24] = "";
inline std::atomic<bool> open_to_all{false}; // any friend can join, and not only those who are invited

struct Identity { int32_t type, size; char data[128]; };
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
struct Change { uint32_t end; Info info; int32_t before; };
static_assert(sizeof(Identity) == 136 && offsetof(Info, state) == 176 && sizeof(Info) == 696, "layout");
static_assert(offsetof(Change, info) == 8 && offsetof(Change, before) == 704, "layout");

static HMODULE steam;
template <class R, class... A> static R call(const char *name, A... values) {
    auto found = reinterpret_cast<R (*)(A...)>(GetProcAddress(steam, name));
    return found ? found(values...) : R();
}
#define SOCKETS "SteamAPI_ISteamNetworkingSockets_"
#define UTILS "SteamAPI_ISteamNetworkingUtils_"
#define FRIENDS "SteamAPI_ISteamFriends_"
enum { FAKE_LOSS = 2, FAKE_LAG = 4, DIRECT_PATHS = 104, ON_CHANGE = 201 }; // options of Steam
enum { WHOLE = 1, POINTER = 5 };                                         // and their kinds
enum { UNRELIABLE = 5, RELIABLE = 9 };                                   // sent at once, without grouping
enum { LEFT = 1001, VERSION, BUSY };                                     // why it is closed
enum { HELLO = 255 };

static void *sockets, *utils, *friends;
static uint64_t me;
static std::atomic<bool> stopping{false}, working{false};

enum State { ALONE, CALLING, TOGETHER, BACK };
static std::mutex sharing; // of all that follows
static State state = ALONE;
static uint64_t partner;
static uint32_t end_;
static bool greeted;
static double lost_at, called_at;
static uint32_t number, newest[32];
static std::deque<std::string> news;

// The friends who are in Steam now. "inviting" and "open" are of their games, "invited" of ours.
struct Person { uint64_t id; std::string name; bool here, invited, inviting, open; };
struct Now { State state; bool host; char name[128]; std::vector<Person> people; };
struct Invited { uint64_t who; uint32_t order; };
static std::vector<Person> people;
static std::vector<Invited> invited;
static std::vector<std::pair<uint64_t, std::string>> refused, known_calls; // what they said when it was refused, or told
static uint32_t invitations = GetTickCount() / 100;

static std::mutex arriving; // what Steam says from its own threads
struct Arrival { uint64_t who; uint32_t end; };
static std::deque<Arrival> arrivals;
static uint64_t wanted; // whose game is to be joined
enum Ask { INVITE_, WITHDRAW, ENTER, REFUSE, STOP };
static std::deque<std::pair<Ask, uint64_t>> asked;

static double seconds() { return GetTickCount64() / 1000.0; }

// ---- For the tests, two games of the same account in this computer: "host:own port:port of the other:loss:lag", or
// "guest:...". Only the messages that make the call go by hand; what is played goes out to Steam's relays and back.
static bool test, test_host, test_asks; // "asks": nobody joins until it is asked for in the menu
static std::string test_said, test_heard;
static SOCKET hand = INVALID_SOCKET;
static sockaddr_in other_hand;
static int test_loss, test_lag;

struct Signaling final {
    virtual bool SendSignal(uint32_t, const Info &, const void *text, int size) {
        sendto(hand, static_cast<const char *>(text), size, 0, reinterpret_cast<const sockaddr *>(&other_hand), sizeof other_hand);
        return true;
    }
    virtual void Release() { delete this; }
};
struct Context final {
    virtual Signaling *OnConnectRequest(uint32_t connection, const Identity &, int) {
        std::lock_guard<std::mutex> lock(arriving);
        arrivals.push_back({1, connection});
        return new Signaling;
    }
    virtual void SendRejectionSignal(const Identity &, const void *, int) {}
};
// A game for tests never shows itself to the friends of the account: false if it cannot be one.
static bool prepare_test() {
    char text[64], role[16];
    int mine, theirs;
    if (!GetEnvironmentVariableA("GUMMIMULTI_TEST", text, sizeof text)) return true;
    WSADATA data;
    if (sscanf(text, "%15[a-z]:%d:%d:%d:%d", role, &mine, &theirs, &test_loss, &test_lag) < 3 || WSAStartup(0x202, &data)) return false;
    hand = socket(AF_INET, SOCK_DGRAM, 0);
    sockaddr_in here = {};
    here.sin_family = AF_INET, here.sin_addr.s_addr = htonl(INADDR_LOOPBACK), here.sin_port = htons(u_short(mine));
    other_hand = here, other_hand.sin_port = htons(u_short(theirs));
    u_long yes = 1;
    test = !bind(hand, reinterpret_cast<sockaddr *>(&here), sizeof here) && !ioctlsocket(hand, FIONBIO, &yes);
    test_host = !strcmp(role, "host"), test_asks = !strcmp(role, "asks");
    return test;
}
static void carry_by_hand() {
    static char data[8192];
    static Context context;
    for (int i = 0; i < 64; ++i) {
        int got = recv(hand, data, sizeof data, 0);
        if (got > 1 && data[0] == '!') test_heard.assign(data + 1, got - 1);
        else if (got > 0) call<bool>(SOCKETS "ReceivedP2PCustomSignal", sockets, static_cast<const void *>(data), got, static_cast<void *>(&context));
        else if (WSAGetLastError() != WSAECONNRESET) break;
    }
}

// ---- What Steam says
static uint64_t person(const Identity &identity) {
    uint64_t who = 0;
    if (identity.type == 16) memcpy(&who, identity.data, 8);
    return who;
}
static void changed(Change *change) {
    if (change->info.state != 1 || !change->info.listen) return;
    std::lock_guard<std::mutex> lock(arriving);
    arrivals.push_back({person(change->info.remote), change->end});
}
// "Join game" has been chosen in Steam, or an invitation accepted.
struct Join { uint64_t who; char text[256]; };
struct Listener {
    // In the order in which the compiler of Steam leaves them.
    virtual void Run(void *what, bool, uint64_t) { Run(what); }
    virtual void Run(void *what) {
        auto *join = static_cast<Join *>(what);
        unsigned long long who = 0;
        if (strncmp(join->text, INVITATION, sizeof INVITATION - 1) || sscanf(join->text + sizeof INVITATION - 1, "%llu", &who) != 1) return;
        std::lock_guard<std::mutex> lock(arriving);
        wanted = who;
    }
    virtual int Size() { return sizeof(Join); }
    uint8_t flags = 0; int32_t which = 0;
};
static_assert(sizeof(Listener) == 16, "layout");
static Listener listener;

// ---- The two functions of Steam that the game calls and matter here
static void **import(const char *name) {
    auto base = reinterpret_cast<uint8_t *>(GetModuleHandleW(nullptr));
    auto header = reinterpret_cast<IMAGE_NT_HEADERS *>(base + reinterpret_cast<IMAGE_DOS_HEADER *>(base)->e_lfanew);
    void *function = reinterpret_cast<void *>(GetProcAddress(steam, name));
    auto one = reinterpret_cast<IMAGE_IMPORT_DESCRIPTOR *>(base + header->OptionalHeader.DataDirectory[1].VirtualAddress);
    for (; function && one->Name; ++one)
        for (auto place = reinterpret_cast<void **>(base + one->FirstThunk); *place; ++place) if (*place == function) return place;
    return nullptr;
}
static void put(void **place, void *what) {
    DWORD before;
    if (!place || !VirtualProtect(place, 8, PAGE_READWRITE, &before)) return;
    *place = what;
    VirtualProtect(place, 8, before, &before);
}
static void **callbacks_place, **shutdown_place;
static void (*callbacks)(), (*shutdown_)();
static void with_callbacks() {
    // Here, so that it is never at the same time as the game looks at the list.
    static bool told;
    if (!told) told = true, call<void>("SteamAPI_RegisterCallback", static_cast<void *>(&listener), 337);
    callbacks();
}
static void with_shutdown() {
    stopping = true;
    for (int i = 0; i < 50 && working; ++i) Sleep(10);
    shutdown_();
}

// ---- With whom
static const char *name_of(uint64_t who) {
    const char *name = friends && !test ? call<const char *>(FRIENDS "GetFriendPersonaName", friends, who) : "Amigo";
    return name ? name : "";
}
static void tell_of(const char *what, uint64_t who) { news.push_back(std::string(what) + "\n" + name_of(who)); }
static void close(uint32_t &end, int why) {
    if (end) call<bool>(SOCKETS "CloseConnection", sockets, end, why, "", true); // what has been sent still arrives
    end = 0;
}
static void alone(const char *what) {
    say("alone: %s", what);
    if (*what) tell_of(what, partner);
    state = ALONE, partner = 0, greeted = false, host = true;
}
static void begin() {
    Option options[] = {{DIRECT_PATHS, WHOLE, 0}};
    Identity identity = {}; identity.type = 16; identity.size = 8; memcpy(identity.data, &partner, 8);
    end_ = test ? call<uint32_t>(SOCKETS "ConnectP2PCustomSignaling", sockets, static_cast<void *>(new Signaling), static_cast<const Identity *>(nullptr), 0, 1, options)
        : call<uint32_t>(SOCKETS "ConnectP2P", sockets, static_cast<const Identity *>(&identity), PORT, 1, options);
    called_at = seconds(), greeted = false;
}
static void answer(const Arrival &arrival) {
    // Only friends in Steam. If two want to join each other, the one of the lower number is the host.
    bool known = test || call<bool>(FRIENDS "HasFriend", friends, arrival.who, 4);
    bool free = state == ALONE || (partner == arrival.who && (host || (state == CALLING && me < arrival.who)));
    bool welcome = open_to_all || (test && !test_asks) || partner == arrival.who ||
        std::any_of(invited.begin(), invited.end(), [&](const Invited &one) { return one.who == arrival.who; });
    if (!known || !free || !playing || !welcome) {
        call<bool>(SOCKETS "CloseConnection", sockets, arrival.end, int(BUSY), "", false);
        return;
    }
    if (test) call<int>(UTILS "SetConnectionConfigValueInt32", utils, arrival.end, int(DIRECT_PATHS), 0);
    if (call<int>(SOCKETS "AcceptConnection", sockets, arrival.end) != 1) return call<bool>(SOCKETS "CloseConnection", sockets, arrival.end, 0, "", false), void();
    close(end_, 0);
    if (state == ALONE || state == CALLING) state = CALLING;
    partner = arrival.who, end_ = arrival.end, greeted = false, host = true, called_at = lost_at = seconds();
    say("the friend calls");
}
static void look() {
    if (state == ALONE) return;
    double now = seconds();
    Info info = {};
    if (end_ && call<bool>(SOCKETS "GetConnectionInfo", sockets, end_, &info)) {
        if (info.state == 3 && !greeted) {
            uint8_t hello[6] = {0, 0, 0, 0, HELLO, PROTOCOL};
            greeted = true;
            call<int>(SOCKETS "SendMessageToConnection", sockets, end_, static_cast<const void *>(hello), 6u, int(RELIABLE), static_cast<int64_t *>(nullptr));
        }
    } else info.state = 0;
    bool gone = info.state == 0 || info.state > 3;
    if (gone) {
        int why = info.reason;
        if (end_) say("cut: %d %s", why, info.why);
        close(end_, 0);
        if (why == LEFT) return alone("left");
        if (why == VERSION) return alone("version");
        if (why == BUSY && state == CALLING) return alone("busy");
        if (state == CALLING) return alone(host ? "" : "absent");
        if (state == TOGETHER) state = BACK, lost_at = now, tell_of("back", partner);
        if (now - lost_at > GIVE_UP) return alone("left");
        if (!host && now - called_at > RETRY) begin();
    }
}
// What the games say to each other through Steam: "open;" and who is invited, as a number that only that friend can
// know as their own, with another that changes in each invitation.
static uint32_t mark(uint64_t who) { return test ? 1 : uint32_t(who * 0x9e3779b97f4a7c15ull >> 32); }
static void publish() {
    static std::string told;
    static double at_;
    std::string text = playing && !stopping ? (open_to_all && state == ALONE ? "open;" : "shut;") : "";
    if (state == ALONE && *text.c_str()) for (const Invited &one : invited) {
        char part[24];
        snprintf(part, sizeof part, "%08x.%x;", mark(one.who), one.order), text += part;
    }
    if (test && seconds() - at_ > 0.5) at_ = seconds(), test_said = "!" + text, sendto(hand, test_said.data(), int(test_said.size()), 0, reinterpret_cast<const sockaddr *>(&other_hand), sizeof other_hand);
    if (test || text == told) return;
    bool done = call<bool>(FRIENDS "SetRichPresence", friends, "gummimulti", text.c_str());
    say("told to the friends' games: %d, %d letters", int(done), int(text.size()));
    told = text;
}
static void look_for_friends() {
    static double at_ = -10;
    static uint32_t app = [] { void *tools = call<void *>("SteamAPI_SteamUtils_v010"); return tools ? call<uint32_t>("SteamAPI_ISteamUtils_GetAppID", tools) : 0; }();
    if (seconds() - at_ < 1) return;
    at_ = seconds();
    std::vector<Person> found;
    auto one_more = [&](uint64_t who, const char *name, bool here, std::string said) {
        Person one = {who, name, here, false, false, said.compare(0, 5, "open;") == 0};
        for (const Invited &other : invited) one.invited = one.invited || other.who == who;
        char own[12];
        snprintf(own, sizeof own, "%08x.", mark(test ? 1 : me));
        size_t place = said.find(own);
        std::string call_ = place == std::string::npos ? one.open ? "open" : "" : said.substr(place, said.find(';', place) - place);
        one.inviting = place != std::string::npos;
        auto same = [&](std::vector<std::pair<uint64_t, std::string>> &list) {
            return std::find_if(list.begin(), list.end(), [&](const std::pair<uint64_t, std::string> &other) { return other.first == who; });
        };
        auto no = same(refused), known = same(known_calls);
        if (no != refused.end()) { if (no->second == call_) one.inviting = one.open = false; else refused.erase(no); }
        if (known == known_calls.end()) known_calls.push_back({who, ""}), known = known_calls.end() - 1;
        if (one.inviting && known->second != call_ && state == ALONE) tell_of("invites", who);
        known->second = call_;
        found.push_back(one);
    };
    if (test) {
        one_more(1, "Amigo", !test_heard.empty(), test_heard);
        static const char *const OTHERS[] = {"Ana", "Beto", "Carla", "Dani", "Eva", "Fran", "Gema", "Un nombre muy muy largo", "Hugo"};
        for (int i = 0; i < 9 && test_asks; ++i) one_more(10 + i, OTHERS[i], false, "");
    } else for (int i = 0, all = call<int>(FRIENDS "GetFriendCount", friends, 4); i < all; ++i) {
        uint64_t who = call<uint64_t>(FRIENDS "GetFriendByIndex", friends, i, 4);
        if (!call<int>(FRIENDS "GetFriendPersonaState", friends, who)) continue;
        struct { uint64_t game; uint32_t a; uint16_t b, c; uint64_t d; } plays = {};
        bool here = call<bool>(FRIENDS "GetFriendGamePlayed", friends, who, static_cast<void *>(&plays)) && app && (plays.game & 0xffffff) == app;
        const char *said = here ? call<const char *>(FRIENDS "GetFriendRichPresence", friends, who, "gummimulti") : nullptr;
        one_more(who, name_of(who), said && *said, said ? said : ""); // who plays without the mod is told by Steam
    }
    // First those who invite, then those who are playing.
    auto order = [](const Person &one) { return one.inviting ? 0 : one.open ? 1 : one.here ? 2 : 3; };
    std::stable_sort(found.begin(), found.end(), [&](const Person &a, const Person &b) {
        return order(a) != order(b) ? order(a) < order(b) : _stricmp(a.name.c_str(), b.name.c_str()) < 0;
    });
    if (people.size() != found.size()) say("friends online: %d, with the mod: %d", int(found.size()), int(std::count_if(found.begin(), found.end(), [](const Person &one) { return one.here; })));
    people = found;
}
static void do_asked(Ask what, uint64_t who, uint64_t &join) {
    auto mine = std::find_if(invited.begin(), invited.end(), [&](const Invited &one) { return one.who == who; });
    if (what == INVITE_ && mine == invited.end() && state == ALONE) {
        // What Steam lets the games say has an end.
        if (invited.size() >= 12) invited.erase(invited.begin());
        invited.push_back({who, ++invitations});
        char text[48];
        snprintf(text, sizeof text, "%s%llu", INVITATION, static_cast<unsigned long long>(me));
        // Who is already playing with the mod sees it in the menu.
        bool sees = std::any_of(people.begin(), people.end(), [&](const Person &one) { return one.id == who && one.here; });
        if (test) say("invited, for tests: %d", int(who));
        else say("invited: %d", int(sees || call<bool>(FRIENDS "InviteUserToGame", friends, who, static_cast<const char *>(text))));
    } else if (what == WITHDRAW && mine != invited.end()) invited.erase(mine);
    else if (what == ENTER && state == ALONE) join = who;
    else if (what == REFUSE) {
        for (auto &one : known_calls) if (one.first == who) refused.push_back(one);
    } else if (what == STOP && state != ALONE) close(end_, LEFT), alone("away");
    for (Person &one : people) if (one.id == who) {
        one.invited = std::any_of(invited.begin(), invited.end(), [&](const Invited &other) { return other.who == who; });
        if (what == REFUSE) one.inviting = one.open = false;
    }
}
static void tell_friends() {
    static bool told;
    bool can = open_to_all && state == ALONE && playing && !stopping && !test;
    if (can == told) return;
    char text[48];
    snprintf(text, sizeof text, "%s%llu", INVITATION, static_cast<unsigned long long>(me));
    call<bool>(FRIENDS "SetRichPresence", friends, "connect", static_cast<const char *>(can ? text : ""));
    told = can;
}

static bool wait_for_steam() {
    void *user = nullptr;
    for (; !stopping; Sleep(250)) {
        steam = GetModuleHandleA("steam_api64.dll");
        if (steam && call<int>("SteamAPI_GetHSteamUser")) user = call<void *>("SteamAPI_SteamUser_v023");
        if (!user) continue;
        sockets = call<void *>("SteamAPI_SteamNetworkingSockets_SteamAPI_v012");
        utils = call<void *>("SteamAPI_SteamNetworkingUtils_SteamAPI_v004");
        friends = call<void *>("SteamAPI_SteamFriends_v017");
        break;
    }
    if (!sockets || !utils || !friends) return false;
    me = call<uint64_t>("SteamAPI_ISteamUser_GetSteamID", user);
    if (!*my_name) if (const char *name = call<const char *>(FRIENDS "GetPersonaName", friends)) snprintf(my_name, sizeof my_name, "%s", name);
    call<void>(UTILS "InitRelayNetworkAccess", utils);
    call<int>(SOCKETS "InitAuthentication", sockets);
    if (test) {
        call<bool>(UTILS "SetGlobalConfigValueFloat", utils, int(FAKE_LOSS), float(test_loss));
        call<bool>(UTILS "SetGlobalConfigValueInt32", utils, int(FAKE_LAG), test_lag);
    }
    return true;
}
static DWORD WINAPI work(void *) {
    working = true;
    if (!prepare_test()) say("no test is possible");
    else if (wait_for_steam()) {
        callbacks_place = import("SteamAPI_RunCallbacks"), shutdown_place = import("SteamAPI_Shutdown");
        if (callbacks_place) callbacks = reinterpret_cast<void (*)()>(*callbacks_place), put(callbacks_place, reinterpret_cast<void *>(&with_callbacks));
        if (shutdown_place) shutdown_ = reinterpret_cast<void (*)()>(*shutdown_place), put(shutdown_place, reinterpret_cast<void *>(&with_shutdown));
        Option options[] = {{DIRECT_PATHS, WHOLE, 0}, {ON_CHANGE, POINTER, int64_t(&changed)}};
        uint32_t listening = test ? 0 : call<uint32_t>(SOCKETS "CreateListenSocketP2P", sockets, PORT, 2, options);
        say("steam is ready%s", test ? ", for tests" : listening ? "" : ", but nobody can call");
        for (; !stopping; Sleep(test ? 5 : 20)) {
            if (test) carry_by_hand(); else call<void>(SOCKETS "RunCallbacks", sockets);
            std::deque<Arrival> now_here;
            std::deque<std::pair<Ask, uint64_t>> asked_now;
            uint64_t join;
            {
                std::lock_guard<std::mutex> lock(arriving);
                now_here.swap(arrivals), asked_now.swap(asked), join = wanted, wanted = 0;
            }
            std::lock_guard<std::mutex> lock(sharing);
            for (auto &one : asked_now) do_asked(one.first, one.second, join);
            for (const Arrival &arrival : now_here) answer(arrival);
            static double again;
            if (test && !test_host && !test_asks && state == ALONE && seconds() - again > 2) again = seconds(), join = 1;
            if (join && join != me && join != partner) {
                close(end_, LEFT);
                state = CALLING, partner = join, host = false;
                say("joining");
                begin();
            }
            look();
            tell_friends(), publish();
            if (playing) look_for_friends();
        }
        std::lock_guard<std::mutex> lock(sharing);
        tell_friends(), publish();
        close(end_, LEFT);
        state = ALONE;
        if (listening) call<bool>(SOCKETS "CloseListenSocket", sockets, listening);
        if (callbacks_place && callbacks) put(callbacks_place, reinterpret_cast<void *>(callbacks));
        Sleep(60);
    }
    if (hand != INVALID_SOCKET) closesocket(hand);
    working = false;
    return 0;
}
inline void open() { CloseHandle(CreateThread(nullptr, 0, work, nullptr, 0, nullptr)); }
inline void close_all() { stopping = true; for (int i = 0; i < 100 && working; ++i) Sleep(10); }

// What must not be lost, like a blow, goes as "sure". The rest is said again all the time, and of that only the newest counts.
inline void send(const void *data, int size, bool sure = false) {
    uint8_t packet[2052];
    if (size > 2048) return;
    std::lock_guard<std::mutex> lock(sharing);
    if (state != TOGETHER || !end_) return;
    uint32_t order = sure ? 0 : ++number;
    memcpy(packet, &order, 4), memcpy(packet + 4, data, size);
    call<int>(SOCKETS "SendMessageToConnection", sockets, end_, static_cast<const void *>(packet), uint32_t(size + 4), int(sure ? RELIABLE : UNRELIABLE), static_cast<int64_t *>(nullptr));
}
inline int receive(void *data, int room) {
    std::lock_guard<std::mutex> lock(sharing);
    for (Message *got = nullptr; end_ && call<int>(SOCKETS "ReceiveMessagesOnConnection", sockets, end_, &got, 1) == 1;) {
        uint8_t packet[2052];
        int size = got->size;
        if (size >= 5 && size <= int(sizeof packet)) memcpy(packet, got->data, size); else size = 0;
        call<void>("SteamAPI_SteamNetworkingMessage_t_Release", got);
        if (!size) continue;
        uint8_t kind = packet[4];
        if (kind == HELLO && size == 6) {
            if (packet[5] != PROTOCOL) { close(end_, VERSION); alone("version"); return 0; }
            if (state == CALLING) ++turn;
            if (state != TOGETHER) tell_of("together", partner);
            if (host) invited.clear();
            state = TOGETHER, number = 0, memset(newest, 0, sizeof newest);
            say("together, as %s", host ? "host" : "guest");
            continue;
        }
        uint32_t order;
        memcpy(&order, packet, 4);
        if (kind >= 32 || size - 4 > room || state != TOGETHER) continue;
        if (order && int32_t(order - newest[kind]) <= 0) continue;
        if (order) newest[kind] = order;
        memcpy(data, packet + 4, size - 4);
        return size - 4;
    }
    return 0;
}
// "together", "back" (after a cut), "left", "away" (we did), "absent", "busy", "version" or "invites", and with whom.
inline bool heard(char (&what)[24], char (&who)[128]) {
    std::lock_guard<std::mutex> lock(sharing);
    if (news.empty()) return false;
    std::string one = news.back();
    size_t middle = one.find('\n');
    snprintf(what, sizeof what, "%s", one.substr(0, middle).c_str()), snprintf(who, sizeof who, "%s", one.substr(middle + 1).c_str());
    news.clear(); // only the last thing matters
    return true;
}
// For the menu: how things are, and what is chosen there.
inline Now now() {
    std::lock_guard<std::mutex> lock(sharing);
    Now all = {state, host, "", people};
    if (partner) snprintf(all.name, sizeof all.name, "%s", name_of(partner));
    return all;
}
inline void ask(Ask what, uint64_t who = 0) {
    std::lock_guard<std::mutex> lock(arriving);
    asked.push_back({what, who});
}
// For the log.
inline bool measure(Live &live, char *place, int &flags) {
    std::lock_guard<std::mutex> lock(sharing);
    Info info = {};
    if (state != TOGETHER || !end_) return false;
    call<int>(SOCKETS "GetConnectionRealTimeStatus", sockets, end_, &live, 0, static_cast<void *>(nullptr));
    call<bool>(SOCKETS "GetConnectionInfo", sockets, end_, &info);
    flags = info.flags;
    for (int i = 0; i < 4; ++i) place[i] = char(info.relay_place >> (24 - i * 8));
    place[4] = 0;
    return true;
}
}
