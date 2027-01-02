// The section "Multiplayer" of the menu. The game has the place of an eighth button that it does not use there, and
// the screen is made with the pieces of its own "Preferences": the rows, the hand, the box of help and the sounds.
#pragma once
#include "wire.h"
#include "notice.h"
#include "rules.h"
#include "trade.h"
#include <algorithm>
#include <vector>

namespace menu {
inline void (*say)(const char *, ...);
inline int *may_change;               // the host lets the others change the companions
inline const uint8_t *friend_allows;  // the same, of the friend's game
inline game::Actor *(*fourth)();       // whose model goes with the three of the party, if there is somebody
inline void (*changed)();             // something has been chosen that is kept for the next time
using game::at; using game::call;

// ---- Texts of ours, which the game asks for by number like its own
enum { OWN = 0x10000 };
enum Text { TITLE, HELP, STATE, STATE_IS, INVITE, INVITE_IS, JOIN, JOIN_IS, ENTRY, GUESTS, FRIENDS_, SHARE, YES, NO, LEAVE,
    H_ENTRY, H_NOW, INVITED,
    RULES, RULES_IS, TRADE, TRADE_IS, GIVE, GIVE_IS, ASK, ASK_IS, NAMES_ON, LIFE, HARM, TRADING, GIVE_NOW, STEPS, SEEN = STEPS + 8, VALUES = SEEN + 8, AFTER_ = VALUES + 8, ACCEPT, REJECT, NOBODY_, GONE, NAMES, BUTTON = NAMES + 64, LAST };
static uint8_t letters[LAST][160];
static const uint8_t *places[LAST];

// "%" is the name of somebody, already in the letters of notice::plain.
static void write(int which, const char *es, const char *en, const char *name = "") {
    uint8_t made[160];
    int size = 0;
    for (auto *c = reinterpret_cast<const uint8_t *>(notice::spanish() ? es : en); *c && size < 120; ++c) {
        if (*c == '%') { size += game::write_name(made + size, 24, name); continue; }
        int letter = *c >= 'A' && *c <= 'Z' ? 0x2b + *c - 'A' : *c >= 'a' && *c <= 'z' ? 0x45 + *c - 'a' : *c >= '0' && *c <= '9' ? 0x21 + *c - '0' :
            *c == ' ' ? 1 : *c == '\n' ? 2 : *c == '.' ? 0x68 : *c == ',' ? 0x69 : *c == ':' ? 0x6b : *c == '+' ? 0x63 : *c == '/' ? 0x66 : 0;
        if (*c == 0xc3) ++c, letter = *c == 0xa1 ? 0xe4 : *c == 0xa9 ? 0xe9 : *c == 0xad ? 0xed : *c == 0xb3 ? 0xf2 : *c == 0xba ? 0xf6 : *c == 0xb1 ? 0xf0 : 0;
        if (letter) made[size++] = uint8_t(letter);
    }
    made[size] = 0;
    memcpy(letters[which], made, size + 1);
    places[which] = letters[which];
}

// ---- The pieces of the game
struct Node; // one part of a screen
#pragma pack(push, 1)
struct Kind { void (*work)(Node *); void *other; int32_t flags; int16_t x, y, wide, high, row[4], count[3], rest[3]; };
#pragma pack(pop)
static_assert(sizeof(Kind) == 48, "layout");
static uint8_t *raw(Node *node) { return reinterpret_cast<uint8_t *>(node); }
static int16_t &count(Node *node) { return *reinterpret_cast<int16_t *>(raw(node) + 0xf8); }
static int16_t &visible(Node *node) { return *reinterpret_cast<int16_t *>(raw(node) + 0xfa); }
static int16_t &scrolled(Node *node) { return *reinterpret_cast<int16_t *>(raw(node) + 0xfc); } // these two, in sixteenths of a row
static int16_t &pointed(Node *node) { return *reinterpret_cast<int16_t *>(raw(node) + 0xfe); }
enum { MOVE = 1, OK, BACK, WRONG };
static void sound(int which) { call<void>(0x17a040, which); }
static bool active(Node *node) { return call<int>(0x2e5220, node) != 0; }
static Node *add(Node *to, const Kind *kind, int speed) {
    Node *made = call<Node *>(0x2e5a40, kind, speed);
    if (made) call<void>(0x2e2de0, to, made), call<void>(0x2e2e40, made, to);
    return made;
}
// A row or a value. The styles are the ones of the game: 0 and 11 a row, 6 to 9 the values, 1 what is done at once.
enum { ROW = 0, ROW_NOW = 11, DO_NOW = 1, UNCHOSEN_NOW = 6, CHOSEN_NOW, UNCHOSEN, CHOSEN };
static void piece(Node *node, int style, int x, int y, int wide, int text, bool left) {
    call<void>(0x2d7910, node, style, 2, left ? 0 : 2, x, y, wide, left ? 0x1b : x + wide / 2, OWN + text);
}
static void line(Node *node, int x, int y, int wide) { call<void>(0x2f2b80, node, x, y, wide); }
static int row_step() { return at<int32_t>(0x545360) + at<int32_t>(0x545368); }

// ---- What is shown
enum View { MAIN, INVITING, JOINING, RULING, TRADING_, GIVING, ASKING };
static View view;
static Node *whole;
static bool on_title;                     // opened from the title, with no game loaded
static std::vector<int> rows;             // of the main view
static std::vector<wire::Person> people;  // of the others. Nobody moves while they are looked at
static std::vector<bool> here;
static int chosen;                        // join or reject
static wire::Now now_;
static std::vector<int> goods;            // of what can be given or asked for: those that there were on coming in, and new ones after them
static int amount = 1;
enum { WANTED = 1000 };                   // a row of what the friend asks for, and which thing it is
static bool coded() { return view == MAIN || view == RULING || view == TRADING_; } // its rows are in `rows`
static bool locked() { return now_.state == wire::TOGETHER && !now_.host; }
static int most(int thing) { return view == GIVING ? trade::have(thing) : trade::they_have(thing); }
static int least(int thing) { return thing == trade::MUNNY ? 10 : 1; }
static void thing_name(int thing, char *to, int room) {
    if (thing == trade::MUNNY) snprintf(to, room, notice::spanish() ? "Platines" : "Munny");
    else trade::name(thing, to, room);
}

static void words() {
    static char name[16], text[64];
    static const char *TITLES[][2] = {{"Multijugador", "Multiplayer"}, {"Invitar", "Invite"}, {"Unirse", "Join"}, {"Ajustes", "Settings"}, {"Intercambiar", "Trade"}, {"Dar", "Give"}, {"Pedir", "Ask for"}};
    write(TITLE, TITLES[view][0], TITLES[view][1]);
    write(RULES, "Ajustes", "Settings"), write(TRADE, "Intercambiar", "Trade"), write(GIVE, "Dar", "Give"), write(ASK, "Pedir", "Ask for");
    write(RULES_IS, locked() ? "Los decide tu amigo" : "Reglas de la partida", locked() ? "Your friend decides" : "Rules of the game");
    write(NAMES_ON, "Nombre y vida", "Name and life"), write(LIFE, "Vida enemiga", "Enemy life"), write(HARM, "Daño enemigo", "Enemy damage"), write(TRADING, "Intercambios", "Trades");
    write(GIVE_NOW, "Dar", "Give");
    static const char *STEP[] = {"x1", "x1.5", "x2", "x3", "x0.5", "x1", "x1.5", "x2"};
    for (int i = 0; i < 8; ++i) write(STEPS + i, STEP[i], STEP[i]);
    if (now_.state == wire::TOGETHER) {
        char value[64], in_english[64];
        int wanted = int(trade::wanted().size());
        snprintf(value, sizeof value, wanted == 1 ? "1 petición" : "%d peticiones", wanted), snprintf(in_english, sizeof in_english, wanted == 1 ? "1 request" : "%d requests", wanted);
        write(TRADE_IS, wanted ? value : "Objetos y platines", wanted ? in_english : "Objects and munny");
        snprintf(value, sizeof value, "Tienes %d platines", trade::munny()), snprintf(in_english, sizeof in_english, "You have %d munny", trade::munny());
        write(GIVE_IS, value, in_english);
        snprintf(value, sizeof value, "Tiene %d platines", trade::theirs.munny), snprintf(in_english, sizeof in_english, "Has %d munny", trade::theirs.munny);
        write(ASK_IS, value, in_english);
    }
    write(H_ENTRY, "Juega con un amigo de Steam.", "Play with a friend from Steam.");
    write(STATE, "Partida", "Game"), write(INVITE, "Invitar", "Invite"), write(JOIN, "Unirse", "Join");
    write(ENTRY, "Entrada", "Who can join"), write(GUESTS, "Invitados", "Invited"), write(FRIENDS_, "Amigos", "Friends");
    write(SHARE, "Cambiar equipo", "Change party"), write(YES, "Sí", "Yes"), write(NO, "No", "No");
    write(INVITED, "Invitado", "Invited"), write(ACCEPT, "Unirse", "Join"), write(REJECT, "Rechazar", "Reject"), write(GONE, "No disponible", "Not available");
    notice::plain(name, now_.name, sizeof name);
    if (now_.state == wire::ALONE) write(STATE_IS, "Juegas solo", "Playing alone");
    else if (now_.state == wire::CALLING) write(STATE_IS, "Conectando con %", "Connecting to %", name);
    else if (now_.state == wire::BACK) write(STATE_IS, "Esperando a %", "Waiting for %", name);
    else if (!rules::on && !on_title) write(STATE_IS, "Esperando a %", "Waiting for %", name);
    else write(STATE_IS, "Juegas con %", "Playing with %", name);
    write(LEAVE, now_.state == wire::TOGETHER ? "Desconectar" : "Cancelar", now_.state == wire::TOGETHER ? "Disconnect" : "Cancel");
    int could = 0, calls = 0;
    for (auto &one : now_.people) could += !one.inviting, calls += one.inviting || one.open;
    snprintf(text, sizeof text, could == 1 ? "1 amigo conectado" : "%d amigos conectados", could);
    char english[64];
    snprintf(english, sizeof english, could == 1 ? "1 friend online" : "%d friends online", could);
    write(INVITE_IS, could ? text : "Nadie conectado", could ? english : "Nobody online");
    snprintf(text, sizeof text, calls == 1 ? "1 partida" : "%d partidas", calls), snprintf(english, sizeof english, calls == 1 ? "1 game" : "%d games", calls);
    write(JOIN_IS, calls ? text : "Sin invitaciones", calls ? english : "No invitations");
    write(NOBODY_, view == INVITING ? "Nadie" : "Ninguna", "Nobody");
    for (size_t i = 0; i < people.size() && i < 64; ++i) {
        notice::plain(name, people[i].name.c_str(), 14);
        write(int(NAMES + i), "%", "%", name);
    }
}
static void help(int at_row) {
    char name[16];
    notice::plain(name, now_.name, sizeof name);
    if (view == GIVING || view == ASKING) {
        if (at_row >= int(goods.size())) return write(HELP, "", "");
        char es[140], en[140];
        int thing = goods[at_row], mine = trade::have(thing), their = trade::they_have(thing);
        snprintf(es, sizeof es, view == GIVING ? "Elige cuánto le das a %%.\nTienes %d y tu amigo %d." : "Elige cuánto le pides a %%.\nTiene %d, y tú %d.", view == GIVING ? mine : their, view == GIVING ? their : mine);
        snprintf(en, sizeof en, view == GIVING ? "Choose how much you give to %%.\nYou have %d, your friend %d." : "Choose how much you ask %% for.\nThey have %d, and you %d.", view == GIVING ? mine : their, view == GIVING ? their : mine);
        return write(HELP, es, en, name);
    }
    if (coded()) {
        if (at_row < int(rows.size()) && rows[at_row] >= WANTED) return chosen ? write(HELP, "Le dices a % que no.", "Tell % that you cannot.", name) : write(HELP, "% te lo pide.\nSale de lo que llevas.", "% asks you for this.\nIt is taken from what you have.", name);
        switch (at_row < int(rows.size()) ? rows[at_row] : -1) {
        case STATE:
            if (now_.state == wire::ALONE) return write(HELP, "Invita a un amigo, o únete a él,\npara vivir juntos la aventura.", "Invite a friend, or join one, to\nlive the adventure together.");
            if (now_.state == wire::CALLING) return write(HELP, "Espera un momento.", "Wait a moment.");
            if (now_.state == wire::BACK) return write(HELP, "Se ha perdido la conexión.\nVolveréis a jugar juntos en cuanto\nse recupere.", "The connection has been lost.\nYou will play together again as soon\nas it is back.");
            if (on_title) return now_.host ? write(HELP, "Carga tu partida para empezar.\n% te acompaña.", "Load your game to begin.\n% is with you.", name)
                : write(HELP, "Carga tu partida para empezar.\nIrás a donde esté %.", "Load your game to begin.\nYou will go to where % is.", name);
            if (!rules::on) return write(HELP, "% todavía no ha cargado su partida.", "% has not loaded a game yet.", name);
            return now_.host ? write(HELP, "Es tu partida. % te acompaña.", "This is your game. % is with you.", name)
                : write(HELP, "Es la partida de %.\nCierra el menú para estar a su lado.", "This is the game of %.\nClose the menu to be together.", name);
        case INVITE: return write(HELP, "Invita a un amigo a tu partida.", "Invite a friend to your game.");
        case JOIN: return write(HELP, "Muestra quién te ha invitado y qué\npartidas están abiertas.", "Shows who has invited you and which\ngames are open.");
        case ENTRY: return wire::open_to_all ? write(HELP, "Cualquier amigo de Steam puede entrar\nen tu partida.", "Any friend from Steam can join your\ngame.")
            : write(HELP, "Solo entra en tu partida quien tú\ninvites.", "Only those that you invite can join\nyour game.");
        case SHARE:
            if (now_.state == wire::TOGETHER && !now_.host) return write(HELP, "Indica si puedes cambiar el equipo de\nDonald, Goofy y los demás.\nLo decide %.", "Shows if you can change the equipment\nof Donald, Goofy and the others.\n% decides it.", name);
            return write(HELP, "Permite que tu amigo cambie el equipo\nde Donald, Goofy y los demás.", "Lets your friend change the equipment\nof Donald, Goofy and the others.");
        case RULES: return locked() ? write(HELP, "Muestra las reglas que ha elegido\n%.", "Shows the rules that % has\nchosen.", name)
            : write(HELP, "Quién puede entrar, el equipo de los\ncompañeros, los enemigos y los\nintercambios.", "Who can join, the equipment of the\ncompanions, the enemies and the\ntrades.");
        case TRADE: return write(HELP, "Da o pide objetos, armas y platines\na %.", "Give objects, weapons and munny to\n%, or ask for them.", name);
        case GIVE: return write(HELP, "Dale a % algo de lo que llevas.", "Give % something of what you have.", name);
        case ASK: return write(HELP, "Mira lo que lleva % y pídeselo.", "See what % has, and ask for it.", name);
        case NAMES_ON: return write(HELP, "Muestra el nombre y la vida del amigo\nsobre su cabeza.", "Shows the name and the life of the\nfriend over their head.");
        case LIFE: return write(HELP, "Cuánto aguantan los enemigos cuando\njugáis juntos.", "How much the enemies last when you\nplay together.");
        case HARM: return write(HELP, "Cuánto daño hacen los enemigos cuando\njugáis juntos.", "How much damage the enemies do when\nyou play together.");
        case TRADING: return write(HELP, "Permite daros objetos, armas y\nplatines.", "Lets you give each other objects,\nweapons and munny.");
        case LEAVE: return now_.state == wire::TOGETHER ? write(HELP, "Deja de jugar con %.\nCada uno sigue por su cuenta.", "Stop playing with %.\nEach one goes on alone.", name) : write(HELP, "Deja de esperar a %.", "Stop waiting for %.", name);
        }
        return write(HELP, "", "");
    }
    if (people.empty()) return view == INVITING ? write(HELP, "No hay amigos conectados a Steam.", "No friends are online in Steam.") : write(HELP, "Nadie te ha invitado todavía.", "Nobody has invited you yet.");
    if (at_row >= int(people.size())) return;
    const wire::Person &one = people[at_row];
    notice::plain(name, one.name.c_str(), sizeof name);
    if (!here[at_row]) return view == INVITING ? write(HELP, "% ya no está conectado.", "% is no longer online.", name) : write(HELP, "La partida de % ya no está abierta.", "The game of % is no longer open.", name);
    if (view == JOINING) return chosen ? write(HELP, "Quita de la lista la partida de %.", "Takes the game of % off the list.", name)
        : one.inviting ? write(HELP, "% te invita a su partida.", "% invites you to a game.", name) : write(HELP, "La partida de % está abierta.", "The game of % is open.", name);
    if (one.invited) return write(HELP, "% puede entrar en tu partida.\nPulsa otra vez para retirar la\ninvitación.", "% can join your game.\nPress again to withdraw the\ninvitation.", name);
    return one.here ? write(HELP, "% está jugando ahora.\nVerá tu invitación en su menú.", "% is playing now, and will see your\ninvitation in the menu.", name)
        : write(HELP, "% recibirá la invitación en Steam.", "% will get the invitation in Steam.", name);
}

static bool fits(const wire::Person &one) { return view == INVITING ? !one.inviting : one.inviting || one.open; }
static void go(Node *node, View to, int row = 0) {
    view = to, chosen = 0, amount = -1, people.clear(), here.clear(), goods.clear(), rows.clear();
    pointed(node) = int16_t(row * 16), scrolled(node) = 0;
}
// The one who is pointed at never changes by itself: who comes goes last, and who leaves stays, but cannot be chosen.
static void look(Node *node) {
    now_ = wire::now();
    if ((view == INVITING || view == JOINING) && now_.state != wire::ALONE) go(node, MAIN);
    if (view >= TRADING_ && (now_.state != wire::TOGETHER || !rules::now().trade || !rules::on)) go(node, MAIN);
    int size;
    if (view == GIVING || view == ASKING) {
        for (int thing = 0; thing <= trade::KINDS; ++thing)
            if ((thing == trade::MUNNY || (trade::may(thing) && most(thing))) && std::find(goods.begin(), goods.end(), thing) == goods.end()) goods.push_back(thing);
        size = int(goods.size());
    } else if (coded()) {
        int before = (pointed(node) + 8) / 16;
        int was = before < int(rows.size()) ? rows[before] : -1;
        if (now_.state == wire::ALONE) rows = {STATE, INVITE, JOIN, RULES};
        else if (now_.state == wire::TOGETHER) rows = rules::now().trade && rules::on && !on_title ? std::vector<int>{STATE, TRADE, RULES, LEAVE} : std::vector<int>{STATE, RULES, LEAVE};
        else rows = {STATE, LEAVE};
        if (view == RULING) rows = {SHARE, NAMES_ON, LIFE, HARM, TRADING};
        if (view == RULING && now_.state == wire::ALONE) rows.insert(rows.begin(), ENTRY);
        if (view == TRADING_) {
            rows = {GIVE, ASK};
            for (auto &one : trade::wanted()) rows.push_back(WANTED + one.thing);
        }
        if (was >= 0 && (before >= int(rows.size()) || rows[before] != was)) {
            auto same = std::find(rows.begin(), rows.end(), was);
            pointed(node) = int16_t(same == rows.end() ? 0 : (same - rows.begin()) * 16), chosen = 0;
        }
        size = int(rows.size());
    } else {
        for (size_t i = 0; i < people.size(); ++i) here[i] = false;
        for (auto &one : now_.people) {
            auto same = std::find_if(people.begin(), people.end(), [&](const wire::Person &other) { return other.id == one.id; });
            if (same != people.end()) here[same - people.begin()] = fits(one), *same = one;
            else if (fits(one) && people.size() < 64) people.push_back(one), here.push_back(true);
        }
        size = std::max(1, int(people.size()));
    }
    count(node) = int16_t(size), visible(node) = int16_t(std::min(size, 8));
    if (size == 1) pointed(node) = scrolled(node) = 0;
}
// The game counts from the first row that is seen.
static int row_of(Node *node) { return scrolled(node) / 16 + call<int>(0x2ef470, node); }

static void next(uint8_t &one, int count, int way) { one = uint8_t((one + way + count) % count), changed(), sound(MOVE); }
static void accept(Node *node, int row) {
    if (view == GIVING || view == ASKING) {
        if (row >= int(goods.size()) || amount <= 0) return sound(WRONG);
        if (view == ASKING) trade::ask(goods[row], amount);
        else if (!trade::give(goods[row], amount)) return sound(WRONG);
        return amount = -1, sound(OK);
    }
    int what = coded() && row < int(rows.size()) ? rows[row] : -1;
    if (what >= WANTED) {
        int thing = what - WANTED;
        if (chosen) return trade::refuse(thing), chosen = 0, sound(OK);
        for (auto &one : trade::wanted()) if (one.thing == thing) return sound(trade::give(thing, one.amount) ? OK : WRONG);
        return;
    }
    if (coded()) switch (what) {
        case RULES: go(node, RULING); return sound(OK);
        case TRADE: go(node, TRADING_); return sound(OK);
        case GIVE: go(node, GIVING); return sound(OK);
        case ASK: go(node, ASKING); return sound(OK);
        case NAMES_ON: return locked() ? sound(WRONG) : next(rules::own.names, 2, 1);
        case TRADING: return locked() ? sound(WRONG) : next(rules::own.trade, 2, 1);
        case LIFE: return locked() ? sound(WRONG) : next(rules::own.life, 4, 1);
        case HARM: return locked() ? sound(WRONG) : next(rules::own.harm, 4, 1);
        case INVITE: go(node, INVITING); return sound(OK);
        case JOIN: go(node, JOINING); return sound(OK);
        case LEAVE: wire::ask(wire::STOP); return sound(OK);
        case ENTRY: wire::open_to_all = !wire::open_to_all; changed(); return sound(MOVE);
        case SHARE:
            if (now_.state == wire::TOGETHER && !now_.host) return sound(WRONG);
            *may_change = !*may_change; changed(); return sound(MOVE);
        default: return;
    }
    if (row >= int(people.size()) || !here[row]) return sound(WRONG);
    wire::Person one = people[row];
    sound(OK);
    if (view == INVITING) return wire::ask(one.invited ? wire::WITHDRAW : wire::INVITE_, one.id);
    wire::ask(chosen ? wire::REFUSE : wire::ENTER, one.id);
    go(node, MAIN, chosen ? 2 : 0);
}
static void aside(int row, int way) {
    if (view == GIVING || view == ASKING) {
        if (row >= int(goods.size())) return;
        // Held for a while it goes faster.
        static ULONGLONG before;
        static int times;
        times = GetTickCount64() - before < 250 ? times + 1 : 0, before = GetTickCount64();
        int step = least(goods[row]) * (times > 30 ? 100 : times > 10 ? 10 : 1), next = std::clamp(amount + way * step, std::min(least(goods[row]), most(goods[row])), most(goods[row]));
        if (next != amount) amount = next, sound(MOVE);
        return;
    }
    if (view == RULING && row < int(rows.size()) && !locked()) {
        auto to = [&](uint8_t &one, int next) { if (next >= 0 && next < 4 && next != one) one = uint8_t(next), changed(), sound(MOVE); };
        if (rows[row] == NAMES_ON) to(rules::own.names, way < 0);
        if (rows[row] == TRADING) to(rules::own.trade, way < 0);
        if (rows[row] == LIFE) to(rules::own.life, rules::own.life + way);
        if (rows[row] == HARM) to(rules::own.harm, rules::own.harm + way);
    }
    if (view == TRADING_ && row < int(rows.size()) && rows[row] >= WANTED && chosen != (way > 0)) return chosen = way > 0, sound(MOVE);
    if (view == JOINING && row < int(people.size()) && here[row] && chosen != (way > 0)) return chosen = way > 0, sound(MOVE);
    if (view != RULING || row >= int(rows.size())) return;
    if (rows[row] == ENTRY && wire::open_to_all != (way > 0)) wire::open_to_all = way > 0, changed(), sound(MOVE);
    if (rows[row] == SHARE && (now_.state != wire::TOGETHER || now_.host) && !*may_change != (way > 0)) *may_change = way < 0, changed(), sound(MOVE);
}

static const int LEFT_X = 11, LEFT_WIDE = 0x8e, FIRST = 0x9f, SECOND = 0x147, WIDE = 0xa2, BOTH = 0x14a, TOP = 0x47;
static void two(Node *node, int y, bool now_here, int one, int other, bool second) {
    piece(node, now_here ? (second ? UNCHOSEN_NOW : CHOSEN_NOW) : (second ? UNCHOSEN : CHOSEN), FIRST, y, WIDE, one, false);
    piece(node, now_here ? (second ? CHOSEN_NOW : UNCHOSEN_NOW) : (second ? CHOSEN : UNCHOSEN), SECOND, y, WIDE, other, false);
}
static void four(Node *node, int y, bool now_here, int texts, int which) {
    for (int i = 0; i < 4; ++i) piece(node, now_here ? (i == which ? CHOSEN_NOW : UNCHOSEN_NOW) : (i == which ? CHOSEN : UNCHOSEN), FIRST + i * 0x54, y, 0x4e, texts + i, false);
}
static void draw(Node *node) {
    int row = row_of(node), first = scrolled(node) / 16;
    const rules::Set &rule = rules::now();
    auto label = [&](int i, int thing) { // the name of a thing, in the texts of the rows that are seen
        char name[40];
        thing_name(thing, name, sizeof name), write(SEEN + i - first, "%", "%", name);
        return SEEN + i - first;
    };
    for (int i = first; i < count(node) && i < first + 8; ++i) {
        int y = TOP + (i - first) * row_step();
        bool now_here = i == row;
        int what = coded() ? rows[i] : 0;
        bool goods_ = view == GIVING || view == ASKING, lines = coded() ? what != LEAVE : goods_ || !people.empty();
        if (now_here && lines) {
            int middle = y + at<int32_t>(0x545360) / 2 - 1;
            bool pair = coded() ? what == ENTRY || what == SHARE || what == NAMES_ON || what == TRADING || what >= WANTED : view == JOINING && here[i];
            line(node, -0x40, middle, 0x4b), line(node, LEFT_X + LEFT_WIDE, middle, 6);
            if (pair) line(node, FIRST + WIDE, middle, 6);
            line(node, 0x1e9, middle, 0x17);
        }
        int left = now_here ? (lines ? ROW_NOW : DO_NOW) : ROW;
        int value = now_here ? CHOSEN_NOW : CHOSEN;
        if (goods_) {
            char text[32];
            int thing = goods[i], many = i == row ? amount : 0;
            piece(node, left, LEFT_X, y, LEFT_WIDE, label(i, thing), true);
            if (i == row) snprintf(text, sizeof text, notice::spanish() ? "%d de %d" : "%d of %d", many, most(thing));
            else snprintf(text, sizeof text, "%d", most(thing));
            write(VALUES + i - first, text, text);
            piece(node, now_here ? CHOSEN_NOW : UNCHOSEN, FIRST, y, BOTH, VALUES + i - first, false);
            continue;
        }
        if (coded()) {
            if (what >= WANTED) {
                int thing = what - WANTED, many = 0;
                for (auto &one : trade::wanted()) if (one.thing == thing) many = one.amount;
                char text[32];
                snprintf(text, sizeof text, notice::spanish() ? "Dar %d" : "Give %d", many), write(VALUES + i - first, text, text);
                piece(node, left, LEFT_X, y, LEFT_WIDE, label(i, thing), true);
                two(node, y, now_here, VALUES + i - first, NO, now_here && chosen);
                continue;
            }
            piece(node, left, LEFT_X, y, LEFT_WIDE, what, true);
            if (what == NAMES_ON) two(node, y, now_here, YES, NO, !rule.names);
            if (what == TRADING) two(node, y, now_here, YES, NO, !rule.trade);
            if (what == LIFE) four(node, y, now_here, STEPS, rule.life & 3);
            if (what == HARM) four(node, y, now_here, STEPS + 4, rule.harm & 3);
            if (what == STATE || what == INVITE || what == JOIN || what == RULES || what == TRADE || what == GIVE || what == ASK) piece(node, value, FIRST, y, BOTH, what + 1, false);
            if (what == ENTRY) two(node, y, now_here, GUESTS, FRIENDS_, wire::open_to_all);
            if (what == SHARE) two(node, y, now_here, YES, NO, !(now_.state == wire::TOGETHER && !now_.host ? *friend_allows : *may_change));
            continue;
        }
        if (people.empty()) { piece(node, DO_NOW, LEFT_X, y, LEFT_WIDE, NOBODY_, true); continue; }
        piece(node, left, LEFT_X, y, LEFT_WIDE, NAMES + i, true);
        if (!here[i]) piece(node, now_here ? UNCHOSEN_NOW : UNCHOSEN, FIRST, y, BOTH, GONE, false);
        else if (view == JOINING) two(node, y, now_here, ACCEPT, REJECT, now_here && chosen);
        else piece(node, now_here ? CHOSEN_NOW : people[i].invited ? CHOSEN : UNCHOSEN, FIRST, y, BOTH, people[i].invited ? INVITED : INVITE, false);
    }
}

// ---- The three parts of the screen: the title, the rows and the help
static void work_list(Node *node) {
    look(node);
    if (active(node)) {
        uint8_t *pad = at<uint8_t *>(0x2e95940);
        uint32_t pressed = *reinterpret_cast<uint32_t *>(pad + 8), held = *reinterpret_cast<uint32_t *>(pad + 16);
        int row = row_of(node);
        if (pressed & at<uint32_t>(0x5456a4)) {
            sound(BACK);
            if (view == MAIN) call<void>(0x2e3d10, whole);
            else if (view == GIVING || view == ASKING) go(node, TRADING_, view == ASKING);
            else go(node, MAIN, view == INVITING || view == TRADING_ ? 1 : view == RULING && now_.state == wire::ALONE ? 3 : 2);
        } else if (pressed & at<uint32_t>(0x5456a0)) accept(node, row);
        else {
            call<void>(0x2ef670, node);
            call<void>(0x2d9920, node, 8);
            if (row_of(node) != row) chosen = 0, amount = -1;
            else if (held & 0x80000080) aside(row, -1);
            else if (held & 0x20000020) aside(row, 1);
        }
        look(node);
    }
    if (view == GIVING || view == ASKING)
        if (int row = row_of(node); row < int(goods.size())) amount = amount < 0 ? std::min(least(goods[row]), most(goods[row])) : std::min(amount, most(goods[row]));
    words(), help(row_of(node));
    draw(node);
}
static void work_title(Node *node) { call<void>(0x2d78b0, node, 4, 2, 0, 0, 0x7a, OWN + TITLE); }
static void work_help(Node *node) {
    call<void>(0x2f0f40, 0x17);
    void *letter = &at<uint8_t>(0x2e957a0);
    int high = at<int32_t>(0x2e957a8), wide = (*reinterpret_cast<int (***)(void *)>(letter))[1](letter);
    call<void>(0x2ed2e0, node, 0, 0xae, high, OWN + HELP, wide, on_title ? 0x80399bffu : 0x80c87850u);
}
static const Kind THE_TITLE = {work_title, nullptr, 4, 11, 31, 122, 26, {}, {}, {}};
static const Kind THE_LIST = {work_list, nullptr, 4, 0, 0, 512, 384, {11, 71, 142, 28}, {2, 8, 8}, {}};
static const Kind THE_HELP = {work_help, nullptr, 4, 0, 300, 512, 84, {}, {}, {}};
static void open(Node *title) {
    whole = title;
    Node *list = add(title, &THE_LIST, 6);
    if (!list) return;
    rows.clear();
    go(list, MAIN), look(list), words(), help(0);
    add(list, &THE_HELP, 6);
    call<void>(0x2e5e40, list);
}

// ---- The eighth button
static void change(uint32_t place, std::initializer_list<uint8_t> code) {
    DWORD before;
    if (!VirtualProtect(game::base() + place, code.size(), PAGE_EXECUTE_READWRITE, &before)) return;
    uint8_t *to = game::base() + place;
    // All at once: the game may be going through here.
    alignas(8) uint8_t whole_[8];
    auto *block = reinterpret_cast<volatile LONG64 *>(uintptr_t(to) & ~7ull);
    size_t start = uintptr_t(to) & 7;
    if (start + code.size() <= 8) {
        memcpy(whole_, const_cast<LONG64 *>(block), 8), std::copy(code.begin(), code.end(), whole_ + start);
        InterlockedExchange64(block, *reinterpret_cast<LONG64 *>(whole_));
    } else std::copy(code.begin(), code.end(), to);
    VirtualProtect(to, code.size(), before, &before);
    FlushInstructionCache(GetCurrentProcess(), to, code.size());
}
static struct { int32_t label, help; uint64_t kind, open; } own;
static void ours(bool yes) {
    at<int32_t>(0x52ad40 + 7 * 4) = yes ? OWN + BUTTON : own.label;
    at<int32_t>(0x52afb8 + 7 * 4) = yes ? OWN + H_ENTRY : own.help;
    at<uint64_t>(0x52ad60 + 7 * 8) = yes ? reinterpret_cast<uint64_t>(&THE_TITLE) : own.kind;
    at<uint64_t>(0x52ada0 + 7 * 8) = yes ? reinterpret_cast<uint64_t>(&open) : own.open;
    if (yes) change(0x2daeb7, {0x90, 0x90}), change(0x2d3d2b, {0x90, 0xe9});  // it is there, and has nothing of saving
    else change(0x2daeb7, {0x75, 0x18}), change(0x2d3d2b, {0x0f, 0x85});
}
static const float *&four_places() { return at<const float *>(0x52b108); }
static const float *places_before;
static void places_back() { if (places_before) four_places() = places_before, places_before = nullptr; }
static void (*to_save)(), (*to_open)();
// Before each opening. There is a menu of the game in which the eighth button is the one to save: that one stays.
static void opening() {
    places_back(), on_title = false;
    view = MAIN;
    now_ = wire::now(), words();
    write(BUTTON, "Multijugador", "Multiplayer");
    bool of_saving = at<int32_t>(0x2e1f474) == 1 || game::saving();
    if (!of_saving && to_open) to_open();
    if (of_saving && to_save) to_save(); // it counts the party now, and the friend is not one of those who can be changed
    ours(at<int32_t>(0x2e1f474) != 1);
}

// The game has made its screen: the models of the party, and room for a fourth one. The friend is another Sora, whose
// model is already here, while for the fourth of the party the game would wait for a file.
static void with_the_friend() {
    call<void>(0x30e770);
    static const int MODELS = 0x2e1fe00, SIZE = 0x110, SHOWN = 0x108;
    int32_t &count = at<int32_t>(0x2e1f570);
    game::Actor *who = fourth ? fourth() : nullptr;
    int place = count;
    if (!who || place < 1 || place > 3 || at<int32_t>(MODELS + place * SIZE + SHOWN)) return;
    call<void>(0x291bb0, who, game::base() + MODELS + place * SIZE);
    call<void>(0x2da720, place);
    at<int32_t>(MODELS + place * SIZE + SHOWN) = 1, count = place + 1;
    if (place < 3) return;
    // Each one over its column. The places of the game for four are of the screen where the party is changed.
    static const float OVER[] = {2025, 2103, 2181, 2259};
    if (four_places() != OVER) places_before = four_places(), four_places() = OVER;
    // Where it stands depends on how tall each one is: this one, as Sora.
    at<float>(0x52aca4) = at<float>(0x52aed0), at<float>(0x52aca8) = at<float>(0x52aef8);
}

// The two players go through each other. Each game would push its own one away from where the other one was a moment ago,
// and together they would push each other for ever; and there is room for only one in the places to save.
static int solid(game::Actor *one, game::Actor *other) {
    game::Actor *sora = game::member(0);
    if ((one == sora && other->id >> 8 == 0x304) || (other == sora && one->id >> 8 == 0x304)) return 0;
    return call<int>(0x292110, one);
}
static uint8_t *near_;
static void *(*find_task)(void *); // in place of how the game looks for one of its own
static bool put() {
    static const uint8_t BUILD[] = {0x48, 0x89, 0x5c, 0x24, 0x08}, TEXT[] = {0x48, 0x8b, 0x05, 0xd9, 0xa2}, ADD[] = {0x75, 0x18}, SAVE[] = {0x0f, 0x85}, MADE[] = {0xe8, 0xa9, 0x34, 0x03, 0x00}, ASKS[] = {0xe8, 0x29, 0x64, 0x01, 0x00}, GROUND[] = {0xe8, 0xde, 0x12, 0x00, 0x00}, SOMEONE[] = {0xe8, 0x2b, 0x1a, 0x00, 0x00}, TOUCHES[] = {0xe8, 0xbf, 0x6d, 0xff, 0xff}, WRITES[] = {0xe8, 0xe0, 0xcc, 0xff, 0xff}, FINDS[] = {0xe8, 0x2d, 0x0f, 0xfd, 0xff};
    uint8_t *base = game::base();
    if (memcmp(base + 0x2dae20, BUILD, 5) || memcmp(base + 0x2d0970, TEXT, 5) || memcmp(base + 0x2daeb7, ADD, 2) || memcmp(base + 0x2d3d2b, SAVE, 2) || memcmp(base + 0x2db2c2, MADE, 5) || memcmp(base + 0x1745e2, ASKS, 5) || memcmp(base + 0x1a25bd, GROUND, 5) || memcmp(base + 0x1a1e70, SOMEONE, 5) || memcmp(base + 0x29b34c, TOUCHES, 5) || memcmp(base + 0x1777eb, WRITES, 5) || memcmp(base + 0x2b372e, FINDS, 5)) return false;
    // The jumps of five bytes only reach what is close.
    for (uint8_t *place = base - 0x10000; !near_ && place > base - 0x70000000 && place < base; place -= 0x10000)
        near_ = static_cast<uint8_t *>(VirtualAlloc(place, 0x1000, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE));
    if (!near_) return false;
    for (int i = 0; i < LAST; ++i) places[i] = letters[i];
    uint8_t *to = near_;
    auto code = [&](std::initializer_list<int> bytes) { for (int one : bytes) *to++ = uint8_t(one); };
    auto number = [&](const void *what) { memcpy(to, &what, 8), to += 8; };
    // The text of a number: ours from OWN on. It uses nothing more than what the game's own did.
    code({0x81, 0xf9, 0, 0, 1, 0, 0x73, 0x23, 0x48, 0xb8}), number(base + 0x2e1ac50);
    code({0x48, 0x8b, 0x00, 0xff, 0xc9, 0x0f, 0xb7, 0x0c, 0x48, 0x48, 0xb8}), number(base + 0x2e1ac48);
    code({0x48, 0x8b, 0x00, 0x48, 0x01, 0xc8, 0xc3});
    uint8_t *mine = to;
    near_[7] = uint8_t(mine - (near_ + 8));
    code({0x0f, 0xb7, 0xc9, 0x48, 0xb8}), number(places);
    code({0x48, 0x8b, 0x04, 0xc8, 0xc3});
    // The opening of the menu: first ours, then what was there.
    uint8_t *second = near_ + 0x80;
    to = second;
    code({0x48, 0x83, 0xec, 0x28, 0x48, 0xb8}), number(reinterpret_cast<void *>(&opening));
    code({0xff, 0xd0, 0x48, 0x83, 0xc4, 0x28, 0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0xb8}), number(base + 0x2dae25);
    code({0xff, 0xe0});
    uint8_t *third = near_ + 0x100;
    to = third;
    code({0x48, 0xb8}), number(reinterpret_cast<void *>(&with_the_friend)), code({0xff, 0xe0});
    uint8_t *fourth_ = near_ + 0x800;
    to = fourth_;
    code({0x48, 0xb8}), number(reinterpret_cast<void *>(&journey::read_question)), code({0xff, 0xe0});
    uint8_t *fifth = near_ + 0x820;
    to = fifth;
    code({0x48, 0xb8}), number(reinterpret_cast<void *>(&journey::load_scene)), code({0xff, 0xe0});
    uint8_t *sixth = near_ + 0x840;
    to = sixth;
    code({0x48, 0x89, 0xf2, 0x48, 0xb8}), number(reinterpret_cast<void *>(&solid)), code({0xff, 0xe0}); // the other one is in rsi
    uint8_t *seventh = near_ + 0x860;
    to = seventh;
    code({0x48, 0xb8}), number(reinterpret_cast<void *>(&journey::write_text)), code({0xff, 0xe0});
    uint8_t *eighth = near_ + 0x880;
    to = eighth;
    code({0x48, 0xb8}), number(reinterpret_cast<void *>(find_task)), code({0xff, 0xe0});
    uint8_t *ninth = near_ + 0x8a0;
    to = ninth;
    code({0x48, 0xb8}), number(reinterpret_cast<void *>(&game::give_weapon_back)), code({0xff, 0xe0});
    uint8_t *tenth = near_ + 0x8c0;
    to = tenth;
    code({0x48, 0xb8}), number(reinterpret_cast<void *>(&journey::lose_scene)), code({0xff, 0xe0});
    own = {at<int32_t>(0x52ad40 + 28), at<int32_t>(0x52afb8 + 28), at<uint64_t>(0x52ad60 + 56), at<uint64_t>(0x52ada0 + 56)};
    auto jump = [&](uint32_t from, uint8_t *where) {
        int32_t way = int32_t(where - (base + from + 5));
        auto *b = reinterpret_cast<uint8_t *>(&way);
        change(from, {0xe9, b[0], b[1], b[2], b[3]});
    };
    auto call_to = [&](uint32_t from, uint8_t *where) {
        int32_t way = int32_t(where - (base + from + 5));
        auto *b = reinterpret_cast<uint8_t *>(&way);
        change(from, {0xe8, b[0], b[1], b[2], b[3]});
    };
    call_to(0x2db2c2, third), call_to(0x1745e2, fourth_), call_to(0x1a1e70, fifth), call_to(0x1777eb, seventh), call_to(0x2b372e, eighth);
    call_to(0x292349, ninth), call_to(0x292ea9, ninth), jump(0x1c4455, tenth);
    jump(0x2d0970, near_), jump(0x2dae20, second);
    return true;
}
// These cannot be changed at once, so it is done by the game itself, in a moment of the frame when it is not there.
// A menu that a scene opens, such as the one of the party when somebody joins it, finds the texts of the scene in place
// of its own if a last line of it was still written after the opening. The game keeps where its own are.
static void own_texts() {
    if (game::menu() && game::saving() && at<void *>(0x2e1f468) && at<void *>(0x2e1ac50) != at<void *>(0x2e1f468)) call<void>(0x2d18d0), say("the texts of the menu again");
}
static void in_the_frame(bool yes) {
    static bool done;
    if (!near_ || yes == done) return;
    done = yes;
    for (auto &one : {std::pair<uint32_t, int>{0x1a25bd, 0x820}, {0x29b34c, 0x840}}) {
        int32_t way = yes ? int32_t(near_ + one.second - (game::base() + one.first + 5)) : one.first == 0x1a25bd ? 0x12de : int32_t(0xffff6dbf);
        auto *b = reinterpret_cast<uint8_t *>(&way);
        change(one.first, {0xe8, b[0], b[1], b[2], b[3]});
    }
}
// Only with the menu closed.
static void take_away() {
    if (!near_) return;
    ours(false), places_back();
    change(0x2db2c2, {0xe8, 0xa9, 0x34, 0x03, 0x00}), change(0x1745e2, {0xe8, 0x29, 0x64, 0x01, 0x00});
    change(0x1a1e70, {0xe8, 0x2b, 0x1a, 0x00, 0x00}), change(0x1777eb, {0xe8, 0xe0, 0xcc, 0xff, 0xff}), change(0x2b372e, {0xe8, 0x2d, 0x0f, 0xfd, 0xff});
    in_the_frame(false);
    change(0x2dae20, {0x48, 0x89, 0x5c, 0x24, 0x08}), change(0x2d0970, {0x48, 0x8b, 0x05, 0xd9, 0xa2});
}
}
