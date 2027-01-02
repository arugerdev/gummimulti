// What fights leave in the room: shots, sparks and magic of the other game, and the prizes, which are the same in both.
#pragma once
#include "wire.h"
#include "game.h"

namespace things {
using game::Actor;
static const double DELAY = 0.09; // as the enemies that make them
static const int MOST = 44; // a dragon that breathes fire leaves as many, and they have to fit in a message

#pragma pack(push, 1)
// Which file it comes from, which of those in it, and how it is now.
struct Look { uint32_t number, file, sign; int32_t order; uint8_t which; float place[3]; int16_t turn[3]; uint16_t size[3]; uint8_t light[4]; };
struct Looks { uint8_t kind; uint32_t number; double time; int16_t world, room; uint8_t count; Look one[MOST]; };
static_assert(sizeof(Looks) <= 2048, "layout");
// Small ones are the money and the balls of life and magic. The others are objects.
struct Prize { uint8_t kind, object; uint32_t number; int16_t world, room; uint16_t what, flags; float place[3], way[4], left; };
struct Taken { uint8_t kind; uint32_t number; int16_t world, room; };
struct Chest { uint8_t kind; int16_t number, world, room; };
struct Spot_of { uint32_t id, turn; float x, y, z, yaw; };
struct Pushed { uint8_t kind, count; int16_t world, room; Spot_of one[16]; };
struct Broken { uint8_t kind; int16_t world, room; uint32_t id; float x, y, z; };
#pragma pack(pop)
enum { LOOKS = 8, PRIZE, TAKEN, CHEST = 17, PUSHED, BROKEN, BACK = 31 };

static void (*say)(const char *, ...);
static bool (*held)(const Actor *); // whether an enemy only does what it does in the other game
static bool on;

// ---- Shots, sparks and magic
struct Effect { uint32_t place, turn, size, light, _10, state, end, _1c, _20, matrix, _28, body, number, _34, file; };
static_assert(offsetof(Effect, body) == 0x2c && offsetof(Effect, file) == 0x38 && sizeof(Effect) == 0x3c, "layout");
static Effect *effects() { return &game::at<Effect>(0x2d678b0); }
static const int EFFECTS = 256;
static uint32_t &next_effect() { return game::at<uint32_t>(0x2537da0); }
struct Part { uint32_t data; int32_t index, number, _c[5]; };
struct File { uint32_t _0[3]; int32_t count; Part part[1]; };
static const uintptr_t PROGRAM = 49876992;

// Two files are the same if they hold the same things in the same places, and what is going to be used of them is the
// same as well: while a room or a scene is loading, or when it has gone, the list of a file may be there without the rest.
static uint32_t sign(const File *file, int which) {
    if (!file || file->count <= 0 || file->count > 400) return 0;
    uint32_t all = 2166136261u ^ uint32_t(file->count);
    for (int i = 0; i < file->count; ++i) {
        const Part &part = file->part[i];
        for (uint32_t value : {uint32_t(part.number), uint32_t(part.index), uint32_t(part.data - game::handle(const_cast<File *>(file)))})
            all = (all ^ value) * 16777619u;
    }
    for (int i = 0; i < file->count; ++i) {
        const Part &part = file->part[i];
        if (part.number != which) continue;
        uint32_t size = 64;
        for (int k = 0; k < file->count; ++k)
            if (uint32_t more = file->part[k].data - part.data; file->part[k].data > part.data && (size == 64 || more < size)) size = more;
        auto *data = static_cast<const uint8_t *>(game::real(part.data));
        if (!data || part.data < game::handle(const_cast<File *>(file))) return 0;
        size = (size > 2048 ? 2048 : size) & ~3u;
        for (uint32_t k = 0; k < size; k += 4) {
            uint32_t value;
            memcpy(&value, data + k, 4);
            if (value && !(value >> 31) && value >> 16 != 0x13) all = (all ^ value ^ k) * 16777619u; // the game notes places down in there, once it runs
        }
        return all ? all : 1;
    }
    return 0;
}
static File *find_file(uint32_t place, uint32_t signature, int which) {
    if (!signature) return nullptr;
    auto *same = reinterpret_cast<File *>(game::base() + place);
    if (place && place < PROGRAM - 0x4000 && sign(same, which) == signature) return same;
    for (int i = 0; i < game::ROOM_ACTORS; ++i) {
        Actor *actor = game::room_actors() + i;
        auto *file = game::alive(actor) ? static_cast<File *>(game::real(*reinterpret_cast<uint32_t *>(reinterpret_cast<uint8_t *>(actor) + 0x68))) : nullptr;
        if (file && sign(file, which) == signature) return file;
    }
    return nullptr;
}

// Where the enemy is the place: each game has its own fire there.
static bool manor() { return game::world() == 10 && game::room() == 8; }
struct Shown { uint32_t theirs, number; Effect *effect; bool seen; };
static Shown shown[64];
static Looks past[32];
static uint32_t newest, first;
static double gap = 1e9;
static bool own(const Effect &effect) {
    for (Shown &one : shown) if (one.effect == &effect && one.number == effect.number) return true;
    return false;
}
static bool lives(const Shown &one) { return one.effect && (one.effect->state & 3) && one.effect->number == one.number; }
static void stop(Shown &one) {
    if (lives(one)) game::call<void>(0x1dff80, one.effect);
    one = Shown{};
}
static void dress(Effect *effect, const Look &look) {
    float *place = static_cast<float *>(game::real(effect->place)), *turn = static_cast<float *>(game::real(effect->turn)),
        *size = static_cast<float *>(game::real(effect->size)), *light = static_cast<float *>(game::real(effect->light));
    if (!place || !turn || !size || !light) return;
    memcpy(place, look.place, 12);
    for (int i = 0; i < 3; ++i) {
        uint32_t much = uint32_t(look.size[i]) << 16; // the first half of the number is enough
        memcpy(size + i, &much, 4), turn[i] = look.turn[i] * 6.2831853f / 65536;
    }
    for (int i = 0; i < 4; ++i) light[i] = look.light[i] / 64.f;
}
static void show(double now) {
    const Looks *news = nullptr;
    for (const Looks &one : past)
        if (one.number && one.number + 32 > newest && one.time <= now - gap - DELAY && (!news || one.number > news->number)) news = &one;
    if (!news || news->world != game::world() || news->room != game::room()) { for (Shown &one : shown) stop(one); return; }
    for (Shown &one : shown) one.seen = false;
    for (int i = 0; i < news->count && i < MOST; ++i) {
        const Look &look = news->one[i];
        Shown *known = nullptr, *free = nullptr;
        for (Shown &one : shown) { if (one.theirs == look.number) known = &one; else if (!one.theirs && !free) free = &one; }
        if (!known && free) {
            *free = {look.number, 0, nullptr, true};
            File *file = find_file(look.file, look.sign, look.which);
            Effect *made = file ? game::call<Effect *>(0x2ae5b0, file, int(look.which), look.order) : nullptr;
            if (made) free->effect = made, free->number = made->number;
            else say("an effect is not here: %x %u", look.file, look.which);
            known = free;
        }
        if (!known) continue;
        known->seen = true;
        if (lives(*known)) dress(known->effect, look);
    }
    for (Shown &one : shown) if (one.theirs && !one.seen) stop(one);
}
// What an enemy had lit on itself before it was the other game that moves it, as the glow of Hercules: it would never go out.
static void put_out() {
    for (int i = 0; i < EFFECTS; ++i) {
        Effect &effect = effects()[i];
        auto *body = effect.state & 1 && effect.state & 0x20 && !own(effect) ? static_cast<uint8_t *>(game::real(effect.body)) : nullptr;
        if (!body) continue;
        auto *whose = *reinterpret_cast<Actor **>(body + 0xc0);
        if (whose < game::room_actors() || whose >= game::room_actors() + game::ROOM_ACTORS || !game::alive(whose) || !held(whose)) continue;
        if (*reinterpret_cast<uint32_t *>(reinterpret_cast<uint8_t *>(whose) + 0x68) == effect.file) game::call<void>(0x1dff80, &effect);
    }
}
static bool of_the_party(const float *place) {
    for (int slot = 0; slot < 3; ++slot)
        if (Actor *one = game::member(slot)) if (fabsf(one->x - place[0]) + fabsf(one->y - place[1]) + fabsf(one->z - place[2]) < 450) return true;
    return false;
}
// The enemies fall in both games, and there each one makes its own.
static struct { float x, y, z; double until; } falls[8];
static void falls_here(const Actor *actor, double now) {
    static int next;
    int which = -1;
    for (int i = 0; i < 8; ++i) if (falls[i].until > now && hypotf(falls[i].x - actor->x, falls[i].z - actor->z) < 150) which = i;
    if (which < 0) which = next++ % 8;
    falls[which] = {actor->x, actor->y, actor->z, now + 2.5};
}
static bool of_a_fall(const float *place, double now) {
    for (auto &one : falls) if (one.until > now && hypotf(one.x - place[0], one.z - place[2]) < 220 && fabsf(one.y - place[1]) < 400) return true;
    return false;
}
static void tell_looks(double now) {
    static Looks mine;
    mine.kind = LOOKS, ++mine.number, mine.time = now, mine.world = int16_t(game::world()), mine.room = int16_t(game::room()), mine.count = 0;
    for (int i = 0; i < EFFECTS && mine.count < MOST; ++i) {
        Effect &effect = effects()[i];
        if (!(effect.state & 3) || int32_t(effect.number - first) < 0 || own(effect)) continue;
        auto *file = static_cast<File *>(game::real(effect.file));
        auto *body = static_cast<uint8_t *>(game::real(effect.body));
        float *place = static_cast<float *>(game::real(effect.place)), *turn = static_cast<float *>(game::real(effect.turn)),
            *size = static_cast<float *>(game::real(effect.size)), *light = static_cast<float *>(game::real(effect.light));
        if (!file || !body || !place || !turn || !size || !light || file->count <= 0 || file->count > 400) continue;
        if (manor() && !of_the_party(place)) continue;
        int which = -1;
        for (int k = 0; k < file->count; ++k)
            if (uint8_t(file->part[k].index) == body[0xab] && game::real(file->part[k].data) == *reinterpret_cast<void **>(body + 0x98)) { which = file->part[k].number; break; }
        if (which < 0 || which > 255) continue;
        Look &look = mine.one[mine.count++];
        look.number = effect.number + 1, look.file = uint32_t(reinterpret_cast<uint8_t *>(file) - game::base()), look.sign = sign(file, which);
        look.order = *reinterpret_cast<int32_t *>(body + 0xb8), look.which = uint8_t(which);
        memcpy(look.place, place, 12);
        for (int k = 0; k < 3; ++k) {
            uint32_t much;
            memcpy(&much, size + k, 4), look.size[k] = uint16_t(much >> 16), look.turn[k] = int16_t(remainderf(turn[k], 6.2831853f) * 65535 / 6.2831853f);
        }
        for (int k = 0; k < 4; ++k) look.light[k] = uint8_t(light[k] <= 0 ? 0 : light[k] >= 3.98f ? 255 : light[k] * 64 + 0.5f);
    }
    static bool was;
    if (mine.count || was) wire::send(&mine, sizeof mine - (MOST - mine.count) * sizeof(Look));
    was = mine.count;
}

// ---- Prizes
struct Small { uint16_t used, _2; int32_t order; Small *next; void *work; uint16_t flags, _1a, what; uint8_t state, _1f; float left; int32_t _24; Actor *by; float way[4]; };
struct Spot { float x, y, z, wide, high, clear; uint8_t what, flags, _1a[6]; };
struct Object { int32_t state, _4; Actor *actor; int32_t what; float left; int32_t _18[6]; float size, _34; int32_t number; float _3c, _40; int32_t mode, _48[2]; };
static_assert(offsetof(Small, work) == 0x10 && offsetof(Small, what) == 0x1c && offsetof(Small, by) == 0x28 && sizeof(Small) == 0x40, "layout");
static_assert(offsetof(Spot, what) == 0x18 && sizeof(Spot) == 0x20, "layout");
static_assert(offsetof(Object, what) == 0x10 && offsetof(Object, number) == 0x38 && offsetof(Object, mode) == 0x44 && sizeof(Object) == 0x50, "layout");
enum { SMALLS = 64, OBJECTS = 8 };
static Small *smalls() { return &game::at<Small>(0x2d60fd0); }
static Spot *spots() { return &game::at<Spot>(0x2432140); }
static Object *objects() { return &game::at<Object>(0x2de8e20); }
static struct { uint32_t number; float left; bool taken; } small_known[SMALLS];
static struct { uint32_t number; int32_t theirs; } object_known[OBJECTS];
static struct Letter { bool taken; Prize prize; } letters[96];
static int waiting;

static void hide(Small &one, Spot &spot) { spot.flags &= ~1, one.state = 3, one.left = 0.01f; }
static uint32_t number_it() { static uint32_t last; return (++last << 1) | (wire::host ? 1 : 0); }
static void tell(bool object, uint32_t number, uint16_t what, uint16_t flags, const float *place, const float *way, float left) {
    Prize prize = {PRIZE, object, number, int16_t(game::world()), int16_t(game::room()), what, flags, {place[0], place[1], place[2]}, {}, left};
    if (way) memcpy(prize.way, way, sizeof prize.way);
    wire::send(&prize, sizeof prize, true);
}
static void tell_taken(uint32_t number) {
    Taken taken = {TAKEN, number, int16_t(game::world()), int16_t(game::room())};
    wire::send(&taken, sizeof taken, true);
}
static void drop(const Prize &prize) {
    float place[4] = {prize.place[0], prize.place[1], prize.place[2], 1};
    if (prize.object) {
        int32_t number = game::at<int32_t>(0x2de8e10);
        game::call<void>(0x2bff00, int(prize.what), place, int(prize.flags));
        for (int i = 0; i < OBJECTS; ++i)
            if (objects()[i].actor && objects()[i].number == number) object_known[i] = {prize.number, number};
        return;
    }
    auto *made = game::call<Small *>(0x28a900, &game::at<uint8_t>(0x2d60fb0), 0, game::base() + 0x2acad0, 1);
    if (!made) return;
    int which = int(made - smalls());
    made->flags = prize.flags & ~2, made->_1a = 0, made->what = prize.what, made->state = 0, made->_1f = 0;
    made->left = prize.left, made->_24 = 0, made->by = nullptr;
    memcpy(made->way, prize.way, sizeof made->way);
    Spot &spot = spots()[which];
    memcpy(&spot, place, 12), spot.wide = spot.high = spot.clear = 1, spot.what = uint8_t(prize.what), spot.flags = uint8_t((spot.flags & ~2) | 5);
    small_known[which] = {prize.number, prize.left, false};
}
static bool take(uint32_t number, Actor *the_friend) {
    for (int i = 0; i < SMALLS; ++i) {
        Small &one = smalls()[i];
        if (!one.used || small_known[i].number != number || small_known[i].taken) continue;
        small_known[i].taken = true;
        if (one.state == 2) return true;
        if (the_friend) one.by = the_friend, one.state = 2, one.left = 40; // it goes to whoever has it, as the game does
        else hide(one, spots()[i]);
        return true;
    }
    for (int i = 0; i < OBJECTS; ++i) {
        Object &one = objects()[i];
        if (!one.actor || object_known[i].number != number || one.number != object_known[i].theirs || one.state == 2) continue;
        game::call<void>(0x297e60, one.actor, 1.0f);
        *reinterpret_cast<uint32_t *>(reinterpret_cast<uint8_t *>(one.actor) + 0x144) = game::handle(nullptr);
        one.actor = nullptr, object_known[i] = {};
        return true;
    }
    return false;
}
// Those that were there when both came, or that a scene has left, are the same in both games: so is their number.
static uint32_t number_both(bool object, uint32_t what, int before) { return 0x40000000u | (object ? 0x1000000u : 0) | (what & 0xffff) << 8 | (before & 0xff); }
static void prizes(double now, bool start, bool together, Actor *the_friend) {
    if (start) {
        for (int i = 0; i < SMALLS; ++i) {
            int before = 0;
            for (int k = 0; k < i; ++k) before += small_known[k].number && smalls()[k].what == smalls()[i].what;
            Small &one = smalls()[i];
            small_known[i] = {};
            if (one.used && one.work == game::base() + 0x2acad0) small_known[i] = {number_both(false, one.what, before), one.left, one.state != 0};
        }
        for (int i = 0; i < OBJECTS; ++i) {
            int before = 0;
            for (int k = 0; k < i; ++k) before += object_known[k].number && objects()[k].what == objects()[i].what;
            Object &one = objects()[i];
            if (one.actor && object_known[i].number & 0x40000000u && object_known[i].theirs == one.number) continue; // from the scene
            object_known[i] = {};
            if (one.actor && one.state != 2) object_known[i] = {number_both(true, uint32_t(one.what), before), one.number};
        }
    }
    for (int i = 0; i < SMALLS; ++i) {
        Small &one = smalls()[i];
        auto &known = small_known[i];
        if (!one.used || one.work != game::base() + 0x2acad0) { known = {}; continue; }
        bool fresh = !known.number || (one.state == 0 && one.left > known.left + 30);
        known.left = one.left;
        if (fresh) {
            known = {number_it(), one.left, one.state != 0};
            if (!on || one.state != 0) continue;
            if (of_a_fall(&spots()[i].x, now)) { hide(one, spots()[i]), known.taken = true; continue; }
            tell(false, known.number, one.what, one.flags, &spots()[i].x, one.way, one.left);
            say("prize %x: %d", known.number, one.what);
        } else if (one.state == 2 && !known.taken) {
            known.taken = true;
            if (on) tell_taken(known.number);
        }
    }
    for (int i = 0; i < OBJECTS; ++i) {
        Object &one = objects()[i];
        auto &known = object_known[i];
        if (!one.actor) {
            if (together && known.number && !(known.number & 0x80000000u) && one.state == 2) tell_taken(known.number); // taken at once
            known = {};
            continue;
        }
        if (!known.number || known.theirs != one.number) {
            int before = 0;
            for (int k = 0; k < OBJECTS; ++k) before += k != i && object_known[k].number & 0x40000000u && objects()[k].what == one.what;
            known = {on ? number_it() : number_both(true, uint32_t(one.what), before), one.number}; // in a scene it comes in both
            if (!on || one.state == 2) continue;
            if (of_a_fall(&one.actor->x, now)) {
                game::call<void>(0x292390, one.actor);
                *reinterpret_cast<uint32_t *>(reinterpret_cast<uint8_t *>(one.actor) + 0x144) = game::handle(nullptr);
                one.actor = nullptr, known = {};
                continue;
            }
            tell(true, known.number, uint16_t(one.what), uint16_t(one.mode), &one.actor->x, nullptr, 0);
            say("object %x: %d", known.number, one.what);
        } else if (one.state == 2 && !(known.number & 0x80000000u)) {
            if (together) tell_taken(known.number);
            known.number |= 0x80000000u;
        }
    }
    int kept = 0;
    for (int i = 0; i < waiting; ++i) {
        const Prize &prize = letters[i].prize;
        if (prize.world != game::world() || prize.room != game::room()) continue;
        if (letters[i].taken ? !take(prize.number, the_friend) && !on : !on) letters[kept++] = letters[i]; // after the scene
        else if (!letters[i].taken) drop(prize);
    }
    waiting = kept;
}

// ---- Chests: who opens one opens it for both, and each one has what it holds. The other does it as soon as it is
// still, and if it is in another room, when it comes to that one.
static Chest chests[32];
static int chests_left;
static void open_chests(double now, bool together) {
    static struct { int number; bool open; } known[24];
    static int world = -9, room = -9;
    static double since;
    if (world != game::world() || room != game::room()) {
        world = game::world(), room = game::room(), since = now;
        for (auto &one : known) one = {-1, false};
    }
    Actor *mine = game::member(0);
    bool still = game::alive(mine) && !game::scene() && !game::menu() && !game::where(mine) && now - since > 1;
    for (int i = 0; i < game::ROOM_ACTORS; ++i) {
        Actor *actor = game::room_actors() + i;
        int number = game::chest(actor);
        if (number < 0) continue;
        auto *one = &known[0], *end = known + 24;
        while (one < end && one->number != number && one->number >= 0) ++one;
        if (one == end) continue;
        bool open = game::chest_open(number);
        Chest *asked = nullptr;
        for (int k = 0; k < chests_left; ++k)
            if (chests[k].number == number && chests[k].world == world && chests[k].room == room) asked = &chests[k];
        if (one->number == number && open && !one->open && together && !asked) {
            Chest word = {CHEST, int16_t(number), int16_t(world), int16_t(room)};
            wire::send(&word, sizeof word, true);
            say("chest %d is opened", number);
        }
        if (asked && !open && still && mine->motion <= 3) {
            say("chest %d is opened here too", number);
            game::open_chest(mine, actor);
            open = game::chest_open(number), still = false;
            since = now + 1; // one at a time
        }
        if (asked && open) *asked = chests[--chests_left];
        *one = {number, open};
    }
}

// ---- What is pushed: who pushes it has it, and it goes with that one in both games. The last one who did it is right.
static struct Heavy { Spot_of at; bool mine; } heavies[16];
static Pushed asked_place;
static void push(double now, bool together, Actor *the_friend) {
    static int world = -9, room = -9;
    static double told;
    bool room_is_new = false;
    if (world != game::world() || room != game::room()) world = game::world(), room = game::room(), memset(heavies, 0, sizeof heavies), room_is_new = true;
    Actor *mine = game::member(0);
    static bool clean;
    clean = clean || room_is_new;
    // What the other one says.
    if (asked_place.kind && asked_place.world == world && asked_place.room == room) {
        for (int i = 0; i < asked_place.count && i < 16; ++i) {
            const Spot_of &its = asked_place.one[i];
            Heavy *known = nullptr;
            for (Heavy &one : heavies) if (one.at.id == its.id || (!known && !one.at.id)) { known = &one; if (one.at.id) break; }
            if (known && (its.turn > known->at.turn || (its.turn == known->at.turn && !known->mine))) *known = {its, false};
        }
        asked_place.kind = 0;
    }
    if (!game::alive(mine)) return;
    bool pushing = !game::scene() && game::pushes(mine), moved = false;
    Actor *nearest = nullptr;
    float least = 300;
    static struct { uint32_t id; float x, y, z; } before[24];
    if (clean) memset(before, 0, sizeof before), clean = false;
    auto claim = [&](Actor *actor) {
        Heavy *known = nullptr;
        for (Heavy &one : heavies) if (one.at.id == actor->id || (!known && !one.at.id)) { known = &one; if (one.at.id) break; }
        if (!known) return;
        uint32_t turn = known->mine ? known->at.turn : known->at.turn + 1;
        *known = {{actor->id, turn, actor->x, actor->y, actor->z, actor->yaw}, true}, moved = true;
    };
    for (int i = 0; i < game::ROOM_ACTORS; ++i) {
        Actor *actor = game::room_actors() + i;
        if (!game::fragile(actor)) continue;
        if (!game::heavy(actor)) { // it rolls by itself: it is of whoever is closer
            auto *was = &before[0], *end = before + 24;
            while (was < end && was->id && was->id != actor->id) ++was;
            float to_friend = the_friend ? hypotf(actor->x - the_friend->x, actor->z - the_friend->z) : 1e9f;
            if (was < end && was->id && !game::scene() && fabsf(was->x - actor->x) + fabsf(was->y - actor->y) + fabsf(was->z - actor->z) > 0.5f &&
                hypotf(actor->x - mine->x, actor->z - mine->z) < to_friend) claim(actor);
        }
        for (Heavy &one : heavies) {
            if (one.at.id != actor->id || one.mine) continue;
            float off = fabsf(one.at.x - actor->x) + fabsf(one.at.y - actor->y) + fabsf(one.at.z - actor->z), part = off > 600 || off < 2 ? 1 : 0.35f;
            if (off > 0.1f)
                game::put(actor, actor->x + (one.at.x - actor->x) * part, actor->y + (one.at.y - actor->y) * part, actor->z + (one.at.z - actor->z) * part, one.at.yaw);
        }
        if (!game::heavy(actor)) {
            for (auto &was : before) if (!was.id || was.id == actor->id) { was = {actor->id, actor->x, actor->y, actor->z}; break; }
            continue;
        }
        float off = hypotf(actor->x - mine->x, actor->z - mine->z);
        if (pushing && off < least) least = off, nearest = actor;
    }
    if (nearest) claim(nearest);
    // Where it has stopped, or has fallen.
    for (Heavy &one : heavies)
        if (Actor *actor = one.mine ? game::find(one.at.id) : nullptr) one.at.x = actor->x, one.at.y = actor->y, one.at.z = actor->z, one.at.yaw = actor->yaw;
    if (!together || !(moved || now - told > 0.3)) return;
    Pushed word = {PUSHED, 0, int16_t(world), int16_t(room), {}};
    for (Heavy &one : heavies) if (one.at.id && one.mine) word.one[word.count++] = one.at;
    if (word.count) told = now, wire::send(&word, sizeof word);
}

// ---- What is broken: it breaks in both, and what it held is that of who broke it, the same for both.
static Broken to_break[24];
static double asked_at[24], struck_at[24];
static int breaking;
static Broken to_return[24];
static int returning;
static Broken back_[24]; // those that the other game has put back, for this frame
static int asked_back;
static void break_things(double now, bool together) {
    static struct { uint32_t id; float x, y, z; bool there; } known[48];
    static int world = -9, room = -9;
    static bool scene;
    static uint32_t gone[48]; // what has been broken since one is in this room
    static int broken;
    if (world != game::world() || room != game::room()) world = game::world(), room = game::room(), memset(known, 0, sizeof known), breaking = returning = broken = 0;
    Actor *mine = game::member(0);
    if (!game::alive(mine)) { broken = 0; return; }
    for (auto &one : known) one.there = false;
    for (int i = 0; i < game::ROOM_ACTORS; ++i) {
        Actor *actor = game::room_actors() + i;
        if (!game::fragile(actor)) continue;
        auto *place = &known[0], *end = known + 48;
        while (place < end && place->id != actor->id) ++place;
        if (place == end) {
            for (place = known; place < end && place->id; ) ++place;
            // Somebody puts it there again, like Hercules his barrels, and only in the game where that one thinks.
            int which = 0;
            while (which < broken && gone[which] != actor->id) ++which;
            if (which < broken) {
                gone[which] = gone[--broken];
                bool told = false;
                for (int k = 0; k < returning; ++k) told = told || to_return[k].id == actor->id;
                if (!told && together && !scene) {
                    Broken word = {BACK, int16_t(world), int16_t(room), actor->id, actor->x, actor->y, actor->z};
                    wire::send(&word, sizeof word, true), say("%x is there again", actor->id);
                }
            }
        }
        if (place < end) *place = {actor->id, actor->x, actor->y, actor->z, true};
    }
    // One that is not there any more, close to who plays here, and not because a scene took it away.
    for (auto &one : known) {
        if (!one.id || one.there) continue;
        bool asked = false;
        for (int i = 0; i < breaking; ++i) asked = asked || to_break[i].id == one.id;
        if (!asked && together && !scene && hypotf(one.x - mine->x, one.z - mine->z) < 2000) {
            Broken word = {BROKEN, int16_t(world), int16_t(room), one.id, one.x, one.y, one.z};
            wire::send(&word, sizeof word, true);
            say("%x is broken", one.id);
        }
        if (broken < 48) gone[broken++] = one.id;
        one.id = 0;
    }
    returning = 0;
    scene = game::scene();
    for (int i = 0; i < asked_back && !scene; ++i) {
        Broken &one = back_[i];
        if (one.world != world || one.room != room || game::find(one.id)) continue;
        if (Actor *made = game::bring_thing(one.id)) {
            made->x = one.x, made->y = one.y, made->z = one.z, to_return[returning++] = one;
            say("%x is here again too", one.id);
        }
    }
    asked_back = 0;
    for (int i = 0; i < breaking; ++i) {
        Actor *actor = game::find(to_break[i].id);
        if (!actor || !game::fragile(actor) || now - asked_at[i] > 8) {
            say("%x %s", to_break[i].id, actor ? "does not break here" : "is broken here too");
            --breaking, to_break[i] = to_break[breaking], asked_at[i] = asked_at[breaking], struck_at[i] = struck_at[breaking], --i;
            continue;
        }
        falls_here(actor, now);
        if (now - struck_at[i] < 0.3) continue;
        static const uint32_t attack[game::ATTACK / 4] = {0, 1, 5, 5, 0x30, 4, 4, 4, 0, 0, 0, 6, 0, 0, 0x10000, 0, 0x6e, 5, 4, 0, 0, 0x3f800000, 0, 0, 0, 0x3f800000, 0, 2};
        float way[4] = {-actor->ahead[0], 0, -actor->ahead[2], 1};
        struck_at[i] = now, game::strike(actor, mine, 99, 0x45, way, reinterpret_cast<const uint8_t *>(attack));
    }
}

static void forget() { breaking = returning = asked_back = 0; memset(past, 0, sizeof past), newest = 0, gap = 1e9, waiting = chests_left = 0; }
static void hear(const void *data, int size, double now) {
    uint8_t kind = *static_cast<const uint8_t *>(data);
    const int EMPTY = int(sizeof(Looks) - MOST * sizeof(Look));
    if (kind == LOOKS && size >= EMPTY && size <= int(sizeof(Looks))) {
        Looks got = {};
        memcpy(&got, data, size);
        if (got.count > MOST || size != int(EMPTY + got.count * sizeof(Look))) return;
        past[got.number % 32] = got;
        if (got.number > newest) newest = got.number;
        double late = now - got.time;
        if (late < gap) gap = late; else gap += (late - gap) * 0.001;
    } else if (kind == PUSHED && size == sizeof(Pushed)) {
        memcpy(&asked_place, data, size);
    } else if (kind == BROKEN && size == sizeof(Broken)) {
        Broken got;
        memcpy(&got, data, sizeof got);
        if (breaking < 24 && got.world == game::world() && got.room == game::room()) to_break[breaking] = got, asked_at[breaking] = now, struck_at[breaking++] = -9;
    } else if (kind == BACK && size == sizeof(Broken)) {
        if (asked_back < 24) memcpy(&back_[asked_back++], data, size);
    } else if (kind == CHEST && size == sizeof(Chest)) {
        if (chests_left < 32) memcpy(&chests[chests_left++], data, size);
    } else if (kind == PRIZE && size == sizeof(Prize) && waiting < 96) letters[waiting].taken = false, memcpy(&letters[waiting++].prize, data, size);
    else if (kind == TAKEN && size == sizeof(Taken) && waiting < 96) {
        Taken got;
        memcpy(&got, data, sizeof got);
        letters[waiting].taken = true;
        Prize &prize = letters[waiting++].prize;
        prize = {}, prize.number = got.number, prize.world = got.world, prize.room = got.room;
    }
}
// Each frame, before the characters think.
static void frame(double now, bool together, bool here, Actor *the_friend) {
    open_chests(now, together), push(now, together, the_friend), break_things(now, together);
    bool start = here && !on;
    if (start) first = next_effect();
    on = here;
    // A new room has thrown them away, but a scene in the same one has not: it may bring their file again, and what is left
    // of them would be drawn from what is not there any more.
    static int room;
    int now_in = game::world() << 8 | game::room();
    bool still = now_in == room && !game::at<int32_t>(0x22ec0ac) && game::alive(game::member(0));
    room = now_in;
    if (on) put_out(), show(now), tell_looks(now); else for (Shown &one : shown) if (still) stop(one); else one = Shown{};
    prizes(now, start, together, the_friend);
}
static void leave() { for (Shown &one : shown) stop(one); on = false; }
// The trail of a sword is drawn along the one of its owner, or of Sora if it has none. While a room is being left there is
// no Sora, and if some trail is still there the game closes: it happened to who went back to a fight by a door.
enum { TRAIL = 0x553d98 };
typedef void (*Trail)(void *, void *, void *, void *);
static Trail trail_;
static void trail(void *a, void *b, void *c, void *d) {
    auto *with = game::at<uint8_t *>(0x2e9d420);
    if (!game::member(0) && !(with && *reinterpret_cast<void **>(with + 0xc0))) return;
    trail_(a, b, c, d);
}
static void hook(bool yes) {
    void **place = &game::at<void *>(TRAIL);
    if (yes && !trail_) trail_ = reinterpret_cast<Trail>(*place), wire::put(place, reinterpret_cast<void *>(trail));
    else if (!yes && trail_) wire::put(place, reinterpret_cast<void *>(trail_));
}
}
