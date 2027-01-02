// What the mod knows of Kingdom Hearts Final Mix on Steam. Places are counted from the start of the program.
#pragma once
#include <windows.h>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <vector>

namespace game {
inline uint8_t *base() { static auto at = reinterpret_cast<uint8_t *>(GetModuleHandleW(nullptr)); return at; }
template <class T> T &at(uintptr_t place) { return *reinterpret_cast<T *>(base() + place); }
template <class R, class... A> R call(uintptr_t place, A... values) {
    return reinterpret_cast<R (*)(A...)>(base() + place)(values...);
}

// After an update of the game the places are others, and the mod does nothing until it has been tried.
inline bool known() {
    auto dos = reinterpret_cast<IMAGE_DOS_HEADER *>(base());
    auto header = reinterpret_cast<IMAGE_NT_HEADERS *>(base() + dos->e_lfanew);
    return header->FileHeader.TimeDateStamp == 0x669e37ce && header->OptionalHeader.SizeOfImage == 49876992;
}

// A character of the room.
struct Actor {
    uint32_t flags, id; uint8_t _8[8];
    float x, y, z, w;
    float ahead[4], facing[3], yaw;
    uint8_t _40[0x2c];
    uint32_t vitals; uint8_t _70[0x28];
    uint32_t held; uint8_t _9c[0x94]; // the vine that it swings from
    uint32_t record; uint8_t _134[0x18];
    uint32_t weapon; uint8_t _150[0x10];
    uint32_t motion_flags, motion; uint8_t _168[4];
    float motion_time; uint8_t _170[8];
    uint32_t asked, asked_motion, asked_start; float asked_blend; uint8_t _188[0x1ec];
    uint32_t state; uint8_t _378[0x2c]; uint32_t shut[3]; uint8_t _3b0[0x100];
};
static_assert(offsetof(Actor, yaw) == 0x3c && offsetof(Actor, vitals) == 0x6c && offsetof(Actor, held) == 0x98 && offsetof(Actor, record) == 0x130 &&
    offsetof(Actor, weapon) == 0x14c && offsetof(Actor, motion_time) == 0x16c && offsetof(Actor, asked) == 0x178 &&
    offsetof(Actor, state) == 0x374 && offsetof(Actor, shut) == 0x3a4 && sizeof(Actor) == 0x4b0, "layout");

// Whom the room brings, and with which model.
struct Record {
    uint32_t id, flags, model, _c; uint8_t _10[12];
    float x, y, z, w; uint8_t _2c[0x20];
    uint16_t character, _4e; uint8_t _50[4];
    uint8_t kind, species, run, motion, _58, weight, place, _5b[5];
    uint32_t files[2]; char name[16];
};
static_assert(offsetof(Record, x) == 0x1c && offsetof(Record, character) == 0x4c && offsetof(Record, kind) == 0x54 &&
    offsetof(Record, name) == 0x68 && sizeof(Record) == 0x78, "layout");

// Each thing that the game does in a frame.
struct Job { uint32_t _0, order; Job *next; void *work; Actor *actor; void *brain; };
static_assert(offsetof(Job, work) == 0x10 && offsetof(Job, brain) == 0x20, "layout");

// What a member of the party has, as it is saved.
struct Sheet { uint8_t level, hp, max_hp, mp, max_mp, ap, strength, defense, _8[0x10], accessories, accessory[8], items, item[8],
    _2a[8], weapon, _33[9]; uint8_t exp[4], ability[0x34]; };
static_assert(offsetof(Sheet, accessories) == 0x18 && offsetof(Sheet, items) == 0x21 && offsetof(Sheet, weapon) == 0x32 &&
    offsetof(Sheet, ability) == 0x40 && sizeof(Sheet) == 0x74, "layout");

enum { SORA, DONALD, GOOFY, NOBODY = 0xff };
enum : uint32_t { ARMED = 0x4000 }; // of the flags of a character: its weapon is seen
// What a character has in the middle of a fight.
struct Vitals { uint8_t _0[0x3c]; int32_t hp, max_hp, mp, max_mp, strength, defense; };
inline Vitals *vitals(const Actor *actor);
inline Actor *member(int slot) { return at<Actor *>(0x2d37280 + slot * 8); }
inline Actor *room_actors() { return &at<Actor>(0x2d372a0); }
inline const int ROOM_ACTORS = 96;
inline bool alive(const Actor *actor) { return actor && (actor->state & 3) == 1; }
inline Sheet &sheet(int character) { return reinterpret_cast<Sheet *>(&at<uint8_t>(0x2de9364))[character]; }
inline uint8_t *party() { return &at<uint8_t>(0x2de97ee); }      // the three who are here, and one who waits
inline uint8_t *stock() { return &at<uint8_t>(0x2de97fa); }      // how many there are of each object
inline int world() { return at<int32_t>(0x233fe94); }
inline int room() { return at<int32_t>(0x233fe8c); }
// What goes on in the room: 2 is a scene. The matches of the cups of the Coliseum carry 0x18, and there one plays as always.
inline int32_t acts() { int32_t how = at<int32_t>(0x23ab2d0); return how & 0x10 ? how & 7 : how; }
inline bool scene() { return acts() != 0; }
inline bool menu() { return at<int32_t>(0x232dfa0) != 0; }

inline void *real(uint32_t handle) { return handle ? call<void *>(0x38adc0, handle) : nullptr; }
inline uint32_t handle(void *place) { return call<uint32_t>(0x38ad90, place); }
inline Record *record(const Actor *actor) { return static_cast<Record *>(real(actor->record)); }

inline Vitals *vitals(const Actor *actor) { return static_cast<Vitals *>(real(actor->vitals)); }
inline Vitals &menu_vitals(int character) { return *reinterpret_cast<Vitals *>(&at<uint8_t>(0x2e941e0 + character * 0x100)); }
// Why the game is stopped: 1 and 2 are the pauses of a scene and of a fight.
inline bool saving() { return at<int32_t>(0x232dfa4) > 2; }

inline Job *first_job() { return at<Job *>(0x2867380 + 0x10); }
inline Job *job_of(const Actor *actor) {
    for (Job *job = at<Job *>(0x2d5ab00 + 0x10); job; job = job->next)
        if (job->actor == actor && job->work == base() + 0x297fe0) return job;
    return nullptr;
}

// Who goes at the same time as the room clears its places never gets to end what it does each frame, and that stays behind.
// The next one to come to its place would have it as well as its own: it would think twice, and no blow would reach it.
inline int end_lost_jobs() {
    static const uint32_t THERE = 1;
    int ended = 0;
    void *task = base() + 0x297fe0;
    for (Job **link = &at<Job *>(0x2d5ab00 + 0x10); Job *job = *link;) {
        bool lost = job->work == task && job->actor && !(job->actor->state & THERE);
        if (!lost && job->work == task) for (Job *later = job->next; later && !lost; later = later->next) lost = later->actor == job->actor && later->work == task;
        if (lost) *link = job->next, job->_0 &= ~0xffffu, ++ended;
        else link = &job->next;
    }
    return ended;
}

// Swinging goes at the pace of the vine: the game fails if there is none.
enum : uint32_t { SWINGING = 0xbf, IN_THE_AIR = 5, VINE_STILL = 1, VINE_SWINGS = 2 };
// As the game itself asks for a motion.
inline void play(Actor *actor, uint32_t motion, float blend = 8) {
    actor->asked_motion = motion, actor->asked_start = 0, actor->asked_blend = blend, actor->asked = 1;
    actor->motion_flags = (actor->motion_flags & ~0x10u) | 1;
}
inline void put(Actor *actor, float x, float y, float z, float yaw) {
    actor->x = x, actor->y = y, actor->z = z, actor->yaw = yaw;
    actor->ahead[0] = actor->facing[0] = sinf(yaw), actor->ahead[2] = actor->facing[2] = cosf(yaw);
    actor->ahead[1] = actor->facing[1] = 0;
}

// One more character, with the model and the motions of a member of the party, without taking the place of anyone.
inline Actor *create(int character, float x, float y, float z) {
    static Record tables[2][512]; // the list of the room, with place for more
    static int turn, own;         // which one is used, and how many the room had
    Record *&now = at<Record *>(0x296b630);
    int32_t &count = at<int32_t>(0x296b628);
    if (!now || count <= 0 || count >= 512) return nullptr;
    int from = 0;
    // By who it is: in the room of a boss, the first one of the list may be the boss.
    while (from < count && !((now[from].id >> 16) == 3 && now[from].kind <= 1 && now[from].character == character)) ++from;
    if (from == count || !now[from].model) return nullptr;
    if (now != tables[turn]) {
        // There may be only one list: the game writes in it how things are, as from where a chest can be opened.
        Record *next = tables[turn ^= 1];
        memcpy(next, now, count * sizeof(Record));
        for (int i = 0; i < ROOM_ACTORS; ++i) {
            Actor &one = room_actors()[i];
            auto *who = one.state & 3 ? record(&one) : nullptr;
            if (who >= now && who < now + count) one.record = handle(next + (who - now));
        }
        now = next, own = count;
    }
    // In the place of one who has left, if there is any.
    int to = own;
    for (bool used = true; to < count; ++to) {
        used = false;
        for (int i = 0; i < ROOM_ACTORS; ++i) used = used || (room_actors()[i].state & 3 && record(room_actors() + i) == now + to);
        if (!used) break;
    }
    if (to >= 511) return nullptr;
    Record &added = now[to] = now[from];
    added.id = 0x30000u | (0x400 + to), added.character = 0xc8;
    added.kind = 4, added.motion = 0, added.weight = 0, added.place = 0;
    added.x = x, added.y = y, added.z = z, added.w = 0;
    if (to == count) ++count;
    return call<Actor *>(0x290d60, added.id);
}
inline void arm(Actor *actor, int character) {
    Record *who = record(actor);
    if (!who || actor->weapon) return;
    uint16_t before = who->character;
    who->character = uint16_t(character);
    void *weapon = call<void *>(0x286d60, actor);
    who->character = before;
    if (weapon) actor->weapon = handle(weapon);
}
// The weapon is given back as whoever took it: the game fails if it does not find its owner. The game does it by
// itself when a room goes away, and one of those made here may still be there.
struct Taken { uint32_t flags; int32_t character; uint8_t _08[0x28]; };
static_assert(sizeof(Taken) == 0x30, "layout");
inline void give_weapon_back(Actor *actor) {
    Record *who = real(actor->weapon) ? record(actor) : nullptr;
    if (!who) return;
    uint16_t before = who->character;
    if (before == 0xc8) who->character = SORA;
    bool known = false;
    for (int i = 0; i < 3; ++i) {
        const Taken &one = (&at<Taken>(0x296b540))[i];
        known = known || ((one.flags & 1) && one.character == who->character);
    }
    if (known) call<void>(0x2868e0, actor);
    who->character = before;
}
// The game has room for the life of 32 characters in a room, and keeps the one of a character that goes away in this way:
// after many scenes there would be none left, and it closes. It is given back when the character is no longer there.
struct Kept { Actor *actor; uint32_t id; uint32_t vitals; };
inline std::vector<Kept> kept_lives;
inline void give_lives_back() {
    for (size_t i = 0; i < kept_lives.size();) {
        Kept one = kept_lives[i];
        if (one.actor->state & 3 && one.actor->id == one.id && one.actor->vitals == one.vitals) { ++i; continue; }
        bool taken = false;
        for (int k = 0; k < ROOM_ACTORS; ++k) taken = taken || (room_actors()[k].state & 3 && room_actors()[k].vitals == one.vitals);
        if (!taken) call<void>(0x2a4f10, real(one.vitals));
        kept_lives.erase(kept_lives.begin() + i);
    }
}
inline void remove(Actor *actor) {
    give_weapon_back(actor);
    if (alive(actor) && real(actor->vitals)) kept_lives.push_back({actor, actor->id, actor->vitals});
    call<void>(0x292390, actor);
}

// A blow that waits for a character to take it. The game has room for 64 of those that come at any time.
struct Hit { uint32_t flags, who; int32_t damage; uint32_t type; float way[4]; int32_t part, count, group; uint32_t attack, next, from, spot, _3c; };
static_assert(offsetof(Hit, way) == 0x10 && offsetof(Hit, attack) == 0x2c && offsetof(Hit, next) == 0x30 && sizeof(Hit) == 0x40, "layout");
inline uint32_t &hits(Actor *actor) { return *reinterpret_cast<uint32_t *>(reinterpret_cast<uint8_t *>(actor) + 0x3ec); }
inline uint32_t where(const Actor *actor) { return *reinterpret_cast<const uint32_t *>(reinterpret_cast<const uint8_t *>(actor) + 0x70); } // 0 on the ground
enum { FREE = 0x10 }; // neither the ground nor its weight move it
inline uint32_t script(const Actor *actor) { return *reinterpret_cast<const uint32_t *>(reinterpret_cast<const uint8_t *>(actor) + 0x144); }
inline const int SCRIPT = 0xeb0, PROGRAMS = 64;
inline Hit *next_hit(Actor *actor) { return call<Hit *>(0x2bf160, actor); }
inline void clear_hits(Actor *actor) { call<void>(0x2bf1d0, actor); }
// What an attack is like, which who takes it may ask. It is only numbers.
inline const int ATTACK = 0x70;
inline bool may_be_hit(Actor *actor) { return call<int>(0x292070, actor) != 0; }
inline bool strike(Actor *actor, Actor *who, int damage, uint32_t type, const float *way, const void *attack, int part = -1) {
    static uint8_t attacks[64][ATTACK + 16];
    static int turn;
    Hit *hit = call<Hit *>(0x2bf060, actor, 0);
    if (!hit) return false;
    hit->who = who ? handle(who) : 0, hit->damage = damage, hit->type = type, hit->part = part;
    memcpy(hit->way, way, sizeof hit->way);
    hit->way[3] = 1;
    uint8_t *kept = attacks[turn++ % 64];
    memset(kept, 0, sizeof attacks[0]);
    if (attack) memcpy(kept, attack, ATTACK);
    hit->attack = handle(kept);
    return true;
}
// An attack while it lasts, and only a part of it touches anyone. Some stop others: a guard, or a swing against a swing.
struct Attack { uint32_t flags, result; uint8_t _08[0x2c]; uint32_t who; uint8_t _38[0x88]; };
static_assert(offsetof(Attack, who) == 0x34 && sizeof(Attack) == 0xc0, "layout");
inline double swung[8]; // when the last swing of each class was
inline void note_swings(Actor *actor, double now) {
    if (!alive(actor)) return;
    for (int i = 0; i < 64; ++i) {
        Attack &one = (&at<Attack>(0x2db4710))[i];
        if ((one.flags & 0x210800) == 0x10800 && real(one.who) == actor) swung[one.flags >> 17 & 7] = now;
    }
}
// A shot meets the sword before the body, and here only the second is known: a swing of a moment ago is good as well.
inline bool stops(Actor *actor, const uint8_t *attack, const float *way, double now, bool shot) {
    if (actor->facing[0] * way[0] + actor->facing[2] * way[2] > -0.3f) return false; // it comes from behind
    int kind = attack[0x38] & 7;
    for (int k = 0; k < 8; ++k)
        if (swung[k] > 0 && now - swung[k] <= (shot ? 0.2 : 0) && at<uint8_t>(0x528cb8 + kind) >> k & 1) return true;
    return false;
}
// The numbers that come out of who falls only go on while they are on the screen, and scenes wait for them to end. When
// the friend beats somebody out of sight they would never end. The first word says how far they are, the second for how long.
inline void end_unseen_numbers() {
    static const struct { uint32_t place, size; } KINDS[] = {{0x282f280, 0x860}, {0x2826150, 0xab0}};
    for (auto &kind : KINDS)
        for (int i = 0; i < 10; ++i) {
            int32_t *one = &at<int32_t>(kind.place + i * kind.size);
            if (one[0] && one[1] > 300) one[0] = 0;
        }
}
inline Actor *find(uint32_t id) {
    for (int i = 0; i < ROOM_ACTORS; ++i) if (alive(room_actors() + i) && room_actors()[i].id == id) return room_actors() + i;
    return nullptr;
}
// A chest: its number says what it holds, and the game keeps which ones have been opened.
inline int chest(const Actor *actor) {
    auto *who = alive(actor) ? reinterpret_cast<uint8_t *>(record(actor)) : nullptr;
    return who && who[0x54] == 8 ? *reinterpret_cast<int16_t *>(who + 0x48) : -1;
}
// Something that can be pushed, as the big boxes.
// What can be broken, or rolls when it is touched: boxes and barrels.
inline bool fragile(const Actor *actor) {
    auto *who = alive(actor) ? reinterpret_cast<uint8_t *>(record(actor)) : nullptr;
    return who && (who[0x54] == 9 || who[0x54] == 0xa);
}
inline bool heavy(const Actor *actor) {
    auto *who = alive(actor) ? reinterpret_cast<uint8_t *>(record(actor)) : nullptr;
    return who && who[0x54] == 9;
}
inline bool pushes(const Actor *actor) { return actor->motion == 188 || actor->motion == 189; }
inline bool chest_open(int number) { return call<int>(0x2850f0, number) != 0; }
inline void open_chest(Actor *who, Actor *chest) { call<void>(0x2b58e0, who, chest); }
// Someone of the room who has not come yet, if its model is here. The people who play against Sora come and go with
// their scene.
inline Actor *bring(uint32_t id) {
    Record *all = at<Record *>(0x296b630);
    const int count = at<int32_t>(0x296b628);
    for (int i = 0; all && i < count; ++i) {
        if (all[i].id != id) continue;
        // Those of the same kind share one model, and the game only gives it to each one when it calls it: as the shadows of
        // the big one.
        for (int j = 0; !all[i].model && all[i].character >= 300 && j < count; ++j)
            if (all[j].character == all[i].character && all[j].files[0] == all[i].files[0] && all[j].files[1] == all[i].files[1] && all[j].model && real(all[j].model))
                all[i].model = all[j].model;
        return all[i].character >= 300 && all[i].model && real(all[i].model) ? call<Actor *>(0x290d60, id) : nullptr;
    }
    return nullptr;
}

// The same for a thing, like a barrel.
inline Actor *bring_thing(uint32_t id) {
    Record *all = at<Record *>(0x296b630);
    for (int i = 0; all && i < at<int32_t>(0x296b628); ++i)
        if (all[i].id == id) return all[i].model && real(all[i].model) ? call<Actor *>(0x290d60, id) : nullptr;
    return nullptr;
}

// Counts again what a member has in a fight, from its accessories and the rest.
inline void count_again(int character) {
    for (int slot = 0; slot < 3; ++slot) {
        Actor *actor = member(slot);
        Record *who = alive(actor) ? record(actor) : nullptr;
        Vitals *has = who && who->character == character ? vitals(actor) : nullptr;
        if (!has) continue;
        int hp = has->hp, mp = has->mp;
        call<void>(0x2a5130, character, has);
        has->hp = hp < has->max_hp ? hp : has->max_hp, has->mp = mp < has->max_mp ? mp : has->max_mp;
    }
}

// The letters of the game are not the ones of a computer. What it does not have is left out.
inline int write_name(uint8_t *to, int room, const char *name) {
    int size = 0;
    for (; *name && size < room - 1; ++name) {
        char c = *name;
        int letter = c >= 'A' && c <= 'Z' ? 0x2b + c - 'A' : c >= 'a' && c <= 'z' ? 0x45 + c - 'a' :
            c >= '0' && c <= '9' ? 0x21 + c - '0' : c == ' ' || c == '_' ? 1 : c == '+' ? 0x63 : c == '/' ? 0x66 : c == '.' ? 0x68 : c == ',' ? 0x69 : c == ':' ? 0x6b : uint8_t(c) >= 0xd2 ? uint8_t(c) : 0;
        if (letter) to[size++] = uint8_t(letter);
    }
    to[size] = 0;
    return size;
}
// The menu calls a character by the name of another. Its texts are read again every time that it opens.
inline void call_character(int character, const char *name) {
    uint8_t *texts = at<uint8_t *>(0x2e1f460);
    uint16_t *places = at<uint16_t *>(0x2e1f468);
    static const int FREE = 0x7000, ROOM = 32; // after the texts of the menu, which take less than 0x6000
    if (!menu() || !texts || !places || texts < base() || texts > base() + 0x3000000) return;
    uint16_t &place = places[15 + character];
    if (place == FREE) return;
    for (int i = 0; i < ROOM; ++i) if (texts[FREE + i]) return;
    // Longer than the longest of the game, it would leave its box.
    if (write_name(texts + FREE, 11, name)) place = FREE;
}

// The circles with the life of each one. There are five, and the party only uses three.
struct Gauge {
    int32_t kind, _4; Actor *actor; uint8_t _10[0x100];
    int32_t *moved; uint8_t _118[0x984];
    float shown, fading; uint8_t _aa4[0x34c];
};
static_assert(offsetof(Gauge, moved) == 0x110 && offsetof(Gauge, shown) == 0xa9c && sizeof(Gauge) == 0xdf0, "layout");
inline Gauge &gauge(int which) { return (&at<Gauge>(0x2811a00))[which]; }
inline int32_t &gauge_used(int which) { return (&at<int32_t>(0x28119e0))[which]; }

// The one of the friend is a copy of the second: the game itself chooses the face from the character.
inline void show_gauge(Actor *actor, int x, int y) {
    static int32_t place[64];
    static int which = -1;
    if (which >= 0 && (!gauge_used(which) || gauge(which).moved != place)) which = -1;
    if (!actor) {
        if (which >= 0) gauge_used(which) = 0, gauge(which) = Gauge{};
        which = -1;
        return;
    }
    place[0] = x, place[1] = y;
    Gauge &second = gauge(1);
    if (which < 0) {
        for (int free : {3, 4}) if (which < 0 && !gauge_used(free)) which = free;
        if (which < 0) return;
        gauge(which) = second;
        gauge_used(which) = 1;
    }
    Gauge &one = gauge(which);
    one.kind = 1, one.actor = actor, one.moved = place;
    one.shown = gauge(0).shown, one.fading = gauge(0).fading;
}
}
