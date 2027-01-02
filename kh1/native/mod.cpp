// GummiMulti for Kingdom Hearts. The friend is one more Sora, and Donald and Goofy are the ones of the host.
#include "wire.h"
#include "game.h"
#include "journey.h"
#include "foes.h"
#include "menu.h"
#include "title.h"
#include "label.h"
#include "rules.h"
#include "trade.h"
#include "wheel.h"
#include <cmath>
#include <cstdio>
#include <cstdarg>
#include <initializer_list>
#include <mutex>

using game::Actor;

static void say(const char *format, ...) {
    // What happens is written down in the computer of each one, and goes nowhere. The game before this one is kept as well.
    static FILE *file = []() -> FILE * {
        char place[MAX_PATH + 48], before[MAX_PATH + 48];
        if (DWORD size = GetEnvironmentVariableA("GUMMIMULTI_LOG", place, MAX_PATH)) return size < MAX_PATH ? fopen(place, "w") : nullptr;
        DWORD size = GetEnvironmentVariableA("LOCALAPPDATA", place, MAX_PATH);
        if (!size || size >= MAX_PATH) return nullptr;
        strcat(place, "\\GummiMulti"), CreateDirectoryA(place, nullptr);
        strcpy(before, place), strcat(before, "\\kh1-anterior.txt"), strcat(place, "\\kh1.txt");
        MoveFileExA(place, before, MOVEFILE_REPLACE_EXISTING);
        return fopen(place, "w");
    }();
    if (!file) return;
    va_list values;
    va_start(values, format);
    fprintf(file, "%7.2f ", GetTickCount64() % 100000000 / 1000.0);
    vfprintf(file, format, values), fputc('\n', file), fflush(file);
    va_end(values);
}
static double now() {
    static LARGE_INTEGER rate, first;
    if (!rate.QuadPart) QueryPerformanceFrequency(&rate), QueryPerformanceCounter(&first);
    LARGE_INTEGER time;
    QueryPerformanceCounter(&time);
    return double(time.QuadPart - first.QuadPart) / double(rate.QuadPart);
}

#pragma pack(push, 1)
struct Body { float x, y, z, yaw, time; uint32_t held; uint16_t motion; uint8_t turn, here; }; // here: 1, and 2 more with the weapon in the hand
struct Life { int16_t hp, max_hp, mp, max_mp, strength, defense; };
struct Frame { uint8_t kind; uint32_t session, number; double time; int16_t world, room; uint8_t characters[3], may_change; rules::Set rules; Body body[3]; Life life[3]; };
// What the three of a party have. The number goes up with each change of the one who sends it.
struct Sheets { uint8_t kind; uint32_t number; uint8_t may_change; char name[24]; uint8_t characters[3], party[4]; game::Sheet sheet[3]; };
// The guest has changed how a companion is equipped, starting from what the host said in that number.
struct Change { uint8_t kind; uint32_t number, answers; uint8_t character; game::Sheet sheet; };
#pragma pack(pop)
enum { FRAME = 1, SHEETS, CHANGE, ALIVE };

// Where everybody was a moment ago. It is shown with a small delay, so that between two messages there is always movement.
static const double DELAY = 0.09;
static Frame past[64];
static uint32_t newest;
static double ahead_of_us = 1e9, heard = -1e9;
static bool stopped; // the friend is in the menu, or between rooms

extern "C" { __declspec(dllexport) int may_change = 1; } // the host lets the others change the companions

static Sheets theirs;
static uint8_t allowed_there = 1; // what the friend lets change, known also with both menus open
static Change asked;
static bool heard_change;

static void begin_again() {
    memset(past, 0, sizeof past), newest = 0, ahead_of_us = 1e9, theirs = Sheets{}, foes::forget(), things::forget(), journey::forget();
}
// With somebody new nothing of before counts, and this cannot wait for the menus to be closed.
static uint32_t session; // the game of the other one; 0 until its first frame, which may come late if they are in the ship
static void look_who_it_is() {
    static uint32_t turn;
    if (turn != wire::turn) turn = wire::turn, session = 0, begin_again();
}
static_assert(int(foes::FELLED) > int(journey::TOLD) && int(foes::FELLED) < 32, "each message has its own number, below 32");
static void hear() {
    static uint8_t data[2048];
    for (int size; (size = wire::receive(data, sizeof data)) > 0;) {
        if (data[0] == FRAME && size == sizeof(Frame)) {
            Frame got;
            memcpy(&got, data, sizeof got);
            // A game that starts again counts from the beginning.
            if (session && got.session != session) begin_again();
            session = got.session;
            heard = now(), stopped = false;
            past[got.number % 64] = got, allowed_there = got.may_change, rules::theirs = got.rules;
            if (got.number > newest) newest = got.number;
            double gap = now() - got.time;
            if (gap < ahead_of_us) ahead_of_us = gap; else ahead_of_us += (gap - ahead_of_us) * 0.001;
        } else if ((data[0] >= foes::NEWS && data[0] <= foes::HURT) || data[0] == foes::FELLED) foes::hear(data, size, now());
        else if (data[0] == wheel::STATE || data[0] == wheel::ORBS) wheel::hear(data, size, now());
        else if ((data[0] >= things::LOOKS && data[0] <= things::TAKEN) || (data[0] >= things::CHEST && data[0] <= things::BROKEN) || data[0] == things::BACK) things::hear(data, size, now());
        else if (data[0] == journey::STATE || data[0] == journey::START || data[0] == journey::TOUCH || data[0] == journey::MISSED || data[0] == journey::TOLD || data[0] == journey::PATH || data[0] == journey::ANSWER || data[0] == journey::NOTES || data[0] == journey::NAME || data[0] == journey::AGAIN || data[0] == journey::RACE) journey::hear(data, size, now());
        else if (data[0] == ALIVE && size == 2 + int(sizeof(rules::Set))) heard = now(), stopped = true, allowed_there = data[1], memcpy(&rules::theirs, data + 2, sizeof(rules::Set));
        else if (data[0] == trade::WORD || data[0] == trade::BAG) trade::hear(data, size);
        else if (data[0] == SHEETS && size == sizeof(Sheets)) {
            Sheets got;
            memcpy(&got, data, sizeof got);
            if (got.number > theirs.number) theirs = got;
        } else if (data[0] == CHANGE && size == sizeof(Change)) memcpy(&asked, data, sizeof asked), heard_change = true;
    }
}
// In the title there is nobody to move, but who calls has to be answered, and the rules are seen in the menu.
static bool from_title;
static uint32_t entries;
static void hear_in_title() {
    static uint8_t data[2048];
    for (int size; (size = wire::receive(data, sizeof data)) > 0;)
        if (data[0] == ALIVE && size == 2 + int(sizeof(rules::Set))) allowed_there = data[1], memcpy(&rules::theirs, data + 2, sizeof(rules::Set));
        else if (data[0] == FRAME && size == sizeof(Frame)) allowed_there = reinterpret_cast<Frame *>(data)->may_change, rules::theirs = reinterpret_cast<Frame *>(data)->rules;
    heard = -1e9, from_title = true, journey::arrive();
    wire::playing = true, rules::on = wire::now().state == wire::TOGETHER;
}
static const Frame &last() { return past[newest % 64]; }
static bool connected() { return now() - heard < 2 && newest; }
static bool together() {
    return connected() && last().world == game::world() && last().room == game::room();
}

static bool shown(int who, Body &out) {
    double when = now() - ahead_of_us - DELAY;
    const Frame *before = nullptr, *after = nullptr;
    for (uint32_t back = 0; back < 40 && back < newest; ++back) {
        const Frame &one = past[(newest - back) % 64];
        if (one.number != newest - back || !one.body[who].here || one.world != last().world || one.room != last().room) continue;
        if (one.time > when) after = &one;
        else { before = &one; break; }
    }
    if (!before && !after) return false;
    const Body &a = (before ? before : after)->body[who], &b = (after ? after : before)->body[who];
    out = a;
    float part = before && after ? float((when - before->time) / (after->time - before->time)) : 0;
    float far_ = fabsf(a.x - b.x) + fabsf(a.y - b.y) + fabsf(a.z - b.z);
    if (stopped) out = b, out.motion = 0;
    if (far_ > 600) return out = b, true;
    out.x += (b.x - a.x) * part, out.y += (b.y - a.y) * part, out.z += (b.z - a.z) * part;
    out.yaw += remainderf(b.yaw - a.yaw, 6.2831853f) * part;
    return true;
}

// Those that this game does not decide.
struct Puppet {
    Actor *actor = nullptr;
    uint32_t id = 0, motion = ~0u; int turn = -1, who = 0;
    void *brain = nullptr;
    uint32_t vine = 0;
    float at[3] = {}, moved[4] = {}; // where it was left, and where the game has put it since then
    bool placed = false; double moved_at = -1e9;
    bool holds() const { return game::alive(actor) && actor->id == id; }
};
static Puppet friend_, companions[2];

// The one shown swings from the same vine as in the other game, and at the same pace. A vine where the one who plays
// here is already swinging is left as it is.
static void swing(Puppet &one, Actor *actor, Body &body) {
    Actor *sora = game::member(0);
    auto free = [&](Actor *vine) { return !game::alive(sora) || sora->motion != game::SWINGING || game::real(sora->held) != vine; };
    bool swings = body.motion == game::SWINGING;
    Actor *vine = swings ? game::find(body.held) : nullptr;
    if (swings && !vine) body.motion = game::IN_THE_AIR;
    if (one.vine && (!vine || vine->id != one.vine)) {
        Actor *last_one = game::find(one.vine);
        if (last_one && free(last_one)) game::play(last_one, game::VINE_STILL);
        one.vine = 0;
    }
    if (vine) {
        actor->held = game::handle(vine);
        if (!one.vine && free(vine)) game::play(vine, game::VINE_SWINGS);
        else if (vine->motion == game::VINE_SWINGS && free(vine) && fabsf(vine->motion_time - body.time) > 5) vine->motion_time = body.time;
        one.vine = vine->id;
    } else if (actor->held && actor->motion != game::SWINGING && actor->asked_motion != game::SWINGING) actor->held = 0;
}
static uint64_t brain(Actor *actor) {
    for (Puppet *one : {&friend_, &companions[0], &companions[1]}) {
        Body body;
        if (one->actor != actor || !shown(one->who, body)) continue;
        swing(*one, actor, body);
        if (one->motion != body.motion || one->turn != body.turn) {
            // Motions come from the other game: only what this character has loaded can be asked for, and that is the same.
            game::play(actor, body.motion);
            one->motion = body.motion, one->turn = body.turn;
        }
        if (one->placed && std::fabs(actor->x - one->at[0]) + std::fabs(actor->z - one->at[2]) > 100) {
            float to[4] = {actor->x, actor->y, actor->z, actor->yaw};
            memcpy(one->moved, to, sizeof to), one->moved_at = now();
        }
        game::put(actor, body.x, body.y, body.z, body.yaw);
        one->at[0] = body.x, one->at[1] = body.y, one->at[2] = body.z, one->placed = true;
        actor->flags = (actor->flags & ~game::ARMED) | (body.here & 2 ? game::ARMED : 0);
    }
    // The blows that it takes are counted by its own game.
    if (actor == friend_.actor) foes::pass_on(actor);
    game::clear_hits(actor);
    return 0;
}
static void hold(Puppet &one, Actor *actor, int who) {
    game::Job *job = game::job_of(actor);
    if (!job) return;
    if (one.actor != actor || one.id != actor->id) one = Puppet{actor, actor->id, ~0u, -1, who, job->brain};
    if (job->brain != reinterpret_cast<void *>(&brain)) one.brain = job->brain, job->brain = reinterpret_cast<void *>(&brain);
}
static void release(Puppet &one) {
    if (one.holds())
        if (game::Job *job = game::job_of(one.actor))
            if (job->brain == reinterpret_cast<void *>(&brain)) job->brain = one.brain;
    one = Puppet{};
}

static void tell() {
    static Frame mine;
    static uint32_t motion[3]; static float time[3]; static uint8_t turn[3];
    static const uint32_t base = GetTickCount() ^ GetCurrentProcessId() << 8;
    const uint32_t session = base + wire::turn + entries * 0x1000;
    mine.kind = FRAME, mine.may_change = uint8_t(may_change), mine.rules = rules::own, mine.session = session, ++mine.number, mine.time = now(), mine.world = int16_t(game::world()), mine.room = int16_t(game::room());
    for (int slot = 0; slot < 3; ++slot) {
        Actor *actor = game::member(slot);
        Body &body = mine.body[slot];
        body = Body{};
        mine.characters[slot] = game::NOBODY;
        if (!game::alive(actor)) continue;
        // The same motion again, like two equal blows in a row.
        if (actor->motion != motion[slot] || actor->motion_time + 1 < time[slot]) ++turn[slot];
        motion[slot] = actor->motion, time[slot] = actor->motion_time;
        mine.characters[slot] = uint8_t(game::record(actor)->character);
        Actor *vine = actor->motion == game::SWINGING ? static_cast<Actor *>(game::real(actor->held)) : nullptr;
        body = {actor->x, actor->y, actor->z, actor->yaw, vine ? vine->motion_time : actor->motion_time, vine ? vine->id : 0, uint16_t(actor->motion), turn[slot], uint8_t(actor->flags & game::ARMED ? 3 : 1)};
        if (game::Vitals *has = game::vitals(actor))
            mine.life[slot] = {int16_t(has->hp), int16_t(has->max_hp), int16_t(has->mp), int16_t(has->max_mp),
                int16_t(has->strength), int16_t(has->defense)};
    }
    wire::send(&mine, sizeof mine);
}

static void live(Actor *actor, const Life &life, bool all = false) {
    game::Vitals *has = game::vitals(actor);
    if (has && life.max_hp > 0) has->hp = life.hp, has->max_hp = life.max_hp, has->mp = life.mp, has->max_mp = life.max_mp;
    if (has && all) has->strength = life.strength, has->defense = life.defense;
}

// Of a companion, what is chosen in the menu: how it behaves, its accessories, objects, weapon and abilities.
static const int CHOSEN[][2] = {{0x08, 0x18}, {0x19, 0x21}, {0x22, 0x2a}, {0x32, 0x33}, {0x40, 0x74}};
static bool same_choice(const game::Sheet &a, const game::Sheet &b) {
    for (auto &part : CHOSEN) if (memcmp(reinterpret_cast<const char *>(&a) + part[0], reinterpret_cast<const char *>(&b) + part[0], part[1] - part[0])) return false;
    return true;
}
static void choose(game::Sheet &to, const game::Sheet &from) {
    for (auto &part : CHOSEN) memcpy(reinterpret_cast<char *>(&to) + part[0], reinterpret_cast<const char *>(&from) + part[0], part[1] - part[0]);
}


static char my_name[24] = "";

// What this game shows of others: the friend, who can be seen but not changed, and the companions of the host.
static struct Seen { game::Sheet own, agreed; bool here; } seen[10];
static int friend_place = -1; // the character whose place in the menu the friend takes

static void show_sheet(int who, const game::Sheet &sheet) {
    if (!seen[who].here) seen[who].own = game::sheet(who), seen[who].here = true;
    game::sheet(who) = seen[who].agreed = sheet;
    game::count_again(who);
}
// Who is in the party cannot change with the menu open: it has made room for the ones that there were.
static bool party_is_shown() { return game::menu() && !game::saving(); }
// The friend is in the party only while the menu is open: with the four places taken, the game does not bring to a scene
// those who may join, and the scene fails without them. The menu goes through the party until the count is done, without
// looking for gaps, so it is the first free place. Where the world has given one more companion, who waits lends theirs.
static int seat;
static uint8_t who_waited;
static bool seat_shown;
static double seated_at;
static void take_seat() {
    if (seat || friend_place < 0) return;
    seat = 3;
    for (int slot = 2; slot > 0 && game::party()[3] == game::NOBODY; --slot) if (game::party()[slot] == game::NOBODY) seat = slot;
    seat_shown = false, seated_at = now(), who_waited = game::party()[seat], game::party()[seat] = uint8_t(friend_place);
}
static void leave_seat(bool at_once = false) {
    if (!seat) return;
    if (game::menu()) seat_shown = true;
    if (!at_once && (game::menu() || (!seat_shown && now() - seated_at < 2))) return;
    if (game::party()[seat] == friend_place) game::party()[seat] = who_waited;
    seat = 0;
}
static void forget_sheets(bool all = false) {
    leave_seat(all);
    bool stays = party_is_shown() && !all;
    for (int who = 0; who < 10; ++who)
        if (seen[who].here && !(stays && who == friend_place)) game::sheet(who) = seen[who].own, seen[who].here = false, game::count_again(who);
    if (stays) return;
    friend_place = -1;
}
// There is one party, and the host says who goes in it. The guest may have chosen another order: it lasts until the next room.
static void same_party() {
    if (wire::host || !connected() || !theirs.number || seat || game::menu() || game::saving()) return;
    int mine = 0, others = 0;
    for (int slot = 0; slot < 4; ++slot) {
        int who = game::party()[slot], other = theirs.party[slot];
        if (who < 10 && who != friend_place) mine |= 1 << who;
        if (other < 10) others |= 1 << other;
    }
    if (mine != others || theirs.party[0] != game::party()[0]) return;
    bool same = true;
    for (int slot = 1; slot < 3; ++slot) same = same && theirs.party[slot] == game::party()[slot];
    if (!same) memcpy(game::party(), theirs.party, 4), say("the party of the host");
}
// The Beast joins in the middle of a scene, and the menu opens at once: his place is not to be taken in his world.
static bool will_come(int who) { return who == 9 && game::world() == 15; }
static int free_place() {
    for (int who = 9; who > game::GOOFY; --who) {
        bool busy = will_come(who);
        for (int slot = 0; slot < 4; ++slot) busy = busy || game::party()[slot] == who || theirs.party[slot] == who;
        if (!busy) return who;
    }
    return -1;
}

// Neither what somebody has on, which is counted with the rest. Those that are only shown are of the friend.
static int worn(int thing) {
    int many = 0;
    for (int who = 0; who < 10; ++who) {
        const game::Sheet &one = seen[who].here ? seen[who].own : game::sheet(who);
        for (int i = 0; i < one.accessories && i < 8; ++i) many += one.accessory[i] == thing;
        many += one.weapon == thing;
    }
    return many;
}
static uint8_t stock[256];
static void moved(int thing, int many) { stock[thing - 1] = uint8_t(stock[thing - 1] + many); }

static void sheets() {
    static Sheets told;
    static Change change;
    static double said, asked_at;
    static uint32_t applied, done;
    static bool waiting;

    if (!connected()) {
        forget_sheets();
        applied = 0, waiting = false, told.number = 0;
        return;
    }
    if (wire::host && heard_change) {
        heard_change = false;
        bool companion = false;
        for (int slot = 1; slot < 3; ++slot) companion = companion || game::party()[slot] == asked.character;
        if (asked.number != done && companion && asked.character < 10) {
            done = asked.number;
            bool yes = may_change && asked.answers == told.number;
            if (yes) choose(game::sheet(asked.character), asked.sheet), game::count_again(asked.character);
            else told.number++, said = 0; // it is told again, and the guest goes back
            say("the guest asks to change %d: %s", asked.character, yes ? "yes" : "no");
        }
    }
    Sheets next = told;
    next.kind = SHEETS, next.may_change = uint8_t(may_change);
    memcpy(next.name, my_name, sizeof next.name);
    for (int slot = 0; slot < 3; ++slot) {
        next.characters[slot] = slot == seat && seat ? uint8_t(game::NOBODY) : game::party()[slot];
        if (next.characters[slot] < 10) next.sheet[slot] = game::sheet(next.characters[slot]);
    }
    for (int slot = 0; slot < 4; ++slot) next.party[slot] = slot == 3 && seat == 3 ? who_waited : game::party()[slot] == friend_place ? uint8_t(game::NOBODY) : game::party()[slot];
    if (memcmp(&next, &told, sizeof told) || !told.number) told = next, ++told.number, said = 0;
    if (now() - said > 1) said = now(), wire::send(&told, sizeof told);

    if (!theirs.number) return;
    // What is saved is what each one has in their own game.
    if (game::saving()) { forget_sheets(); applied = 0; return; }

    bool news = applied != theirs.number, refused = false;
    if (news) {
        applied = theirs.number, waiting = false;
        if (friend_place >= 0) show_sheet(friend_place, theirs.sheet[0]);
        for (int slot = 1; slot < 3 && !wire::host; ++slot)
            if (theirs.characters[slot] < 10) show_sheet(theirs.characters[slot], theirs.sheet[slot]);
    }
    // The game writes the party again in some trips.
    leave_seat();
    if (friend_place >= 0 && !seat && !party_is_shown()) {
        bool taken = will_come(friend_place);
        for (int slot = 0; slot < 3; ++slot) taken = taken || game::party()[slot] == friend_place;
        if (taken) {
            say("the party has changed: %d", game::party()[3]);
            if (seen[friend_place].here) game::sheet(friend_place) = seen[friend_place].own, seen[friend_place].here = false;
            friend_place = -1;
        }
    }
    if (friend_place < 0 && !party_is_shown() && (friend_place = free_place()) >= 0) show_sheet(friend_place, theirs.sheet[0]);
    if (friend_place >= 0) {
        theirs.name[sizeof theirs.name - 1] = 0;
        game::call_character(friend_place, theirs.name);
        // The menu counts with the weapons of the character whose place it is, and Peter Pan's magic does not end.
        const Life &life = last().life[0];
        if (game::menu() && life.max_hp > 0) {
            game::Vitals &shown = game::menu_vitals(friend_place);
            shown.hp = life.hp, shown.max_hp = life.max_hp, shown.mp = life.mp, shown.max_mp = life.max_mp, shown.strength = life.strength, shown.defense = life.defense;
        }
    }
    for (int who = 1; who < 10; ++who) {
        if (!seen[who].here) continue;
        game::Sheet &here = game::sheet(who);
        if (!same_choice(here, seen[who].agreed)) {
            if (who == friend_place || !theirs.may_change) { here = seen[who].agreed, refused = true; continue; }
            if (!waiting || !same_choice(here, change.sheet)) {
                waiting = true, asked_at = 0;
                change = {CHANGE, change.number + 1 + (change.number ? 0 : GetTickCount() & 0xffffff), applied, uint8_t(who), here};
            }
            // The rest comes from the host.
            game::Sheet chosen = here;
            here = seen[who].agreed, choose(here, chosen);
        } else here = seen[who].agreed;
    }
    if (refused) memcpy(game::stock(), stock, sizeof stock), say("that cannot be changed");
    else memcpy(stock, game::stock(), sizeof stock);
    if (waiting && now() - asked_at > 0.25) asked_at = now(), wire::send(&change, sizeof change);
}

static void companions_of_the_host() {
    for (int slot = 1; slot < 3; ++slot) {
        Actor *actor = game::member(slot);
        Puppet &one = companions[slot - 1];
        bool same = !wire::host && together() && game::alive(actor) && last().body[slot].here &&
            last().characters[slot] == game::record(actor)->character && !game::scene();
        if (same) hold(one, actor, slot), live(actor, last().life[slot]);
        else if (one.actor) {
            // A scene puts everyone in place a moment before it begins, and there they have to be.
            if (game::scene() && one.holds() && now() - one.moved_at < 1) game::put(actor, one.moved[0], one.moved[1], one.moved[2], one.moved[3]), say("companion %d as the scene wants", slot);
            release(one);
        }
    }
}
// Races and other games are scenes in which one still walks: there the friend is seen too.
static bool walks_in_scene() {
    static double since;
    Actor *sora = game::member(0);
    bool slides = game::acts() == 8; // the slide of the jungle
    bool race = game::world() == 1 && game::room() == 2 && game::at<int32_t>(0x2382524) == 3;
    bool film = game::at<int32_t>(0x2382594) & 1 && !race; // those that can be skipped are only to be watched
    if (!game::scene() || !game::alive(sora) || film || !(slides || journey::roams || (sora->flags & 0x40 && !journey::locked()))) { since = now(); return false; }
    return now() - since > 1.5;
}
static void the_friend() {
    static int calm;
    game::give_lives_back();
    bool wanted = together() && last().body[0].here && game::alive(game::member(0)) && (!game::scene() || walks_in_scene());
    if (!friend_.holds()) friend_ = Puppet{};
    if (!wanted) {
        calm = 0;
        if (friend_.actor) say("the friend leaves"), foes::friend_leaves(friend_.actor), game::remove(friend_.actor), friend_ = Puppet{};
        return;
    }
    if (friend_.actor) live(friend_.actor, last().life[0], true), friend_.actor->state = (friend_.actor->state & ~0x60u) | (game::member(0)->state & 0x60);
    if (friend_.actor || ++calm < 45) return;
    Body body = last().body[0];
    Actor *made = game::create(game::SORA, body.x, body.y, body.z);
    say("the friend comes: %p, characters of the room %d", made, game::at<int32_t>(0x296b628));
    if (!made) { calm = -300; return; }
    game::arm(made, game::SORA);
    hold(friend_, made, 0);
}

static void say_with_whom() {
    static char text[64];
    static double left_, before; // only what is seen counts, not the time of loading a room
    char what[24], who[128], name[11];
    if (wire::heard(what, who)) {
        notice::plain(name, who, sizeof name);
        bool es = notice::spanish();
        const char *format = !strcmp(what, "together") ? (es ? "Juegas con %s" : "Playing with %s") :
            !strcmp(what, "back") ? (es ? "Esperando a %s" : "Waiting for %s") :
            !strcmp(what, "left") ? (es ? "%s se ha ido" : "%s has left") :
            !strcmp(what, "absent") ? (es ? "%s no responde" : "%s does not answer") :
            !strcmp(what, "invites") ? (es ? "%s te invita" : "%s invites you") : !strcmp(what, "busy") ? (es ? "%s no puede ahora" : "%s cannot now") :
            !strcmp(what, "away") ? (es ? "Ya no juegas con %s" : "No longer with %s") : (es ? "%s tiene otro GummiMulti" : "%s has another GummiMulti");
        snprintf(text, sizeof text, format, name), left_ = 4;
    }
    trade::Event event;
    bool any = false;
    if (left_ < 1) {
        std::lock_guard<std::recursive_mutex> lock(trade::busy);
        if (!trade::events.empty()) event = trade::events.front(), trade::events.erase(trade::events.begin()), any = true;
    }
    if (any) {
        bool es = notice::spanish();
        char thing[40], things[56];
        trade::name(event.thing, thing, sizeof thing);
        if (event.thing == trade::MUNNY) snprintf(things, sizeof things, es ? "%d platines" : "%d munny", event.amount);
        else snprintf(things, sizeof things, event.amount == 1 ? "%s" : "%s x%d", thing, event.amount);
        const char *format = !strcmp(event.what, "got") ? (es ? "Recibes: %s" : "You get: %s") : !strcmp(event.what, "given") ? (es ? "Entregado: %s" : "Given: %s") :
            !strcmp(event.what, "wanted") ? (es ? "Te pide: %s" : "Wanted: %s") : !strcmp(event.what, "refused") ? (es ? "No te da: %s" : "Refused: %s") : (es ? "Vuelve: %s" : "Back: %s");
        snprintf(text, sizeof text, format, things), left_ = 3;
    }
    if (left_ > 0) notice::show(text, now()), left_ -= now() - before < 0.1 ? now() - before : 0;
    before = now();
    static double measured;
    wire::Live live = {}; char place[5]; int flags;
    if (now() - measured > 5 && (measured = now(), wire::measure(live, place, flags)))
        say("line: %d ms, relay %s, flags %x, good %.2f, out %.0f B/s, in %.0f B/s", live.ping, *place ? place : "-", flags, live.near_end, live.out_bytes, live.in_bytes);
}

// What has been chosen in the menu is kept for the next time, but not by the games for tests.
static void choices(bool keep) {
    static const struct { const char *name; uint8_t *what; int most; } RULES[] = {{"names", &rules::own.names, 1}, {"trade", &rules::own.trade, 1}, {"life", &rules::own.life, 3}, {"harm", &rules::own.harm, 3}};
    char place[MAX_PATH + 32], test[8];
    if (GetEnvironmentVariableA("GUMMIMULTI_TEST", test, sizeof test)) return;
    DWORD size = GetEnvironmentVariableA("LOCALAPPDATA", place, MAX_PATH);
    if (!size || size >= MAX_PATH) return;
    strcat(place, "\\GummiMulti"), CreateDirectoryA(place, nullptr), strcat(place, "\\kh1.ini");
    char text[4];
    for (auto &one : RULES)
        if (keep) snprintf(text, sizeof text, "%d", *one.what), WritePrivateProfileStringA("rules", one.name, text, place);
        else if (int value = GetPrivateProfileIntA("rules", one.name, *one.what, place); value >= 0 && value <= one.most) *one.what = uint8_t(value);
    if (!keep) wire::open_to_all = GetPrivateProfileIntA("menu", "open", 0, place) != 0, may_change = GetPrivateProfileIntA("menu", "share", 1, place) != 0;
    else WritePrivateProfileStringA("menu", "open", wire::open_to_all ? "1" : "0", place), WritePrivateProfileStringA("menu", "share", may_change ? "1" : "0", place);
}
static void keep_choices() { choices(true); }

static Actor *in_the_menu() {
    return seat && game::party()[seat] == friend_place && !game::saving() && game::alive(game::member(0)) ? game::member(0) : nullptr;
}

static volatile bool leaving, left, ended;
static std::mutex working;
static double last_frame = -1;
static void *task, *ours; // where the mod works, and what is there in its place
static void trades() {
    static bool had;
    bool has = wire::now().state != wire::ALONE; // also while the friend is waited for
    if (had && !has) trade::alone();
    had = has;
    trade::update(now(), connected(), game::alive(game::member(0)) && !game::saving());
}
// Both are left in the same place by a scene or a door, one inside the other: the guest, if still, takes a step aside.
static void step_aside() {
    static double still;
    Actor *sora = game::member(0), *other = friend_.actor;
    if (wire::host || !together() || !friend_.holds() || !game::alive(sora) || sora->motion || game::scene() || game::saving() ||
        std::fabs(sora->x - other->x) > 38 || std::fabs(sora->z - other->z) > 38 || std::fabs(sora->y - other->y) > 5) { still = now(); return; }
    if (now() - still < 0.3 || now() - still > 1.3) return; // against a wall it stays
    sora->x += 3 * std::cos(sora->yaw), sora->z -= 3 * std::sin(sora->yaw);
}
static void frame() {
    std::lock_guard<std::mutex> lock(working);
    last_frame = now();
    if (leaving) {
        if (left) return;
        heard = -1e9; // as if the friend had gone
        the_friend(), foes::leave(), things::leave(), companions_of_the_host(), foes::watch_party(false), game::show_gauge(nullptr, 0, 0), sheets();
        notice::frame(now(), true);
        for (game::Job *job = game::first_job(); job; job = job->next) if (job->work == ours) job->work = task;
        title::take_away(), menu::take_away(), ship::take_away();
        left = true;
        return;
    }
    wire::playing = true;
    if (int lost = game::end_lost_jobs()) say("%d jobs of nobody end", lost);
    if (!*my_name && *wire::my_name) notice::plain(my_name, wire::my_name, sizeof my_name);
    look_who_it_is();
    if (from_title) from_title = false, ++entries, begin_again(), journey::arrive();
    hear();
    rules::on = connected();
    say_with_whom();
    const game::Vitals *own = game::alive(game::member(0)) ? game::vitals(game::member(0)) : nullptr;
    journey::standing = own && own->hp > 0;
    journey::friend_name = theirs.name;
    journey::friend_up = last().life[0].hp > 0;
    journey::friend_body = friend_.actor && game::alive(friend_.actor) ? friend_.actor : nullptr;
    game::end_unseen_numbers();
    journey::follow();
    notice::frame(now());
    the_friend();
    step_aside();
    companions_of_the_host();
    foes::frame(now(), together(), stopped, friend_.actor, companions[0].actor, companions[1].actor);
    things::frame(now(), together(), foes::on, friend_.actor);
    wheel::frame(now(), together(), friend_.actor);
    game::show_gauge(friend_.actor, -68, 20);
    label::frame(friend_.actor, theirs.name, last().life[0].hp, last().life[0].max_hp, together() && rules::now().names);
    sheets();
    trades();
    tell();
}

// In the menu, and between rooms, the game stops its frames. The friend must know that we are still here, and in
// the menu what each one has is still shared.
static void meanwhile() {
    std::lock_guard<std::mutex> lock(working);
    static double told;
    if (title::here()) {
        if (!leaving) hear_in_title();
        else if (!left) title::take_away(), menu::take_away(), left = true;
        return;
    }
    if (from_title) return;
    if (leaving && !left && ship::aboard()) { title::take_away(), menu::take_away(), ship::take_away(), left = true; return; }
    if (!leaving) menu::own_texts();
    if (last_frame >= 0 && !leaving) look_who_it_is();
    if (last_frame >= 0 && !leaving) journey::watch(now());
    if (last_frame < 0 || leaving || now() - last_frame < 0.1) return;
    if (now() - told > 0.1) {
        uint8_t alive[2 + sizeof(rules::Set)] = {ALIVE, uint8_t(may_change)};
        memcpy(alive + 2, &rules::own, sizeof(rules::Set));
        told = now(), wire::send(alive, sizeof alive);
    }
    if (journey::loading() || ship::aboard()) hear();
    if (game::menu()) hear(), rules::on = connected(), sheets(), trades();
}

// The mod works inside one of the tasks of the frame, the one that sees whom each blow reaches. The game looks for that
// task in many moments and adds it if it does not find it, and with two of them no blow counts: so it finds ours as well.
static uint64_t inside(void *, void *, void *, void *);
static void step_in() {
    for (game::Job *job = game::first_job(); job; job = job->next) {
        if (job->work == reinterpret_cast<void *>(&inside)) return;
        if (job->work != task) continue;
        static int world = -1, room = -1;
        if (world != game::world() || room != game::room()) world = game::world(), room = game::room(), say("in a new room: %d %d", world, room);
        job->work = reinterpret_cast<void *>(&inside);
        return;
    }
}
static void *find_task(void *work) {
    void *found = game::call<void *>(0x284660, work);
    return found || work != task ? found : game::call<void *>(0x284660, &inside);
}
static uint64_t inside(void *a, void *b, void *c, void *d) {
    if (!leaving) menu::in_the_frame(true);
    frame();
    return reinterpret_cast<uint64_t (*)(void *, void *, void *, void *)>(task)(a, b, c, d);
}
// The scripts of the room are another one of those tasks.
static void *scripts;
static uint64_t around_scripts(void *a, void *b, void *c, void *d) {
    {
        std::lock_guard<std::mutex> lock(working);
        if (!leaving && last_frame >= 0 && !journey::before_scripts()) return 0;
    }
    uint64_t result = reinterpret_cast<uint64_t (*)(void *, void *, void *, void *)>(scripts)(a, b, c, d);
    std::lock_guard<std::mutex> lock(working);
    journey::after_scripts();
    return result;
}
// And where it shows the life of the enemies, that of the friend.
static void *bars;
static uint64_t around_bars(void *a, void *b, void *c, void *d) {
    uint64_t result = reinterpret_cast<uint64_t (*)(void *, void *, void *, void *)>(bars)(a, b, c, d);
    std::lock_guard<std::mutex> lock(working);
    if (leaving || last_frame < 0) return result;
    if (!ship::aboard()) label::draw(now());
    else label::draw_in_ship(now(), rules::now().names && journey::beside(), theirs.name, journey::theirs.flight.energy, journey::theirs.flight.most);
    return result;
}
// Where the game was when it failed, for the log of the tests.
static LONG CALLBACK failed(EXCEPTION_POINTERS *what) {
    auto code = what->ExceptionRecord->ExceptionCode;
    static int told;
    if ((code == EXCEPTION_ACCESS_VIOLATION || code == EXCEPTION_ILLEGAL_INSTRUCTION || code == EXCEPTION_INT_DIVIDE_BY_ZERO || code == EXCEPTION_STACK_OVERFLOW || code == 0xc0000374) && told++ < 3) {
        auto place = reinterpret_cast<uint8_t *>(what->ContextRecord->Rip);
        say("failed %lx at %llx, address %llx", code, static_cast<unsigned long long>(place - game::base()), static_cast<unsigned long long>(what->ExceptionRecord->ExceptionInformation[1]));
        // Whose turn it was, if one of the registers says it.
        for (uint64_t held : {what->ContextRecord->Rdi, what->ContextRecord->Rsi, what->ContextRecord->Rbx, what->ContextRecord->Rcx}) {
            auto *who = reinterpret_cast<Actor *>(held);
            if (who < game::room_actors() || who >= game::room_actors() + game::ROOM_ACTORS) continue;
            say("  with %x (place %d): motion %x, asked %x, state %x%s", who->id, int(who - game::room_actors()), who->motion, who->asked_motion, who->state, who == friend_.actor ? ", the friend" : "");
        }
        auto stack = reinterpret_cast<uint64_t *>(what->ContextRecord->Rsp);
        for (int i = 0, shown = 0; i < 200 && shown < 14; ++i) {
            uint64_t from = stack[i] - reinterpret_cast<uint64_t>(game::base());
            if (from > 0x1000 && from < 0x3d0000) say("  from %llx", static_cast<unsigned long long>(from)), ++shown;
        }
        // And who was being looked after, from the nearest call.
        const Actor *before = nullptr;
        for (int i = 0, shown = 0; i < 400 && shown < 8; ++i) {
            auto *who = reinterpret_cast<const Actor *>(stack[i]);
            if (who < game::room_actors() || who >= game::room_actors() + game::ROOM_ACTORS || who == before) continue;
            if ((reinterpret_cast<const uint8_t *>(who) - reinterpret_cast<const uint8_t *>(game::room_actors())) % sizeof(Actor)) continue;
            before = who, ++shown;
            say("  over %x (place %d): motion %x, state %x, flags %x", who->id, int(who - game::room_actors()), who->motion, who->state, who->flags);
        }
        // Whose mind it was, and what it had to think with.
        if (auto *mind = game::at<uint64_t *>(0x2db7b48)) {
            say("  mind %p: state %llx, data %llx %llx %llx %llx", static_cast<void *>(mind), static_cast<unsigned long long>(mind[0]), static_cast<unsigned long long>(mind[3]), static_cast<unsigned long long>(mind[4]), static_cast<unsigned long long>(mind[5]), static_cast<unsigned long long>(mind[6]));
            for (int i = 0; i < game::ROOM_ACTORS; ++i) {
                game::Actor *one = game::room_actors() + i;
                auto *all = reinterpret_cast<uint32_t *>(one);
                for (int j = 0; j < int(sizeof(*one) / 4); ++j)
                    if ((all[j] && all[j] == game::handle(mind)) || (j + 1 < int(sizeof(*one) / 4) && *reinterpret_cast<uint64_t *>(all + j) == reinterpret_cast<uint64_t>(mind)))
                        say("  it is of %x (place %d): state %x, flags %x, at %x", one->id, i, one->state, one->flags, j * 4);
                if (one->state & 1 && one->id >> 16 == 3) say("  %x: state %x, flags %x, mind %p", one->id, one->state, one->flags, static_cast<void *>(game::real(game::script(one))));
            }
            auto *up = reinterpret_cast<uint64_t *>(what->ContextRecord->Rsp);
            for (int i = 0; i < 300; ++i) {
                auto *work = reinterpret_cast<uint64_t *>(up[i]);
                if (up[i] < 0x10000 || up[i] & 3 || IsBadReadPtr(work, 0x40) || work[7] != reinterpret_cast<uint64_t>(mind)) continue;
                auto *one = static_cast<game::Actor *>(game::real(*reinterpret_cast<uint32_t *>(work + 3)));
                if (one && !IsBadReadPtr(one, sizeof *one)) say("  it thinks for %x (%p): state %x, flags %x, motion %x", one->id, static_cast<void *>(one), one->state, one->flags, one->motion);
            }
            for (int i = 0; i < 0x40; i += 8) say("  +%x: %llx", i * 8, static_cast<unsigned long long>(mind[i]));
        }
        if (place - game::base() < 0x2cc620 || place - game::base() > 0x2cd1c4) return EXCEPTION_CONTINUE_SEARCH;
        // In the program of someone.
        auto *has = reinterpret_cast<uint8_t *>(what->ContextRecord->Rsi) - 0x18;
        auto *code = *reinterpret_cast<uint8_t **>(has + 0x18);
        say("program %p (+%llx): state %x, code %llx, calls +%x, stack +%x, asks %llx for %d", static_cast<void *>(has), static_cast<unsigned long long>(has - game::base()), *reinterpret_cast<uint32_t *>(has),
            static_cast<unsigned long long>(code - game::base()), int(*reinterpret_cast<uint8_t **>(has + 0x20) - has), int(*reinterpret_cast<uint8_t **>(has + 0x28) - has),
            static_cast<unsigned long long>(*reinterpret_cast<uint64_t *>(what->ContextRecord->Rbx) - reinterpret_cast<uint64_t>(game::base())), int(what->ContextRecord->R9));
        auto *words = reinterpret_cast<uint32_t *>(has + 0x400);
        for (int i = 0; i < 64; i += 8) say("  +%x: %x %x %x %x %x %x %x %x", 0x400 + i * 4, words[i], words[i + 1], words[i + 2], words[i + 3], words[i + 4], words[i + 5], words[i + 6], words[i + 7]);
        auto *line = reinterpret_cast<uint16_t *>(code - 64);
        for (int i = 0; i < 40; i += 8) say("  code %d: %x %x %x %x %x %x %x %x", i - 32, line[i], line[i + 1], line[i + 2], line[i + 3], line[i + 4], line[i + 5], line[i + 6], line[i + 7]);
        for (int i = 0; i < game::ROOM_ACTORS; ++i) {
            game::Actor *one = game::room_actors() + i;
            if (one->state & 1) say("  %x: state %x, program %p", one->id, one->state, game::real(game::script(one)));
        }
    }
    return EXCEPTION_CONTINUE_SEARCH;
}
static DWORD WINAPI stay(void *) {
    if (!game::known()) return say("another version of the game"), 0;
    GetEnvironmentVariableA("GUMMIMULTI_NAME", my_name, sizeof my_name);
    wire::say = say;
    choices(false);
    wire::open();
    char log[4];
    if (GetEnvironmentVariableA("GUMMIMULTI_LOG", log, sizeof log)) AddVectoredExceptionHandler(1, failed);
    task = game::base() + 0x2b4460, ours = reinterpret_cast<void *>(&inside);
    scripts = game::base() + 0x1a2320;
    bars = game::base() + 0x2758b0;
    journey::fighting = foes::any_standing, journey::missing_boss = foes::boss_only_there, journey::still_falling = foes::still_falling, foes::nobody_comes = journey::nobody_comes;
    things::held = foes::held;
    foes::say = things::say = journey::say = ship::say = menu::say = say;
    menu::may_change = &may_change, menu::friend_allows = &allowed_there, menu::changed = keep_choices, menu::fourth = in_the_menu;
    journey::to_go = same_party;
    menu::to_open = [] { std::lock_guard<std::mutex> lock(working); take_seat(); };
    menu::to_save = [] { std::lock_guard<std::mutex> lock(working); forget_sheets(true); say("the menu to save"); };
    trade::worn = worn, trade::moved = moved;
    menu::find_task = find_task;
    if (!menu::put()) say("the menu cannot be changed");
    title::now = now;
    if (!title::put()) say("the title cannot be changed");
    journey::hook(true), wheel::hook(true), things::hook(true);
    say("ready");
    for (; !left; Sleep(4)) {
        meanwhile();
        if (!leaving) step_in();
        for (game::Job *job = game::first_job(); job; job = job->next) if (job->work == scripts || job->work == reinterpret_cast<void *>(&around_scripts)) job->work = reinterpret_cast<void *>(&around_scripts); else if (job->work == bars) job->work = reinterpret_cast<void *>(&around_bars);
    }
    for (game::Job *job = game::first_job(); job; job = job->next) {
        if (job->work == reinterpret_cast<void *>(&inside)) job->work = task;
        if (job->work == reinterpret_cast<void *>(&around_scripts)) job->work = scripts;
        if (job->work == reinterpret_cast<void *>(&around_bars)) job->work = bars;
    }
    journey::hook(false), wheel::hook(false), things::hook(false);
    wire::close_all();
    say("out");
    ended = true;
    return 0;
}
// Puts everything back as the game had it.
extern "C" __declspec(dllexport) DWORD WINAPI leave(void *) { leaving = true; for (int i = 0; i < 100 && !ended; ++i) Sleep(20); return ended; }
// The game asks for this library of Windows, looks first in its own folder, and so loads the mod.
extern "C" __declspec(dllexport) HRESULT WINAPI DirectInput8Create(HINSTANCE a, DWORD b, const GUID &c, void **d, void *e) {
    static FARPROC real = [] {
        wchar_t place[MAX_PATH + 16];
        GetSystemDirectoryW(place, MAX_PATH);
        HMODULE from = LoadLibraryW(wcscat(place, L"\\dinput8.dll"));
        return from ? GetProcAddress(from, "DirectInput8Create") : nullptr;
    }();
    return real ? reinterpret_cast<HRESULT (WINAPI *)(HINSTANCE, DWORD, const GUID &, void **, void *)>(real)(a, b, c, d, e) : E_FAIL;
}
BOOL WINAPI DllMain(HINSTANCE module, DWORD why, void *) {
    if (why == DLL_PROCESS_ATTACH) DisableThreadLibraryCalls(module), CloseHandle(CreateThread(nullptr, 0, stay, nullptr, 0, nullptr));
    return TRUE;
}
