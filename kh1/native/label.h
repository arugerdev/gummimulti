// The name and the life over the friend, made with the bar that the game has for the enemies and with its letters.
// It fades with the distance, and what has just been lost stays in red for a moment.
#pragma once
#include "game.h"
#include <algorithm>
#include <cmath>

namespace label {
using game::at; using game::call;
static const float HEAD = 168;               // from the feet up to over the hair
static const float NEAR_ = 900, FAR_ = 2200;  // all of it is seen up to here, and nothing from there on
static const float BIG = 1, SMALL = 0.7f, FADE = 4, LOW = 0.25f;
static const float WIDE = 58, HIGH = 9;       // of the bar, in points of the screen of the game, which has 512 x 416

struct Piece { int32_t x, y, wide, high, from[4], colour[4][4]; uint8_t rest[0x60]; };
static_assert(sizeof(Piece) == 0xc0, "layout");
struct Quad { uint8_t _0[0x60]; struct { int32_t red, green, blue, alpha; } colour[4]; struct { int32_t x, y, _8[2]; } corner[4]; };
static_assert(offsetof(Quad, corner) == 0xa0 && sizeof(Quad) == 0xe0, "layout");

static struct {
    bool wanted; const game::Actor *who; char name[16];
    float life, lost, alpha; double before;
} now_shown;

// Each frame, from the mod: whom it is about. The drawing comes later in the same frame.
static void frame(const game::Actor *who, const char *name, int hp, int max_hp, bool wanted) {
    now_shown.wanted = wanted && who && max_hp > 0;
    if (now_shown.who != who) now_shown.who = who, now_shown.alpha = 0, now_shown.lost = 0;
    if (!who) return;
    snprintf(now_shown.name, sizeof now_shown.name, "%s", name);
    now_shown.life = std::clamp(float(hp) / float(std::max(1, max_hp)), 0.f, 1.f);
}

static bool spot(const game::Actor *who, float &x, float &y) {
    alignas(16) float place[4] = {who->x, who->y - HEAD, who->z, 1};
    if (call<int>(0x27ec60, place)) return false; // behind the camera, or out of the picture
    int32_t made[4];
    call<void>(0x277510, made, game::base() + 0x299bb30, place, 1);
    x = float(made[0] - 0x7000) / 16, y = float(made[1] - 0x7400) / 16;
    return x > -400 && x < 1000 && y > -200 && y < 700;
}

static uint8_t *paint; // where the next thing is written
static void piece(const Piece &from, uint32_t style, float x, float y, float wide, float high, float alpha, const int *colour = nullptr) {
    alignas(16) Piece one = from;
    alignas(16) Quad quad;
    one.x = one.y = 0, one.wide = one.high = 16;
    if (colour) for (int i = 0; i < 4; ++i) for (int k = 0; k < 3; ++k) one.colour[i][k] = from.colour[i][1] > 0x40 ? colour[k] : colour[k] / 5;
    call<void>(0x27d470, &one, &quad, game::base() + style);
    // Two corners at the left and two at the right, of a square of 16 in the place where the game counts from.
    float zero_x = float(quad.corner[0].x), zero_y = float(quad.corner[0].y);
    float one_x = float(quad.corner[2].x - quad.corner[0].x) / 16, one_y = float(quad.corner[1].y - quad.corner[0].y) / 16;
    for (int i = 0; i < 4; ++i) {
        quad.colour[i].alpha = int32_t(quad.colour[i].alpha * alpha);
        quad.corner[i].x = int32_t(zero_x + x * 16 + (i & 2 ? wide * one_x : 0));
        quad.corner[i].y = int32_t(zero_y + y * 16 + (i & 1 ? high * one_y : 0));
    }
    paint = call<uint8_t *>(0x2764b0, &quad, 1, paint);
}
static void write(const uint8_t *text, float x, float y, int size, uint32_t colour) {
    uint8_t *start = paint;
    float place[4] = {x, y};
    paint = call<uint8_t *>(0x2d2050, start, 1, 0, colour, place, text, size);
    call<void>(0x304d30, start);
}

// The bar with its top at y, and the name over it, both around x.
static void picture(float x, float y, float size, float alpha, double now) {
    const auto &bars = at<Piece[13]>(0x284fe80);
    alignas(16) static uint8_t state[0x200];
    call<void>(0x2775d0, state);
    *reinterpret_cast<uint64_t *>(state + 0xe0) = 5, *reinterpret_cast<uint64_t *>(state + 0x60) = 0x30003;
    call<void>(0x27d190, state);
    paint = game::base() + 0x2ee8f60;

    static const uint32_t PLAIN = 0x27f1430;
    static const int RED[3] = {0x80, 0x18, 0x10}, ORANGE[3] = {0x80, 0x58, 0x08};
    float wide = WIDE * size, high = HIGH * size, edge = 2 * size, left = x - wide / 2, top = y - high;
    bool low = now_shown.life <= LOW;
    float beat = low ? 0.8f + 0.2f * cosf(float(fmod(now, 60) * 6)) : 1;
    piece(bars[7], PLAIN, left - edge, top, edge, high, alpha);
    piece(bars[6], PLAIN, left, top, wide, high, alpha);
    piece(bars[5], PLAIN, left + wide, top, edge, high, alpha);
    auto fill = [&](float to, const int *colour, float strength) {
        if (to > 0) piece(bars[8], PLAIN, left, top + 2 * size, std::max(1.5f, wide * to), high - 4 * size, strength, colour);
    };
    if (now_shown.lost > now_shown.life + 0.005f) fill(now_shown.lost, RED, alpha);
    fill(now_shown.life, low ? ORANGE : nullptr, alpha * beat);

    // The game says where a text has ended, and with that it is put in the middle in the next frame.
    static uint8_t letters[24];
    static float long_;
    static char measured[16];
    static int measured_size;
    int tall = int(18 * size + 0.5f);
    game::write_name(letters, sizeof letters, now_shown.name);
    if (strcmp(measured, now_shown.name) || measured_size != tall) {
        write(letters, -3000, 0, tall, 0);
        long_ = float(at<int32_t>(0x2e1ac58)) + 3000, measured_size = tall, snprintf(measured, sizeof measured, "%s", now_shown.name);
    }
    uint32_t strength = uint32_t(alpha * 128) << 24, tone = low ? 0x40a0ff : 0xe6e6e6;
    float at_x = x - long_ / 2, at_y = top - tall - 1;
    for (auto &shift : {std::pair<float, float>{1, 1}, {-1, 0}, {1, 0}, {0, -1}}) write(letters, at_x + shift.first, at_y + shift.second, tall, uint32_t(alpha * 90) << 24);
    write(letters, at_x, at_y, tall, strength | tone);
}

static void draw(double now) {
    float passed = float(std::min(0.1, now - now_shown.before)), wanted = 0, size = SMALL, x = 0, y = 0;
    now_shown.before = now;
    if (at<int32_t>(0x233fbc0) != 5) { now_shown.alpha = 0; return; }
    const game::Actor *mine = game::member(0), *who = now_shown.who;
    const auto &bars = at<Piece[13]>(0x284fe80); // they come with the rest of the screen in each room
    if (!now_shown.wanted || !game::alive(who) || !game::alive(mine) || !bars[8].wide) { now_shown.alpha = 0; return; }
    if (!spot(who, x, y)) { now_shown.alpha = std::max(0.f, now_shown.alpha - passed * FADE); return; }
    float away = sqrtf((who->x - mine->x) * (who->x - mine->x) + (who->y - mine->y) * (who->y - mine->y) + (who->z - mine->z) * (who->z - mine->z));
    float part = std::clamp((away - NEAR_) / (FAR_ - NEAR_), 0.f, 1.f);
    wanted = 1 - part * part * (3 - 2 * part), size = BIG + (SMALL - BIG) * std::min(1.f, away / FAR_);
    now_shown.alpha += std::clamp(wanted - now_shown.alpha, -passed * FADE, passed * FADE);
    now_shown.lost = std::max(now_shown.life, now_shown.lost - passed * 0.5f);
    // With the rest of what the game shows, that hides by itself in some moments.
    float alpha = now_shown.alpha * std::clamp(game::gauge(0).shown, 0.f, 1.f);
    if (alpha < 0.02f) return;
    picture(x, y, size, alpha, now);
}

// While both fly, the friend is in a corner, with the energy of their ship.
static void draw_in_ship(double now, bool flies, const char *name, int energy, int most) {
    float passed = float(std::min(0.1, now - now_shown.before));
    now_shown.before = now;
    if (!flies || !at<Piece[13]>(0x284fe80)[8].wide) { now_shown.alpha = 0; return; }
    snprintf(now_shown.name, sizeof now_shown.name, "%s", name);
    now_shown.life = std::clamp(float(energy) / float(std::max(1, most)), 0.f, 1.f);
    now_shown.alpha = std::min(1.f, now_shown.alpha + passed * FADE), now_shown.lost = std::max(now_shown.life, now_shown.lost - passed * 0.5f);
    picture(66, 62, BIG, now_shown.alpha, now);
}
}
