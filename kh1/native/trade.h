// Handing things over. What is given leaves this game at once, and is not forgotten until the other one says how much
// of it they could keep: the rest comes back. If they leave before that, everything does.
#pragma once
#include "wire.h"
#include "game.h"
#include <algorithm>
#include <mutex>
#include <vector>

namespace trade {
enum { WORD = 13, BAG };          // the messages
enum { GIVE, GOT, ASK, NO_ };     // and what one word says
enum { MUNNY = 0, KINDS = 255, FULL = 99, RICH = 999999 };
#pragma pack(push, 1)
struct Word { uint8_t kind, what; uint32_t id; uint8_t thing; int32_t amount; };
struct Bag { uint8_t kind; uint32_t number; int32_t munny; uint8_t many[KINDS]; };
#pragma pack(pop)
struct Gift { uint32_t id; int thing, amount, rest; double at; };
struct Want { int thing, amount; };
struct Event { char what[8]; int thing, amount; };

static int (*worn)(int thing);              // how many of it somebody has on
static void (*moved)(int thing, int many);  // the objects have changed because of us
static std::recursive_mutex busy;
static std::vector<Gift> out, coming, seen;
static std::vector<Want> asked;
static std::vector<Event> events;
static Bag theirs;
static uint32_t last_id;

inline int32_t &munny() { return game::at<int32_t>(0x2dff77c); }
// Neither what the story gives and asks for, nor the weapon that each one starts with.
inline bool may(int thing) {
    static const int GROUPS[][2] = {{1, 4}, {6, 71}, {86, 99}, {101, 102}, {104, 117}, {120, 133}, {142, 144}, {152, 157}, {233, 255}};
    for (auto &group : GROUPS) if (thing >= group[0] && thing <= group[1]) return thing != 57;
    return thing == MUNNY;
}
inline int have(int thing) {
    if (thing == MUNNY) return munny();
    return std::max(0, int(game::stock()[thing - 1]) - worn(thing));
}
inline int they_have(int thing) { return thing == MUNNY ? theirs.munny : theirs.many[thing - 1]; }
// How many of them have been added or taken away.
static int change(int thing, int many) {
    if (thing == MUNNY) {
        int next = std::min<int>(std::max(0, munny() + many), std::max<int>(RICH, munny())), done = next - munny();
        return munny() = next, done;
    }
    uint8_t &count = game::stock()[thing - 1];
    int done = many < 0 ? -std::min(-many, have(thing)) : std::min(many, std::max(0, FULL - count));
    count = uint8_t(count + done);
    if (done) moved(thing, done);
    return done;
}
static void tell(const char *what, int thing, int amount) {
    Event one = {{}, thing, amount};
    snprintf(one.what, sizeof one.what, "%s", what);
    if (events.size() < 8) events.push_back(one);
}
static void say(uint8_t what, uint32_t id, int thing, int amount) {
    Word word = {WORD, what, id, uint8_t(thing), amount};
    wire::send(&word, sizeof word, true);
}
static int give(int thing, int amount) {
    std::lock_guard<std::recursive_mutex> lock(busy);
    amount = -change(thing, -std::min(amount, have(thing)));
    if (amount <= 0) return 0;
    if (!last_id) last_id = GetTickCount() * 2654435761u | 1;
    out.push_back({++last_id, thing, amount, -1, 0});
    asked.erase(std::remove_if(asked.begin(), asked.end(), [&](const Want &one) { return one.thing == thing; }), asked.end());
    return amount;
}
static void ask(int thing, int amount) { say(ASK, 0, thing, amount); }
static void refuse(int thing) {
    std::lock_guard<std::recursive_mutex> lock(busy);
    for (size_t i = 0; i < asked.size(); ++i) if (asked[i].thing == thing) { say(NO_, 0, thing, asked[i].amount); asked.erase(asked.begin() + i); break; }
}
static std::vector<Want> wanted() { std::lock_guard<std::recursive_mutex> lock(busy); return asked; }

static void hear(const void *data, int size) {
    std::lock_guard<std::recursive_mutex> lock(busy);
    if (*static_cast<const uint8_t *>(data) == BAG) {
        if (size == sizeof(Bag)) memcpy(&theirs, data, size);
        return;
    }
    if (size != sizeof(Word)) return;
    Word word;
    memcpy(&word, data, size);
    if (!may(word.thing) || word.amount < 0 || word.amount > RICH) return;
    if (word.what == GIVE) {
        for (auto &one : seen) if (one.id == word.id) return say(GOT, word.id, word.thing, one.amount);
        for (auto &one : coming) if (one.id == word.id) return;
        coming.push_back({word.id, word.thing, word.amount, 0, 0});
    } else if (word.what == GOT) {
        for (auto &one : out) if (one.id == word.id && one.rest < 0) {
            int kept = std::min(word.amount, one.amount);
            one.rest = one.amount - kept;
            if (kept) tell("given", one.thing, kept);
        }
    } else if (word.what == ASK) {
        for (size_t i = 0; i < asked.size(); ++i) if (asked[i].thing == word.thing) asked.erase(asked.begin() + i--);
        asked.push_back({word.thing, word.amount});
        if (asked.size() > 5) asked.erase(asked.begin());
        tell("wanted", word.thing, word.amount);
    } else if (word.what == NO_) tell("refused", word.thing, word.amount);
}
// `playing`: what each one has may be changed now, which is never while saving.
static void update(double now, bool together, bool playing) {
    std::lock_guard<std::recursive_mutex> lock(busy);
    static Bag told;
    static double said;
    if (!playing) return;
    for (size_t i = 0; i < coming.size(); ++i) {
        Gift one = coming[i];
        coming.erase(coming.begin() + i--);
        one.amount = change(one.thing, one.amount);
        seen.push_back(one);
        if (seen.size() > 64) seen.erase(seen.begin());
        say(GOT, one.id, one.thing, one.amount);
        if (one.amount) tell("got", one.thing, one.amount);
    }
    for (size_t i = 0; i < out.size(); ++i) {
        Gift &one = out[i];
        if (one.rest >= 0) {
            if (one.rest) change(one.thing, one.rest), tell("back", one.thing, one.rest);
            out.erase(out.begin() + i--);
        } else if (together && now - one.at > 3) one.at = now, say(GIVE, one.id, one.thing, one.amount);
    }
    Bag next = told;
    next.kind = BAG, next.munny = munny();
    for (int thing = 1; thing <= KINDS; ++thing) next.many[thing - 1] = uint8_t(may(thing) ? have(thing) : 0);
    if (together && (memcmp(&next, &told, sizeof told) ? now - said > 0.5 : now - said > 5)) told = next, said = now, wire::send(&told, sizeof told, true);
}
// The friend has gone for good.
static void alone() {
    std::lock_guard<std::recursive_mutex> lock(busy);
    for (auto &one : out) if (one.rest < 0) one.rest = one.amount;
    asked.clear(), coming.clear(), theirs = Bag{};
}
// The name of a thing as plain text, with the letters that the game has and a computer has elsewhere.
static void name(int thing, char *to, int room) {
    int size = 0;
    uint8_t *things = game::at<uint8_t *>(0x2d22d38);
    uint32_t place = things && thing ? game::at<uint32_t>(0x2d22f98 + *reinterpret_cast<uint16_t *>(things + (thing - 1) * 20) * 4) : 0;
    auto *from = static_cast<const uint8_t *>(game::real(place));
    for (; from && *from && size < room - 1; ++from) {
        int c = *from;
        int letter = c >= 0x2b && c <= 0x44 ? 'A' + c - 0x2b : c >= 0x45 && c <= 0x5e ? 'a' + c - 0x45 : c >= 0x21 && c <= 0x2a ? '0' + c - 0x21 :
            c == 1 ? ' ' : c == 0x63 ? '+' : c == 0x66 ? '/' : c == 0x68 ? '.' : c >= 0xd2 ? c : 0;
        if (letter) to[size++] = char(letter);
    }
    to[size] = 0;
}
}
