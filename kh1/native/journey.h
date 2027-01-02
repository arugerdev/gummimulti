// Going through the story together: when one goes to another room the other one goes too, and the scenes start,
// move on and are skipped in both games at once.
#pragma once
#include "game.h"
#include "wire.h"
#include "notice.h"
#include "ship.h"

namespace journey {
static void (*say)(const char *, ...), (*to_go)();
enum { STATE = 11, START, PATH = 15, ANSWER, NOTES = 20, NAME, RACE, AGAIN, TOUCH, MISSED, TOLD };

inline int32_t &number(uint32_t place) { return game::at<int32_t>(place); }
static int world() { return number(0x233fe84); }
static int entrance() { return number(0x232df18); }
static bool between; // no frames: a room is loading
static bool flagged() { return number(0x232df38) || number(0x232df3c); }
static bool loading() { return between || flagged(); }
static uint8_t &skip() { return game::at<uint8_t>(0x232df89); } // what the pause of a scene leaves when "skip" is chosen

// The scripts of the room. Each one is at a line, and has some places from where it can be started.
struct Script { uint8_t *at; int32_t &operator[](int place) { return *reinterpret_cast<int32_t *>(at + place); } };
// There are two sets: those of the room, and those of the big scene that has been loaded, which take their place. In some
// places, as the court of the Queen, everybody plays with these: then they are followed too, from number 64.
enum { ONE_SET = 64, ALL_SCRIPTS = 128 };
static bool resident; // everybody plays with those of a big scene
static Script script(int which) { return {game::base() + (which < ONE_SET ? 0x2382ad0 + which * 0x360 : 0x23902d0 + (which - ONE_SET) * 0x360)}; }
static bool exists(int which) {
    int n = number(which < ONE_SET ? 0x237f4e4 : 0x237f4e8);
    return which >= 0 && which < ALL_SCRIPTS && (which < ONE_SET || resident) && n <= ONE_SET && which % ONE_SET < n;
}
enum { WHO = 0, STARTS = 0x90, LINE = 0x190, LEVEL = 0x32c };

#pragma pack(push, 1)
// Who has made more trips knows where to go; if both made the same, the host.
// The ship is a place too, which is not a world: the first world, the one of the dream, is the number 0.
enum { SHIP = -1 };
struct Trip { uint32_t count; int16_t world, entrance; };
struct Flight { uint8_t count, phase, from, to, way, flying, energy, most; };
struct State { uint8_t kind; Trip trip; int16_t world, room; uint8_t busy, scene, skip; Flight flight; uint16_t visited; int32_t line[24]; uint16_t pages; int32_t what; uint8_t choosing, party[4], lit, set, kept; };
enum { CHOOSING = 1, CHOSEN }; // who goes in the party, in the menu that a scene opens for it
struct Answer { uint8_t kind, choice; uint32_t number, question; };
struct Turn { uint32_t line; int32_t value; }; // a question of a script, or something that it asks of the game, and the answer
struct Path { uint8_t kind; uint32_t number; int16_t world, room; uint8_t which, count, near_, level; uint16_t mark, set; float spot[3]; Turn step[64]; };
struct Notes { uint8_t kind, count; int16_t world, room; struct { uint16_t which; int32_t what; } one[150]; };
struct Name { uint8_t kind; uint32_t number; uint16_t letter[12]; };
struct Race { uint8_t kind, lost; uint32_t number; };
struct Missed { uint8_t kind; int16_t world, room; };
struct Again { uint8_t kind; uint32_t number; int16_t world, room; };
struct Start { uint8_t kind; uint32_t number; int16_t world, room; uint8_t which, from, level; int32_t who, line; float spot[3]; };
#pragma pack(pop)

static State mine, theirs;
static bool was_aboard;
static uint8_t joined; // the flight of the other one that has been followed
static double heard = -1e9, now_, held_since = -1, gave_up = -1e9, travelled = -1e9;
static enum { BY_NOBODY, BY_ME, BY_THE_OTHER } trip_begun; // the last one
static bool was_loading, following, standing, astray; // astray: continuing after a fall has left us somewhere else
static Start start, asked;
static uint32_t done;
static bool pending;
static Path taken, path; // the way of a script to a scene: mine, and the one of the other one, to be taken
static bool armed, lending;
static double armed_at;
static uint32_t last_path;
static Answer answer, chosen; // to a question of a scene: mine, and the one of the other one
static uint32_t last_answer;
static Name name_given, name_got;
static double name_at = -1e9;
static Race race_mine, race_got;
static double race_at = -1e9;
static uint32_t last_race;
static uint32_t last_name;
static double chosen_at = -100;
static uint32_t question;
static uint32_t asked_already[8]; // in this scene
static bool again;
struct Way { uint32_t frame; int count; Turn step[64]; };
struct Waiting { Way now, out; int from; double since, last, left; }; // from: the line of the first question of each turn
static Waiting waiting[ALL_SCRIPTS];
static uint32_t frame_ = 1, looked_at[ALL_SCRIPTS]; // in which frame somebody near looked at the buttons
static uint8_t near_level[ALL_SCRIPTS]; // of the scripts that listen because somebody is near what they are about; 0 if it does not
static bool brought_near;
static double pending_since, started_at;
static int32_t line_before[ALL_SCRIPTS], level_before[ALL_SCRIPTS];
static bool known_before;
static int main_script;
static int scene_of = -1; // the script that has asked for a scene in this frame
static double told_way = -1;
static const char *friend_name = "";
static bool lost; // the fight was one of those that both lose
static const game::Actor *friend_body;
static bool friend_up, fallen; // who falls alone goes back to the other one, and takes nobody out of the fight
// But the game goes back to how things were when one came into the room. If the story had moved on since then, the fight
// of the other one is no longer in reach: that one goes back too, and both do it again.
enum { CONTINUE = 12, STORY_FROM = 0x2de9f60 + 0x900, STORY_SIZE = 0x180 };
static uint8_t story_then[STORY_SIZE];
enum { SET = 0x233fe90 };
enum { ROOMS_FROM = 0x2deb3d0, ROOMS_SIZE = 0x130, MORE_FROM = 0x2de9f60 + 0x400, MORE_SIZE = 0x100,
    MARKS_FROM = 0x2deafa0, MARKS_SIZE = 0x370, WOODS = 6, WOODS_FROM = 0x2de9f60 + 0x800, WOODS_SIZE = 0x30 }; // how far each room is, and what the scenes keep
static int32_t fell_world, fell_room;
static bool came_back, returning;
static double fell_at = -1e9; // when one continued after a fall, while the other one was standing
static bool fight_there; // and the other one was fighting
static bool late, hidden; // this scene is not to be seen again; the light of the screen has been taken from it
static double late_since;
// Who comes late to a room, after its scene, does not have there those who were left by it: with a scene of theirs the
// game would look for who is not there. That one waits, and then takes the story as it is.
static uint16_t cast() {
    uint16_t all = 0;
    for (int i = 0; i < game::ROOM_ACTORS; ++i) {
        const game::Actor *who = game::room_actors() + i;
        if (game::alive(who) && who->id >> 16 == 2 && (who->id & 0xffff) < 16) all |= uint16_t(1 << (who->id & 0xffff));
    }
    return all;
}
static bool acting();
static uint16_t settled; // those who were there for a while before any scene, that brings its own
static void look_who_is_here() {
    static double since[16];
    if (loading()) settled = 0;
    if (loading() || acting()) { for (double &one : since) one = now_; return; }
    uint16_t all = cast();
    settled = 0;
    for (int i = 0; i < 16; ++i) {
        if (!(all & 1 << i)) since[i] = now_;
        else if (now_ - since[i] > 1) settled |= uint16_t(1 << i);
    }
}
static bool lacks(uint16_t theirs_) {
    if (!(theirs_ & ~cast())) return false;
    came_back = true, fell_world = -1;
    say("that scene is of somebody who is not here: %x, here %x", theirs_, cast());
    return true;
}
static bool catching_up; // the same room again for me alone, with the story of the other one
static double starting_over = -1e9; // since when the other one is awaited, to begin a fight again
static bool gone_to_it;
// Nothing of a fight that is going to be begun again is to be brought from the other one.
static bool nobody_comes();
static bool (*missing_boss)();
static bool (*still_falling)();
static Again again_mine, again_got;
static int touched; // things that the other one has hit
static uint32_t last_again;
static double again_at = -1e9;
static void as_it_is() {
    memcpy(story_then, &game::at<uint8_t>(STORY_FROM), STORY_SIZE), fell_world = game::world(), fell_room = game::room();
}
// How far the story is in the game of the other one: who continues after falling asks for it.
struct Story { uint8_t kind, asks, down, fights, party[4]; int16_t world, room; uint8_t story[STORY_SIZE], rooms[ROOMS_SIZE], more[MORE_SIZE], marks[MARKS_SIZE], woods[WOODS_SIZE]; };
static_assert(sizeof(Story) <= 2048, "it must fit in a message");
struct Came { uint8_t kind, story[STORY_SIZE], rooms[ROOMS_SIZE]; }; // how the story was on coming into the room; it goes before the other
static Came came_with = {TOLD}, came_there;
static Story their_story;
// The pages of the book of Pooh keep how far they are apart from the story, and the game itself changes some of it on going
// out by a door: who only follows has the ones of who went.
struct Woods { uint8_t kind; int16_t room; uint8_t marks[WOODS_SIZE]; };
static Woods woods_there;
static bool woods_told;
// Tigger among the carrots: a script looks in each frame whether he is about to fall on Sora. Whoever stops him does it in
// both games, that count the same.
struct Caught { uint8_t kind, plain; int16_t _; float spot[3]; };
struct Carrots { uint8_t kind, stops, left, _; };
static Caught caught;
static Carrots carrots_there;
struct Push { uint8_t kind, stage; int16_t worth; uint32_t number[2]; };
static Push push_there;
static double push_at = -1e9;
struct Swing { uint8_t kind, stage, over, _; int32_t worth[3]; uint32_t number; }; // how it goes in the game of the host
static Swing swing_there;
static double caught_there = -1e9, caught_at = -1e9, uneven_since;
static bool caught_too;
static void share_carrots();
static void share_swing();
struct Course { uint8_t kind, which, _[4]; }; // the stumps of Tigger: each one goes through them alone, but whoever ends one has ended it for both
static Course course_there;
enum { POT = 9 }; // the nuts for Roo, that come out of the pot: the ones of both count, and a blow is told as well, so it is the highest count
static int jumped_there;
static double hit_here = -1e9, hit_there = -1e9;
static double course_at = -1e9;
static void share_courses();
static void share_pot();
static bool on_the_stumps(); // on the way to the last one: what the other one says to Tigger is of the other one
static bool story_wanted, story_here;
static double story_asked = -1e9;
static bool (*fighting)(); // whether some enemy is standing
// Some fights only begin when somebody goes to a place, or touches something. What opened the last one is kept, so that it
// opens again for who comes back to it.
static struct { uint8_t what; Path way; Start start; int scene; } opening; // and which scene came of it
static int own_scene; // that of a fight that comes right after another one, in the same room
static void opens(const Path &way) { if (!fighting || !fighting()) opening.what = PATH, opening.way = way, opening.scene = 0; }
static void opens(const Start &by) { if (!fighting || !fighting()) opening.what = START, opening.start = by, opening.scene = 0; }
static Story my_story(bool asks) {
    Story now = {TOLD, asks};
    auto *sora = game::vitals(game::member(0));
    now.down = !sora || sora->hp <= 0 || loading();
    now.fights = fighting && fighting(), now.world = int16_t(game::world()), now.room = int16_t(game::room());
    memcpy(now.party, game::party(), 4), memcpy(now.story, &game::at<uint8_t>(STORY_FROM), STORY_SIZE);
    memcpy(now.rooms, &game::at<uint8_t>(ROOMS_FROM), ROOMS_SIZE), memcpy(now.more, &game::at<uint8_t>(MORE_FROM), MORE_SIZE);
    memcpy(now.marks, &game::at<uint8_t>(MARKS_FROM), MARKS_SIZE); // what has been moved, found or examined
    memcpy(now.woods, &game::at<uint8_t>(WOODS_FROM), WOODS_SIZE);
    return now;
}
static void take_story(const Story &from) {
    memcpy(game::party(), from.party, 4), memcpy(&game::at<uint8_t>(STORY_FROM), from.story, STORY_SIZE);
    memcpy(&game::at<uint8_t>(ROOMS_FROM), from.rooms, ROOMS_SIZE), memcpy(&game::at<uint8_t>(MORE_FROM), from.more, MORE_SIZE);
    memcpy(&game::at<uint8_t>(MARKS_FROM), from.marks, MARKS_SIZE), memcpy(&game::at<uint8_t>(WOODS_FROM), from.woods, WOODS_SIZE);
}

static void tell(const char *spanish, const char *english) {
    char name[11], text[48];
    snprintf(name, sizeof name, "%s", friend_name);
    snprintf(text, sizeof text, notice::spanish() ? spanish : english, name);
    notice::show(text, now_);
}

static bool offered;
static double paused_at = -1;
static int32_t &pause() { return number(0x22ec094); }
// In a scene the pad is taken from the player; but there are some, as the trial of Alice, in which one walks and chooses.
static bool locked() { return number(0x2867364) & 0xc; }
static bool roams;
static bool acting() { return game::scene() && !roams; }
static bool cinematic() { return number(0x2382594) & 1; } // it can be skipped, and hides the notices

// With somebody new, who joins goes to where the host is.
static void forget() {
    theirs = State{}, done = 0, touched = 0, last_path = 0, last_answer = 0, last_name = last_race = last_again = 0, again_at = -1e9, came_back = catching_up = returning = false, starting_over = -1e9, name_at = race_at = -1e9, armed = false, joined = 0, pending = false, heard = -1e9;
    mine.trip = !wire::host ? Trip{} : was_aboard ? Trip{1, SHIP, 0} : Trip{1, int16_t(world()), int16_t(entrance())};
}
static bool here(const State &other) { return other.world == game::world() && other.room == game::room(); }

// From the title: where the game was before says nothing.
static int32_t world_before = -1, entrance_before;
static void arrive() { was_aboard = false, joined = 0, world_before = -1, was_loading = flagged(), following = standing = astray = false; }
// What the scripts of a room have written down since one came in: with whom one has spoken, which helps have been
// What has been done with the things of a place (a lamp lit, a door open) is a mark of the story: one bit.
static bool marked(int which) { return game::at<uint8_t>(0x2deaf60 - 0xd40 + which / 8) >> which % 8 & 1; }
static void write_mark(int which, bool yes) {
    uint8_t &its = game::at<uint8_t>(0x2deaf60 - 0xd40 + which / 8);
    its = uint8_t(yes ? its | 1 << which % 8 : its & ~(1 << which % 8));
}
// seen. Each game has its own, and a scene may do nothing if they are not as in the game where it has started.
enum { ALL_NOTES = 512 };
static int32_t *notes() { return &number(resident ? 0x2381124 : 0x2380524); }
static int32_t notes_before[ALL_NOTES], notes_kept[ALL_NOTES];
static Notes got_notes;
static double back_at = -1e9; // when one came back to a fight that goes on, until the notes of the other one come
static bool notes_asked, notes_wanted; // the other one wants mine
static void send_notes(const int32_t *from) {
    Notes word = {NOTES, 0, int16_t(game::world()), int16_t(game::room()), {}};
    for (int i = 0; i < ALL_NOTES && word.count < 150; ++i) if (from[i]) word.one[word.count].which = uint16_t(i), word.one[word.count++].what = from[i];
    wire::send(&word, int(offsetof(Notes, one) + word.count * sizeof word.one[0]), true);
}
// The boss may still be falling here when it has gone there: what comes after it would take away what it needs to fall, and
// the game closes. That waits a moment.
static bool falls_first(double since) { return now_ - since < 2.5 && still_falling && still_falling(); }
static double got_notes_at;
static void take_notes() {
    if (got_notes.kind != NOTES || falls_first(got_notes_at)) return;
    got_notes.kind = 0;
    if (on_the_stumps()) return;
    if (acting() || loading() || got_notes.world != game::world() || got_notes.room != game::room()) return;
    static int32_t now[ALL_NOTES];
    memset(now, 0, sizeof now);
    for (int i = 0; i < got_notes.count; ++i) if (got_notes.one[i].which < ALL_NOTES) now[got_notes.one[i].which] = got_notes.one[i].what;
    if (game::world() == WOODS && game::room() == 7) for (int own : {0x38, 0x3c, 0x40}) now[own] = notes()[own]; // on which stump of Tigger each one is
    int others = 0;
    for (int i = 0; i < ALL_NOTES; ++i) others += notes()[i] != now[i];
    if (others) memcpy(notes(), now, sizeof now), say("%d notes of the other one", others);
}

// What somebody hits may count the blows, or do something, without any scene. The same happens to it in both games, and
// as many times: a blow that comes while it is still busy with the one before waits.
struct Touch { uint8_t kind, which, from, level; int16_t world, room; int32_t who, line, blow[3]; float spot[3]; };
enum { BY_A_BLOW = 4, BY_LOOKING = 7, BY_BEING_NEAR = 9, BLOW_AT = 0x330 };
static Touch touches[32];
static double touched_at[32];

static void hear(const void *data, int size, double now) {
    if (*static_cast<const uint8_t *>(data) == TOUCH && size == sizeof(Touch)) {
        if (touched < 32) memcpy(&touches[touched], data, size), touched_at[touched++] = now;
    }
    if (*static_cast<const uint8_t *>(data) == STATE && size == sizeof(State)) memcpy(&theirs, data, size), heard = now;
    if (*static_cast<const uint8_t *>(data) == ANSWER && size == sizeof(Answer)) {
        Answer got;
        memcpy(&got, data, size);
        if (got.number != last_answer && got.choice) last_answer = got.number, chosen = got, chosen_at = now;
    }
    if (*static_cast<const uint8_t *>(data) == PATH && size == sizeof(Path)) {
        Path got;
        memcpy(&got, data, size);
        if (got.number != last_path && got.count <= 64) {
            bool in_place = got.world == game::world() && got.room == game::room();
            if (armed && path.mark && in_place) write_mark(path.mark, path.set); // there was no time for the one before
            last_path = got.number, path = got, armed = !acting(), armed_at = now, brought_near = false;
            if (!path.mark && in_place && path.count) opens(path);
            if (path.mark && (!armed || !in_place)) armed = false, write_mark(path.mark, path.set);
        }
    }
    if (*static_cast<const uint8_t *>(data) == NAME && size == sizeof(Name)) {
        Name got;
        memcpy(&got, data, size);
        if (got.number != last_name) last_name = got.number, name_got = got, name_at = now;
    }
    if (*static_cast<const uint8_t *>(data) == RACE && size == sizeof(Race)) {
        Race got;
        memcpy(&got, data, size);
        if (got.number != last_race) last_race = got.number, race_got = got, race_at = now;
    }
    if (*static_cast<const uint8_t *>(data) == AGAIN && size == sizeof(Again)) {
        Again got;
        memcpy(&got, data, size);
        if (got.number != last_again) last_again = got.number, again_got = got, again_at = now;
    }
    if (*static_cast<const uint8_t *>(data) == NOTES && size >= int(offsetof(Notes, one)) && size <= int(sizeof(Notes))) {
        Notes got = {};
        memcpy(&got, data, size);
        if (got.count <= 150 && size == int(offsetof(Notes, one) + got.count * sizeof got.one[0])) {
            got_notes = got, got_notes_at = now_;
            if (notes_asked) notes_asked = false, back_at = -1e9, touched = 0; // the blows until here are counted in them
        }
    }
    if (*static_cast<const uint8_t *>(data) == TOLD && size == sizeof(Came)) { memcpy(&came_there, data, size); return; }
    if (*static_cast<const uint8_t *>(data) == TOLD && size == sizeof(Woods)) { memcpy(&woods_there, data, size), woods_told = true; return; }
    if (*static_cast<const uint8_t *>(data) == TOLD && size == sizeof(Course)) {
        Course got;
        memcpy(&got, data, size);
        if (got.which == POT) jumped_there = got._[0];
        else course_there = got, course_at = now;
        return;
    }
    if (*static_cast<const uint8_t *>(data) == TOLD && size == sizeof(Swing)) { memcpy(&swing_there, data, size); return; }
    if (*static_cast<const uint8_t *>(data) == TOLD && size == sizeof(Push)) { memcpy(&push_there, data, size), push_at = now; return; }
    if (*static_cast<const uint8_t *>(data) == TOLD && size == sizeof(Carrots)) { memcpy(&carrots_there, data, size); return; }
    if (*static_cast<const uint8_t *>(data) == TOLD && size == sizeof(Caught)) {
        if (now - caught_at > 1.5 && !caught_too) memcpy(&caught, data, size), caught_there = now, say("the other one stops Tigger");
        return;
    }
    if (*static_cast<const uint8_t *>(data) == TOLD && size == sizeof(Story)) {
        Story got;
        memcpy(&got, data, size);
        if (got.asks) story_wanted = true; else their_story = got, story_here = true;
        return;
    }
    if (*static_cast<const uint8_t *>(data) == MISSED && size == sizeof(Missed)) {
        Missed got;
        memcpy(&got, data, size);
        notes_wanted = got.world == game::world() && got.room == game::room();
    }
    if (*static_cast<const uint8_t *>(data) == START && size == sizeof(Start)) {
        Start got;
        memcpy(&got, data, size);
        if (got.number != done) done = got.number, asked = got, pending = true, pending_since = now, opens(got);
    }
}

// The doors of a world say to which room they lead, but the story may take to a room and leave there the number of the
// door of another one. So with somebody who is in a room already, one goes in by a door of that room.
static int aim; // the entrance where one is being taken
static int32_t leads_to(int door) { return *reinterpret_cast<int32_t *>(game::at<uint8_t *>(0x232df10) + door * intptr_t(64)); }
static int door_for(const Trip &to) {
    if (to.world != world() || theirs.world != to.world || theirs.busy || !game::at<uint8_t *>(0x232df10)) return to.entrance;
    int doors = number(0x232de04);
    if (doors < 1 || doors > 200 || (to.entrance < doors && leads_to(to.entrance) == theirs.room)) return to.entrance;
    for (int i = 0; i < doors; ++i) if (leads_to(i) == theirs.room) return i;
    return to.entrance;
}
// Some places have pictures that move, as the mist under the Cave of Wonders. If such a scenery is loaded again while it
// is there, the game does not prepare them and closes; its own doors know when it is the same one.
static bool moving_pictures() { return number(0x2336bb4) > 0; }
// After "Continue" some rooms close the game as well if one is taken to them without a door, as the cabin of Captain Hook.
static int continued_in = -1; // the world where one has continued after falling
static void jump(int kind, const Trip &to) {
    aim = to.entrance;
    if (kind == 6 && ship::world(theirs.flight.from)) ship::start() = theirs.flight.from;
    if (kind == 10) number(0x233feb8) = to.world, number(0x233febc) = to.entrance;
    if (kind == 10 && to.world == world() && (moving_pictures() || (continued_in == world() && to.entrance != entrance())) && game::at<uint8_t *>(0x232df10) && to.entrance < number(0x232de04)) {
        say("by the door of the game"), game::call<void>(0x17d530, int(to.entrance));
        return;
    }
    number(0x22ec0b0) = kind, number(0x22ec0ac) = 2;
}

// Aboard there are no frames of the room. Both choose in the map of their own ship; when one leaves, the other one
// leaves for the same world, and when one lands, the other one lands there.
static void sail() {
    bool aboard = ship::aboard();
    if (aboard && !was_aboard) {
        if (following && mine.trip.world == SHIP) following = false;
        else mine.trip = {std::max(mine.trip.count, now_ - heard < 2 ? theirs.trip.count : 0) + 1, SHIP, 0}, say("trip %u to the ship", mine.trip.count);
        mine.flight.from = uint8_t(ship::start());
        astray = false;
    }
    was_aboard = aboard;
    Flight &flight = mine.flight;
    bool calm = ship::calm(now_), linked = now_ - heard < 2;
    int phase = ship::phase(), before = flight.phase;
    static bool followed;
    if (!aboard) { flight.phase = ship::ASHORE, flight.flying = 0, ship::wanted = 0, followed = false; return; }
    ship::put();
    flight.phase = uint8_t(phase), flight.flying = ship::flying();
    if (!flight.flying) flight.most = 0;
    flight.energy = uint8_t(std::clamp(ship::energy(), 0, 255)), flight.most = std::max(flight.most, flight.energy);
    if (phase == ship::TRIP && before != ship::TRIP) {
        flight.from = uint8_t(ship::from()), flight.to = uint8_t(ship::to()), flight.way = uint8_t(ship::way());
        if (!followed) flight.count = uint8_t(flight.count == 255 ? 1 : flight.count + 1);
        followed = false, ship::wanted = 0;
        say("the ship leaves %d for %d, way %d", flight.from, flight.to, flight.way);
    }
    if (!linked || flagged()) return;
    const Flight &other = theirs.flight;
    bool newer = theirs.trip.count > mine.trip.count || (theirs.trip.count == mine.trip.count && !wire::host);
    if (theirs.trip.count && newer && theirs.trip.world >= 0 && theirs.trip.world <= 16 && theirs.trip.entrance >= 0) {
        if (!calm || phase == ship::WORKSHOP) return; // what is being built is not lost
        mine.trip = theirs.trip, following = true, trip_begun = BY_THE_OTHER, astray = false, travelled = now_;
        say("landing at %d, entrance %d", mine.trip.world, mine.trip.entrance);
        jump(10, mine.trip);
        return;
    }
    if (newer && theirs.trip.count && theirs.trip.world == SHIP) mine.trip = theirs.trip;
    if (phase == ship::MAP && calm && !ship::wanted && theirs.trip.world == SHIP && other.phase == ship::TRIP && other.count != joined && ship::world(other.to)) {
        joined = other.count, followed = true;
        say("the other one leaves for %d", other.to);
        ship::leave_for(other.to, other.way);
    }
}

// Both are in the air.
static bool beside() { return now_ - heard < 2 && mine.flight.flying && theirs.flight.flying && theirs.flight.phase == ship::TRIP; }

enum { DEFEAT = 99 }; // the scene of a fight that can be lost
// Runs all the time, also while a room is loading.
static double scene_seen = -9;
static bool taken_there; // the last trip was that of the other one
static double played_since;
// The scripts draw lots too, as the order of the ghosts in the graveyard. Each lot has its number, that is counted from
// the last thing that both began together, and with that number both games draw the same.
static uint32_t luck;
static struct Lot { uint32_t place, times; } lots[64];
static void same_luck(uint32_t a, uint32_t b) { luck = a * 0x9e3779b1u ^ b * 0x85ebca77u, memset(lots, 0, sizeof lots); }
static int32_t draw(int which, int line, int32_t most) {
    uint32_t place = uint32_t(which + 1) << 16 | (line & 0xffff);
    Lot *lot = lots;
    while (lot < lots + 63 && lot->place && lot->place != place) ++lot;
    lot->place = place;
    uint32_t mix = luck ^ place * 0xc2b2ae3du ^ ++lot->times * 0x27d4eb2fu;
    mix ^= mix >> 15, mix *= 0x2c1b3c6du, mix ^= mix >> 12, mix *= 0x297a2d39u, mix ^= mix >> 15;
    return int32_t(mix % uint32_t(most));
}

static double came_in = -1e9; // since when one is in this room
static float walked; // how far one has gone in it by one's own feet: a scene may be one step away from the door
static void steps_taken() {
    static float x, z;
    game::Actor *sora = game::member(0);
    if (came_in == now_ || !sora) walked = 0;
    else if (float step = hypotf(sora->x - x, sora->z - z); step < 40 && !game::acts() && !locked()) walked += step;
    if (sora) x = sora->x, z = sora->z;
}
static bool big_scene() { return number(0x2382524) && now_ - played_since < 3; }
static void watch(double now) {
    now_ = now;
    static double kept_at;
    if (loading() || !standing || (game::acts() && now - came_in < 0.5)) came_in = now;
    steps_taken();
    if (loading()) memcpy(came_with.story, &game::at<uint8_t>(STORY_FROM), STORY_SIZE), memcpy(came_with.rooms, &game::at<uint8_t>(ROOMS_FROM), ROOMS_SIZE);
    bool race = game::world() == 1 && game::room() == 2 && number(0x2382524) == 3;
    if (game::acts() != 2 || locked() || cinematic() || race || loading() || !standing || !kept_at) kept_at = now;
    roams = now - kept_at > 0.4;
    if (acting() || loading() || !standing || !number(0x2382524) || !played_since) played_since = now;
    if (acting() || big_scene()) scene_seen = now;
    static int32_t which_scene;
    bool stays = number(0x2382524) && !loading() && (now - played_since > 1 || (resident && which_scene == number(0x2382524)));
    which_scene = number(0x2382524);
    if (stays != resident) resident = stays, known_before = false, memset(waiting, 0, sizeof waiting);
    // The place where one has been taken may leave the light of the screen to the scene that came before.
    static double lit;
    int32_t *light = &number(0x233fdd0); // 0x80 is all of it
    bool free = !game::acts() && !locked() && !cinematic() && standing;
    if (light[0] || hidden || loading() || !(free || (taken_there && now - travelled <= 12))) lit = now;
    if (now - lit > 2.5) light[0] = light[1] = light[2] = light[3] = 0x80, lit = now, say("the light is back");
    // Nor does the door bring the light to who has been taken, in a room that begins by showing who is in it.
    static double dark;
    if (light[0] || hidden || loading() || !taken_there || now - travelled > 12 || now - heard > 1 || !here(theirs) || !theirs.lit || cinematic()) dark = now;
    if (now - dark > 0.3) light[0] = light[1] = light[2] = light[3] = 0x80, dark = now, say("there is light there");
    // Some scenes use the camera that their room has prepared for whoever came near. Who has not come near lacks it, and the
    // scene would wait forever for a camera that nobody moves.
    int32_t &camera = number(0x2382594);
    if (game::acts() == 2 && number(0x2382590) & 0x20 && !(camera & 0x400)) camera |= 0x400, say("the camera of the scene moves here too");
    // Who is taken out of a flight that the other one has finished keeps the pad of the ship, that flies alone at the end,
    // and with it no menu sees the buttons.
    if (number(0x233fbc0) == 5 && !ship::aboard() && number(0x2340f90)) game::call<void>(0x20e3e0, 0), say("the pad of the ship is left");
    if (paused_at >= 0 && (game::menu() || now - paused_at > 0.3)) pause() = 0, paused_at = -1;
    // The jumps of the game say that they load; its doors only change the entrance.
    bool load = flagged(), moved = world_before >= 0 && (world() != world_before || entrance() != entrance_before);
    if (moved || (load && !was_loading)) {
        bool same = now - travelled < 0.3;
        say("way to %d, entrance %d: %s%s%s%s", world(), entrance(), standing ? "standing " : "", following ? "following " : "", same ? "same " : "", load ? "loading" : "");
        if (to_go) to_go();
        bool alone = fallen && friend_up && now - heard < 2 && !lost;
        if (alone) say("continuing after a fall"), fell_at = now, fight_there = false;
        if (fallen) continued_in = world(); else if (continued_in != world()) continued_in = -1;
        fallen = lost = false;
        // Who has seen it all is well where they are: some rooms fail if they are loaded again after their scene.
        if (catching_up) catching_up = following = false, came_back = came_back || alone;
        else if (alone || returning) astray = mine.trip.count != 0, following = false, came_back = alone, returning = false;
        else if (following) following = world() != mine.trip.world || entrance() != aim;
        else if (standing && same && moved && mine.trip.count) mine.trip.world = int16_t(world()), mine.trip.entrance = int16_t(entrance());
        else if ((standing || !load) && !same) { // through a door one goes on foot
            trip_begun = BY_ME;
            Trip to = {mine.trip.count + 1, int16_t(world()), int16_t(entrance())};
            const Trip &other = theirs.trip;
            if (now - heard < 2 && other.count > mine.trip.count)
                to.count = other.count + (other.world == to.world && other.entrance == to.entrance ? 0 : 1);
            mine.trip = to, astray = false, taken_there = false;
            say("trip %u to %d, entrance %d", to.count, to.world, to.entrance);
        } else if (!standing) astray = mine.trip.count && (world() != mine.trip.world || entrance() != mine.trip.entrance);
        if (!same) same_luck(mine.trip.count, uint32_t(world() << 8 | (entrance() & 0xff)));
        if (!same) travelled = now, known_before = false, mine.visited = 0, memset(waiting, 0, sizeof waiting);
    }
    world_before = world(), entrance_before = entrance(), was_loading = load;
    sail();
    static double told;
    if (now - told < 0.03) return;
    told = now;
    mine.kind = STATE, mine.world = int16_t(was_aboard ? -1 : game::world()), mine.room = int16_t(game::room());
    mine.set = uint8_t(number(SET)), mine.kept = uint8_t(world() >= 0 && world() < 20 ? game::call<int>(0x17c680, world(), int(game::room())) : 0);
    mine.lit = number(0x233fdd0) == 0x80 && !hidden, mine.busy = loading(), mine.scene = roams ? 0 : uint8_t(game::acts());
    if (!mine.scene) mine.skip = 0; // the scripts may be waiting for a menu, and do not take it back
    // Which scene it is: the big ones have a number, and the others are of a script. It is said all the time, because
    // each game may get to know it a little later than the other one.
    if (mine.scene & 2 && mine.visited) mine.what = number(0x2382524) > 0 ? 1000 + number(0x2382524) : 1 + main_script;
    wire::send(&mine, sizeof mine);
}

// The keyboard with which the raft gets its name: the first one to accept decides, and it closes for the other one too.
static uint8_t *keyboard() {
    if (number(0x268a420) != 1 || number(0x268a424) != -1) return nullptr; // it is also used for the ships
    for (auto *one = game::at<uint8_t *>(0x2e941c0); one; one = *reinterpret_cast<uint8_t **>(one + 0x30))
        if (*reinterpret_cast<uint8_t **>(one + 8) == game::base() + 0x206a10) return one;
    return nullptr;
}
static void share_name() {
    static bool open, theirs_taken;
    uint8_t *board = keyboard();
    int32_t &closing = number(0x268a468);
    if (board && !open) theirs_taken = false;
    if (board && !closing && now_ - heard < 2 && now_ - name_at < 20) {
        memcpy(&game::at<uint8_t>(0x268a400), name_got.letter, sizeof name_got.letter);
        closing = 1, number(0x268a45c) = 1, theirs_taken = true, name_at = -1e9;
        game::call<void>(0x2e3c70, board);
        say("the name that the other one has given");
    } else if (board && closing && !theirs_taken) {
        theirs_taken = true, name_given.kind = NAME, ++name_given.number;
        memcpy(name_given.letter, &game::at<uint8_t>(0x268a400), sizeof name_given.letter);
        wire::send(&name_given, sizeof name_given, true);
        say("the name is given");
    }
    open = board != nullptr;
}

// The race against Riku of the islands: both run against him, and the first one to come back does it for both.
static void share_race() {
    enum { SORA = 44, RIKU = 48, PLACE = 304, FINISH = 106 }; // how far each one has gone, and the ground where Sora is
    static bool told = true, brought; // until the script has begun, there is nothing to tell
    int32_t *its = notes();
    if (game::world() != 1 || game::room() != 2 || number(0x2382524) != 3 || !game::scene() || !game::alive(game::member(0))) { told = true, brought = false; return; }
    if (!its[SORA] && game::member(0)->flags & 0x40) told = brought = false; // running
    if (its[SORA] >= 2 && !told) {
        told = true, race_mine.kind = RACE, race_mine.lost = its[RIKU] == 2, ++race_mine.number;
        wire::send(&race_mine, sizeof race_mine, true);
        say("the race is over, %s", race_mine.lost ? "lost" : "won");
    }
    game::Actor *sora = game::member(0);
    if ((told && !brought) || now_ - race_at > 8 || its[SORA] > 1 || !game::alive(sora)) return;
    its[SORA] = 1, its[PLACE] = FINISH;
    if (brought) return;
    told = brought = true;
    if (race_got.lost) its[RIKU] = 2;
    else if (its[RIKU] == 2) {
        its[RIKU] = 1;
        auto &line = game::at<int32_t>(0x23902d0 + LINE); // it already waits for the one who has lost
        if (line >= 628 && line <= 632) line = 458;
    }
    sora->x = -3144, sora->y = -200, sora->z = 1663;
    say("the other one has finished the race");
}

// And nobody can be brought while the room is being left, or in a scene.
static double to_open = -1e9; // what opened the fight is to be done again before anybody comes
static bool nobody_comes() {
    return came_back || now_ - to_open < 20 || now_ - starting_over < 60 || loading() || !standing || number(0x22ec0ac) || now_ - came_in < 0.5 || acting();
}
// The fight that goes on there cannot be begun from here: it is begun again by both.
static bool opened_here() {
    const bool walked = opening.what == PATH;
    return opening.what && (walked ? opening.way.world : opening.start.world) == game::world() && (walked ? opening.way.room : opening.start.room) == game::room();
}
static void as_there() {
    // The fights before this one may have left Sora alone, and the room has begun with all of them.
    for (int slot = 1; slot < 3; ++slot) {
        const uint8_t there = their_story.party[slot];
        if (there != 0xff || game::party()[slot] == 0xff) continue;
        if (game::Actor *one = game::member(slot); game::alive(one)) game::call<void>(0x2922f0, one), game::call<void>(0x292390, one);
        game::party()[slot] = there, say("place %d of the party stays empty", slot);
    }
    take_story(their_story);
}
static bool open_again() {
    const bool walked = opening.what == PATH;
    if (!opened_here()) return false;
    if (walked) {
        path = opening.way, armed = !acting(), armed_at = now_, brought_near = false;
        if (own_scene && !path.count && path.which == own_scene) as_there();
    }
    else asked = opening.start, pending = true, pending_since = now_;
    to_open = now_ - 17, say("what opened the fight, again"); // the scene is about to begin, and it brings its own
    return true;
}
// What the script asked was in the middle of the fight before this one, and here it does not ask it: the scene itself.
static bool its_own_scene() {
    if (!opened_here() || opening.what != PATH || opening.scene <= 0 || opening.scene > 99) return false;
    path = opening.way, path.which = uint8_t(opening.scene), path.count = 0, path.mark = 0;
    own_scene = opening.scene;
    armed = true, armed_at = now_, to_open = now_ - 17;
    as_there();
    say("the scene that opened the fight, %d, by itself", opening.scene);
    return true;
}
static void both_again() {
    again_mine = {AGAIN, again_mine.number + 1, int16_t(game::world()), int16_t(game::room())};
    wire::send(&again_mine, sizeof again_mine, true), say("the story has gone back");
    starting_over = now_, gone_to_it = false;
    fell_at = to_open = -1e9;
}
// The other one has continued in a part of the story that is already behind us.
static void go_back() {
    // The story may be the same before a fight and in it, when it is someone in the room who begins it.
    static double without_boss, rejoined = -1e9;
    static double before;
    double passed = now_ - before;
    before = now_;
    if (starting_over >= 0) {
        if (theirs.busy) gone_to_it = true;
        if (now_ - heard > 2 || (gone_to_it && !theirs.busy && here(theirs))) starting_over = -1e9;
    }
    if (came_back && standing && !loading()) {
        // What a scene leaves is only known at its end, and there may be another one right behind.
        static double calm_there, waiting_since, won_since;
        if (now_ - waiting_since > 200) waiting_since = 0;
        if (now_ - heard > 2 || theirs.scene || theirs.busy) {
            calm_there = now_;
            if (!waiting_since && now_ - heard < 2 && story_asked < 0) waiting_since = now_, tell("Esperando a %s", "Waiting for %s");
        }
        if (story_asked < 0 && now_ - calm_there < 2) {
        } else if (story_asked < 0) {
            waiting_since = 0;
            Story ask = my_story(true);
            story_asked = now_, story_here = false, wire::send(&ask, sizeof ask, true), say("how is the story there?");
        } else if (story_here || now_ - story_asked > 5) {
            const Story &there = their_story, here_ = my_story(false);
            story_asked = -1e9;
            fight_there = story_here && !there.down && there.fights;
            bool same = !memcmp(there.story, here_.story, STORY_SIZE) && !memcmp(there.rooms, here_.rooms, ROOMS_SIZE);
            bool halfway = story_here && !there.down && !same && there.world == fell_world && there.room == fell_room && !memcmp(there.story, story_then, STORY_SIZE);
            // They have just won, and the scene of the end has not begun yet.
            if (!halfway || there.fights) won_since = 0;
            else if (!won_since) won_since = now_;
            if (won_since && now_ - won_since < 25) { calm_there = now_ - 1; return; }
            came_back = false, won_since = 0;
            if (!story_here || there.down) say("nobody stands there");
            else if (halfway && there.fights && here(theirs)) {
                // What opened the fight is done again here, and nobody sees the scene twice. If it does not bring the same
                // one, because the fight is already further on, both begin again.
                if (opened_here()) back_at = to_open = now_, notes_asked = false, without_boss = 0, rejoined = now_, say("the fight goes on here: it is opened again");
                else both_again();
            } else {
                back_at = now_, notes_asked = false, without_boss = 0, rejoined = now_;
                // The game has also brought back who was in the party then. They come with the next room.
                bool all_real = true;
                for (uint8_t one : there.party) all_real = all_real && (one < 9 || one == 0xff);
                if (!here(theirs) && all_real && there.party[0] == game::party()[0]) memcpy(game::party(), there.party, 4);
                // From another room one goes to the fight first, and there it is seen if it can be joined.
                if (!same && !(halfway && there.fights)) {
                    take_story(there), say("the story is as it is there");
                    if (here(theirs)) catching_up = true, jump(10, {0, int16_t(game::world()), int16_t(entrance())});
                } else if (!same && memcmp(came_there.story, here_.story, STORY_SIZE)) {
                    // The game may have gone back further than the room of the fight. It begins with the story that the other
                    // one had on coming in: with an older one, that room would have something else.
                    memcpy(&game::at<uint8_t>(STORY_FROM), came_there.story, STORY_SIZE), memcpy(&game::at<uint8_t>(ROOMS_FROM), came_there.rooms, ROOMS_SIZE);
                    say("the story is as it was there on coming in");
                }
            }
        }
    }
    if (opening.what && !opening.scene && acting() && number(0x2382524) > 0 && opened_here()) opening.scene = number(0x2382524);
    if (now_ - rejoined < 120) {
        bool free = now_ - heard < 2 && here(theirs) && standing && !loading() && !game::scene() && !theirs.scene && !theirs.busy;
        without_boss = free && missing_boss && missing_boss() ? without_boss + (passed < 0.5 ? passed : 0) : 0;
        static double opened;
        if (without_boss > 2.5 && opened != rejoined) opened = rejoined, open_again();
        static double by_itself;
        if (without_boss > 4 && by_itself != rejoined) by_itself = rejoined, its_own_scene();
        if (without_boss > (by_itself == rejoined && opening.scene ? 7 : 5)) rejoined = back_at = -1e9, both_again();
    }
    // The scripts of the room begin again for who comes back to a fight that goes on: they take what is counted from
    // the other one, once they have put their own at the beginning.
    if (back_at >= 0 && now_ - back_at > 1) {
        bool with = now_ - heard < 2 && here(theirs) && standing && !loading() && !game::scene() && !theirs.scene;
        if (now_ - back_at > 120) back_at = -1e9;
        else if (with && !notes_asked) {
            Missed ask = {MISSED, int16_t(game::world()), int16_t(game::room())};
            notes_asked = true, wire::send(&ask, sizeof ask, true), say("what has happened meanwhile?");
        }
    }
    if (now_ - again_at > 60 || again_got.world != game::world() || again_got.room != game::room()) return;
    if (!standing || loading() || game::scene() || game::menu() || number(0x233fbc0) != 5 || number(0x22ec0ac)) return;
    again_at = -1e9, returning = true, say("going back with the other one");
    tell("%s vuelve a empezar", "%s starts again");
    number(0x22ec0b0) = CONTINUE, number(0x22ec0ac) = 2;
}

// Each room keeps a number that says who is in it, and its scripts look at it. Some doors of the story say that number
// themselves on going through, and only the one who goes through has it: the other one writes it down before coming in.
static int set_room = -1, set_world, set_kept;
static void same_set(int where) {
    if (where != world() || theirs.world != where || theirs.busy > 1 || theirs.room < 0) return;
    if (game::call<int>(0x17c680, where, int(theirs.room)) == theirs.set) return;
    say("room %d has in it what is %d there", theirs.room, theirs.set);
    game::call<void>(0x17cb10, where, int(theirs.room), int(theirs.set));
    if (theirs.kept != theirs.set) set_room = theirs.room, set_world = where, set_kept = theirs.kept; // only for this once
}
static void set_back() {
    if (set_room < 0 || following || !standing || loading() || now_ - travelled < 1) return;
    game::call<void>(0x17cb10, set_world, set_room, set_kept), set_room = -1;
}

static double apart_since;
static void share_woods() {
    static Woods told;
    static double apart;
    if (game::world() != WOODS) woods_told = false;
    if (game::world() != WOODS || now_ - heard > 2) { told.kind = 0; return; }
    if (loading() || !standing) { told.kind = 0, apart = now_; return; }
    Woods now = {TOLD, int16_t(game::room())};
    memcpy(now.marks, &game::at<uint8_t>(WOODS_FROM), WOODS_SIZE);
    if (told.kind != now.kind || told.room != now.room || memcmp(told.marks, now.marks, WOODS_SIZE)) told = now, wire::send(&told, sizeof told, true);
    const bool after = trip_begun == BY_THE_OTHER || (trip_begun == BY_NOBODY && !wire::host);
    if (!after || !woods_told || !here(theirs) || woods_there.room != now.room || armed || game::scene() || theirs.scene || theirs.busy || !memcmp(woods_there.marks, now.marks, WOODS_SIZE)) apart = now_;
    if (now_ - apart < 1.5) return;
    memcpy(&game::at<uint8_t>(WOODS_FROM), woods_there.marks, WOODS_SIZE), apart = now_;
    say("the marks of the woods are as they are there");
}
static void follow() {
    look_who_is_here();
    set_back();
    if (story_wanted) {
        Story mine_ = my_story(false);
        story_wanted = false, wire::send(&came_with, sizeof came_with, true), wire::send(&mine_, sizeof mine_, true);
    }
    go_back();
    share_name();
    share_race();
    share_woods();
    share_carrots();
    share_swing();
    share_courses();
    share_pot();
    const Trip &to = theirs.trip;
    if (came_back && now_ - heard < 2) { apart_since = now_; return; } // first, how the story is
    if (now_ - heard > 2 || to.count < mine.trip.count || !to.count) { apart_since = now_; return; }
    // In the same world and after the same trips, but each one in a room: the one who has been taken there goes again.
    bool apart = to.count == mine.trip.count && standing && theirs.world == game::world() && !here(theirs) && !theirs.busy && !loading() && !(theirs.scene & 2) &&
        (taken_there || (!wire::host && !astray));
    if (!apart) apart_since = now_;
    // Both have landed in the same place, one a little before: who is there already does not come in again.
    if (astray && standing && !loading() && to.count > mine.trip.count && to.world == world() && to.entrance == entrance()) {
        mine.trip = to, astray = false, apart_since = now_, say("already there, trip %u", to.count);
        return;
    }
    bool back = astray && standing && !here(theirs);
    if (astray && standing && !back && !theirs.busy) astray = false;
    bool lost = now_ - apart_since > 4;
    if (!back && !lost && to.count == mine.trip.count && (wire::host || (to.world == mine.trip.world && to.entrance == mine.trip.entrance))) return;
    // Both have begun in the same place, as in a new game: nobody has to go anywhere.
    if (!mine.trip.count && here(theirs) && !loading() && to.world == world() && to.entrance == entrance()) { mine.trip = to; return; }
    if (to.world < SHIP || to.world > 16 || to.entrance < 0) { mine.trip = to; return; }
    if (loading() || game::scene() || game::menu() || number(0x233fbc0) != 5 || number(0x22ec0ac)) return;
    // The end of a scene often goes to another place by itself: then both make the same trip, one a little later.
    if (now_ - scene_seen < 2.5) return;
    mine.trip = to, following = true, trip_begun = BY_THE_OTHER, astray = false, travelled = now_;
    taken_there = true;
    Trip way = to;
    if (to.world != SHIP) way.entrance = int16_t(door_for(to));
    apart_since = now_;
    say("following to %d, entrance %d%s", way.world, way.entrance, lost ? ", to the same room" : "");
    if (to.world != SHIP) same_set(to.world);
    jump(to.world == SHIP ? 6 : 10, way);
}

// Whoever is spoken to may have been pushed in one of the two games, and the scene would look for them in another place.
static game::Actor *spoken_to(int32_t who) { return who >> 16 == 2 ? game::find(uint32_t(who)) : nullptr; }
// Pooh walks to whoever looks at him, until he gets there: in both games to the same one, who was first.
enum { WITH_POOH = 5 };
static struct { bool by_there; double at; float to[3]; int which, level; } led;
static bool follows(int which, int32_t who) {
    enum { WHAT_POOH_DOES = 0x80 / 4, IN_THE_SWING = 3 };
    return game::world() == WOODS && game::room() == WITH_POOH && !resident && which < ONE_SET && who == 0x20000 && notes()[WHAT_POOH_DOES] != IN_THE_SWING;
}
static void leads(int which, Script one) {
    const game::Actor *sora = game::member(0), *pooh = game::find(uint32_t(one[WHO]));
    if (led.by_there && now_ - led.at < 0.5) return; // it is the walk of the other one that has begun
    if (!pooh || !game::alive(sora) || now_ - heard > 2) return;
    led.by_there = false, led.at = now_;
    Touch word = {TOUCH, uint8_t(which), BY_LOOKING, uint8_t(one[LEVEL]), int16_t(game::world()), int16_t(game::room()), one[WHO], one[LINE], {}, {pooh->x, pooh->y, pooh->z}};
    const float to[3] = {sora->x, sora->y, sora->z};
    memcpy(word.blow, to, sizeof to);
    wire::send(&word, sizeof word, true);
}
// Something outside the scripts (touching, talking, entering a place) has started one of them.
static void started() {
    if (!known_before) return;
    for (int i = 0; i < ALL_SCRIPTS; ++i) {
        if (!exists(i)) continue;
        Script one = script(i);
        if (one[LEVEL] >= level_before[i] || one[LINE] == line_before[i]) continue;
        // Near something that can be examined, its script is started in each frame, to look at the buttons.
        near_level[i] = one[STARTS + BY_BEING_NEAR * 4] && one[STARTS + BY_BEING_NEAR * 4] == one[LINE] ? uint8_t(one[LEVEL]) : 0;
        if (near_level[i]) looked_at[i] = frame_;
        for (int from = 3; from < 9; ++from) if (one[STARTS + from * 4] == one[LINE]) {
            start = {START, start.number + 1, int16_t(game::world()), int16_t(game::room()), uint8_t(i), uint8_t(from), uint8_t(one[LEVEL]), one[WHO], one[LINE], {}};
            if (const game::Actor *them = spoken_to(one[WHO])) start.spot[0] = them->x, start.spot[1] = them->y, start.spot[2] = them->z;
            if (from == BY_LOOKING && follows(i, one[WHO])) { leads(i, one); break; }
            if (from == BY_A_BLOW && now_ - heard < 2 && !acting() && uint32_t(one[WHO]) >> 16 == 4) {
                Touch word = {TOUCH, uint8_t(i), uint8_t(from), uint8_t(one[LEVEL]), start.world, start.room, one[WHO], one[LINE], {one[BLOW_AT], one[BLOW_AT + 4], one[BLOW_AT + 8]}, {}};
                wire::send(&word, sizeof word, true), hit_here = now_, say("%x answers to a blow", word.who);
            }
            same_luck(start.number << 8 | start.which, uint32_t(start.line));
            started_at = now_, main_script = i, memcpy(notes_kept, notes_before, sizeof notes_kept);
            break;
        }
    }
}
static void remember() {
    for (int i = 0; i < ALL_SCRIPTS; ++i) if (exists(i)) line_before[i] = script(i)[LINE], level_before[i] = script(i)[LEVEL];
    known_before = true;
}
static bool begin(const Start &what);
static void touch() {
    for (int i = 0; i < touched; ++i) {
        const Touch it = touches[i];
        bool walks = it.from == BY_LOOKING && follows(it.which, it.who);
        bool same = it.world == game::world() && it.room == game::room() && exists(it.which) && (it.from == BY_A_BLOW || walks) && script(it.which)[WHO] == it.who;
        if (walks && same && !led.by_there && wire::host && now_ - led.at < 1.5) walks = same = false; // both at once: the host is first
        bool first = true;
        for (int k = 0; k < i; ++k) first = first && touches[k].which != it.which;
        bool busy = walks && same && script(it.which)[LEVEL] <= it.level;
        if (same && !busy && !acting() && !loading() && now_ - touched_at[i] < 8 && (!first || script(it.which)[LEVEL] <= it.level)) continue;
        if (same && !acting() && !loading() && now_ - touched_at[i] < 8) {
            if (walks) {
                game::Actor *pooh = game::find(uint32_t(it.who));
                if (pooh) pooh->x = it.spot[0], pooh->y = it.spot[1], pooh->z = it.spot[2];
                led = {true, now_, {}, it.which, it.level}, memcpy(led.to, it.blow, sizeof led.to);
            } else for (int k = 0; k < 3; ++k) script(it.which)[BLOW_AT + k * 4] = it.blow[k];
            if (!busy) begin({START, 0, it.world, it.room, it.which, it.from, it.level, it.who, it.line, {}});
        }
        for (int k = i + 1; k < touched; ++k) touches[k - 1] = touches[k], touched_at[k - 1] = touched_at[k];
        --touched, --i;
    }
}
static bool begin(const Start &what) {
    Script one = script(what.which);
    if (!exists(what.which) || what.from > BY_BEING_NEAR || one[WHO] != what.who || one[STARTS + what.from * 4] != what.line)
        return say("that scene is not in this room: script %d of %x, from %d, line %d; here of %x, line %d", what.which, what.who, what.from, what.line, one[WHO], what.from > BY_BEING_NEAR ? 0 : one[STARTS + what.from * 4]), false;
    if (what.number) if (game::Actor *them = spoken_to(what.who); them && (what.spot[0] || what.spot[2])) them->x = what.spot[0], them->y = what.spot[1], them->z = what.spot[2];
    int32_t top = one[0x194];
    if (top < -1 || top > 60) return false;
    one[0x194] = top + 2, one[0x19c + top * 4] = what.level, one[0x1a0 + top * 4] = what.which % ONE_SET;
    reinterpret_cast<int (*)(void *, int)>(game::base() + 0x1a0af0)(one.at, what.from);
    if (what.number) main_script = what.which, same_luck(what.number << 8 | what.which, uint32_t(what.line));
    if (what.from == BY_A_BLOW && !what.number) hit_there = now_;
    if (what.from != BY_BEING_NEAR || !brought_near) say("%s of the other one: script %d, line %d", what.number ? "the scene" : what.from == BY_BEING_NEAR ? "being near" : "a blow", what.which, what.line);
    return true;
}

// The texts of a scene stop in each page until somebody presses the button. Each game counts the pages that it has
// left behind, and the one that is behind turns its own: so either of the two may do it, and nobody is left waiting.
static bool shared; // the other one has been in this scene too
static void write_text(uint8_t *text, uint8_t *how) {
    int count = *reinterpret_cast<uint16_t *>(text + 4);
    auto *stop = reinterpret_cast<uint32_t *>(text + 0x1e14);
    uint32_t before[16];
    if (count > 16) count = 16;
    memcpy(before, stop, count * 4);
    bool scene = game::acts() & 2, asks = text[0x10] || *reinterpret_cast<void **>(how + 0x38);
    int buttons = number(0x298ca98);
    bool same = scene && now_ - heard < 2 && here(theirs) && mine.what && theirs.what == mine.what;
    if (same && theirs.scene & 2) shared = true;
    if (same && shared && !asks && int16_t(theirs.pages - mine.pages) > 0) // also when the other one has just finished
        number(0x298ca98) |= 1;
    game::call<void>(0x1744d0, text, how);
    number(0x298ca98) = buttons;
    if (scene) for (int i = 0; i < count; ++i) if (before[i] && !stop[i]) ++mine.pages;
}
static bool visited(const State &who, int32_t line) {
    for (int i = 0; i < who.visited && i < 24; ++i) if (who.line[i] == line) return true;
    return false;
}
// Many scenes are not started by anything: a script asks in each frame if Sora is in some place, or on something, until
// the answer is yes. So it is remembered how each script stops waiting: what it answers to each of its questions in that
// frame. When a scene comes of it, that is told to the other game, whose script is asking the same, and answers the same.
typedef uint64_t (*Step)(Script, int64_t);
static Step *steps() { return &game::at<Step>(0x4e5db0); } // one for each kind of instruction
enum { UNLESS = 3, BYTE = 12, CALL = 24, MARK = 31, ASK = 0x58, DRAW = 0x44, LOAD_SCENE = 0x7e };
static Step call_, unless_, byte_, mark_;
enum { FIRST_MARK = 0x6c00, LAST_MARK = 0x8780 };
static const uint32_t STORY = 0x80000000; // in the place of the line: how far the story is, that must be the same in both
static int at_step;
static float lent[3];

static int number_of(Script one) {
    intptr_t from = one.at - (game::base() + 0x2382ad0);
    if (from >= 0 && from < ONE_SET * 0x360) return int(from / 0x360);
    from = one.at - (game::base() + 0x23902d0);
    return resident && from >= 0 && from < ONE_SET * 0x360 ? ONE_SET + int(from / 0x360) : -1;
}
// In the wood some look only between one jump of Tigger and the next.
static double each_time() { return game::world() == WOODS ? 3 : 0.25; }
static void look_at(Waiting &one) {
    if (one.now.frame != frame_) return;
    int from = int(one.now.step[0].line);
    if (from != one.from || now_ - one.last > each_time()) one.from = from, one.since = now_;
    one.last = now_;
    // It goes on asking: this may be the last turn. Of what can be examined, any turn may be: the button may come at once.
    int which = int(&one - waiting);
    if (looked_at[which] == frame_ || now_ - one.since > 0.5) one.out = one.now, one.left = now_;
}
// What a script has got: it is written down, or it is what the other one got.
static void turn(int which, int line, int32_t &value) {
    Waiting &its = waiting[which];
    if (lending && which == path.which && at_step >= 0 && at_step < path.count && !(line & STORY)) {
        while (at_step < path.count - 1 && path.step[at_step].line & STORY) ++at_step;
        bool ready = at_step || path.near_ || (its.from == int(path.step[0].line) && now_ - its.last < each_time() && now_ - its.since > 0.5);
        if (ready && int(path.step[at_step].line) == line) {
            value = path.step[at_step++].value;
            if (at_step == path.count) armed = false;
        } else at_step = -1; // in another place: again in the next frame
    }
    if (its.now.frame != frame_) its.now.frame = frame_, its.now.count = 0;
    if (its.now.count < 64) its.now.step[its.now.count++] = {uint32_t(line), value};
}
static bool among_carrots() {
    return game::world() == WOODS && game::room() == 2 && !resident && now_ - heard < 2 && here(theirs) && game::at<uint8_t>(WOODS_FROM + 0x1b);
}
static void stop_tigger(int line, int32_t &value) {
    enum { BELOW = 279, X = 288, Z = 297, FALLING = 301, HOW = 328 };
    static bool pushed; // it is what the other one has done
    if (line == BELOW) pushed = now_ - caught_there < 2;
    if (line == BELOW || line == X || line == Z || line == FALLING) {
        if (pushed) value = 1;
        if (line == FALLING && value) caught_there = -1e9, caught_too = pushed, caught_at = now_;
    } else if (line == HOW && caught_too) value = caught.plain;
    else if (line == HOW) {
        const game::Actor *sora = game::member(0);
        Caught word = {TOLD, uint8_t(value != 0), 0, {}};
        if (game::alive(sora)) word.spot[0] = sora->x, word.spot[1] = sora->y, word.spot[2] = sora->z;
        caught_at = now_, wire::send(&word, sizeof word, true), say("Tigger is stopped");
    }
}
// He leaves from the head of who has stopped him, and only that one feels it.
static bool stopped_there(Script one, int which, int64_t what) {
    if (!caught_too || !among_carrots()) return false;
    if (now_ - caught_at > 3) { caught_too = false; return false; }
    if (which == 4 && what == 0x17a && one[LINE] >= 229 && one[LINE] <= 232) { one[LINE] = 268, --one[0x194]; return true; }
    return false;
}
static void leaves_from(int which, int line, int64_t what, int32_t &value) {
    if (caught_too && which == 6 && line >= 2408 && line <= 2422 && what >= 0x11c && what <= 0x11e && among_carrots()) value = int32_t(caught.spot[what - 0x11c]);
}
static void share_carrots() {
    enum { STOPS = 0x28, LEFT = 0x30 };
    static Carrots told;
    if (!among_carrots()) { told.kind = carrots_there.kind = 0, caught_there = -1e9, caught_too = false, uneven_since = now_; return; }
    int32_t *its = notes();
    Carrots now = {TOLD, uint8_t(its[STOPS]), uint8_t(its[LEFT])};
    if (wire::host) {
        if (memcmp(&told, &now, sizeof now)) told = now, wire::send(&told, sizeof told, true);
        return;
    }
    if (carrots_there.kind != TOLD || (carrots_there.stops == now.stops && carrots_there.left == now.left)) uneven_since = now_;
    if (now_ - uneven_since < 1.5) return;
    its[STOPS] = carrots_there.stops, its[LEFT] = carrots_there.left, uneven_since = now_;
    say("the carrots are counted as there: %d stops, %d left", carrots_there.stops, carrots_there.left);
}
// The swing: each push waits for the button, and is worth more or less by its moment. The one of either is of both.
static struct { bool known; int worth; } agreed[6];
enum { SWINGS = 0x44, STAGE = 0x48, WAITS = 0x4c, WORTH = 0x64, WAIT_BUTTON = 0xad, PUSH = 0x400, ADVICE = 3, READ = 9, BADLY = 10 }; // before the first push, how it is done is explained
static bool in_the_swing() { return game::world() == WOODS && game::room() == WITH_POOH && !resident && now_ - heard < 2 && here(theirs) && (notes()[SWINGS] == 1 || notes()[SWINGS] == 2); }
static bool pushed_there(int which, int64_t what) {
    if ((which && which != ADVICE) || what != WAIT_BUTTON || now_ - push_at > 6 || !in_the_swing()) return false;
    if (which == ADVICE || push_there.stage == READ) return which == ADVICE && push_there.stage == READ && (push_at = -1e9, true);
    int32_t *its = notes();
    if (push_there.stage == BADLY) return its[SWINGS] == 1 && !its[WAITS] && (push_at = -1e9, true); // too soon: it goes down
    if (its[SWINGS] != 1 || its[WAITS] != 1 || its[STAGE] != push_there.stage || push_there.stage > 5) return false;
    agreed[push_there.stage] = {true, push_there.worth}, push_at = -1e9;
    say("the other one pushes the swing: %d, worth %d", push_there.stage, push_there.worth);
    return true;
}
static void pushes(int which, int64_t what, int32_t button) {
    static uint32_t number;
    int32_t *its = notes();
    if (which == ADVICE && what == WAIT_BUTTON && button == PUSH && in_the_swing()) {
        Push word = {TOLD, READ, 0, {++number, 0}};
        wire::send(&word, sizeof word, true);
        return;
    }
    if (which || what != WAIT_BUTTON || button != PUSH || !in_the_swing() || its[SWINGS] != 1 || (its[WAITS] && its[WAITS] != 1) || its[STAGE] < 0 || its[STAGE] > 5) return;
    Push word = {TOLD, its[WAITS] ? uint8_t(its[STAGE]) : uint8_t(BADLY), int16_t(its[STAGE] >= 2 && its[STAGE] <= 4 ? its[WORTH + 4 * (its[STAGE] - 2)] : 0), {++number, 0}};
    wire::send(&word, sizeof word, true), say("a push to the swing: %d, worth %d", word.stage, word.worth);
}
static void share_swing() {
    static Swing told;
    static double uneven;
    if (!in_the_swing()) { memset(agreed, 0, sizeof agreed), told.kind = swing_there.kind = 0, uneven = now_; return; }
    int32_t *its = notes();
    if (wire::host) {
        if (now_ - push_at > 2.5 && now_ - push_at < 6 && push_there.stage == 4 && its[SWINGS] == 1 && its[STAGE] < 5) // there it has ended
            agreed[4] = {true, push_there.worth}, its[STAGE] = 5, push_at = -1e9, say("the swing ends as there");
        Swing now = {TOLD, uint8_t(its[STAGE]), uint8_t(its[SWINGS] == 2), 0, {its[WORTH], its[WORTH + 4], its[WORTH + 8]}, 0};
        if (memcmp(&now, &told, sizeof now)) told = now, wire::send(&told, sizeof told, true);
    } else {
        if (swing_there.kind != TOLD || its[SWINGS] == 2 || swing_there.stage == its[STAGE]) uneven = now_;
        if (now_ - uneven > 1.5) {
            say("the swing is as there: %d, here %d", swing_there.stage, its[STAGE]);
            if (swing_there.stage == 5) for (int i = 0; i < 3; ++i) agreed[i + 2] = {true, swing_there.worth[i]};
            its[STAGE] = swing_there.stage, uneven = now_;
        }
    }
    int stage = push_there.stage;
    if (now_ - push_at < 6 && stage < 6 && (its[STAGE] > stage || (its[STAGE] == stage && its[WAITS] == 2))) { // both at once
        if (!wire::host) agreed[stage] = {true, push_there.worth};
        push_at = -1e9;
    }
    for (int i = 2; i < 5; ++i) if (agreed[i].known && (its[STAGE] > i || its[SWINGS] == 2 || its[WAITS] == 2)) its[WORTH + 4 * (i - 2)] = agreed[i].worth;
}
static bool on_the_stumps() { return game::world() == WOODS && game::room() == 7 && !resident && notes()[0x38] == 1; }
static bool at_the_end; // its script is being told that Sora is on the last stump
enum { THE_NEXT = 0x34 };
static int courses_done() { // of the three
    int how = game::at<uint16_t>(WOODS_FROM + 0x28);
    return how < 2 ? 0 : how > 2 ? 3 : std::clamp(int(notes()[THE_NEXT]) - 1, 0, 2);
}
static void share_courses() {
    enum { WITH_TIGGER = 7, GOING = 0x38, STUMP = 0x3c, TWICE = 0x40, LAST = 6 };
    static int before = -1;
    static double begun;
    int32_t *its = notes();
    if (game::world() != WOODS || game::room() != WITH_TIGGER || resident || now_ - heard > 2 || !here(theirs) || loading()) { before = -1, at_the_end = false; return; }
    int done = courses_done();
    if (at_the_end) {
        if (done > course_there.which || now_ - begun > 5) at_the_end = false, before = done, say("ended here too: %d", done);
        else if (its[GOING] == 1) its[STUMP] = LAST, its[TWICE] = 1;
        return;
    }
    if (before >= 0 && done == before + 1) {
        Course word = {TOLD, uint8_t(before), {}};
        wire::send(&word, sizeof word, true), say("the stumps %d are done", before);
    }
    before = done;
    if (now_ - course_at < 60 && course_there.which == done && !acting() && its[GOING] != 1) { // it had fallen: only what ending them leaves done
        if (done < 2) its[THE_NEXT] = done + 2;
        else game::at<uint16_t>(WOODS_FROM + 0x28) = 3;
        its[0x44] = 0, before = done + 1, course_at = -1e9, say("the other one has ended the stumps %d, and here it had fallen", done);
        return;
    }
    if (now_ - course_at < 60 && course_there.which == done && !acting()) at_the_end = true, begun = now_, course_at = -1e9, say("the other one has ended the stumps %d", done);
}
static void share_pot() {
    enum { GOING = 0x38, JUMPS = 0x18, BROKEN = 20 };
    static int before;
    static double more_there;
    int32_t *its = notes();
    uint16_t &how = game::at<uint16_t>(WOODS_FROM + 0x28);
    if (game::world() != WOODS || game::room() != 7 || resident || now_ - heard > 2 || !here(theirs) || loading() || how != 3) { jumped_there = 0, before = its[JUMPS], more_there = now_; return; }
    if (its[GOING] == 1) {
        if (its[JUMPS] > before && now_ - hit_there < 5 && hit_here < hit_there - 1) its[JUMPS] = before; // as many as where it has been hit: how high it was counts
        if (its[JUMPS] > before) {
            Course word = {TOLD, POT, {uint8_t(std::min(its[JUMPS], int(BROKEN)))}};
            wire::send(&word, sizeof word, true), say("nuts: %d", its[JUMPS]);
        }
        if (jumped_there > its[JUMPS]) its[JUMPS] = jumped_there, say("nuts, as there: %d", its[JUMPS]);
    }
    jumped_there = 0, before = its[JUMPS];
    // Whoever had fallen has it done as well.
    uint16_t there = woods_told && woods_there.room == 7 ? *reinterpret_cast<const uint16_t *>(woods_there.marks + 0x28) : 0;
    if (there < 4 || acting()) more_there = now_;
    if (now_ - more_there < 0.5) return;
    if (its[GOING] == 1) its[JUMPS] = BROKEN;
    else how = 4;
    more_there = now_, say("the nuts are done there");
}
static void seems_at_the_end(int which, int64_t what, int32_t &value) {
    if (!at_the_end || which) return;
    if (what == 0x11c) value = -1100;
    else if (what == 0x11d) value = -450;
    else if (what == 0x11e) value = -700;
    else if (what == 0x1b6) value = 1;
    else if (what == 0x17b) value = 0; // what is under the feet
}
static uint64_t unless(Script one, int64_t where) {
    int which = number_of(one), depth = one[0x194];
    if (which >= 0 && depth >= 0 && depth < 64) turn(which, one[LINE], one[0x198 + depth * 4]);
    if (!which && depth >= 0 && depth < 64 && among_carrots()) stop_tigger(one[LINE], one[0x198 + depth * 4]);
    return unless_(one, where);
}
static uint64_t byte(Script one, int64_t which_one) {
    uint64_t result = byte_(one, which_one);
    int which = number_of(one), depth = one[0x194];
    if (which >= 0 && which_one >= 0xb00 && which_one < 0xc80 && depth >= 0 && depth < 64) turn(which, int(STORY | uint32_t(which_one)), one[0x198 + depth * 4]);
    return result;
}
static bool same_story() {
    for (int i = 0; i < path.count; ++i)
        if (path.step[i].line & STORY && uint8_t(path.step[i].value) != game::at<uint8_t>(0x2de9f60 + (path.step[i].line & 0xffff) - 0x200)) return false;
    return true;
}
static void tell_way(int which, int mark = 0) {
    const Waiting &its = waiting[which];
    if (!mark && (on_the_stumps() || (game::world() == WOODS && game::room() == 7 && notes()[0x38] == 3))) return; // it falls alone
    if (mark && now_ - heard < 2 && !lending && (!its.out.count || now_ - its.left > 6 || told_way == its.left)) { // it is not known how
        taken.kind = PATH, ++taken.number, taken.world = int16_t(game::world()), taken.room = int16_t(game::room());
        taken.which = 0, taken.count = 0, taken.mark = uint16_t(mark), taken.set = marked(mark);
        wire::send(&taken, sizeof taken, true);
        return say("mark %x is %d", mark, taken.set);
    }
    if (now_ - heard > 2 || lending || (!mark && now_ - armed_at < 5) || !its.out.count || now_ - its.left > 6 || told_way == its.left) return;
    if (start.which == which && now_ - started_at < 6) return; // that is told in another way
    if (!mark && now_ - came_in < (!which && its.out.count == 1 ? 15 : walked > 4 ? 0 : 3)) return; // what a room does with whoever comes in, each one sees it when coming in
    told_way = its.left;
    taken.kind = PATH, taken.mark = 0, taken.set = settled, ++taken.number, taken.world = int16_t(game::world()), taken.room = int16_t(game::room());
    taken.which = uint8_t(which), taken.count = uint8_t(its.out.count), taken.level = script(which)[LEVEL] == near_level[which] ? near_level[which] : 0, taken.near_ = taken.level != 0, taken.mark = uint16_t(mark), taken.set = mark ? marked(mark) : settled;
    memcpy(taken.step, its.out.step, sizeof taken.step);
    if (!mark) send_notes(notes_before), opens(taken);
    wire::send(&taken, sizeof taken, true);
    if (mark) say("mark %x is %d: script %d, from line %d, %d questions", mark, taken.set, which, its.out.step[0].line, its.out.count);
    else say("a scene comes: script %d, from line %d, %d questions", which, its.out.step[0].line, its.out.count);
}
// A script that was asking has seen something done, and writes it down without any scene.
// Some write a mark down and take it back in the same frame, all the time: that is nothing done.
static struct { int which, mark; bool before; } marks_now[8];
static int marks_count;
static uint64_t mark(Script one, int64_t which_one) {
    int which = number_of(one);
    bool ours = which >= 0 && which_one >= FIRST_MARK && which_one < LAST_MARK && !acting(), before = ours && marked(int(which_one));
    uint64_t result = mark_(one, which_one);
    if (ours && before != marked(int(which_one))) {
        int i = 0;
        while (i < marks_count && marks_now[i].mark != int(which_one)) ++i;
        if (i == marks_count && i < 8) marks_now[marks_count++] = {which, int(which_one), before};
    }
    return result;
}
// In a scene that is skipped, a script may still want to move the face, or whatever it is, of who has already left. The game
// closes, also without the mod. These are the calls that do not look whether there is somebody, and the numbers they take.
static int of_the_absent(int64_t what) {
    static const struct { int16_t call; int8_t takes; } all[] = {{0x5e, 2}, {0x5f, 0}, {0x60, 2}, {0x61, 2}, {0x63, 4}, {0x67, 0}, {0xaf, 2}, {0x118, 4},
        {0x15f, 4}, {0x192, 1}, {0x193, 1}, {0x1d0, 6}, {0x217, 1}, {0x219, 4}, {0x25e, 2}, {0x260, 1}};
    for (auto &one : all) if (one.call == what) return one.takes;
    return -1;
}
static uint64_t call(Script one, int64_t what) {
    if (int takes = of_the_absent(what); takes >= 0 && !*reinterpret_cast<void **>(one.at + 8)) return one[0x194] -= takes, 2;
    // The other bits only say that something is about to begin.
    auto in_one = [] { return game::acts() & 2 && (!roams || locked()); };
    bool before = in_one();
    int which = number_of(one);
    if (what == ASK) { // which question it is: the script and its line
        intptr_t from = one.at - (game::base() + 0x23902d0);
        question = uint32_t(which >= 0 ? which : 64 + from / 0x360) << 16 | (one[LINE] & 0xffff);
        again = std::find(asked_already, asked_already + 8, question) != asked_already + 8;
        if (!again) memmove(asked_already + 1, asked_already, 7 * 4), asked_already[0] = question;
    }
    int line = one[LINE], before_ = one[0x194];
    if (stopped_there(one, which, what)) return 2;
    if (pushed_there(which, what)) { one[0x194] = before_ + 1, one[0x198 + (before_ + 1) * 4] = PUSH; return 2; }
    int32_t most = what == DRAW && before_ >= 0 && before_ < 64 ? one[0x198 + before_ * 4] : 0;
    game::Actor *sora = led.by_there && which == led.which && one[LEVEL] == led.level && follows(which, one[WHO]) ? game::member(0) : nullptr;
    float where[3] = {};
    if (sora && !game::alive(sora)) sora = nullptr;
    if (sora && friend_body) led.to[0] = friend_body->x, led.to[1] = friend_body->y, led.to[2] = friend_body->z;
    if (sora) where[0] = sora->x, where[1] = sora->y, where[2] = sora->z, sora->x = led.to[0], sora->y = led.to[1], sora->z = led.to[2];
    uint64_t result = call_(one, what);
    if (what == WAIT_BUTTON && result == 2) pushes(which, what, one[0x198 + one[0x194] * 4]);
    if (sora) sora->x = where[0], sora->y = where[1], sora->z = where[2];
    if (most > 1 && which >= 0 && now_ - heard < 2 && here(theirs)) one[0x198 + before_ * 4] = draw(which, line, most);
    if (int depth = one[0x194]; which >= 0 && depth >= 0 && depth < 64 && depth >= before_) leaves_from(which, line, what, one[0x198 + depth * 4]), seems_at_the_end(which, what, one[0x198 + depth * 4]), turn(which, line, one[0x198 + depth * 4]);
    if (which >= 0 && (what == LOAD_SCENE || (!before && in_one()))) main_script = which, scene_of = which;
    return result;
}
// A question of a scene is answered once: the first of the two who does it answers for both.
// One that comes again, as what to do in a shop, is only shared by who has it in front: one may buy while the other sells.
static bool answers_mine() { return chosen.question == question && now_ - chosen_at < (again ? 1.5 : 20); }
typedef void (*Answered)(int);
static Answered &answered() { return game::at<Answered>(0x23d4cb8); }
static void told_answer(int choice) {
    game::call<void>(0x1b8fb0, choice);
    if (now_ - heard > 2 || answers_mine()) { chosen_at = -100; return; }
    answer = {ANSWER, uint8_t(choice), answer.number + 1, question};
    wire::send(&answer, sizeof answer, true);
    say("answered: %d", choice);
}
static void questions() {
    if (!(number(0x2382590) & 1)) return;
    if (answered() == &game::at<void(int)>(0x1b8fb0)) answered() = told_answer;
}
// In place of what reads the buttons for the question: it finds itself on the answer of the other one, and the button.
static int read_question(void *it, void *where) {
    if (answered() == told_answer && answers_mine()) number(0x2340738) = chosen.choice - 1, number(0x298ca98) |= 1;
    return game::call<int>(0x18aa10, it, where);
}
static void hook(bool yes) {
    DWORD old;
    if (!VirtualProtect(steps(), 32 * 8, PAGE_READWRITE, &old)) return;
    if (yes) call_ = steps()[CALL], unless_ = steps()[UNLESS], byte_ = steps()[BYTE], mark_ = steps()[MARK], steps()[MARK] = mark, steps()[CALL] = call, steps()[UNLESS] = unless, steps()[BYTE] = byte;
    else if (call_ && steps()[CALL] == call) {
        steps()[CALL] = call_, steps()[MARK] = mark_, steps()[UNLESS] = unless_, steps()[BYTE] = byte_;
        if (answered() == told_answer) answered() = &game::at<void(int)>(0x1b8fb0);
    }
    VirtualProtect(steps(), 32 * 8, old, &old);
}

// Other scenes are of a place of the ground, or of a character: there is no script, only the number of the scene.
static void load_scene(void *set, int which) {
    game::call<void>(0x1a38a0, set, which);
    if (which <= 0 || which > 99 || now_ - heard > 2 || now_ - armed_at < 5) return;
    taken.kind = PATH, taken.mark = 0, taken.set = settled, ++taken.number, taken.world = int16_t(game::world()), taken.room = int16_t(game::room());
    taken.which = uint8_t(which), taken.count = 0;
    send_notes(notes_before), opens(taken), wire::send(&taken, sizeof taken, true);
    say("scene %d", which);
}
// Some fights can be lost and the story goes on, with a scene for that: when one falls, both have lost.
static bool may_lose() { return number(0x2382590) & 1 << 22; }
static bool lost_there; // it is the other one who has lost
static void lose_scene(void *set, int which) {
    lost = true;
    if (!lost_there && now_ - heard < 2) {
        taken.kind = PATH, taken.mark = 0, ++taken.number, taken.world = int16_t(game::world()), taken.room = int16_t(game::room());
        taken.which = DEFEAT, taken.count = 0, taken.step[0].value = number(0x2382ac0);
        wire::send(&taken, sizeof taken, true);
        say("lost, for both");
    }
    game::call<void>(0x1a38a0, set, which);
}
static void its_scene() {
    if (!armed || path.count || path.mark || !standing || loading() || game::menu() || path.world != game::world() || path.room != game::room()) return;
    armed = false;
    if (path.which == DEFEAT && number(0x2382524) != DEFEAT && !game::acts()) {
        if (!may_lose()) return say("this cannot be lost here");
        say("the other one has lost, and so do we");
        lost_there = true, game::call<void>(0x1c43d0, path.step[0].value), lost_there = false;
        return;
    }
    if (big_scene() || game::acts()) return; // there is one already
    if (lacks(path.set)) return;
    opens(path);
    say("the scene %d of the other one begins here too", path.which);
    game::call<void>(0x1a38a0, game::at<void *>(0x2382530), int(path.which));
}
// While the script looks for that way, it also finds Sora where the friend was.
static void lend() {
    game::Actor *sora = game::member(0);
    if (armed && path.mark && !loading() && path.world == game::world() && path.room == game::room()) {
        if (marked(path.mark) == bool(path.set)) armed = false; // done here too
        else if ((now_ - armed_at > 10 || !path.count) && !acting()) armed = false, write_mark(path.mark, path.set), say("mark %x is written", path.mark);
    }
    if (acting() || now_ - armed_at > 10) armed = false;
    if (armed && !path.mark && path.which && on_the_stumps()) armed = false;
    if (!armed || !path.count || !standing || loading() || game::menu() || !game::alive(sora) || path.world != game::world() || path.room != game::room()) return;
    if (!same_story()) { armed = false; say("the story of the other one is in another place"); return; }
    if (!path.mark && lacks(path.set)) { armed = false; return; }
    if (falls_first(armed_at)) return;
    if (path.near_ && exists(path.which)) {
        Script one = script(path.which);
        if (one[LEVEL] > path.level) brought_near = begin({START, 0, path.world, path.room, path.which, BY_BEING_NEAR, path.level, one[WHO], one[STARTS + BY_BEING_NEAR * 4]});
    }
    lent[0] = sora->x, lent[1] = sora->y, lent[2] = sora->z, lending = true, at_step = 0;
    sora->x = path.spot[0], sora->y = path.spot[1], sora->z = path.spot[2];
}
static void give_back() {
    game::Actor *sora = game::member(0);
    if (!lending) return;
    lending = false;
    // It stays there when the scene has come.
    if (!armed && (!path.mark || acting())) say("the scene of the other one comes here too");
    else if (game::alive(sora)) sora->x = lent[0], sora->y = lent[1], sora->z = lent[2];
}
static void light_to(int32_t much) { number(0x233fdd0) = number(0x233fdd4) = number(0x233fdd8) = number(0x233fddc) = much; }
// A moment of it would be seen before it is skipped, and some have a piece that the game does not let skip. All that goes by
// in the dark, but not for long: there might be something to answer.
static void in_the_dark() {
    static double since;
    if (late && acting()) {
        if (now_ - late_since < 5) light_to(0), hidden = true;
        else if (hidden) light_to(0x80), hidden = false;
        since = now_;
    } else if (hidden) {
        int32_t much = int32_t((now_ - since) / 0.4 * 0x80);
        if (much >= 0x80) much = 0x80, hidden = false;
        light_to(much);
    }
}
// The party of the host is that of both. When it is chosen in the middle of a scene, the guest waits for what the host chooses:
// those who have been chosen come then, and they stay until the next room. The change is the one that the menu makes: it needs
// to know who was there before, and says when the new one has come.
static bool swapped;
static void has_swapped() { swapped = true; }
static bool party_waits(bool together) {
    static bool adopted;
    static double since = -1e9;
    memcpy(mine.party, game::party(), 4);
    if (!acting()) { mine.choosing = 0; return false; }
    if (game::saving()) { mine.choosing = CHOOSING, adopted = false; return false; }
    if (mine.choosing == CHOOSING) mine.choosing = CHOSEN;
    if (adopted && !swapped && now_ - since < 10) return true;
    if (mine.choosing != CHOSEN || adopted || wire::host) return false;
    if (together && theirs.scene && theirs.choosing != CHOSEN) return true;
    adopted = true;
    if (!together || theirs.choosing != CHOSEN) return false;
    int ours = 0, others = 0;
    for (int slot = 0; slot < 4; ++slot) ours |= 1 << game::party()[slot] % 32, others |= 1 << theirs.party[slot] % 32;
    if (ours != others || theirs.party[0] != game::party()[0] || !memcmp(game::party(), theirs.party, 4)) return false;
    static uint8_t before[4];
    memcpy(before, game::party(), 4), memcpy(game::party(), theirs.party, 4);
    swapped = false, since = now_, say("the party that the host has chosen");
    game::call<void>(0x3a1540, static_cast<const uint8_t *>(before), &has_swapped);
    return !swapped;
}
// Says if the scripts can go on in this frame.
static bool before_scripts() {
    static uint32_t sent;
    started();
    static double down;
    bool linked = now_ - heard < 2, scene = acting();
    if (game::Actor *sora = game::member(0); game::alive(sora) && !loading()) if (game::Vitals *has = game::vitals(sora)) {
        // "Continue" gives the life back a moment before it goes to another room.
        if (has->hp <= 0) { if (!fallen) as_it_is(); fallen = true, down = now_; }
        else if (now_ - down > 3 && !scene) fallen = false;
    }
    if (scene && start.number && sent != start.number && now_ - started_at < (game::world() == WOODS ? 4 : 1.5) && linked && !loading())
        sent = start.number, send_notes(notes_kept), opens(start), wire::send(&start, sizeof start, true), say("a scene starts: script %d, line %d", start.which, start.line);
    if (notes_wanted) {
        notes_wanted = false;
        if (!scene && !loading()) send_notes(notes()), say("the notes for who comes back");
    }
    if (pending && asked.who == 0x20001 && on_the_stumps()) pending = false, say("the other one tries again");
    take_notes();
    touch();
    if (!scene) memcpy(notes_before, notes(), sizeof notes_before);
    if (pending) {
        if (now_ - pending_since > 15 || scene) pending = false;
        else if (asked.world == game::world() && asked.room == game::room() && !loading() && !game::menu()) pending = false, begin(asked);
    }
    static bool scene_before, first;
    if (!scene) if (game::Actor *sora = game::member(0); game::alive(sora)) taken.spot[0] = sora->x, taken.spot[1] = sora->y, taken.spot[2] = sora->z;
    if (scene && !scene_before) mine.visited = 0, mine.skip = 0, skip() = 0, mine.pages = 0, mine.what = 0, shared = false, first = true, memset(asked_already, 0, sizeof asked_already), offered = false;
    if (!scene) mine.visited = 0, mine.skip = 0, skip() = 0;
    scene_before = scene;
    // The scene of the other one is not told back, but once it is over the next one is ours: both may put pieces in turns.
    static double in_scene;
    if (scene || armed) in_scene = now_;
    else if (now_ - in_scene > 0.3) armed_at = -1e9;
    // Once one is fighting again, the scenes that come are of both.
    static double fighting_since;
    if (scene || loading() || !linked || !here(theirs) || theirs.busy || number(0x2867364) & 0xc || now_ - to_open < 20) fighting_since = now_;
    if (now_ - fighting_since > 3) fell_at = -1e9;
    lend();
    if (!scene) return party_waits(false), true;

    int32_t line = script(main_script)[LINE] | main_script << 24;
    if (!mine.visited || mine.line[mine.visited - 1] != line) {
        if (mine.visited == 24) memmove(mine.line, mine.line + 1, 23 * 4), --mine.visited;
        mine.line[mine.visited++] = line;
    }
    // Skipping needs both. It is for what is being seen: a long scene has several pieces, and what comes behind is skipped or not
    // on its own, even in another room. The word stays for a moment, so that the other one hears it.
    static bool used, answered; // this piece is being skipped; the word of the other one was for it, and still has to go away
    static double used_at;
    if (!theirs.skip) answered = false;
    if (skip() && !used && linked && here(theirs) && theirs.scene) {
        if (!mine.skip) say("wants to skip");
        mine.skip = 1;
        if (!theirs.skip || answered) skip() = 0;
        else used = answered = true, used_at = now_;
    }
    // When the other one wants to, the pause of the scene opens here, with its "skip". The game opens it by itself
    // when its window is left, and that is the mark used.
    if (theirs.skip && !answered && theirs.scene && !mine.skip && !offered && linked && here(theirs) && cinematic() && !game::menu() && number(0x233fdd0) >= 0x80)
        offered = true, pause() = 1, paused_at = now_, say("the other one wants to skip");
    if (mine.skip && theirs.skip && !answered && !skip() && !used && game::acts() == 2) skip() = 1, used = answered = true, used_at = now_;
    if (!mine.skip) used = false;
    else if (used && (skip() || game::acts() == 3)) used_at = now_;
    else if (used && now_ - used_at > 0.7) used = false, mine.skip = 0, offered = false, say("that piece is skipped");

    // Who is ahead waits: for the other to arrive, to enter the scene, or to reach this line. If each one is at a line
    // where the other has not been, they are not the same scene.
    static double entered;
    static bool joined;
    if (mine.visited == 1 && held_since < 0 && first) entered = now_, joined = late = false, first = false;
    bool near_ = linked && here(theirs), wait = false;
    if (near_ && theirs.scene) joined = true;
    // Who falls and comes back to a fight that goes on has already seen how it begins.
    if (!joined && !late && (!fallen || came_in > down) && near_ && !theirs.busy && now_ - fell_at < 180 && (fight_there || (missing_boss && missing_boss())))
        late = true, late_since = now_, say("the fight goes on there: this scene is not to be seen again");
    // "Continue" may leave one in the room before, and before its scene: the other one is past it, and waits in the fight.
    if (!late && linked && !near_ && !loading() && theirs.world == game::world() && game::room() != fell_room && now_ - fell_at < 20)
        late = true, late_since = now_, say("this scene is behind already: it is not to be seen again");
    if (joined) late = false;
    if (late && cinematic() && game::acts() == 2 && !loading() && !skip()) skip() = 1, say("skipped");
    if (linked && theirs.busy && theirs.trip.count == mine.trip.count) wait = true;
    else if (near_ && !theirs.scene) wait = !joined && now_ - entered < 3;
    else if (near_ && theirs.visited) wait = !visited(theirs, line) && visited(mine, theirs.line[theirs.visited - 1]);
    if (late || now_ - gave_up < 3) wait = false;
    if (party_waits(near_) && now_ - gave_up >= 3) wait = true;
    if (!wait) held_since = -1;
    else if (held_since < 0) held_since = now_;
    else if (now_ - held_since > 60) say("no more waiting at line %x", line), gave_up = now_, held_since = -1, wait = false;
    if (held_since > 0 && now_ - held_since > 0.8 && !cinematic()) tell("Esperando a %s", "Waiting for %s");
    return !wait;
}
static void after_scripts() {
    in_the_dark();
    for (Waiting &one : waiting) look_at(one);
    if (scene_of >= 0) tell_way(scene_of);
    else for (int i = 0; i < marks_count; ++i)
        if (marks_now[i].before != marked(marks_now[i].mark)) { tell_way(marks_now[i].which, marks_now[i].mark); break; }
    scene_of = -1, marks_count = 0;
    ++frame_;
    give_back(), its_scene(), remember(), questions();
}
}
