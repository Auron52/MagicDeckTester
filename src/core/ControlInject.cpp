// CONTROL-EFFECT INJECTION (core/ControlInject.h; the interface spec is docs/design/control-inject-harness.md).
// Every effect goes through the engine's own zone-change routes, so the goldfisher's watchers see it as the rules
// say they must: a destroyed creature DIES (OnCreatureDies: leaves-the-battlefield, dies watchers, persist /
// undying), a destroyed noncreature LEAVES (graveyard-entry and leave triggers: an Oblivion Ring returns its card),
// an exiled or bounced permanent leaves without dying, a discard is the shared discard hook (madness, Curator), a
// countered spell goes to the zone the counter names (CR 701.6a), with flashback's exile replacement (CR 702.34a)
// and a copy ceasing to exist (CR 707.10a). Nothing here runs unless a batch job armed it (Install).
#include "ControlInject.h"
#include <memory>

#include "GameState.h"
#include "HandEntry.h"
#include "SpellEffects.h"
#include "../cards/CardDatabase.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cstdio>
#include <stdexcept>

namespace ctrlinject
{
namespace
{
using ojson = nlohmann::ordered_json;

// Per-round record of the real game (index = round).
struct RoundRec
{
    bool                     seen        = false;   // a goldfisher turn of this round ended (OnTurnEnd)
    bool                     skipped     = false;
    int                      life        = 0;       // the passive opponent's life at the end of the round
    int                      poison      = 0;
    int                      opp_library = 0;
    int                      spells_cast = 0;       // GameState::spells_cast_this_turn at the end of the turn
    int                      life_gain   = 0;       // GameCtx::life_delta at that point (the `life` effects so far)
    int                      opp_turn_life = 0;     // net change of the opponent's life during its own turn(s)
    std::vector<std::string> spells;               // the goldfisher's spells reaching resolution this round
};

struct PendingReturn
{
    int         number = 0;
    int         owner  = 0;
    int         ret    = 0;
    int         effect = 0;
    std::string name;
};

struct GameCtx
{
    Spec                           spec;
    bool                           record     = false;
    std::string                    job;
    int                            gi         = -1;
    int                            start_life = 0;
    int                            life_delta = 0;    // net change of the opponent's life by `life` effects
    bool                           kill_on_opp_turn = false;   // the opponent lost during one of its own turns
    std::vector<RoundRec>          rounds;
    std::vector<PendingReturn>     returns;
    std::vector<std::vector<char>> hit;               // [effect][round]: applied (counters / tap) that round
    std::vector<int>               finalized;         // [effect]: counters logged through this round
    std::vector<char>              tax_on;            // [effect]: the tax is currently in force
    std::vector<char>              zt_on;             // [effect]: the zero_toughness lock is currently in force
    // looping: the Wave is inside a `loop:via=wave` effect's rounds (through round loop_to): under Opalescence it
    // exiles itself and comes back with fresh counters, so it neither fades nor spends by its policy meanwhile.
    struct WaveRt { bool alive = false; int counters = 0; bool looping = false; int loop_to = 0; };
    std::vector<WaveRt>            waves;             // [effect]: a `wave`'s state
    std::vector<int>               body_num;          // [effect]: a `body`'s / `perm`'s card number while it is ours (0 = none)
    std::vector<char>              deanimated;        // [effect]: a `body` whose `src=` (Opalescence) the goldfisher removed
    std::vector<int>               dead_ids;          // `id=`s of our permanents the GOLDFISHER removed (v5 Q5)
    bool                           has_src = false;   // some effect carries src= (a Q5 schedule)
    std::vector<char>              block_used;        // [effect]: a `block` pin was read
    std::vector<char>              attack_used;       // [effect]: an `attack` pin was read
    bool                           prepump_have = false;   // the pump census snapshot (SnapshotPrePump)
    int                            prepump_turn = -1;
    std::shared_ptr<GameState>     prepump;
    bool                           block_enum = false; // ctrl_block_enum: enumerate at every declaration (the sweep)
    std::vector<std::string>       zt_deaths;         // goldfisher permanents the lock killed this turn (logged at its end)
};

thread_local GameCtx t_ctx;
thread_local const GameState* t_real = nullptr;   // the installed REAL game's state (NoteZeroToughnessDeath)
thread_local bool    t_armed = false;

// ---- parsing -------------------------------------------------------------------------------------------------
std::string Trim(const std::string& s)
{
    std::size_t a = 0, b = s.size();
    while (a < b && (s[a] == ' ' || s[a] == '\t')) { ++a; }
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t')) { --b; }
    return s.substr(a, b - a);
}

bool ParseInt(const std::string& s, int& out)
{
    if (s.empty()) { return false; }
    std::size_t i = 0;
    bool neg = false;
    if (s[0] == '-') { neg = true; i = 1; }
    if (i >= s.size()) { return false; }
    long v = 0;
    for (; i < s.size(); ++i)
    {
        if (s[i] < '0' || s[i] > '9') { return false; }
        v = v * 10 + (s[i] - '0');
        if (v > 100000) { return false; }
    }
    out = static_cast<int>(neg ? -v : v);
    return true;
}

[[noreturn]] void Bad(const std::string& effect, const std::string& why)
{
    throw std::runtime_error("ctrl_inject: \"" + effect + "\": " + why);
}

bool ParseClass(const std::string& t, Class& c)
{
    if (t == "perm" || t == "permanent") { c = Class::Perm; return true; }
    if (t == "card" || t == "spell" || t == "any") { c = Class::Card; return true; }
    if (t == "land")        { c = Class::Land; return true; }
    if (t == "creature")    { c = Class::Creature; return true; }
    if (t == "nonland")     { c = Class::Nonland; return true; }
    if (t == "artifact")    { c = Class::Artifact; return true; }
    if (t == "enchantment") { c = Class::Enchantment; return true; }
    if (t == "noncreature") { c = Class::Noncreature; return true; }
    return false;
}

// A selector token: <i> | big | all | mv>=N | name=<Card Name>.
bool ParseSel(const std::string& t, Effect& e)
{
    int v = 0;
    if (ParseInt(t, v))
    {
        if (v < 0) { return false; }
        e.sel = Sel::Index; e.index = v; return true;
    }
    if (t == "big") { e.sel = Sel::Big; return true; }
    if (t == "all") { e.sel = Sel::All; return true; }
    if (t.rfind("mv>=", 0) == 0 && ParseInt(t.substr(4), v) && v >= 0) { e.sel = Sel::MvAtLeast; e.mv = v; return true; }
    if (t.rfind("name=", 0) == 0 && t.size() > 5) { e.sel = Sel::Name; e.name = t.substr(5); return true; }
    return false;
}

Effect ParseOne(const std::string& text)
{
    // Split on ':' -- except that a name= token takes the rest of the effect verbatim (a card name may hold ':').
    std::vector<std::string> tok;
    std::size_t at = 0;
    while (true)
    {
        const std::size_t c = text.find(':', at);
        std::string piece = Trim(text.substr(at, c == std::string::npos ? std::string::npos : c - at));
        if (piece.rfind("name=", 0) == 0) { tok.push_back(Trim(text.substr(at))); break; }
        tok.push_back(piece);
        if (c == std::string::npos) { break; }
        at = c + 1;
    }
    Effect e;
    e.text = text;
    const std::string k = tok[0];
    // Kind, and the prototype's aliases (kept so the probe's arms read the same).
    bool board = false, hand = false, spell = false;
    if      (k == "skip")            { e.kind = Kind::Skip; }
    else if (k == "destroy")         { e.kind = Kind::Destroy;    board = true; }
    else if (k == "exile")           { e.kind = Kind::Exile;      board = true; }
    else if (k == "exile_until")     { e.kind = Kind::ExileUntil; board = true; }
    else if (k == "bounce")          { e.kind = Kind::Bounce;     board = true; }
    else if (k == "tap")             { e.kind = Kind::Tap;        board = true; }
    else if (k == "land")            { e.kind = Kind::Destroy;    board = true; e.cls = Class::Land; }
    else if (k == "creature")        { e.kind = Kind::Destroy;    board = true; e.cls = Class::Creature; }
    else if (k == "nonland")         { e.kind = Kind::Destroy;    board = true; e.cls = Class::Nonland; }
    else if (k == "bigcrt")          { e.kind = Kind::Destroy;    board = true; e.cls = Class::Creature; e.sel = Sel::Big; }
    else if (k == "sweep")           { e.kind = Kind::Destroy;    board = true; e.cls = Class::Creature; e.sel = Sel::All; }
    else if (k == "discard")         { e.kind = Kind::Discard;    hand = true;  e.cls = Class::Card; }
    else if (k == "bigdisc")         { e.kind = Kind::Discard;    hand = true;  e.cls = Class::Nonland; e.sel = Sel::Big; }
    else if (k == "tax")             { e.kind = Kind::Tax; }
    else if (k == "life")            { e.kind = Kind::Life; }
    else if (k == "counter")         { e.kind = Kind::Counter;       spell = true; e.cls = Class::Card; }
    else if (k == "counter_to_hand") { e.kind = Kind::CounterToHand; spell = true; e.cls = Class::Card; }
    else if (k == "counter_to_top")  { e.kind = Kind::CounterToTop;  spell = true; e.cls = Class::Card; }
    else if (k == "zero_toughness")  { e.kind = Kind::ZeroToughness; e.cls = Class::Land; e.sel = Sel::All; }
    else if (k == "wave")            { e.kind = Kind::Wave;          e.cls = Class::Creature; }
    else if (k == "body")            { e.kind = Kind::Body;          e.cls = Class::Creature; }
    else if (k == "perm")            { e.kind = Kind::Perm;          e.cls = Class::Enchantment; }
    else if (k == "block")           { e.kind = Kind::Block; }
    else if (k == "attack")          { e.kind = Kind::Attack; }
    else { Bad(text, "unknown kind \"" + k + "\""); }
    if (tok.size() < 2 || tok[1].empty()) { Bad(text, "missing round"); }
    {
        const std::string& r = tok[1];
        const std::size_t dash = r.find('-');
        int a = 0, b = 0;
        if (dash == std::string::npos) { if (!ParseInt(r, a)) { Bad(text, "bad round \"" + r + "\""); } b = a; }
        else if (!ParseInt(r.substr(0, dash), a) || !ParseInt(r.substr(dash + 1), b)) { Bad(text, "bad rounds \"" + r + "\""); }
        if (a < 1 || b < a) { Bad(text, "rounds must satisfy 1 <= from <= to"); }
        e.from = a; e.to = b;
    }
    bool have_amount = false, have_class = false;
    for (std::size_t i = 2; i < tok.size(); ++i)
    {
        const std::string& t = tok[i];
        int v = 0;
        // OUR PERMANENTS AS OBJECTS (v5 Q5; harness doc section 13): src= on the effects a permanent of ours makes,
        // id= / grove / hexproof on the permanents themselves.
        if (t.rfind("src=", 0) == 0 && (e.kind == Kind::Wave || e.kind == Kind::Exile || e.kind == Kind::ExileUntil
                                        || e.kind == Kind::ZeroToughness || e.kind == Kind::Tax || e.kind == Kind::Body))
        {
            const std::string body = t.substr(4);
            std::size_t a = 0;
            while (a <= body.size())
            {
                const std::size_t bar = body.find('|', a);
                const std::string grp = body.substr(a, bar == std::string::npos ? std::string::npos : bar - a);
                std::vector<int> ids;
                std::size_t b = 0;
                while (b <= grp.size())
                {
                    const std::size_t comma = grp.find(',', b);
                    const std::string one = grp.substr(b, comma == std::string::npos ? std::string::npos : comma - b);
                    int id = 0;
                    if (!ParseInt(one, id) || id <= 0) { Bad(text, "src= takes card numbers > 0: src=a,b|c"); }
                    ids.push_back(id);
                    if (comma == std::string::npos) { break; }
                    b = comma + 1;
                }
                e.src.push_back(std::move(ids));
                if (bar == std::string::npos) { break; }
                a = bar + 1;
            }
            continue;
        }
        if (e.kind == Kind::Body || e.kind == Kind::Perm)
        {
            if (t.rfind("id=", 0) == 0)
            {
                if (!ParseInt(t.substr(3), v) || v <= 0) { Bad(text, "id= takes a card number > 0"); }
                e.id = v;
                continue;
            }
            if (t == "grove")    { e.grove = true; continue; }
            if (t == "hexproof") { e.hexproof = true; continue; }
        }
        if (e.kind == Kind::Perm)
        {
            // perm:R[-R2]:MV[:hexproof][:grove][:id=N][:name=X]
            if (!have_amount && ParseInt(t, v) && v >= 0 && v <= 99) { e.perm_mv = v; have_amount = true; continue; }
            if (t.rfind("name=", 0) == 0) { e.name = t.substr(5); continue; }
            Bad(text, "perm takes its mana value, hexproof, grove, id=N and name=X only");
        }
        if (e.kind == Kind::Tax || e.kind == Kind::Life)
        {
            if (ParseInt(t, v) && !have_amount) { e.amount = v; have_amount = true; continue; }
            if (e.kind == Kind::Tax)
            {
                if (t == "all")         { e.tax_class = TaxClass::All; continue; }
                if (t == "noncreature") { e.tax_class = TaxClass::Noncreature; continue; }
                if (t == "creature")    { e.tax_class = TaxClass::Creature; continue; }
            }
            Bad(text, "unexpected field \"" + t + "\"");
        }
        if (e.kind == Kind::Skip) { Bad(text, "skip takes no field"); }
        if (e.kind == Kind::Block)
        {
            if (!have_amount && ParseInt(t, v) && v >= 0) { e.index = v; have_amount = true; continue; }
            Bad(text, "block takes one candidate index >= 0 only (block:R:i)");
        }
        if (e.kind == Kind::Attack)
        {
            if (!have_amount && ParseInt(t, v) && v >= 0) { e.index = v; have_amount = true; continue; }
            Bad(text, "attack takes one hold mask >= 0 only (attack:R:M)");
        }
        if (e.kind == Kind::Body)
        {
            // body:R[-R2]:P/T[:<keyword>..][:name=X] (design 5.6.1 step 2)
            const std::size_t sl = t.find('/');
            int pw = 0, tg = 0;
            if (sl != std::string::npos && ParseInt(t.substr(0, sl), pw) && ParseInt(t.substr(sl + 1), tg))
            {
                if (pw < 0 || tg < 1 || pw > 99 || tg > 99) { Bad(text, "body P/T must be 0..99 / 1..99"); }
                e.body_power = pw; e.body_tough = tg; have_amount = true;
                continue;
            }
            if (t.rfind("name=", 0) == 0) { e.name = t.substr(5); continue; }
            static const std::pair<const char*, Keyword> kKw[] = {
                { "flying", Keyword::Flying }, { "reach", Keyword::Reach }, { "first_strike", Keyword::FirstStrike },
                { "double_strike", Keyword::DoubleStrike }, { "deathtouch", Keyword::Deathtouch },
                { "lifelink", Keyword::Lifelink }, { "vigilance", Keyword::Vigilance }, { "trample", Keyword::Trample },
                { "menace", Keyword::Menace }, { "indestructible", Keyword::Indestructible },
                { "defender", Keyword::Defender } };
            bool kw = false;
            for (const auto& [nm, kv] : kKw) { if (t == nm) { e.body_kws.push_back(static_cast<int>(kv)); kw = true; } }
            if (kw) { continue; }
            Bad(text, "body takes P/T, keywords (flying, reach, first_strike, double_strike, deathtouch, lifelink, "
                      "vigilance, trample, menace, indestructible, defender, hexproof), grove, id=N, src=.. and name=X only");
        }
        if (t.rfind("ret=", 0) == 0 && (e.kind == Kind::ExileUntil || e.kind == Kind::Wave) && ParseInt(t.substr(4), v))
        { e.ret = v; continue; }
        if (t.rfind("at=", 0) == 0 && board && e.kind != Kind::Tap)
        {
            const std::string a = t.substr(3);
            if      (a == "start")        { e.at_start = true;  e.at_combat = false; }
            else if (a == "combat")       { e.at_start = false; e.at_combat = true; }
            else if (a == "start+combat") { e.at_start = true;  e.at_combat = true; }
            else { Bad(text, "at= takes start, combat or start+combat"); }
            continue;
        }
        if (e.kind == Kind::ZeroToughness)
        {
            if (t.rfind("mv<=", 0) == 0 && ParseInt(t.substr(4), v) && v >= 0 && v <= 254) { e.mv_max = v; continue; }
            Class c;
            if (!have_class && ParseClass(t, c)) { e.cls = c; have_class = true; continue; }
            Bad(text, "zero_toughness takes a class and mv<=N only (it takes every match)");
        }
        if (e.kind == Kind::Wave)
        {
            if (t == "counters=inf") { e.counters = -1; continue; }
            if (t.rfind("counters=", 0) == 0 && ParseInt(t.substr(9), v) && v >= 0) { e.counters = v; continue; }
            if (t.rfind("policy=", 0) == 0)
            {
                const std::string a = t.substr(7);
                if      (a == "greedy")   { e.policy = WavePolicy::Greedy; }
                else if (a == "reserve1") { e.policy = WavePolicy::Reserve1; }
                else if (a == "reserve2") { e.policy = WavePolicy::Reserve2; }
                else if (a == "biggest")  { e.policy = WavePolicy::Biggest; }
                else { Bad(text, "policy= takes greedy, reserve1, reserve2 or biggest"); }
                continue;
            }
            Bad(text, "wave takes counters=N|inf, policy=<name> and ret=R only");
        }
        // The Wave + Opalescence loop (S10): every legal Wave target, exiled for good; `via=wave` couples it to the
        // spec's own earlier `wave` (harness doc section 12).
        if (e.kind == Kind::Exile && t == "loop")     { e.sel = Sel::All; e.loop = true; continue; }
        if (e.kind == Kind::Exile && t == "via=wave") { e.via_wave = true; continue; }
        Class c;
        if (!have_class && ParseClass(t, c)) { e.cls = c; have_class = true; continue; }
        if (ParseSel(t, e)) { continue; }
        Bad(text, "unexpected field \"" + t + "\"");
    }
    if (e.loop && (e.cls != Class::Creature || e.sel != Sel::All)) { Bad(text, "the loop selector takes the creature class and no other selector"); }
    if (e.via_wave && !e.loop) { Bad(text, "via=wave belongs to the loop selector"); }
    if (e.kind == Kind::Tax)
    {
        if (!have_amount || e.amount < 1) { Bad(text, "tax needs an amount >= 1"); }
        if (e.amount > (e.tax_class == TaxClass::All ? 255 : 15)) { Bad(text, "tax amount too large"); }
    }
    if (e.kind == Kind::Life && (!have_amount || e.amount < 1)) { Bad(text, "life needs an amount >= 1"); }
    if (e.kind == Kind::Body && !have_amount) { Bad(text, "body needs its P/T"); }
    if (e.kind == Kind::Perm && !have_amount) { Bad(text, "perm needs its mana value"); }
    if (e.kind == Kind::Block && !have_amount) { Bad(text, "block needs its candidate index (block:R:i)"); }
    if (e.kind == Kind::Block && e.to != e.from) { Bad(text, "block takes one round"); }
    if (e.kind == Kind::Attack && !have_amount) { Bad(text, "attack needs its hold mask (attack:R:M)"); }
    if (e.kind == Kind::Attack && e.to != e.from) { Bad(text, "attack takes one round"); }
    if (e.kind == Kind::ExileUntil && e.ret <= e.to) { Bad(text, "exile_until needs ret=<round> after its last round"); }
    if (e.kind == Kind::Wave && e.to != e.from) { Bad(text, "wave takes one round (the round it enters)"); }
    if (e.kind == Kind::Wave && e.ret != 0 && e.ret <= e.from) { Bad(text, "wave's ret=<round> must follow its round"); }
    if (spell && e.sel == Sel::Big) { Bad(text, "a counter cannot use `big` (the round's later spells are unknown)"); }
    if (hand && e.cls == Class::Perm) { e.cls = Class::Card; }
    if ((board) && e.cls == Class::Card) { e.cls = Class::Perm; }
    return e;
}

// ---- state helpers -------------------------------------------------------------------------------------------
const Card& Typed(const Card& c)
{
    const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
    return d != nullptr ? d->card : c;
}

bool PermIsCreature(const Permanent& p) { return p.card.IsCreature() || p.is_animated; }

bool PermMatches(const Permanent& p, Class c)
{
    switch (c)
    {
    case Class::Perm: case Class::Card: return true;
    case Class::Land:        return p.card.IsLand();
    case Class::Creature:    return PermIsCreature(p);
    case Class::Nonland:     return !p.card.IsLand();
    case Class::Artifact:    return p.card.HasType(CardType::Artifact);
    case Class::Enchantment: return p.card.IsEnchantment();
    case Class::Noncreature: return !PermIsCreature(p);
    }
    return false;
}

bool CardMatches(const Card& typed, Class c)
{
    switch (c)
    {
    case Class::Perm: case Class::Card: return true;
    case Class::Land:        return typed.IsLand();
    case Class::Creature:    return typed.IsCreature();
    case Class::Nonland:     return !typed.IsLand();
    case Class::Artifact:    return typed.HasType(CardType::Artifact);
    case Class::Enchantment: return typed.IsEnchantment();
    case Class::Noncreature: return !typed.IsCreature();
    }
    return false;
}

bool InRounds(const Effect& e, int r) { return r >= e.from && r <= e.to; }

RoundRec& Rec(int r)
{
    if (r < 0) { r = 0; }
    if (static_cast<int>(t_ctx.rounds.size()) <= r) { t_ctx.rounds.resize(static_cast<std::size_t>(r) + 1); }
    return t_ctx.rounds[static_cast<std::size_t>(r)];
}

char& Hit(int k, int r)
{
    auto& v = t_ctx.hit[static_cast<std::size_t>(k)];
    if (static_cast<int>(v.size()) <= r) { v.resize(static_cast<std::size_t>(r) + 1, 0); }
    return v[static_cast<std::size_t>(r)];
}

// The opponent-state features of docs/design/control-scoring-mode.md section 7 (stage 1), read off the
// goldfisher (the gauntlet deck being disrupted) at the moment the effect meets it.
ojson Features(const GameState& s)
{
    const int me = s.active_player_index;
    int lands_bf = 0, creatures = 0, nonland_perms = 0, untapped_lands = 0;
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != me) { continue; }
        if (p.card.IsLand()) { ++lands_bf; if (!p.tapped) { ++untapped_lands; } }
        else { ++nonland_perms; }
        if (PermIsCreature(p)) { ++creatures; }
    }
    int lands_hand = 0, nonland_hand = 0, staged = 0;
    const Player& pl = s.players[static_cast<std::size_t>(me)];
    for (const Card& c : pl.hand)
    {
        if (c.m_is_staged) { ++staged; continue; }
        if (Typed(c).IsLand()) { ++lands_hand; } else { ++nonland_hand; }
    }
    const int r = s.turn_number;
    int spells_round = 0, spells_prev = 0;
    if (r >= 0 && r < static_cast<int>(t_ctx.rounds.size()))
    { spells_round = static_cast<int>(t_ctx.rounds[static_cast<std::size_t>(r)].spells.size()); }
    if (r - 1 >= 0 && r - 1 < static_cast<int>(t_ctx.rounds.size()))
    {
        const RoundRec& pr = t_ctx.rounds[static_cast<std::size_t>(r - 1)];
        spells_prev = pr.skipped ? 0 : pr.spells_cast;
    }
    ojson f;
    f["lands_bf"]          = lands_bf;
    f["untapped_lands"]    = untapped_lands;
    f["lands_hand"]        = lands_hand;
    f["creatures"]         = creatures;
    f["nonland_perms"]     = nonland_perms;
    f["nonland_hand"]      = nonland_hand;
    f["hand"]              = static_cast<int>(pl.hand.size()) - staged;
    f["staged"]            = staged + static_cast<int>(pl.staged_cards.size());
    f["library"]           = static_cast<int>(pl.library.size());
    f["spells_this_round"] = spells_round;
    f["spells_last_round"] = spells_prev;
    f["opp_life"]          = s.Opponent().life;
    return f;
}

void Emit(const char* tag, const ojson& j)
{
    const std::string line = j.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
    std::fprintf(stderr, "[%s] %s\n", tag, line.c_str());
}

ojson Head(const GameState& s, int k, const Effect& e)
{
    ojson j;
    j["job"]    = t_ctx.job;
    j["gi"]     = t_ctx.gi;
    j["round"]  = s.turn_number;
    j["effect"] = e.text;
    j["n"]      = k;
    j["kind"]   = KindName(e.kind);
    return j;
}

void PlayEvent(const GameState& s, const std::string& text)
{
    if (g_play_event_sink && !g_tap_speculating) { EmitPlayEvent(s.turn_number, "ctrl_inject", "\xE2\x9B\x94 " + text); }
}

// One candidate, for selection and the logged candidate list.
struct Cand
{
    int         key   = 0;   // battlefield m_number / hand m_number
    std::string name;
    int         mv    = 0;
    int         power = 0;
};

std::vector<int> Choose(const Effect& e, const std::vector<Cand>& c)
{
    std::vector<int> out;
    switch (e.sel)
    {
    case Sel::Index:
        if (e.index < static_cast<int>(c.size())) { out.push_back(e.index); }
        break;
    case Sel::All:
        for (int i = 0; i < static_cast<int>(c.size()); ++i) { out.push_back(i); }
        break;
    case Sel::Big:
    {
        int best = -1;
        for (int i = 0; i < static_cast<int>(c.size()); ++i)
        {
            const int v = e.cls == Class::Creature ? c[static_cast<std::size_t>(i)].power : c[static_cast<std::size_t>(i)].mv;
            if (best < 0 || v > (e.cls == Class::Creature ? c[static_cast<std::size_t>(best)].power
                                                          : c[static_cast<std::size_t>(best)].mv))
            { best = i; }
        }
        if (best >= 0) { out.push_back(best); }
        break;
    }
    case Sel::MvAtLeast:
        for (int i = 0; i < static_cast<int>(c.size()); ++i)
        { if (c[static_cast<std::size_t>(i)].mv >= e.mv) { out.push_back(i); break; } }
        break;
    case Sel::Name:
        for (int i = 0; i < static_cast<int>(c.size()); ++i)
        { if (c[static_cast<std::size_t>(i)].name == e.name) { out.push_back(i); break; } }
        break;
    }
    return out;
}

ojson Names(const std::vector<Cand>& c)
{
    ojson a = ojson::array();
    for (const Cand& x : c) { a.push_back(x.name); }
    return a;
}

int FindBf(const GameState& s, int number)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == number) { return i; } }
    return -1;
}

// ---- OUR PERMANENTS AS OBJECTS (control-mode v5 Q5; harness doc section 13) -------------------------------------
// A `perm` / `body` with id=N stands for the control game's permanent N. When the GOLDFISHER removes it (destroy,
// exile, bounce: whatever took it off the battlefield other than the harness's own leave), N is dead for the rest of
// the replay: a later `perm` / `body` of N does not enter, and every effect whose `src=` needs N stops as the real
// card would (SrcHolds). The mapping is one-way: the control game itself never sees the loss.
bool IdDead(int id)
{
    return id > 0 && std::find(t_ctx.dead_ids.begin(), t_ctx.dead_ids.end(), id) != t_ctx.dead_ids.end();
}

// The battlefield number of our permanent `id` while it is on the battlefield, else 0.
int IdNumber(const GameState& s, int id)
{
    for (std::size_t k = 0; k < t_ctx.spec.size(); ++k)
    {
        const Effect& e = t_ctx.spec[k];
        if ((e.kind != Kind::Perm && e.kind != Kind::Body) || e.id != id || t_ctx.body_num[k] == 0) { continue; }
        if (FindBf(s, t_ctx.body_num[k]) >= 0) { return t_ctx.body_num[k]; }
    }
    return 0;
}

// Does every `src=` group of e hold? A group holds unless the goldfisher removed one of its permanents and none of
// the others is on the battlefield now -- so a group whose permanents the schedule never materialised (a "without
// permanent" row, a pre-Q5 spec) always holds, exactly as before.
bool SrcHolds(const GameState& s, const Effect& e)
{
    for (const std::vector<int>& g : e.src)
    {
        bool dead = false, alive = false;
        for (int id : g) { if (IdDead(id)) { dead = true; } else if (IdNumber(s, id) != 0) { alive = true; } }
        if (dead && !alive) { return false; }
    }
    return true;
}

// Sterling Grove's shroud ("Other enchantments you control have shroud"), on the permanents written `hexproof`: it
// holds unless the goldfisher removed a Grove and no other Grove of ours is on the battlefield.
bool GroveShroudHolds(const GameState& s)
{
    bool dead = false, alive = false;
    for (std::size_t k = 0; k < t_ctx.spec.size(); ++k)
    {
        const Effect& e = t_ctx.spec[k];
        if (!e.grove || (e.kind != Kind::Perm && e.kind != Kind::Body)) { continue; }
        if (IdDead(e.id)) { dead = true; }
        if (t_ctx.body_num[k] != 0 && FindBf(s, t_ctx.body_num[k]) >= 0) { alive = true; }
    }
    return !dead || alive;
}

// Can the control player's Parallax Wave TARGET this permanent ("Exile target creature")? The engine's own Wave
// predicate (FadeExileTargetLegal: a creature, no shroud, no hexproof against an opponent; CR 702.18a / 702.11b) plus
// protection from everything (CR 702.16b; Progenitus), the one protection the engine carries. Not modelled: other
// protection (the pool has no static protection from white; Spirit Mantle's protection from creatures would stop the
// LOOP, where Opalescence makes the Wave a creature, but its card data does not carry it), a protection granted in
// response (Mother of Runes), and ward (its cost is taken as paid).
bool WaveTargetLegal(const GameState& s, const Permanent& p, int control_player)
{
    if (!FadeExileTargetLegal(s, p, control_player)) { return false; }
    const CardDefinition* d = p.def_absent ? nullptr : CardDatabase::Instance().LookupCached(p.card);
    return d == nullptr || !d->params.protection_from_everything;
}

// The goldfisher's permanents of the effect's class. A single-target effect TARGETS, so shroud and hexproof
// (the control player is an opponent, CR 702.11b / 702.18a) make a permanent no candidate; an `all` effect does
// not target and takes them too. `untapped_only`: the tap effect's candidates.
std::vector<Cand> BoardCands(const GameState& s, const Effect& e, bool untapped_only)
{
    std::vector<Cand> out;
    const int me = s.active_player_index;
    const bool targeted = e.sel != Sel::All;
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != me || !PermMatches(p, e.cls)) { continue; }
        if (untapped_only && p.tapped) { continue; }
        if (e.loop ? !WaveTargetLegal(s, p, 1 - me)
                   : targeted && (PermanentHasShroud(p, s) || OpposingHexproof(s, p, 1 - me))) { continue; }
        Cand c;
        c.key   = p.card.m_number;
        c.name  = p.card.m_name.str();
        c.mv    = p.card.m_mana_cost.ManaValue();
        c.power = PermIsCreature(p) ? p.EffectivePower() : 0;
        out.push_back(std::move(c));
    }
    return out;
}

std::vector<Cand> HandCands(const GameState& s, const Effect& e)
{
    std::vector<Cand> out;
    const Player& pl = s.players[static_cast<std::size_t>(s.active_player_index)];
    for (const Card& c : pl.hand)
    {
        if (c.m_is_staged) { continue; }   // a staged card is in exile (castable from there), not the hand
        const Card& t = Typed(c);
        if (!CardMatches(t, e.cls)) { continue; }
        Cand x;
        x.key  = c.m_number;
        x.name = t.m_name.str();
        x.mv   = t.m_mana_cost.ManaValue();
        out.push_back(std::move(x));
    }
    return out;
}

// DESTROY, as one simultaneous event (DestroyRemoveTogether / DestroyFireTogether: indestructible stays, CR
// 702.12b; unearth exiles instead, CR 702.84a; a token ceases to exist; the dies / leave cascade fires). Umbra armor
// (CR 702.89a) is applied first: "If enchanted permanent would be destroyed, instead remove all damage marked on it
// and destroy this Aura."
void DoDestroy(GameState& s, const std::vector<int>& numbers, std::vector<std::string>& outcome)
{
    const int destroyer = 1 - s.active_player_index;
    std::vector<int> go;
    for (int num : numbers)
    {
        const int bi = FindBf(s, num);
        if (bi < 0) { outcome.push_back("gone"); continue; }
        Permanent& p = s.battlefield[static_cast<std::size_t>(bi)];
        if (PermanentIndestructible(s, p)) { outcome.push_back("indestructible"); continue; }   // read before any leaves
        if (ConsumeRegenShield(s, p)) { outcome.push_back("regenerated"); continue; }          // P9 (CR 701.15)
        int umbra = 0;
        std::string umbra_name;
        for (const Permanent& a : s.battlefield)
        {
            if (a.aura_attached_to != num || a.card.m_number == num) { continue; }
            if (!Typed(a.card).HasKeyword(Keyword::UmbraArmor) && !a.card.HasKeyword(Keyword::UmbraArmor)) { continue; }
            umbra = a.card.m_number;
            umbra_name = a.card.m_name.str();
            break;
        }
        if (umbra != 0)
        {
            p.damage = 0;
            go.push_back(umbra);
            outcome.push_back("umbra armor: " + umbra_name + " destroyed instead");
            continue;
        }
        go.push_back(num);
        outcome.push_back("destroyed");
    }
    std::vector<DestroyedTogether> gone;
    std::vector<Permanent> unearth_left;
    DestroyRemoveTogether(s, go, "Control effect", gone, unearth_left);
    DestroyFireTogether(s, destroyer, gone, unearth_left);
}

void ProcessReturns(GameState& s, bool& changed);   // below

// A `loop:via=wave` effect (spec position k): does the Wave + Opalescence loop run at this point? It runs through the
// spec's own EARLIER `wave` when there is one -- the replay's Wave, with whatever its policy has spent, so a Wave
// that emptied itself before Opalescence arrived cannot start the loop (the stage-2 S9 caveat) -- and through a fresh
// Wave when the spec holds none (the real game's Wave entered with the loop). Starting takes a fade counter: the Wave
// exiles ITSELF, so its leave trigger returns every card it had exiled (new objects, their ETBs fire; the loop then
// exiles them for good if the Wave can target them) and the Wave with fresh counters. While looping it neither fades
// nor spends by its policy (WaveUpkeep, ApplyWave); after the loop's last round it carries on from fresh counters.
bool LoopLive(GameState& s, int k, const Effect& e, bool& changed)
{
    if (!e.via_wave) { return true; }
    int waves = 0, pick = -1;
    for (int j = 0; j < k; ++j)
    {
        const Effect& we = t_ctx.spec[static_cast<std::size_t>(j)];
        if (we.kind != Kind::Wave) { continue; }
        ++waves;
        GameCtx::WaveRt& w = t_ctx.waves[static_cast<std::size_t>(j)];
        if (!w.alive) { continue; }
        if (w.looping) { w.loop_to = std::max(w.loop_to, e.to); return true; }
        if (we.counters >= 0 && w.counters == 0) { continue; }
        const int have = we.counters < 0 ? 1 << 20 : w.counters;
        const int best = pick < 0 ? -1 : (t_ctx.spec[static_cast<std::size_t>(pick)].counters < 0
                                          ? 1 << 20 : t_ctx.waves[static_cast<std::size_t>(pick)].counters);
        if (have > best) { pick = j; }
    }
    if (waves == 0) { return true; }
    if (pick < 0) { return false; }
    const Effect& we = t_ctx.spec[static_cast<std::size_t>(pick)];
    GameCtx::WaveRt& w = t_ctx.waves[static_cast<std::size_t>(pick)];
    ojson j = Head(s, pick, we);
    j["phase"] = "loop";
    j["loop_effect"] = k;
    j["counters_before"] = w.counters;
    w.looping = true;
    w.loop_to = e.to;
    if (we.counters >= 0) { w.counters = we.counters; }
    int back = 0;
    for (PendingReturn& pr : t_ctx.returns) { if (pr.effect == pick) { pr.ret = s.turn_number; ++back; } }
    j["count"] = back;
    j["applied"] = 1;
    Emit("ctrl-inject", j);
    PlayEvent(s, "control effect " + we.text + ": the Wave + Opalescence loop starts (the Wave exiles itself)");
    if (back > 0) { ProcessReturns(s, changed); }
    return true;
}

// The `skip` / range bookkeeping and every per-effect application at the round's start.
void ApplyBoard(GameState& s, int k, const Effect& e, bool& changed, const char* point = nullptr)
{
    ojson j = Head(s, k, e);
    if (point != nullptr) { j["point"] = point; }
    j["features"] = Features(s);
    if (!SrcHolds(s, e))
    {
        j["count"] = 0;
        j["candidates"] = ojson::array();
        j["applied"] = 0;
        j["why"] = "source removed: the goldfisher removed the permanent this effect needs";
        Emit("ctrl-inject", j);
        return;
    }
    if (e.loop && !LoopLive(s, k, e, changed))
    {
        j["count"] = 0;
        j["candidates"] = ojson::array();
        j["applied"] = 0;
        j["why"] = "no live Wave: the replay's Wave is gone or has no fade counter to start the loop";
        Emit("ctrl-inject", j);
        return;
    }
    const std::vector<Cand> cands = BoardCands(s, e, false);
    const std::vector<int> pick = Choose(e, cands);
    j["count"]      = static_cast<int>(cands.size());
    j["candidates"] = Names(cands);
    std::vector<int> nums;
    ojson what = ojson::array();
    for (int i : pick) { nums.push_back(cands[static_cast<std::size_t>(i)].key); what.push_back(cands[static_cast<std::size_t>(i)].name); }
    std::vector<std::string> outcome;
    std::vector<bool> was_token;
    for (int num : nums)
    {
        const int bi = FindBf(s, num);
        was_token.push_back(bi >= 0 && (s.battlefield[static_cast<std::size_t>(bi)].is_token
                                        || GameState::IsSpawnNumber(num)));
    }
    if (!nums.empty())
    {
        const std::string label = "control effect " + e.text;
        if (e.kind == Kind::Destroy) { DoDestroy(s, nums, outcome); }
        else if (e.kind == Kind::Exile || e.kind == Kind::ExileUntil)
        {
            ResolveCastTriggerTargets(s, 1 - s.active_player_index, "Control effect", nums, /*destroy=*/false);
        }
        else if (e.kind == Kind::Bounce)
        {
            for (int num : nums)
            {
                const int bi = FindBf(s, num);
                if (bi >= 0) { ReturnPermanentToOwnersHand(s, bi, "Control effect"); }
            }
            SweepOrphanedAuras(s);
        }
        PlayEvent(s, label + ": " + what.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace));
    }
    int applied = 0;
    for (std::size_t i = 0; i < nums.size(); ++i)
    {
        const bool left = FindBf(s, nums[i]) < 0;
        if (e.kind != Kind::Destroy) { outcome.push_back(left ? (was_token[i] ? "token: ceases to exist" : "left") : "stayed"); }
        // A destroy counts what it destroyed, even when the card is back already (persist, undying).
        if (e.kind == Kind::Destroy ? outcome[i] == "destroyed" : left) { ++applied; }
        if (left && e.kind == Kind::ExileUntil && !was_token[i])
        {
            for (const Card& c : s.exile)
            {
                if (c.m_number != nums[i]) { continue; }
                PendingReturn pr;
                pr.number = nums[i];
                pr.owner  = s.active_player_index;
                pr.ret    = e.ret;
                pr.effect = k;
                pr.name   = c.m_name.str();
                t_ctx.returns.push_back(std::move(pr));
                break;
            }
        }
    }
    // Umbra armor saved the creature but destroyed its Aura: a change all the same.
    for (const std::string& o : outcome) { if (o.rfind("umbra", 0) == 0) { changed = true; } }
    if (e.kind == Kind::ExileUntil) { j["ret"] = e.ret; }
    j["applied"] = applied;
    j["what"]    = what;
    j["outcome"] = outcome;
    if (applied > 0) { changed = true; }
    Emit("ctrl-inject", j);
}

void ApplyDiscard(GameState& s, int k, const Effect& e, bool& changed)
{
    ojson j = Head(s, k, e);
    j["features"] = Features(s);
    const std::vector<Cand> cands = HandCands(s, e);
    const std::vector<int> pick = Choose(e, cands);
    j["count"]      = static_cast<int>(cands.size());
    j["candidates"] = Names(cands);
    ojson what = ojson::array();
    std::vector<MadnessPending> mq;
    int applied = 0;
    const int me = s.active_player_index;
    for (int i : pick)
    {
        const int num = cands[static_cast<std::size_t>(i)].key;
        const Player& pl = s.players[static_cast<std::size_t>(me)];
        int hi = -1;
        for (int h = 0; h < static_cast<int>(pl.hand.size()); ++h)
        { if (pl.hand[static_cast<std::size_t>(h)].m_number == num) { hi = h; break; } }
        if (hi < 0) { continue; }
        DiscardCardFromHand(s, me, hi, &mq, "control effect");
        what.push_back(cands[static_cast<std::size_t>(i)].name);
        ++applied;
    }
    if (!mq.empty()) { ResolvePendingMadness(s, mq, MadnessWindowNow(s), MadnessPin{}, "control effect"); }
    if (applied > 0)
    {
        changed = true;
        PlayEvent(s, "control effect " + e.text + ": discards " + what.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace));
    }
    j["applied"] = applied;
    j["what"]    = what;
    Emit("ctrl-inject", j);
}

void ApplyLife(GameState& s, int k, const Effect& e, bool& changed)
{
    ojson j = Head(s, k, e);
    j["features"] = Features(s);
    const int before = s.Opponent().life;
    // The passive opponent IS the control deck: its gain goes through the shared opponent-gain route, so a
    // Tainted Remedy flips it, a Screaming Nemesis lockout or a "players can't gain life" static stops it.
    OpponentGainsLife(s, s.active_player_index, e.amount, "control effect");
    const int delta = s.Opponent().life - before;
    t_ctx.life_delta += delta;
    j["amount"]  = e.amount;
    j["delta"]   = delta;
    j["count"]   = 1;
    j["applied"] = delta != 0 ? 1 : 0;
    if (delta != 0) { changed = true; PlayEvent(s, "control effect " + e.text + ": the opponent's life " + std::to_string(before) + " -> " + std::to_string(s.Opponent().life)); }
    Emit("ctrl-inject", j);
}

// The tax in force this round: the sum over every active tax effect, per class.
void RecomputeTax(GameState& s, bool& changed)
{
    int all = 0, nonc = 0, crt = 0;
    for (std::size_t k = 0; k < t_ctx.spec.size(); ++k)
    {
        const Effect& e = t_ctx.spec[k];
        if (e.kind != Kind::Tax) { continue; }
        const bool on = InRounds(e, s.turn_number) && SrcHolds(s, e);   // v5 Q5: its source removed -> off
        if (on)
        {
            if (e.tax_class == TaxClass::All) { all += e.amount; }
            else if (e.tax_class == TaxClass::Noncreature) { nonc += e.amount; }
            else { crt += e.amount; }
        }
        if (on != (t_ctx.tax_on[k] != 0))
        {
            t_ctx.tax_on[k] = on ? 1 : 0;
            ojson j = Head(s, static_cast<int>(k), e);
            j["phase"]   = on ? "start" : "end";
            j["amount"]  = e.amount;
            j["class"]   = e.tax_class == TaxClass::All ? "all" : (e.tax_class == TaxClass::Noncreature ? "noncreature" : "creature");
            j["count"]   = 1;
            j["applied"] = on ? 1 : 0;
            j["features"] = Features(s);
            Emit("ctrl-inject", j);
        }
    }
    all  = std::min(all, 255);
    nonc = std::min(nonc, 15);
    crt  = std::min(crt, 15);
    const std::uint8_t a = static_cast<std::uint8_t>(all);
    const std::uint8_t sp = static_cast<std::uint8_t>((crt << 4) | nonc);
    if (a != s.ctrl_tax_all || sp != s.ctrl_tax_split)
    {
        s.ctrl_tax_all = a;
        s.ctrl_tax_split = sp;
        changed = true;
        PlayEvent(s, "control effect: the goldfisher's spells now cost {" + std::to_string(all) + "} more (+{"
                     + std::to_string(nonc) + "} noncreature, +{" + std::to_string(crt) + "} creature)");
    }
}

// zero_toughness: the lock in force this round (the FIRST active zero_toughness effect; GameState::ctrl_zt), and the
// lock's SBA over what is already on the battlefield. Logged as it starts and ends.
void RecomputeZt(GameState& s, bool& changed)
{
    const int me = s.active_player_index;
    std::uint8_t zt = 0, mv = 0;
    std::int32_t src[2] = { 0, 0 };
    for (std::size_t k = 0; k < t_ctx.spec.size(); ++k)
    {
        const Effect& e = t_ctx.spec[k];
        if (e.kind != Kind::ZeroToughness) { continue; }
        const bool on = InRounds(e, s.turn_number) && SrcHolds(s, e);   // v5 Q5: EE or Opalescence removed -> off
        if (on && zt == 0)
        {
            zt = static_cast<std::uint8_t>((static_cast<int>(e.cls) + 1) | (me << 4));
            mv = static_cast<std::uint8_t>(e.mv_max + 1);
            // The engine ends the lock AT ONCE when one of these leaves (ctrlperm::ZtSourcesPresent): per src group,
            // one of its permanents on the battlefield now (0 = none materialised: that group never ends it).
            for (std::size_t g = 0; g < e.src.size() && g < 2; ++g)
            { for (int id : e.src[g]) { if (const int n = IdNumber(s, id)) { src[g] = n; break; } } }
        }
        if (on != (t_ctx.zt_on[k] != 0))
        {
            t_ctx.zt_on[k] = on ? 1 : 0;
            ojson j = Head(s, static_cast<int>(k), e);
            j["phase"]    = on ? "start" : "end";
            j["count"]    = 1;
            j["applied"]  = on ? 1 : 0;
            j["features"] = Features(s);
            Emit("ctrl-inject", j);
        }
    }
    if (src[0] != s.ctrl_zt_src[0] || src[1] != s.ctrl_zt_src[1])
    {
        s.ctrl_zt_src[0] = src[0];
        s.ctrl_zt_src[1] = src[1];
        changed = true;
    }
    if (zt != s.ctrl_zt || mv != s.ctrl_zt_mv)
    {
        s.ctrl_zt = zt;
        s.ctrl_zt_mv = mv;
        changed = true;
        PlayEvent(s, zt != 0 ? "control lock: the goldfisher's matching permanents are 0/0 creatures"
                             : "control lock ends");
    }
    if (zt != 0 && CtrlZeroToughnessSweep(s) > 0) { changed = true; }
}

// wave: the control player's upkeep of round r (it is on the play, so it precedes the goldfisher's turn r): a fade
// counter comes off, or -- none left -- the Wave is sacrificed; `ret=R` is the real game's Wave leaving at round R.
// A Wave that leaves sends every card it exiled back now (its PendingReturns fall due; ProcessReturns follows).
void WaveUpkeep(GameState& s)
{
    const int r = s.turn_number;
    for (std::size_t k = 0; k < t_ctx.spec.size(); ++k)
    {
        const Effect& e = t_ctx.spec[k];
        GameCtx::WaveRt& w = t_ctx.waves[k];
        if (e.kind != Kind::Wave || !w.alive || r <= e.from) { continue; }
        if (w.looping && r > w.loop_to)
        {
            w.looping = false;                               // the loop broke: fresh counters from its last self-exile
            if (e.counters >= 0) { w.counters = e.counters; }
        }
        const char* why = nullptr;
        if (e.ret != 0 && r >= e.ret) { why = "ret"; }
        else if (!w.looping && e.counters >= 0 && w.counters == 0) { why = "no fade counter: sacrificed"; }
        ojson j = Head(s, static_cast<int>(k), e);
        if (why == nullptr)
        {
            if (!w.looping && e.counters >= 0) { --w.counters; }
            j["phase"] = "upkeep";
            if (w.looping) { j["looping"] = true; }
            j["counters"] = w.counters;
            j["count"] = 1;
            j["applied"] = 1;
            Emit("ctrl-inject", j);
            continue;
        }
        w.alive = false;
        w.looping = false;
        int pending = 0;
        for (PendingReturn& pr : t_ctx.returns) { if (pr.effect == static_cast<int>(k)) { pr.ret = r; ++pending; } }
        j["phase"] = "leave";
        j["why"] = why;
        j["count"] = pending;
        j["applied"] = 1;
        j["features"] = Features(s);
        Emit("ctrl-inject", j);
        PlayEvent(s, "control effect " + e.text + ": the Wave leaves (" + why + ")");
    }
}

// ---- wave: the threat ranking (USER 11-29 on S9 and 12-02 on re-ranking) -------------------------------------------
// Does q attack in this turn's combat, as the Wave sees it at `point`? At the START point (before the untap step)
// every creature without defender: they all untap and have been controlled since the turn began (CR 302.6). At the
// beginning of COMBAT the engine's one legality gate, CanAttackFull: untapped, not summoning sick unless it has haste
// from ANY source (its own, a lord's grant such as Maelstrom Wanderer's, equipment, until-end-of-turn).
bool WaveSeesAttacker(const Permanent& q, const GameState& g, int me, bool combat)
{
    if (q.controller_index != me || !PermIsCreature(q)) { return false; }
    return combat ? CanAttackFull(q, g.battlefield, me) : !q.card.HasKeyword(Keyword::Defender);
}

// The combat damage the goldfisher's attackers would deal this turn on board g: each attacker's CombatPowerOf (lords,
// Auras, Equipment, animation, characteristic P/T) doubled for double strike, as combat damage sums it. No blockers
// (the passive opponent never blocks; harness doc section 8).
int WaveAttackPotential(const GameState& g, int me, bool combat)
{
    if (CombatDamagePreventedNow(g)) { return 0; }   // Kami of False Hope (E17: unless unpreventable)
    int sum = 0;
    for (const Permanent& q : g.battlefield)
    {
        if (!WaveSeesAttacker(q, g, me, combat)) { continue; }
        sum += std::max(0, CombatPowerOf(q, g)) * (CreatureHasDoubleStrike(q, g) ? 2 : 1);
    }
    return sum;
}

// USER 11-29: "some creatures (1/1s with no abilities that are not pumped or buffed as an example) are typically not
// worth the exile at all until Opalescence is online." A creature TOKEN with no card definition (so no ability the
// engine knows of), no keyword, printed 1/1 and still 1/1 in combat (no lord, anthem, counter, pump, Aura or
// Equipment). A non-token card is never taken for vanilla: a 1/1 card's ability may be one the engine does not model
// (Mother of Runes), and exiling it is the safe side. Under Opalescence the Wave is the loop, a separate effect, so
// for the `wave` kind Opalescence is never online.
bool WaveVanillaOneOne(const Permanent& p, const GameState& s)
{
    if (!p.is_token || p.card.m_keyword_mask != 0 || !p.counters.empty()) { return false; }
    if (p.temp_power_bonus != 0 || p.temp_tough_bonus != 0) { return false; }
    if (!p.def_absent && CardDatabase::Instance().LookupCached(p.card) != nullptr) { return false; }
    if (p.card.m_power.value_or(-1) != 1 || p.card.m_toughness.value_or(-1) != 1) { return false; }
    const int num = p.card.m_number;
    for (const Permanent& q : s.battlefield) { if (q.aura_attached_to == num || q.equipped_to == num) { return false; } }
    return CombatPowerOf(p, s) == 1 && LethalToughness(p, s) == 1;
}

// One ranked Wave candidate: the damage its exile prevents this combat (potential now - potential without it).
struct WaveCand
{
    int         num       = 0;
    std::string name;
    int         prevented = 0;
    int         power     = 0;
    bool        vanilla   = false;
};

// The goldfisher's creatures the Wave can target whose exile prevents damage this combat, best first: prevented
// damage, then the creature's own combat power, then battlefield order. Identical creatures (the engine's identity
// fold, CastTriggerTargetFoldKey) share one evaluation, so a wide token board costs one per class.
std::vector<WaveCand> WaveRank(const GameState& s, int me, bool combat, int pot, const std::vector<int>& refused)
{
    std::vector<WaveCand> out;
    std::vector<int> linked;
    LandfallTargetLinks(s, linked);
    std::vector<std::pair<std::uint64_t, int>> memo;   // fold key -> prevented
    GameState g = s;
    for (std::size_t i = 0; i < s.battlefield.size(); ++i)
    {
        const Permanent& p = s.battlefield[i];
        if (p.controller_index != me || !PermIsCreature(p) || !WaveTargetLegal(s, p, 1 - me)) { continue; }
        if (std::find(refused.begin(), refused.end(), p.card.m_number) != refused.end()) { continue; }
        std::uint64_t key = 0;
        const bool fold = CastTriggerTargetFoldKey(s, p, key, &linked) && key != 0;
        int prevented = -1;
        if (fold) { for (const auto& m : memo) { if (m.first == key) { prevented = m.second; break; } } }
        if (prevented < 0)
        {
            // g == s except that p is missing: erase, measure, put it back where it was.
            const std::size_t at = static_cast<std::size_t>(FindBf(g, p.card.m_number));
            Permanent keep = g.battlefield[at];
            g.battlefield.erase(g.battlefield.begin() + static_cast<std::ptrdiff_t>(at));
            prevented = pot - WaveAttackPotential(g, me, combat);
            g.battlefield.insert(g.battlefield.begin() + static_cast<std::ptrdiff_t>(at), std::move(keep));
            if (fold) { memo.emplace_back(key, prevented); }
        }
        if (prevented <= 0) { continue; }
        WaveCand c;
        c.num       = p.card.m_number;
        c.name      = p.card.m_name.str();
        c.prevented = prevented;
        c.power     = CombatPowerOf(p, s);
        c.vanilla   = WaveVanillaOneOne(p, s);
        out.push_back(std::move(c));
    }
    std::stable_sort(out.begin(), out.end(), [](const WaveCand& a, const WaveCand& b) {
        return a.prevented != b.prevented ? a.prevented > b.prevented : a.power > b.power;
    });
    return out;
}

// wave: one application point (the start of a goldfisher turn, or its beginning of combat). The Wave exiles ONE
// creature at a time and re-ranks against the board that is left (WaveRank), so after a haste granter goes, the
// creatures that relied on it are no longer worth a counter, and a lord's exile is credited with the damage it gave
// the others (USER 12-02: "it makes sense then to prioritize both blocking and re-ranking, because Wave is the best
// control card we have in this mode"). How many counters this point may spend is the POLICY:
//   * greedy   -- every candidate while counters remain;
//   * reserve1 / reserve2 -- never the last 1 / 2 counters, biggest -- one exile per point; and these HOLDING policies
//     follow the USER's 11-29 rule (verbatim in harness doc section 12): a vanilla 1/1 token is not worth a counter,
//     and the hold is broken only to stop lethal ("The only exception would be to prevent lethal") -- while the
//     attackers in front of the Wave are lethal, it keeps exiling past its hold until they are not or it is empty.
// A heuristic that orders and restricts the Wave's targets, in the harness only; the searched version with these as
// prunes is the USER's stated direction (docs/design/control-searched-decisions.md).
void ApplyWave(GameState& s, int k, const Effect& e, const char* point, bool& changed)
{
    GameCtx::WaveRt& w = t_ctx.waves[static_cast<std::size_t>(k)];
    if (!w.alive || w.looping) { return; }
    const int me = s.active_player_index;
    const bool combat = std::string(point) == "combat";
    const int reserve = e.policy == WavePolicy::Reserve1 ? 1 : (e.policy == WavePolicy::Reserve2 ? 2 : 0);
    const bool holds = e.policy != WavePolicy::Greedy;
    const int per_point = e.policy == WavePolicy::Biggest ? 1 : 1 << 30;
    ojson j = Head(s, k, e);
    j["phase"] = "exile";
    j["point"] = point;
    j["features"] = Features(s);
    j["counters_before"] = w.counters;
    std::vector<int> refused;   // chosen but still on the battlefield: never chosen again at this point
    std::vector<int> nums;
    std::vector<bool> was_token;
    ojson what = ojson::array(), outcome = ojson::array(), prevented = ojson::array(), why = ojson::array();
    int spent = 0, applied = 0, skipped_vanilla = 0;
    bool first = true;
    while (true)
    {
        const int pot = WaveAttackPotential(s, me, combat);
        const bool lethal = pot > 0 && pot >= s.players[static_cast<std::size_t>(1 - me)].life;
        std::vector<WaveCand> rank = WaveRank(s, me, combat, pot, refused);
        if (first)
        {
            ojson names = ojson::array();
            for (const WaveCand& c : rank) { names.push_back(c.name); }
            j["count"] = static_cast<int>(rank.size());
            j["candidates"] = names;
            j["potential"] = pot;
            j["life"] = s.players[static_cast<std::size_t>(1 - me)].life;
            first = false;
        }
        if (holds && !lethal)
        {
            const std::size_t n0 = rank.size();
            rank.erase(std::remove_if(rank.begin(), rank.end(), [](const WaveCand& c) { return c.vanilla; }), rank.end());
            if (rank.empty()) { skipped_vanilla = static_cast<int>(n0); }
        }
        if (rank.empty()) { break; }
        const bool have = e.counters < 0 || w.counters > 0;
        bool ok = have && spent < per_point && (e.counters < 0 || w.counters - reserve > 0);
        const char* because = "rank";
        if (!ok && holds && lethal && have) { ok = true; because = "lethal"; }
        if (!ok) { break; }
        const WaveCand& c = rank.front();
        const int bi = FindBf(s, c.num);
        const bool token = bi >= 0 && (s.battlefield[static_cast<std::size_t>(bi)].is_token
                                       || GameState::IsSpawnNumber(c.num));
        ResolveCastTriggerTargets(s, 1 - me, "Control effect", { c.num }, /*destroy=*/false);
        const bool left = FindBf(s, c.num) < 0;
        nums.push_back(c.num);
        was_token.push_back(token);
        what.push_back(c.name);
        prevented.push_back(c.prevented);
        why.push_back(because);
        outcome.push_back(left ? (token ? "token: ceases to exist" : "exiled") : "stayed");
        if (!left) { refused.push_back(c.num); continue; }
        ++applied;
        ++spent;
        if (e.counters >= 0) { --w.counters; }   // one fade counter per activation
        if (token) { continue; }
        for (const Card& x : s.exile)
        {
            if (x.m_number != c.num) { continue; }
            PendingReturn pr;
            pr.number = c.num;
            pr.owner  = me;
            pr.ret    = 1 << 30;   // due when the Wave leaves (WaveUpkeep) or starts the loop (LoopLive)
            pr.effect = k;
            pr.name   = x.m_name.str();
            t_ctx.returns.push_back(std::move(pr));
            break;
        }
    }
    if (!nums.empty())
    {
        PlayEvent(s, "control effect " + e.text + " (" + point + "): exiles "
                     + what.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace));
    }
    j["applied"] = applied;
    j["what"] = what;
    j["outcome"] = outcome;
    j["prevented"] = prevented;
    j["why"] = why;
    if (skipped_vanilla > 0) { j["held_vanilla"] = skipped_vanilla; }
    j["potential_after"] = WaveAttackPotential(s, me, combat);
    j["counters"] = w.counters;
    if (applied > 0) { changed = true; }
    Emit("ctrl-inject", j);
}

// exile_until: every card due back by this round returns as a NEW object (CR 400.7) under its owner, through the
// shared put (both enter cascades: its ETBs fire again). It enters before the goldfisher's untap step, so the untap
// clears its entered-this-turn flag: under CR 302.6 it may attack this turn (it has been under its controller's
// control continuously since the turn began), exactly as a card returned during the control player's upkeep can.
void ProcessReturns(GameState& s, bool& changed)
{
    for (std::size_t i = 0; i < t_ctx.returns.size(); )
    {
        PendingReturn pr = t_ctx.returns[i];
        if (pr.ret > s.turn_number) { ++i; continue; }
        t_ctx.returns.erase(t_ctx.returns.begin() + static_cast<std::ptrdiff_t>(i));
        const Effect& e = t_ctx.spec[static_cast<std::size_t>(pr.effect)];
        ojson j = Head(s, pr.effect, e);
        j["phase"] = "return";
        j["features"] = Features(s);
        int at = -1;
        for (int x = 0; x < static_cast<int>(s.exile.size()); ++x)
        { if (s.exile[static_cast<std::size_t>(x)].m_number == pr.number) { at = x; break; } }
        j["count"] = 1;
        j["what"]  = ojson::array({ pr.name });
        if (at < 0)
        {
            j["applied"] = 0;
            j["outcome"] = ojson::array({ "no longer in exile" });
            Emit("ctrl-inject", j);
            continue;
        }
        Card c = s.exile[static_cast<std::size_t>(at)];
        s.exile.erase(s.exile.begin() + at);
        c.m_is_staged = false;
        c.m_staged_expiry = 0;
        PutCardOntoBattlefield(s, pr.owner, c, "control effect " + e.text + " ends", 0, false, pr.owner);
        changed = true;
        j["applied"] = 1;
        j["outcome"] = ojson::array({ "returned" });
        Emit("ctrl-inject", j);
    }
}

// ---- OUR PERMANENTS: the goldfisher's removal and what it ends (v5 Q5; harness doc section 13) ----------------------
// The value table the goldfisher's removal reads (GameState::ctrl_val_*; ctrlperm::Value): per permanent of ours on
// the battlefield, the worst thing it is doing to the goldfisher right now. 3 = a piece of a live `zero_toughness`
// lock or Wave + Opalescence loop; 2 = the Parallax Wave of a live `wave`, the source of an "until it leaves" exile
// still holding a card, or a live tax's source; 1 = the Sterling Grove while it shields another permanent of ours, or
// the Opalescence animating a body (removing it takes every blocker it animates).
static bool GroupsName(const Effect& e, int id)
{
    for (const std::vector<int>& g : e.src) { if (std::find(g.begin(), g.end(), id) != g.end()) { return true; } }
    return false;
}

static void WriteValues(GameState& s)
{
    const int r = s.turn_number;
    s.ctrl_val_n = 0;
    bool shielding = false;
    for (std::size_t k = 0; k < t_ctx.spec.size(); ++k)
    {
        const Effect& e = t_ctx.spec[k];
        if ((e.kind == Kind::Perm || e.kind == Kind::Body) && e.hexproof && t_ctx.body_num[k] != 0) { shielding = true; }
    }
    for (std::size_t k = 0; k < t_ctx.spec.size(); ++k)
    {
        const Effect& o = t_ctx.spec[k];
        if ((o.kind != Kind::Perm && o.kind != Kind::Body) || t_ctx.body_num[k] == 0 || FindBf(s, t_ctx.body_num[k]) < 0)
        { continue; }
        int tier = (o.grove && shielding) ? 1 : 0;
        for (std::size_t j = 0; o.id > 0 && j < t_ctx.spec.size(); ++j)
        {
            const Effect& e = t_ctx.spec[j];
            if (!GroupsName(e, o.id) || !SrcHolds(s, e)) { continue; }
            if ((e.kind == Kind::ZeroToughness || (e.kind == Kind::Exile && e.loop)) && InRounds(e, r)) { tier = std::max(tier, 3); }
            else if (e.kind == Kind::Wave && t_ctx.waves[j].alive) { tier = std::max(tier, 2); }
            else if (e.kind == Kind::Tax && InRounds(e, r)) { tier = std::max(tier, 2); }
            else if (e.kind == Kind::Body && t_ctx.body_num[j] != 0 && t_ctx.deanimated[j] == 0)
            { tier = std::max(tier, 1); }   // the Opalescence animating a blocker: removing it un-animates them all
            else if (e.kind == Kind::ExileUntil)
            {
                for (const PendingReturn& pr : t_ctx.returns)
                { if (pr.effect == static_cast<int>(j)) { tier = std::max(tier, 2); break; } }
            }
        }
        if (tier > 0 && s.ctrl_val_n < 6)
        {
            s.ctrl_val_num[s.ctrl_val_n] = t_ctx.body_num[k];
            s.ctrl_val_tier[s.ctrl_val_n] = static_cast<std::uint8_t>(tier);
            ++s.ctrl_val_n;
        }
    }
}

// Run at every hook point of the real game (the start of a goldfisher turn, its beginning of combat): notice which of
// our permanents the goldfisher removed since the last one, then end what each removal ends -- the Wave leaves (every
// card it exiled returns, CR 610.3c-style through its leave trigger), an "until it leaves" exile returns its card, a
// lock / loop / tax whose source is gone stops (RecomputeZt / RecomputeTax / ApplyBoard read SrcHolds), an
// Opalescence-animated body stops being a creature, Sterling Grove's shroud lifts; then rewrite the value table.
// Simplification (disclosed): between hook points only the land lock reacts at once (GameState::ctrl_zt_src, read by
// the engine's lock SBA); everything else takes effect at the next hook point.
void SyncOurPermanents(GameState& s, bool& changed)
{
    const int r = s.turn_number;
    for (std::size_t k = 0; k < t_ctx.spec.size(); ++k)
    {
        const Effect& e = t_ctx.spec[k];
        // Only a permanent with an id= (a pre-Q5 body keeps its old bookkeeping: BodyLeave logs it "already gone").
        // Noticing a removal changes nothing by itself (no re-search); what it ENDS does, below.
        if ((e.kind != Kind::Perm && e.kind != Kind::Body) || e.id <= 0 || t_ctx.body_num[k] == 0) { continue; }
        if (FindBf(s, t_ctx.body_num[k]) >= 0) { continue; }
        t_ctx.body_num[k] = 0;
        if (!IdDead(e.id)) { t_ctx.dead_ids.push_back(e.id); }
        ojson j = Head(s, static_cast<int>(k), e);
        j["phase"] = "removed";
        j["count"] = 1;
        j["applied"] = 1;
        j["id"] = e.id;
        j["features"] = Features(s);
        Emit("ctrl-inject", j);
        PlayEvent(s, "control: the goldfisher removed our " + (e.name.empty() ? std::string("permanent") : e.name));
    }
    bool due = false;
    for (std::size_t k = 0; k < t_ctx.spec.size(); ++k)
    {
        const Effect& e = t_ctx.spec[k];
        if (e.src.empty() || SrcHolds(s, e)) { continue; }
        if (e.kind == Kind::Wave && t_ctx.waves[k].alive)
        {
            GameCtx::WaveRt& w = t_ctx.waves[k];
            w.alive = false;
            w.looping = false;
            int pending = 0;
            for (PendingReturn& pr : t_ctx.returns) { if (pr.effect == static_cast<int>(k)) { pr.ret = r; ++pending; } }
            due = due || pending > 0;
            changed = true;
            ojson j = Head(s, static_cast<int>(k), e);
            j["phase"] = "leave";
            j["why"] = "source removed";
            j["count"] = pending;
            j["applied"] = 1;
            Emit("ctrl-inject", j);
            PlayEvent(s, "control effect " + e.text + ": the Wave leaves (the goldfisher removed it)");
        }
        else if (e.kind == Kind::ExileUntil)
        {
            for (PendingReturn& pr : t_ctx.returns)
            { if (pr.effect == static_cast<int>(k) && pr.ret > r) { pr.ret = r; due = true; } }
        }
        else if (e.kind == Kind::Exile && e.loop)
        {
            // The loop's Opalescence or Wave is gone: a Wave still looping through it stops at this round (WaveUpkeep
            // then gives it fresh counters, as after the loop's last round).
            for (std::size_t w = 0; w < t_ctx.waves.size(); ++w)
            { if (t_ctx.waves[w].looping) { t_ctx.waves[w].loop_to = std::min(t_ctx.waves[w].loop_to, r - 1); } }
        }
    }
    if (due) { ProcessReturns(s, changed); }
    const bool shroud = GroveShroudHolds(s);
    for (std::size_t k = 0; k < t_ctx.spec.size(); ++k)
    {
        const Effect& e = t_ctx.spec[k];
        if ((e.kind != Kind::Perm && e.kind != Kind::Body) || t_ctx.body_num[k] == 0) { continue; }
        const int bi = FindBf(s, t_ctx.body_num[k]);
        if (bi < 0) { continue; }
        Card& c = s.battlefield[static_cast<std::size_t>(bi)].card;
        if (e.hexproof && shroud != c.HasKeyword(Keyword::Hexproof))
        {
            if (shroud) { c.AddKeyword(Keyword::Hexproof); } else { c.RemoveKeyword(Keyword::Hexproof); }
            changed = true;
        }
        if (e.kind == Kind::Body)
        {
            const bool animated = SrcHolds(s, e);
            if (animated == (t_ctx.deanimated[k] == 0)) { continue; }
            t_ctx.deanimated[k] = animated ? 0 : 1;
            if (animated) { c.AddType(CardType::Creature); } else { c.RemoveType(CardType::Creature); }
            changed = true;
            ojson j = Head(s, static_cast<int>(k), e);
            j["phase"] = animated ? "animate" : "deanimate";
            j["count"] = 1;
            j["applied"] = 1;
            Emit("ctrl-inject", j);
        }
    }
    WriteValues(s);
}

// Counters for rounds before `upto` (inclusive) that never found a spell: logged applied=0, with that round's
// spells as the candidate list.
void FinalizeCounters(const GameState& s, int upto)
{
    for (std::size_t k = 0; k < t_ctx.spec.size(); ++k)
    {
        const Effect& e = t_ctx.spec[k];
        if (e.kind != Kind::Counter && e.kind != Kind::CounterToHand && e.kind != Kind::CounterToTop) { continue; }
        const int last = std::min(e.to, upto);
        for (int r = std::max(e.from, t_ctx.finalized[k] + 1); r <= last; ++r)
        {
            t_ctx.finalized[k] = r;
            if (Hit(static_cast<int>(k), r)) { continue; }
            ojson j;
            j["job"] = t_ctx.job; j["gi"] = t_ctx.gi; j["round"] = r; j["effect"] = e.text;
            j["n"] = static_cast<int>(k); j["kind"] = KindName(e.kind);
            const RoundRec& rr = Rec(r);
            ojson names = ojson::array();
            for (const std::string& n : rr.spells) { names.push_back(n); }
            j["count"]      = static_cast<int>(rr.spells.size());
            j["candidates"] = names;
            j["applied"]    = 0;
            j["skipped"]    = rr.skipped;
            (void)s;
            Emit("ctrl-inject", j);
        }
    }
}

// The card a countered spell puts in a zone: the printed card, never a synthesized face (a "(Kicked)" face's base,
// CR 608.2m; an adventure's whole card, CR 715.4; an MDFC / face-down spell revealed, CR 708.9), unstaged.
Card PrintedCard(const StackEntry& entry, const CardDefinition* d)
{
    Card c = entry.source;
    if (d != nullptr)
    {
        c = UnkickedSpellCard(*d, c);
        if (!d->params.adventure_parent_name.empty())
        {
            if (const CardDefinition* pd = CardDatabase::Instance().Lookup(d->params.adventure_parent_name))
            {
                const int num = c.m_number;
                c = pd->card;
                c.m_number = num;
            }
        }
    }
    c = RevealedCard(c);
    c.m_is_staged = false;
    c.m_staged_expiry = 0;
    return c;
}

// Mana value on the stack: the printed card's (kicker is not part of it, CR 202.3), plus X (CR 202.3e).
int StackManaValue(const StackEntry& entry, const CardDefinition* d)
{
    if (d == nullptr) { return entry.source.m_mana_cost.ManaValue(); }
    int mv = PrintedSpellManaValue(*d);
    if (d->card.m_mana_cost.has_x && entry.chosen_x.has_value() && *entry.chosen_x > 0)
    { mv += *entry.chosen_x * std::max(1, d->card.m_mana_cost.x_pips); }
    return mv;
}
}  // namespace

const char* KindName(Kind k)
{
    switch (k)
    {
    case Kind::Skip:          return "skip";
    case Kind::Destroy:       return "destroy";
    case Kind::Exile:         return "exile";
    case Kind::ExileUntil:    return "exile_until";
    case Kind::Bounce:        return "bounce";
    case Kind::Tap:           return "tap";
    case Kind::Discard:       return "discard";
    case Kind::Tax:           return "tax";
    case Kind::Life:          return "life";
    case Kind::Counter:       return "counter";
    case Kind::CounterToHand: return "counter_to_hand";
    case Kind::CounterToTop:  return "counter_to_top";
    case Kind::ZeroToughness: return "zero_toughness";
    case Kind::Wave:          return "wave";
    case Kind::Body:          return "body";
    case Kind::Block:         return "block";
    case Kind::Attack:        return "attack";
    case Kind::Perm:          return "perm";
    }
    return "?";
}

Spec Parse(const std::string& s)
{
    Spec out;
    std::size_t at = 0;
    while (at <= s.size())
    {
        const std::size_t semi = s.find(';', at);
        const std::string one = Trim(s.substr(at, semi == std::string::npos ? std::string::npos : semi - at));
        if (!one.empty()) { out.push_back(ParseOne(one)); }
        if (semi == std::string::npos) { break; }
        at = semi + 1;
    }
    return out;
}

void Install(const Spec& spec, bool record, const char* job, int gi, const GameState& state)
{
    t_ctx = GameCtx{};
    // Blocking (ctrl_block) arms the harness too: its real game logs every declaration for the driver.
    t_armed = !spec.empty() || record || state.ctrl_block != 0;
    if (!t_armed) { return; }
    t_ctx.spec       = spec;
    t_ctx.record     = record;
    t_ctx.job        = job != nullptr ? job : "-";
    t_ctx.gi         = gi;
    t_ctx.start_life = state.Opponent().life;
    t_ctx.hit.assign(spec.size(), {});
    t_ctx.finalized.assign(spec.size(), 0);
    t_ctx.tax_on.assign(spec.size(), 0);
    t_ctx.zt_on.assign(spec.size(), 0);
    t_ctx.waves.assign(spec.size(), {});
    t_ctx.body_num.assign(spec.size(), 0);
    t_ctx.deanimated.assign(spec.size(), 0);
    for (const Effect& e : spec) { if (!e.src.empty()) { t_ctx.has_src = true; } }
    t_ctx.block_used.assign(spec.size(), 0);
    t_ctx.attack_used.assign(spec.size(), 0);
    t_ctx.prepump_have = false;
    t_ctx.prepump.reset();
    t_real = &state;
}

void Clear()
{
    t_ctx = GameCtx{};
    t_armed = false;
    t_real = nullptr;
}

bool Armed() { return t_armed; }

// ---- body (design 5.6.1 step 2): a creature of ours in the replay --------------------------------------------
// It enters at the start point of round `from` (the control player's turn r precedes the goldfisher's) under the
// passive opponent, untapped (summoning sickness never matters to a blocker), with a SYNTHETIC name so no card
// definition or static of the real card reaches the replay. It leaves at the start point of round `to` + 1 (our
// permanent left our game), unless the replay already killed it (it stays dead: the open loop of design 5.6).
// v5 Q5: a body is an ENCHANTMENT creature (every body is an Opalescence-animated enchantment) with its mana value as
// its cost, so the goldfisher's artifact / enchantment removal can target it; `hexproof` (Sterling Grove's shroud)
// holds while a Grove of ours does (GroveShroudHolds); with its `src=` (Opalescence) removed it enters un-animated.
// A body or perm whose id= the goldfisher already removed never enters (the same permanent cannot come back).
static bool DeadOnEntry(GameState& s, int k, const Effect& e)
{
    if (!IdDead(e.id)) { return false; }
    ojson j = Head(s, k, e);
    j["phase"] = "enter";
    j["count"] = 1;
    j["applied"] = 0;
    j["why"] = "the goldfisher removed this permanent earlier";
    Emit("ctrl-inject", j);
    return true;
}

static void BodyEnter(GameState& s, int k, const Effect& e, bool& changed)
{
    if (DeadOnEntry(s, k, e)) { return; }
    const int opp = 1 - s.active_player_index;
    Card c;
    c.m_name = "Body: " + (e.name.empty() ? std::string("creature") : e.name) + " " + std::to_string(e.body_power)
             + "/" + std::to_string(e.body_tough);
    c.RehashName();
    c.AddType(CardType::Creature);
    c.m_power     = e.body_power;
    c.m_toughness = e.body_tough;
    for (int kw : e.body_kws) { c.AddKeyword(static_cast<Keyword>(kw)); }
    if (e.hexproof && GroveShroudHolds(s)) { c.AddKeyword(Keyword::Hexproof); }
    if (e.id > 0)
    {
        // A Q5 body (it carries the permanent it stands for): an enchantment with a mana value, and it arms the
        // value-ordered removal picks. A pre-Q5 body (no id=) stays the plain vanilla creature it was, so a
        // `--no-ee-perms` schedule replays exactly the pre-Q5 game.
        c.AddType(CardType::Enchantment);
        c.m_mana_cost.generic = e.body_power;   // Opalescence: P/T = mana value
        s.ctrl_perms = 1;
    }
    if (!SrcHolds(s, e)) { c.RemoveType(CardType::Creature); t_ctx.deanimated[static_cast<std::size_t>(k)] = 1; }
    c.m_number = s.next_opp_spawn_number++;
    Permanent p;
    p.card             = c;
    p.controller_index = opp;
    p.owner_index      = opp;
    s.battlefield.push_back(p);
    FireCreatureEnterWatchers(s, opp, static_cast<int>(s.battlefield.size()) - 1);   // as a scheduled spawn
    t_ctx.body_num[static_cast<std::size_t>(k)] = c.m_number;
    changed = true;
    ojson j = Head(s, k, e);
    j["phase"] = "enter";
    j["what"] = ojson::array({ c.m_name.str() });
    j["count"] = 1;
    j["applied"] = 1;
    Emit("ctrl-inject", j);
}

// perm (v5 Q5): a NON-creature enchantment of ours, synthetic name "Ench: X" (no card definition or static of the
// real card reaches the replay -- its effects are the schedule's), mana value as its cost. Enters and leaves at the
// same points as a body.
static void PermEnter(GameState& s, int k, const Effect& e, bool& changed)
{
    if (DeadOnEntry(s, k, e)) { return; }
    const int opp = 1 - s.active_player_index;
    Card c;
    c.m_name = "Ench: " + (e.name.empty() ? std::string("enchantment") : e.name);
    c.RehashName();
    c.AddType(CardType::Enchantment);
    c.m_mana_cost.generic = e.perm_mv;
    if (e.hexproof && GroveShroudHolds(s)) { c.AddKeyword(Keyword::Hexproof); }
    c.m_number = s.next_opp_spawn_number++;
    s.ctrl_perms = 1;
    Permanent p;
    p.card             = c;
    p.controller_index = opp;
    p.owner_index      = opp;
    s.battlefield.push_back(p);
    t_ctx.body_num[static_cast<std::size_t>(k)] = c.m_number;
    // NOT a re-search trigger: a perm is read only by the goldfisher's artifact / enchantment removal (and the
    // generic "target permanent" removal), so a deck with no such reader plays exactly the game of the perm-free key
    // (the precondition of a future PERM COPY screen, harness doc section 13); the turn's own search sees it anyway.
    (void)changed;
    ojson j = Head(s, k, e);
    j["phase"] = "enter";
    j["what"] = ojson::array({ c.m_name.str() });
    j["count"] = 1;
    j["applied"] = 1;
    Emit("ctrl-inject", j);
}

static void BodyLeave(GameState& s, int k, const Effect& e, bool& changed)
{
    const int num = t_ctx.body_num[static_cast<std::size_t>(k)];
    t_ctx.body_num[static_cast<std::size_t>(k)] = 0;
    int applied = 0;
    std::string name;
    for (std::size_t i = 0; i < s.battlefield.size(); ++i)
    {
        if (s.battlefield[i].card.m_number != num) { continue; }
        name = s.battlefield[i].card.m_name.str();
        s.battlefield.erase(s.battlefield.begin() + static_cast<std::ptrdiff_t>(i));
        applied = 1;
        changed = true;
        break;
    }
    ojson j = Head(s, k, e);
    j["phase"] = "leave";
    j["count"] = 1;
    j["applied"] = applied;
    j["outcome"] = ojson::array({ applied != 0 ? "left" : "already gone in the replay" });
    if (applied != 0) { j["what"] = ojson::array({ name }); }
    Emit("ctrl-inject", j);
}

RoundStart OnRoundStart(GameState& state)
{
    RoundStart rs;
    if (!t_armed) { return rs; }
    const int r = state.turn_number;
    FinalizeCounters(state, r - 1);
    SyncOurPermanents(state, rs.changed);   // v5 Q5: what the goldfisher removed since the last hook point
    WaveUpkeep(state);
    ProcessReturns(state, rs.changed);
    RecomputeTax(state, rs.changed);
    RecomputeZt(state, rs.changed);
    for (std::size_t k = 0; k < t_ctx.spec.size(); ++k)
    {
        const Effect& e = t_ctx.spec[k];
        if ((e.kind == Kind::Body || e.kind == Kind::Perm) && t_ctx.body_num[k] != 0 && r > e.to)
        { BodyLeave(state, static_cast<int>(k), e, rs.changed); }
    }
    for (std::size_t k = 0; k < t_ctx.spec.size(); ++k)
    {
        const Effect& e = t_ctx.spec[k];
        if (!InRounds(e, r)) { continue; }
        switch (e.kind)
        {
        case Kind::Skip:
        {
            ojson j = Head(state, static_cast<int>(k), e);
            j["features"] = Features(state);
            j["count"] = 1;
            j["applied"] = 1;
            Emit("ctrl-inject", j);
            rs.skip = true;
            break;
        }
        case Kind::Destroy: case Kind::Exile: case Kind::ExileUntil: case Kind::Bounce:
            if (e.at_start) { ApplyBoard(state, static_cast<int>(k), e, rs.changed, e.at_combat ? "start" : nullptr); }
            break;
        case Kind::Wave:
        {
            // It enters on the control player's turn r (before the goldfisher's): N fade counters. Then the start
            // point, which every later round's turn start repeats below.
            GameCtx::WaveRt& w = t_ctx.waves[k];
            if (r == e.from && !w.alive && SrcHolds(state, e))
            {
                w.alive = true;
                w.counters = e.counters;
                ojson j = Head(state, static_cast<int>(k), e);
                j["phase"] = "enter";
                j["counters"] = e.counters;
                j["count"] = 1;
                j["applied"] = 1;
                Emit("ctrl-inject", j);
            }
            break;
        }
        case Kind::Discard:
            ApplyDiscard(state, static_cast<int>(k), e, rs.changed);
            break;
        case Kind::Body:
            if (r == e.from && t_ctx.body_num[k] == 0) { BodyEnter(state, static_cast<int>(k), e, rs.changed); }
            break;
        case Kind::Perm:
            if (r == e.from && t_ctx.body_num[k] == 0) { PermEnter(state, static_cast<int>(k), e, rs.changed); }
            break;
        case Kind::Life:
            ApplyLife(state, static_cast<int>(k), e, rs.changed);
            break;
        default:
            break;   // tap (after untap), tax / zero_toughness (above), counters (at resolution)
        }
    }
    for (std::size_t k = 0; k < t_ctx.spec.size(); ++k)
    {
        if (t_ctx.spec[k].kind == Kind::Wave && t_ctx.waves[k].alive)
        { ApplyWave(state, static_cast<int>(k), t_ctx.spec[k], "start", rs.changed); }
    }
    SyncOurPermanents(state, rs.changed);   // v5 Q5: the value table / shroud over this round's permanents
    if (t_ctx.has_src) { RecomputeZt(state, rs.changed); }   // v5 Q5: the lock's sources, now this round's perms are in
    if (rs.skip)
    {
        // A tap in a skipped round meets no untap step: nothing to do, logged as a no-op.
        for (std::size_t k = 0; k < t_ctx.spec.size(); ++k)
        {
            const Effect& e = t_ctx.spec[k];
            if (e.kind != Kind::Tap || !InRounds(e, r)) { continue; }
            ojson j = Head(state, static_cast<int>(k), e);
            j["count"] = 0;
            j["applied"] = 0;
            j["skipped"] = true;
            Emit("ctrl-inject", j);
        }
        if (state.ctrl_skipped_turns < 255) { ++state.ctrl_skipped_turns; }
        rs.changed = true;
        PlayEvent(state, "control effect: the goldfisher's turn of round " + std::to_string(r) + " is skipped");
    }
    return rs;
}

bool OnAfterUntap(GameState& state)
{
    if (!t_armed) { return false; }
    bool changed = false;
    const int r = state.turn_number;
    for (std::size_t k = 0; k < t_ctx.spec.size(); ++k)
    {
        const Effect& e = t_ctx.spec[k];
        if (e.kind != Kind::Tap || !InRounds(e, r) || Hit(static_cast<int>(k), r)) { continue; }
        Hit(static_cast<int>(k), r) = 1;
        ojson j = Head(state, static_cast<int>(k), e);
        j["features"] = Features(state);
        const std::vector<Cand> cands = BoardCands(state, e, /*untapped_only=*/true);
        const std::vector<int> pick = Choose(e, cands);
        j["count"]      = static_cast<int>(cands.size());
        j["candidates"] = Names(cands);
        ojson what = ojson::array();
        int applied = 0;
        for (int i : pick)
        {
            const int bi = FindBf(state, cands[static_cast<std::size_t>(i)].key);
            if (bi < 0) { continue; }
            state.battlefield[static_cast<std::size_t>(bi)].tapped = true;
            what.push_back(cands[static_cast<std::size_t>(i)].name);
            ++applied;
        }
        if (applied > 0)
        {
            changed = true;
            PlayEvent(state, "control effect " + e.text + ": taps " + what.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace));
        }
        j["applied"] = applied;
        j["what"]    = what;
        Emit("ctrl-inject", j);
    }
    return changed;
}

bool OnBeginCombat(GameState& state)
{
    if (!t_armed) { return false; }
    bool changed = false;
    const int r = state.turn_number;
    SyncOurPermanents(state, changed);   // v5 Q5: our permanents the goldfisher removed in its first main phase
    if (t_ctx.has_src) { RecomputeZt(state, changed); }   // a lock whose Enchanted Evening / Opalescence is gone ends
    for (std::size_t k = 0; k < t_ctx.spec.size(); ++k)
    {
        const Effect& e = t_ctx.spec[k];
        const bool board = e.kind == Kind::Destroy || e.kind == Kind::Exile || e.kind == Kind::ExileUntil
                        || e.kind == Kind::Bounce;
        if (board && e.at_combat && InRounds(e, r)) { ApplyBoard(state, static_cast<int>(k), e, changed, "combat"); }
        else if (e.kind == Kind::Wave && t_ctx.waves[k].alive) { ApplyWave(state, static_cast<int>(k), e, "combat", changed); }
    }
    return changed;
}

void NoteZeroToughnessDeath(const GameState& state, const std::string& name)
{
    if (!t_armed || t_real != &state || g_tap_speculating) { return; }
    t_ctx.zt_deaths.push_back(name);
}

bool OnSpellResolving(GameState& state, const StackEntry& entry)
{
    if (!t_armed) { return false; }
    if (entry.type != StackEntry::EntryType::Spell || entry.controller_index != state.active_player_index) { return false; }
    const int r = state.turn_number;
    const CardDefinition* d = CardDatabase::Instance().LookupCached(entry.source);
    const Card printed = PrintedCard(entry, d);
    const std::string name = printed.m_name.str();
    const int mv = StackManaValue(entry, d);
    RoundRec& rec = Rec(r);
    const int idx = static_cast<int>(rec.spells.size());
    rec.spells.push_back(name);
    for (std::size_t k = 0; k < t_ctx.spec.size(); ++k)
    {
        const Effect& e = t_ctx.spec[k];
        if (e.kind != Kind::Counter && e.kind != Kind::CounterToHand && e.kind != Kind::CounterToTop) { continue; }
        if (!InRounds(e, r)) { continue; }
        if (e.sel != Sel::All && Hit(static_cast<int>(k), r)) { continue; }
        bool match = false;
        switch (e.sel)
        {
        case Sel::Index:     match = idx == e.index; break;
        case Sel::MvAtLeast: match = mv >= e.mv; break;
        case Sel::Name:      match = name == e.name; break;
        case Sel::All:       match = true; break;
        case Sel::Big:       match = false; break;
        }
        if (match && e.cls != Class::Card && e.cls != Class::Perm) { match = CardMatches(d != nullptr ? d->card : entry.source, e.cls); }
        if (!match) { continue; }
        ojson j = Head(state, static_cast<int>(k), e);
        j["features"] = Features(state);
        ojson cands = ojson::array();
        for (const std::string& n : rec.spells) { cands.push_back(n); }
        j["count"]      = static_cast<int>(rec.spells.size());
        j["candidates"] = cands;
        j["what"]       = ojson::array({ name });
        j["mv"]         = mv;
        // "Can't be countered" (CR 101.2: the prohibition wins): the counter is spent on it and does nothing.
        // A policy counter (mv>= / name= / all) would never be aimed at it, so it keeps waiting instead; an
        // index counter names this spell, so it is spent.
        if (d != nullptr && SpellUncounterableNow(state, *d, entry.controller_index))   // P24 / E42
        {
            if (e.sel == Sel::Index)
            {
                Hit(static_cast<int>(k), r) = 1;
                j["applied"] = 0;
                j["outcome"] = ojson::array({ "can't be countered" });
                Emit("ctrl-inject", j);
            }
            continue;
        }
        Hit(static_cast<int>(k), r) = 1;
        const std::string dest =
            MoveCounteredSpell(state, entry, e.kind == Kind::Counter ? 0 : (e.kind == Kind::CounterToHand ? 1 : 2));
        j["applied"] = 1;
        j["outcome"] = ojson::array({ dest });
        Emit("ctrl-inject", j);
        PlayEvent(state, "control effect " + e.text + ": counters " + name + " (" + dest + "); the mana stays spent");
        return true;
    }
    return false;
}

std::string MoveCounteredSpell(GameState& state, const StackEntry& entry, int dest)
{
    const Card printed = PrintedCard(entry, CardDatabase::Instance().LookupCached(entry.source));
    const int owner = entry.controller_index;
    if (entry.is_copy) { return "copy: ceases to exist"; }
    if (entry.cast_with_flashback)
    {
        state.exile.push_back(printed);   // flashback: exiled instead of anywhere else (CR 702.34a)
        return "exile (flashback)";
    }
    if (dest == 0 && entry.exile_if_to_graveyard)
    {
        state.exile.push_back(printed);   // P5 Torrential Gearhulk: "exile it instead" (graveyard event only)
        return "exile (Torrential Gearhulk)";
    }
    if (dest == 0)
    {
        if (!MaybeReplaceGraveyardWithLibraryShuffle(state, owner, printed))
        {
            state.players[static_cast<std::size_t>(owner)].graveyard.push_back(printed);
            FireGraveyardEntryTriggers(state, owner, printed);
            return "graveyard";
        }
        return "library (shuffled in instead)";
    }
    if (dest == 1)
    {
        ReturnCounteredSpellToHand(state, owner, printed);
        return "hand";
    }
    Library& lib = state.players[static_cast<std::size_t>(owner)].library;
    // A placement its owner knows (the known-top mask) -- and, countered by a duel's Memory Lapse, a card both
    // players saw go there (public in an NC game, as a tutor_to_top reveal is).
    Card top = printed;
    if (duelhook::t_track_public) { top.m_public_known = true; }
    lib.insert(lib.begin(), std::move(top));
    return "library top";
}

void OnTurnEnd(const GameState& state, bool skipped)
{
    if (!t_armed) { return; }
    RoundRec& rec = Rec(state.turn_number);
    rec.seen        = true;
    rec.skipped     = rec.skipped || skipped;
    rec.life        = state.Opponent().life;
    rec.poison      = state.Opponent().poison_counters;
    rec.opp_library = static_cast<int>(state.Opponent().library.size());
    rec.spells_cast = skipped ? 0 : state.spells_cast_this_turn;
    rec.life_gain   = t_ctx.life_delta;
    // zero_toughness: what the lock killed during this turn (the round-start sweep is in it too).
    if (!t_ctx.zt_deaths.empty())
    {
        for (std::size_t k = 0; k < t_ctx.spec.size(); ++k)
        {
            if (t_ctx.spec[k].kind != Kind::ZeroToughness || t_ctx.zt_on[k] == 0) { continue; }
            ojson j = Head(state, static_cast<int>(k), t_ctx.spec[k]);
            j["phase"] = "deaths";
            j["count"] = static_cast<int>(t_ctx.zt_deaths.size());
            j["applied"] = static_cast<int>(t_ctx.zt_deaths.size());
            ojson what = ojson::array();
            for (const std::string& n : t_ctx.zt_deaths) { what.push_back(n); }
            j["what"] = what;
            Emit("ctrl-inject", j);
            break;
        }
        t_ctx.zt_deaths.clear();
    }
}

void OnOpponentTurn(const GameState& state, int life_before, bool lost_before)
{
    if (!t_armed) { return; }
    Rec(state.turn_number).opp_turn_life += state.Opponent().life - life_before;
    if (!lost_before && OpponentHasLost(state)) { t_ctx.kill_on_opp_turn = true; }
}

int OppTurnLife(int round)
{
    return (round >= 0 && round < static_cast<int>(t_ctx.rounds.size()))
         ? t_ctx.rounds[static_cast<std::size_t>(round)].opp_turn_life : 0;
}

bool KillOnOppTurn() { return t_ctx.kill_on_opp_turn; }

bool IsRealGame(const GameState& state)
{
    return t_armed && t_real == &state && !g_tap_speculating;
}

int BlockPin(const GameState& state)
{
    if (!IsRealGame(state)) { return -1; }
    for (std::size_t k = 0; k < t_ctx.spec.size(); ++k)
    {
        const Effect& e = t_ctx.spec[k];
        if (e.kind != Kind::Block || e.from != state.turn_number || t_ctx.block_used[k] != 0) { continue; }
        t_ctx.block_used[k] = 1;
        return e.index;
    }
    return -1;
}

void SetBlockEnumerate(bool on) { t_ctx.block_enum = on; }
bool BlockEnumerate() { return t_ctx.block_enum; }

int AttackPin(const GameState& state)
{
    if (!IsRealGame(state)) { return -1; }
    for (std::size_t k = 0; k < t_ctx.spec.size(); ++k)
    {
        const Effect& e = t_ctx.spec[k];
        if (e.kind != Kind::Attack || e.from != state.turn_number || t_ctx.attack_used[k] != 0) { continue; }
        t_ctx.attack_used[k] = 1;
        return e.index;
    }
    return -1;
}

void LogAttack(const GameState& state, const std::vector<std::string>& cands, long long rule_mask, long long threat_mask,
               int pin, const std::vector<std::string>& declared)
{
    if (!IsRealGame(state)) { return; }
    ojson j;
    j["job"]         = t_ctx.job;
    j["gi"]          = t_ctx.gi;
    j["round"]       = state.turn_number;
    j["effect"]      = "attack";
    j["n"]           = -1;        // not a spec effect: never counted into an effect's `applied`
    j["kind"]        = "attack";
    j["phase"]       = "attack";
    j["cands"]       = cands;
    j["rule_mask"]   = rule_mask;
    j["threat_mask"] = threat_mask;
    j["pin"]         = pin;
    j["declared"]    = declared;
    j["applied"]     = 0;
    Emit("ctrl-inject", j);
}

void SnapshotPrePump(const GameState& state)
{
    if (!IsRealGame(state)) { return; }
    t_ctx.prepump = std::make_shared<GameState>(state);
    t_ctx.prepump_turn = state.turn_number;
    t_ctx.prepump_have = true;
}

bool TakePrePump(const GameState& state, GameState& out)
{
    if (!t_ctx.prepump_have || !IsRealGame(state)) { return false; }
    t_ctx.prepump_have = false;
    if (t_ctx.prepump_turn != state.turn_number || !t_ctx.prepump) { t_ctx.prepump.reset(); return false; }
    out = *t_ctx.prepump;
    t_ctx.prepump.reset();
    return true;
}

void LogBlocks(const GameState& state, int count, int total, int chosen, int pin, const std::vector<std::string>& plan,
               int capped, int pumped, int pump_differs, int multi)
{
    if (!IsRealGame(state)) { return; }
    ojson j;
    j["job"]     = t_ctx.job;
    j["gi"]      = t_ctx.gi;
    j["round"]   = state.turn_number;
    j["effect"]  = "block";
    j["n"]       = -1;        // not a spec effect: never counted into an effect's `applied`
    j["kind"]    = "block";
    j["phase"]   = "block";
    j["count"]   = count;
    j["total"]   = total;
    j["chosen"]  = chosen;
    j["pin"]     = pin;
    if (capped >= 0) { j["capped"] = capped; }
    if (pumped >= 0) { j["pumped"] = pumped; j["pump_differs"] = pump_differs; }
    if (multi >= 0) { j["multi"] = multi; }
    j["applied"] = plan.empty() ? 0 : 1;
    j["plan"]    = plan;
    Emit("ctrl-inject", j);
}

bool BenefitPending(const GameState& state)
{
    if (!t_armed) { return false; }
    if (!t_ctx.returns.empty()) { return true; }
    for (const Effect& e : t_ctx.spec)
    {
        if ((e.kind == Kind::Tax || e.kind == Kind::ZeroToughness) && e.to >= state.turn_number) { return true; }
        if (e.kind == Kind::Body && e.to >= state.turn_number) { return true; }   // a blocker still due to leave
    }
    return false;
}

void FinishGame(const GameState& state, int win_turn)
{
    if (!t_armed) { return; }
    const int r = state.turn_number;
    FinalizeCounters(state, r);
    {
        RoundRec& rec = Rec(r);
        rec.seen        = true;
        rec.life        = state.Opponent().life;
        rec.poison      = state.Opponent().poison_counters;
        rec.opp_library = static_cast<int>(state.Opponent().library.size());
        if (!rec.skipped) { rec.spells_cast = state.spells_cast_this_turn; }
        rec.life_gain   = t_ctx.life_delta;
    }
    if (!t_ctx.record) { return; }
    const Player& opp = state.Opponent();
    std::string kill = "none";
    if (OpponentHasLost(state))
    {
        if (opp.life <= 0)                { kill = "life"; }
        else if (opp.PoisonLost())        { kill = "poison"; }
        else if (state.opponent_decked)   { kill = "decked"; }
        else if (state.won_by_effect)     { kill = "alt"; }
        else                              { kill = "other"; }
    }
    ojson j;
    j["job"]          = t_ctx.job;
    j["gi"]           = t_ctx.gi;
    j["wt"]           = win_turn;
    j["kill"]         = kill;
    j["through_life"] = kill == "life";
    j["start_life"]   = t_ctx.start_life;
    j["life_gain"]    = t_ctx.life_delta;
    j["skipped"]      = static_cast<int>(state.ctrl_skipped_turns);
    j["free_turns"]   = static_cast<int>(state.free_turns_taken);
    j["kill_on_opp_turn"] = t_ctx.kill_on_opp_turn;
    ojson rounds = ojson::array();
    for (int x = 1; x < static_cast<int>(t_ctx.rounds.size()); ++x)
    {
        const RoundRec& rr = t_ctx.rounds[static_cast<std::size_t>(x)];
        if (!rr.seen) { continue; }
        ojson o;
        o["r"]           = x;
        o["life"]        = rr.life;
        // Damage the goldfisher has dealt by the end of this round: the life it has taken away, net of what the
        // `life` effects had added by then (start + gains so far - now).
        o["dmg"]         = t_ctx.start_life + rr.life_gain - rr.life;
        o["life_gain"]   = rr.life_gain;
        o["poison"]      = rr.poison;
        o["opp_library"] = rr.opp_library;
        o["spells_cast"] = rr.spells_cast;
        o["opp_turn_life"] = rr.opp_turn_life;
        ojson names = ojson::array();
        for (const std::string& n : rr.spells) { names.push_back(n); }
        o["spells"]      = names;
        if (rr.skipped) { o["skipped"] = true; }
        rounds.push_back(o);
    }
    j["rounds"] = rounds;
    Emit("ctrl-game", j);
}

int ApplyOwnerOp(GameState& state, OwnerOp op, const std::vector<int>& numbers)
{
    const int me = state.active_player_index;
    std::vector<int> mine;
    for (int num : numbers)
    {
        const int bi = FindBf(state, num);
        if (bi >= 0 && state.battlefield[static_cast<std::size_t>(bi)].controller_index == me) { mine.push_back(num); }
    }
    if (mine.empty()) { return 0; }
    int applied = 0;
    switch (op)
    {
    case OwnerOp::Destroy:
    {
        // P9: the destroy was already decided in the OTHER side's state, where a regeneration shield on the projection
        // was used if it applied (the projection survived, so no Destroy crossed). A Destroy that crosses is therefore
        // never regenerated again here: a real-state shield must not undo it (CR 701.15; this also carries "can't be
        // regenerated" across with no flag on the message). Inert with no shield up.
        CantBeRegeneratedScope no_regen(true);
        std::vector<std::string> outcome;
        DoDestroy(state, mine, outcome);
        for (const std::string& o : outcome) { if (o == "destroyed" || o.rfind("umbra armor", 0) == 0) { ++applied; } }
        break;
    }
    case OwnerOp::Exile:
        ResolveCastTriggerTargets(state, 1 - me, "Duel effect", mine, /*destroy=*/false);
        for (int num : mine) { if (FindBf(state, num) < 0) { ++applied; } }
        break;
    case OwnerOp::Bounce:
        for (int num : mine)
        {
            const int bi = FindBf(state, num);
            if (bi >= 0) { ReturnPermanentToOwnersHand(state, bi, "Duel effect"); ++applied; }
        }
        SweepOrphanedAuras(state);
        break;
    case OwnerOp::Tap:
        for (int num : mine)
        {
            Permanent& p = state.battlefield[static_cast<std::size_t>(FindBf(state, num))];
            if (!p.tapped) { p.tapped = true; ++applied; }
        }
        break;
    case OwnerOp::Sacrifice:
        // One at a time through the engine's sacrifice chokepoint (graveyard, sacrifice + dies watchers), re-found by
        // number: a dies trigger may add or remove permanents between them.
        for (int num : mine)
        {
            const int bi = FindBf(state, num);
            if (bi < 0) { continue; }
            SacrificePermanentAt(state, me, bi);   // every permanent: OnCreatureDies runs the leave cascade + refreshes
            ++applied;
        }
        SweepOrphanedAuras(state);
        break;
    case OwnerOp::Dies:
    {
        // One simultaneous state-based death (CR 704.3): indestructible does not keep them, and umbra armor and
        // regeneration replace only a DESTROY (CR 702.89a, 701.19), so neither is consulted.
        std::vector<DestroyedTogether> gone;
        std::vector<Permanent> unearth_left;
        applied = DestroyRemoveTogether(state, mine, "State-based action", gone, unearth_left, /*sba=*/true);
        DestroyFireTogether(state, 1 - me, gone, unearth_left);
        break;
    }
    }
    return applied;
}

}  // namespace ctrlinject
