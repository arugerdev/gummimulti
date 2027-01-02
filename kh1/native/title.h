// The title screen: one more row, that opens the section "Multiplayer" before any game is loaded. The row is made with
// the letters of the game's own "Nueva partida", and the screen with the background of its "Load".
#pragma once
#include "menu.h"

namespace title {
using game::at; using game::call;
static double (*now)();
static double seen = -1e9;             // when the title was last there
static bool here() { return seen > 0 && now() - seen < 0.3; }

// ---- The places of the game
static int32_t &number(uint32_t place) { return at<int32_t>(place); }
static float &real(uint32_t place) { return at<float>(place); }
enum { CURSOR = 0x2ee8bb0, LAST_ = 0x2ee8bb4, STEP = 0x2ee8bb8, IDLE = 0x2ee8ba4, SCENES = 0x22ec08c, FADED = 0x233fddc, SIDE = 0x232dcc8, OTHER_SIDE = 0x232dccc };
enum { CHOOSING = 0x1b, LOADING = 0x22 };
static bool scenes() { return number(SCENES) != 0; }
static int ours() { return scenes() ? 4 : 3; }        // its number, after those of the game
// But it is seen after "Load".
static int seen_at(int row) { return row == ours() ? 2 : row < 2 ? row : row + 1; }
static int row_at(int place) { return place == 2 ? ours() : place < 2 ? place : place - 1; }

// ---- The screen
static uint64_t work(void *, void *, void *, void *) {
    if (!call<int>(0x2e52b0)) { call<void>(0x2d52c0, 0); return 4; }
    call<void>(0x2f6740), call<void>(0x2e3d90), call<void>(0x2d9b40);
    return 0;
}
static void open() {
    call<void>(0x2e5870), call<void>(0x2d52c0, 1), call<void>(0x2d93d0), call<void>(0x2d9fb0);
    number(0x2e959f0) = 0; // no game has been loaded: when this is closed, the title goes on
    menu::Node *first = call<menu::Node *>(0x2e5a40, game::base() + 0x5459f0, 0), *last = first;
    static const struct { uint32_t kind; int wait; } BACK[] = {{0x5457a0, 1}, {0x545770, 4}, {0x545740, 3}};
    static const int SPEED[] = {1, 0x35, 0x34};
    auto put = [&](const void *kind, int speed, int wait) {
        menu::Node *one = last ? call<menu::Node *>(0x2e5a40, kind, speed) : nullptr;
        if (one) call<void>(0x2e5ed0, one, last), call<void>(0x2e6350, one, wait), last = one;
    };
    for (int i = 0; i < 3; ++i) put(game::base() + BACK[i].kind, SPEED[i], BACK[i].wait);
    put(&menu::THE_TITLE, 4, 4);
    if (!last) { call<void>(0x2d52c0, 0); return; }
    menu::on_title = true, menu::now_ = wire::now(), menu::open(last), menu::whole = first;
    call<void>(0x2d9a60, 0, 0), call<void>(0x2d9ee0, 0x10), call<void>(0x2d9f70);
    call<void *>(0x284670, 0x2bfe7, reinterpret_cast<void *>(&work));
}

// Before the title does its part of each frame.
static void before() {
    seen = now();
    if (number(STEP) != CHOOSING || number(FADED) != 0x80 || number(IDLE) <= 1) return;
    int row = number(CURSOR), all = ours();
    number(LAST_) = all;
    uint32_t pressed = at<uint32_t>(0x298c9b8), yes = call<bool>(0x2f6ad0) ? 0x2000 : 0x4000;
    if (pressed & yes) {
        if (row == all) menu::sound(menu::OK), number(STEP) = LOADING, open();
        return;
    }
    // The game goes to the next number, or to the one before: it starts from where that takes it to the right one.
    int place = seen_at(row);
    if (pressed & 0x10000010) number(CURSOR) = row_at((place + all) % (all + 1)) + 1;
    else if (pressed & 0x40000040) number(CURSOR) = row_at((place + 1) % (all + 1)) - 1;
}

// ---- The row
static const uint64_t NEW_GAME = 0x200f2626654235e0, SHADE = 0x200f2486653237a0;
static const int WIDE = 512, HIGH = 32;
// A part of the picture of "Nueva partida". The game takes all of it, with less strength towards the right:
// it is asked for without any, and drawn again once it says what is wanted.
static void strip(int from, int wide, int to, float strength, float x, float y) {
    if (strength < 1) return;
    uint8_t *made = game::base() + 0x2ee4ba0 + number(0x2ee3b9c) * 16;
    call<void>(0x38bd80, NEW_GAME, 0x44, 0, int(x) + to, int(y), wide, HIGH);
    // Two corners at the left, and two at the right.
    static const int COLOUR[] = {0x50, 0x68, 0x80, 0x98}, PICTURE[] = {0x58, 0x70, 0x88, 0xa0};
    for (int i = 0; i < 4; ++i) {
        int at_ = i & 1 ? wide : 0;
        *reinterpret_cast<uint32_t *>(made + COLOUR[i]) = 0x808080 | uint32_t(strength * float(WIDE - to - at_) / WIDE) << 24;
        *reinterpret_cast<uint32_t *>(made + PICTURE[i]) = uint32_t(from + at_) * 16;
    }
    call<void>(0x38f010, made);
}
static bool in_spanish() { // the letters are only there in that language
    static const uint8_t LOAD[] = {0x2d, 0x45, 0x56, 0x4b, 0x45, 0x56};
    auto *text = call<const uint8_t *>(0x2d0970, 0x192);
#ifdef OTHER_LANGUAGE // to see how the row is in them
    return false;
#endif
    for (int i = 0; text && i < 6; ++i) if (!memcmp(text + i, LOAD, sizeof LOAD)) return true;
    return false;
}
static void row(float strength, float x, float y) {
    static const struct { int from, wide, to; } PARTS[] = {{0, 34, 0}, {118, 102, 34}, {222, 6, 136}, {69, 13, 142}, {36, 16, 155}, {222, 7, 171},
        {150, 14, 178}, {222, 2, 192}, {68, 14, 194}, {186, 16, 208}, {224, 288, 224}};
    static const struct { int from, wide, to; } EMPTY[] = {{0, 34, 0}, {222, 200, 34}, {234, 278, 234}};
    if (in_spanish()) for (auto &one : PARTS) strip(one.from, one.wide, one.to, strength, x, y);
    else {
        for (auto &one : EMPTY) strip(one.from, one.wide, one.to, strength, x, y);
        static uint8_t name[32];
        game::write_name(name, sizeof name, notice::spanish() ? "Multijugador" : "Multiplayer");
        call<void>(0x2d02f0, uint32_t(strength * 1.25f) << 24 | 0x202020, int(x) + 37, int(y) + 5, static_cast<const uint8_t *>(name), 18);
    }
}
// Instead of the drawing of the game, that is done after making room.
static float light = 26, glow;
static void rows() {
    int all = ours(), cursor = number(CURSOR);
    bool chosen = cursor == all, ready = number(STEP) >= CHOOSING;
    const float FIRST = 242, PITCH = scenes() ? 27 : 34;
    auto y = [&](int which) { return int(FIRST + PITCH * float(seen_at(which))); };
    static const uint32_t BAR[] = {0x2ee8bbc, 0x2ee8bc0, 0x2ee8be4, 0x2ee8bc4}, TEXT[] = {0x2ee8bcc, 0x2ee8bd4, 0x2ee8c04, 0x2ee8bdc},
        X[] = {0x2ee8bc8, 0x2ee8bd0, 0x2ee8bf4, 0x2ee8bd8}, LIGHT[] = {0x2ee8c68, 0x2ee8c98, 0x2ee8d18, 0x2ee8cc8}, GLOW[] = {0x2ee8c58, 0x2ee8c88, 0x2ee8d08, 0x2ee8cb8};
    for (int i = 0; i < 4; ++i) {
        int which = scenes() || i < 2 ? i : 2;
        number(BAR[i]) = y(which), number(TEXT[i]) = y(which) - 2;
        if (!chosen) continue;
        number(X[i]) = number(SIDE) + 8, real(GLOW[i]) = 0;
        if (ready) real(LIGHT[i]) = std::max(26.f, real(LIGHT[i]) - 1.5625f);
    }
    if (cursor >= 0 && cursor <= all) number(0x2ee8be0) = y(cursor) - 2;
    if (!ready) light = real(LIGHT[1]), glow = 0;
    else light = std::clamp(light + (chosen ? 1.5625f : -1.5625f), 26.f, 51.f), glow = chosen ? std::min(102.f, glow + 6.375f) : 0;
    call<void>(0x38c030, SHADE, 0x44, int(real(0x2ee8ca8)), number(OTHER_SIDE) + 8, y(all), WIDE, HIGH, 0, 0);
    float left = float(number(SIDE) + (chosen ? 6 : 8)), top = float(y(all) - 2);
    row(light, left + 1, top + 1);
    if (chosen) row(glow, left, top);
}

static bool put() {
    static const uint8_t STEP_[] = {0x40, 0x57, 0x48, 0x83, 0xec, 0x40}, DRAW[] = {0x48, 0x89, 0x5c, 0x24, 0x08};
    uint8_t *base = game::base(), *near_ = menu::near_;
    if (!near_ || memcmp(base + 0x38d9b0, STEP_, 6) || memcmp(base + 0x38d410, DRAW, 5)) return false;
    // Ours first, and then what was there.
    auto before_ = [&](uint8_t *to, void *mine, const uint8_t *was, int size, uint8_t *next) {
        auto code = [&](std::initializer_list<int> bytes) { for (int one : bytes) *to++ = uint8_t(one); };
        auto number_ = [&](const void *what) { memcpy(to, &what, 8), to += 8; };
        code({0x48, 0x83, 0xec, 0x28, 0x48, 0xb8}), number_(mine), code({0xff, 0xd0, 0x48, 0x83, 0xc4, 0x28});
        memcpy(to, was, size), to += size;
        code({0x48, 0xb8}), number_(next), code({0xff, 0xe0});
    };
    before_(near_ + 0x140, reinterpret_cast<void *>(&before), STEP_, 6, base + 0x38d9b6);
    before_(near_ + 0x180, reinterpret_cast<void *>(&rows), DRAW, 5, base + 0x38d415);
    auto jump = [&](uint32_t from, uint8_t *where, bool longer) {
        int32_t way = int32_t(where - (base + from + 5));
        auto *b = reinterpret_cast<uint8_t *>(&way);
        if (longer) menu::change(from, {0xe9, b[0], b[1], b[2], b[3], 0x90}); else menu::change(from, {0xe9, b[0], b[1], b[2], b[3]});
    };
    jump(0x38d410, near_ + 0x180, false), jump(0x38d9b0, near_ + 0x140, true);
    return true;
}
static void take_away() {
    if (at<uint8_t>(0x38d9b0) != 0xe9) return;
    menu::change(0x38d9b0, {0x40, 0x57, 0x48, 0x83, 0xec, 0x40}), menu::change(0x38d410, {0x48, 0x89, 0x5c, 0x24, 0x08});
}
}
