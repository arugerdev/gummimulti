// The gummi ship: its map, the trip to another world, where each one flies their own, and the workshop.
#pragma once
#include "game.h"

namespace ship {
static void (*say)(const char *, ...);
enum Phase { ASHORE, OPENING, MAP, TRIP, WORKSHOP };

inline int32_t &number(uint32_t place) { return game::at<int32_t>(place); }
static bool aboard() { int mode = number(0x233fbc0); return mode == 6 || mode == 7; }

// The map is an object of the game with its work of each frame in the first place.
typedef void (*Work)(void *);
static Work *&map() { return game::at<Work *>(0x2689800); }
static bool map_ready() { return map() && !number(0x2689808) && number(0x2689b68) && !number(0x268988c) && number(0x2689b40) == 0x42; }
static Phase phase() {
    static bool opened; // since coming aboard: what is left of the last time says nothing
    if (!aboard()) return opened = false, ASHORE;
    if (!opened && !(map() && !number(0x2689808))) return OPENING;
    opened = true;
    if (map() && !number(0x2689808)) return number(0x2689b68) ? MAP : OPENING;
    return !number(0x2689808) ? OPENING : number(0x506f9c) ? WORKSHOP : TRIP;
}
static int from() { return number(0x506f90); }
static int to() { return number(0x506f94); }
static int way() { return number(0x506f98); } // flying, or straight there
static int32_t &start() { return number(0x233feb0); } // the world where the ship is, for the next time that it opens
static bool flying() { return phase() == TRIP && number(0x268c688) == 1; }
static int energy() { return number(0x26a995c); }
static bool world(int which) { return which >= 2 && which <= 0x1a; }

// To leave as the friend does: the world is chosen, and the button pressed, after the map has read the buttons.
static volatile int wanted = 0, wanted_way;
static Work work;
static void around(void *self) {
    work(self);
    if (!wanted || !map_ready()) return;
    number(0x50707c) = number(0x507580) = wanted, number(0x268986c) = wanted_way;
    if (!number(0x2689880) && !number(0x2689884)) number(0x2689880) = 1; // a way that is not known here yet
    number(0x2689a58) |= number(0x509760);
    wanted = 0;
}
static void leave_for(int world_, int way_) { wanted_way = way_, wanted = world_; }
static void put() { if (Work *its = map(); its && *its != around && phase() == MAP) work = *its, *its = around; }
static void take_away() { wanted = 0; if (Work *its = map(); its && *its == around) *its = work; }

// Nothing is being read from the disk: only then can the ship be left at once.
static bool calm(double now) {
    static double since;
    static int before;
    int is = phase();
    if (is != before || is == OPENING || number(0x2340744) || number(0x22ec0ac)) since = now;
    before = is;
    return now - since > 1;
}
}
