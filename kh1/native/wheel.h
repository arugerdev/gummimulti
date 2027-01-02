// The roulette of Oogie Boogie. He looks himself for whoever is next to a button, and lifts the floor and the bars: in
// the game where he only shows what he is told nobody would do it, and he only knows about his own Sora.
#pragma once
#include "foes.h"

namespace wheel {
using game::Actor;
enum { STATE = 28, ORBS, MANOR = 0x30004, LIVES = 0x2db7c50, PLACES = 8, NONE = 1, FIRST_PART = 1, BOSS = 0x30006, WORLD = 10, ROOM = 7, FIRST = 0x50001, PIECES = 9, AWAY = 0x529200 };
#pragma pack(push, 1)
struct Piece { float x, y, z, yaw; uint16_t flags; };
struct State { uint8_t kind; uint32_t number; Piece one[PIECES]; };
#pragma pack(pop)
static State theirs;
static double heard;
static Actor *friend_here;
static void (*away_)(uint32_t *);

// The manor has seven spheres. Each game counts the harm that its own party does, and takes away that of the other one.
#pragma pack(push, 1)
struct Orbs { uint8_t kind, up; uint32_t fight; int16_t harm[PLACES]; };
#pragma pack(pop)
static Orbs our_orbs, their_orbs;
static void orbs(double now, bool together) {
    static double told, struck[PLACES];
    static int owed[PLACES];
    static int32_t before[PLACES], full;
    static bool begun;
    Actor *manor = things::manor() ? game::find(MANOR) : nullptr;
    int32_t *lives = &game::at<int32_t>(LIVES);
    if (!manor) { begun = false; return; }
    auto sane = [&] { for (int i = 0; i < PLACES; ++i) if (i != NONE && (lives[i] != lives[0] || lives[i] <= 0)) return false; return true; };
    if (!begun) {
        if (!sane()) return; // the fight has not begun
        begun = true, our_orbs = Orbs{ORBS, 1, uint32_t(now * 1000) | 1, {}}, their_orbs = Orbs{}, full = lives[0];
        for (int i = 0; i < PLACES; ++i) before[i] = lives[i], struck[i] = 0, owed[i] = 0;
    }
    for (int i = 0; i < PLACES; ++i) {
        if (i == NONE) continue;
        if (lives[i] < before[i]) our_orbs.harm[i] = int16_t(std::min<int>(full, our_orbs.harm[i] + before[i] - lives[i]));
        int left = std::max(0, full - our_orbs.harm[i] - (together && their_orbs.fight ? their_orbs.harm[i] : 0));
        if (lives[i] > left) {
            foes::say("sphere %d: %d", i, left);
            lives[i] = left;
            if (!left) owed[i] = 5;
        }
        before[i] = lives[i];
        // It only bursts when it is struck.
        if (lives[i] < 0) owed[i] = 0;
        if (owed[i] && !game::scene() && now - struck[i] > 0.6) {
            float way[4] = {0, 0, 1, 1};
            struck[i] = now, --owed[i];
            if (Actor *mine = game::member(0)) game::strike(manor, mine, 1, 0x43, way, foes::sword(), FIRST_PART + i);
        }
    }
    game::Vitals *has = game::member(0) ? game::vitals(game::member(0)) : nullptr;
    our_orbs.up = has && has->hp > 0;
    if (together && now - told > 0.1) told = now, wire::send(&our_orbs, sizeof our_orbs);
}
static bool here() { return game::world() == WORLD && game::room() == ROOM; }
static void hear(const void *data, int size, double now) {
    if (*static_cast<const uint8_t *>(data) == ORBS) {
        if (size != sizeof(Orbs)) return;
        Orbs got;
        memcpy(&got, data, size);
        if (!got.up) return; // what they did still counts for who is standing, but if both fall it begins again
        // Who comes back to the fight begins to count again: what they had done is kept here.
        if (their_orbs.fight && their_orbs.fight != got.fight && things::manor())
            for (int i = 0; i < PLACES; ++i) our_orbs.harm[i] = int16_t(std::min<int>(9999, our_orbs.harm[i] + their_orbs.harm[i]));
        their_orbs = got;
        return;
    }
    if (size != sizeof(State)) return;
    State got;
    memcpy(&got, data, size);
    if (got.number > theirs.number || now - heard > 2) theirs = got, heard = now;
}
// From one place to another. If it is from a button to one of the two Soras, to the one who is closer.
static void away(uint32_t *of) {
    Actor *mine = game::member(0);
    if (here() && mine && friend_here && game::alive(friend_here) && game::alive(mine)) {
        auto *button = static_cast<float *>(game::real(of[0]));
        void *who = game::real(of[1]);
        float middle = button ? hypotf(button[0], button[2]) : 0;
        if (middle > 240 && middle < 320 && fabsf(button[1]) < 80 && (who == &mine->x || who == &friend_here->x)) {
            auto far_ = [&](Actor *one) { return hypotf(one->x - button[0], one->z - button[2]) + fabsf(one->y - button[1]); };
            of[1] = game::handle(&(far_(friend_here) < far_(mine) ? friend_here : mine)->x);
        }
    }
    away_(of);
}
static void hook(bool yes) {
    void **place = &game::at<void *>(AWAY);
    if (yes && !away_) away_ = reinterpret_cast<void (*)(uint32_t *)>(*place), wire::put(place, reinterpret_cast<void *>(away));
    else if (!yes && away_) wire::put(place, reinterpret_cast<void *>(away_)), away_ = nullptr;
}
static void frame(double now, bool together, Actor *the_friend) {
    static double told;
    static uint32_t number;
    friend_here = the_friend;
    orbs(now, together);
    if (!here()) return;
    bool shown = false, any = false;
    for (foes::Foe &one : foes::foe) if (one.actor && one.id == BOSS) any = true, shown = one.held;
    if (!any || !together) return;
    if (shown) {
        if (now - heard > 1) return;
        for (int i = 0; i < PIECES; ++i) {
            Actor *piece = game::find(FIRST + i);
            if (!piece) continue;
            const Piece &its = theirs.one[i];
            piece->flags = (piece->flags & ~3u) | (its.flags & 3);
            float off = fabsf(its.x - piece->x) + fabsf(its.y - piece->y) + fabsf(its.z - piece->z) + 60 * fabsf(remainderf(its.yaw - piece->yaw, 6.2831853f));
            if (off < 0.05f) continue;
            float part = off > 700 || off < 1 ? 1 : 0.35f;
            alignas(16) float to[4] = {piece->x + (its.x - piece->x) * part, piece->y + (its.y - piece->y) * part, piece->z + (its.z - piece->z) * part, its.yaw};
            game::call<void>(0x292bc0, piece, to);
        }
        return;
    }
    static State before;
    State word = {STATE, 0, {}};
    for (int i = 0; i < PIECES; ++i)
        if (Actor *piece = game::find(FIRST + i)) word.one[i] = {piece->x, piece->y, piece->z, piece->yaw, uint16_t(piece->flags)};
    if (!memcmp(word.one, before.one, sizeof word.one) && now - told < 0.2) return;
    before = word, word.number = ++number, told = now;
    wire::send(&word, sizeof word);
}
}
