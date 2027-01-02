// The enemies are the same ones in both games. One of the two decides each enemy: the host, unless it is in the menu
// or does not have it. In the other game that enemy only shows what it is told, and the blows that it takes are sent.
#pragma once
#include "wire.h"
#include "game.h"
#include "things.h"
#include "rules.h"

namespace foes {
using game::Actor;
static const int MOST = 24;
static const double DELAY = 0.09, WARM = 0.5;

#pragma pack(push, 1)
struct One { uint32_t id; float x, y, z, yaw; uint16_t motion; uint8_t turn, mine, in_air; int32_t hp, max_hp; float age; uint32_t shut[3]; int16_t piece; };
struct News { uint8_t kind; uint32_t number; double time; int16_t world, room; uint8_t count, fallen, left; uint32_t dead[MOST], gone[MOST]; One one[MOST]; };
struct Blow { uint8_t kind; uint32_t number, id; double time; int16_t world, room; int32_t damage; uint32_t type; int16_t part; float way[4]; uint8_t attack[game::ATTACK]; };
#pragma pack(pop)
enum { NEWS = 5, BLOW, HURT, FELLED = 27 }; // a blow to an enemy, and one of an enemy to whom the message goes
inline const double LYING = 3; // somebody who has fallen and is still there after this long, stays
enum { BESIDE = 4 }; // in what is told of each one: it fights beside the party
enum { STOPPED = 6 }; // the type of a blow that only says that the attack has been stopped

// Those of this room.
struct Foe {
    Actor *actor; uint32_t id; void *brain; bool held; uint32_t motion; int turn;
    uint32_t own_motion; float own_time; uint8_t own_turn; bool falling; double seen, chosen, missed; bool at_friend, met, there; float part; double struck; Blow last; int tries; double fell; bool lying, as_sora;
};
static Blow felled[8]; // the blows with which the last ones have fallen in the other game
static int next_felled;
static Foe foe[MOST];
static News past[32];
static uint32_t newest;
static struct { uint32_t id; double time; } dead[MOST];
static int next_dead;
// Those that have gone without falling, as the copies that a shadow makes of itself, which come and go.
static struct { uint32_t id; double time; } gone[MOST];
static int next_gone;
inline const double VANISHED = 0.8; // who has not come again after this long is taken away in the other game too
static Blow blows[32];
static int waiting;
static double clock_, gap = 1e9;
static bool stopped, on;
static Actor *friend_here, *copies[2];
static void (*say)(const char *, ...);

static void forget() { memset(past, 0, sizeof past), newest = 0, gap = 1e9, waiting = 0; }
static void hear(const void *data, int size, double now) {
    const int EMPTY = int(sizeof(News) - MOST * sizeof(One));
    if (*static_cast<const uint8_t *>(data) == NEWS && size >= EMPTY && size <= int(sizeof(News))) {
        News got = {};
        memcpy(&got, data, size);
        if (got.count > MOST || got.fallen > MOST || got.left > MOST || size != int(EMPTY + got.count * sizeof(One))) return;
        past[got.number % 32] = got;
        if (got.number > newest) newest = got.number;
        double late = now - got.time;
        if (late < gap) gap = late; else gap += (late - gap) * 0.001;
    } else if (*static_cast<const uint8_t *>(data) == FELLED) {
        if (size != sizeof(Blow)) return;
        Blow got;
        memcpy(&got, data, size);
        for (Blow &one : felled) if (one.id == got.id) one.id = 0;
        got.time = now, felled[next_felled++ % 8] = got;
    } else if (size == sizeof(Blow) && waiting < 32) memcpy(&blows[waiting++], data, size);
}
static const News &last() { return past[newest % 32]; }
static const One *in(const News &news, uint32_t id) {
    for (int i = 0; i < news.count && i < MOST; ++i) if (news.one[i].id == id) return &news.one[i];
    return nullptr;
}
static bool held(const Actor *actor) {
    for (Foe &one : foe) if (one.actor == actor && one.id == actor->id) return one.held;
    return false;
}
static bool died_there(uint32_t id) {
    for (int i = 0; i < last().fallen && i < MOST; ++i) if (last().dead[i] == id) return true;
    return false;
}
static bool died_here(uint32_t id) {
    for (auto &one : dead) if (one.id == id && clock_ - one.time < 3) return true;
    return false;
}
// Some are beaten without losing all their life, as the armour of the cups. The game takes note of that when they go, and does
// not call them again: who only goes comes back with the next ones.
inline const uint32_t BEATEN = 1u << 31, COUNTS = 0x80000; // in the number of who goes, and in the state of who is beaten
static bool gone_there(uint32_t id) {
    for (int i = 0; i < last().left && i < MOST; ++i) if ((last().gone[i] & ~BEATEN) == id) return true;
    return false;
}
static bool beaten_there(uint32_t id) {
    for (int i = 0; i < last().left && i < MOST; ++i) if (last().gone[i] == (id | BEATEN)) return true;
    return false;
}
static bool gone_here(uint32_t id) {
    for (auto &one : gone) if ((one.id & ~BEATEN) == id && clock_ - one.time < 10) return true;
    return false;
}
static bool shown(uint32_t id, One &out) {
    double when = clock_ - gap - DELAY;
    const One *before = nullptr, *after = nullptr;
    double from = 0, to = 0;
    for (uint32_t back = 0; back < 24 && back < newest; ++back) {
        const News &news = past[(newest - back) % 32];
        const One *one = news.number == newest - back && news.world == last().world && news.room == last().room ? in(news, id) : nullptr;
        if (!one) continue;
        if (news.time > when) after = one, to = news.time;
        else { before = one, from = news.time; break; }
    }
    if (!before && !after) return false;
    const One &a = *(before ? before : after), &b = *(after ? after : before);
    out = a;
    float part = before && after ? float((when - from) / (to - from)) : 0;
    if (fabsf(a.x - b.x) + fabsf(a.y - b.y) + fabsf(a.z - b.z) > 600) return out = b, true;
    out.x += (b.x - a.x) * part, out.y += (b.y - a.y) * part, out.z += (b.z - a.z) * part;
    out.yaw += remainderf(b.yaw - a.yaw, 6.2831853f) * part;
    return true;
}
// The enemies that last more take less from each blow: their life stays as the game knows it, and with it what they do
// at each moment of a fight. A blow that waits for more than a frame counts once.
static void weigh(Actor *actor, float times, float *part, bool from_party) {
    static struct { game::Hit *hit; int damage; double time; } done[64];
    static int next;
    if (times == 1) return;
    for (uint32_t link = game::hits(actor); auto *hit = static_cast<game::Hit *>(game::real(link)); link = hit->next) {
        if (hit->damage <= 0) continue;
        if (!from_party) {
            void *who = game::real(hit->who);
            bool party = false;
            for (int slot = 0; slot < 3; ++slot) party = party || (who && who == game::member(slot));
            if (party || (who && (who == friend_here))) continue;
        }
        bool before = false;
        for (auto &one : done) if (one.hit == hit && one.damage == hit->damage && clock_ - one.time < 0.05) one.time = clock_, before = true;
        if (before) continue;
        float exact = hit->damage * times + (part ? *part : 0);
        int whole = int(exact);
        if (part) *part = exact - whole;
        else whole = std::max(1, int(exact + 0.5f));
        say("a blow of %d counts %d", hit->damage, whole);
        hit->damage = whole, done[next++ % 64] = {hit, whole, clock_};
    }
}
// Who fights beside Sora for a while without being of the party, as Riku inside Monstro. The host decides them, as the companions.
static bool ally(Actor *actor) {
    if ((actor->id >> 8) != 0x300 || (actor->state & 0x60) != 0x20) return false;
    game::Record *who = game::record(actor);
    game::Vitals *has = game::vitals(actor);
    return who && has && has->max_hp > 0 && !strncmp(who->name, "RIKU", 5);
}
static bool copy(const void *who) {
    if (who) for (const Foe &one : foe) if (one.actor == who && one.held && ally(one.actor)) return true;
    return who && (who == friend_here || who == copies[0] || who == copies[1]);
}

static Blow made(uint8_t kind, uint32_t id, const game::Hit &hit) {
    static uint32_t number;
    Blow blow = {kind, ++number, id, clock_, int16_t(game::world()), int16_t(game::room()), hit.damage, hit.type & ~0xf800u, int16_t(hit.part), {}, {}};
    if (void *attack = game::real(hit.attack)) memcpy(blow.attack, attack, sizeof blow.attack);
    memcpy(blow.way, hit.way, sizeof blow.way);
    return blow;
}
static void send(uint8_t kind, uint32_t id, const game::Hit &hit) {
    Blow blow = made(kind, id, hit);
    wire::send(&blow, sizeof blow, true);
    say("%s %x: %d, type %x", kind == BLOW ? "blow to" : "the friend is hurt by", id, hit.damage, hit.type);
}
// The friend takes them in their own game, where they may have dodged.
static void pass_on(Actor *the_friend) {
    while (game::Hit *hit = game::next_hit(the_friend)) {
        auto *who = static_cast<Actor *>(game::real(hit->who));
        Foe *from = nullptr;
        for (Foe &one : foe) if (one.actor && one.actor == who) from = &one;
        bool ours = copy(who) || things::manor(); // those of the party do not hurt each other
        for (int slot = 0; slot < 3; ++slot) ours = ours || (who && who == game::member(slot));
        if (!ours && !(from && from->held)) send(HURT, from ? from->id : 0, *hit);
        hit->flags = 0;
    }
}
static float away(const Actor *a, const Actor *b) { return hypotf(a->x - b->x, a->z - b->z) + fabsf(a->y - b->y); }
// What an enemy remembers, among it whom it goes for.
static void aim(Actor *actor, uint32_t from, uint32_t to) {
    auto *memory = static_cast<uint32_t *>(game::real(game::script(actor)));
    if (memory && from && to && from != to) for (int i = 4; i < game::SCRIPT / 4; ++i) if (memory[i] == from) memory[i] = to;
}
// Enemies look for the first of the party. While one thinks, that is the nearest of the two players.
static uint64_t think(Foe &one) {
    Actor *&first = game::at<Actor *>(0x2d37280), *mine = first;
    game::Vitals *has = friend_here ? game::vitals(friend_here) : nullptr;
    if (!on || stopped || !mine || !has || has->hp <= 0 || things::manor()) one.at_friend = false;
    else if (clock_ - one.chosen > 1.5) {
        float to_me = away(one.actor, mine), to_friend = away(one.actor, friend_here);
        one.chosen = clock_, one.at_friend = one.at_friend ? to_friend < to_me * 1.3f : to_friend * 1.3f < to_me;
    }
    if (mine && friend_here) aim(one.actor, game::handle(one.at_friend ? mine : friend_here), game::handle(one.at_friend ? friend_here : mine));
    bool swap = one.at_friend && !one.falling && !game::hits(one.actor);
    if (swap) first = friend_here;
    uint64_t result = reinterpret_cast<uint64_t (*)(Actor *)>(one.brain)(one.actor);
    if (swap && first == friend_here) first = mine;
    return result;
}

// The platform of Maleficent has a life of its own, which she keeps, and only Sora takes it away.
static int32_t *platform(Actor *actor) {
    game::Record *who = game::record(actor);
    auto *program = who && !strncmp(who->name, "LEFICENT", 8) ? static_cast<uint8_t *>(game::real(game::script(actor))) : nullptr;
    uint8_t *memory = program ? *reinterpret_cast<uint8_t **>(program + 0x30) : nullptr, *first = &game::at<uint8_t>(0x2db7be0);
    return memory >= first && memory < first + 0x20 * 0x800 ? reinterpret_cast<int32_t *>(memory + 0x8c) : nullptr;
}
static uint64_t brain(Actor *actor) {
    Foe *one = nullptr;
    for (Foe &any : foe) if (any.actor == actor && any.id == actor->id) one = &any;
    if (!one) return 0;
    if (ally(actor) && !one->held) return reinterpret_cast<uint64_t (*)(Actor *)>(one->brain)(actor);
    if (!one->held) {
        // What a copy does here is already counted by the game that it comes from.
        for (uint32_t *link = &game::hits(actor); auto *hit = static_cast<game::Hit *>(game::real(*link));) {
            if (on && !one->falling && copy(game::real(hit->who))) *link = hit->next, hit->flags = 0;
            else link = &hit->next;
        }
        for (int i = 0; i < waiting; ++i) {
            if (blows[i].kind != BLOW || blows[i].id != actor->id) continue;
            Blow blow = blows[i];
            blows[i--] = blows[--waiting];
            if (blow.world == game::world() && blow.room == game::room() && !one->falling)
{
                // Only Sora may give a boss its last blow, and for the game the friend is one more companion. But who has a
                // shield stops those of Sora: if that one was not the last, the next one is of the friend.
                game::Vitals *has = game::vitals(actor);
                bool last = has && has->hp <= blow.damage / rules::life() + 1;
                if (last) one->as_sora = !one->as_sora;
                Actor *who = (last && one->as_sora) || platform(actor) ? game::member(0) : friend_here;
                game::strike(actor, blow.type == STOPPED ? nullptr : who, blow.damage, blow.type, blow.way, blow.attack, blow.part);
            }
        }
        if (!one->falling) weigh(actor, 1 / rules::life(), &one->part, true);
        // Not every blow can be the last one of a boss: the one that is goes to the other game.
        if (!one->falling && on) for (uint32_t link = game::hits(actor); auto *hit = static_cast<game::Hit *>(game::real(link)); link = hit->next)
            if (hit->damage > 0) one->last = made(FELLED, actor->id, *hit);
        return think(*one);
    }
    while (game::Hit *hit = game::next_hit(actor)) {
        if (!copy(game::real(hit->who)) && !ally(actor)) send(BLOW, actor->id, *hit);
        hit->flags = 0;
    }
    One body;
    if (!shown(actor->id, body)) return 0;
    if (body.motion == game::SWINGING && !actor->held) body.motion = 0;
    if (one->motion != body.motion || one->turn != body.turn)
        game::play(actor, body.motion), one->motion = body.motion, one->turn = body.turn;
    game::put(actor, body.x, body.y, body.z, body.yaw);
    // In the air it follows the other one, and does not fall by itself.
    if (body.in_air) actor->flags |= game::FREE, actor->ahead[3] = 0; else actor->flags &= ~game::FREE;
    return 0;
}

// A piece of an enemy that has no life of its own, as the tail of that of the pots, or who fights beside it against his will, as
// the Genie, or who carries what has to be struck: it only moves as in the other game.
static bool limb(Actor *actor) {
    game::Record *who = game::record(actor);
    game::Vitals *has = game::vitals(actor);
    return who && has && has->max_hp <= 0 && (!strncmp(who->name, "MUKADE_T", 8) || (game::world() == 8 && (!strncmp(who->name, "GENIE", 6) || !strncmp(who->name, "IAGO", 5) || !strncmp(who->name, "MAZINLAMP", 9))));
}
static bool is_foe(Actor *actor) {
    if (game::alive(actor) && ally(actor)) return true;
    if (!game::alive(actor) || (actor->id >> 16) != 3 || (actor->state & 0x40) == 0) return false;
    game::Record *who = game::record(actor);
    game::Vitals *has = game::vitals(actor);
    if ((actor->state & 0x60) == 0x60) return who && has && limb(actor); // takes no side
    return who && has && (has->max_hp > 0 || limb(actor)) && !copy(actor); // also a friend of Sora who plays against him
}
// Whether someone has fallen and has not gone yet: what comes after a boss would take away what it still needs to fall.
static bool still_falling() {
    for (const Foe &one : foe) if (one.actor && one.falling) return true;
    return false;
}
// The manor of Oogie Boogie is the room itself: it does not walk, and what has to be struck has a life of its own. Each
// game has its own, and only the harm done is the same in both. The life of whoever it says to be means nothing.
static bool by_itself(uint32_t id) { return things::manor() && id == 0x30004; }
static bool (*nobody_comes)(); // whether nobody can be brought now
// Whether the other one fights a boss that is not in this game.
static bool boss_only_there() {
    if (!on || stopped) return false;
    for (int i = 0; i < last().count && i < MOST; ++i) {
        const One &other = last().one[i];
        if ((other.mine & 1) && !(other.mine & BESIDE) && other.hp > 0 && other.max_hp >= 100 && !game::find(other.id)) return true;
    }
    return false;
}
static bool any_standing() {
    for (int i = 0; i < game::ROOM_ACTORS; ++i) {
        Actor *actor = game::room_actors() + i;
        if (!game::alive(actor) || !is_foe(actor) || ally(actor)) continue;
        if (auto *has = game::vitals(actor)) if (has->hp > 0) return true;
    }
    return false;
}
// What the enemies do to those of the party who are decided here, just before it counts.
static uint64_t take_blows(Actor *actor) {
    weigh(actor, rules::harm(), nullptr, false);
    return reinterpret_cast<uint64_t (*)(Actor *)>(game::base() + 0x2a3300)(actor);
}
static void watch_party(bool yes) {
    void *own = game::base() + 0x2a3300, *ours = reinterpret_cast<void *>(&take_blows);
    for (int slot = 0; slot < 3; ++slot)
        if (Actor *one = game::member(slot); game::alive(one))
            if (game::Job *job = game::job_of(one)) if (job->brain == (yes ? own : ours)) job->brain = yes ? ours : own;
}
// Nobody may look for someone who is not there any more.
static void friend_leaves(Actor *who) {
    if (game::Actor *mine = game::member(0))
        for (Foe &one : foe) if (one.actor && game::alive(one.actor)) aim(one.actor, game::handle(who), game::handle(mine)), one.at_friend = false;
    friend_here = nullptr;
}
static void let_go(Foe &one) {
    if (one.held) game::clear_hits(one.actor), one.actor->flags &= ~game::FREE;
    one.held = false, one.motion = ~0u;
}

static const uint8_t *sword() {
    // As that of a combo of Sora: bosses only fall with those.
    static const uint32_t attack[game::ATTACK / 4] = {0, 1, 5, 5, 0x30, 4, 4, 4, 0, 0, 0, 6, 0, 0, 0x10000, 0, 0x6e, 5, 4, 0, 0, 0x3f800000, 0, 0, 0, 0x3f800000, 0, 2};
    return reinterpret_cast<const uint8_t *>(attack);
}
// The blow with which one that has fallen in the other game falls in this one. It takes no blows at some moments, as
// the shadows when they are on the ground: so it is given again until it has fallen.
static void last_blow(Foe &one) {
    float way[4] = {-one.actor->ahead[0], 0, -one.actor->ahead[2], 1};
    int turn = one.tries++ % 4;
    // Who has a shield stops those of Sora that come from the front, and none of the friend.
    Actor *who = turn > 1 && friend_here ? friend_here : game::member(0);
    one.struck = clock_;
    if (turn % 2 == 0) for (const Blow &with : felled) if (with.id == one.id && clock_ - with.time < 60) {
        game::strike(one.actor, who, 99, with.type, with.way, with.attack, with.part);
        return;
    }
    game::strike(one.actor, who, 99, 0x45, way, sword());
}
// An attack of the game may take from its memory what nobody has put there, once a frame. It lasts so little that it
// does no harm, but that of an enemy that is decided in the other game may last for seconds, until the game fails.
// So each one has always something to take, that it does not use: a zero, and its size.
static void mend_programs() {
    for (int i = 0; i < game::PROGRAMS; ++i) {
        uint8_t *one = &game::at<uint8_t>(0x2dc7be0 + i * uintptr_t(0x758)), *bottom = one + 0x440, *&top = *reinterpret_cast<uint8_t **>(one + 0x28);
        if (!(*one & 1) || top >= bottom + 8 || top < one) continue;
        for (int k = 0; k < 2; ++k) reinterpret_cast<uint32_t *>(bottom)[k * 2] = 0, reinterpret_cast<uint32_t *>(bottom)[k * 2 + 1] = 4;
        top = bottom + 16;
    }
}
// The ice that the titan throws goes back to him when somebody stops it, and little else hurts him. It is of his game, and
// by the time that this one stops it there is nothing left there to go back: what goes is the blow that it would give.
enum { SHOT = 0x400, SENT_BACK = 0x404 };
static bool sent_back(Blow &blow) {
    static const uint32_t ICE[game::ATTACK / 4] = {0, 0, 4, 4, ~0u, 0x14, 0, 0, 0x14, 0x14, 0, 0, 0, 0, 5, 1, 0x6e, 7, 0x14, 0x14, 0x14, 0, 0, 0x42c80000, 0, 0x3f800000, 0, 0x4dbe};
    Actor *whose = game::find(blow.id);
    game::Record *who = whose ? game::record(whose) : nullptr;
    uint32_t force;
    memcpy(&force, blow.attack + 0x3c, sizeof force);
    if (!who || strncmp(who->name, "ICE_T", 5) || force) return false; // nobody stops the waves of the ground
    blow.type = SENT_BACK, blow.damage = 10;
    memcpy(blow.attack, ICE, sizeof ICE);
    return true;
}
// Each frame, before the characters think.
static void frame(double now, bool together, bool friend_stopped, Actor *who, Actor *donald, Actor *goofy) {
    static News mine;
    bool back = now - clock_ > 0.3; // this game comes from the menu, where the other one went on
    mend_programs();
    game::note_swings(game::member(0), now);
    clock_ = now, friend_here = who, copies[0] = donald, copies[1] = goofy;
    on = together && !game::scene() && newest && last().world == game::world() && last().room == game::room();
    stopped = friend_stopped;
    if (!on) waiting = 0;
    for (int i = 0; i < waiting; ++i) {
        // When the attack is seen here, which is a little later, and when it can be dodged or stopped.
        if (blows[i].kind != HURT || blows[i].time > now - gap - DELAY) continue;
        Blow blow = blows[i];
        blows[i--] = blows[--waiting];
        Actor *mine = game::member(0);
        if (blow.world != game::world() || blow.room != game::room() || !game::alive(mine)) continue;
        if (!game::may_be_hit(mine)) say("dodged: %x", blow.id);
        else if (game::stops(mine, blow.attack, blow.way, now, blow.type & SHOT)) {
            bool shot = blow.type & SHOT;
            say("stopped: %x", blow.id);
            blow.kind = BLOW, blow.type = STOPPED, blow.damage = -20, blow.time = now;
            for (int k = 0; k < 3; ++k) blow.way[k] = -blow.way[k];
            if (shot && sent_back(blow)) say("sent back: %x", blow.id);
            if (blow.id) wire::send(&blow, sizeof blow, true);
        } else
            game::strike(mine, blow.id ? game::find(blow.id) : nullptr, blow.damage, blow.type, blow.way, blow.attack);
    }

    watch_party(true);

    // Who is here. With the room go all of them: that is not to leave.
    static int in_room;
    int room = game::world() << 8 | game::room();
    bool same_room = room == in_room && on && !(nobody_comes && nobody_comes()) && game::alive(game::member(0));
    bool another = room != in_room;
    in_room = room;
    if (!same_room) for (auto &one : gone) if (another || !(one.id & BEATEN)) one.id = 0;
    for (Foe &one : foe) {
        if (!one.actor) continue;
        game::Job *job = game::alive(one.actor) && one.actor->id == one.id ? game::job_of(one.actor) : nullptr;
        if (!job) {
            if (same_room && !one.held && !one.falling && !died_here(one.id)) {
                bool beaten = one.actor->id == one.id && one.actor->state & COUNTS;
                gone[next_gone++ % MOST] = {one.id | (beaten ? BEATEN : 0), now}, say(beaten ? "enemy %x is beaten" : "enemy %x leaves", one.id);
            }
            one = Foe{};
            continue;
        }
        if (job->brain != reinterpret_cast<void *>(&brain)) one.brain = job->brain, job->brain = reinterpret_cast<void *>(&brain);
    }
    for (int i = 0; i < game::ROOM_ACTORS; ++i) {
        Actor *actor = game::room_actors() + i;
        if (!is_foe(actor)) continue;
        Foe *free = nullptr;
        bool known = false;
        for (Foe &one : foe) { known = known || one.actor == actor; if (!one.actor && !free) free = &one; }
        game::Job *job = known || !free ? nullptr : game::job_of(actor);
        if (!job || job->brain == reinterpret_cast<void *>(&brain)) continue;
        *free = Foe{actor, actor->id, job->brain, false, ~0u, -1};
        free->seen = now, job->brain = reinterpret_cast<void *>(&brain);
        for (auto &left : gone) if ((left.id & ~BEATEN) == actor->id) left.id = 0;
        say("enemy %x comes", actor->id);
    }

    for (Foe &one : foe) {
        if (!one.actor) continue;
        game::Vitals *has = game::vitals(one.actor);
        if (!has) continue;
        if (by_itself(one.id)) {
            if (one.held) let_go(one);
            has->hp = has->max_hp, one.falling = false;
            continue;
        }
        if (bool beside = ally(one.actor); beside || limb(one.actor)) {
            const One *there = on ? in(last(), one.id) : nullptr;
            bool hold = there && (there->mine & 1) && (there->mine & 2) && !stopped && !wire::host && now - one.seen > WARM;
            one.met = there;
            if (hold && !one.held) one.held = true, one.motion = ~0u, one.turn = -1;
            if (!hold && one.held) let_go(one);
            if (beside && one.held) has->hp = there->hp, has->max_hp = there->max_hp;
            continue;
        }
        if (has->hp <= 0 && !one.held && !one.falling) {
            one.falling = true, one.fell = now, dead[next_dead++ % MOST] = {one.id, now};
            if (on && one.last.id == one.id) wire::send(&one.last, sizeof one.last, true);
            say("enemy %x falls, type %x", one.id, one.last.type);
        }
        // Some bosses stay on the ground without any life until the fight is over, and may not fall by themselves in the
        // other game: there they do what they do here.
        const One *there = on ? in(last(), one.id) : nullptr;
        if (one.falling && !one.there && has->hp > 0) one.falling = false;
        if (one.falling && one.there && has->hp > 0 && now - one.fell > LYING && there && there->hp <= 0) {
            one.falling = one.there = false, one.lying = true;
            say("enemy %x lies there", one.id);
        }
        // Others get up again after a while, as the eels of Ursula.
        if (one.falling && one.there && has->hp <= 0 && now - one.fell > LYING && there && (there->mine & 1) && there->hp > 0) {
            one.falling = one.there = false, one.lying = true;
            say("enemy %x gets up again", one.id);
        }
        if (one.falling) {
            if (one.there) things::falls_here(one.actor, now);
            // Some take no blow at all any more, as a pot that was part of a bigger enemy: it goes without falling.
            if (one.there && has->hp > 0 && !there && has->max_hp < 100 && now - one.fell > 4) {
                say("enemy %x takes no blows, and goes", one.id);
                if (game::Job *job = game::job_of(one.actor)) if (job->brain == reinterpret_cast<void *>(&brain)) job->brain = one.brain;
                game::remove(one.actor), one = Foe{};
                continue;
            }
            // In a cup it cannot be there when the next ones come: it goes as beaten.
            if (one.there && on && !stopped && !there && game::world() == 11 && now - one.fell > (has->hp > 0 ? 2 : 3.5)) {
                say("enemy %x does not fall, and goes as beaten: %d", one.id, has->hp);
                one.actor->state |= COUNTS;
                if (game::Job *job = game::job_of(one.actor)) if (job->brain == reinterpret_cast<void *>(&brain)) job->brain = one.brain;
                game::remove(one.actor), one = Foe{};
                continue;
            }
            if (one.there && has->hp > 0 && now - one.struck > 0.3) one.actor->flags &= ~0x48u, last_blow(one);
            // Who lies on the ground until the fight is over lies in the same place in both games.
            if (!wire::host && has->hp <= 0 && there && there->hp <= 0 && now - one.fell > LYING) {
                float x = there->x - one.actor->x, z = there->z - one.actor->z;
                if (x * x + z * z > 40 * 40) game::put(one.actor, there->x, there->y, there->z, there->yaw);
            }
            continue;
        }
        if (on && died_there(one.id) && !there && now - one.seen > 0.5) {
            // It falls here as well, by itself, so that each one has the reward.
            let_go(one), one.falling = one.there = true, one.fell = now, has->hp = 3;
            dead[next_dead++ % MOST] = {one.id, now};
            last_blow(one);
            say("enemy %x falls there", one.id);
            continue;
        }
        // It has gone there without falling: it waits, in case it comes again at once, and goes as well.
        bool beaten = on && !there && beaten_there(one.id) && (one.held || now - one.seen > 5);
        // The piece of an armour goes with its body, which without it could not fall: the body takes it away.
        if (beaten && still_falling()) { let_go(one); continue; }
        if (beaten || (one.held && on && !there && !stopped && gone_there(one.id))) {
            if (!one.missed) one.missed = now;
            if (!beaten && now - one.missed < VANISHED) continue;
            say(beaten ? "enemy %x is beaten there" : "enemy %x leaves there", one.id);
            if (beaten) one.actor->state |= COUNTS;
            if (game::Job *job = game::job_of(one.actor)) if (job->brain == reinterpret_cast<void *>(&brain)) job->brain = one.brain;
            game::remove(one.actor), one = Foe{};
            continue;
        }
        one.missed = 0;
        // It thinks for itself a moment first: one that never has does not know how to fall.
        // And how it is there counts once the host has seen how it is here: who comes later has it with all its life.
        bool hold = there && (there->mine & 1) && (there->mine & 2) && !stopped && !wire::host && now - one.seen > WARM;
        // Some take a while to be seen, as the copies of a shadow, and they do that by themselves.
        if (hold && !one.held && !(one.actor->flags & 1) && now - one.seen < 3) hold = false;
        // Who has been with it for longer knows how it is.
        bool older = there && there->age > now - one.seen + 0.5, newer = older && !one.met;
        one.met = there;
        if ((back || older) && wire::host && there && (there->mine & 1) && there->hp > 0) {
            has->hp = there->hp, has->max_hp = there->max_hp; // until the other one leaves it to this game
            if (back || newer) game::put(one.actor, there->x, there->y, there->z, there->yaw);
        }
        if (hold && !one.held) one.held = true, one.motion = ~0u, one.turn = -1;
        if (!hold && one.held) let_go(one);
        if (one.held) has->hp = there->hp > 0 ? there->hp : one.lying ? 0 : 1, has->max_hp = there->max_hp;
        // Which parts of its body can be touched, struck or aimed at: its own mind opens and shuts them.
        if (one.held) {
            memcpy(one.actor->shut, there->shut, sizeof one.actor->shut);
            if (int32_t *its = platform(one.actor)) *its = there->piece;
        }
    }

    // Those that only the other one has met.
    if (on && !stopped && !(nobody_comes && nobody_comes())) for (int i = 0; i < last().count && i < MOST; ++i) {
        const One &other = last().one[i];
        bool here = !(other.mine & 1) || (other.mine & BESIDE) || other.hp <= 0 || died_here(other.id) || gone_here(other.id);
        for (Foe &one : foe) here = here || one.id == other.id;
        if (here || game::find(other.id)) continue;
        Actor *made = game::bring(other.id);
        if (!made) continue; // its model is still loading
        say("enemy %x is brought: %p", other.id, made);
        game::put(made, other.x, other.y, other.z, other.yaw);
        break;
    }

    mine.kind = NEWS, ++mine.number, mine.time = now, mine.world = int16_t(game::world()), mine.room = int16_t(game::room());
    mine.count = mine.fallen = mine.left = 0;
    for (auto &one : dead) {
        if (!one.id || now - one.time > 2) continue;
        mine.dead[mine.fallen++] = one.id;
        if (stopped) one.time = now; // until the other one is back
    }
    for (auto &one : gone) if (one.id && now - one.time < 10) mine.gone[mine.left++] = one.id;
    for (Foe &one : foe) {
        game::Vitals *has = one.actor && (!one.falling || now - one.fell > LYING) ? game::vitals(one.actor) : nullptr;
        if (!has || (one.falling && one.there && has->hp > 0)) continue;
        Actor &a = *one.actor;
        if (a.motion != one.own_motion || a.motion_time + 1 < one.own_time) ++one.own_turn;
        one.own_motion = a.motion, one.own_time = a.motion_time;
        const int32_t *piece = platform(one.actor);
        mine.one[mine.count++] = {one.id, a.x, a.y, a.z, a.yaw, uint16_t(a.motion), one.own_turn, uint8_t(int(!one.held) | one.met << 1 | (ally(one.actor) ? BESIDE : 0)), uint8_t(game::where(&a) != 0), has->hp, has->max_hp, float(now - one.seen), {a.shut[0], a.shut[1], a.shut[2]}, int16_t(piece ? *piece : 0)};
    }
    if (together) wire::send(&mine, sizeof mine - (MOST - mine.count) * sizeof(One));
}
static void leave() {
    for (Foe &one : foe) {
        if (!one.actor || !game::alive(one.actor) || one.actor->id != one.id) continue;
        let_go(one);
        if (game::Job *job = game::job_of(one.actor)) if (job->brain == reinterpret_cast<void *>(&brain)) job->brain = one.brain;
        one = Foe{};
    }
}
}
