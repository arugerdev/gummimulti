// Short notices, in the box where the game says what has been picked.
#pragma once
#include "game.h"
#include <cstdio>

namespace notice {
// The name of this thing is changed only while the notice is there.
static const int THING = 255;
struct Entry { int32_t kind, thing; float strength; };
static uint8_t letters[48];
static uint32_t before;
static char now_showing[48];
static double asked = -1e9;

inline int32_t &state() { return game::at<int32_t>(0x284d940); }
inline int32_t &time_shown() { return game::at<int32_t>(0x284d950); }
static uint32_t *name_of_thing() {
    uint8_t *things = game::at<uint8_t *>(0x2d22d38);
    return things ? &game::at<uint32_t>(0x2d22f98 + *reinterpret_cast<uint16_t *>(things + (THING - 1) * 20) * 4) : nullptr;
}
static bool spanish() { return PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_SPANISH; }

// The game has few letters with an accent: those go by their number in it, which is never one of plain text.
static void plain(char *to, const char *from, int room) {
    static const char LATIN[] = "AAAAAAACEEEEIIIIDNOOOOO OUUUUY  aaaaaaaceeeeiiiidnooooo ouuuuy y";
    int size = 0;
    for (auto *c = reinterpret_cast<const uint8_t *>(from); *c && size < room - 1; ++c) {
        if (*c == 0xc3 && c[1] >= 0x80 && c[1] < 0xc0) {
            uint8_t letter = *++c, own = letter == 0xa1 ? 0xe4 : letter == 0xa9 ? 0xe9 : letter == 0xad ? 0xed :
                letter == 0xb3 ? 0xf2 : letter == 0xba ? 0xf6 : letter == 0xb1 ? 0xf0 : letter == 0x89 ? 0xd2 : letter == 0x9a ? 0xdf : 0;
            to[size++] = own ? char(own) : LATIN[letter - 0x80];
        }
        else if (*c < 0x80 && isalnum(*c)) to[size++] = char(*c);
        else if ((*c == ' ' || *c == '_') && size) to[size++] = ' ';
    }
    while (size && to[size - 1] == ' ') --size;
    to[size] = 0;
    if (!size) snprintf(to, room, "Sora");
}

// It stays while it is asked for in each frame.
static void show(const char *text, double now) {
    asked = now;
    Entry *queue = game::at<Entry *>(0x284d960);
    int32_t &count = game::at<int32_t>(0x284d968);
    if (before && !strcmp(text, now_showing)) {
        if (state() == 2) time_shown() = 0;
        else if (!state() && !count && queue) queue[0] = {0, THING, 1}, count = 1;
        return;
    }
    uint32_t *name = name_of_thing();
    if (before || state() || count || !queue || !name || !*name) return;
    game::write_name(letters, sizeof letters, text);
    uint32_t own = reinterpret_cast<uint32_t (*)(const void *)>(game::base() + 0x38ad90)(letters);
    if (!own) return;
    snprintf(now_showing, sizeof now_showing, "%s", text);
    before = *name, *name = own;
    queue[0] = {0, THING, 1}, count = 1;
}
static void frame(double now, bool leaving = false) {
    if (!before || (!leaving && (now - asked < 0.3 || state() || game::at<int32_t>(0x284d968)))) return;
    if (uint32_t *name = name_of_thing()) *name = before;
    if (leaving) state() = 0;
    before = 0;
}
}
