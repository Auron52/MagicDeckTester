#include "core/UpkeepPriority.h"
#include "core/OutputHealth.h"
#include "core/EnvFlags.h"
#include <bit>            // std::popcount -- portable replacement for __builtin_popcount (MSVC has no such builtin)
#include <iostream>
#include <fstream>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <random>
#include <algorithm>
#include <charconv>
#include <vector>
#include <thread>
#include <atomic>
#include <cmath>
#include <tuple>
#include <sstream>
#include <cstdlib>
#include <map>
#include <optional>
#include <set>            // --tap-pref (reference-replay payment-tap preference)
#include "deck/DeckLoader.h"
#include "cards/CardDatabase.h"
#include "core/HeuristicDefaults.h"
#include "core/FlagRegistry.h"
#include "core/MemBudget.h"
#include "runner/GoldFishRunner.h"
#include "runner/BatchRunner.h"
#include "ai/AIEngine.h"
#include "ai/TurnSolver.h"
#include "core/GameEngine.h"
#include "core/OpponentDeck.h"
#include "core/GameLogger.h"
#include "core/PlayReplyTape.h"  // mid-plan replies survive the line payer's restart
#include "core/SpellEffects.h"   // LookKind / TopDisposition / EnumerateTopDispositions for look-top decisions
#include "core/FreeTurns.h"      // MTG_FREE_TURNS: the scenario loader applies the opening hurdles
#include "core/HardwareConcurrency.h"
#include "ai/MulliganProfileIO.h"
#include "ai/Profiler.h"
#include "ai/DecisionProviders.h"   // SelectDecisionProvider for --scenario
#include "ai/ManaPayment.h"      // CastOrderKey for the --cast-order-report sort; the pre-tap API
#include "ai/EngineFlags.h"      // HumanPreTapEnabled (the decision JSON's `taps` affordance)
#include "ai/ManaOracle.h"       // AuditLine: the validation's "can the search find this line"
#include <nlohmann/json.hpp>        // --scenario board spec

static void PrintUsage(const char* prog)
{
    std::cerr << "Usage: " << prog
              << " <deckfile> [--games N] [--seed S] [--max-turns T]"
                 " [--depth D] [--budget-ms M] [--profile path] [--log-dir path] [--cards-json path]\n"
              << "  <deckfile>      Plain text (.txt) or Cockatrice (.cod) decklist\n"
              << "  --games N       Number of games to simulate (default: 10000)\n"
              << "  --seed S        Base RNG seed (omit to generate randomly)\n"
              << "  --max-turns T   Maximum turns before declaring no-win (default: 8)\n"
              << "  --depth D       Lookahead depth (higher = stronger but slower). Omit --depth AND\n"
              << "                  --budget-ms to use the deck's value_play play policy (or the built-in\n"
              << "                  d5/budget-20 default). Passing either reproduces the old CLI behavior.\n"
              << "  --budget-ms M   Per-decision search budget in deterministic 'virtual ms';\n"
              << "                  0 = unlimited (default: 0). Alias: --timeout-ms\n"
              << "  --ignore-play-profile  Bypass a deck's derived value_play lock so an explicit\n"
              << "                  --depth/--budget-ms can be used for A/B (else that combination errors)\n"
              << "  --threads N     Worker threads (default: 0 = auto, affinity-based CPU count)\n"
              << "  --profile P     Path to a .profile.json file (default: auto-detect deckname.profile.json)\n"
              << "  --log-dir P     Write one JSON game log per game into this directory\n"
              << "  --exhaustive-keep  Load the exhaustive keep sidecar under --claude-play too\n"
              << "                  (claude-play skips it by default; it costs ~68s/launch to parse\n"
              << "                  and mulligan optimality is irrelevant to play verification)\n"
              << "  --cards-json P  Path to card definitions JSON (default: src/cards/data/cards.json)\n"
              << "  --list-flags    Print every MTG_* env flag this build reads (the registry the\n"
                 "                  startup unknown-flag warning checks against) and exit\n"
              << "  --print-heuristic-defaults-path  Print which heuristic_defaults.env this binary\n"
                 "                  reads (path, resolution rule, active lines) and exit\n";
}

static std::vector<std::string> SortedHandNames(GameState& state)
{
    std::vector<std::string> names;
    for (const Card& c : state.ActivePlayer().hand) { names.push_back(c.m_name); }
    std::sort(names.begin(), names.end());
    return names;
}

// ---- Claude-play / human-play prototype (opt-in; --claude-play) ---------------
// An external decision provider drives the goldfish's MAIN phases (combat + cleanup
// stay on the engine heuristics). Stateless-replay protocol: each process run replays
// the deterministic game (fixed seed + game-index) applying the pre-supplied --choices,
// and when it reaches the first un-chosen main-phase decision it prints that decision
// (current legal info + enumerated plan proposals) and exits with code 70. The driver
// (a Claude agent) reads it, appends a plan index, and re-invokes. When every decision
// is supplied the game finishes and the result (win turn) is printed. Purpose: a flag-
// generating verification sweep -- a game Claude wins earlier than the AI, or a plan
// set that looks wrong, is a flag for the analyzer's convergence loop to investigate.
static void JsonStr(std::ostream& os, const std::string& s)
{
    os << '"';
    for (char c : s)
    {
        if (c == '"' || c == '\\') { os << '\\' << c; }
        else if (c == '\n') { os << "\\n"; }
        else if (c == '\r') { os << "\\r"; }
        else if (c == '\t') { os << "\\t"; }
        else if (static_cast<unsigned char>(c) < 0x20)
        {
            constexpr char hex[] = "0123456789abcdef";
            os << "\\u00" << hex[(static_cast<unsigned char>(c) >> 4) & 15]
               << hex[static_cast<unsigned char>(c) & 15];
        }
        else { os << c; }
    }
    os << '"';
}

static void JsonNameArray(std::ostream& os, const std::vector<std::string>& names)
{
    os << '[';
    for (size_t i = 0; i < names.size(); ++i)
    {
        if (i) { os << ", "; }
        JsonStr(os, names[i]);
    }
    os << ']';
}

// Battlefield as {name, is_land} objects so the GUI classifies lands by the REAL card type
// (Permanent::card.IsLand) instead of a fragile name regex (e.g. Blood Crypt is a land but
// matches no obvious land suffix). Sorted by name for a stable render.
static void JsonBattlefield(std::ostream& os, const GameState& s, int controller)
{
    // One displayable counter group on a permanent: a kind (drives the GUI badge colour),
    // a human label (tooltip), and the count. A permanent may carry several kinds at once
    // (e.g. a depletion land that also caught a +1/+1), hence a vector.
    struct Cnt { const char* kind; const char* label; int count; };
    struct Row { std::string name; bool is_land; bool is_le; std::vector<Cnt> counters; int idx; bool tapped;
                 int num; bool is_aura; bool is_equip; int attached_to;
                 std::string imprinted_land; // Lens's exiled land name, displayed under that Lens
                 std::string imprinted_card; // Anvil's linked nonland card / ISOCHRON SCEPTER's imprinted instant
                                             // (USER 2026-12-13), each drawn attached under its host
                 std::string printed;      // copy-entrant's PRINTED card name ("" = not a copy)
                 std::string taps;         // MANUAL TAP/PAY faces ("GU"); "" = none needing no feed
                 // ...and the rest of HumanPreTapOfferFor's answer, for the sources the first version
                 // did not offer (filters and sacrifice sources; USER 2026-10-22): the FED mode's faces
                 // ("UR"; "UU","UR","RR"), what that feed costs ("{1}"), whether the tap sacrifices the
                 // permanent, and a one-line description. All empty for every source offered before.
                 std::vector<std::string> tap_fed;
                 std::string tap_feed;
                 bool tap_sac;
                 std::string tap_note;
                 // The ANY-COLOUR land Auras riding this source's tap (Fertile Ground / Trace of
                 // Abundance), (name, legal letters), in the order a `tap=` token's `+<AURA>`
                 // suffixes are matched. Empty for every source with no such Aura.
                 std::vector<HumanPreTapAura> tap_auras;
                 // Energy ONE coloured tap of this source costs (Aether Hub: 1); 0 = free.
                 int tap_energy;
                 // LIVE yield of one tap of a SCALED source (Accomplished Alchemist: X = life gained
                 // this turn; Priest of Titania: the Elf count); -1 = not a scaled source (key absent).
                 int yield;
                 // CURRENT power / toughness of a creature (printed + counters + until-EOT pumps + lords
                 // + Auras + Equipment -- what combat reads); has_pt false for a non-creature.
                 bool has_pt; int power; int toughness;
                 // SUMMONING SICK (USER 2026-11-04: "it would be nice to see which are summoning sick on the field"):
                 // a creature that entered this turn and cannot attack (no haste from any source). Emitted only when true.
                 bool sick;
                 // MORPH (CR 708.5: we may look at our own face-down permanents): a face-down row shows the
                 // REAL card (name = the image key) with a face-down marker and its turn-face-up cost.
                 bool face_down = false; bool megamorph = false; std::string face_up_cost; };
    std::vector<Row> rows;
    for (int pi = 0; pi < static_cast<int>(s.battlefield.size()); ++pi)
    {
        const Permanent& p = s.battlefield[pi];
        if (p.controller_index != controller) { continue; }
        // is_le: this permanent is a "discard a land: deal N" outlet (Land's Edge) -> the GUI
        // makes it the clickable SOURCE for the discard-to-Land's-Edge activation.
        const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
        bool is_le = d && d->params.discard_land_damage > 0;
        // Aggregate counters by kind so the GUI can draw one badge per kind (with a count).
        int p1 = 0, m1 = 0, loy = 0, poi = 0, dep = 0, luck = 0, divi = 0;
        for (const Counter& ct : p.counters)
        {
            switch (ct.type)
            {
                case Counter::Type::PlusOnePlusOne:   p1  += ct.count; break;
                case Counter::Type::MinusOneMinusOne: m1  += ct.count; break;
                case Counter::Type::Loyalty:          loy += ct.count; break;
                case Counter::Type::Poison:           poi += ct.count; break;
                case Counter::Type::Depletion:        dep += ct.count; break;
                case Counter::Type::Luck:             luck += ct.count; break;
                case Counter::Type::Divinity:         divi += ct.count; break;   // Myojin
            }
        }
        std::vector<Cnt> cs;
        if (p1)                 { cs.push_back({ "p1p1",      "+1/+1",     p1 }); }
        if (m1)                 { cs.push_back({ "m1m1",      "-1/-1",     m1 }); }
        if (loy)                { cs.push_back({ "loyalty",   "loyalty",   loy }); }
        if (poi)                { cs.push_back({ "poison",    "poison",    poi }); }
        if (dep)                { cs.push_back({ "depletion", "depletion", dep }); }
        if (luck)               { cs.push_back({ "luck",      "luck",      luck }); }
        if (divi)               { cs.push_back({ "divinity",  "divinity",  divi }); }
        if (p.charge_counters)
        { const bool mine = d && d->params.mana_counters_are_mining;
          cs.push_back({ mine ? "mining" : "charge", mine ? "mining" : "charge",
                         p.charge_counters }); }
        if (p.verse_counters)   { cs.push_back({ "verse",     "verse",     p.verse_counters }); }
        if (p.storage_counters) { cs.push_back({ "storage",   "storage",   p.storage_counters }); }
        // Cumulative upkeep AGE counters (Varchild's War-Riders): the cost SCALES with this count
        // (one opponent Survivor token per age counter, every upkeep), so it is the single number
        // that explains why the drain accelerates -- it belongs on the board like every other
        // counter kind (viewer issue #12). Additive display field; absent when zero.
        if (p.age_counters)     { cs.push_back({ "age",       "age",       p.age_counters }); }
        // SPORE counters (the Thallid family) and QUEST counters (Beastmaster Ascension). Both are
        // display REQUIREMENTS, not niceties: without them a human cannot see how close a Thallid is
        // to its third spore counter, or how close the Ascension is to switching on a +5/+5 team
        // anthem -- which is the entire read of a Fungus board and makes the attack decision
        // unplayable by hand. Additive display fields; absent when zero.
        if (p.spore_counters)   { cs.push_back({ "spore",     "spore",     p.spore_counters }); }
        // FADE counters (Saproling Burst). A HARD viewer requirement, not decoration: this count
        // IS the power and toughness of every Saproling the Burst has made, so without the badge
        // a human cannot read their own board -- and it is also the number of activations left.
        if (p.fade_counters)    { cs.push_back({ "fade",      "fade",      p.fade_counters }); }
        // TIME counters (vanishing -- Keldon Marauders): the count IS how many more upkeeps the body
        // survives, so the human needs it to read the board.
        if (p.time_counters)    { cs.push_back({ "time",      "time",      p.time_counters }); }
        if (p.quest_counters)   { cs.push_back({ "quest",     "quest",     p.quest_counters }); }
        // Hone counters (Dwalin): NOT optional display -- the total IS the equipped
        // creature's hidden power bonus, so without the badge the board's real power is
        // unreadable. The spore/quest precedents are documented the same way.
        if (p.hone_counters)    { cs.push_back({ "hone",      "hone",      p.hone_counters }); }
        // Oil counters (Migloz, Maze Crusher; Beasts E): the budget all three of its abilities spend.
        if (p.oil_counters)     { cs.push_back({ "oil",       "oil",       p.oil_counters }); }
        // num = stable per-copy id; is_aura/is_equip + attached_to let the viewer draw an Aura or
        // an attached Equipment overlapping the creature (m_number) it enchants/equips
        // (0 = unattached). Additive display fields (equipment added 2026-08-14 -- attached
        // equipment previously rendered free-floating).
        bool is_aura  = d && d->params.is_aura;
        bool is_equip = d && d->params.is_equipment;
        const int att = p.aura_attached_to > 0 ? p.aura_attached_to : p.equipped_to;
        // MANUAL TAP/PAY affordance: the faces THIS permanent may be pre-tapped for, straight from
        // the engine's own legality test (HumanPreTapFaces), so the GUI can never offer a tap
        // ApplyHumanPreTap would refuse -- one function, no mirrored rule to drift. Absent (and
        // therefore un-clickable) for a tapped permanent, an opponent's, a non-source, a summoning-
        // sick creature, and restricted mana (creature-only / big-spell-only: the floating pool would
        // launder it). Absent for the whole board when MTG_HUMAN_PRE_TAP=0.
        std::string taps;
        // ...and, for a land carrying an "adds an additional ONE MANA OF ANY COLOR" Aura (Fertile
        // Ground, Trace of Abundance), the Auras whose colour the human must ALSO choose when they
        // hand-tap it -- straight from the same engine function ApplyHumanPreTap enforces, for the
        // same one-rule-no-drift reason as `taps` itself. USER, 2026-09-11: "Tap mana doesn't work
        // for Fertile Ground. There should be a choice there."
        std::vector<HumanPreTapAura> tap_auras;
        // USER 2026-10-22 (NivMizzetCombo): "Can you also change the Tap Mana feature to allow me to
        // use artifact and creature sources?" -- so a filter (Izzet Signet, Cascade Bluffs, Ferrous
        // Lake) publishes its FED faces in `tap_fed` with their cost in `tap_feed`, and a sacrifice
        // source (Generator Servant, a Treasure, Lotus Bloom) publishes `taps` plus `tap_sac`. Same
        // one function as `taps`, so the offer and the rule still cannot drift.
        std::vector<std::string> tap_fed;
        std::string tap_feed, tap_note;
        bool tap_sac = false;
        if (controller == s.active_player_index && HumanPreTapEnabled())
        {
            const HumanPreTapOffer offer = HumanPreTapOfferFor(s, p);
            taps = offer.free_faces;
            tap_auras = HumanPreTapAuraFaces(s, p);
            tap_fed = offer.fed_faces;
            if (!offer.fed_faces.empty()) { tap_feed = offer.feed; }
            tap_sac = offer.sacrifice && !offer.free_faces.empty();
            if (!offer.free_faces.empty() || !offer.fed_faces.empty()) { tap_note = offer.note; }
        }
        // ...and what ONE coloured tap of it costs in energy (Aether Hub's {E}), so the dialog can
        // say which of its two abilities the player is about to use rather than leaving the spend
        // to be discovered afterwards. Absent (0) for every source in every other deck.
        const int tap_energy = d ? d->params.energy_per_colored_tap : 0;
        // The scaled source's live per-tap yield (claude-play sweep seed 80005: "Alchemist taps shows
        // WUBRG not X amount") -- `taps` says WHICH colours, this says HOW MANY. Additive; absent for
        // every fixed-yield source.
        int yield = (d && IsScaledManaDork(*d)) ? PermanentManaYield(s, p, *d) : -1;
        // ...and a LAND whose tap is raised by a bonus it does not print -- a land Aura (Wild Growth) or a
        // global land-tap bonus (Vernal Bloom, Nissa, Gauntlet of Power): `taps` still names the land's own
        // face ("G"), so a Forest under a Bloom read as tapping for one {G} (Hydras sweep, seed 50004).
        // The yield badge carries the whole tap. Absent for every land with no such bonus.
        if (yield < 0 && d && p.card.IsLand() && LandAuraBonus(s, p) > 0)
        { yield = PermanentManaYield(s, p, *d); }
        // Current P/T (sweep: "creature current power/toughness incl. temp pumps not exposed"). The
        // shared combat readers, so the number shown is the number combat deals / SBA checks.
        const bool has_pt = p.card.IsCreature() || p.is_animated;
        // ...plus a lone attacker's exalted +N/+N (until end of turn), which combat adds to its damage rather than
        // writing a temp pump: the display-only PlayCombatDisplay hint (Boars 5d sweep, seed 97004).
        const int  exl    = has_pt ? PlayCombatShownExalted(s, p) : 0;
        const int  pw     = has_pt ? CombatPowerOf(p, s) + exl : 0;
        const int  tf     = has_pt ? LethalToughness(p, s) + exl : 0;
        bool sick = false;
        if (has_pt && p.entered_this_turn)
        {
            Permanent q = p;
            q.tapped = false;   // sickness, not the tap state, is the question
            q.temp_attack_despite_defender = true;   // ...nor defender (a wall is "sick" only if it entered this turn)
            sick = !CanAttackFull(q, s.battlefield, p.controller_index);
        }
        std::string anvil_card;
        if (p.anvil_imprinted_card_number > 0)
        {
            for (const Card& exiled : s.exile)
            { if (exiled.m_number == p.anvil_imprinted_card_number) { anvil_card = exiled.m_name.str(); break; } }
        }
        rows.push_back({ p.card.m_name, p.card.IsLand(), is_le, std::move(cs), pi, p.tapped,
                         p.card.m_number, is_aura, is_equip, att, p.lens_imprinted_land.str(), anvil_card,
                         p.copy_printed_name.str(),
                         std::move(taps), std::move(tap_fed), std::move(tap_feed), tap_sac,
                         std::move(tap_note), std::move(tap_auras), tap_energy, yield, has_pt, pw, tf, sick });
        if (const std::optional<Card> imp = ScepterImprintedCard(s, p))
        { rows.back().imprinted_card = imp->m_name.str(); }
        if (const CardDefinition* real = FaceDownRealDef(p))
        {
            Row& r = rows.back();
            r.face_down = true;
            r.name      = real->card.m_name;
            r.megamorph = real->params.megamorph_cost.has_value();
            const ManaCost& fc = real->params.morph_cost ? *real->params.morph_cost : *real->params.megamorph_cost;
            r.face_up_cost = fc.ToString();
        }
    }
    std::sort(rows.begin(), rows.end(),
              [](const Row& a, const Row& b){ return a.name < b.name; });
    os << '[';
    for (size_t i = 0; i < rows.size(); ++i)
    {
        if (i) { os << ", "; }
        os << "{ \"name\": "; JsonStr(os, rows[i].name);
        os << ", \"idx\": " << rows[i].idx;
        os << ", \"num\": " << rows[i].num;
        if (IsRingBearer(s.battlefield[rows[i].idx])) { os << ", \"ring_bearer\": true, \"legendary\": true"; }
        if (rows[i].tapped) { os << ", \"tapped\": true"; }
        if (rows[i].sick)   { os << ", \"sick\": true"; }
        if (rows[i].face_down)
        {
            os << ", \"face_down\": true, \"megamorph\": " << (rows[i].megamorph ? "true" : "false")
               << ", \"face_up_cost\": "; JsonStr(os, rows[i].face_up_cost);
        }
        if (rows[i].is_aura)  { os << ", \"is_aura\": true"; }
        // "Enchant player" Curse (Permanent::enchanted_player): whom it enchants, for the board badge.
        if (const int ep = s.battlefield[static_cast<std::size_t>(rows[i].idx)].enchanted_player; ep >= 0)
        {
            os << ", \"enchanted_player\": " << ep << ", \"enchants\": \""
               << (ep == 2 ? "opponent head 2" : ep == controller ? "you" : "opponent") << "\"";
        }
        if (rows[i].is_equip) { os << ", \"is_equip\": true"; }
        if (rows[i].attached_to > 0)
        {
            // `attached_to` is the HOST's `num` (its stable m_number -- what the GUI groups on, and
            // what saved references were rendered from; unchanged). `attached_to_idx` is the same
            // host's battlefield `idx`, for a protocol reader that indexes by idx (sweep seed 80012
            // read the num as an idx). Additive; absent if the host is not found.
            os << ", \"attached_to\": " << rows[i].attached_to;
            for (int hi = 0; hi < static_cast<int>(s.battlefield.size()); ++hi)
            {
                if (s.battlefield[hi].card.m_number == rows[i].attached_to)
                { os << ", \"attached_to_idx\": " << hi; break; }
            }
        }
        if (!rows[i].imprinted_land.empty())
        { os << ", \"imprinted_land\": "; JsonStr(os, rows[i].imprinted_land); }
        if (!rows[i].imprinted_card.empty())
        { os << ", \"imprinted_card\": "; JsonStr(os, rows[i].imprinted_card); }
        std::vector<std::string> encoded;
        for (const GameState::CipherLink& link : s.cipher_links)
        { if (link.host_number == rows[i].num) { encoded.push_back(link.card.m_name.str()); } }
        if (!encoded.empty())
        { os << ", \"encoded\": "; JsonNameArray(os, encoded); }
        // Copy-entrant provenance (Sakashima's Protege): the row's `name` is the COPIED card
        // (that IS what the permanent is); `printed` names the card that was actually cast so
        // the viewer can badge it -- otherwise the copy is indistinguishable from a real one.
        if (!rows[i].printed.empty()) { os << ", \"printed\": "; JsonStr(os, rows[i].printed); }
        os << ", \"is_land\": " << (rows[i].is_land ? "true" : "false");
        if (rows[i].is_le) { os << ", \"is_le\": true"; }
        if (!rows[i].taps.empty()) { os << ", \"taps\": "; JsonStr(os, rows[i].taps); }
        // The conversion / sacrifice half of the offer (see Row). Emitted only when it says
        // something, so every source the first version offered keeps its exact frame.
        if (!rows[i].tap_fed.empty())
        {
            os << ", \"tap_fed\": [";
            for (size_t j = 0; j < rows[i].tap_fed.size(); ++j)
            { if (j) { os << ", "; } JsonStr(os, rows[i].tap_fed[j]); }
            os << "], \"tap_feed\": "; JsonStr(os, rows[i].tap_feed);
        }
        if (rows[i].tap_sac) { os << ", \"tap_sac\": true"; }
        if (!rows[i].tap_note.empty()) { os << ", \"tap_note\": "; JsonStr(os, rows[i].tap_note); }
        // Both additive and both emitted only when they say something: a source with no any-colour
        // Aura and no energy cost publishes neither key, so every other deck's frame is unchanged.
        if (!rows[i].tap_auras.empty())
        {
            os << ", \"tap_auras\": [";
            for (size_t j = 0; j < rows[i].tap_auras.size(); ++j)
            {
                if (j) { os << ", "; }
                os << "{ \"name\": "; JsonStr(os, rows[i].tap_auras[j].name);
                os << ", \"num\": " << rows[i].tap_auras[j].num;
                os << ", \"faces\": "; JsonStr(os, rows[i].tap_auras[j].faces);
                os << " }";
            }
            os << "]";
        }
        if (rows[i].tap_energy > 0) { os << ", \"tap_energy\": " << rows[i].tap_energy; }
        if (rows[i].yield >= 0) { os << ", \"yield\": " << rows[i].yield; }
        if (rows[i].has_pt) { os << ", \"power\": " << rows[i].power << ", \"toughness\": " << rows[i].toughness; }
        if (!rows[i].counters.empty())
        {
            os << ", \"counters\": [";
            for (size_t j = 0; j < rows[i].counters.size(); ++j)
            {
                if (j) { os << ", "; }
                const Cnt& c = rows[i].counters[j];
                os << "{ \"kind\": \"" << c.kind << "\", \"label\": \"" << c.label
                   << "\", \"count\": " << c.count << " }";
            }
            os << "]";
        }
        os << " }";
    }
    os << ']';
}

// Card category for the play palette / on-field plan rendering. NB "spell" is avoided on purpose:
// in MTG every non-land cast is a spell, so it's ambiguous. The useful split for the board is
// where the card ends up -- a land plays as the land drop; an instant/sorcery is NON-PERMANENT
// (won't stay on the battlefield, shown set apart); everything else casts into a permanent.
static const char* HandKind(const CardDefinition* d)
{
    if (!d) { return "permanent"; }
    if (d->card.IsLand()) { return "land"; }
    if (d->card.IsInstant() || d->card.IsSorcery()) { return "nonpermanent"; }
    return "permanent";
}

// A draw-engine card (Treasure Hunt, Ponder, ...) -- casting it draws, which triggers a
// human-play breakpoint (the chooser re-fires so you re-decide with the revealed cards). The
// GUI flags these so you know to commit them WITHOUT a land if you want to play a revealed one.
static bool HandIsDraw(const CardDefinition* d)
{
    if (!d) { return false; }
    return d->tmpl == CardTemplate::DrawSpell
        || d->tmpl == CardTemplate::DrawX
        || d->tmpl == CardTemplate::DrawUntilNonland;
}

// One-line human-readable summary of a candidate plan (land drop + casts).
// Resolve a creature's m_number (an aura's enchant_target) to its card name for display, so two
// otherwise-identical aura casts read as distinct plans ("Rancor -> Kor Spiritdancer" vs "-> Bogle").
static std::string EnchantTargetName(const GameState& s, int m_number)
{
    // Any permanent you control, not only a creature: an "Enchant land" aura's host is a LAND, and
    // restricting this to creatures made every land-aura plan read "-> #31" instead of "-> Kitchen"
    // -- which is precisely the choice the player is being asked to make (WHICH land carries it).
    for (const Permanent& p : s.battlefield)
        if (p.controller_index == s.active_player_index && p.card.m_number == m_number)
        { return p.card.m_name.str(); }
    // A same-turn creature target (cast this turn to carry the Aura) is still in hand at enumeration, so
    // resolve its name there too -- else the plan reads "-> #38" instead of "-> Light-Paws".
    for (const Card& c : s.ActivePlayer().hand)
        if (c.m_number == m_number)
        { return c.m_name.str(); }
    // The opponent's permanents last (a blink outlet targets "another creature", theirs included):
    // the passive opponent's spawns carry ids now (GameState.h next_opp_spawn_number), and
    // "blink 2/2 Creature" is the choice the viewer is actually offering.
    for (const Permanent& p : s.battlefield)
        if (p.card.m_number == m_number)
        { return p.card.m_name.str(); }
    // A land this line's own fetch finds is a legal Aura host while it is still in the library.
    for (const Card& c : s.ActivePlayer().library)
        if (c.m_number == m_number)
        { return c.m_name.str(); }
    return "#" + std::to_string(m_number);
}

// The host's name DISAMBIGUATED by a " #k" ordinal whenever the active player has more than one
// candidate host of that name, counted over the battlefield AND the hand (in that order, 1-based).
//
// WHY THE HAND IS PART OF THE COUNT, and why this is a bug fix rather than cosmetics. An "Enchant
// land" Aura's legal hosts span the lands already in play AND the land being PLAYED this turn --
// which is still in HAND at enumeration time. EnchantTargetName resolves both to the bare card
// name, so with two copies of one land the two plan variants read as identical twins:
//
//   EDF seed 10 T2 (user-reported 2026-09-09), hand holds Brushland #7, battlefield holds Brushland #6:
//     idx 2 | land=Brushland; cast: Fertile Ground -> Brushland      (enchant_target 6, the OLD land)
//     idx 3 | land=Brushland; cast: Fertile Ground -> Brushland      (enchant_target 7, the NEW land)
//
// That is already the "a decision menu must never hold identical twins" defect the rad-mode note
// below was written for. But the same collapse also reaches CheckLine, where the `enchant` sub's
// CHOICE STRING is what the variant dedup keys on: two subs reading "Brushland" share a signature
// and the second variant is silently DELETED, so no viewer-side fix can recover it (the human drags
// the Aura onto the new land, the only surviving variant names the old one, and the Aura lands on
// the wrong host). TurnSolver's SubChoiceHostLabel could not catch this because it counts
// BATTLEFIELD permanents only: with one Brushland in play and one in hand its total is 1, so it
// adds no suffix at all and then returns "" for the in-hand host.
//
// Counting by NAME over battlefield+hand may occasionally suffix a host that was never actually a
// second candidate (a spare copy sitting in hand). That direction is safe on purpose: an extra
// ordinal is cosmetic, whereas a MISSING one merges two genuinely different hosts and costs the
// player the choice. Ordering is battlefield order then hand order, stable within one decision.
static std::string AuraHostLabel(const GameState& s, int m_number)
{
    const std::string name = EnchantTargetName(s, m_number);
    if (name.empty() || name[0] == '#') { return name; }   // unresolved -> already unambiguous
    int total = 0, ordinal = 0;
    for (const Permanent& p : s.battlefield)
    {
        if (p.card.m_name.str() != name) { continue; }
        ++total;
        if (p.card.m_number == m_number) { ordinal = total; }
    }
    for (const Card& c : s.ActivePlayer().hand)
    {
        if (c.m_name.str() != name) { continue; }
        ++total;
        if (c.m_number == m_number) { ordinal = total; }
    }
    return (total <= 1 || ordinal == 0) ? name : (name + " #" + std::to_string(ordinal));
}

// THE EXECUTED ORDER of a plan's actions, for DISPLAY (Vampires sweep item J, seed 91015): a plan listed
// "Stromkirk Condemned: +1/+1, Voldaren Estate: create a Blood token" ran the Blood first -- the trailing
// pass runs its activations in TurnSolver::OrderTrailingActivations' order (the provider's
// ActivationOrderRank + the count bands), not the plan vector's -- so the human read one sequence and
// got another (here at {1} rather than the {0} the pump's madness Baron would have made). Listed in the
// order it runs: every non-trailing action in vector order, then the trailing activations sorted
// exactly as both worlds sort them. Only for a plan holding a Vampires activation (every other deck's
// menu is byte-identical); identity otherwise.
static std::vector<std::size_t> DisplayActionOrder(const GameState& s, const TurnSolver::Plan& plan)
{
    // MORPH: a LEAD turn-face-up flip runs before every cast, so it is listed first (the plan vector holds it
    // after the casts); a TRAIL flip where it runs. Identity for every plan without a flip (TurnSolver's note).
    if (s.deck_has_morph) { return TurnSolver::FaceUpDisplayOrder(&s, plan); }
    std::vector<std::size_t> ord(plan.actions.size());
    for (std::size_t i = 0; i < ord.size(); ++i) { ord[i] = i; }
    // Midrange Burn's canonical cast ranks make Bolt precede spectacle and
    // a newly cast creature precede Blaze targeting it. Display the same
    // order the apply uses, while keeping explicitly searched/human orders.
    if (!plan.searched_order && std::string(ResolveProvider(s).Name()) == "MidrangeBurn")
    {
        std::vector<std::size_t> casts, slots;
        for (std::size_t i = 0; i < ord.size(); ++i)
        {
            const Action& a = plan.actions[i];
            if (a.kind == Action::Kind::CastFromHand && !a.sacrifice_land)
            { casts.push_back(i); slots.push_back(i); }
        }
        std::stable_sort(casts.begin(), casts.end(), [&](std::size_t x, std::size_t y)
        { return CastOrderLess(s, plan.actions[x], plan.actions[y]); });
        for (std::size_t i = 0; i < slots.size(); ++i) { ord[slots[i]] = casts[i]; }
    }
    bool vamp = false;
    int trailing = 0;
    for (const Action& a : plan.actions)
    {
        if (TurnSolver::IsTrailingActivation(a.kind)) { ++trailing; }
        if ((a.kind == Action::Kind::ActivatePermAbility
             && (a.ability_mode == Action::AbilityMode::TransformSelf || a.ability_mode == Action::AbilityMode::TapSubtypeSteal
                 || a.ability_mode == Action::AbilityMode::TapSubtypeLifegain
                 || a.ability_mode == Action::AbilityMode::TapSacTransform
                 || a.ability_mode == Action::AbilityMode::TapBlood || a.ability_mode == Action::AbilityMode::BloodDraw))
            || (a.kind == Action::Kind::ActivatePump && a.gy_exile_mode == 4)
            || (a.kind == Action::Kind::SacCreatureOutlet && a.def != nullptr && IsDiscardSacOutlet(a.def->params)))
        { vamp = true; }
    }
    if (!vamp || trailing < 2 || plan.human_action_order) { return ord; }
    std::vector<std::size_t> out;
    std::vector<Action> tr;
    for (std::size_t i = 0; i < plan.actions.size(); ++i)
    {
        if (!TurnSolver::IsTrailingActivation(plan.actions[i].kind)) { out.push_back(i); continue; }
        tr.push_back(plan.actions[i]);
        tr.back().eval = static_cast<int>(i);   // a carrier for the index (the sort never reads eval)
    }
    TurnSolver::OrderTrailingActivations(s, tr);
    for (const Action& a : tr) { out.push_back(static_cast<std::size_t>(a.eval)); }
    return out;
}

// THE CONVOKE BODIES each creature-spell convoke cast of `plan` REALLY taps (Markov Baron; Vampires sweep
// item D: plans differing only in their convoke arm printed identically). Off a PROBE apply of the plan on
// a copy -- every chooser and sink paused, so no human is asked -- with the display recorder armed at the
// probe's own apply depth (g_convoke_tap_record; nested search rollouts never record): the realised taps,
// so a body the plan's own land returns (Bloodghast) or its own earlier cast adds is named, and two casts
// never both claim one body. Records are matched to the plan's actions by (card, requested counts) in
// execution order. One label per action; empty for every action without a creature convoke arm, and the
// probe is skipped entirely for a plan without one (every other deck).
static std::vector<std::string> ConvokeLabelsFor(const GameState& s, const TurnSolver::Plan& plan)
{
    std::vector<std::string> labels(plan.actions.size());
    // A noncreature cast-time convoke spell (Sprout Swarm) is labelled like a creature spell's arm: the
    // human no longer picks the bodies at the cast (USER 2026-12-15), so the probe's realised taps ARE the
    // taps the line makes.
    auto is_arm = [](const Action& a) -> bool
    {
        if (a.kind != Action::Kind::CastFromHand || (a.convoke_green <= 0 && a.convoke_other <= 0)) { return false; }
        return ConvokeTapsAtCast(a.def ? a.def : CardDatabase::Instance().Lookup(a.card_name));
    };
    bool any = false;
    for (const Action& a : plan.actions) { if (is_arm(a)) { any = true; break; } }
    if (!any) { return labels; }
    std::vector<ConvokeTapRecord> recs;
    {
        RevealLogPause _quiet;
        GameState c = s;
        std::vector<ConvokeTapRecord>* const prev = g_convoke_tap_record;
        const int prev_depth = g_convoke_record_depth;
        g_convoke_tap_record  = &recs;
        g_convoke_record_depth = 1;   // the probe's own ApplyPlanDirect
        TurnSolver::ApplyPlan(c, plan, s.phase != Phase::PostCombatMain);
        g_convoke_tap_record  = prev;
        g_convoke_record_depth = prev_depth;
    }
    std::vector<char> used(recs.size(), 0);
    for (std::size_t i = 0; i < plan.actions.size(); ++i)
    {
        const Action& a = plan.actions[i];
        if (!is_arm(a)) { continue; }
        for (std::size_t r = 0; r < recs.size(); ++r)
        {
            if (used[r] || recs[r].spell != a.card_name.str()
                || recs[r].want_pip != a.convoke_green || recs[r].want_other != a.convoke_other) { continue; }
            used[r] = 1;
            for (const std::string& b : recs[r].bodies) { if (!labels[i].empty()) { labels[i] += ", "; } labels[i] += b; }
            if (labels[i].empty()) { labels[i] = "no untapped body"; }
            break;
        }
        if (!labels[i].empty()) { continue; }
        // Not realised on the probe (the cast dropped): the pre-plan projection, said as such.
        const CardDefinition* cvd = a.def ? a.def : CardDatabase::Instance().Lookup(a.card_name);
        if (cvd == nullptr) { continue; }
        for (const std::string& b : ConvokeArmBodyLabels(s, s.active_player_index, *cvd, a.convoke_green,
                                                         a.convoke_other, a.convoke_plan_pip, a.convoke_plan_other))
        { if (!labels[i].empty()) { labels[i] += ", "; } labels[i] += b; }
        labels[i] += " -- projected; the cast does not resolve on the probe";
    }
    return labels;
}

// The label of ONE dig action (a cycle / a sacrifice-to-draw). Under UNPREDICTABLE CYCLONE the draw of a
// nonland's cycling is REPLACED -- "to draw" would be false; name the walk (the shared CycleDrawReplacer +
// the cycled card's types). A replacer the PLAN itself casts counts too: a plan's cycle runs after its
// casts (the cycle seed, "cast Unpredictable Cyclone, cycle Street Wraith"), so it is out by then.
static std::string DigActionLabel(const Action& a, const GameState& s, const TurnSolver::Plan& plan)
{
    if (!a.dig_sacrifice)
    {
        const CardDefinition* cd = CardDatabase::Instance().LookupInterned(a.card_name);
        const CardDefinition* rep = cd ? CycleDrawReplacer(s, s.active_player_index, *cd) : nullptr;
        if (cd != nullptr && rep == nullptr && !cd->card.IsLand())
        {
            for (const Action& b : plan.actions)
            {
                if (b.kind != Action::Kind::CastFromHand) { continue; }
                const CardDefinition* bd = b.def ? b.def : CardDatabase::Instance().Lookup(b.card_name);
                if (bd != nullptr && bd->params.cycle_draw_exile_shared_type_freecast) { rep = bd; break; }
            }
        }
        if (rep != nullptr)
        {
            std::string types;
            if (cd->card.IsCreature())     { types += types.empty() ? "creature" : "/creature"; }
            if (cd->card.HasType(CardType::Artifact))    { types += types.empty() ? "artifact" : "/artifact"; }
            if (cd->card.IsEnchantment())  { types += types.empty() ? "enchantment" : "/enchantment"; }
            if (cd->card.IsInstant())      { types += types.empty() ? "instant" : "/instant"; }
            if (cd->card.IsSorcery())      { types += types.empty() ? "sorcery" : "/sorcery"; }
            if (cd->card.HasType(CardType::Planeswalker)) { types += types.empty() ? "planeswalker" : "/planeswalker"; }
            return "cycle " + a.card_name.str() + " (" + rep->card.m_name.str() + ": exile until a "
                 + (types.empty() ? std::string("shared type") : types) + ", may cast it free)";
        }
    }
    return (a.dig_sacrifice ? "sacrifice " : "cycle ") + a.card_name + " to draw";
}

// `swap_in_combat` = the action index of a main-phase Aura swap human play will apply in the COMBAT
// window instead (TurnSolver::HumanSwapDefersToCombat), -1 = none; that swap's label says so.
static std::string SummarizePlan(const TurnSolver::Plan& plan, const GameState& s, int swap_in_combat = -1)
{
    std::ostringstream os;
    const std::vector<std::string> convoke_labels = ConvokeLabelsFor(s, plan);   // item D
    // Pure dig line (human play): cycle a land / sacrifice Fiery Islet to draw -- show just the
    // ability, not "land=none; cast: ...", since a dig spends no land drop and casts nothing.
    if (plan.actions.size() == 1 && plan.actions[0].kind == Action::Kind::DigDraw
        && plan.land_to_play.empty())
    {
        return DigActionLabel(plan.actions[0], s, plan);
    }
    // A tap pinger's MANUAL ping (human play; TurnSolver::AppendHumanManualPingPlans): a standalone line
    // that spends no land drop and casts nothing -- name the ability, like a dig.
    if (TurnSolver::IsHumanManualPingPlan(plan))
    {
        const Action& a = plan.actions[0];
        return "tap " + a.card_name.str() + ": " + PermAbilityLabelFor(a.ability_mode, a.def);
    }
    if (plan.land_decided && !plan.land_to_play.empty())
    {
        os << "land=" << plan.land_to_play;
        // RAD MODE (Mariposa Military Base: "You may have this land enter tapped. If you do, you get
        // two rad counters"). A real SEARCHED axis -- EnumeratePlans duplicates every land plan, one
        // per mode -- so leaving it out of the summary made 62 of turn 3's 168 plans byte-identical
        // TWINS of the other 106. Picking index 119 instead of 13 gave a different game (life 18 /
        // library 47 rather than 20 / 49) off two menu entries that read exactly the same, which is
        // the one thing a decision menu must never do. Only ACCEPT is annotated: rad_mode -1 is
        // "no such land in this plan" and 0 is the ordinary decline, and both print as they always
        // did, so every deck without such a land is byte-identical.
        // A Lotus land's land-entry pin is its SACRIFICE pick (LotusSacrificePicks), never a rad mode.
        const CardDefinition* lotus_ld = (plan.rad_mode >= 0 && !plan.land_to_play.empty())
                                       ? CardDatabase::Instance().Lookup(plan.land_to_play) : nullptr;
        if (lotus_ld != nullptr && LandLotusSacrificeCount(lotus_ld->params) > 0)
        { os << " (sacrifice pick " << plan.rad_mode << ")"; }
        else if (plan.rad_mode == 1) { os << " (enters tapped, +rad)"; }
        // MDFC LAND FACE (Branchloft // Boulderloft Pathway) -- the SAME defect the rad_mode note
        // above describes, and found the same way: a Stage 5d claude-play sweep in which SEVEN
        // independent player agents each reported the Pathway's two faces as byte-identical menu
        // entries. The axis is real and searched (Plan::land_face, TurnSolver.h) and both faces
        // resolve correctly -- SummarizePlan simply never read it, and `land_to_play` holds the
        // FRONT name for both faces, so picking the wrong twin silently commits the manabase to the
        // wrong COLOUR. On this deck that is a live trap rather than a cosmetic one: 4 of 17 lands
        // are Pathways, the commitment is irreversible, and the only white costs in the list are
        // Nykthos Paragon's {4}{W}{W} and Blighted Steppe's {3}{W}.
        //
        // Only the BACK face is annotated: in every zone but the battlefield a double-faced card IS
        // its front face (CR 712.2), so a front-face plan reads exactly as it always did and every
        // deck without an MDFC land is byte-identical. The browser viewer was never affected -- it
        // routes land_face through CheckLine as an explicit `face` sub-choice -- so this fixes the
        // `--claude-play` plan menu specifically, which is the surface the sweeps read.
        if (plan.land_face == "back")
        {
            const CardDefinition* ld = CardDatabase::Instance().Lookup(plan.land_to_play);
            if (ld != nullptr && !ld->params.mdfc_back_name.empty())
            { os << " -> " << ld->params.mdfc_back_name << " (back face)"; }
            else { os << " (back face)"; }
        }
        // SEARCHED LAND-DROP POSITION (Plan::land_slot): the land is played AFTER this plan's casts
        // (-1) or right after its k-th landfall-watcher cast (k), so a landfall permanent it casts sees
        // it. Annotated only when set, so every plan of every deck without a landfall card reads
        // exactly as before -- and the positions of one land + cast set are never byte-identical menu
        // twins (the rad_mode / land_face lesson above).
        if (plan.land_slot == TurnSolver::kLandSlotAfterCasts) { os << " (after the casts)"; }
        else if (plan.land_slot > 0)
        {
            // Name the watcher cast it follows, in the plan's own action order (the k-th watcher).
            int seen = 0; std::string after_name;
            for (const Action& a : plan.actions)
            {
                // The enumeration's own count (TurnSolver::LandSlotCounts: a haste cast for a Teetering Peaks drop).
                if (!TurnSolver::LandSlotCounts(s, a, plan.land_to_play)) { continue; }
                if (++seen == plan.land_slot) { after_name = a.card_name.str(); break; }
            }
            os << " (after " << (after_name.empty() ? "landfall cast #" + std::to_string(plan.land_slot)
                                                    : after_name) << ")";
        }
        // A KAROO at an earlier position (Plan::land_slot <= -2, MTG_KAROO_POSITION): played right
        // before the r-th counted cast. A plan that counts EVERY hand cast / graveyard cast / Vial put
        // (TurnSolver::KarooSlotEvery: the human menu's rule) names that card in the plan's own order.
        else if (plan.land_slot <= -2)
        {
            const int r = TurnSolver::KarooSlotOrdinal(plan.land_slot);
            int seen = 0; std::string before_name;
            if (TurnSolver::KarooSlotEvery(plan.land_slot))
            {
                for (const Action& a : plan.actions)
                {
                    if (a.kind != Action::Kind::CastFromHand && a.kind != Action::Kind::CastFromGraveyard
                        && a.kind != Action::Kind::ActivateVial) { continue; }
                    if (++seen == r) { before_name = a.card_name.str(); break; }
                }
            }
            os << " (before " << (before_name.empty() ? "cast #" + std::to_string(r) : before_name) << ")";
        }
        // THE LAND'S SOURCE (Plan::land_from_top, Courser of Kruphix): the library top, not a hand
        // copy. Annotated only when set (every other deck reads byte-identically), and the top Forest
        // and a hand Forest are never menu twins.
        if (plan.land_from_top) { os << " (from library top)"; }
        if (plan.land_exile_number > 0) { os << " (from exile #" << plan.land_exile_number << ")"; }
        os << "; ";
    }
    else if (plan.land_decided)                           { os << "land=none; "; }
    std::vector<std::string> casts;
    std::vector<char>        vial_tag;   // parallel to casts: 1 = an ActivateVial entry, 2 = a cast, 0 = other
    for (const std::size_t disp_i : DisplayActionOrder(s, plan))   // item J: the order it executes in
    {
        const Action& a = plan.actions[disp_i];
        std::string tag;
        switch (a.kind)
        {
            case Action::Kind::CastFromHand:
            {
                tag = a.card_name;
                if (a.cast_from_top) { tag += " (from library top)"; }
                // An {X} spell's X is the whole difference between its variants (claude-play sweep
                // gi5: every Rolling Earthquake X read "Rolling Earthquake"). X=0 is a real line
                // (the Spellshock trigger), so it prints too. A tutor-put cast prints its X beside
                // the fetch below instead.
                if (a.tutor_target.empty() && a.chosen_x >= 0)
                {
                    const CardDefinition* xd = a.def ? a.def : CardDatabase::Instance().Lookup(a.card_name);
                    // Human play's "target player draws X" cast is ONE representative per target: the
                    // real X is the follow-up `x_value` decision at the cast, so the menu must not
                    // claim an X the human has not chosen. The lethal X is named for the kill.
                    if (xd && xd->tmpl == CardTemplate::DrawX && HumanPlayActive())
                    {
                        const int lx = (a.draw_target != 0) ? opponentdeck::ForcedDrawLethalX(s) : 0;
                        tag += (lx > 0 && a.chosen_x >= lx)
                                   ? " (X chosen at cast; lethal X=" + std::to_string(lx) + ")"
                                   : std::string(" (X chosen at cast)");
                    }
                    else if (xd && xd->card.m_mana_cost.has_x) { tag += " (X=" + std::to_string(a.chosen_x) + ")"; }
                    // Toxic Deluge: X is LIFE (no {X} in the cost), and the X fan is the whole difference between its
                    // variants. Not on Cyclone's Remand-only cast (a Remand rider; X = 0, never resolves).
                    else if (xd && xd->params.pay_x_life_all_creatures_minus_x && a.remand_by.empty())
                    { tag += " (pay X=" + std::to_string(a.chosen_x) + " life)"; }
                    // "Target player draws X" (Stroke of Genius): WHO draws is half of what tells two
                    // variants apart -- "you draw 5" and "the opponent draws 40 (deck-out)" share a name.
                    if (xd && xd->params.draw_target_player)
                    { tag += (a.draw_target != 0) ? " \xE2\x86\x92 opponent draws" : " \xE2\x86\x92 you draw"; }
                    // Unite the Coalition: the opponent's share of the draw picks (0 = all ours, unlabelled).
                    if (xd && xd->params.modal_choose_n > 0 && a.draw_target > 0)
                    {
                        const int od = a.draw_target * std::max(1, xd->params.modal_draw_per_choice);
                        tag += " (opponent draws " + std::to_string(od) + ")";
                    }
                }
                // Terastodon's destroy count K rides chosen_x with no {X} in the cost, and the K fan is
                // the whole difference between its variants (claude-play sweep gi5: four plans read
                // "cast: Terastodon" and differed only in actions[].x). The victims themselves are
                // picked on the board at resolution.
                if (a.tutor_target.empty())
                {
                    const CardDefinition* td = a.def ? a.def : CardDatabase::Instance().Lookup(a.card_name);
                    if (td && td->params.etb_destroy_own_noncreature_max > 0)
                    {
                        if (a.chosen_x == kEtbKxHeuristic)  { tag += " (destroy: count decided on resolution)"; }
                        else if (a.chosen_x <= 0)           { tag += " (destroy none)"; }
                        else { tag += " (destroy " + std::to_string(a.chosen_x) + ")"; }
                    }
                }
                // AuraHostLabel, not EnchantTargetName: two same-named candidate hosts (one in play,
                // one being played this turn) otherwise render this plan and its sibling identically.
                // Magnetic Theft: the EQUIPMENT target is half of what tells two pair variants apart
                // ("Magnetic Theft (Colossus Hammer on Swiftblade Vindicator) -> Kor Duelist"); the
                // creature half follows as the arrow below. The human re-picks both on the board at
                // resolution, so this names the preselected default. Gated on the field.
                if (a.attach_equip_id != 0)
                {
                    tag += " (" + AuraHostLabel(s, a.attach_equip_id);
                    for (const Permanent& p : s.battlefield)
                    {
                        if (p.controller_index != s.active_player_index || p.card.m_number != a.attach_equip_id) { continue; }
                        if (p.equipped_to != 0) { tag += " on " + AuraHostLabel(s, p.equipped_to); }
                        break;
                    }
                    tag += ")";
                }
                // CREATURE-SPELL CONVOKE (Markov Baron; Vampires sweep item D): plans that differ only in
                // their convoke arm printed byte-identically ("land=Swamp; cast: Markov Baron" four times
                // over). Name the bodies the arm taps -- projected on the pre-plan board, cheapest first
                // (ConvokeArmBodyLabels) -- so the menu never holds twins. Gated on a creature convoke
                // arm, so every other deck's summary is unchanged.
                {
                    const std::size_t ai = static_cast<std::size_t>(&a - plan.actions.data());
                    if (ai < convoke_labels.size() && !convoke_labels[ai].empty())
                    { tag += " (convoke: " + convoke_labels[ai] + ")"; }
                }
                if (const CardDefinition* modal_def = a.def ? a.def : CardDatabase::Instance().Lookup(a.card_name);
                    modal_def && modal_def->params.boros_charm_modal)
                {
                    if (a.chosen_x == 1)
                    {
                        const std::string target = a.enchant_target == 0 ? "opponent"
                            : a.enchant_target == -1 ? "you" : AuraHostLabel(s, a.enchant_target);
                        tag += " (4 damage to " + target + ")";
                    }
                    else if (a.chosen_x == 2) { tag += " (your permanents gain indestructible)"; }
                    else if (a.chosen_x == 3)
                    { tag += " (double strike to " + AuraHostLabel(s, a.enchant_target) + ")"; }
                }
                else if (const CardDefinition* em_def = a.def ? a.def : CardDatabase::Instance().Lookup(a.card_name);
                         em_def && !em_def->params.exile_all_modes.empty())
                { tag += " (exile all " + ExileAllModesText(*em_def, a.chosen_x) + ")"; }
                // BRING TO LIGHT: the colour spend (converge) and the searched pin -- the find, its take / decline, the
                // free spell's inner pick and creature / player target. Human play: the spend only (the rest is asked
                // at resolution).
                else if (const CardDefinition* bl = a.def ? a.def : CardDatabase::Instance().Lookup(a.card_name);
                         bl && bl->params.tutor_exile_may_cast_free && bl->params.tutor_max_mv_is_converge)
                {
                    tag += " (converge " + std::to_string(ConvergeOfBill(a.cost));
                    if (a.chosen_x > 0) { tag += ": spend +" + ConvergeMaskLabel(a.chosen_x); }
                    tag += ")";
                    const ConvergeTutorPin pin = DecodeConvergeTutorPin(a.tutor_target.str());
                    if (pin.fail) { tag += " -> find nothing"; }
                    else if (pin.pinned)
                    {
                        tag += " -> " + pin.found;
                        if (pin.decline) { tag += " (leave it exiled)"; }
                        else
                        {
                            const CardDefinition* fd = CardDatabase::Instance().Lookup(pin.found);
                            if (fd != nullptr && fd->card.IsLand()) { tag += " (cannot be cast: exiled)"; }
                            else
                            {
                                tag += " (cast it";
                                if (!pin.inner.empty()) { tag += ": " + pin.inner; }
                                if (fd != nullptr && PerLandTypeNeedsCreatureTarget(fd->params))
                                {
                                    tag += a.enchant_target > 0 ? " -> " + AuraHostLabel(s, a.enchant_target)
                                                                : std::string(" -> opponent's creature");
                                }
                                if (fd != nullptr && IsDiscardTargetPlayerSpell(fd->params))
                                { tag += a.player_target != 0 ? " at the opponent" : " at you"; }
                                tag += ")";
                            }
                        }
                    }
                }
                else if (const CardDefinition* vote_def = a.def ? a.def : CardDatabase::Instance().Lookup(a.card_name);
                         vote_def && vote_def->params.expropriate_vote)
                {
                    tag += a.chosen_x ? " (your vote: time; opponent: money)"
                                      : " (your vote: money; opponent: money)";
                    if (a.enchant_target > 0)
                    { tag += " — take " + AuraHostLabel(s, a.enchant_target); }
                }
                else if (a.awaken)
                { tag += " (awaken " + AuraHostLabel(s, a.enchant_target) + ")"; }
                else if (a.enchant_target > 0) { tag += " \xE2\x86\x92 " + AuraHostLabel(s, a.enchant_target); }
                // The no-own-creature "cash the cantrip off their body" variant (kTrickOpponentTarget).
                else if (a.enchant_target == kTrickOpponentTarget)
                { tag += " \xE2\x86\x92 opponent's creature"; }
                // Tutor-put cast (Chord of Calling): the baked FETCH and X are the whole
                // difference between variants, and without them the menu held identical twins
                // and the fetch was invisible (seed-7 play-test: the picked plan silently
                // grabbed a 1-drop). Same lesson as the Pod/blink labels below.
                else if (const CardDefinition* tn = a.def ? a.def : CardDatabase::Instance().Lookup(a.card_name);
                         tn && tn->params.tooth_and_nail)
                {
                    tag += a.chosen_x == 2 ? " (entwined: search, then put)"
                         : a.chosen_x == 1 ? " (put from hand)" : " (search to hand)";
                }
                else if (const CardDefinition* fd = a.def ? a.def : CardDatabase::Instance().Lookup(a.card_name);
                         fd && fd->params.finale_of_devastation)
                {
                    if (HumanPlayActive()) { tag += " (choose X and creature at cast)"; }
                    else if (a.tutor_target.str().size() > 3)
                    {
                        tag += a.tutor_target.str()[0] == 'G' ? " -> graveyard " : " -> library ";
                        tag += a.tutor_target.str().substr(3);
                        if (a.tutor_target.str()[0] == 'G' && a.tutor_target.str()[1] == '1')
                        { tag += " (also shuffle library)"; }
                        tag += " (X=" + std::to_string(a.chosen_x) + ")";
                    }
                    else { tag += " (find nothing; X=" + std::to_string(a.chosen_x) + ")"; }
                }
                else if ([&]() { FixedBurnPin bp; return DecodeFixedBurnPin(a.tutor_target.str(), bp); }())
                {
                    FixedBurnPin bp; DecodeFixedBurnPin(a.tutor_target.str(), bp);
                    // Human play names the paired (Blaze) default the cast will preselect, not the
                    // collapsed representative's pin (DisplayedFixedBurnPin).
                    bp = DisplayedFixedBurnPin(s, s.active_player_index,
                                               a.def ? a.def : CardDatabase::Instance().Lookup(a.card_name), bp);
                    tag += " → " + FixedBurnPinLabel(s, s.active_player_index, bp);
                    if (a.tutor_target.str().compare(0, 10, "fireblast:") == 0)
                    { tag += " (sacrifice two Mountains)"; }
                }
                else if (a.tutor_target.str().compare(0, 10, "fireblast:") == 0)
                { tag += " (sacrifice two Mountains)"; }
                else if (a.tutor_target.str() == kTutorDeclineTarget)
                { tag += " \xE2\x86\x92 fail to find (X=" + std::to_string(a.chosen_x) + ")"; }
                else if (const CardDefinition* ld = a.def ? a.def : CardDatabase::Instance().Lookup(a.card_name);
                         ld && ld->params.return_up_to_gy_lands > 0)
                {
                    const std::string& pin = a.tutor_target.str();
                    if (pin == "L") { tag += " (return no lands)"; }
                    else
                    {
                        tag += " (return ";
                        std::size_t pos = 1;
                        bool first = true;
                        while (pos < pin.size())
                        {
                            const std::size_t end = pin.find(',', pos);
                            const std::string token = pin.substr(pos, end == std::string::npos
                                                                   ? end : end - pos);
                            int number = 0;
                            const auto parsed = std::from_chars(token.data(), token.data() + token.size(), number);
                            if (!first) { tag += ", "; }
                            first = false;
                            const auto& gy = s.players[static_cast<std::size_t>(s.active_player_index)].graveyard;
                            const auto it = std::find_if(gy.begin(), gy.end(), [&](const Card& c)
                            { return c.m_number == number; });
                            tag += it == gy.end() ? "card" : it->m_name.str();
                            tag += " #" + std::to_string(number);
                            if (end == std::string::npos) { break; }
                            pos = end + 1;
                        }
                        tag += ")";
                    }
                }
                else if (const CardDefinition* xd = a.def ? a.def : CardDatabase::Instance().Lookup(a.card_name);
                         xd && xd->params.modal_exile_target_artifact_enchantment
                         && ModalExileArtEnchPinTarget(a.tutor_target.str()) > 0)
                {
                    // Archdruid's Charm mode 3 (the AX<n> pin): name the target, not the pin.
                    const int tn = ModalExileArtEnchPinTarget(a.tutor_target.str());
                    std::string nm = "permanent";
                    for (const Permanent& q : s.battlefield)
                    { if (q.card.m_number == tn) { nm = q.card.m_name.str(); break; } }
                    tag += " (exile " + nm + " #" + std::to_string(tn) + ")";
                }
                else if (const CardDefinition* dad = a.def ? a.def : CardDatabase::Instance().Lookup(a.card_name);
                         dad && dad->params.etb_destroy_artifact_enchantment
                         && EtbDestroyArtEnchPinTarget(a.tutor_target.str()) > 0)
                {
                    // Indrik Stomphowler's searched ETB target (the DA<n> pin): name the target, not the pin.
                    const int tn = EtbDestroyArtEnchPinTarget(a.tutor_target.str());
                    std::string nm = "card in hand";
                    for (const Permanent& q : s.battlefield)
                    { if (q.card.m_number == tn) { nm = q.card.m_name.str(); break; } }
                    tag += " (destroy " + nm + " #" + std::to_string(tn) + ")";
                }
                else if (const CardDefinition* cvd = a.def ? a.def : CardDatabase::Instance().Lookup(a.card_name);
                         cvd && cvd->params.destroy_opp_enchantments_then_own_if_untapped_land
                         && (a.tutor_target.str() == "VK" || a.tutor_target.str() == "VS"))
                {
                    // Calming Verse's searched KEEP / SWEEP-SELF axis.
                    tag += a.tutor_target.str() == "VK" ? " (tap all lands first: yours survive)"
                                                        : " (leave lands: destroys yours too if one is untapped)";
                }
                else if (const CardDefinition* fvd = a.def ? a.def : CardDatabase::Instance().Lookup(a.card_name);
                         fvd && fvd->params.destroy_up_to_artifacts_enchantments > 0
                         && a.tutor_target.str().rfind("FV", 0) == 0)
                {
                    // Force of Vigor's searched target set: name the targets, not the pin.
                    std::vector<int> nums;
                    DestroyUpToArtEnchPinTargets(a.tutor_target.str(), nums);
                    if (nums.empty()) { tag += " (no targets)"; }
                    else
                    {
                        tag += " (destroy ";
                        for (std::size_t ni = 0; ni < nums.size(); ++ni)
                        {
                            std::string nm = "permanent";
                            std::string side;
                            for (const Permanent& q : s.battlefield)
                            {
                                if (q.card.m_number != nums[ni]) { continue; }
                                nm = q.card.m_name.str();
                                side = q.controller_index == s.active_player_index ? "your " : "opponent's ";
                                break;
                            }
                            if (ni > 0) { tag += ", "; }
                            tag += side + nm + " #" + std::to_string(nums[ni]);
                        }
                        tag += ")";
                    }
                }
                else if (const CardDefinition* dcd = a.def ? a.def : CardDatabase::Instance().Lookup(a.card_name);
                         dcd && dcd->params.destroy_target_artifact_creature_enchantment_land
                         && a.tutor_target.str().rfind("DC", 0) == 0)
                {
                    // Decimate's searched target tuple: name the four targets (artifact, creature, enchantment, land).
                    std::array<int, 4> nums{};
                    if (DecimatePinTargets(a.tutor_target.str(), nums))
                    {
                        static const char* const kSlot[4] = { "artifact", "creature", "enchantment", "land" };
                        tag += " (destroy ";
                        for (std::size_t ni = 0; ni < 4; ++ni)
                        {
                            std::string nm = "permanent", side;
                            for (const Permanent& q : s.battlefield)
                            {
                                if (q.card.m_number != nums[ni]) { continue; }
                                nm = q.card.m_name.str();
                                side = q.controller_index == s.active_player_index ? "your " : "opponent's ";
                                break;
                            }
                            if (ni > 0) { tag += ", "; }
                            tag += std::string(kSlot[ni]) + ": " + side + nm + " #" + std::to_string(nums[ni]);
                        }
                        tag += ")";
                    }
                }
                else if (const CardDefinition* evd = a.def ? a.def : CardDatabase::Instance().Lookup(a.card_name);
                         evd && evd->params.modal_exile_all_card_type && MercilessEvictionPinMode(a.tutor_target.str()) > 0)
                {
                    tag += std::string(" (exile all ") + MercilessEvictionModeName(MercilessEvictionPinMode(a.tutor_target.str()))
                         + ")";
                }
                else if (orderedtutor::IsPackage(a.tutor_target.str()))
                {
                    const auto names = orderedtutor::Decode(a.tutor_target.str());
                    tag += names.empty() ? " (find nothing)" : " (top first: ";
                    for (std::size_t k = 0; k < names.size(); ++k)
                    { if (k) { tag += ", "; } tag += names[k]; }
                    if (!names.empty()) { tag += ")"; }
                }
                else if (!a.tutor_target.empty())
                {
                    tag += " \xE2\x86\x92 " + a.tutor_target.str();
                    if (a.chosen_x > 0) { tag += " (X=" + std::to_string(a.chosen_x) + ")"; }
                }
                // Kitesail Larcenist: WHICH own permanent becomes a Treasure is the whole difference
                // between the cast variants -- name it, or the menu holds identical twins.
                else if (const CardDefinition* ld = a.def ? a.def : CardDatabase::Instance().Lookup(a.card_name);
                         ld && ld->params.etb_treasurify_each_player)
                {
                    // kEtbKxHeuristic = the human's ONLY variant (the board pick comes at
                    // resolution), so it is the plain cast: no tag.
                    if (a.chosen_x > 0)
                    { tag += " \xE2\x86\x92 Treasure: " + AuraHostLabel(s, a.chosen_x); }
                    else if (a.chosen_x != kEtbKxHeuristic) { tag += " (no Treasure)"; }
                }
                else if (const CardDefinition* ld = a.def ? a.def : CardDatabase::Instance().Lookup(a.card_name);
                         ld && ld->params.etb_each_player_sacrifice_creature)
                {
                    std::string victim = "Fleshbag Marauder";
                    if (a.chosen_x > 0) { victim = AuraHostLabel(s, a.chosen_x); }
                    else if (a.chosen_x <= -1000000)
                    {
                        const int number = -1000000 - a.chosen_x;
                        for (const Card& c : s.players[s.active_player_index].hand)
                        { if (c.m_number == number) { victim = c.m_name.str(); break; } }
                    }
                    tag += " (sacrifice " + victim + ")";
                }
                break;
            }
            case Action::Kind::CastFromGraveyard:
            {
                const CardDefinition* gd = CardDatabase::Instance().Lookup(a.card_name.str());
                tag = a.card_name + (a.gy_cast_source_id == kGySelfCastSourceId ? " (from graveyard)"
                                   : a.gy_cast_source_id >= 0 ? " (from graveyard, Lurrus)"
                                   : gd && gd->params.flashback_cost ? " (flashback)" : " (retrace)");
                break;
            }
            case Action::Kind::ActivateVial:      tag = a.card_name + " (vial)"; break;
            case Action::Kind::PlayLand:          tag = a.card_name + " (land)"; break;
            case Action::Kind::CompanionToHand:
                tag = a.chosen_x == 1 ? "Pay {3} for companion, then cast " + a.card_name.str()
                                      : "Pay {3}: put companion " + a.card_name.str() + " into hand";
                break;
            // A suspend card that is ALSO castable (Search for Tomorrow) needs its suspend variant told
            // apart from the cast in the menu; a suspend-only card (Lotus Bloom) keeps its bare name.
            case Action::Kind::Suspend:
            {
                const CardDefinition* sd = CardDatabase::Instance().Lookup(a.card_name.str());
                tag = (sd && sd->card.m_mana_cost.ManaValue() > 0) ? a.card_name + " (suspend)"
                                                                    : std::string(a.card_name.str());
                break;
            }
            case Action::Kind::DigDraw:
                tag = DigActionLabel(a, s, plan); break;
            // Battlefield activations (FiveColour): label as abilities, not bare card names --
            // a bare name reads as a CAST of a card that is not in hand (it confused the
            // play_invariants hand check and any human reading the plan list).
            case Action::Kind::GarthActivate:
                tag = a.card_name + ": conjure " + a.tutor_target;
                // Braingeyser's target player: "you draw" is the unlabelled historical default.
                if (a.draw_target != 0)
                { tag += " \xE2\x86\x92 opponent draws " + std::to_string(a.chosen_x); }
                if (TurnSolver::IsGarthLotusCrack(a))   // conjure-and-crack (autonomous menus only)
                {
                    tag += a.chosen_float_color.empty() ? std::string(" and crack it")
                                                        : " and crack it for " + a.chosen_float_color.str() + "x"
                                                          + std::to_string(a.ritual_float);
                }
                break;
            // "loyalty#1" is a raw index into cards.json -- meaningless to a player, and identical
            // in shape for every walker. Print the ability the way the CARD does, and name the
            // preselected target when the ability has one (the human re-picks it on the board at
            // resolution, so this is a default, not a commitment).
            case Action::Kind::ActivateLoyalty:
                tag = LoyaltyActionLabel(a.card_name.str(), a.loyalty_ability);
                if (a.chosen_x > 0)
                {
                    // Nissa -8's count keeps its " (n)"; Liliana of the Dark Realms' -3 MODE and +1 pick read as words
                    // (LoyaltySummaryChoiceSuffix): "(0)"/"(1)" left the human unable to tell +X/+X from -X/-X before
                    // committing (Shades claude-play sweep seed 61015, 2026-12-16). Label only; no play reads it.
                    // (LoyaltyAbilityOf: a BORROWED ability -- Nicol Bolas, Dragon-God, batch D -- reads its lender's.)
                    const CardDefinition* ld = a.def ? a.def : CardDatabase::Instance().Lookup(a.card_name.str());
                    if (const CardParams::LoyaltyAbilityParam* lab = LoyaltyAbilityOf(ld, a.loyalty_ability))
                    { tag += LoyaltySummaryChoiceSuffix(*lab, a.chosen_x); }
                    else { tag += " (" + std::to_string(a.chosen_x - 1) + ")"; }
                }
                {
                    // Garruk, Caller of Beasts -3's put card ("-- put <name>" / "-- put nothing"; empty elsewhere).
                    const CardDefinition* ld = a.def ? a.def : CardDatabase::Instance().Lookup(a.card_name.str());
                    if (const CardParams::LoyaltyAbilityParam* lab = LoyaltyAbilityOf(ld, a.loyalty_ability))
                    { tag += LoyaltyPutPickSuffix(*lab, a.tutor_target.str()); }
                }
                if (a.enchant_target > 0) { tag += " \xE2\x86\x92 " + EnchantTargetName(s, a.enchant_target); }
                {
                    // Target-player axis (LoyaltyAbilityParam::target_player): name the player, the human sees both.
                    const CardDefinition* ld = a.def ? a.def : CardDatabase::Instance().Lookup(a.card_name.str());
                    const CardParams::LoyaltyAbilityParam* lab = LoyaltyAbilityOf(ld, a.loyalty_ability);
                    if (lab != nullptr && lab->target_player)
                    { tag += a.player_target != 0 ? " \xE2\x86\x92 opponent" : " \xE2\x86\x92 you"; }
                }
                if (a.card_name == "Chandra, Torch of Defiance" && a.loyalty_ability == 0)
                {
                    if (a.ponder_keep == 0) { tag += " (decline cast; deal 2)"; }
                    else
                    {
                        const Action nested = TurnSolver::ChandraNestedCastOption(a.tutor_target.str());
                        tag += " (prefer paid cast: " + nested.card_name.str()
                            + " " + nested.cost.ToString() + ")";
                    }
                }
                break;
            case Action::Kind::Equip:
                // Lizard Blades: the attach is its RECONFIGURE ability, not an equip ability (unless
                // Puresteel's metalcraft has granted it equip {0}) -- the label says which.
                tag = (IsReconfigureAttach(s, s.active_player_index, a.sac_source_id) ? "reconfigure "
                                                                                      : "equip ")
                    + a.card_name + " \xE2\x86\x92 " + EnchantTargetName(s, a.sac_victim_id);
                break;
            case Action::Kind::GraveyardExileAbility:
                tag = a.card_name + (a.gy_exile_mode == 1 ? ": exile instant/sorcery (drain 2)"
                                          : a.gy_exile_mode == 3 ? ": exile two cards (2 damage)"
                                          : ": exile creature (gain 2)");
                break;
            case Action::Kind::GraveyardReturnAbility:
                // One plan variant per legal target, so the label must name WHICH card comes back --
                // except Haunted Fengraf's AT-RANDOM return, which has no target to name (kGyReturnRandom).
                if (a.tutor_target.str() == kGyReturnRandom)
                { tag = a.card_name + ": sacrifice \xE2\x86\x92 return a creature card at random"; }
                else
                {
                    const CardDefinition* rd = CardDatabase::Instance().Lookup(a.card_name.str());
                    const bool sacrifice = !rd || rd->params.gy_return_sacrifices_source;
                    tag = a.card_name + (sacrifice ? ": sacrifice \xE2\x86\x92 return " : ": return ")
                        + a.tutor_target + " to hand";
                }
                break;
            case Action::Kind::GraveyardPlayAbility:
                // One plan variant per legal target: the label names WHICH card is played.
                tag = a.card_name + ": play " + a.tutor_target + " from graveyard (tapped)";
                break;
            case Action::Kind::AttachAllEquipment:
                tag = a.card_name + ": attach all Equipment"; break;
            case Action::Kind::AttachAllFreeEquipment:
                // The COUNT is the whole information content of this entry (see the SummarizePlan
                // label): "equip all free (2)" and "equip all free (11)" are very different plays.
                // Recomputed from the shared predicate, never carried on the Action.
                tag = "equip all free ("
                    + std::to_string(FreeAttachableEquipment(s, s.active_player_index,
                                                             a.sac_victim_id).size())
                    + ") \xE2\x86\x92 " + a.card_name.str(); break;
            case Action::Kind::PutFromHandAbility:
            {
                // Incandescent Soulstoke's put carries riders the human must see before choosing it:
                // haste now, and the body is sacrificed at this turn's end step. Stoneforge's label is
                // unchanged.
                const CardDefinition* srcd = nullptr;
                for (const Permanent& sp : s.battlefield)
                { if (sp.card.m_number == a.sac_source_id) { srcd = CardDatabase::Instance().LookupCached(sp.card); break; } }
                if (srcd != nullptr && (srcd->params.tap_put_grants_haste || srcd->params.tap_put_sac_at_end_step))
                {
                    tag = "put " + a.card_name + " onto battlefield (" + srcd->card.m_name.str()
                        + (srcd->params.tap_put_grants_haste ? ": haste" : ":")
                        + (srcd->params.tap_put_sac_at_end_step ? ", sacrificed at end step)" : ")");
                }
                else { tag = "put " + a.card_name + " onto battlefield (Stoneforge)"; }
                break;
            }
            case Action::Kind::AuraSwap:
                tag = "aura swap: " + EnchantTargetName(s, a.sac_source_id) + " \xE2\x87\x84 "
                    + a.card_name.str();
                if (swap_in_combat >= 0 && &a == &plan.actions[static_cast<std::size_t>(swap_in_combat)])
                { tag += " (in combat, after attacks)"; }
                break;
            case Action::Kind::JitteModeAbility:
            {
                // Mode 3 (+2/+2) names no victim -- it pumps the EQUIPPED creature -- and carries a
                // repeat COUNT on chosen_x, which is the only thing telling a 1-counter spend apart
                // from a 3-counter one in the menu (the sac-outlet count lesson).
                std::string jm = ": gain 2 life";
                if (a.gy_exile_mode == 1)
                { jm = ": -1/-1 \xE2\x86\x92 " + EnchantTargetName(s, a.sac_victim_id); }
                else if (a.gy_exile_mode == 3)
                {
                    // No "-> <host>": the pump has no target -- it is ALWAYS the equipped creature
                    // (USER 2026-08-27: naming one read as an allocation choice that doesn't exist).
                    const int reps = std::max(1, a.chosen_x);
                    jm = ": +2/+2" + (reps > 1 ? " x" + std::to_string(reps) : std::string{});
                }
                tag = a.card_name + jm;
                break;
            }
            // Sac outlets (Skirk Prospector "Sacrifice a Goblin: Add {R}", Siege-Gang, Pashalik):
            // a battlefield ACTIVATION, and the sac COUNT is the whole difference between two
            // otherwise identical menu entries -- a 1-sac and a 3-sac Skirk read the same without
            // it, which is how the human ended up unable to tell them apart (viewer issue #4).
            case Action::Kind::SacForMana:
            case Action::Kind::SacCreatureOutlet:
            {
                const int k = std::max(1, a.sac_count);
                // PERSIST LOOP burst (sac_count > 1 with an explicit victim): "sac 18 creatures"
                // read as impossible on a 4-creature board (5d sweep) -- it is the SAME body
                // sacrificed K times (persist returns it each iteration). Say so.
                if (a.kind == Action::Kind::SacCreatureOutlet && k > 1 && a.sac_victim_id != 0)
                {
                    tag = a.card_name + ": loop " + EnchantTargetName(s, a.sac_victim_id)
                        + " x" + std::to_string(k) + " (persist)";
                    if (a.direct_damage > 0)
                    { tag += " \xE2\x86\x92 " + std::to_string(a.direct_damage) + " damage"; }
                    break;
                }
                // SacForMana sacrifices the SOURCE ITSELF (a Lotus Bloom / Treasure Token -- an
                // artifact, not a creature); only SacCreatureOutlet feeds creatures to an outlet.
                // The shared "creature(s)" suffix mislabeled a Treasure crack as "sac 1 creature"
                // (three independent 2026-08-11 Mirrorwing sweep agents flagged it). Text-only.
                // WHAT IS ACTUALLY EATEN, and WHERE IT COMES FROM (USER-REPORTED 2026-09-25).
                //
                // The two branches below were written for Lotus Bloom and Siege-Gang, and both read
                // wrong for a creature outlet with a required victim subtype -- Utopia Mycon, whose
                // mana half routes through SacForMana with the victim "chosen canonically at apply".
                // So the SacForMana branch's own comment ("sacrifices the SOURCE ITSELF ... an
                // artifact, not a creature") is false for it, and the plan rendered as
                //     "Utopia Mycon: sacrifice for {G}x1"
                // with nothing saying WHAT died. Worse, when no legal victim is on the board the
                // same-line fodder rule (docs/design/sac-fodder-created-in-the-same-line.md) has the
                // line MAKE one first -- here Mycon's own three spore counters become two Saprolings
                // under Doubling Season and one of those is eaten, for a NET GAIN of a Saproling and
                // a saved Peat Bog. None of that appeared in the summary, so the line read as "lose a
                // creature for nothing" and the human reasonably refused it:
                //   "we should not sacrifice our critters to Utopia Mycon. We have enough on board"
                //   "So I lose a creature for nothing."
                // The engine was right and the sentence describing it was wrong -- the viewer-issue-#4
                // lesson this very switch exists to serve. Name the subtype, and say when the fodder
                // is minted by this same line.
                const CardDefinition* od = a.def ? a.def
                                                 : CardDatabase::Instance().Lookup(a.card_name);
                const std::string need_sub =
                    od ? od->params.sac_creature_requires_subtype : std::string();
                std::string victim = need_sub.empty() ? std::string("creature") : need_sub;
                if (od && od->params.sac_creature_outlet && !need_sub.empty())
                {
                    tag = a.card_name + ": sac " + std::to_string(k) + " " + victim
                        + (k == 1 ? "" : "s");
                    // Is there one to eat RIGHT NOW? If not, the line has to create it, and that is
                    // the whole difference between "I lose a creature" and "I gain one and spend it".
                    int have = 0;
                    for (const Permanent& v : s.battlefield)
                    {
                        if (v.controller_index != s.active_player_index || !v.card.IsCreature())
                        { continue; }
                        if (CardHasSubtype(v.card, need_sub)) { ++have; }
                    }
                    if (have < k) { tag += " (this line makes the " + victim + " first)"; }
                }
                else if (a.kind == Action::Kind::SacForMana && od
                         && !od->params.sac_for_mana_victim_land_subtype.empty())
                {
                    // Lake of the Dead: the SOURCE stays (tapped); ANOTHER land is eaten. Say which kind.
                    tag = a.card_name + ": tap, sacrifice a " + od->params.sac_for_mana_victim_land_subtype;
                }
                else
                {
                    tag = (a.kind == Action::Kind::SacForMana)
                        ? a.card_name + ": sacrifice"
                        : a.card_name + ": sac " + std::to_string(k)
                        + (k == 1 ? " creature" : " creatures");
                }
                if (a.kind == Action::Kind::SacForMana && !a.chosen_float_color.empty())
                {
                    // A MULTI-LETTER pin is one mana of EACH letter (Tinder Farm "RW": "Add {R}{W}"), never "{RW}x2".
                    const std::string& fc = a.chosen_float_color.str();
                    if (fc.size() > 1)
                    { tag += " for "; for (char ch : fc) { tag += std::string("{") + ch + "}"; } }
                    else
                    { tag += " for {" + fc + "}\xC3\x97" + std::to_string(std::max(1, a.ritual_float)); }
                }
                // Say what the sacrifice is FOR: its mana gives the creature spell it pays for haste.
                if (a.kind == Action::Kind::SacForMana && od && od->params.sac_for_mana_grants_haste)
                { tag += " (haste to the creature it pays for)"; }
                else if (a.direct_damage > 0) { tag += " \xE2\x86\x92 " + std::to_string(a.direct_damage) + " damage"; }
                // Falkenrath Pit Fighter (Vampires A2): the searched victim and discard are the whole
                // decision. Human play carries neither (both are asked at resolution), so the menu
                // entry says so instead of naming a pick the human has not made.
                if (a.kind == Action::Kind::SacCreatureOutlet && od && IsDiscardSacOutlet(od->params))
                {
                    tag = a.card_name + ": discard "
                        + (a.discard_name.empty() ? std::string("a card") : a.discard_name.str())
                        + ", sac "
                        + (!a.victim_name.empty() ? a.victim_name.str() + " (cast this line)"
                           : a.sac_victim_id != 0 ? EnchantTargetName(s, a.sac_victim_id)
                                                  : "a " + victim)
                        + " \xE2\x86\x92 draw " + std::to_string(od->params.sac_outlet_draw);
                }
                break;
            }
            // Main-phase activated pumps (Minotaur). Without a case here these fell to the
            // "(other)" default and read to the human as a CAST of the card -- Burning-Fist's
            // two-activation pump rendered as "Burning-Fist Minotaur (other)", indistinguishable
            // from casting it, and with no hint that it DISCARDS two cards. The activation count
            // is the whole difference between two otherwise identical menu entries, exactly as
            // for the sac outlets above (viewer issue #4's lesson).
            // Blink outlet (Eldrazi Displacer / Emiel the Blessed). The TARGET and the COUNT are
            // the whole decision, and without them every blink variant renders as an identical
            // "<name> (other)" -- a Stage 5d agent worked around it by declining every blink option
            // rather than gamble, which for a deck whose engine IS a targeted repeatable activation
            // makes the sweep unable to verify the combo at all. sac_victim_id holds the target's
            // m_number; EnchantTargetName resolves battlefield and hand alike.
            case Action::Kind::ActivateBlink:
            {
                tag = a.card_name + ": blink " + EnchantTargetName(s, a.sac_victim_id);
                const int bk = std::max(1, a.chosen_x);
                if (bk > 1) { tag += " x" + std::to_string(bk); }
                // COMBO OFF vs BANK. A human-menu blink count > 3 reaches the menu as EITHER the
                // verified-win standalone plan OR the deliberately-retained biggest banking count,
                // and ONLY the first may promise a win. Keying this on `bk > 3` alone (as it did)
                // labelled the bank a winner: EDF seed 10 T4's "blink Peregrine Drake x9" ran its
                // nine blinks and left the opponent on 20, because the verify never ran at all --
                // the provider's cheap projection cannot see the in-hand Living Wish -> Essence
                // Depleter route the count was sized on, so `plausible` is false on a sink-less
                // board and the trial apply is skipped. Say what is actually true of each.
                // The GUI keys on blink_count / combo_off, not on this text; claude-play agents
                // read it.
                //
                // THREE STATES now, not two (USER 2026-09-10, the rule table): a plan can be
                // OFFERED by the inventory rules without a trial apply having proved the kill.
                // That one says COMBO OFF and names the rule that fired; it does not say "wins".
                if (bk > 3)
                {
                    if (plan.combo_off_verified) { tag += " -- COMBO OFF: wins this turn"; }
                    else if (plan.combo_off_offered)
                    {
                        // SAY THAT IT IS NOT PROVEN. USER, 2026-09-10, after clicking one: they read
                        // "COMBO OFF [WISH-DRAW]" as a win and got "the kill did not land". The two
                        // labels differed by four words in the middle of a long summary; the
                        // difference has to be the loudest thing on the line, not the quietest.
                        tag += " -- COMBO OFF (NOT PROVEN -- may not finish)";
                        if (!plan.combo_off_rule.empty()) { tag += " [" + plan.combo_off_rule + "]"; }
                    }
                    else { tag += " (bank)"; }
                }
                break;
            }
            case Action::Kind::ActivatePermAbility:
                // Gated look (tap_draw_requires_top_supertype): a put-in-hand, not a draw (USER
                // reveal!=draw convention) -- mirror the executor's LogAbility special case.
                tag = a.card_name + ": "
                    + ((a.def != nullptr && a.ability_mode == Action::AbilityMode::TapDraw
                        && !a.def->params.tap_draw_requires_top_supertype.empty())
                           ? "look at top; put a snow card into hand"
                           : PermAbilityLabelFor(a.ability_mode, a.def));
                // The Blood token's searched discard (Vampires A2); absent in human play.
                if ((a.ability_mode == Action::AbilityMode::BloodDraw
                     || a.ability_mode == Action::AbilityMode::DiscardDamageCreature) && !a.discard_name.empty())
                { tag += " (discard " + a.discard_name.str() + ")"; }
                if (a.ability_mode == Action::AbilityMode::ThresholdLoot)
                { tag += a.draw_target ? " (opponent draws)" : " (you draw)"; }
                // Distinct Tavern sacrifices are distinct plans. Name the victim
                // (including its copy ordinal) in the external-play menu.
                if (a.ability_mode == Action::AbilityMode::TavernFlip)
                { tag += " -- sacrifice " + AuraHostLabel(s, a.sac_victim_id); }
                // Kessig Wolf Run's pump: the X and the TARGET are the whole decision (the blink lesson).
                // Immaculate Magistrate has no {X}: name its counter COUNT instead of "X=0" (display only).
                if (a.ability_mode == Action::AbilityMode::TapTargetPump && a.def != nullptr
                    && !a.def->params.tap_target_counters_per_subtype.empty())
                {
                    const int ctr = TurnSolver::TapTargetCountersProjected(s, plan, a);
                    tag += " -- " + std::to_string(ctr) + " counter" + (ctr == 1 ? "" : "s")
                         + " \xE2\x86\x92 " + EnchantTargetName(s, a.sac_victim_id);
                }
                else if (a.ability_mode == Action::AbilityMode::TapTargetPump)
                {
                    tag += " -- X=" + (a.chosen_x == kTapTargetPumpXAll ? std::string("all remaining mana")
                                                                        : std::to_string(a.chosen_x))
                         + " \xE2\x86\x92 " + EnchantTargetName(s, a.sac_victim_id);
                }
                // Contested Cliffs' fight: BOTH targets are the decision (unpinned in human play: chosen on the board).
                if (a.ability_mode == Action::AbilityMode::TapFight && a.sac_victim_id != 0 && a.enchant_target != 0)
                {
                    tag += " -- " + EnchantTargetName(s, a.sac_victim_id) + " fights "
                         + EnchantTargetName(s, a.enchant_target);
                }
                if (a.ability_mode == Action::AbilityMode::TargetPump
                    || a.ability_mode == Action::AbilityMode::UntapLand
                    || a.ability_mode == Action::AbilityMode::CounterDestroyArtEnch   // Steelbane: destroy target
                    || a.ability_mode == Action::AbilityMode::FadeExileCreature)      // Parallax Wave: exile target
                {
                    tag += " \xE2\x86\x92 " + EnchantTargetName(s, a.sac_victim_id);
                    if (a.ability_mode == Action::AbilityMode::TargetPump && a.chosen_x > 1)
                    { tag += " x" + std::to_string(a.chosen_x); }
                }
                // Mosswort Bridge: name the hidden card, and the free Aura's host / Indrik's destroy pin when searched.
                if (a.ability_mode == Action::AbilityMode::HideawayPlay)
                {
                    for (const Permanent& q : s.battlefield)
                    {
                        if (q.card.m_number != a.sac_source_id) { continue; }
                        if (const std::optional<Card> hc = ScepterImprintedCard(s, q))
                        { tag += " -- " + hc->m_name.str(); }
                        break;
                    }
                    if (a.enchant_target != 0) { tag += " \xE2\x86\x92 " + EnchantTargetName(s, a.enchant_target); }
                    if (a.land_rad_mode >= 0) { tag += " (choice " + std::to_string(a.land_rad_mode) + ")"; }
                    if (!a.tutor_target.str().empty()) { tag += " [" + a.tutor_target.str() + "]"; }
                }
                break;
            // Birthing Pod: the VICTIM and the FETCH are the whole decision (the blink lesson
            // above) -- without both, every Pod variant renders identically.
            case Action::Kind::ActivatePod:
                tag = a.card_name + ": sac " + EnchantTargetName(s, a.sac_victim_id)
                    + " \xE2\x86\x92 " + a.tutor_target.str();
                break;
            // Scavenging Ooze: which graveyard card is exiled distinguishes the variants.
            case Action::Kind::GraveyardExileGrow:
                tag = a.card_name + ": exile " + a.tutor_target.str();
                break;
            case Action::Kind::TapMillToughness:
            {
                int amount = 0;
                for (const Permanent& q : s.battlefield)
                { if (q.card.m_number == a.sac_source_id) { amount = PhenaxMillAmount(q, s); break; } }
                tag = a.card_name + " #" + std::to_string(a.sac_source_id) + ": tap to mill "
                    + (a.player_target == s.active_player_index ? "self " : "opponent ")
                    + std::to_string(amount);
                break;
            }
            case Action::Kind::PharikaExile:
            {
                const bool reaper = a.def && a.def->params.gy_exile_creature_zombie_cost.has_value();
                tag = a.card_name.str() + ": exile " + a.tutor_target.str() + " #"
                    + std::to_string(a.sac_victim_id) + " from "
                    + (a.player_target == s.active_player_index ? "own" : "opponent")
                    + (reaper ? " graveyard; create Zombie" : " graveyard; owner creates Snake");
                break;
            }
            case Action::Kind::BronzePut:
                tag = "Purphoros, Bronze-Blooded: put " + a.card_name.str()
                    + " (sacrifice at next end step)";
                break;
            case Action::Kind::BankManaTap:
                tag = "tap " + a.card_name.str() + " #" + std::to_string(a.sac_source_id)
                    + " to bank {" + a.chosen_float_color.str() + "} with Kruphix";
                break;
            case Action::Kind::Eternalize:
                tag = a.card_name + ": eternalize from graveyard (4/4 black Zombie token copy)";
                break;
            case Action::Kind::Unearth:
            {
                const CardDefinition* ud = CardDatabase::Instance().Lookup(a.card_name.str());
                tag = ud && ud->params.gy_self_return_battlefield_cost.has_value()
                    ? a.card_name + ": return from graveyard"
                    : a.card_name + ": unearth from graveyard (haste; exiled at end step or if it would leave)";
                break;
            }
            case Action::Kind::ActivatePump:
            {
                const int k = std::max(1, a.chosen_x);
                if (a.gy_exile_mode == 1)
                {
                    const CardDefinition* pd = CardDatabase::Instance().Lookup(a.card_name);
                    const int per = pd ? pd->params.firebreathing_power : 0;
                    tag = a.card_name + ": pump +" + std::to_string(per * k) + "/+0"
                        + " (discard " + std::to_string(k)
                        + (k == 1 ? " card)" : " cards)");
                }
                else if (a.gy_exile_mode == 4)
                {
                    // Stromkirk Condemned (Vampires A2): "Discard a card: Vampires you control get
                    // +1/+1 until end of turn." The discarded card is the decision (named when the
                    // search pinned it; asked at resolution in human play).
                    const CardDefinition* pd = CardDatabase::Instance().Lookup(a.card_name);
                    const int pp = pd ? pd->params.discard_team_pump_power : 0;
                    const int pt = pd ? pd->params.discard_team_pump_toughness : 0;
                    const std::string who = (pd && !pd->params.discard_team_pump_subtypes.empty())
                        ? pd->params.discard_team_pump_subtypes.front() + "s" : std::string("team");
                    tag = a.card_name + ": " + who + " +" + std::to_string(pp) + "/+" + std::to_string(pt)
                        + " (discard " + (a.discard_name.empty() ? std::string("a card")
                                                                 : a.discard_name.str()) + ")";
                }
                else if (a.gy_exile_mode == 7)
                {
                    // Migloz, Maze Crusher (Beasts E): "{2}, Remove two oil counters: It gets +2/+2" x K.
                    const CardDefinition* pd = CardDatabase::Instance().Lookup(a.card_name);
                    const int pp = pd ? pd->params.firebreathing_power : 0;
                    const int pt = pd ? pd->params.firebreathing_tough : 0;
                    const int po = pd ? pd->params.firebreathing_remove_oil_counters : 0;
                    tag = a.card_name + ": pump +" + std::to_string(pp * k) + "/+" + std::to_string(pt * k)
                        + " (remove " + std::to_string(po * k) + " oil counters)";
                }
                else if (a.gy_exile_mode == 8)
                {
                    // Migloz, Maze Crusher (Beasts E): "{1}, Remove an oil counter: vigilance and menace".
                    tag = a.card_name + ": gains vigilance and menace until end of turn (remove an oil counter)";
                }
                else if (a.gy_exile_mode == kHumanTeamPumpMode)
                {
                    // The human-play main-phase team pump (USER 2026-12-02, Walls): one activation, P AND T --
                    // "Assault Formation: team +0/+1 (main phase)". The mode-2 text below would print nothing
                    // for a toughness-only pump.
                    const CardDefinition* pd = CardDatabase::Instance().Lookup(a.card_name);
                    const std::string who = (pd && !pd->params.team_pump_subtypes.empty())
                        ? pd->params.team_pump_subtypes.front() + "s" : std::string("team");
                    tag = a.card_name + ": " + who + " +" + std::to_string(pd ? pd->params.team_pump_power : 0)
                        + "/+" + std::to_string(pd ? pd->params.team_pump_tough : 0) + " (main phase)";
                }
                else if (a.gy_exile_mode == 6)
                {
                    // Flinthoof Boar (Boars I1): "{R}: This creature gains haste until end of turn." The
                    // source's number names WHICH copy (two summoning-sick Flinthoofs are two options).
                    tag = a.card_name + " #" + std::to_string(a.sac_source_id) + ": gains haste until end of turn";
                }
                else if (a.gy_exile_mode == 3)
                {
                    // Resplendent Angel's self pump + lifelink. Without this branch it fell into
                    // the team-pump ELSE and the viewer described a 6-mana Resplendent Angel
                    // activation as "team +1/+0 and haste" -- the human would pick blind, which is
                    // exactly the class of gap the 2c-ter wiring pass exists to prevent.
                    const CardDefinition* pd = CardDatabase::Instance().Lookup(a.card_name);
                    const int pp = pd ? pd->params.firebreathing_power : 0;
                    const int pt = pd ? pd->params.firebreathing_tough : 0;
                    tag = a.card_name + ": pump +" + std::to_string(pp * k) + "/+"
                        + std::to_string(pt * k) + " and lifelink"
                        + (k > 1 ? " \xC3\x97" + std::to_string(k) : std::string());
                }
                else
                {
                    // Mode 2, the TEAM grant, read from the params rather than hardcoded. It used
                    // to print "team +K/+0 and haste" literally, which was wrong two ways: K is the
                    // activation COUNT, not the power (it only coincided because Sethron's
                    // team_pump_power is 1), and the keyword rider is no longer always haste --
                    // Valiant Knight's "{3}{W}{W}: Knights you control gain double strike" would
                    // have been shown as "team +1/+0 and haste", i.e. a description of a different
                    // card. Same class of gap as the mode-3 branch above.
                    const CardDefinition* pd = CardDatabase::Instance().Lookup(a.card_name);
                    const int  tp = pd ? pd->params.team_pump_power : 0;
                    const bool th = pd && pd->params.team_pump_grants_haste;
                    const bool td = pd && pd->params.team_pump_grants_double_strike;
                    const bool tl = pd && pd->params.team_pump_grants_lifelink;
                    const std::string who =
                        (pd && !pd->params.team_pump_subtypes.empty())
                            ? pd->params.team_pump_subtypes.front() + "s"
                            : std::string("team");
                    // (USER 2026-10-20 saw "Ezuri: Elfs +6/+0 x2" for two +3/+3 activations -- the power
                    // scaled by K and multiplied again, the toughness dropped.)
                    const int  tt = pd ? pd->params.team_pump_tough : 0;
                    std::string what;
                    // Mode 5 (the loop-funded pump; mode 4 is Stromkirk Condemned) reads PER ACTIVATION with the toughness: "+3/+3 x2". Modes 2 keep their
                    // historical "+K*P/+0 xK" text byte-for-byte (saved references match plans by summary --
                    // claude_s2_gi1 recorded "Ezuri, Renegade Leader: Elfs +6/+0 x2"); a correction of that
                    // older label is a reference-format change, not made here.
                    if (tp != 0)
                    {
                        what = a.gy_exile_mode == 5 ? "+" + std::to_string(tp) + "/+" + std::to_string(tt)
                                                    : "+" + std::to_string(tp * k) + "/+0";
                    }
                    auto add = [&what](const char* kw)
                    { if (!what.empty()) { what += " and "; } what += kw; };
                    if (th) { add("haste"); }
                    if (td) { add("double strike"); }
                    if (tl) { add("lifelink"); }
                    if (what.empty()) { what = "(no effect)"; }   // should be unreachable
                    tag = a.card_name + ": " + who + " " + what
                        + (k > 1 ? " \xC3\x97" + std::to_string(k) : std::string());
                    // Mode 5: the untap loop pays (USER 2026-10-20: "you should just be able to pay it as
                    // needed"). Name it, so the human knows the Alchemist loop runs first.
                    if (a.gy_exile_mode == 5)
                    {
                        const int per = pd && pd->params.team_pump_cost ? pd->params.team_pump_cost->ManaValue() : 0;
                        tag += " -- paid by the Accomplished Alchemist untap loop ("
                             + std::to_string(per * k) + " mana)";
                    }
                }
                break;
            }
            // The two greedy sinks, now human activations. Without a case here they fall to the
            // "(other)" default, which reads as a CAST of the land -- meaningless for a land, and
            // silent about what the ability actually does. Same lesson as ActivatePump above.
            case Action::Kind::AnimateLand:
                tag = a.card_name + ": animate (becomes a creature)"; break;
            case Action::Kind::TapForTokenPay:
                tag = a.card_name + ": tap for a token"; break;
            // UntapCreature (Wirewood Lodge: "{G}, {T}: Untap target Elf") was LEFT BEHIND when the
            // two sinks above were given cases -- it rendered as "Wirewood Lodge (other)", which is
            // exactly the ambiguity that comment describes: it reads as CASTING a land and says
            // nothing about untapping anything. Found by a Stage 5d claude-play sweep agent that
            // went looking for the activation in the menu and could not identify it.
            // The TARGET is deliberately not named here: it is an auto-target (the highest-yield
            // tapped Elf), disclosed on the card and with a human chooser listed as DEFERRED, so
            // naming a target the human cannot change would overstate the decision.
            // The RETOKEN variant (2026-12-06) names its target: it is a real choice (one per tap-token Elf name),
            // and the human must be able to tell it from the auto-target above.
            case Action::Kind::UntapCreature:
                tag = a.sac_victim_id != 0
                    ? a.card_name + ": untap " + EnchantTargetName(s, a.sac_victim_id) + ", which makes a token again"
                    : a.card_name + ": untap an Elf";
                break;
            // Activated untappers (Crab Umbra, Galvanic Alchemist's soulbond grant, Staff of
            // Domination, Seedcradle Witch). Unlike Wirewood Lodge the TARGET is a real, searched
            // choice (one variant per creature), so it is named -- without it every variant of a
            // Staff or a Witch would render identically. sac_victim_id = the target's m_number.
            case Action::Kind::ActivateUntap:
            {
                tag = a.card_name + ": untap " + EnchantTargetName(s, a.sac_victim_id);
                if (a.gy_exile_mode == 4) { tag += " (+3/+3)"; }
                const int uk = std::max(1, a.chosen_x);
                if (uk >= kUntapLoopToNeed) { tag += " -- LOOP until the kill is funded"; }
                else if (uk > 1) { tag += " x" + std::to_string(uk); }
                break;
            }
            // Channel is a from-HAND ability, so "(other)" was indistinguishable from casting the
            // creature -- the exact ambiguity the `channel=` verb exists to remove.
            case Action::Kind::Channel:
            {
                // Transmute (Dimir House Guard) rides the Channel kind; say what it does, and which
                // card it fetches when the variant names one.
                const CardDefinition* chd = CardDatabase::Instance().Lookup(a.card_name);
                if (chd && chd->params.transmute_cost.has_value())
                {
                    tag = a.card_name + ": transmute (discard)";
                    if (!a.tutor_target.str().empty()) { tag += " \xE2\x86\x92 " + a.tutor_target.str(); }
                }
                else if (chd && chd->params.hand_put_self_cost.has_value())
                { tag = a.card_name + ": put onto the battlefield from hand"; }   // Talon Gates of Madara
                else { tag = a.card_name + ": channel (discard)"; }
                break;
            }
            case Action::Kind::ComboRoute:
                // The mechanical route is emitted only when its trial on this board won, and the
                // human gate stamps that verify onto the plan; say so in the words the blink macro
                // used, so the viewer and the replay tool read one label for one thing.
                if (a.chosen_x > 3)
                {
                    tag = "Combo Off route";
                    if (plan.combo_off_verified) { tag += " -- COMBO OFF: wins this turn"; }
                }
                else { tag = "Loop: bank the blinks into every castable creature"; }
                break;
            default:                              tag = a.card_name + " (other)"; break;
        }
        if (a.sacrifice_land) { tag += " +sac-land"; }
        // Phyrexian variant ({G/P} -- Birthing Pod's cast and activation): without this suffix
        // the pay-mana and pay-life variants of one action render identically (the blink lesson).
        if (a.phyrexian_life > 0)
        { tag += " (pay " + std::to_string(a.phyrexian_life) + " life)"; }
        // Twobrid variant ({2/B} -- Beseech the Queen): same lesson -- the {2}-paid and {B}-paid
        // casts of one card render identically without it.
        if (a.twobrid_colored > 0)
        { tag += " (pay " + std::to_string(a.twobrid_colored) + " twobrid pip"
                 + (a.twobrid_colored > 1 ? "s" : "") + " with colour)"; }
        // Browbeat pre-ping variant (Action::browbeat_flip): the other opponent outcome -- ping first so the
        // opponent declines, or hold Cinder Pyromancer's response pings so it takes (BrowbeatFlipPrePings).
        if (a.browbeat_flip != 0) { tag += " (pre-ping: flip the opponent's take/decline)"; }
        // Delve variant (Action::delve_exile): a pinned exile count; the max (-1) carries no suffix.
        if (a.delve_exile >= 0) { tag += " (delve " + std::to_string(a.delve_exile) + ")"; }
        // Panglacial Wurm: copies this land search casts from the library (0 carries no suffix).
        if (a.library_casts != 0) { tag += " (casts " + std::to_string(a.library_casts) + " from library)"; }
        // Evoke variant (Reveillark): same lesson -- the evoke and hard casts share a name.
        if (a.evoke) { tag += " (evoke)"; }
        // Kicked and unkicked casts of one card read identically otherwise (Tourach, Black Drain sweep).
        // ONE kick tag per cast, whatever its kind: a repeat kicker (multikicker -- Joraga Warcaller; squad --
        // Galadhrim Brigade) names its count via RepeatKickSummaryTag, which covers hand AND graveyard casts;
        // a plain kicker prints the generic text. (Wellwisher Elves sweep: the per-case call in
        // CastFromHand plus this block printed "Joraga Warcaller (kicked x15) (kicked x15)".)
        if (a.kicked)
        {
            const std::string repeat_tag = TurnSolver::RepeatKickSummaryTag(a);
            if (!repeat_tag.empty()) { tag += repeat_tag; }
            else { tag += a.kick_count > 1 ? " (kicked x" + std::to_string(a.kick_count) + ")" : std::string(" (kicked)"); }
        }
        // EMERGE (Decimator): one variant per victim, each a different bill -- name the victim.
        if (a.emerge) { tag += " (emerge, sacrificing " + EnchantTargetName(s, a.soulfire_own_targets) + ")"; }
        // MORPH (CR 702.37): the face-down cast ({3}, a nameless 2/2) shares the hard cast's name.
        if (a.face_down == 1) { tag += " (face down)"; }
        if (a.face_down == 2) { tag += " (face down, then turned face up)"; }
        // PITCH EVOKE (Fury): WHICH card the evoke exiles -- the variants differ only in it.
        if (!a.pitch_name.empty()) { tag += " (exile " + a.pitch_name.str() + " from hand)"; }
        // REMAND rider (Action::remand_by): "cast X, then Remand it" shares X's name with the plain
        // cast of X -- the same lesson once more. Say which card answers it and what it does.
        if (!a.remand_by.empty() && !a.remand_chain_by.empty())
        {
            // REMAND-ON-REMAND: A on X, B on A -- X resolves, A returns to hand, B draws.
            tag += " + " + a.remand_chain_by.str() + " on it + " + a.remand_by.str() + " on that "
                 + a.remand_chain_by.str() + " (" + a.card_name.str() + " resolves; the first "
                 + a.remand_chain_by.str() + " back to hand; draw a card)";
        }
        else if (!a.remand_by.empty())
        {
            const CardDefinition* xd = CardDatabase::Instance().Lookup(a.card_name);
            const CardDefinition* rider = CardDatabase::Instance().Lookup(a.remand_by);
            if (rider != nullptr && rider->params.counters_target_spell_to_graveyard)
            {
                tag += " + " + a.remand_by.str() + " on it "
                    + ((xd != nullptr && xd->params.cant_be_countered)
                        ? "(can't be countered: it resolves)" : "(countered to graveyard)");
            }
            else
            {
                tag += (xd != nullptr && xd->params.cant_be_countered)
                     ? " + " + a.remand_by.str() + " on it (can't be countered: it resolves; draw a card)"
                     : " + " + a.remand_by.str() + " on it (back to hand; draw a card)";
            }
        }
        // DEVOUR count (Mycoloth, CR 702.81). Same lesson again, and it had actually GONE WRONG:
        // the solver enumerates one cast variant per k = 0..(own creatures), keyed into
        // plan_signature so they are genuinely distinct plans -- but NOTHING rendered k, so the
        // human saw 34 Mycoloth plans differing only by land choice and cast order and could not
        // tell a "devour 0" from a "devour 5". The deferral note in audit_viewer_decisions.py even
        // claimed the count "IS surfaced ... a human picks among distinct main_phase plans exactly
        // as for splice/replicate counts"; it was surfaced in the SEARCH and invisible in the GUI.
        // -1 = not a devour cast (every other card, unchanged); 0 is meaningful and must print,
        // because declining to devour is a real and frequently-correct choice.
        if (a.devour_count >= 0)
        { tag += " (devour " + std::to_string(a.devour_count) + ")"; }
        // "Target player gains N life" aimed at the OPPONENT (Action::player_target 1). Human play never
        // carries the variant (the person picks the player at resolution), but an unpruned autonomous
        // menu does, and it must not read like the self cast.
        // Pharika/Cemetery Reaper use player_target to identify which graveyard holds
        // the named creature card, not to target the opponent as a player.
        if (a.player_target == 1 && a.kind != Action::Kind::PharikaExile)
        { tag += " (target: opponent)"; }
        if (a.discard_lands)  { tag += " +discard" + std::to_string(a.discard_lands); }
        casts.push_back(tag);
        vial_tag.push_back(a.kind == Action::Kind::ActivateVial ? 1
                           : (a.kind == Action::Kind::CastFromHand
                              || a.kind == Action::Kind::CastFromGraveyard) ? 2 : 0);
    }
    // RESOLUTION ORDER of Vial puts vs casts. A put is sequenced like a CAST of its card (USER
    // 2026-10-06), so whenever the plan holds one, the summary lists the puts and the non-sacrifice
    // hand casts in the order they RESOLVE -- vector order for a searched/pinned plan, the canonical
    // CastOrderLess sort (+ the payable-order fallback) otherwise, as apply_plan_actions does -- so the
    // human never picks a line by a description of a different line (Soldiers 5d sweep, 2026-10-04).
    // Plans without a put print in action order as they always have.
    if (std::find(vial_tag.begin(), vial_tag.end(), 1) != vial_tag.end())
    {
        std::vector<int> slots;
        for (int i = 0; i < static_cast<int>(plan.actions.size()); ++i)
        {
            const Action& a = plan.actions[i];
            if (a.kind == Action::Kind::ActivateVial
                || (a.kind == Action::Kind::CastFromHand && !a.sacrifice_land))
            { slots.push_back(i); }
        }
        std::vector<int> order = slots;
        if (!plan.searched_order)
        {
            std::stable_sort(order.begin(), order.end(), [&](int x, int y)
            { return CastOrderLess(s, plan.actions[x], plan.actions[y]); });
            if (PayableOrderOn()) { ApplyPayableCastOrder(s, plan.actions, order); }
        }
        const std::vector<std::string> before = casts;
        for (size_t k = 0; k < slots.size(); ++k) { casts[slots[k]] = before[order[k]]; }
    }
    if (casts.empty()) { os << "cast: (nothing)"; }
    else
    {
        os << "cast: ";
        for (size_t i = 0; i < casts.size(); ++i) { if (i) os << ", "; os << casts[i]; }
    }
    if (plan.soulbond_decline) { os << SoulbondTwinLabel(&s); }
    return os.str();
}

// Writes the decision as a JSON object (no markers) to `os`. Used for both the live
// stdout dump (wrapped in <<<CLAUDE_DECISION>>> markers by the caller) and the per-game
// trace log written on game completion (--log-dir).
// Emit the shared "me" + "opponent" board/hand context (battlefield, hand, graveyard, life,
// library size, vial counters, floating mana). Used by the main-phase decision AND every
// sub-decision (scry/surveil/reorder/target/bounce) so the GUI always has the full board to render
// and highlight instead of blanking it. reveal_count > 0 appends the next draws (--reveal). Emits
// two top-level keys ("me": {...}, "opponent": {...}) each followed by a trailing comma+newline.
static void WriteBoardContext(std::ostream& os, const GameState& s, int reveal_count)
{
    const Player& me  = s.ActivePlayer();
    int           opp = 1 - s.active_player_index;
    // MDFC back-face names, so the viewer can request the correct Scryfall FACE image (a back face's
    // default image is its front -> the GUI appends face=back for these). Only the backs of cards IN THIS
    // GAME (any zone, either player): the DB-global list named double-faced cards the deck does not hold,
    // which read as a leak (Hydras sweep, seed 50004). The viewer accumulates the names across decisions
    // and viewer_protocol_check only intersects them with this game's boards, so nothing reads the rest.
    {
        static const std::vector<std::string> all_backs = CardDatabase::Instance().MdfcBackFaceNames();
        std::vector<std::string> mdfc_backs;
        auto visit = [&](const Card& c)
        {
            const std::string nm = c.m_name.str();
            if (std::binary_search(all_backs.begin(), all_backs.end(), nm)) { mdfc_backs.push_back(nm); }
            const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
            if (d == nullptr) { return; }
            for (const std::string* b : { &d->params.mdfc_back_name, &d->params.daybound_back_name,
                                          &d->params.transform_back_name, &d->params.tap_sac_transform_back_name })
            { if (!b->empty()) { mdfc_backs.push_back(*b); } }
        };
        if (!all_backs.empty())
        {
            for (const Player& pl : s.players)
            {
                for (const Card& c : pl.hand)      { visit(c); }
                for (const Card& c : pl.library)   { visit(c); }
                for (const Card& c : pl.graveyard) { visit(c); }
                for (const Card& c : pl.sideboard) { visit(c); }
            }
            for (const Permanent& p : s.battlefield) { visit(p.card); }
            for (const Card& c : s.exile) { visit(c); }
            std::sort(mdfc_backs.begin(), mdfc_backs.end());
            mdfc_backs.erase(std::unique(mdfc_backs.begin(), mdfc_backs.end()), mdfc_backs.end());
        }
        os << "  \"mdfc_backs\": [";
        for (size_t i = 0; i < mdfc_backs.size(); ++i) { if (i) { os << ", "; } JsonStr(os, mdfc_backs[i]); }
        os << "],\n";
    }
    // Alternate-printing art (cards.json `scryfall_image`, e.g. Rick, Steadfast Leader -> sld/143):
    // Scryfall has no card under the printed name, so the viewer must request the PRINTING. Emitted
    // only for alias cards present in this game (any zone, either player), so every deck without one
    // keeps a byte-identical decision JSON.
    {
        const auto& refs = CardDatabase::Instance().ImageRefs();
        if (!refs.empty())
        {
            std::vector<std::pair<std::string, std::string>> hit;
            for (const auto& [name, ref] : refs)
            {
                bool present = false;
                auto in = [&](const auto& z)
                { for (const Card& c : z) { if (c.m_name.str() == name) { return true; } } return false; };
                for (const Permanent& p : s.battlefield) { if (p.card.m_name.str() == name) { present = true; break; } }
                for (const Player& pl : s.players)
                { present = present || in(pl.hand) || in(pl.graveyard) || in(pl.library); }
                present = present || in(s.exile);
                if (present) { hit.emplace_back(name, ref); }
            }
            if (!hit.empty())
            {
                std::sort(hit.begin(), hit.end());
                os << "  \"image_refs\": {";
                for (size_t i = 0; i < hit.size(); ++i)
                {
                    if (i) { os << ", "; }
                    JsonStr(os, hit[i].first); os << ": "; JsonStr(os, hit[i].second);
                }
                os << "},\n";
            }
        }
    }
    // Day / night (Brutal Cathar // Moonrage Brute, CR 726): shown so the human can see why a
    // daybound permanent is its 3/3 Werewolf face. Emitted only once the designation exists, so
    // every other deck's decision JSON is byte-identical.
    if (s.day_night != 0) { os << "  \"day_night\": \"" << (s.day_night == 1 ? "day" : "night") << "\",\n"; }
    // Iterate hand Cards (not just names) so per-instance flags (m_is_staged / expiry) survive.
    std::vector<const Card*> hand;
    for (const Card& c : me.hand) { hand.push_back(&c); }
    std::sort(hand.begin(), hand.end(),
              [](const Card* a, const Card* b){ return a->m_name.str() < b->m_name.str(); });
    std::vector<std::string> gy;
    for (const Card& c : me.graveyard) { gy.push_back(c.m_name); }
    std::sort(gy.begin(), gy.end());

    os << "  \"me\": { \"life\": " << me.life;
    if (me.ring_level > 0) { os << ", \"ring_level\": " << static_cast<int>(me.ring_level); }
    // Poison (Bloated Contaminator, Beasts G): emitted only when nonzero, so every other deck's JSON is unchanged.
    if (me.poison_counters > 0) { os << ", \"poison_counters\": " << me.poison_counters; }
    os << ", \"battlefield\": ";
    JsonBattlefield(os, s, s.active_player_index);
    // Aether Vial charge counters (a Vial deploys a creature whose MV EQUALS its
    // counters) — exposed so the player needn't guess the Vial's state.
    {
        std::vector<int> vials;
        for (const Permanent& p : s.battlefield)
        {
            if (p.controller_index != s.active_player_index) { continue; }
            const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
            if (d && d->params.upkeep_adds_charge) { vials.push_back(p.charge_counters); }
        }
        os << ", \"vial_counters\": [";
        for (size_t i = 0; i < vials.size(); ++i) { if (i) os << ", "; os << vials[i]; }
        os << "]";
    }
    // Hand as {name, cost, mv} objects so the player judges affordability from the real
    // card data, not memory (the slivers false positives came from guessing costs).
    os << ", \"hand\": [";
    bool hand_first = true;
    for (size_t i = 0; i < hand.size(); ++i)
    {
        const Card* hc = hand[i];
        const CardDefinition* d = CardDatabase::Instance().Lookup(hc->m_name);
        // Apex-of-Power-exiled LANDS are unplayable ("cast SPELLS from among them"; a land is played,
        // not cast). m_impulse_no_land is set on ALL of Apex's exiled cards but only MATTERS for lands,
        // so filter ONLY a staged LAND out of the hand (staged SPELLS stay, with their is_staged badge);
        // the removed land is re-emitted under "exile" below so the player still SEES it stuck in exile.
        if (hc->m_impulse_no_land && d && d->card.IsLand()) { continue; }
        if (!hand_first) { os << ", "; }
        hand_first = false;
        os << "{ \"num\": " << hc->m_number << ", \"name\": "; JsonStr(os, hc->m_name);
        // ToDisplayString, not ToString: the player must see {R/W}{G}, not the baked {R}{G} (see
        // ManaCost). This is a human-facing field only -- no digest folds it.
        os << ", \"cost\": "; JsonStr(os, d ? d->card.m_mana_cost.ToDisplayString() : std::string());
        os << ", \"mv\": " << (d ? d->card.m_mana_cost.ManaValue() : 0);
        os << ", \"kind\": \"" << HandKind(d) << "\"";
        if (HandIsDraw(d)) { os << ", \"is_draw\": true"; }
        // `suspend_only`: a suspend card with no mana cost (Lotus Bloom) cannot be CAST, only suspended
        // (USER 2026-10-22), so the viewer turns any play of its thumb into the suspend
        // (linebuild.js queueCard) -- the same "castable only if it has a mana cost" test CheckLine's
        // legacy by-name suspend rule uses, so a recorded `cast=Lotus Bloom` line still validates.
        if (d && d->params.suspend_time_counters > 0 && d->card.m_mana_cost.ManaValue() == 0)
        { os << ", \"suspend_only\": true"; }
        // `grants_land_drops`: extra land drops this card adds once it resolves (Exploration's static drop,
        // Explore's one-shot). The viewer counts the QUEUED ones so "Exploration, then two lands" queues both
        // lands in one line (USER 2026-11-19); the second commits as its own segment. Absent when 0.
        if (d && d->params.static_extra_land_drops + d->params.grants_extra_land_drop > 0)
        { os << ", \"grants_land_drops\": " << (d->params.static_extra_land_drops + d->params.grants_extra_land_drop); }
        // is_creature lets the GUI offer an Aether Vial deploy (a creature whose MV equals a
        // Vial's charge counters can be put onto the battlefield for free).
        if (d && d->card.IsCreature()) { os << ", \"is_creature\": true"; }
        // MDFC with a LAND back on a NONLAND front (Turntimber Symbiosis // Turntimber, Serpentine
        // Wood). `kind` above is the FRONT's ("nonpermanent" for the sorcery), so the palette could
        // only ever offer the cast -- while the engine enumerates the land drop as `land=<FRONT
        // name>` and accepts it. The land side was therefore unreachable by hand: user-reported
        // 2026-08-24 with a saved rejection artifact (StompySurprise s5 gi4 t2, "cast=Turntimber
        // Symbiosis" rejected for {4}{G}{G}{G} while `land=Turntimber Symbiosis;cast=Priest of
        // Titania` was accepted). Naming the back face lets the palette offer it explicitly. A
        // land//land MDFC (Branchloft Pathway) is excluded -- its front IS a land, so the ordinary
        // land route already reaches it and the `face` sub picks the side.
        if (d && !d->card.IsLand() && !d->params.mdfc_back_name.empty()
            && !d->params.mdfc_back_produces.empty())
        { os << ", \"mdfc_land_back\": "; JsonStr(os, d->params.mdfc_back_name); }
        // Staged (exiled-but-playable) cards live in hand with m_is_staged set; surface that so
        // the GUI sets them apart (Light Up the Stage / Soulfire Eruption / Expressive Iteration).
        if (hc->m_is_staged) { os << ", \"is_staged\": true, \"staged_until\": " << hc->m_staged_expiry; }
        os << " }";
    }
    os << "]";
    // Exile display: non-playable exiled cards the player should SEE but can't play now --
    // (a) Apex-exiled LANDS (m_impulse_no_land staged lands: stuck in exile, never playable), and
    // (b) SUSPENDED cards (Lotus Bloom) with remaining time counters (arrive_turn - current turn;
    // 0 = arrives this upkeep). Playable staged SPELLS stay in the hand (purple badge) and are NOT
    // repeated here. Emitted only when the exile zone has something to show -> byte-identical for
    // every deck/state without an Apex-exiled land or a suspended card.
    {
        bool have_exile = false;
        auto open_or_sep = [&]() {
            if (!have_exile) { os << ", \"exile\": ["; have_exile = true; } else { os << ", "; }
        };
        for (const Card& c : me.hand)
        {
            const CardDefinition* dc = CardDatabase::Instance().Lookup(c.m_name);
            if (!(c.m_impulse_no_land && dc && dc->card.IsLand())) { continue; }   // Apex-exiled land only
            open_or_sep();
            os << "{ \"name\": "; JsonStr(os, c.m_name);
            os << ", \"kind\": \"land\", \"reason\": \"apex_land\", \"staged_until\": " << c.m_staged_expiry << " }";
        }
        for (const SuspendedCard& sc : me.suspended_cards)
        {
            int counters = sc.arrive_turn - s.TurnSeq();
            if (counters < 0) { counters = 0; }
            open_or_sep();
            os << "{ \"name\": "; JsonStr(os, sc.card.m_name);
            os << ", \"kind\": \"suspend\", \"reason\": \"suspend\", \"time_counters\": " << counters
               << ", \"arrive_turn\": " << sc.arrive_turn << " }";
        }
        // (c) Venser, the Sojourner's +2: cards exiled until the beginning of the next end step (GameState::
        // exiled_until_end_step), reason "venser_return". Empty for every deck without Venser -> byte-identical.
        for (const GameState::EndStepReturn& r : s.exiled_until_end_step)
        {
            if (r.controller != s.active_player_index) { continue; }
            const CardDefinition* dc = CardDatabase::Instance().LookupCached(r.card);
            open_or_sep();
            os << "{ \"name\": "; JsonStr(os, r.card.m_name);
            os << ", \"kind\": \"" << ((dc && dc->card.IsLand()) ? "land" : "spell")
               << "\", \"reason\": \"venser_return\" }";
        }
        if (have_exile) { os << "]"; }
    }
    os << ", \"graveyard\": "; JsonNameArray(os, gy);
    // The REAL graveyard order, bottom first (Recursion I21, the Stage 5d sweep: `graveyard` above is sorted by name,
    // so an order-reading deck's player -- Krovikan Horror's "a creature card directly above it" -- could not see the
    // order it is asked to arrange). Emitted only for a deck that reads the order, so every other deck's JSON is unchanged.
    if (s.deck_reads_gy_order)
    {
        std::vector<std::string> gy_order;
        for (const Card& c : me.graveyard) { gy_order.push_back(c.m_name); }
        os << ", \"graveyard_order_bottom_first\": "; JsonNameArray(os, gy_order);
    }
    // `retrace_gy`: EVERY graveyard spell castable from the yard -- retrace (pay cost + discard a land) OR
    // flashback (pay the flashback cost, then exile it); `flashback_gy` is the flashback subset. The key keeps
    // its historical name because three consumers read it (tools/play index.html, play_invariants.py,
    // viewer_client_check.js). The GUI makes these clickable in the graveyard zone; absent when none.
    {
        std::vector<std::string> rt, fb;
        for (const Card& c : me.graveyard)
        {
            const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
            if (d && (d->params.retrace || d->params.flashback_cost))
            {
                rt.push_back(c.m_name);
                if (d->params.flashback_cost) { fb.push_back(c.m_name); }
            }
        }
        if (!rt.empty()) { std::sort(rt.begin(), rt.end()); os << ", \"retrace_gy\": "; JsonNameArray(os, rt); }
        if (!fb.empty()) { std::sort(fb.begin(), fb.end()); os << ", \"flashback_gy\": "; JsonNameArray(os, fb); }
    }
    // Lurrus of the Dream-Den: graveyard PERMANENT cards castable right now under an open cast permission
    // (GyCastOptionsNow -- the same list the enumeration emits CastFromGraveyard actions from). The GUI
    // makes them clickable in the graveyard zone (the `gycast=` verb). Absent when there are none, so
    // every other deck's state JSON is byte-identical.
    {
        std::vector<std::string> gc, self_gc;
        for (const GyCastOption& o : GyCastOptionsNow(s, s.active_player_index))
        {
            gc.push_back(o.card->m_name);
            if (o.source_id == kGySelfCastSourceId) { self_gc.push_back(o.card->m_name); }
        }
        if (!gc.empty()) { std::sort(gc.begin(), gc.end()); os << ", \"gycast_gy\": "; JsonNameArray(os, gc); }
        if (!self_gc.empty())
        { std::sort(self_gc.begin(), self_gc.end()); os << ", \"self_gycast_gy\": "; JsonNameArray(os, self_gc); }
    }
    // Eternalize (Timeless Witness): graveyard cards with an eternalize cost -- the GUI makes them
    // clickable in the graveyard zone (the `eternalize=` verb). Absent when there are none, so every
    // other deck's state JSON is byte-identical.
    {
        std::vector<std::string> et;
        for (const Card& c : me.graveyard)
        {
            const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
            if (d && d->params.eternalize_cost.has_value()) { et.push_back(c.m_name); }
        }
        if (!et.empty()) { std::sort(et.begin(), et.end()); os << ", \"eternalize_gy\": "; JsonNameArray(os, et); }
    }
    // Unearth (Hellspark Elemental): graveyard cards with an unearth cost -- the GUI makes them clickable
    // in the graveyard zone (the `unearth=` verb), one entry per COPY (each copy is its own activation).
    // Absent when there are none, so every other deck's state JSON is byte-identical.
    {
        std::vector<std::string> ue, self_return;
        for (const Card& c : me.graveyard)
        {
            const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
            if (!d) { continue; }
            if (d->params.unearth_cost.has_value()) { ue.push_back(c.m_name); }
            if (d->params.gy_self_return_battlefield_cost.has_value()
                && (d->params.gy_self_return_hand_max < 0
                    || static_cast<int>(me.hand.size()) <= d->params.gy_self_return_hand_max))
            { ue.push_back(c.m_name); self_return.push_back(c.m_name); }
        }
        if (!ue.empty()) { std::sort(ue.begin(), ue.end()); os << ", \"unearth_gy\": "; JsonNameArray(os, ue); }
        if (!self_return.empty())
        { std::sort(self_return.begin(), self_return.end()); os << ", \"self_return_gy\": "; JsonNameArray(os, self_return); }
    }
    os << ", \"library_size\": " << me.library.size();
    // THE REVEALED LIBRARY TOP (Courser of Kruphix: "Play with the top card of your library
    // revealed"), emitted ONLY while a revealer / play-from-top permanent is ours (LibraryTopVisible)
    // -- so every other deck's state JSON is byte-identical. A continuous reveal is board state, not
    // an event, so it lives here rather than in the REVEAL channel. `playable_land`: the top may be
    // played as the land drop right now as far as its source goes (PlayableTopLandNumber -- a land
    // under a play-from-top permanent); whether a drop is left is land_drops_left, as for a hand land.
    // RawAt, not front(): the viewer reading a revealed card is not a decision reading the library.
    if (!me.library.empty() && LibraryTopLookable(s))
    {
        const Card& top = me.library.RawAt(0);
        const CardDefinition* td = CardDatabase::Instance().LookupCached(top);
        os << ", \"library_top\": {\"name\": "; JsonStr(os, top.m_name.str());
        os << ", \"number\": " << top.m_number
           << ", \"kind\": \"" << HandKind(td) << "\""
           << ", \"playable_land\": " << (PlayableTopLandNumber(s) != 0 ? "true" : "false")
           << ", \"playable_spell\": " << (PlayableTopSpellNumber(s) != 0 ? "true" : "false")
           << ", \"private\": " << (LibraryTopVisible(s) ? "false" : "true") << "}";
    }
    if (s.triad_rules_observable)
    {
        os << ", \"exile_cards\": [";
        bool first = true;
        for (const Card& card : s.exile)
        {
            if (card.m_origin_head == Card::OriginHead::Legacy) { continue; }
            if (!first) { os << ", "; } first = false;
            const CardDefinition* definition = CardDatabase::Instance().LookupCached(card);
            const auto* permission = ExilePermissionFor(s, s.active_player_index, card.m_number);
            os << "{\"name\": "; JsonStr(os, card.m_name);
            os << ", \"number\": " << card.m_number << ", \"kind\": "; JsonStr(os, HandKind(definition));
            os << ", \"owner_head\": " << CardOwnerHead(card, s.active_player_index)
               << ", \"playable\": " << (permission ? "true" : "false")
               << ", \"mana_cost_waived\": " << (permission && permission->mana_cost_waived ? "true" : "false") << "}";
        }
        os << "]";
    }
    // Land drops still available this turn (1 normally; more after a Scale the Heights / Explore
    // grants one). A committed segment carries at most ONE land -- Plan::land_to_play is a single
    // land by construction -- so the viewer needs this to tell "you're changing your mind about
    // which land" (replace the queued one) from "you have a second drop" (queue both and commit
    // them as consecutive segments; viewer issue #7).
    os << ", \"land_drops_left\": "
       << std::max(0, me.LandDropsAvailable() - me.lands_played_this_turn);
    // Floating (unspent) mana in the pool. Usually empty at a main-phase breakpoint (the pool is
    // cleared at turn start and a line is committed atomically), so emit only when non-empty.
    //
    // wild_c IS EMITTED AND IT IS NOT OPTIONAL. It is a SUBSET COUNT of `wild` (see ManaPool), not
    // extra supply -- how many of those wild units come from a source that can also make {C}. It is
    // the difference between "◇×6, drain six times" and "◇×6, drain ZERO times", because a {C} pip
    // is not a colour and no amount of coloured mana pays it (CR 107.4c). Omitting it made the float
    // read as strictly more permissive than it is on the one deck whose combo is gated on {C}
    // (Eldrazi Displacer's {2}{C} blink, Essence Depleter's {1}{C} drain). USER, 2026-09-04:
    // "the mana mentioned as floating in the viewer seemed a bit off". This was the off part.
    {
        const ManaPool& fm = s.floating_mana;
        if (fm.Total() > 0)
        {
            os << ", \"floating_mana\": {";
            bool first = true;
            auto emit = [&](const char* sym, int n) {
                if (n > 0) { if (!first) { os << ", "; } first = false; os << "\"" << sym << "\": " << n; }
            };
            emit("W", fm.white); emit("U", fm.blue); emit("B", fm.black); emit("R", fm.red);
            emit("G", fm.green); emit("C", fm.colorless); emit("wild", fm.wild);
            // Clamped exactly as CanPayFlat clamps it -- the many sites that decrement `wild` without
            // maintaining the subset can leave it larger than its superset, and the viewer must show
            // what the payment path will actually honour, not the raw field.
            emit("wild_c", std::min(fm.wild_c, fm.wild));
            os << "}";
            // THE MOVABLE GENERIC PIPS (MTG_PREPAY_WILD_DEFER; Cantrips Claude-play sweep 2026-12-27, flag 3). A
            // generic pip paid this turn out of a coloured unit keeps that unit RE-ASSIGNABLE: a later pip of that
            // colour takes it back and the generic moves onto another floating unit (CR 106.1b -- the same units
            // pay both costs the other way round). So a pool shown as {R} can still pay a {U} spell when an
            // earlier generic pip holds a {U}. Emitted only when such a credit is live (PrepayWildTrueLoad: the
            // float is exactly as the recording drain left it), capped at the float's size (each move needs a
            // floating unit for the generic). Not extra mana: the same units, another legal assignment.
            WildTrueRec credits;
            if (PrepayWildTrueLoad(s, 0, credits) && credits.HeldTotal() > 0)
            {
                os << ", \"floating_reassignable\": {";
                bool first_credit = true;
                static constexpr const char* kSym[5] = {"W", "U", "B", "R", "G"};
                for (int c = 0; c < 5; ++c)
                {
                    const int n = std::min(credits.held[c], fm.Total());
                    if (n <= 0) { continue; }
                    if (!first_credit) { os << ", "; }
                    first_credit = false;
                    os << "\"" << kSym[c] << "\": " << n;
                }
                os << "}";
            }
            // Generator Servant: how many of the floating {C} still carry "a creature spell it pays
            // for gains haste" (a subset of "C" above, never extra mana). Emitted only when non-zero,
            // so no existing reference / deck payload changes.
            if (HasteFloatUnits(s) > 0) { os << ", \"floating_haste_c\": " << HasteFloatUnits(s); }
        }
        // The CREATURE-ONLY reserve (Somberwald Sage's "spend this mana only to cast creature
        // spells"), shown separately so a player never reads it as general float. Emitted only when
        // non-empty (no existing deck/reference ever carries it otherwise).
        const ManaPool& cm = s.floating_creature_mana;
        if (cm.Total() > 0)
        {
            os << ", \"floating_creature_mana\": {";
            bool first = true;
            auto emit = [&](const char* sym, int n) {
                if (n > 0) { if (!first) { os << ", "; } first = false; os << "\"" << sym << "\": " << n; }
            };
            emit("W", cm.white); emit("U", cm.blue); emit("B", cm.black); emit("R", cm.red);
            emit("G", cm.green); emit("C", cm.colorless); emit("wild", cm.wild);
            os << "}";
        }
        // The BIG-SPELL-ONLY reserve (Troyan, Gutsy Explorer: "spend this mana only to cast spells
        // with mana value 5 or greater or spells with {X}"), likewise shown separately and only when
        // non-empty.
        const ManaPool& bm = s.floating_bigspell_mana;
        if (bm.Total() > 0)
        {
            os << ", \"floating_bigspell_mana\": {";
            bool first = true;
            auto emit = [&](const char* sym, int n) {
                if (n > 0) { if (!first) { os << ", "; } first = false; os << "\"" << sym << "\": " << n; }
            };
            emit("W", bm.white); emit("U", bm.blue); emit("B", bm.black); emit("R", bm.red);
            emit("G", bm.green); emit("C", bm.colorless); emit("wild", bm.wild);
            os << "}";
        }
    }
    // Energy counters. Aether Hub's COLOURED modes are energy-gated ("{T}, Pay {E}: Add one mana of
    // any colour") while its "{T}: Add {C}" is free -- so with zero energy a Hub is a colourless
    // source and nothing else (see EffectiveProduces' strip). Without this the player cannot tell
    // which of those two lands they are looking at.
    //
    // ZERO IS THE NUMBER THAT MATTERS, AND IT USED TO BE THE ONE NOT SENT. The original emit was
    // `> 0`, so a board with a spent-out Hub published nothing at all and the viewer rendered
    // nothing -- indistinguishable from a deck that has no energy in it. USER, 2026-09-11: "I
    // cannot see my energy for Aether Hub." That is exactly the case: their Hub's one counter had
    // been spent (see EnergyCModeEnabled -- a generic pip was taking the coloured mode), and the
    // one display that would have said so was suppressed precisely because it had hit zero.
    //
    // So the gate is now the BOARD, not the count: emit whenever the player holds energy OR
    // controls a permanent that gains or spends it. Every deck without an energy card still
    // publishes no key at all, so this is additive and no other deck's frame moves.
    {
        bool energy_relevant = me.energy_counters > 0;
        for (const Permanent& p : s.battlefield)
        {
            if (energy_relevant) { break; }
            if (p.controller_index != s.active_player_index) { continue; }
            const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
            if (d && (d->params.etb_energy > 0 || d->params.energy_per_colored_tap > 0))
            { energy_relevant = true; }
        }
        if (energy_relevant) { os << ", \"energy\": " << me.energy_counters; }
    }
    // LIFE GAINED THIS TURN -- the X of every "X = life gained this turn" source (Accomplished
    // Alchemist) and the read behind every lifegain-gated line (claude-play sweep seeds 80009/80011).
    // Emitted when non-zero, or while such a source is ours (0 is then the number that matters).
    {
        bool lg_relevant = me.life_gained_this_turn > 0;
        for (const Permanent& p : s.battlefield)
        {
            if (lg_relevant) { break; }
            if (p.controller_index != s.active_player_index) { continue; }
            const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
            if (d && d->params.mana_per_life_gained) { lg_relevant = true; }
        }
        if (lg_relevant) { os << ", \"life_gained_this_turn\": " << me.life_gained_this_turn; }
    }
    if (reveal_count > 0)
    {
        // Optional partial clairvoyance (--reveal N): the next N draws, in draw order
        // (library top = index 0). A small "accessible part" of the library, not the
        // whole thing -- enough foresight to plan a line without full clairvoyance.
        int n = std::min(reveal_count, static_cast<int>(me.library.size()));
        std::vector<std::string> up;
        for (int k = 0; k < n; ++k) { up.push_back(me.library[k].m_name); }
        os << ", \"upcoming_draws\": ";
        JsonNameArray(os, up);
    }
    os << " },\n";
    os << "  \"opponent\": { \"life\": " << s.players[opp].life;
    if (s.players[opp].ring_level > 0) { os << ", \"ring_level\": " << static_cast<int>(s.players[opp].ring_level); }
    // The opponent's POISON (toxic + proliferate, Beasts G) and the loss threshold (10; a 2HG team 15, CR 704.6b), so
    // the viewer can show how close a poison kill is. Only when nonzero (every other deck's JSON is unchanged).
    if (s.players[opp].poison_counters > 0)
    {
        os << ", \"poison_counters\": " << s.players[opp].poison_counters
           << ", \"poison_loss_at\": " << Player::PoisonLossThreshold();
    }
    os << ", \"battlefield\": ";
    JsonBattlefield(os, s, opp);
    // The opponent's LIBRARY, when one was dealt (a deck that makes the opponent draw / mill:
    // Stroke of Genius's deck-out needs X >= this; claude-play sweep seed 80005). Absent otherwise.
    if (s.opponent_library_dealt)
    {
        os << ", \"library_size\": " << s.players[opp].library.size();
        os << ", \"hand_size\": " << s.players[opp].hand.size();
        std::vector<std::string> opp_gy;
        for (const Card& c : s.players[opp].graveyard) { opp_gy.push_back(c.m_name.str()); }
        std::sort(opp_gy.begin(), opp_gy.end());
        os << ", \"graveyard\": "; JsonNameArray(os, opp_gy);
        if (std::string(ResolveProvider(s).Name()) == "Mill")
        {
            std::vector<std::string> opp_exile;
            for (const Card& c : s.exile)
            { if (c.m_number >= opponentdeck::kNumberBase) { opp_exile.push_back(c.m_name.str()); } }
            std::sort(opp_exile.begin(), opp_exile.end());
            os << ", \"exile\": "; JsonNameArray(os, opp_exile);
            const opponentdeck::DeckSpec& deck = opponentdeck::Selected(s);
            os << ", \"starting_deck\": { \"name\": "; JsonStr(os, deck.name);
            os << ", \"slot\": " << static_cast<int>(s.opponent_slot) << ", \"cards\": [";
            for (size_t i = 0; i < deck.cards.size(); ++i)
            {
                if (i) { os << ", "; }
                os << '['; JsonStr(os, deck.cards[i].first); os << ", " << deck.cards[i].second << ']';
            }
            os << "] }";
        }
        if (s.opponent_decked) { os << ", \"decked\": true"; }
    }
    // Alternate win by effect (Maze's End). Emitted only when set -> every other game's JSON is unchanged.
    if (s.won_by_effect) { os << ", \"alt_win\": true"; }
    os << " },\n";
}

// ---- DecisionJson: the shared emitter for every claude-play decision frame ------------------
//
// There are ~20 decision types and every one of them opened with the same 4-7 lines
// (`{`, decision_index, type, source, turn, board context, heuristic_default) hand-written from
// scratch. Adding a new type meant copy-pasting that prologue and hoping.
//
// The frames are a WIRE PROTOCOL -- tools/play/ parses them and test/viewer_protocol_check.py
// replays 138 saved references against them, anchored on (kind, index, source). So this helper is
// deliberately NOT a JSON library (the project links nlohmann::json, but hand-emitting is what
// keeps the bytes exactly stable): it is a thin ordered writer whose pieces emit the same bytes
// the hand-written code did. Each emitter still chooses its own key ORDER by the order it calls
// these -- several types legitimately interleave their own keys into the prologue -- so this
// removes the repetition without freezing a schema onto types that differ.
//
// Contract: every piece writes a trailing ",\n". `Note()` closes the object (no trailing comma).
// Verify any change with test/lib/capture_decisions.py before/after -- a byte diff over ~11.5k
// captured frames covering all 23 types is the check that matters here, not the regression suite.
class DecisionJson
{
public:
    // Opens the object and writes decision_index. `type` is the wire type name.
    // Deferring the type lets main_phase slot `main_ordinal` between the two, as it always has.
    DecisionJson(std::ostream& os, int decision_index) : m_os(os)
    {
        m_os << "{\n";
        m_os << "  \"decision_index\": " << decision_index << ",\n";
    }

    DecisionJson& Type(const char* type)
    {
        m_os << "  \"type\": \"" << type << "\",\n";
        return *this;
    }

    DecisionJson& Source(const std::string& source)
    {
        m_os << "  \"source\": "; JsonStr(m_os, source); m_os << ",\n";
        return *this;
    }

    // Literal source (a type whose source is a fixed card name, not a runtime string).
    DecisionJson& SourceLiteral(const char* source)
    {
        m_os << "  \"source\": \"" << source << "\",\n";
        return *this;
    }

    DecisionJson& Turn(int turn)
    {
        m_os << "  \"turn\": " << turn << ",\n";
        return *this;
    }

    // The game's turn: the ROUND (extra turns do not count, USER 2026-10-26), plus -- only once an extra
    // turn has been taken, so every other game's JSON is byte-identical -- `extra_turn` (k when THIS turn
    // is the k-th extra turn taken, else 0) and `turn_seq` (turns taken; what the per-turn replay specs --
    // --force-attackers, --firebreathe, --jitte, --tap-pref, --storage-hold -- key on, since two turns
    // can share a round).
    DecisionJson& Turn(const GameState& s)
    {
        m_os << "  \"turn\": " << s.turn_number << ",\n";
        if (s.extra_turns_taken != 0)
        {
            m_os << "  \"extra_turn\": " << (s.in_extra_turn ? static_cast<int>(s.extra_turns_taken) : 0) << ",\n";
        }
        // FREE TURNS (MTG_FREE_TURNS): `free_turn` = k when THIS turn is the k-th free turn taken, else 0. Written
        // only once one was taken, so every other game's JSON is byte-identical.
        if (s.free_turns_taken != 0)
        {
            m_os << "  \"free_turn\": " << (s.in_free_turn ? static_cast<int>(s.free_turns_taken) : 0) << ",\n";
        }
        if (s.extra_turns_taken != 0 || s.free_turns_taken != 0)
        {
            m_os << "  \"turn_seq\": " << s.TurnSeq() << ",\n";
        }
        return *this;
    }

    DecisionJson& Board(const GameState& s, int reveal_count = 0)
    {
        WriteBoardContext(m_os, s, reveal_count);
        return *this;
    }

    // The pre-game board: mulligan and bottoming happen before any permanent exists, so they emit
    // a fixed empty board rather than reading one off a GameState they do not have.
    // The life shown is the game's STARTING life (gamesetup::StartingLife: MTG_START_LIFE / the job's
    // starting_life), both seats -- a literal 20 read wrong under 2HG's 30 (Boars 5d sweep, seed 97013).
    DecisionJson& PregameBoard()
    {
        const int life = gamesetup::StartingLife();
        m_os << "  \"me\": { \"life\": " << life << ", \"battlefield\": [] },\n";
        m_os << "  \"opponent\": { \"life\": " << life << ", \"battlefield\": [] },\n";
        return *this;
    }

    DecisionJson& Int(const char* key, int value)
    {
        m_os << "  \"" << key << "\": " << value << ",\n";
        return *this;
    }

    DecisionJson& Bool(const char* key, bool value)
    {
        m_os << "  \"" << key << "\": " << (value ? "true" : "false") << ",\n";
        return *this;
    }

    // JSON-escaped string value.
    DecisionJson& Str(const char* key, const std::string& value)
    {
        m_os << "  \"" << key << "\": "; JsonStr(m_os, value); m_os << ",\n";
        return *this;
    }

    // Bare (already-safe) string value, for fixed enum-like words such as away_zone.
    DecisionJson& Word(const char* key, const char* value)
    {
        m_os << "  \"" << key << "\": \"" << value << "\",\n";
        return *this;
    }

    DecisionJson& HeuristicDefault(int value) { return Int("heuristic_default", value); }

    // `emit(i)` writes item i's object; the separator and brackets are handled here.
    template <class F>
    DecisionJson& Array(const char* key, std::size_t count, F emit)
    {
        m_os << "  \"" << key << "\": [";
        for (std::size_t i = 0; i < count; ++i) { if (i) { m_os << ", "; } emit(i); }
        m_os << "],\n";
        return *this;
    }

    // Closes the object. Every frame ends with a `note` telling the client what to reply.
    void Note(const std::string& text)
    {
        m_os << "  \"note\": "; JsonStr(m_os, text); m_os << "\n";
        m_os << "}\n";
    }

    std::ostream& os() { return m_os; }

private:
    std::ostream& m_os;
};

static void WriteDecisionJson(std::ostream& os, const GameState& s,
                              const std::vector<TurnSolver::Plan>& plans,
                              bool is_pre_combat, int decision_index, int reveal_count,
                              const std::vector<std::pair<int, std::string>>& drew = {},
                              const std::vector<PlayEvent>& events = {},
                              const std::vector<std::string>& dropped_casts = {},
                              int main_ordinal = -1,
                              const std::vector<PlayReveal>& reveals = {},
                              int chosen_index = -1,
                              const std::vector<std::string>& dropped_reasons = {})
{
    const Player& me  = s.ActivePlayer();
    DecisionJson d(os, decision_index);
    // #10 cast-order key: the ordinal of THIS main-phase decision among all main-phase decisions (0-based),
    // matching AIEngine::m_ext_main_ordinal at reorder time. The viewer keys S.castOrder by it directly
    // (no fragile client-side counting). -1 => not supplied (validation/replay contexts that don't reorder).
    // Emitted BEFORE `type`, which is why DecisionJson defers the type rather than taking it up front.
    if (main_ordinal >= 0) { d.Int("main_ordinal", main_ordinal); }
    d.Type("main_phase").Turn(s)
     .Word("phase", is_pre_combat ? "pre_main" : "post_main")
     .Bool("on_the_play", s.on_the_play)
     // Enumeration is optimistic: a proposal may execute a playable subset after dropping
     // a declared cast. Absence of `drops` is NOT a legality certificate (single-cast
     // ritual proposals bypass the ordering expansion that computes would_drop).
     .Word("plan_contract", "enumerated_proposals");
    // Cards drawn since the previous main-phase decision (turn draw + any cantrip draws this
    // segment), each with the turn it was drawn on, so the viewer history can show exactly what
    // was drawn rather than guessing from a hand diff. Empty for replayed/validation contexts.
    if (!drew.empty())
    {
        os << "  \"drew\": [";
        for (size_t di = 0; di < drew.size(); ++di)
        {
            if (di) { os << ", "; }
            os << "{ \"turn\": " << drew[di].first << ", \"card\": ";
            JsonStr(os, drew[di].second);
            os << " }";
        }
        os << "],\n";
    }
    // Reveals since the previous main-phase decision (a Muxus reveal, a searched-up tutor target, a
    // scry/dig look), each { turn, source, cards:[{name, disposition}] }. The player must never have to
    // guess WHAT was revealed or WHAT WE DID with it -- including the mandatory, choice-free splits like
    // Muxus's "put all Goblins, rest to the bottom", which surface no decision to infer it from.
    if (!reveals.empty())
    {
        os << "  \"reveals\": [";
        for (size_t ri = 0; ri < reveals.size(); ++ri)
        {
            if (ri) { os << ", "; }
            const PlayReveal& r = reveals[ri];
            os << "{ \"turn\": " << r.turn << ", \"source\": "; JsonStr(os, r.source);
            os << ", \"cards\": [";
            for (size_t ci = 0; ci < r.cards.size(); ++ci)
            {
                if (ci) { os << ", "; }
                os << "{ \"name\": "; JsonStr(os, r.cards[ci]);
                os << ", \"disposition\": ";
                JsonStr(os, ci < r.disposition.size() ? r.disposition[ci] : std::string());
                os << " }";
            }
            os << "] }";
        }
        os << "],\n";
    }
    // Life-affecting events since the previous main-phase decision (combat with attacker breakdown,
    // burn, lifegain/loss incl. Tainted-Remedy flips), each { turn, kind, text }, so the viewer can
    // enumerate them in the history and the user needn't recompute life by hand.
    if (!events.empty())
    {
        os << "  \"events\": [";
        for (size_t ei = 0; ei < events.size(); ++ei)
        {
            if (ei) { os << ", "; }
            os << "{ \"turn\": " << events[ei].turn << ", \"kind\": ";
            JsonStr(os, events[ei].kind);
            if (events[ei].extra > 0) { os << ", \"turn_seq\": " << (events[ei].turn + events[ei].extra); }
            os << ", \"text\": ";
            JsonStr(os, events[ei].text);
            os << " }";
        }
        os << "],\n";
    }
    // Server-truth resolution: the DECLARED casts of the just-committed plan the executor could not pay
    // (dropped, left in hand). The viewer reads this to know AUTHORITATIVELY that a line partially
    // failed -- and rolls it back -- instead of inferring it from a board diff (detectDropped, which
    // false-positived on working lines). Empty (the common case) => the line fully resolved.
    if (!dropped_casts.empty())
    {
        os << "  \"dropped_casts\": [";
        for (size_t di = 0; di < dropped_casts.size(); ++di)
        {
            if (di) { os << ", "; }
            JsonStr(os, dropped_casts[di]);
        }
        os << "],\n";
        // ...and WHY each one dropped (Q37), index-aligned: read off the board at the failed payment ("Seething
        // Song costs {2}{R}; only 1 mana available"); "" where the drop site gives none. Emitted only beside
        // dropped_casts and only when some reason is known, so every other frame serialises byte-identically.
        bool any_reason = false;
        for (size_t di = 0; di < dropped_casts.size() && di < dropped_reasons.size(); ++di)
        { if (!dropped_reasons[di].empty()) { any_reason = true; break; } }
        if (any_reason)
        {
            os << "  \"dropped_reasons\": [";
            for (size_t di = 0; di < dropped_casts.size(); ++di)
            {
                if (di) { os << ", "; }
                JsonStr(os, di < dropped_reasons.size() ? dropped_reasons[di] : std::string());
            }
            os << "],\n";
        }
    }
    WriteBoardContext(os, s, reveal_count);
    // Life from the Loam targets physical graveyard lands. Its variant pins carry card numbers
    // (L123,456), so give the viewer the corresponding art and names for a direct 0–3 card pick.
    if (std::any_of(me.hand.begin(), me.hand.end(), [](const Card& c)
        { return c.m_name == "Life from the Loam"; }))
    {
        bool first = true;
        for (const Card& c : me.graveyard)
        {
            const CardDefinition* cd = CardDatabase::Instance().LookupCached(c);
            if (!(cd ? cd->card.IsLand() : c.IsLand())) { continue; }
            if (first) { os << "  \"loam_lands\": ["; first = false; }
            else { os << ", "; }
            os << "{ \"number\": " << c.m_number << ", \"name\": ";
            JsonStr(os, c.m_name); os << " }";
        }
        if (!first) { os << "],\n"; }
    }
    // Land's Edge availability: when the active player controls a Land's Edge (or any
    // "discard a land: deal N" outlet) and holds lands, the GUI single-click-activates it.
    // rate = damage per land discarded; lands_in_hand = how many can be fired (the UI caps
    // its picker at lethal). Absent when no outlet is in play.
    {
        int le_rate = 0;
        for (const Permanent& p : s.battlefield)
        {
            if (p.controller_index != s.active_player_index) { continue; }
            const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
            if (d && d->params.discard_land_damage > 0)
            { le_rate = std::max(le_rate, d->params.discard_land_damage); }
        }
        if (le_rate > 0)
        {
            int lih = 0;
            for (const Card& c : me.hand)
            {
                const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
                if (d ? d->card.IsLand() : c.IsLand()) { ++lih; }
            }
            os << "  \"lands_edge\": { \"rate\": " << le_rate
               << ", \"lands_in_hand\": " << lih << " },\n";
        }
    }
    // Emit at most the top-ranked slice of the plan list. A Zada/Mirrorwing fan-out segment
    // enumerated 334,139 plans = a 331 MB decision JSON, which crashed the play server
    // (spawnSync ENOBUFS at a 32 MB buffer) and would hang any browser rendering it. The
    // list is display-only: a hand-assembled line is validated ENGINE-side (--validate-line
    // / CheckLine against the FULL in-engine list), and a plan reply (--choices) indexes the
    // engine's list, so entries here keep their REAL index and a capped tail costs only
    // reject-panel suggestions beyond the cap. "plans_total" tells the GUI when truncation
    // happened.
    // MTG_PLAY_PLANS_CAP overrides (0 = unlimited): the reference protocol checker
    // (test/viewer_protocol_check.py) content-matches RECORDED plan indices against this list
    // -- a recorded pick beyond the cap would look unrepairable and read as play-drift
    // (FiveColour s8 gi7 records index 304), so the checker runs uncapped.
    static const size_t kMaxEmittedPlans = []() -> size_t {
        const char* v = std::getenv("MTG_PLAY_PLANS_CAP");
        if (v == nullptr || *v == '\0') { return 200; }
        const long n = std::atol(v);
        return n <= 0 ? std::numeric_limits<size_t>::max() : static_cast<size_t>(n);
    }();
    const size_t n_emit = std::min(plans.size(), kMaxEmittedPlans);
    // SAC-OUTLET BUNDLE FILTER (display only; seed-6 play-test). The demand-driven "loop xK"
    // variants are ALTERNATIVE answers for one (outlet, victim) pair -- lethal-by-damage vs
    // lethal-by-growth -- so a plan stacking two of them (or a loop plus the single sac) on ONE
    // outlet declares sacs that can never all run (the loop breaks on lethal) and reads as
    // nonsense in the menu ("sac 1 -> 2 damage, loop x8 -> 16 damage, loop x14" as one line).
    // The plans stay ENUMERATED -- search scoring is untouched and a recorded reference replays
    // by REAL engine index (the protocol checker runs uncapped, where this filter is off, and
    // the chosen-extra emission below still records a picked bundle) -- they are just not shown.
    std::vector<char> hide_bundle(plans.size(), 0);
    if (kMaxEmittedPlans != std::numeric_limits<size_t>::max())
    {
        for (size_t i = 0; i < plans.size(); ++i)
        {
            const std::vector<Action>& acts = plans[i].actions;
            for (size_t x = 0; x < acts.size() && !hide_bundle[i]; ++x)
            {
                if (acts[x].kind != Action::Kind::SacCreatureOutlet) { continue; }
                for (size_t y = x + 1; y < acts.size(); ++y)
                {
                    if (acts[y].kind == Action::Kind::SacCreatureOutlet
                        && acts[y].sac_source_id == acts[x].sac_source_id
                        && (acts[x].sac_count > 1 || acts[y].sac_count > 1))
                    { hide_bundle[i] = 1; break; }
                }
            }
        }
        // POD FAN DISPLAY COLLAPSE (USER 2026-09-05: victim on the board, fetch via picker).
        // The (victim, fetch) axes of an ActivatePod are now chosen at RESOLUTION -- board-click
        // sacrifice, then the tutor_etb picker, with this plan's baked values as the defaults --
        // so showing every pair is pure menu noise (Melira T4: 689 plans, 574 of them the pod
        // cross product). Collapse to the FIRST (= best-ranked) variant per (rest-of-plan, pod
        // source, pay mode). Enumeration is untouched: the search scores the full fan, and a
        // recorded reference replays its baked pick by REAL index (the checker runs uncapped,
        // where this whole block is off).
        std::unordered_set<std::string> pod_reps;
        for (size_t i = 0; i < plans.size(); ++i)
        {
            if (hide_bundle[i]) { continue; }
            bool has_collapse = false;
            std::string key = plans[i].land_to_play + "|" + plans[i].land_face + "|"
                            + std::to_string(plans[i].rad_mode)
                            + (plans[i].land_slot != 0 ? "@at" + std::to_string(plans[i].land_slot) : "")
                            + (plans[i].land_from_top ? "@top" : "") + (plans[i].land_exile_number > 0 ? "@exile" + std::to_string(plans[i].land_exile_number) : "") + "#";
            for (const Action& a : plans[i].actions)
            {
                if (a.kind == Action::Kind::ActivatePod)
                {
                    has_collapse = true;
                    key += "P" + std::to_string(a.sac_source_id)
                         + (a.phyrexian_life > 0 ? "L" : "M") + ";";
                    continue;
                }
                // Repeat-outlet LOOP (persist xK): victim AND count are resolution/engine
                // concerns now (victim via the one board-click, K bounded by break-at-lethal),
                // so the xK / victim variants of one outlet fold to the rank-best entry
                // (USER 2026-09-05: the x9/x17 distinction "doesn't make sense to the user").
                if (a.kind == Action::Kind::SacCreatureOutlet && a.sac_count > 1)
                {
                    has_collapse = true;
                    key += "S" + std::to_string(a.sac_source_id) + "loop;";
                    continue;
                }
                // Chord-class X-capped tutor cast: the TARGET is re-picked at resolution
                // (tutor_etb, baked default), so its fan folds too. X stays in the key --
                // it is a real payment difference the menu must keep distinct.
                //
                // TUTOR/WISH CAST FAN (HumanPlayDefersTutorTarget, USER 2026-09-10 "that double
                // living wish line now gives me three dialogs"): identical reasoning, one card
                // class wider. Since 543f540d every tutor CAST gets its own resolution frame off
                // the LIVE zone, so the menu's named-variant cross product is asking a question
                // that is about to be re-asked -- and asking it WORSE, because both copies of a
                // doubled wish were baked to the same singleton. Folding them leaves ONE menu
                // entry per rest-of-plan, its bake standing as the picker's default. The predicate
                // is HumanPlayActive-gated (search enumeration untouched) and this whole block is
                // capped-mode only, so the uncapped protocol checker still replays every recorded
                // named variant verbatim. Measured on the repro (EDF seed 6 gi 5, T6 pre-main):
                // 1268 plans, of which 72 double-wish + 884 single-wish variants.
                std::string tgt = FixedBurnCostPrefix(a.tutor_target.str());
                if (a.kind == Action::Kind::CastFromHand && !tgt.empty())
                {
                    const CardDefinition* cd = a.def ? a.def
                                             : CardDatabase::Instance().Lookup(a.card_name);
                    // ...except a FAIL-TO-FIND variant (kTutorDeclineTarget): it asks nothing at
                    // resolution, so folding it under a fetch entry would hide it (and folding a
                    // fetch under IT would skip the picker) -- it keeps its own menu entry.
                    if (cd && (cd->params.tutor_mv_max_is_x || HumanPlayDefersTutorTarget(*cd))
                        && tgt != kTutorDeclineTarget)
                    { has_collapse = true; tgt.clear(); }
                }
                key += a.card_name.str() + "|" + std::to_string(static_cast<int>(a.kind))
                     + "|" + std::to_string(a.chosen_x) + "|" + tgt
                     + "|" + std::to_string(a.sac_victim_id)
                     + "|" + std::to_string(a.sac_count)
                     + "|" + std::to_string(a.phyrexian_life)
                     + "|" + std::to_string(a.twobrid_colored)
                     + (a.draw_target != 0 ? "|dt" + std::to_string(a.draw_target) : std::string())
                     + (a.cast_from_top ? "|top" : "")
                     + "|owm" + std::to_string(a.free_mana_source_number)
                     + "|exile" + std::to_string(a.exile_cast_source_number)
                     + (a.cast_card_number != 0 ? "|src" + std::to_string(a.cast_card_number) : std::string())
                     + (a.evoke ? "|e" : "") + (a.free_cast ? "|f" : "")
                     + (a.browbeat_flip != 0 ? "|bb" + std::to_string(a.browbeat_flip) : std::string())
                     + (a.delve_exile >= 0 ? "|dv" + std::to_string(a.delve_exile) : std::string())
                     + (a.library_casts != 0 ? "|lc" + std::to_string(a.library_casts) : std::string())
                     + (a.emerge ? "|em" + std::to_string(a.soulfire_own_targets) : std::string())
                     + (a.remand_by.empty() ? "" : "|rm:" + a.remand_by.str())
                     + (a.remand_chain_by.empty() ? "" : "|rc:" + a.remand_chain_by.str())
                     + (a.pitch_name.empty() ? "" : "|px:" + a.pitch_name.str()) + ";";
            }
            if (has_collapse && !pod_reps.insert(key).second) { hide_bundle[i] = 1; }
        }
        // SEARCHED-BREAKPOINT VARIANTS ARE HUMAN-PLAY TWINS (Pirates 5d sweep, 2026-09-26: every
        // "land=Fiery Islet" plan appeared SIX times with identical summary, land, casts and
        // outcome). A bp_choice >= 0 variant (AppendBreakpointVariants: W ranks x BpSearchDepth
        // indices + the empty arm) differs from its base plan ONLY in which continuation the
        // ENGINE re-solves at a mid-turn draw breakpoint -- and under human play there is no such
        // re-solve: ApplyPlanDirect and the executor suppress every breakpoint continuation
        // (`!s_human_play`), and the chooser re-fires so the human re-decides with the revealed
        // cards. So in this menu every variant realises exactly its base plan. The Fiery Islet
        // case is MTG_BP_DIG_SELF_SOURCE (a plan whose own land drop is a sac-draw land is fanned
        // out, by design state-independently), but the reasoning holds for every site and deck.
        // Hidden, not removed: the enumeration (and the root search's scoring) is untouched, every
        // emitted plan keeps its REAL index, the uncapped protocol checker still sees every
        // variant, and a picked variant is still emitted by the chosen-extra path below.
        if (HumanPlayActive())
        {
            for (size_t i = 0; i < plans.size(); ++i)
            {
                if (plans[i].bp_choice >= 0) { hide_bundle[i] = 1; }
            }
        }
        // LAND-POSITION TWIN COLLAPSE (Landfall claude-play sweep flag 2, 2026-10-16). "land=X (after
        // <the last watcher>)" and "land=X (after the casts)" over one cast list are byte-identical
        // lines whenever nothing the apply does after that watcher can see the land's position (7 of
        // 16 sweep games read the pair); the positioned twin is hidden only when its apply reaches the
        // after-all plan's exact state (TurnSolver::PositionedLandTwinIndex). Hidden, not removed (the
        // REAL index stays pickable; the search folds the same pair at its post-apply dedup). Only a
        // deck with a landfall card ever enumerates a positioned plan.
        if (HumanPlayActive() && s.deck_has_landfall)
        {
            for (size_t i = 0; i < plans.size(); ++i)
            {
                if (hide_bundle[i] || plans[i].land_slot <= 0) { continue; }
                if (TurnSolver::PositionedLandTwinIndex(s, plans, i, is_pre_combat, &hide_bundle) >= 0)
                { hide_bundle[i] = 1; }
            }
        }
        // CONVOKE-ARM TWIN COLLAPSE (Vampires sweep item D). A creature-spell convoke arm (Markov Baron)
        // taps cheapest first AT THE CAST, so two arms of one cast can realise the same bodies -- the
        // board-only arm and the same-plan-body arm once the arrival is cast first ("Pit Fighter, Baron
        // (convoke: Falkenrath Pit Fighter #21)" twice). Their summaries name the REALISED bodies
        // (ConvokeLabelsFor), so two such plans with one summary are one line: hide the later twin.
        // Hidden, not removed (the REAL index stays pickable). Only plans holding a creature convoke
        // arm are keyed, so every other deck's menu is unchanged.
        // ...and the IDENTICAL-ESTATES twin (item G): "Voldaren Estate: create a Blood token" off Estate
        // #58 and off an identical untapped #59 is one line (the search folds the pair -- the
        // ActivationEquivTag fold; human play is never folded at enumeration, so the menu hides it).
        if (HumanPlayActive())
        {
            std::unordered_set<std::string> cv_seen;
            for (size_t i = 0; i < plans.size(); ++i)
            {
                if (hide_bundle[i]) { continue; }
                bool arm = false;
                for (const Action& a : plans[i].actions)
                {
                    if (a.kind == Action::Kind::CastFromHand && (a.convoke_green > 0 || a.convoke_other > 0)
                        && ConvokeTapsAtCast(a.def ? a.def : CardDatabase::Instance().Lookup(a.card_name)))
                    { arm = true; break; }
                    if (a.kind == Action::Kind::ActivatePermAbility && a.ability_mode == Action::AbilityMode::TapBlood)
                    { arm = true; break; }
                }
                if (!arm) { continue; }
                if (!cv_seen.insert(SummarizePlan(plans[i], s)).second) { hide_bundle[i] = 1; }
            }
        }
        // EXACT-TWIN FOLDS (Boars 5d sweep, 2026-11-14). Two plan shapes whose rows are the same line as a plan
        // already shown, in human play. A row is hidden only when an EARLIER VISIBLE plan equals it field for field
        // (Plan::operator==) once the one axis below is normalised -- so no line leaves the menu. Hidden, not
        // removed: enumeration, scoring, every REAL index and CheckLine's matching are untouched.
        if (HumanPlayActive())
        {
            auto twin_key = [](const TurnSolver::Plan& p) {
                return p.land_to_play + "|" + p.fetch_target + "|" + p.land_face + "|"
                     + std::to_string(static_cast<int>(p.land_slot)) + (p.land_from_top ? "T|" : "|") + (p.land_exile_number > 0 ? "E" + std::to_string(p.land_exile_number) + "|" : "")
                     + std::to_string(p.actions.size());
            };
            // (1) LAND-SEARCH PIN TWINS (item 3: every sweep agent saw "hold, then crack this main + cast X" once
            //     per fetch target, identical summary, actions and "(hold: crack later)"). A plan's
            //     land_search_pins only choose the DEFAULT of the tutor_etb picker in human play
            //     (PerformLandSearch asks g_play_tutor_chooser at every land search, the pin seeding its default),
            //     so a plan that differs from a shown one in its pins alone is the same line asking the same
            //     question -- the human picks the target at the crack.
            if (s.deck_has_land_search)
            {
                std::unordered_map<std::string, std::vector<size_t>> shown;
                for (size_t i = 0; i < plans.size(); ++i)
                {
                    if (hide_bundle[i]) { continue; }
                    std::vector<size_t>& bucket = shown[twin_key(plans[i])];
                    bool twin = false;
                    if (!plans[i].land_search_pins.empty())
                    {
                        for (size_t j : bucket)
                        {
                            TurnSolver::Plan q = plans[i];
                            q.land_search_pins = plans[j].land_search_pins;
                            q.value            = plans[j].value;
                            if (q == plans[j]) { twin = true; break; }
                        }
                    }
                    if (twin) { hide_bundle[i] = 1; } else { bucket.push_back(i); }
                }
            }
            // (2) DEAD EQUIP ONTO THE EMERGE VICTIM (item 5, seed 97010: "Decimator (emerge, sacrificing Ignoble
            //     Hierarch #31), equip Lightning Greaves -> #31"). The plan's equips run in the trailing pass, after
            //     its casts, by when the victim is in the graveyard and the equip refuses -- the row realises the
            //     same plan without that equip. The one EARLY equip (the haste unlock, FireManaUnlockEquips) fires
            //     only onto a still-locked mana source, i.e. a summoning-sick host: that line (equip a sick dork,
            //     tap it, sacrifice it) is real and stays. Hidden only when the equip-less twin is shown.
            for (size_t i = 0; i < plans.size(); ++i)
            {
                if (hide_bundle[i]) { continue; }
                const std::vector<Action>& acts = plans[i].actions;
                std::vector<int> victims;
                for (const Action& a : acts)
                {
                    if (a.kind == Action::Kind::CastFromHand && a.emerge && a.soulfire_own_targets > 0)
                    { victims.push_back(a.soulfire_own_targets); }
                }
                if (victims.empty()) { continue; }
                size_t dead = acts.size();
                for (size_t x = 0; x < acts.size() && dead == acts.size(); ++x)
                {
                    const Action& e = acts[x];
                    if (e.kind != Action::Kind::Equip
                        || std::find(victims.begin(), victims.end(), e.sac_victim_id) == victims.end()) { continue; }
                    const Permanent* host = nullptr;
                    for (const Permanent& q : s.battlefield)
                    { if (q.card.m_number == e.sac_victim_id && q.controller_index == s.active_player_index) { host = &q; break; } }
                    if (host == nullptr || host->entered_this_turn) { continue; }   // a hand / sick host: keep
                    dead = x;
                }
                if (dead == acts.size()) { continue; }
                TurnSolver::Plan q = plans[i];
                q.actions.erase(q.actions.begin() + static_cast<std::ptrdiff_t>(dead));
                const std::string k = twin_key(q);
                for (size_t j = 0; j < plans.size(); ++j)
                {
                    if (j == i || hide_bundle[j] || twin_key(plans[j]) != k) { continue; }
                    TurnSolver::Plan r = q;
                    r.value = plans[j].value;
                    if (r == plans[j]) { hide_bundle[i] = 1; break; }
                }
            }
        }
    }
    // DIVERSITY-AWARE display cap. With variant-heavy enumerations (tutor-target cross products)
    // the FIRST n_emit plans can all be variants of one cast set, hiding whole SPELLS from the
    // player (StompySurprise T3, 5d sweep: 480 Arbor+2xTutor combos capped at 200 starved Natural
    // Order out of the visible list entirely). When the cap truncates, emit one representative per
    // distinct (land, face, cast-name multiset) FIRST (in plan order), then fill the remaining
    // slots in plan order. Each emitted plan keeps its TRUE index, so replies are unchanged;
    // an uncapped list emits identically to before (byte-identical for every small menu).
    std::vector<size_t> emit_order;
    emit_order.reserve(n_emit);
    if (plans.size() > kMaxEmittedPlans)
    {
        std::vector<char> taken(plans.size(), 0);
        // THE VERIFIED COMBO OFF PLAN IS NEVER CAPPED OUT. The gate APPENDS it (so every other plan
        // keeps the index it would have had), which puts it at plans.size()-1 -- the worst possible
        // position for a cap that fills in INDEX order. On any menu past the cap it was therefore
        // never emitted, and since the viewer finds the button with
        // `(d.plans||[]).find(p => p.combo_off)` over the EMITTED slice, the "⚡ Combo Off — win now"
        // button simply did not appear on exactly the boards big enough to need it (EDF mid-go-off
        // frames run to 1,400-208,392 plans). The same miss made renderChooseDialog's combo_off
        // filter fail open, which is half of the phantom "X=1 / X=6" dialog.
        //
        // Same precedent and same reason as emit_chosen_extra below: a plan the UI must be able to
        // act on has to survive a display cap. One slot, taken before the diversity pass.
        for (size_t i = 0; i < plans.size(); ++i)
        {
            if ((!plans[i].combo_off_verified && !plans[i].combo_off_offered) || hide_bundle[i])
            { continue; }
            emit_order.push_back(i); taken[i] = 1; break;
        }
        // ...and every tap pinger's MANUAL ping (TurnSolver::AppendHumanManualPingPlans) for the same
        // reason: they are appended LAST, and the viewer finds a pinger's click affordance in the emitted
        // slice. One slot per ready pinger.
        for (size_t i = 0; i < plans.size(); ++i)
        {
            if (hide_bundle[i] || taken[i] || !TurnSolver::IsHumanManualPingPlan(plans[i])) { continue; }
            emit_order.push_back(i); taken[i] = 1;
        }
        // PAYLOAD COVERAGE FIRST -- one emitted plan per distinct (action, target, count).
        //
        // USER 2026-09-10: "sometimes the emiel or displacer can no longer choose targets". The
        // diversity pass below keys on the sorted CAST-NAME multiset, which cannot tell "Emiel:
        // blink Cloud of Faeries" from "Emiel: blink Peregrine Drake" -- one name, one key, ONE
        // slot. On a fan that is mostly cast-order permutation noise the rest of the cap then fills
        // with rank-ordered permutations of whatever sorted first, and a lower-ranked (outlet,
        // target) pair can fall out of the emitted slice entirely. The GUI builds its target
        // pickers from that slice (`(d.plans||[]).find(...)`), so the target stops being selectable
        // in the viewer even though the engine enumerated it -- the same failure mode, and the same
        // fix, as the combo_off slot reserved directly above.
        //
        // So: walk in rank order and take any plan that introduces a (kind, source, target, count)
        // payload not yet represented, marking all of that plan's payloads covered. Bounded by the
        // cap like every other pass, and it runs BEFORE the name-multiset pass so identity beats
        // set-diversity for the scarce slots. The folded display axes are folded here too (a tutor
        // target re-picked at resolution is not part of the identity -- otherwise this pass would
        // re-import the very cross product the collapse above removed), and hidden plans stay
        // hidden. Capped mode only, so the uncapped protocol checker is byte-identical.
        auto payload_key = [](const Action& a) -> std::string
        {
            std::string tgt = FixedBurnCostPrefix(a.tutor_target.str());
            if (a.kind == Action::Kind::CastFromHand && !tgt.empty())
            {
                const CardDefinition* cd = a.def ? a.def
                                         : CardDatabase::Instance().Lookup(a.card_name);
                if (cd && (cd->params.tutor_mv_max_is_x || HumanPlayDefersTutorTarget(*cd)))
                { tgt.clear(); }
            }
            // THE COUNT AXES BELONG IN THE IDENTITY. `sac_count` (how many bodies one activation
            // eats) and `devour_count` (how many a Mycoloth-class cast eats entering) are genuinely
            // different plays -- "sac 1 Saproling" and "sac 2 Saprolings" cost different boards --
            // and both were absent here, so the coverage pass treated them as the same payload and
            // guaranteed only ONE of them a slot. That was harmless while the fill pass swept up
            // every leftover in index order; it stops being harmless the moment the fill pass
            // filters (see the colour fold below), because this key is then the ONLY thing standing
            // between a distinct count and falling out of the menu.
            //
            // DELIBERATELY ABSENT: `chosen_float_color`. Which colour a sac-for-mana outlet floats
            // is not an identity -- it is a MEANS, determined by what the rest of the line consumes,
            // and since 2026-09-25 it is expressible as a `color` sub-choice dimension instead
            // (TurnSolver::CheckLine). Its absence here is what lets both passes below fold the
            // colour fan. Anything ADDED to this key is automatically respected by both passes,
            // which is the whole reason they share one function rather than each building a key.
            return std::to_string(static_cast<int>(a.kind)) + "|" + a.card_name.str()
                 + "|" + std::to_string(a.sac_source_id)
                 + "|" + std::to_string(a.sac_victim_id)
                 + "|" + std::to_string(a.sac_count)
                 + "|" + std::to_string(a.devour_count)
                 + "|" + std::to_string(a.chosen_x)
                 + "|" + std::to_string(static_cast<int>(a.ability_mode))
                 + "|" + std::to_string(a.enchant_target)
                 + (a.attach_equip_id != 0 ? "|mt" + std::to_string(a.attach_equip_id) : std::string())
                 // REMAND rider: "cast X" and "cast X, Remand it" are different payloads.
                 + (a.remand_by.empty() ? std::string() : "|rm" + a.remand_by.str())
                 + (a.remand_chain_by.empty() ? std::string() : "|rc" + a.remand_chain_by.str())
                 // "Target player gains N life" at the opponent: a different payload (set -> keyed).
                 + (a.player_target != 0 ? "|pt" + std::to_string(a.player_target) : std::string())
                 // A Lurrus graveyard cast's permission source (set -> keyed; every other key unchanged).
                 + (a.gy_cast_source_id >= 0 ? "|gc" + std::to_string(a.gy_cast_source_id) : std::string())
                 // A creature-spell convoke arm (Markov Baron; Vampires item D) is a payload too: two
                 // arms are two lines. Gated on such an arm, so every other key is unchanged.
                 + (((a.convoke_green > 0 || a.convoke_other > 0) && ConvokeTapsAtCast(a.def))
                    ? "|cv" + std::to_string(a.convoke_green) + "/" + std::to_string(a.convoke_other)
                      + "+" + std::to_string(static_cast<int>(a.convoke_plan_pip))
                      + "/" + std::to_string(static_cast<int>(a.convoke_plan_other)) : std::string())
                 + (a.draw_target != 0 ? "|dt" + std::to_string(a.draw_target) : std::string())
                 // PITCH EVOKE: Fury evoked exiling X and exiling Y are different payloads.
                 + (a.browbeat_flip != 0 ? "|bb" + std::to_string(a.browbeat_flip) : std::string())
                 + (a.pitch_name.empty() ? std::string() : "|px" + a.pitch_name.str())
                 + "|" + tgt;
        };
        // The PLAN-level identity: its land, its face, and its actions' payload keys IN VECTOR
        // ORDER. Everything payload_key distinguishes is distinguished here too, and the one thing
        // it omits -- the float colour -- is therefore folded, which is exactly the axis being
        // collapsed. Vector order rather than sorted, so cast-ORDER siblings stay DISTINCT and the
        // seed-8 representative logic below keeps its job.
        auto plan_identity = [&](const TurnSolver::Plan& p) -> std::string
        {
            // The land's POSITION is identity too (Plan::land_slot): land-first and land-after
            // over one cast list are different lines, never menu twins.
            // ...and its SOURCE (Plan::land_from_top, Courser): a top Forest and a hand Forest are
            // different lines too.
            std::string k = p.land_to_play + "|" + p.land_face
                          + (p.land_slot != 0 ? "@at" + std::to_string(p.land_slot) : "")
                          + (p.land_from_top ? "@top" : "") + (p.land_exile_number > 0 ? "@exile" + std::to_string(p.land_exile_number) : "") + "#";
            for (const Action& a : p.actions) { k += payload_key(a); k += ';'; }
            return k;
        };
        // Reserve basic plays before target and land-return variants consume the
        // display cap. Gods can enumerate hundreds of Life from the Loam subsets
        // before a legal Mystic Retrieval cast, Replenish cast, or land-only plan.
        // Prefer direct single-action plans over larger optimistic proposals.
        // DEFAULT ON; =0 restores the previous capped display for diagnosis.
        if (EnvOn("MTG_PLAY_CAP_BASIC_COVER", true))
        {
            std::map<std::string, size_t> basic_plans;
            for (size_t i = 0; i < plans.size(); ++i)
            {
                if (hide_bundle[i]) { continue; }
                if (plans[i].actions.empty() && !plans[i].land_to_play.empty())
                {
                    const std::string key = "land|" + plans[i].land_to_play + "|" + plans[i].land_face;
                    basic_plans.emplace(key, i);
                }
                for (const Action& a : plans[i].actions)
                {
                    const std::string key = std::to_string(static_cast<int>(a.kind)) + "|"
                        + a.card_name.str() + "|" + std::to_string(static_cast<int>(a.ability_mode));
                    auto [it, inserted] = basic_plans.emplace(key, i);
                    if (!inserted && plans[i].actions.size() < plans[it->second].actions.size())
                    { it->second = i; }
                }
            }
            for (const auto& basic : basic_plans)
            {
                if (emit_order.size() >= n_emit) { break; }
                const size_t i = basic.second;
                if (taken[i]) { continue; }
                emit_order.push_back(i); taken[i] = 1;
            }
        }
        // MTG_PLAY_CAP_PAYLOAD_COVER=0 disables this pass (the A/B control that shows the class is
        // real: with it off, a deep EDF go-off frame drops distinct blink (outlet, target) pairs
        // out of the emitted slice). DEFAULT ON.
        static const bool s_cap_payload_cover = EnvOn("MTG_PLAY_CAP_PAYLOAD_COVER", true);
        if (s_cap_payload_cover)
        {
            std::unordered_set<std::string> covered;
            for (size_t i : emit_order)
                for (const Action& a : plans[i].actions) { covered.insert(payload_key(a)); }
            for (size_t i = 0; i < plans.size() && emit_order.size() < n_emit; ++i)
            {
                if (hide_bundle[i] || taken[i]) { continue; }
                bool novel = false;
                for (const Action& a : plans[i].actions)
                { if (!covered.count(payload_key(a))) { novel = true; break; } }
                if (!novel) { continue; }
                for (const Action& a : plans[i].actions) { covered.insert(payload_key(a)); }
                emit_order.push_back(i); taken[i] = 1;
            }
        }
        // ONE SLOT PER (land, face, cast-name multiset) -- and the ordering that gets it is the
        // CANONICAL one.
        //
        // Under human play the unpruned gate opens the cast-ORDERING search, so a cast set arrives
        // here as k! sibling plans that differ only in the order they execute. They share this key,
        // so exactly one is emitted, and "first by index" hands the slot to whichever permutation
        // `next_permutation` produced first -- a LEXICOGRAPHIC accident with no bearing on play.
        //
        // USER-REPORTED (candidate-B Fungus seed 8 gi0 T3): the two orderings of
        // {Sol Ring, Shroofus Sproutsire} are plans 444 and 445 of 571. 444 casts the creature
        // first, pays its {2}{G} off Forest plus Peat Bog's last depletion counter and SACRIFICES
        // the land; 445 casts Sol Ring first and pays the {2} off its own {C}{C}, keeping Peat Bog.
        // "Shroofus" sorts before "Sol" by name, so 444 took the slot, 445 fell past the 200-plan
        // cap, and the menu offered only the line that throws a land away.
        //
        // The canonical order is the engine's own judgement about cast sequencing (CastOrderRank --
        // a mana rock before the spells it funds, exactly this case), and it is what AUTONOMOUS play
        // uses, since the ordering search is off there. So it is the honest representative. The
        // alternates stay ENUMERATED and stay reachable: the viewer pins the human's queued order
        // through --cast-order for any multi-cast line (see applyAccepted), so nothing a person can
        // ask for is narrowed -- only which sibling is shown by default changes.
        //
        // Implemented as replace-in-place rather than a second pass so the walk stays single and the
        // canonicality test (std::is_sorted under CastOrderLess -- no allocation) runs only for a
        // key's first plan and for keys whose representative is not canonical yet.
        // See docs/design/searched-cast-order-not-reported.md.
        std::unordered_map<std::string, std::pair<size_t, char>> reps;   // key -> (slot, canonical?)
        for (size_t i = 0; i < plans.size() && emit_order.size() < n_emit; ++i)
        {
            if (hide_bundle[i] || taken[i]) { continue; }
            std::string key = plans[i].land_to_play + "|" + plans[i].land_face
                            + (plans[i].land_slot != 0 ? "@at" + std::to_string(plans[i].land_slot) : "")
                            + (plans[i].land_from_top ? "@top" : "") + (plans[i].land_exile_number > 0 ? "@exile" + std::to_string(plans[i].land_exile_number) : "") + "#";
            std::vector<std::string> nm;
            nm.reserve(plans[i].actions.size());
            for (const Action& a : plans[i].actions) { nm.push_back(a.card_name); }
            std::sort(nm.begin(), nm.end());
            for (const std::string& n : nm) { key += n; key += ';'; }
            auto it = reps.find(key);
            if (it == reps.end())
            {
                const bool canon = TurnSolver::CastOrderIsCanonical(s, plans[i]);
                reps.emplace(std::move(key),
                             std::make_pair(emit_order.size(), static_cast<char>(canon ? 1 : 0)));
                emit_order.push_back(i); taken[i] = 1;
            }
            else if (it->second.second == 0 && TurnSolver::CastOrderIsCanonical(s, plans[i]))
            {
                taken[emit_order[it->second.first]] = 0;   // the accidental winner goes back in the pool
                emit_order[it->second.first] = i; taken[i] = 1;
                it->second.second = 1;
            }
        }
        // FILL THE REST -- but not with the SAME PLAY in different mana.
        //
        // The two passes above are both colour-blind (payload_key omits the float colour; the
        // name-multiset key cannot see it either), so each takes exactly one representative per
        // distinct play. This pass then used to sweep up EVERY remaining plan in index order, and on
        // a board with two any-colour sac outlets that is almost entirely colour permutation.
        //
        // MEASURED (candidate-B Fungus seed 12 gi 0 T4, two Utopia Mycons, cap 200): 200 plans
        // emitted, 49 distinct plays once float colour is ignored, and 151 slots -- 76% of the
        // human's menu -- holding the same plays in different mana, ONE of them appearing eighteen
        // times. Because the cap is the menu, those 151 slots are 151 real, distinct plays the human
        // never sees. Same defect as the seed-8 cast-order cap starvation, on a wider axis.
        // USER 2026-09-25: "the chooser is pretty poor. We should have a cleaner way to choose the
        // mode that is not multiplicative", and "I don't actually need the sacrifice option very
        // often" -- the sacrifice they rarely want was crowding out the plays they do.
        //
        // NOTHING BECOMES UNREACHABLE. The colour is now a sub-choice dimension
        // (TurnSolver::CheckLine, kind "color"), so the human commits the line and the existing
        // dimension walk asks which colour -- one compact question instead of eighteen menu rows.
        // That dimension is what makes this fold a display collapse rather than a narrowing, and it
        // is why the two changes have to land together.
        //
        // MTG_PLAY_CAP_COLOR_FOLD=0 restores the old unfiltered fill (the A/B control, and the only
        // way to reproduce a menu recorded before this). Capped mode only, so the uncapped protocol
        // checker is byte-identical either way.
        static const bool s_cap_color_fold = EnvOn("MTG_PLAY_CAP_COLOR_FOLD", true);
        std::unordered_set<std::string> filled;
        if (s_cap_color_fold)
        {
            // Seed with what the passes above already emitted, or their representatives' own
            // identities would read as novel and the first sibling of each would still get in.
            for (size_t e : emit_order) { filled.insert(plan_identity(plans[e])); }
        }
        for (size_t i = 0; i < plans.size() && emit_order.size() < n_emit; ++i)
        {
            if (taken[i] || hide_bundle[i]) { continue; }
            if (s_cap_color_fold && !filled.insert(plan_identity(plans[i])).second) { continue; }
            emit_order.push_back(i);
        }
        std::sort(emit_order.begin(), emit_order.end());
    }
    else
    {
        for (size_t i = 0; i < n_emit; ++i) { if (!hide_bundle[i]) { emit_order.push_back(i); } }
    }
    // When the caller already KNOWS the resolved choice (the --log-dir trace path), the chosen
    // plan is emitted even when it sits beyond the display cap: a saved reference must contain
    // the record of its own pick, or the protocol checker can never content-anchor that pick
    // again (Mirrorwing s7_gi6 picked a validated hand-assembled line at engine index 223 of
    // 412 -- the capped save kept 0..199 and the reference read as internally inconsistent).
    const bool emit_chosen_extra = chosen_index >= 0
        && static_cast<size_t>(chosen_index) < plans.size()
        && std::find(emit_order.begin(), emit_order.end(),
                     static_cast<size_t>(chosen_index)) == emit_order.end();
    // MULTIKICKER / SQUAD (Joraga Warcaller, Galadhrim Brigade): the largest kick count K any plan of
    // the FULL enumeration casts each such card with. The `plans` array below is a capped/collapsed
    // subset with gaps (seed 1 T4 listed Warcaller-alone only at K=1 and K=5), so the viewer's kick
    // dialog cannot read the real maximum off it. Human play enumerates every K = 1..kmax and the subset
    // solve drops an unaffordable K, so this max is the largest PAYABLE K, and every smaller K is payable
    // too (--validate-line accepts any of them). Display-only: nothing reads it back, play is untouched.
    {
        // (name, max K, per-kick mana value). The per-kick MV rides along in `multikick_cost_mv` so the
        // badge can price the dialog even when the emitted subset holds no kicked row of the card.
        struct MkRow { std::string name; int max; int per_kick_mv; };
        std::vector<MkRow> mk;
        for (const TurnSolver::Plan& p : plans)
        {
            for (const Action& a : p.actions)
            {
                if (a.kind != Action::Kind::CastFromHand || !a.kicked || a.kick_count <= 0) { continue; }
                const std::string nm = a.card_name.str();
                auto it = std::find_if(mk.begin(), mk.end(), [&](const MkRow& e) { return e.name == nm; });
                if (it != mk.end()) { it->max = std::max<int>(it->max, a.kick_count); continue; }
                const CardDefinition* kd = a.def ? a.def : CardDatabase::Instance().Lookup(a.card_name);
                if (kd == nullptr || !HasRepeatKicker(kd->params)) { continue; }
                mk.push_back({ nm, a.kick_count, RepeatKickerCost(kd->params)->ManaValue() });
            }
        }
        if (!mk.empty())
        {
            os << "  \"multikick_max\": {";
            for (size_t k = 0; k < mk.size(); ++k)
            { os << (k ? ", " : " "); JsonStr(os, mk[k].name); os << ": " << mk[k].max; }
            os << " },\n  \"multikick_cost_mv\": {";
            for (size_t k = 0; k < mk.size(); ++k)
            { os << (k ? ", " : " "); JsonStr(os, mk[k].name); os << ": " << mk[k].per_kick_mv; }
            os << " },\n";
        }
    }
    // BUYBACK BADGE (CR 702.27; USER 2026-12-15: "We should have the buyback option on the card like for
    // kicker and such"): card name -> the buyback's EXTRA mana value on this board (reductions applied), one
    // key per card some plan of the FULL enumeration casts bought back (or bought back as a counter rider:
    // Spell Burst), so the viewer can put the badge on the hand card whatever the capped `plans` subset
    // lists. Display-only: nothing reads it back, play is untouched; absent when no plan buys anything back.
    {
        std::vector<std::pair<std::string, int>> bb;
        for (const TurnSolver::Plan& p : plans)
        {
            for (const Action& a : p.actions)
            {
                const bool mana = a.tutor_target.str() == "buyback:mana";
                const bool counter = a.tutor_target.str() == "buyback:counter" && !a.remand_by.empty();
                if (!mana && !counter) { continue; }
                const std::string nm = mana ? a.card_name.str() : a.remand_by.str();
                if (std::any_of(bb.begin(), bb.end(), [&](const auto& e) { return e.first == nm; })) { continue; }
                const CardDefinition* bd = CardDatabase::Instance().Lookup(nm);
                if (bd == nullptr || !bd->params.buyback_cost.has_value()) { continue; }
                const int extra = BuybackSpellCost(*bd, s).ManaValue() - EffectiveSpellCost(*bd, s).ManaValue();
                bb.emplace_back(nm, std::max(0, extra));
            }
        }
        if (!bb.empty())
        {
            os << "  \"buyback_cost_mv\": {";
            for (size_t k = 0; k < bb.size(); ++k)
            { os << (k ? ", " : " "); JsonStr(os, bb[k].first); os << ": " << bb[k].second; }
            os << " },\n";
        }
    }
    os << "  \"plans\": [\n";
    auto emit_plan = [&](size_t i, bool last)
    {
        const TurnSolver::Plan& p = plans[i];
        // HUMAN-PLAY AURA-SWAP TIMING: a swap this line would apply in the combat window instead of
        // here says so, on the summary and as a key (absent otherwise -> byte-identical payloads).
        const int swap_in_combat = is_pre_combat ? TurnSolver::HumanSwapDefersToCombat(s, p) : -1;
        os << "    { \"index\": " << i << ", \"summary\": ";
        JsonStr(os, SummarizePlan(p, s, swap_in_combat));
        if (swap_in_combat >= 0) { os << ", \"swap_in_combat\": true"; }
        os << ", \"declared_order_payability\": ";
        JsonStr(os, p.would_drop.empty() ? "not_verified" : "known_drops");
        // Structured land + cast list so the GUI can match a hand-assembled line against
        // the model's plans (and show, after a reject, exactly which lines it WOULD play).
        os << ", \"land\": ";
        if (p.land_decided && !p.land_to_play.empty()) { JsonStr(os, p.land_to_play); }
        else                                            { os << "null"; }
        // The searched land-drop POSITION (Plan::land_slot): emitted only when set, so every
        // other plan serialises byte-identically. The GUI's line builder reads it to encode a land it
        // queued AFTER a cast as `landafter=` (and only when the menu offers such a line).
        // -1 keeps the original `land_after_casts` key (the GUI and saved decisions read it); a
        // mid-sequence position k is `land_slot` (the k-th landfall-watcher cast it follows).
        if (p.land_slot == TurnSolver::kLandSlotAfterCasts) { os << ", \"land_after_casts\": true"; }
        else if (p.land_slot > 0) { os << ", \"land_slot\": " << static_cast<int>(p.land_slot); }
        // A KAROO played right before its r-th cast (Plan::land_slot <= -2, MTG_KAROO_POSITION): the GUI
        // encodes a Karoo it queued before a cast as `landat=<k>` (k casts before it) when this is offered.
        else if (p.land_slot <= -2)
        { os << ", \"karoo_before\": " << TurnSolver::KarooSlotOrdinal(p.land_slot); }
        // The land's SOURCE (Plan::land_from_top, Courser of Kruphix): emitted only when set, so every
        // other plan serialises byte-identically. The GUI encodes a top land it queued as `landtop=`.
        if (p.land_from_top) { os << ", \"land_from_top\": true"; }
        if (p.land_exile_number > 0) { os << ", \"land_exile_number\": " << p.land_exile_number; }
        // Casts this plan DECLARES but cannot make in its own cast order. Emitted only when
        // non-empty, so summaries and every other plan serialise byte-identically -- which is
        // deliberate: the alternative (deleting these plans) was measured to move Dragonstorm's GT
        // and to break a saved StompySurprise reference, because a dropped cast is a legitimate line
        // and some recorded human games run through one. The menu has to SAY so, not hide it.
        if (!p.would_drop.empty())
        {
            os << ", \"drops\": [";
            for (size_t k = 0; k < p.would_drop.size(); ++k)
            { if (k) { os << ", "; } JsonStr(os, p.would_drop[k]); }
            os << "]";
        }
        // The searched rad mode, structured (the summary above carries the human-readable half).
        // Emitted only when the plan actually HAS the choice, so every existing reference and every
        // deck without such a land serialises byte-identically. 1 = enter tapped and take the
        // counters, 0 = decline; -1 (no such land) is omitted.
        if (p.rad_mode >= 0) { os << ", \"rad_mode\": " << p.rad_mode; }
        // The fetchland's searched target, structured. Plans differing ONLY in what the fetch finds
        // were otherwise identical in every emitted field, so a replay re-finding a recorded pick by
        // content took the FIRST such variant -- and an unrelated reorder of the variant list (the
        // tutor ranking, 2026-10-06) made Creature_Giving s1_gi0's Windswept Heath fetch the wrong
        // land. Emitted only when set, so every other plan serialises byte-identically.
        if (!p.fetch_target.empty()) { os << ", \"fetch_target\": "; JsonStr(os, p.fetch_target); }
        // COMBO OFF: this plan IS the recognised go-off, and (per EnumerateMainPlans' human-play
        // gate) applying it verifiably wins the game this turn. The viewer renders it as its own
        // side-panel button rather than as one of the source card's activations -- USER 2026-09-07:
        // "go off should just be a specific button that appears on the right, not part of a card
        // activation ... You either win or let the user do each required action." Structured rather
        // than sniffed from the summary text.
        //
        // KEYED ON THE VERIFY, NOT ON THE COUNT. The old ">3 == recognised" rule is the rule the
        // ENUMERATOR uses to spot a candidate; it does not mean the candidate won. A count > 3 also
        // reaches the menu as the retained BANK, and stamping the gold button on that promised the
        // user a kill the apply cannot deliver (EDF seed 10 T4 "blink x9": nine blinks, opponent
        // still on 20 -- the trial apply never ran, because `plausible` is false on a sink-less
        // board). combo_off_verified is set only on the branch where ApplyPlanDirect actually ran
        // and OpponentHasLost was actually true, so the button now means what it says. A bank still
        // reaches the menu, just as an ordinary sized activation labelled "(bank)".
        //
        // ...and the DISPLAY flag is now the wider one. `combo_off` means "the button appears"
        // (the provider's rule table said a go-off is possible here); `combo_off_verified` is the
        // strictly stronger claim that a trial apply ran and won, and is what the viewer keys its
        // "win now" wording on. `combo_off_rule` names which rule fired, so a wrong rule is
        // identifiable from a saved decision JSON without re-running anything.
        if (p.combo_off_offered || p.combo_off_verified) { os << ", \"combo_off\": true"; }
        if (p.combo_off_verified) { os << ", \"combo_off_verified\": true"; }
        if (!p.combo_off_rule.empty())
        { os << ", \"combo_off_rule\": "; JsonStr(os, p.combo_off_rule); }
        // Plain name list (used for the land+cast multiset match). Land's Edge activations
        // are NOT casts -- they are surfaced via the action's "landsedge" count below and the
        // top-level "lands_edge" object, so the GUI's cast match doesn't treat them as spells.
        os << ", \"casts\": [";
        // NOTE: SacForMana / SacCreatureOutlet stay INSIDE this list -- saved references match
        // recorded lines against the casts multiset with sacs included (moving them to
        // "activations" broke 14 goblins refs with enum-gap, 2026-08-11). play_invariants
        // instead skips token-named entries in its casts-must-be-in-hand advisory.
        auto is_activation = [](Action::Kind k)
        {
            // AnimateLand / TapForTokenPay name a LAND, which is never castable: leaving them in the
            // casts multiset made the GUI's land+cast match read "cast Mutavault", and a hand-built
            // line then carried both `cast=Mutavault` and `animate=Mutavault` and matched no plan.
            // (TapForTokenPay may also name a CREATURE on the battlefield -- Basri, Speaker of the
            // Heavens -- which is castable from hand; the activation is still not a cast.)
            return k == Action::Kind::GarthActivate || k == Action::Kind::ActivateLoyalty
                || k == Action::Kind::Equip         || k == Action::Kind::GraveyardExileAbility
                || k == Action::Kind::GraveyardReturnAbility
                || k == Action::Kind::GraveyardPlayAbility
                || k == Action::Kind::AnimateLand   || k == Action::Kind::TapForTokenPay
                || k == Action::Kind::Eternalize || k == Action::Kind::Unearth
                || k == Action::Kind::CompanionToHand
                // An activated untapper names its SOURCE permanent (a Crab Umbra, a Staff, a
                // Witch, or Galvanic's paired creature) -- never a hand cast.
                || k == Action::Kind::ActivateUntap;
        };
        {
            bool first = true;
            for (size_t a = 0; a < p.actions.size(); ++a)
            {
                if (p.actions[a].kind == Action::Kind::DiscardToLandsEdge) { continue; }
                if (p.actions[a].kind == Action::Kind::DigDraw)            { continue; }  // a dig, not a cast
                // Channel: a from-HAND ABILITY that discards the card. It is not a cast, and leaving
                // it in this list made the GUI's cast multiset ask for `cast=Twinshot Sniper` AND
                // `channel=Twinshot Sniper` for one action -- a line CheckLine rightly calls illegal.
                if (p.actions[a].kind == Action::Kind::Channel)            { continue; }
                if (is_activation(p.actions[a].kind))                      { continue; }  // ability, not a cast
                if (!first) { os << ", "; }
                first = false;
                JsonStr(os, p.actions[a].card_name);
                // REMAND rider: the plan casts the Remand too (right after X) -- the same multiset
                // CheckLine matches a declared "cast=X;cast=Remand" line against, and what keeps a
                // remand variant from sharing the (land, casts) key of X's plain cast.
                if (!p.actions[a].remand_chain_by.empty()) { os << ", "; JsonStr(os, p.actions[a].remand_chain_by); }
                if (!p.actions[a].remand_by.empty()) { os << ", "; JsonStr(os, p.actions[a].remand_by); }
            }
        }
        os << "]";
        // Battlefield activations, set apart from casts so the GUI's land+cast multiset match and
        // the play_invariants hand check stay honest (a loyalty/equip/Garth/Deathrite action names
        // a PERMANENT, not a castable card). Key emitted only when the plan has one -> the decision
        // JSON of every deck without these kinds is unchanged.
        {
            bool any = false;
            for (size_t a = 0; a < p.actions.size(); ++a)
            {
                if (!is_activation(p.actions[a].kind)) { continue; }
                os << (any ? ", " : ", \"activations\": [");
                any = true;
                JsonStr(os, p.actions[a].card_name);
            }
            if (any) { os << "]"; }
        }
        // #10 cast-order: the execution order of this plan's non-sac hand casts, so the viewer can
        // tell whether the human's queued order is a REORDER (=> emit --cast-order) or already what
        // the engine would do (=> omit, keeping references byte-identical). Emitted only when >=2
        // non-sac casts.
        //
        // THE REALISED ORDER, not the canonical sort (2026-09-25). The wire key keeps its name for
        // compatibility -- 265 saved references carry it and the viewer reads it by that name -- but
        // its VALUE is now what apply_plan_actions will really do, which for an ordering-searched
        // plan is the vector order. See TurnSolver::RealisedNonSacCastOrder for the seed-8 Peat Bog
        // report this fixes: two orderings of {Sol Ring, Shroofus Sproutsire} that differ by a
        // sacrificed land serialised with the SAME `cast_order_canonical`.
        {
            std::vector<std::string> canon = TurnSolver::RealisedNonSacCastOrder(s, p);
            if (canon.size() >= 2)
            {
                os << ", \"cast_order_canonical\": [";
                for (size_t ci = 0; ci < canon.size(); ++ci) { if (ci) os << ", "; JsonStr(os, canon[ci]); }
                os << "]";
            }
        }
        // ... plus the per-action variant params (tutor target / X / Ponder keep / Soulfire
        // own-targets) so the GUI can show WHICH variant when several plans share the same casts.
        os << ", \"actions\": [";
        const std::vector<std::string> cv_labels = ConvokeLabelsFor(s, p);   // item D (empty: no arm)
        const std::vector<std::size_t> disp_order = DisplayActionOrder(s, p);   // item J (identity elsewhere)
        for (size_t di = 0; di < disp_order.size(); ++di)
        {
            if (di) { os << ", "; }
            const size_t a = disp_order[di];
            const Action& ac = p.actions[a];
            os << "{ \"card\": "; JsonStr(os, ac.card_name);
            if (ac.cast_from_top) { os << ", \"cast_from_top\": true, \"verb\": \"casttop\""; }
            if (ac.exile_cast_source_number > 0) { os << ", \"verb\": \"castexile\""; }
            os << ", \"free_mana_source_number\": " << ac.free_mana_source_number
               << ", \"exile_cast_source_number\": " << ac.exile_cast_source_number;
            if (ac.cast_card_number != 0) { os << ", \"cast_card_number\": " << ac.cast_card_number; }
            // PER-COPY IDENTITY of a board activation's source (Action::sac_source_id is the
            // permanent's stable card.m_number). Without it, two plans that activate DIFFERENT
            // COPIES of the same card serialise byte-identically -- same summary, same casts, same
            // actions -- so a saved reference cannot say which one the human picked, and a replay
            // whose enumeration widened (the checker runs MTG_UNPRUNED) resolves the recorded index
            // to the other copy. That silently re-routes the turn's payment and kills the line
            // several frames later. Diagnosed 2026-09-08 on references/Snow/claude_s4_gi3.json,
            // where two untapped Scrying Sheets made plans 9 and 10 indistinguishable.
            if (ac.sac_source_id) { os << ", \"src_num\": " << ac.sac_source_id; }
            if (ac.kind == Action::Kind::DiscardToLandsEdge) { os << ", \"landsedge\": " << ac.discard_lands; }
            if (ac.kind == Action::Kind::DigDraw) { os << ", \"dig\": true, \"dig_sacrifice\": " << (ac.dig_sacrifice ? "true" : "false"); }
            // A CREATURE-SPELL CONVOKE arm (Markov Baron; Vampires sweep item D): the counts (pip-coloured
            // / other bodies; how many of them this plan casts first) and the projected bodies, so two
            // arms of one cast never serialise identically. Absent for every other action.
            if (ac.kind == Action::Kind::CastFromHand && (ac.convoke_green > 0 || ac.convoke_other > 0))
            {
                const CardDefinition* cvd = ac.def ? ac.def : CardDatabase::Instance().Lookup(ac.card_name);
                if (cvd != nullptr && ConvokeTapsAtCast(cvd))
                {
                    os << ", \"convoke\": { \"pip\": " << ac.convoke_green << ", \"other\": " << ac.convoke_other
                       << ", \"plan_bodies\": " << (static_cast<int>(ac.convoke_plan_pip) + static_cast<int>(ac.convoke_plan_other))
                       << ", \"taps\": ";
                    JsonStr(os, a < cv_labels.size() ? cv_labels[a] : std::string());
                    os << " }";
                }
            }
            // An activated ability of a permanent ALREADY ON THE BATTLEFIELD (Krenko's "{T}: create X
            // Goblins"; a Skirk Prospector / Siege-Gang sac outlet). CheckLine matches these by card_name
            // inside the ordinary cast multiset (see CheckLine's `orderNames`), so the human commits one
            // with the same `cast=<name>` verb -- but the GUI can only QUEUE cards from HAND, so without
            // this flag there was no way to express one and the ability was simply unusable by a human.
            // The flag says "this name is a board activation, not a hand cast", which is what the viewer
            // needs to make the permanent clickable. Emitted only in the human-play decision JSON.
            // SacForMana joins these: Skirk Prospector's "Sacrifice a Goblin: Add {R}" used to be an
            // IMPLICIT mana source the enumerator slipped in when a cast needed it, so it carried no
            // flag and the viewer had no way to render or queue it (viewer issue #4). It is an
            // activation of a permanent already in play, exactly like Krenko's tap.
            // ActivatePump joins these for the same reason: it is an activation of a permanent
            // already in play (Burning-Fist's discard-pump, Sethron's team pump + haste), and
            // without the flag it serialized as a bare {"card": ..., "x": K} -- byte-identical in
            // shape to CASTING an {X} spell, so the viewer would render it as a hand cast and the
            // human would have no way to click the source or see that it discards.
            // The flag is a property of the KIND, so this list is exactly "every action kind whose
            // source is a permanent already on the battlefield". Eight were missing it (2026-08-23)
            // and were therefore unusable by a human even though the engine enumerated them every
            // turn: Call of the Wild (ActivateRevealTop), every planeswalker loyalty ability
            // (ActivateLoyalty -- Bolas / Oko / Jared), Garth's tap-to-conjure, Wirewood Lodge's
            // untap (UntapCreature), and the whole KittyEquipment set (Equip, Balan's attach-all,
            // Stoneforge's put, the Jitte modes), which left the deck built around equipping
            // unplayable by hand.
            // GraveyardExileAbility was the THIRTEENTH miss (2026-08-25, user report #1): Deathrite
            // Shaman's "{B}, {T}: Exile target instant or sorcery card from a graveyard, each
            // opponent loses 2 life" is enumerated on every fueled FiveColour turn and `is_activation`
            // above already excludes it from `casts` -- but with no flag here the viewer had no board
            // thumb for it, so the one ability that turns a graveyard into a clock was unusable by hand.
            // ActivateBlink and ActivatePermAbility were the FOURTEENTH and FIFTEENTH misses
            // (2026-09-03, EldraziDisplacerFlicker user report #5, "can't activate Eldrazi Displacer
            // in the viewer"): both are repeatable, {T}-less battlefield activations enumerated every
            // turn (Eldrazi Displacer / Emiel the Blessed's blink outlets; Shivan Gorge's damage tap,
            // Conservatory's Investigate, and -- once fetched -- this deck's own win conditions,
            // Essence Depleter's drain and Dimensional Infiltrator's exile), and unlike the two kinds
            // above they were not merely missing the flag but were NEVER in this list at all, so a
            // human could not click the source to go off even though EnumeratePlans already priced
            // and offered the activation (confirmed directly: --claude-play's plan list already
            // carries `blink_target`/`blink_count` / `PermAbilityLabel`-tagged summaries for these --
            // the search and the claude-play index-based protocol were never blocked, only the
            // browser viewer's board click was). Neither needs its own LineSpec verb: both already
            // fall into the ordinary `cast=<name>` bucket in `TurnSolver::CheckLine` (the same
            // fallback ActivatePump and the sac kinds use), so -- like those two -- they stay OUT of
            // `is_activation()` above (so they remain in `casts`) and need only this flag.
            // SELF-sac mana sources (Dwarven Ruins / Svyelunite Temple / Lotus Bloom / an Eldrazi
            // Spawn) are NOT click activations: the engine already treats an undeclared line's
            // SacForMana as an IMPLICIT one-shot mana source (CheckLine's legacy path -- the human
            // declares the SPELLS, the engine sacs to pay only when the line needs it, preferring
            // the no-sac plan), so the ⟳/🩸 chip was pure clutter and read as a required step
            // (USER 2026-09-04: "Dwarven ruins doesn't need a dedicated activated ability in the
            // viewer. You can just sacrifice it when we need to."). Only a sac outlet that eats
            // OTHER creatures (Skirk Prospector's sac_creature_outlet mana ability) keeps the chip
            // -- feeding a Goblin to it is a real decision, not a payment detail. Lines that DO
            // declare sacout= (older references) still match via CheckLine's declared branch.
            // A HASTE-RIDER source (Generator Servant: "if that mana is spent on a creature spell, it
            // gains haste") keeps the chip too: its sacrifice CHANGES THE LINE -- a hasty Niv-Mizzet,
            // the Firemind taps to draw and goes off the turn it lands -- and costs a 2/1 attacker /
            // soulbond partner, so it is a decision, not a payment detail. Without the chip the human
            // could not build that line at all: the undeclared sac is an implicit source, CheckLine
            // prefers the no-sac plan, and the signature dedup folds the haste plan into it (Niv seed 2,
            // 2026-10-22: "should sac Generator Servant for haste"). Display-only: plan indices and the
            // validator are unchanged, so every reference replays as before.
            const bool self_sac_mana =
                ac.kind == Action::Kind::SacForMana
                && [&]{ const CardDefinition* sd = CardDatabase::Instance().Lookup(ac.card_name);
                        // Lake of the Dead's crack eats ANOTHER land (a Swamp): a decision, not a
                        // payment detail -- it keeps the chip like a creature outlet.
                        return !(sd && (sd->params.sac_creature_outlet || sd->params.sac_for_mana_grants_haste
                                        || !sd->params.sac_for_mana_victim_land_subtype.empty())); }();
            if (!self_sac_mana
             && (ac.kind == Action::Kind::TapForTokens
             || ac.kind == Action::Kind::TapMillToughness
             || ac.kind == Action::Kind::PharikaExile
             || ac.kind == Action::Kind::BronzePut
             || ac.kind == Action::Kind::BankManaTap
             || ac.kind == Action::Kind::SacForMana
             || ac.kind == Action::Kind::ActivatePump
             || ac.kind == Action::Kind::SacCreatureOutlet
             || ac.kind == Action::Kind::ActivateRevealTop
             || ac.kind == Action::Kind::ActivateLoyalty
             || ac.kind == Action::Kind::GarthActivate
             || ac.kind == Action::Kind::UntapCreature
             || ac.kind == Action::Kind::Equip
             || ac.kind == Action::Kind::AttachAllEquipment
             || ac.kind == Action::Kind::AttachAllFreeEquipment
             || ac.kind == Action::Kind::PutFromHandAbility
             || ac.kind == Action::Kind::AuraSwap
             || ac.kind == Action::Kind::GraveyardExileAbility
             || ac.kind == Action::Kind::GraveyardReturnAbility
             || ac.kind == Action::Kind::GraveyardPlayAbility
             || ac.kind == Action::Kind::AnimateLand
             || ac.kind == Action::Kind::TapForTokenPay
             || ac.kind == Action::Kind::JitteModeAbility
             || ac.kind == Action::Kind::ActivateBlink
             || ac.kind == Action::Kind::ActivatePermAbility
             || ac.kind == Action::Kind::ActivatePod
             || ac.kind == Action::Kind::GraveyardExileGrow
             || ac.kind == Action::Kind::ActivateUntap
             || ac.kind == Action::Kind::CompanionToHand))
            {
                os << ", \"activate\": true";
                // `cost_pips` = this activation's NON-GENERIC pips as the W/U/B/R/G/C letters the
                // `need=` token and the `taps` affordance already use (docs/design/viewer-line-macros.md).
                // The viewer sums it over the entries still QUEUED behind the segment it is about to
                // commit, and declares the total as that line's `need=` -- which is how an untap pick
                // between two macro iterations gets to serve the continuation instead of raw yield.
                //
                // PIPS ONLY, never the generic half: generic mana constrains WHICH land not at all
                // (any source pays it), so folding it in would make every activation "demand"
                // everything and the promotion would fire on noise. Absent when an activation has no
                // coloured or {C} pip at all -- Emiel's blink is a bare {3} -- which is the honest
                // statement that it does not care which land untaps.
                {
                    const ManaCost& q = ac.cost;
                    std::string pips;
                    for (int k = 0; k < q.white; ++k)     { pips += 'W'; }
                    for (int k = 0; k < q.blue; ++k)      { pips += 'U'; }
                    for (int k = 0; k < q.black; ++k)     { pips += 'B'; }
                    for (int k = 0; k < q.red; ++k)       { pips += 'R'; }
                    for (int k = 0; k < q.green; ++k)     { pips += 'G'; }
                    for (int k = 0; k < q.colorless; ++k) { pips += 'C'; }
                    if (!pips.empty()) { os << ", \"cost_pips\": "; JsonStr(os, pips); }
                    // ...and the FULL cost as a label (claude-play sweep seed 80011: Crab Umbra's
                    // untap read "U" from cost_pips -- which is pips-only by design -- instead of
                    // {2}{U}). Display only; nothing keys on it.
                    if (q.ManaValue() > 0 || !pips.empty()) { os << ", \"activation_cost\": "; JsonStr(os, q.ToDisplayString()); }
                }
                // `makes_clue` = this activation is an Investigate, i.e. it puts a Clue token onto
                // the battlefield. The viewer offers "Investigate & crack" off THIS flag rather than
                // off a card name, so any future Investigate source is covered with no viewer change
                // (docs/design/viewer-line-macros.md). Purely an affordance hint: the fused gesture
                // queues two ordinary entries and the engine sees the same two lines it always would.
                if (ac.kind == Action::Kind::ActivatePermAbility
                 && ac.ability_mode == Action::AbilityMode::TapInvestigate)
                { os << ", \"makes_clue\": true"; }
                // `makes_blood` = this activation creates a Blood token (Voldaren Estate; Vampires A2) --
                // the makes_clue affordance's twin, so a viewer gesture can key on the effect.
                if (ac.kind == Action::Kind::ActivatePermAbility
                 && ac.ability_mode == Action::AbilityMode::TapBlood)
                { os << ", \"makes_blood\": true"; }
                // `sacout` tells the GUI to encode this as the sacout= line verb rather than cast=,
                // and sac_count is how many creatures ONE activation eats (the burst). ONLY the two
                // kinds that really eat a creature get it: ActivatePump used to be swept in by a
                // `!= TapForTokens` test, so the viewer encoded a pump as `sacout=<source>` -- a verb
                // CheckLine only ever matches against SacForMana / SacCreatureOutlet actions, so the
                // line could never match a plan and every Minotaur pump read as a reject.
                if (ac.kind == Action::Kind::SacForMana
                 || ac.kind == Action::Kind::SacCreatureOutlet)
                {
                    os << ", \"sacout\": true, \"sac_count\": " << std::max(1, ac.sac_count);
                    // `sac_mana` = this outlet's sacrifices are MANA (SacForMana -- Skirk Prospector, a
                    // Utopia Mycon's Saproling sac), USER 2026-10-22: they belong to the payment, not to
                    // the order, so the viewer writes no "**" step for them (linebuild.js sequenceToken)
                    // and the engine runs the action where the line's payments need it. A non-mana
                    // outlet (Carrion Feeder, SacCreatureOutlet) carries no flag: its clicks are steps.
                    if (ac.kind == Action::Kind::SacForMana) { os << ", \"sac_mana\": true"; }
                }
                // `act_label` = what THIS activation does, in words. USER-REPORTED 2026-09-25:
                // "How can I activate the remove counters ability on Utopia Mycon or Deathspore
                // Thallid? ... The choice is not given when both are available."
                //
                // A permanent with TWO activated abilities emitted two actions that were identical
                // on the wire -- both `activate: true` with no `verb` (neither needs one: `cast=`
                // is unambiguous for both because CheckLine matches them by the SOURCE name) -- so
                // the viewer's activation-option dedup key collapsed them to one entry and the
                // picker never opened. Utopia Mycon is exactly that card: "remove three spore
                // counters: create a Saproling" and "sacrifice a Saproling: add one mana of any
                // colour", and the Thallid family all share the shape. The engine already owns the
                // wording (PermAbilityLabel), so send it and let the picker key and label on it --
                // the same lesson the `blink` note above records ("without the target in the key
                // every variant deduped to one unlabelled entry").
                if (ac.kind == Action::Kind::ActivatePermAbility)
                {
                    os << ", \"act_label\": ";
                    JsonStr(os, PermAbilityLabelFor(ac.ability_mode, ac.def));
                    if (ac.ability_mode == Action::AbilityMode::TavernFlip)
                    {
                        os << ", \"victim_num\": " << ac.sac_victim_id
                           << ", \"victim_name\": ";
                        JsonStr(os, AuraHostLabel(s, ac.sac_victim_id));
                    }
                }
                // `verb` = the LineSpec token the GUI must write for this activation. Absent means the
                // ordinary `cast=<card>` (matched inside CheckLine's orderNames multiset), which is
                // what the kinds above use. A kind needs its own verb exactly when `cast=<name>` would
                // be AMBIGUOUS with a hand cast of the same-named card: Stoneforge's put and a hard
                // cast of the Equipment it puts both read `cast=Colossus Hammer`, and equipping the
                // Bonesplitter in play reads the same as casting the copy in hand.
                // The HUMAN-PLAY main-phase team pump (ActivatePump mode 9; USER 2026-12-02, Walls): its own
                // verb, because `act=Assault Formation` is the {G} defender grant on the same permanent, and an
                // act_label so the board picker shows the two abilities apart (the Utopia Mycon lesson above).
                if (ac.kind == Action::Kind::ActivatePump && ac.gy_exile_mode == kHumanTeamPumpMode)
                {
                    const CardDefinition* pd = ac.def ? ac.def : CardDatabase::Instance().Lookup(ac.card_name);
                    std::string lab = ac.cost.ToDisplayString();
                    if (pd && pd->params.team_pump_taps_source) { lab += ", {T}"; }
                    lab += ": " + (pd && !pd->params.team_pump_subtypes.empty()
                                       ? pd->params.team_pump_subtypes.front() + " creatures you control"
                                       : std::string("creatures you control"))
                         + " get +" + std::to_string(pd ? pd->params.team_pump_power : 0)
                         + "/+" + std::to_string(pd ? pd->params.team_pump_tough : 0) + " until end of turn";
                    os << ", \"act_label\": "; JsonStr(os, lab);
                    os << ", \"verb\": \"teampump\"";
                }
                else if (ac.kind == Action::Kind::AttachAllEquipment)      { os << ", \"verb\": \"attachall\""; }
                else if (ac.kind == Action::Kind::AttachAllFreeEquipment)
                { os << ", \"verb\": \"equipallfree\", \"host\": " << ac.sac_victim_id
                     << ", \"pieces\": "
                     << FreeAttachableEquipment(s, s.active_player_index, ac.sac_victim_id).size(); }
                else if (ac.kind == Action::Kind::PutFromHandAbility) { os << ", \"verb\": \"sfput\""; }
                else if (ac.kind == Action::Kind::BronzePut)
                { os << ", \"verb\": \"sfput\", \"act_label\": \"put creature (sacrifice at next end step)\""; }
                else if (ac.kind == Action::Kind::TapMillToughness)
                {
                    os << ", \"act_label\": ";
                    JsonStr(os, std::string("tap to mill ")
                        + (ac.player_target == s.active_player_index ? "self" : "opponent"));
                    os << ", \"target\": " << ac.sac_victim_id;
                }
                else if (ac.kind == Action::Kind::PharikaExile)
                {
                    os << ", \"act_label\": ";
                    JsonStr(os, std::string("exile ") + ac.tutor_target.str()
                        + (ac.player_target == s.active_player_index ? " (own graveyard)" : " (opponent graveyard)"));
                    os << ", \"target\": " << ac.sac_victim_id;
                }
                else if (ac.kind == Action::Kind::BankManaTap)
                {
                    os << ", \"act_label\": ";
                    JsonStr(os, std::string("bank {") + ac.chosen_float_color.str() + "} with Kruphix");
                    os << ", \"target\": " << ac.sac_victim_id;
                }
                // Arcanum Wings' swap names the Aura brought IN (card_name, in HAND), so `cast=` would
                // read as hard-casting it -- its own verb, like sfput.
                else if (ac.kind == Action::Kind::AuraSwap)
                {
                    os << ", \"verb\": \"auraswap\"";
                    // ...applied in the COMBAT window by this line (human-play swap timing): the
                    // board-activation flash says so before the line is even committed.
                    if (swap_in_combat == static_cast<int>(a)) { os << ", \"in_combat\": true"; }
                }
                else if (ac.kind == Action::Kind::Equip)              { os << ", \"verb\": \"equip\""; }
                else if (ac.kind == Action::Kind::JitteModeAbility)
                { os << ", \"verb\": \"jittemode\", \"mode\": " << ac.gy_exile_mode; }
                // Deathrite's graveyard-exile ability names the SOURCE permanent, so `cast=Deathrite
                // Shaman` would be ambiguous with hard-casting one of the other copies from hand --
                // exactly the test above. `mode` distinguishes the drain (1) from the lifegain (2).
                else if (ac.kind == Action::Kind::GraveyardExileAbility)
                { os << ", \"verb\": \"gyexile\", \"mode\": " << ac.gy_exile_mode; }
                // Mutavault's animate and Sliver Hive's token ability both name the LAND, so
                // `cast=<land>` would be meaningless (a land is played, not cast) -- and a deck can
                // hold several copies, so the verb also has to be distinguishable per source.
                // Haven's rebuy names the LAND (never castable) AND carries a target, so it needs
                // both its own verb and the target token -- otherwise two rebuy variants of one Haven
                // would write the identical line and the human could not say WHICH Dragon to return.
                else if (ac.kind == Action::Kind::GraveyardReturnAbility)
                {
                    os << ", \"verb\": \"gyreturn\", \"gyreturn_target\": ";
                    JsonStr(os, ac.tutor_target);
                    // Haunted Fengraf: "@random" is not a card -- the GUI must say "a creature card
                    // at random" and never offer a pick.
                    if (ac.tutor_target.str() == kGyReturnRandom) { os << ", \"gyreturn_random\": true"; }
                }
                else if (ac.kind == Action::Kind::CompanionToHand)
                { os << ", \"verb\": \"" << (ac.chosen_x == 1 ? "companioncast" : "companion")
                     << "\", \"companion_cast\": "
                     << (ac.chosen_x == 1 ? "true" : "false"); }
                // Kaldring: names the SOURCE artifact, carries the PLAYED card -- same shape as
                // gyreturn, or two gy-play variants of one Kaldring would be indistinguishable.
                else if (ac.kind == Action::Kind::GraveyardPlayAbility)
                {
                    os << ", \"verb\": \"gyplay\", \"gyplay_target\": ";
                    JsonStr(os, ac.tutor_target);
                }
                else if (ac.kind == Action::Kind::AnimateLand)    { os << ", \"verb\": \"animate\""; }
                else if (ac.kind == Action::Kind::TapForTokenPay) { os << ", \"verb\": \"taptoken\""; }
                // Wellwisher's "{T}: gain 1 life for each Elf". The FIRST verb keyed on an
                // ability_mode rather than an Action::Kind, because the whole PermAbilityMode family
                // shares one kind -- and only this mode needs one: the deck runs two copies, so
                // `cast=Wellwisher` cannot say whether the human meant the board activation or a
                // hard cast of the copy in hand (see LineSpec::tap_lifes). Every OTHER mode of this
                // kind keeps the legacy verbless `cast=<source>` matching, so no saved reference and
                // no other deck's line changes.
                else if (ac.kind == Action::Kind::ActivatePermAbility
                         && ac.ability_mode == Action::AbilityMode::TapLifegain)
                { os << ", \"verb\": \"taplife\""; }
                // Staff of Domination's "{5}, {T}: Draw a card": the taplife= reason again, for a
                // TapDraw whose SOURCE carries a second {T} ability family (self_untap_cost /
                // tap_lifegain_cost -- the Staff, and today only the Staff). Verbless, `act=Staff of
                // Domination` would match BOTH its TapDraw and (taplife= undeclared) its TapLifegain
                // plan, so the human's pick between draw and lifegain would be decided by sort order.
                // Every other TapDraw source (Scrying Sheets, Frost Augur, Mariposa Military Base,
                // Troyan) keeps the verbless `act=`/`cast=` matching, so no saved line changes.
                else if (ac.kind == Action::Kind::ActivatePermAbility
                         && ac.ability_mode == Action::AbilityMode::TapDraw
                         && [&]{ const CardDefinition* td = ac.def ? ac.def
                                     : CardDatabase::Instance().Lookup(ac.card_name);
                                 return td && (td->params.self_untap_cost.has_value()
                                               || td->params.tap_lifegain_cost.has_value()); }())
                { os << ", \"verb\": \"tapdraw\""; }
                // Stuffy Doll's "{T}: deals 1 damage to itself": its own verb for the taplife= reason
                // (the list runs two Dolls; `cast=Stuffy Doll` cannot tell activation from hard cast).
                else if (ac.kind == Action::Kind::ActivatePermAbility
                         && ac.ability_mode == Action::AbilityMode::SelfPing)
                { os << ", \"verb\": \"selfping\""; }
                // A tap pinger's MANUAL ping (Goblin Fireslinger / Cinder Pyromancer / Vulshok Sorcerer; human
                // play only, TurnSolver::AppendHumanManualPingPlans). Always its own verb -- the mode is new,
                // so there is no legacy `cast=` matching to keep -- and `cast=Cinder Pyromancer` is a hand
                // cast. `alone`: the engine offers it as a STANDALONE one-action plan, so the viewer commits
                // it as a segment of its own (LineBuild.segmentParts) and the queue order is the play order
                // ("tap Pyromancer, cast Bolt (it untaps), tap it again" = three segments). `repeatable`
                // lets the second click queue a second tap; the engine refuses one that is not ready yet.
                else if (ac.kind == Action::Kind::ActivatePermAbility
                         && ac.ability_mode == Action::AbilityMode::TapPing)
                { os << ", \"verb\": \"tapping\", \"alone\": true"; }
                // Evolving Wilds / Terramorphic Expanse / Myriad Landscape / Khalni Heart Expedition:
                // an activated land search names its SOURCE (a land is never cast; a Khalni may also
                // sit in hand). The basics it finds are asked at resolution (`tutor_etb`).
                else if (ac.kind == Action::Kind::ActivatePermAbility
                         && (ac.ability_mode == Action::AbilityMode::SacLandSearch
                             || ac.ability_mode == Action::AbilityMode::QuestSacLandSearch))
                {
                    os << ", \"verb\": \"landsearch\"";
                    // The viewer may insert this activation before a queued cast that needs
                    // its mana. Evolving Wilds and the other tapped-basic searches cannot
                    // supply that mana now, so advertise only the untapped fetch template.
                    const CardDefinition* fd = ac.def ? ac.def
                        : CardDatabase::Instance().Lookup(ac.card_name);
                    if (fd && !fd->params.fetch_land_types.empty()
                        && fd->params.land_search_activation_cost.has_value()
                        && fd->params.land_search_activation_cost->ManaValue() == 0
                        && !fd->params.land_search_tapped
                        && fd->params.land_search_activation_sacrifice_self
                        && fd->params.land_search_count == 1)
                    { os << ", \"fetch_mana\": true"; }
                }
                // Captivating Vampire's steal and Bloodline Keeper's transform (Vampires B): the list
                // runs two copies of each card, so `cast=<name>` is ambiguous with a HAND copy -- the
                // taplife= reason. The value is the SOURCE on the battlefield; the steal's target and
                // its five bodies are asked at resolution (board-click `target` prompts).
                else if (ac.kind == Action::Kind::ActivatePermAbility
                         && ac.ability_mode == Action::AbilityMode::TapSubtypeSteal)
                { os << ", \"verb\": \"steal\""; }
                else if (ac.kind == Action::Kind::ActivatePermAbility
                         && (ac.ability_mode == Action::AbilityMode::TransformSelf
                             || ac.ability_mode == Action::AbilityMode::TapSacTransform))   // Westvale Abbey too
                { os << ", \"verb\": \"transform\""; }
                // Ancestor's Prophet's "Tap five untapped Clerics you control: You gain 10 life" (Clerics C):
                // no mana cost, so board_acts' affordability probe cannot tell it from a hard cast of a copy
                // in hand -- the steal= reason. The value is the SOURCE; the five bodies are asked at
                // resolution (board-click `target` prompts, "tapped to pay its cost (k of 5)").
                else if (ac.kind == Action::Kind::ActivatePermAbility
                         && ac.ability_mode == Action::AbilityMode::TapSubtypeLifegain)
                { os << ", \"verb\": \"tapgain\""; }
                // MORPH: turn a face-down permanent face up (a special action) -- before the plan's casts
                // ("first") or after them ("after casts", Den Protector); tutor_target (already
                // serialised) is the searched regrowth.
                else if (ac.kind == Action::Kind::ActivatePermAbility && IsTurnFaceUpMode(ac.ability_mode))
                {
                    os << ", \"verb\": \"face_up\", \"face_up_pos\": \""
                       << (ac.ability_mode == Action::AbilityMode::TurnFaceUp ? "first" : "after casts") << "\"";
                    // The card the human CLICKS and the line names (`face_up=<real name>`): a board flip's
                    // card_name is the synthesized "<real> (Face-down)" face, while the board row (CR 708.5:
                    // we see our own face-down cards) and CheckLine both use the REAL name. A hand-source
                    // TRAIL flip (Den Protector cast face down, flipped after the plan's other casts) names
                    // the hand card itself -- `face_up_from_hand` says so, since there is no board copy yet.
                    static const std::string kFdSuffix = " (Face-down)";
                    std::string real = ac.card_name.str();
                    const bool on_board = real.size() > kFdSuffix.size()
                        && real.compare(real.size() - kFdSuffix.size(), kFdSuffix.size(), kFdSuffix) == 0;
                    if (on_board) { real.resize(real.size() - kFdSuffix.size()); }
                    os << ", \"activate_source\": "; JsonStr(os, real);
                    if (!on_board) { os << ", \"face_up_from_hand\": true"; }
                }
                // Shadowborn Apostle's "{B}, Sacrifice six creatures named ~: put a Demon" (INT-2): the
                // list runs eighteen copies, so `cast=Shadowborn Apostle` is a hand cast. The line value is
                // the DEMON (tutor_target, already serialised; "(no fetch)" = fail to find) -- the pod= /
                // ooze= reason: one source with four Demons is four different activations. The six bodies
                // are asked at resolution (`sacrifice` board clicks).
                else if (ac.kind == Action::Kind::ActivatePermAbility
                         && ac.ability_mode == Action::AbilityMode::SacNamedTutorPut)
                { os << ", \"verb\": \"sacnamed\""; }
                else if (ac.kind == Action::Kind::ActivatePermAbility
                         && (ac.ability_mode == Action::AbilityMode::FigureTwo
                             || ac.ability_mode == Action::AbilityMode::FigureFour
                             || ac.ability_mode == Action::AbilityMode::FigureEight))
                {
                    const int form = ac.ability_mode == Action::AbilityMode::FigureTwo ? 2
                                   : ac.ability_mode == Action::AbilityMode::FigureFour ? 4 : 8;
                    os << ", \"verb\": \"figure\", \"mode\": " << form;
                }
                // Birthing Pod: names the SOURCE artifact (never castable), carries the fetch on
                // tutor_target (already serialised) + the victim id, so the GUI writes
                // `pod=<fetch>#<victim>` instead of an ambiguous `cast=Birthing Pod`.
                else if (ac.kind == Action::Kind::ActivatePod)
                { os << ", \"verb\": \"pod\", \"pod_victim\": " << ac.sac_victim_id; }
                // Scavenging Ooze: names the SOURCE; the exiled card rides tutor_target.
                else if (ac.kind == Action::Kind::GraveyardExileGrow)
                { os << ", \"verb\": \"ooze\""; }
                // Blink names the OUTLET and carries a TARGET, so like Haven's rebuy it needs both a
                // verb and the target token: every target variant of one outlet otherwise writes the
                // identical `cast=Emiel the Blessed`, the viewer's picker dedupes them to a single
                // unlabelled entry, and CheckLine matches whichever sorted first. The human could
                // activate Emiel but not say WHAT to blink -- and blinking a Peregrine Drake (refill
                // five lands) versus anything else is the entire decision. USER-reported 2026-09-04:
                // "I should be able to choose just to pay 3 with it and what to target, but no
                // options are given." `blink_target` / `blink_target_name` are emitted below.
                else if (ac.kind == Action::Kind::ActivateBlink)  { os << ", \"verb\": \"blink\""; }
                // Activated untappers (Crab Umbra / Galvanic Alchemist's grant / Staff of Domination /
                // Seedcradle Witch): the blink shape -- names the SOURCE (card_name; for Galvanic's
                // grant the paired creature itself), carries a TARGET. `cast=Staff of Domination` /
                // `cast=Seedcradle Witch` would collide with a hand copy, and every target variant
                // would write the same token. `untap_target` / `untap_src` are emitted below.
                else if (ac.kind == Action::Kind::ActivateUntap)  { os << ", \"verb\": \"untapact\""; }
                // `activate_source` = the permanent the human CLICKS, when that is not `card`.
                // PutFromHandAbility's card_name is the Equipment being PUT (it is in hand), so
                // without this the viewer would look for a board thumb that isn't there.
                if (ac.kind == Action::Kind::PutFromHandAbility || ac.kind == Action::Kind::BronzePut
                    || ac.kind == Action::Kind::AuraSwap)
                {
                    // The swap's source is the Wings PERMANENT (clicked on the board); its card_name
                    // is the hand Aura brought in.
                    os << ", \"activate_source\": ";
                    JsonStr(os, EnchantTargetName(s, ac.sac_source_id));
                }
                // Equip: the host this variant attaches to, so the plan list reads "Bonesplitter ->
                // Kor Duelist" rather than a bare card name -- and, since 2026-09-01, `equip_src`,
                // the m_number of the EQUIPMENT itself. The viewer stamps both onto its `equip=`
                // token, which is what lets a drag name one of two same-named Kor Duelists (or move
                // one of two Bonesplitters) instead of leaving it to a by-NAME sub-decision that
                // cannot tell them apart.
                if (ac.kind == Action::Kind::Equip && ac.sac_victim_id != 0)
                {
                    os << ", \"equip_host\": " << ac.sac_victim_id << ", \"equip_host_name\": ";
                    JsonStr(os, EnchantTargetName(s, ac.sac_victim_id));
                    if (ac.sac_source_id != 0) { os << ", \"equip_src\": " << ac.sac_source_id; }
                    // `equip_cost` -- the generic cost IN EFFECT for this variant, which on a
                    // metalcraft board (Puresteel Paladin) is 0 for every Equipment regardless of
                    // its printed Equip cost. Published so the viewer's "equip all FREE here"
                    // gesture can key off the price the engine will actually charge instead of
                    // re-deriving metalcraft client-side -- the same reason `makes_clue` is a
                    // published flag rather than a card-name test in the viewer. Display/affordance
                    // only: nothing in the search or the executor reads it back.
                    // ...and the FIRST-EQUIP WAIVER (Forge Anew / Kili): the one equip of this plan
                    // the trailing pass will pay {0} for (StoriedWaivedEquipId, crediting a waiver
                    // the plan itself casts) is published as 0 -- what will actually be charged.
                    const int waived = TurnSolver::StoriedWaivedEquipId(s, p.actions,
                                                                        /*credit_plan_casts=*/true);
                    os << ", \"equip_cost\": "
                       << ((waived != 0 && ac.sac_source_id == waived) ? 0 : ac.cost.ManaValue());
                }
            }
            // A hand card with more than ONE way to be played needs a route in the palette for each
            // (the MDFC-face rule generalised -- `kind` describes only one of them). Two shapes here:
            //
            //  * CHANNEL (Twinshot Sniper "{1}{R}, Discard this card: 2 damage to any target") is a
            //    from-hand ABILITY, not a cast: same card, same hand slot, and it serialised as a
            //    bare {"card": "Twinshot Sniper"} -- byte-identical in shape to CASTING the creature.
            //    Its own `channel=` verb removes that ambiguity; the GUI badges the hand card.
            //  * BESTOW (Gnarled Scarhide) casts the SAME card as an Aura instead of a creature. It
            //    already splits from the creature cast by its `enchant` sub, so it needs no verb --
            //    but without this key nothing in the plan JSON says WHICH mode the variant is, so the
            //    choose dialog offered "Gnarled Scarhide" twice with no way to tell them apart.
            if (ac.kind == Action::Kind::Channel)
            {
                os << ", \"channel\": true, \"verb\": \"channel\"";
                // Transmute rides the channel verb (CheckLine matches it by name); the flag only
                // relabels the GUI badge.
                const CardDefinition* chd = CardDatabase::Instance().Lookup(ac.card_name);
                if (chd && chd->params.transmute_cost.has_value()) { os << ", \"transmute\": true"; }
                // Talon Gates of Madara's "{4}: put this card from your hand" rides it too (Maze's End I4).
                if (chd && chd->params.hand_put_self_cost.has_value()) { os << ", \"hand_put\": true"; }
            }
            //  * SUSPEND (Lotus Bloom) is the third shape: a from-hand ALTERNATIVE to casting, which
            //    serialises as a bare {"card": "Lotus Bloom"} exactly like the cast would. Its own
            //    `suspend=` verb removes that ambiguity before a suspend card with a real mana cost
            //    makes it bite.
            if (ac.kind == Action::Kind::Suspend) { os << ", \"verb\": \"suspend\""; }
            // ETERNALIZE (Timeless Witness) is activated from the GRAVEYARD: no board source to click
            // (so no `activate` flag) and not a cast -- its own verb, reached from the GUI's
            // graveyard zone (the `eternalize_gy` list in the state JSON).
            if (ac.kind == Action::Kind::Eternalize) { os << ", \"verb\": \"eternalize\""; }
            // UNEARTH (Hellspark Elemental): the same from-the-GRAVEYARD shape -- its own verb, reached
            // from the GUI's graveyard zone (the `unearth_gy` list in the state JSON).
            if (ac.kind == Action::Kind::Unearth) { os << ", \"verb\": \"unearth\""; }
            if (ac.bestow)                        { os << ", \"bestow\": true"; }
            // Phyrexian variant ({G/P}): the life paid in place of pips -- the key is what lets
            // the choose dialog tell the pay-mana and pay-2-life variants of one cast/activation
            // apart (the bestow lesson above).
            if (ac.phyrexian_life > 0)            { os << ", \"phyrexian_life\": " << ac.phyrexian_life; }
            // Twobrid variant ({2/B}): how many pips this cast pays with their coloured side.
            if (ac.twobrid_colored > 0)           { os << ", \"twobrid_colored\": " << ac.twobrid_colored; }
            // Browbeat pre-ping variant: the other opponent outcome (BrowbeatFlipPrePings).
            if (ac.browbeat_flip != 0)            { os << ", \"browbeat_flip\": " << static_cast<int>(ac.browbeat_flip); }
            // Delve variant: the pinned exile count (absent = the max).
            if (ac.delve_exile >= 0)              { os << ", \"delve_exile\": " << static_cast<int>(ac.delve_exile); }
            // Copies a land search casts from the library (Panglacial Wurm; absent = none).
            if (ac.library_casts != 0)            { os << ", \"library_casts\": " << static_cast<int>(ac.library_casts); }
            // "Target player draws X" (Stroke of Genius): who draws -- the searched target player.
            {
                const CardDefinition* dd = ac.def ? ac.def : CardDatabase::Instance().Lookup(ac.card_name);
                if (dd && (dd->params.draw_target_player
                           || (ac.kind == Action::Kind::ActivatePermAbility
                               && ac.ability_mode == Action::AbilityMode::ThresholdLoot)))
                { os << ", \"draw_target\": \"" << (ac.draw_target != 0 ? "opponent" : "self") << "\""; }
                // Garth's Braingeyser at the opponent (the self copy keeps its historical shape) ...
                else if (ac.kind == Action::Kind::GarthActivate && ac.draw_target != 0)
                { os << ", \"draw_target\": \"opponent\""; }
                // ... and Unite the Coalition's draw picks aimed at the opponent (0 = all ours: omitted).
                else if (dd && dd->params.modal_choose_n > 0 && ac.draw_target > 0)
                { os << ", \"opponent_draw_picks\": " << ac.draw_target; }
            }
            // Evoke variant (Reveillark): same bestow lesson -- the two casts share a name.
            if (ac.evoke)                         { os << ", \"evoke\": true"; }
            if (ac.emerge)                        { os << ", \"emerge\": true"; }   // Decimator (Boars I4)
            // MORPH: the face-down cast (1) / face-down cast turned face up at once (2) -- the hard cast
            // shares the name, so the flag tells them apart (human composer: cast=X+facedown / +facedownup).
            if (ac.face_down != 0)
            { os << ", \"face_down\": " << static_cast<int>(ac.face_down); }
            // PITCH EVOKE (Fury): the hand card the evoke exiles (its cost), so the choose dialog can
            // tell "evoke, exile Brushfire Elemental" from "evoke, exile Fury".
            if (!ac.pitch_name.empty())
            {
                os << ", \"evoke_exile\": "; JsonStr(os, ac.pitch_name.str());
                if (ac.pitch_slot >= 0) { os << ", \"evoke_exile_slot\": " << ac.pitch_slot; }
            }
            // REMAND rider (Action::remand_by): the same bestow lesson -- "cast X" and "cast X,
            // Remand it" share X's name and hand slot. The key names the answering card (and its
            // slot, so the GUI can light the Remand too) for the choose dialog.
            if (!ac.remand_by.empty())
            {
                os << ", \"remand_by\": "; JsonStr(os, ac.remand_by.str());
                if (!ac.remand_chain_by.empty())
                { os << ", \"remand_chain_by\": "; JsonStr(os, ac.remand_chain_by.str()); }
                if (ac.remand_slot >= 0) { os << ", \"remand_slot\": " << ac.remand_slot; }
            }
            //  * ADVENTURE (Brightcap Badger // Fungus Frolic) is the bestow lesson again, and the
            //    sharpest instance of it: the two modes share a hand slot AND a name, but unlike
            //    bestow they do not split by an `enchant` sub, so without this key the choose
            //    dialog would offer "Brightcap Badger" twice with nothing to distinguish a {2}{G}
            //    instant for two Saprolings from a {3}{G} 3/4. The verb also matters to the human
            //    because the modes are not interchangeable: taking the adventure leaves the
            //    creature castable later, while hard-casting it spends the adventure forever.
            if (ac.adventure)
            {
                os << ", \"adventure\": true, \"verb\": \"adventure\"";
                // ...and WHICH spell the adventure actually casts, so the viewer badge can name it
                // ("cast Fungus Frolic") instead of showing the creature's name twice. The parent's
                // definition owns the link; the action carries only the parent name.
                const CardDefinition* pdef = ac.def ? ac.def
                                                    : CardDatabase::Instance().Lookup(ac.card_name);
                if (pdef && !pdef->params.adventure_face_name.empty())
                { os << ", \"adventure_name\": "; JsonStr(os, pdef->params.adventure_face_name); }
            }
            //  * KICKER (Saproling Migration, CR 702.33) is the adventure case exactly: the two
            //    modes share a hand slot AND a name and split by no sub-key, so without this the
            //    dialog offers "Saproling Migration" twice with nothing to tell {1}{G} for two
            //    Saprolings from {5}{G} for four. The verb says which, and `kicked_cost` names the
            //    kicker's mana value so the badge can read "kicked (+4)" rather than leaving the
            //    human to work out which of two identical rows is the dear one. MV, not the pip
            //    string: this file has no ManaCost printer, and every kicker in the pool is plain
            //    generic, so MV loses nothing today (`a.cost` already carries the exact pips).
            if (ac.kicked)
            {
                os << ", \"kicked\": true, \"verb\": \"kick\"";
                const CardDefinition* kd = ac.def ? ac.def
                                                  : CardDatabase::Instance().Lookup(ac.card_name);
                if (kd && kd->params.kicker_cost.has_value())
                { os << ", \"kicked_cost_mv\": " << kd->params.kicker_cost->ManaValue(); }
                // Multikicker / squad (Elves): the kick count K and the K kicks' total mana value.
                if (kd && HasRepeatKicker(kd->params) && ac.kick_count > 0)
                {
                    os << ", \"kick_count\": " << static_cast<int>(ac.kick_count)
                       << ", \"kicked_cost_mv\": " << ac.kick_count * RepeatKickerCost(kd->params)->ManaValue();
                }
            }
            //  * SPELLSKITE REDIRECT of a solo-target trick (Action::trick_redirect): the same cast,
            //    same target, plus {U/P} to redirect it onto the Spellskite (whose target watchers
            //    fire again). A plan variant: the verb and the redirect's destination name it.
            if (ac.trick_redirect != 0)
            {
                os << ", \"trick_redirect\": " << ac.trick_redirect << ", \"verb\": \"redirect\"";
                for (const Permanent& rp : s.battlefield)
                {
                    if (rp.card.m_number != ac.trick_redirect) { continue; }
                    os << ", \"redirect_to\": "; JsonStr(os, rp.card.m_name.str());
                    break;
                }
            }
            FixedBurnPin burn_pin;
            if (DecodeFixedBurnPin(ac.tutor_target.str(), burn_pin))
            {
                // Same displayed pin as the summary (DisplayedFixedBurnPin): the human default, not
                // the collapsed representative's.
                burn_pin = DisplayedFixedBurnPin(s, s.active_player_index,
                                                 ac.def ? ac.def : CardDatabase::Instance().Lookup(ac.card_name), burn_pin);
                os << ", \"burn_target\": "; JsonStr(os, FixedBurnPinLabel(s, s.active_player_index, burn_pin));
            }
            else if (!ac.tutor_target.empty()) { os << ", \"tutor_target\": "; JsonStr(os, ac.tutor_target); }
            if (ac.chosen_x > 0 && !(ac.def && ac.def->params.etb_each_player_sacrifice_creature))
            { os << ", \"x\": " << ac.chosen_x; }
            // Kitesail Larcenist: the searched own-side Treasure target (0 = none, -2 = choose on
            // resolution), named, so the GUI and a claude-play agent can tell the variants apart.
            if (const CardDefinition* ld = ac.def ? ac.def : CardDatabase::Instance().Lookup(ac.card_name);
                ac.kind == Action::Kind::CastFromHand && ld && ld->params.etb_treasurify_each_player)
            {
                os << ", \"treasurify_target\": " << ac.chosen_x;
                if (ac.chosen_x > 0)
                { os << ", \"treasurify_target_label\": "; JsonStr(os, AuraHostLabel(s, ac.chosen_x)); }
            }
            if (const CardDefinition* ld = ac.def ? ac.def : CardDatabase::Instance().Lookup(ac.card_name);
                ac.kind == Action::Kind::CastFromHand && ld && ld->params.etb_each_player_sacrifice_creature)
            {
                std::string victim = "Fleshbag Marauder";
                if (ac.chosen_x > 0) { victim = AuraHostLabel(s, ac.chosen_x); }
                else if (ac.chosen_x <= -1000000)
                {
                    const int number = -1000000 - ac.chosen_x;
                    for (const Card& c : s.players[s.active_player_index].hand)
                    { if (c.m_number == number) { victim = c.m_name.str(); break; } }
                }
                os << ", \"sacrifice_target_label\": "; JsonStr(os, victim);
            }
            if (ac.ponder_keep >= 0)      { os << ", \"ponder_keep\": " << ac.ponder_keep; }
            // `soulfire_own_targets` is an OVERLOADED int (TurnSolver.h:335). For Soulfire Eruption it
            // is what its name says -- a COUNT of own creatures targeted; for Natural Order it carries
            // the sacrifice victim's CARD NUMBER, and for a strive spell the extra-target count.
            // Emitting the victim under the soulfire name was simply wrong on the wire: a *count* of 42
            // is impossible on a nine-permanent board, and both the viewer and a claude-play agent read
            // the frame at face value. Split by what the card actually does, and name the victim while
            // we are here (`sac_victim_name`), so the four per-victim plans stop rendering identically.
            if (ac.soulfire_own_targets > 0)
            {
                const CardDefinition* sd = ac.def ? ac.def
                                                  : CardDatabase::Instance().Lookup(ac.card_name);
                if (sd && CastSacsCreature(sd->params, ac.emerge))   // + an emerge victim (Boars I4)
                {
                    os << ", \"sac_victim\": " << ac.soulfire_own_targets
                       << ", \"sac_victim_name\": ";
                    JsonStr(os, EnchantTargetName(s, ac.soulfire_own_targets));
                }
                else { os << ", \"soulfire_targets\": " << ac.soulfire_own_targets; }
            }
            if (ac.splice_count > 0)      { os << ", \"splice_count\": " << ac.splice_count; }
            // Replicate: how many EXTRA token copies this cast pays for (CR 702.56). Emitted from
            // >= 0, not > 0 -- "replicate zero times" is a real declared line whose whole point is
            // the mana it does NOT spend, so the GUI must be able to tell it from a cast that never
            // had replicate at all (which carries no key).
            if (ac.replicate_count >= 0)  { os << ", \"replicate_count\": " << ac.replicate_count; }
            // Aura enchant target: the creature (m_number + resolved name) this Aura attaches to, so
            // the GUI shows WHICH creature when several plans cast the same aura on different targets.
            //
            // TWO fields, and the split is deliberate. `enchant_target_name` stays the CLEAN card
            // name because the viewer feeds it to the art lookup (a "Brushland #2" is not a card and
            // comes back as broken art). `enchant_target_label` carries the disambiguated form for
            // anything that must tell two same-named hosts APART -- which is the whole defect here:
            // with a Brushland in play and a second being played this turn, both variants' name is
            // "Brushland". This mirrors the engine's own addSub, which already passes a disambiguated
            // `choice` next to a clean `art`. Emitted only when it actually differs, so every
            // single-host deck's payload is byte-identical.
            if (ac.enchant_target > 0)
            {
                const std::string etn = EnchantTargetName(s, ac.enchant_target);
                const std::string etl = AuraHostLabel(s, ac.enchant_target);
                os << ", \"enchant_target\": " << ac.enchant_target
                   << ", \"enchant_target_name\": "; JsonStr(os, etn);
                if (etl != etn) { os << ", \"enchant_target_label\": "; JsonStr(os, etl); }
            }
            // Blink: the target's m_number + resolved name, and the activation count, so the GUI
            // and the claude-play protocol can tell "blink Peregrine Drake" (the mana-positive loop)
            // from "blink a Cloud of Faeries" (loses an attacker to renewed summoning sickness) or
            // from blinking the opponent's creature. Without these the variants are identical.
            if (ac.kind == Action::Kind::ActivateBlink)
            {
                os << ", \"blink_target\": " << ac.sac_victim_id
                   << ", \"blink_target_name\": "; JsonStr(os, EnchantTargetName(s, ac.sac_victim_id));
                os << ", \"blink_count\": " << std::max(1, ac.chosen_x);
            }
            // Activated untapper: the target (m_number + name), the SOURCE permanent's m_number (two
            // Staffs, or two Crab Umbras, share a name) and the shape (4 = Seedcradle Witch's +3/+3).
            if (ac.kind == Action::Kind::ActivateUntap)
            {
                os << ", \"untap_target\": " << ac.sac_victim_id
                   << ", \"untap_target_name\": "; JsonStr(os, EnchantTargetName(s, ac.sac_victim_id));
                os << ", \"untap_src\": " << ac.sac_source_id
                   << ", \"untap_shape\": " << ac.gy_exile_mode;
                // The closed-form LOOP (chunk C2b): verb untaploop= on the line.
                if (ac.chosen_x >= kUntapLoopToNeed) { os << ", \"untap_loop\": true"; }
            }
            // Kessig Wolf Run's pump (TapTargetPump): the target (m_number + name) and the X, so the GUI
            // and the claude-play protocol can tell the (target, X) variants apart. `pump_x` -1 = the
            // max-X fold's "all remaining mana" (never emitted under human play).
            if (ac.kind == Action::Kind::ActivatePermAbility
                && (ac.ability_mode == Action::AbilityMode::TapTargetPump
                    || ac.ability_mode == Action::AbilityMode::TargetPump))
            {
                os << ", \"pump_target\": " << ac.sac_victim_id
                   << ", \"pump_target_name\": "; JsonStr(os, EnchantTargetName(s, ac.sac_victim_id));
                if (ac.ability_mode == Action::AbilityMode::TapTargetPump)
                { os << ", \"pump_x\": " << (ac.chosen_x == kTapTargetPumpXAll ? -1 : ac.chosen_x); }
                else { os << ", \"pump_count\": " << ac.chosen_x; }
            }
            // Contested Cliffs' fight (TapFight): our creature and theirs, so the protocol can tell the
            // pair variants apart (both 0 under human play: the board picks them at activation).
            if (ac.kind == Action::Kind::ActivatePermAbility && ac.ability_mode == Action::AbilityMode::TapFight)
            {
                os << ", \"fight_own\": " << ac.sac_victim_id
                   << ", \"fight_own_name\": "; JsonStr(os, EnchantTargetName(s, ac.sac_victim_id));
                os << ", \"fight_opp\": " << ac.enchant_target
                   << ", \"fight_opp_name\": "; JsonStr(os, EnchantTargetName(s, ac.enchant_target));
            }
            if (ac.kind == Action::Kind::ActivatePermAbility
                && ac.ability_mode == Action::AbilityMode::CounterDestroyArtEnch)   // Steelbane Hydra
            {
                os << ", \"destroy_target\": " << ac.sac_victim_id
                   << ", \"destroy_target_name\": "; JsonStr(os, EnchantTargetName(s, ac.sac_victim_id));
            }
            if (ac.kind == Action::Kind::ActivatePermAbility
                && ac.ability_mode == Action::AbilityMode::FadeExileCreature)   // Parallax Wave
            {
                os << ", \"exile_target\": " << ac.sac_victim_id
                   << ", \"exile_target_name\": "; JsonStr(os, EnchantTargetName(s, ac.sac_victim_id));
            }
            if (ac.kind == Action::Kind::ActivatePermAbility
                && ac.ability_mode == Action::AbilityMode::UntapLand)
            {
                os << ", \"untap_target\": " << ac.sac_victim_id
                   << ", \"untap_target_name\": "; JsonStr(os, EnchantTargetName(s, ac.sac_victim_id));
            }
            // REPEATABLE (no {T} and no sacrifice in the cost, so activation count is bounded only
            // by mana): tells the viewer it may STACK this activation -- clicking it K times queues
            // K activations in one declared line, each past the first committing as its own segment
            // (USER 2026-09-07: "if I click the ability 10 times I should get 10 activations ...
            // rather than needing to commit line between each"). Blink outlets always qualify;
            // of the perm-ability modes only Drain / ExileTop do (the Tap* modes tap their source).
            // An activated untapper re-activates in a later segment: Umbra / Galvanic / Witch have no
            // {T}, and the Staff pays its own "{1}: Untap this artifact" ahead of a repeat.
            if (ac.kind == Action::Kind::PharikaExile || ac.kind == Action::Kind::BronzePut
                || ac.kind == Action::Kind::ActivateBlink
                || ac.kind == Action::Kind::ActivateUntap
                // The human-play main-phase team pump (mode 9): no {T} and no sacrifice, so a click stacks
                // another one (Fortified Beachhead's "{5}, {T}:" is the exception -- one per untapped copy).
                || (ac.kind == Action::Kind::ActivatePump && ac.gy_exile_mode == kHumanTeamPumpMode
                    && !(ac.def && ac.def->params.team_pump_taps_source))
                || (ac.kind == Action::Kind::ActivatePermAbility
                    && (ac.ability_mode == Action::AbilityMode::Drain
                        || ac.ability_mode == Action::AbilityMode::ExileTop
                        || ac.ability_mode == Action::AbilityMode::TargetPump
                        // A tap pinger's manual ping (human play): {T}, but Cinder Pyromancer untaps on
                        // each red cast, so a second tap in the same main is a real line -- the click
                        // stacks and the engine refuses a tap whose source is not ready by then.
                        || ac.ability_mode == Action::AbilityMode::TapPing)))
            { os << ", \"repeatable\": true"; }
            if (!ac.chosen_float_color.empty()) { os << ", \"float_color\": "; JsonStr(os, ac.chosen_float_color); }
            // Solo-target trick (Zada/Mirrorwing): the target is chosen at RESOLUTION via the
            // board-click prompt (viewer feedback 2026-08-12 #2), so the GUI must NOT run its
            // queue-time enchant-variant dialog for these casts (enchantTargetsFor skips them).
            {
                const CardDefinition* ad = ac.def ? ac.def : CardDatabase::Instance().Lookup(ac.card_name);
                if (ad && ad->params.solo_target_trick) { os << ", \"trick\": true"; }
                // Magnetic Theft: BOTH targets are board clicks at RESOLUTION too, so it carries the
                // same "no queue-time enchant dialog" flag (enchantTargetsFor / the variant-sub pass
                // skip `trick` actions), plus the Equipment half of the searched pair -- the
                // preselected default of the first board click -- and its disambiguated label.
                if (ad && ad->params.attach_target_equipment && ac.attach_equip_id != 0)
                {
                    os << ", \"trick\": true, \"attach_equip\": " << ac.attach_equip_id
                       << ", \"attach_equip_name\": "; JsonStr(os, EnchantTargetName(s, ac.attach_equip_id));
                    const std::string ael = AuraHostLabel(s, ac.attach_equip_id);
                    if (ael != EnchantTargetName(s, ac.attach_equip_id))
                    { os << ", \"attach_equip_label\": "; JsonStr(os, ael); }
                }
            }
            if (ac.ritual_taps)
            {
                os << ", \"ritual_taps\": [";
                bool first_tap = true;
                for (const auto& tap : *ac.ritual_taps)
                {
                    if (!first_tap) { os << ','; } first_tap = false;
                    os << "{\"source\":" << tap.source_number << ",\"color\":" << static_cast<int>(tap.color) << '}';
                }
                os << ']';
            }
            os << " }";
        }
        os << "]";
        os << (last ? " }\n" : " },\n");
    };
    for (size_t k = 0; k < emit_order.size(); ++k)
    { emit_plan(emit_order[k], !emit_chosen_extra && k + 1 == emit_order.size()); }
    if (emit_chosen_extra) { emit_plan(static_cast<size_t>(chosen_index), true); }
    os << "  ],\n";
    if (plans.size() > n_emit) { os << "  \"plans_total\": " << plans.size() << ",\n"; }
    // COLLAPSED, NOT TRUNCATED: under the cap, the display collapses above (hide_bundle -- sac-loop
    // bundles, the pod fan, the tutor/wish cast fan) still drop plans from the menu, and the
    // survivors keep their REAL engine indices, so the list has gaps by design. Say how many were
    // folded so a consumer can tell a legitimate gap from an emission bug (play_invariants.py
    // checks emitted + hidden == the engine's plan count). Absent when nothing was hidden, so every
    // menu without a collapse is byte-identical; the uncapped reference checker never sees it.
    if (plans.size() <= n_emit)
    {
        size_t hidden = 0;
        for (char h : hide_bundle) { hidden += h ? 1 : 0; }
        if (hidden > 0) { os << "  \"plans_hidden\": " << hidden << ",\n"; }
    }
    // THE MENU IS SHORTER THAN THE BOARD ALLOWS, AND THE CLIENT IS TOLD. `plans_total` above says
    // "the list you got is a top slice of the list the engine built"; this says "the list the
    // engine BUILT is itself a bounded slice of the legal plan space", which is a different and
    // stronger claim -- and one a viewer must never make silently. Emitted only when the viewer
    // plan-space valve actually fired on this frame (EngineFlags.h viewerplancap); on every board
    // under the bound the key is absent and the enumeration is exhaustive as before.
    {
        const viewerplancap::Trunc& vt = viewerplancap::Last();
        if (vt.Fired())
        {
            // `pooled_groups` is reported SEPARATELY from `dropped_groups` because only the latter
            // costs the player an action (see the Trunc field note). A frame with dropped_groups 0
            // and pooled_groups > 0 narrowed nothing the player can reach.
            os << "  \"plans_truncated\": { \"dropped_groups\": " << vt.dropped_groups
               << ", \"pooled_groups\": " << vt.pooled_groups
               << ", \"positions\": " << viewerplancap::PositionsText(vt.kept_positions)
               << ", \"positions_full\": " << viewerplancap::PositionsText(vt.full_positions)
               << ", \"why\": \"viewer plan-space bound (MTG_VIEWER_PLAN_CAP=0 to lift)\"";
            // The NAMES of what was dropped, not just the count -- a count is not diagnosable (it
            // cost a round trip with the user to establish that the missing groups were the shields).
            // NOT emitted when the menu is the executor's own list (MTG_VIEWER_EXECUTOR_FALLBACK):
            // the drop described the unpruned slice that was REPLACED, so naming its victims as
            // missing from this menu was stale (sweep seed 80016).
            if (vt.executor_menu) { os << ", \"executor_menu\": true"; }
            else if (!vt.dropped_names.empty())
            { os << ", \"dropped_names\": "; JsonStr(os, vt.dropped_names); }
            if (!vt.executor_menu && vt.standalone_casts)
            { os << ", \"standalone_casts\": true"; }
            os << " },\n";
        }
    }
    // One cast order per cast set on this menu (humanorder::FanMax): the count of sets listed that way, so a reader
    // who picks by index knows that other orders exist and are asked for with --cast-order. Absent when nothing folded.
    if (viewerplancap::Last().folded_order_sets > 0)
    { os << "  \"orders_folded\": " << viewerplancap::Last().folded_order_sets << ",\n"; }
    // ---- FREE-EQUIP AFFORDANCE (human play only) --------------------------------------------
    // Every "attach this loose Equipment to that creature for {0}" move the ENGINE OFFERS on this
    // board, harvested from the FULL `plans` list and deduped by (equipment copy, host).
    //
    // TWO THINGS THIS HAS TO GET RIGHT, and the first cut of it got both wrong.
    //
    // 1. IT MUST NOT BE MINED FROM THE EMITTED PLANS. The viewer's "⚔ Equip all free" gesture first
    //    scanned `d.plans`, and the USER reported it "only equipped a few". `MTG_PLAY_PLANS_CAP` is
    //    200 by default, so on a wide board the viewer is shown the first 200 of tens of thousands
    //    of plans -- the top-RANKED ones, i.e. casts. Measured on a T4 frame with 14 loose pieces:
    //    ZERO of them appeared in the emitted slice. `plans` here is the full list, before that cap.
    //
    // 2. IT MUST NAME THE COPY THE ENGINE OFFERS, not any copy on the battlefield. Deriving the
    //    pieces from board state instead produced an affordance whose every entry was REJECTED:
    //        equip=Accorder's Shield       -> choose
    //        equip=Accorder's Shield@40    -> accept
    //        equip=Accorder's Shield#3@40  -> legal_not_enumerated
    //    With MTG_EQUIP_COPY_COLLAPSE on (default since 2026-10-01) the fungible-copy fold keeps ONE
    //    canonical representative per interchangeable class, and its own note warns that "the
    //    surviving representative can put a different PHYSICAL copy on the host". Copy #3 was simply
    //    not the representative. Harvesting `sac_source_id` off the enumerated actions is therefore
    //    not a convenience -- it is the only way the queued `equip=<name>#<src>@<host>` token can
    //    match, and a viewer affordance that offers unenumerable moves is worse than none.
    //
    // Bounded (hosts x surviving representatives), additive, and human-play only, so no autonomous
    // decision JSON changes.
    if (HumanPlayActive())
    {
        // The equipment still UNATTACHED right now. Re-equipping an attached piece is a MOVE -- it
        // trades away the current host's rider -- which is a real decision and must not be bundled.
        std::set<int> loose;
        for (const Permanent& p : s.battlefield)
        {
            if (p.controller_index != s.active_player_index || p.equipped_to != 0) { continue; }
            const CardDefinition* d2 = CardDatabase::Instance().LookupCached(p.card);
            if (d2 && d2->params.is_equipment && !p.is_animated
                && !d2->params.equip_sacrifices_prior_host     // Wargear: its equip has a real cost
                && !d2->params.equip_grants_shroud)            // shroud makes every LATER equip illegal
            { loose.insert(p.card.m_number); }
        }
        // host -> (equipment copy -> name), in the engine's own enumeration order.
        std::map<int, std::map<int, std::string>> by_host;
        std::map<int, std::string>                host_names;
        for (const TurnSolver::Plan& pl : plans)
        {
            for (const Action& ac : pl.actions)
            {
                if (ac.kind != Action::Kind::Equip) { continue; }
                if (ac.sac_victim_id == 0 || ac.sac_source_id <= 0)   { continue; }
                if (ac.cost.ManaValue() != 0)                         { continue; }
                if (loose.find(ac.sac_source_id) == loose.end())      { continue; }
                by_host[ac.sac_victim_id][ac.sac_source_id] = ac.card_name.str();
                if (host_names.find(ac.sac_victim_id) == host_names.end())
                { host_names[ac.sac_victim_id] = EnchantTargetName(s, ac.sac_victim_id); }
            }
        }
        bool any = false;
        std::ostringstream fe;
        for (const std::pair<const int, std::map<int, std::string>>& h : by_host)
        {
            if (h.second.empty()) { continue; }
            if (any) { fe << ", "; }
            any = true;
            fe << "{ \"host\": " << h.first << ", \"host_name\": ";
            JsonStr(fe, host_names[h.first]);
            fe << ", \"pieces\": [";
            bool first = true;
            for (const std::pair<const int, std::string>& pc : h.second)
            {
                if (!first) { fe << ", "; }
                first = false;
                fe << "{ \"src\": " << pc.first << ", \"name\": ";
                JsonStr(fe, pc.second);
                fe << " }";
            }
            fe << "] }";
        }
        if (any) { os << "  \"free_equips\": [" << fe.str() << "],\n"; }
        // ...AND THE SINGLE-ACTION FORM, which is the one that actually answers the user's request.
        // `free_equips` above lets the viewer queue N separate `equip=` tokens, and that can only
        // ever bundle pieces the valve left IN the menu -- on the reported frames it left almost
        // none, because N independent equip digits do not fit the plan-space bound at any keep
        // policy (14 pieces x ~4 hosts = 4^14 vs 65,536). Action::Kind::AttachAllFreeEquipment is
        // ONE action per host instead, so one group of (1 + hosts) replaces that product.
        //
        // Harvested from the FULL `plans` list for the same reason `free_equips` is: the emitted
        // slice is capped at MTG_PLAY_PLANS_CAP (200) and ranked, so a bundle can be perfectly
        // enumerable -- and `equipallfree=<host>` perfectly acceptable to CheckLine, which sees the
        // whole list -- while never appearing in the JSON the viewer renders. Publishing it
        // separately is what makes the button's offer and the line's acceptance the same question.
        {
            std::map<int, std::pair<std::string, int>> all_free;   // host -> (name, pieces)
            for (const TurnSolver::Plan& pl : plans)
            {
                for (const Action& ac : pl.actions)
                {
                    if (ac.kind != Action::Kind::AttachAllFreeEquipment) { continue; }
                    if (ac.sac_victim_id == 0) { continue; }
                    std::pair<std::string, int>& slot = all_free[ac.sac_victim_id];
                    if (!slot.first.empty()) { continue; }
                    slot.first  = EnchantTargetName(s, ac.sac_victim_id);
                    slot.second = static_cast<int>(
                        FreeAttachableEquipment(s, s.active_player_index, ac.sac_victim_id).size());
                }
            }
            if (!all_free.empty())
            {
                os << "  \"free_equip_all\": [";
                bool f2 = true;
                for (const std::pair<const int, std::pair<std::string, int>>& h : all_free)
                {
                    if (!f2) { os << ", "; }
                    f2 = false;
                    os << "{ \"host\": " << h.first << ", \"host_name\": ";
                    JsonStr(os, h.second.first);
                    os << ", \"pieces\": " << h.second.second << " }";
                }
                os << "],\n";
            }
        }
    }
    // An EXPLICIT pass entry, so a menu holding only optional variants (a tuck, an inert self-sac)
    // still shows "do nothing" as a listed choice rather than an implicit -1 (5d sweep, gi 2/6:
    // "listed only UA variants with no explicit pass entry"). Index -1 is the pass the note has
    // always documented; the viewer's own Pass buttons submit the same value.
    os << "  \"pass\": { \"index\": -1, \"summary\": \"pass -- cast nothing this phase\" },\n";
    // REPLY WITH THE `index` FIELD, NEVER THE ARRAY POSITION. The list above is a capped, collapsed
    // subset of the engine's plans (kMaxEmittedPlans + the diversity order, hide_bundle), each under
    // its REAL engine index, so it has gaps by design (saved references' picks stay stable). This note
    // used to say "reply with one plan index (0-based)" -- the wording of an array position -- and an
    // agent replying with position 55 committed engine plan 55 (Berserk + Might + Temur Battle Rage)
    // instead of the line it read there (index 88, Might + Berserk x2): Morph seed 8 T5, 2026-11-13,
    // misdiagnosed at first as a plan-dedup fold. test/claude_play_menu_index_check.py.
    os << "  \"note\": \"reply with the chosen plan's \\\"index\\\" field -- NOT its position in the plans array, which lists a capped/collapsed subset with gaps -- or -1 (the pass entry) to cast nothing; plans are proposals and may drop unpayable steps; drops lists known losses only, while not_verified makes no payability claim; validate an exact queued line with --validate-line\"\n";
    os << "}\n";
}

// Vial-as-a-choice decision: whether to add a charge counter to an Aether Vial this
// upkeep. The reply is 1 (add a counter) or 0 (hold). `heuristic` is the default the
// encoded AI would take.
static void WriteVialDecisionJson(std::ostream& os, const GameState& s,
                                  const Permanent& vial, int decision_index, bool heuristic)
{
    DecisionJson d(os, decision_index);
    d.Type("vial_charge").Turn(s);
    // vial + current_counters deliberately share one output line (historic layout) -- emitted raw.
    os << "  \"vial\": "; JsonStr(os, vial.card.m_name);
    os << ", \"current_counters\": " << vial.charge_counters << ",\n";
    // perm_index of THIS vial on the battlefield, so the GUI can highlight it in place on the board.
    {
        int vi = -1;
        for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i) { if (&s.battlefield[i] == &vial) { vi = i; break; } }
        d.Int("perm_index", vi);
    }
    d.HeuristicDefault(heuristic ? 1 : 0).Board(s);
    d.Note("reply 1 to add a charge counter this upkeep, 0 to hold. Aether "
           "Vial deploys a creature whose mana value EQUALS its counter count.");
}

// Echo pay-or-sacrifice decision (claude-play): at upkeep, an echo creature is sacrificed unless its
// echo cost is paid. Emitted only when paying is affordable (else it is a forced sacrifice, no choice).
// Reply 1 = pay the echo cost (keep the creature), 0 = let it be sacrificed. `heuristic` is the AI's
// default (a self-replacing body like Mogg War Marshal declines; others pay).
static void WriteEchoDecisionJson(std::ostream& os, const GameState& s,
                                  const Permanent& creature, const std::string& echo_cost,
                                  int decision_index, bool heuristic)
{
    DecisionJson d(os, decision_index);
    d.Type("echo").Turn(s);
    // creature + echo_cost deliberately share one output line (historic layout) -- emitted raw.
    os << "  \"creature\": "; JsonStr(os, creature.card.m_name);
    os << ", \"echo_cost\": "; JsonStr(os, echo_cost); os << ",\n";
    {
        int ci = -1;
        for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i) { if (&s.battlefield[i] == &creature) { ci = i; break; } }
        d.Int("perm_index", ci);
    }
    d.HeuristicDefault(heuristic ? 1 : 0).Board(s);
    d.Note("reply 1 to pay the echo cost and keep this creature, 0 to let it be sacrificed.");
}

// Mulligan keep/mulligan decision (claude-play). One per London-mulligan attempt, emitted BEFORE the
// first main-phase decision. The reply is 1 (keep this hand) or 0 (mulligan again). `ai_keep` is what
// the engine's KeepHand would do -- surfaced as the "AI would X" hint. `mulligan_count` is how many
// mulligans have been taken so far; keeping now means bottoming that many cards next.
static void WriteMulliganDecisionJson(std::ostream& os, const std::vector<Card>& hand,
                                      int mulligan_count, bool on_the_play, bool ai_keep,
                                      int decision_index)
{
    DecisionJson d(os, decision_index);
    // PregameBoard: mulligan/bottom happen before any permanent exists, so the viewer gets a clean
    // empty board behind the modal rather than an undefined one.
    d.Type("mulligan").Turn(0).PregameBoard()
     .Int("mulligan_count", mulligan_count).Bool("on_the_play", on_the_play)
     .Int("to_bottom", mulligan_count);   // London: keep at count K => bottom K cards
    d.Array("hand", hand.size(), [&](std::size_t i)
    {
        os << "{ \"num\": " << hand[i].m_number << ", \"name\": ";
        JsonStr(os, hand[i].m_name);
        os << " }";
    });
    d.Int("ai_choice", ai_keep ? 1 : 0);
    d.Note("reply 1 to KEEP this hand (then bottom " + std::to_string(mulligan_count)
           + " card(s)), or 0 to mulligan again");
}

// The exhaustive table's JOINT bottom recommendation: the hand indices to put on the bottom so the kept
// subhand matches DecideBottom's optimal (7-count)-keep composition. Bottoming with a table is a single
// joint decision (evaluate the kept subsets, pick the best), NOT a greedy card-at-a-time search -- so the
// GUI can show the whole set at once, pre-selected. Members of a bucket are interchangeable (any
// over-target member is an equally-optimal removal), mirroring AIEngine::BottomCards. Empty when the deck
// has no bottoming table or the hand isn't tabled (GUI then falls back to the per-step deep hint).
static std::vector<int> ExhaustiveBottomSet(const std::vector<Card>& hand,
                                            const ExhaustiveKeepPolicy& ek, int count, bool on_play)
{
    std::vector<int> out;
    if (ek.empty() || !ek.bottoming_enabled || count <= 0) { return out; }
    std::vector<std::string> names; names.reserve(hand.size());
    for (const Card& c : hand) { names.push_back(c.m_name.str()); }
    std::vector<int> target;
    if (!ek.DecideBottom(names, count, on_play, target)) { return out; }
    const auto& n2b = ek.name_to_bucket;
    std::vector<int> comp(ek.buckets.size(), 0);
    for (const std::string& n : names)
    { auto it = n2b.find(n); if (it != n2b.end()) { comp[it->second]++; } }
    std::vector<char> used(hand.size(), 0);
    for (int k = 0; k < count; ++k)
    {
        int pick = -1;
        for (int j = 0; j < static_cast<int>(hand.size()); ++j)
        {
            if (used[j]) { continue; }
            auto it = n2b.find(names[j]);
            if (it != n2b.end() && comp[it->second] > target[it->second]) { pick = j; break; }
        }
        if (pick < 0) { break; }
        used[pick] = 1; comp[n2b.at(names[pick])]--; out.push_back(pick);
    }
    // Only offer a set that covers ALL `count` bottoms. It under-covers when `count` exceeds the table's
    // mulligan depth (max_mull): DecideBottom caps its lookup at min(count, max_mull), so the keep-target
    // is larger than 7-count and fewer than `count` cards are over-target. Return nothing in that case so
    // the GUI falls back to the per-step deep hint / manual selection rather than pre-selecting too few.
    if (static_cast<int>(out.size()) != count) { out.clear(); }
    return out;
}

// London bottoming decision (claude-play). After keeping at mulligan_count K, the player bottoms K
// cards; the engine still reads one hand-index per bottom decision, but the GUI batches them into ONE
// multi-select dialog. `ai_pick` is the per-step engine pick (the "AI would X" hint); each hand card
// carries `win_optimal` (depth>0: does bottoming it preserve the earliest clairvoyant win?). `ai_set` is
// the exhaustive table's JOINT recommended set (all K indices at once) when the deck is tabled, else [].
static void WriteBottomDecisionJson(std::ostream& os, const std::vector<Card>& hand,
                                    int ai_pick, const std::vector<char>& win_optimal,
                                    int step, int total, int decision_index,
                                    const std::vector<int>& ai_set)
{
    DecisionJson d(os, decision_index);
    d.Type("bottom").Turn(0).PregameBoard().Int("bottom_step", step).Int("bottom_total", total);
    d.Array("hand", hand.size(), [&](std::size_t i)
    {
        os << "{ \"num\": " << hand[i].m_number << ", \"name\": ";
        JsonStr(os, hand[i].m_name);
        if (i < win_optimal.size())
        { os << ", \"win_optimal\": " << (win_optimal[i] ? "true" : "false"); }
        os << " }";
    });
    // ai_choice is an OBJECT here (index + card identity), not a bare int -- emitted raw.
    os << "  \"ai_choice\": { \"index\": " << ai_pick;
    if (ai_pick >= 0 && ai_pick < static_cast<int>(hand.size()))
    {
        os << ", \"num\": " << hand[ai_pick].m_number << ", \"name\": ";
        JsonStr(os, hand[ai_pick].m_name);
    }
    os << " },\n";
    d.Array("ai_set", ai_set.size(), [&](std::size_t i) { os << ai_set[i]; });
    d.Note("reply the hand INDEX (0-based) of the card to put on the bottom (step "
           + std::to_string(step + 1) + " of " + std::to_string(total) + ")");
}

// Emit a resolution-time "look at the top N" decision (Scry / Surveil / Ponder-reorder). The
// player replies an option INDEX into `opts` (the legal dispositions). Mirrors the vial decision:
// shares the one --choices stream, consumed in resolution order. The GUI renders `looked`
// face-up and `options` (each with its resulting top order + away pile) for the pick.
// THE SEARCH-BACKED RESOLUTION DEFAULT's disclosure (--search-defaults; ClaudePlayHarness::SearchDefault*). When the
// frame's `heuristic_default` came from the search, the frame also says so, keeps the provider's static rule as
// `static_default`, and lists the search's value of each option (mean win turn over the blind samples; null = not
// valued, e.g. a fold twin, which shares its twin's value) -- so the viewer and a reader of a saved reference can see
// why. Absent on every other frame, which therefore stays byte-identical.
// DEFERRED (--search-defaults-defer, what the play viewer passes since 2026-12-15): the valuation is NOT run for the
// frame -- the frame keeps the static rule's default and says `default_source: "static", search_deferred: true`, which
// tells the viewer this frame has a search-backed default it can fetch asynchronously (server.js runSearchDefault,
// which re-asks the same frame with the eager --search-defaults). See ClaudePlayHarness::sd_defer.
struct SearchDefaultInfo
{
    bool                on             = false;
    bool                deferred       = false;   // eligible, but the valuation was deferred (static default shown)
    int                 static_default = -1;
    int                 depth          = 0;
    int                 budget_ms      = 0;
    int                 samples        = 0;
    std::vector<double> values;          // per option / examined index; NaN = not valued
};
static void WriteSearchDefaultJson(DecisionJson& d, std::ostream& os, const SearchDefaultInfo* sdi)
{
    if (sdi != nullptr && sdi->deferred && !sdi->on)
    {
        d.Word("default_source", "static").Bool("search_deferred", true);
        return;
    }
    if (sdi == nullptr || !sdi->on) { return; }
    d.Word("default_source", "search").Int("static_default", sdi->static_default)
     .Int("search_depth", sdi->depth).Int("search_budget_ms", sdi->budget_ms).Int("search_samples", sdi->samples);
    d.Array("search_values", sdi->values.size(), [&](std::size_t i)
    {
        const double v = sdi->values[i];
        if (std::isnan(v)) { os << "null"; return; }
        char buf[32];
        std::snprintf(buf, sizeof(buf), "%.3f", v);
        os << buf;
    });
}

static void WriteTopDecisionJson(std::ostream& os, const GameState& s, const std::string& source,
                                 const std::vector<Card>& looked, LookKind kind,
                                 const std::vector<TopOption>& opts, int heuristic_default,
                                 int decision_index, const SearchDefaultInfo* sdi = nullptr)
{
    const char* kindstr   = kind == LookKind::BottomPick ? "bottom_order" : kind == LookKind::GraveyardOrder ? "gy_order"
                          : kind == LookKind::Scry ? "scry" : kind == LookKind::Surveil ? "surveil"
                          : kind == LookKind::ExileThenReorder ? "exile_reorder" : "reorder";
    const char* away_zone = kind == LookKind::BottomPick ? "bottom" : kind == LookKind::GraveyardOrder ? "graveyard"
                          : kind == LookKind::Surveil ? "graveyard" : kind == LookKind::Scry ? "bottom"
                          : kind == LookKind::ExileThenReorder ? "exile" : "none";
    const int   m         = static_cast<int>(looked.size());

    DecisionJson dj(os, decision_index);
    dj.Type(kindstr).Source(source).Turn(s).Word("away_zone", away_zone).Board(s);
    dj.Array("looked", static_cast<std::size_t>(m), [&](std::size_t i)
    {
        const CardDefinition* cd = CardDatabase::Instance().LookupCached(looked[i]);
        os << "{ \"name\": "; JsonStr(os, looked[i].m_name.str());
        os << ", \"is_land\": " << ((cd && cd->card.IsLand()) ? "true" : "false") << " }";
    });
    dj.HeuristicDefault(heuristic_default);
    WriteSearchDefaultJson(dj, os, sdi);
    os << "  \"options\": [";
    for (size_t oi = 0; oi < opts.size(); ++oi)
    {
        if (oi) { os << ", "; }
        const TopDisposition& d = opts[oi].disp;
        std::vector<char>        on_top(m, 0);
        std::vector<std::string> top, away;
        if (!d.shuffle)
        {
            for (int idx : d.top_order)
            { if (idx >= 0 && idx < m && !on_top[idx]) { on_top[idx] = 1; top.push_back(looked[idx].m_name.str()); } }
            for (int i = 0; i < m; ++i)
            {
                if (on_top[i]) { continue; }
                if (kind == LookKind::Reorder || kind == LookKind::ReorderNoShuffle)
                { top.push_back(looked[i].m_name.str()); }  // Ponder/Mirri keep all on top
                else                           { away.push_back(looked[i].m_name.str()); }
            }
        }
        os << "{ \"index\": " << oi << ", \"label\": "; JsonStr(os, opts[oi].label);
        os << ", \"shuffle\": " << (d.shuffle ? "true" : "false");
        os << ", \"top\": ";  JsonNameArray(os, top);
        os << ", \"away\": "; JsonNameArray(os, away);
        os << " }";
    }
    os << "],\n";
    os << "  \"note\": \"reply an option index. "
       << (kind == LookKind::Scry    ? "Kept cards stay on top (listed order); the rest go to the bottom."
         : kind == LookKind::Surveil ? "Kept cards stay on top; the rest go to the graveyard."
         : kind == LookKind::ExileThenReorder ? "Kept cards go back on top in the listed order; the rest are exiled."
         : kind == LookKind::ReorderNoShuffle ? "Order all cards on top (no shuffle option)."
         : kind == LookKind::BottomPick ? "Pick the next revealed card to put on the library bottom. Repeat until all are ordered."
         : kind == LookKind::GraveyardOrder ? "These cards go to your graveyard at the same time: pick the next one to put in, bottom first. Repeat until all are ordered."
         :                             "Order all cards on top, or shuffle them away.")
       << "\"\n";
    os << "}\n";
}

// A target-set option for a damage spell's board-click targeting decision: the chosen targets
// (int-encoded) plus a human label. Built from the live board.
struct TargetOption { std::vector<ChosenTarget> targets; std::string label; };

// Legal damage targets on the board, in a stable order: opponent face, then every creature
// (opp first, then yours, board order), then your own face. Each carries a display label.
// `players_only` (Targeting::Player, e.g. Skullcrack -> "target player or planeswalker") restricts
// the set to the two faces -- no creatures. Any-target burn (Lightning Bolt) offers creatures too.
static void CollectDamageTargets(const GameState& s, int controller, bool players_only,
                                 std::vector<ChosenTarget>& out, std::vector<std::string>& labels,
                                 const CardDefinition* spell = nullptr)
{
    int opp = 1 - controller;
    out.push_back({ 0, opp });        labels.push_back("Opponent (face)");
    if (!players_only)
    {
        auto add_creatures = [&](int side) {
            for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
            {
                const Permanent& p = s.battlefield[i];
                if (p.controller_index != side) { continue; }
                // Ask the PERMANENT, not the card database. Tokens (CreateToken) and the goldfish
                // opponent's scheduled spawns (GameEngine::UpkeepStep) are synthetic Cards that
                // carry CardType::Creature but have no cards.json entry, so the old
                // `LookupCached(...) -> IsCreature()` filter silently dropped EVERY one of them
                // from the human's target list -- while the engine's own targeting (e.g.
                // FindLifegainRemovalTarget) uses `p.card.IsCreature()` directly. That made
                // claude-play/viewer targeting strictly NARROWER than the AI's: Lathliss's 5/5 and
                // Utvara's 6/6 Dragon tokens could never be Bolt targets, and neither could the
                // opponent spawns that exist precisely "to provide creature targets for spells like
                // Searing Blood" (GameState.h). Found by the Dragons Stage-5d claude-play sweep.
                if (!BurnPermanentTargetLegal(s, controller, p)) { continue; }
                // Emrakul's protection from colored spells (CR 702.16b): a colored burn spell can't target it.
                if (spell != nullptr && SpellTargetBlockedByProtection(p, *spell)) { continue; }
                out.push_back({ 1, i });
                labels.push_back(p.card.m_name.str() + (side == controller ? " (yours)" : " (opponent)"));
            }
        };
        add_creatures(opp);
        add_creatures(controller);
    }
    out.push_back({ 0, controller }); labels.push_back("You (face)");
}

// The controller's own creatures, in board order -- the legal targets for an own-creature pump
// spell (Invigorate). kind==1 (permanent), index == battlefield index. No faces/opponent creatures.
static void CollectOwnCreatureTargets(const GameState& s, int controller,
                                      std::vector<ChosenTarget>& out, std::vector<std::string>& labels)
{
    // Shroud (CR 702.18b, rules fix 2026-08-14): a creature shrouded by its own equipment
    // (Lightning Greaves) can't be the target of its controller's spells either -- legality,
    // not narrowing, so it is filtered from the human-facing target list too.
    static const bool legacy_shroud = EnvOn("MTG_LEGACY_SHROUD");
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    {
        const Permanent& p = s.battlefield[i];
        if (p.controller_index != controller) { continue; }
        // Card::IsCreature() directly, NOT a CardDatabase lookup -- the same reason the two
        // collectors below already say so: OUR creatures are often TOKENS too (Mirrorwing's whole
        // plan is token copies; Goblin Instigator's ETB makes one), tokens have no cards.json entry,
        // and a LookupCached here returned null and silently dropped every one of them. The search
        // enumerates tokens as trick targets on purpose ("tokens carry unique ids now, so they ride
        // the target axis too", CollectActions), so this dropped a target the AI can pick and the
        // rules allow -- copying a 1/1 Goblin Token with Twinflame is an ordinary legal line.
        if (!p.card.IsCreature()) { continue; }
        if (!legacy_shroud && CreatureHasShroud(p, s)) { continue; }
        out.push_back({ 1, i });
        labels.push_back(p.card.m_name.str() + " (yours)");
    }
}

// The LIVE power/toughness to show a human, as one helper shared by every label the decision
// protocol prints -- because this is the ONLY place the protocol prints a P/T at all (the board
// serialisation carries none), so a number missing here is a number the player cannot get.
//
// It has now been wrong twice for the same reason: a label that sums only the state-free reads.
// The first miss showed Daxos as a dying "2/0" (characteristic-defining base), and was fixed at
// ONE of the four label sites. The second was found by the KittyEquipment v2 5d sweep: the sites
// ignored ATTACHED AURAS AND EQUIPMENT, so on an Equipment deck a player read their lethal 19/17
// Sram -- eight Equipment and a Colossus Hammer deep -- as a "2/2". Dwalin's hone counters were
// invisible by the same omission, since that bonus rides EquipBonusFor rather than a +1/+1 counter.
// Hence ONE helper, used by all four sites: the drift is the bug.
//
// Chooser-guarded and therefore GROUND-TRUTH INERT -- these labels are built only when a human
// chooser is live; the search never reads them. Tokens are handled: they have no CardDatabase
// entry, so the definition-dependent terms are skipped rather than dropping the creature.
static std::pair<int,int> ProtocolLivePT(const Permanent& p, const GameState& s)
{
    int pw = p.EffectivePower(), tf = p.EffectiveToughness();
    if (const CardDefinition* pd = CardDatabase::Instance().LookupCached(p.card))
    {
        if (p.is_animated)
        {
            pw += pd->params.animate_power;
            tf += pd->params.animate_toughness;
        }
        pw += DynamicBasePower(*pd, s, p.controller_index);
        tf += DynamicBaseToughness(*pd, s, p.controller_index);
    }
    const auto lb = ComputeLordBonus(p.card, s, p.controller_index, p.AnimatedAllTypes(), &p);
    pw += lb.first;  tf += lb.second;
    const auto ab = AuraBonusFor(p, s);     // attached Auras (+ the Kor self-buff)
    pw += ab.first;  tf += ab.second;
    const auto eb = EquipBonusFor(p, s);    // attached Equipment, incl. hone counters and the
    pw += eb.first;  tf += eb.second;       // per-equipment scalers (Golem-Skin Gauntlets)
    return { pw, tf };
}

// Render "<name> (P/T)" for a creature, or just the name for anything else -- a land or a Food
// token has no P/T and "Island (0/0)" reads as a bug.
static std::string ProtocolPTLabel(const Permanent& p, const GameState& s)
{
    if (!p.card.IsCreature() && !p.is_animated) { return p.card.m_name.str(); }
    const auto pt = ProtocolLivePT(p, s);
    return p.card.m_name.str() + " (" + std::to_string(pt.first) + "/"
           + std::to_string(pt.second) + ")";
}

// The OPPONENT's creatures, in board order -- the legal targets for a creature-removal spell (Swords
// to Plowshares exiles a creature and its controller gains life = its power; a Tainted Remedy / Plague
// Drone flips that gain to a loss). kind==1 (permanent), index == battlefield index. No faces / own
// creatures. The power/toughness in the label lets the player see which is biggest (max life swing).
static void CollectOpponentCreatureTargets(const GameState& s, int controller,
                                           std::vector<ChosenTarget>& out, std::vector<std::string>& labels)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    {
        const Permanent& p = s.battlefield[i];
        if (p.controller_index == controller) { continue; }
        // Use Card::IsCreature() directly (not a CardDatabase lookup): the opponent's creatures are
        // often TOKENS (Orchard Spirits), which have no entry in the card DB -- a LookupCached here
        // would return null and silently drop every token from the target list. P/T come from the
        // Permanent, so no definition is needed for the label either.
        if (!p.card.IsCreature()) { continue; }
        out.push_back({ 1, i });
        labels.push_back(ProtocolPTLabel(p, s));
    }
}

// ALL creatures on the battlefield (own AND opponent) -- the legal target creatures for a creature-
// targeting burn (Searing Blood "target creature"; Searing Blaze "target creature that player
// controls"). Own creatures are offered too so the human can cast Blood/Blaze on their own creature
// to trigger prowess when the opponent has none (a rare but legal line). kind==1, index == bf index.
static void CollectCreatureTargets(const GameState& s, int controller,
                                   std::vector<ChosenTarget>& out, std::vector<std::string>& labels)
{
    // Same shroud legality filter as CollectOwnCreatureTargets (only own creatures can be
    // shrouded -- Greaves is ours; the passive opponent has no equipment).
    static const bool legacy_shroud = EnvOn("MTG_LEGACY_SHROUD");
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    {
        const Permanent& p = s.battlefield[i];
        if (!p.card.IsCreature()) { continue; }
        const bool mine = (p.controller_index == controller);
        if (mine && !legacy_shroud && CreatureHasShroud(p, s)) { continue; }
        out.push_back({ 1, i });
        labels.push_back(ProtocolPTLabel(p, s) + (mine ? " (yours)" : ""));
    }
}

// Enumerate legal target-set options for a uniform-damage spell: every nonempty subset of the
// legal targets with 1..max_targets members. Bounded (capped) so a big board can't explode the menu.
static std::vector<TargetOption> EnumerateTargetSets(const std::vector<ChosenTarget>& legal,
                                                     const std::vector<std::string>& labels, int max_targets,
                                                     int min_targets = 1)
{
    // Offer every subset of size [min_targets, cap]. min_targets is the affordability FLOOR: for
    // Crackle it is the committed plan's target count (the discount it already paid for) -- picking
    // fewer would under-pay the discount, so those subsets are not offered; picking more only raises
    // the discount (a free over-pay). A plain "up to N targets" burn passes min_targets = 1.
    // min_targets == 0 (an "up to one target" trick -- Gold Rush / Scale the Heights) additionally
    // offers the EMPTY set: casting with no target is a real, rules-legal line. Every existing
    // caller passes min >= 1, so mask still starts at 1 for them -- byte-identical.
    std::vector<TargetOption> opts;
    const int n = static_cast<int>(legal.size());
    const int cap = std::max(1, std::min(max_targets, n));
    const int lo  = std::max(min_targets <= 0 ? 0 : 1, std::min(min_targets, cap));
    if (lo == 0)
    {
        TargetOption none;
        none.label = "(no target)";
        opts.push_back(std::move(none));
    }
    // At most two targets: the sets are quadratic, so list them all, in the SAME order the mask walk below
    // gives (recorded option indices stay valid). Hidden Strings targets any permanent, so a wide board runs
    // past both the 256 cap (23 permanents) and the width of the int mask (31).
    if (cap <= 2)
    {
        for (int hi = 0; hi < n; ++hi)
        {
            if (lo <= 1)
            {
                TargetOption one;
                one.targets.push_back(legal[hi]);
                one.label = labels[hi];
                opts.push_back(std::move(one));
            }
            for (int l = 0; l < hi && cap == 2; ++l)
            {
                TargetOption two;
                two.targets.push_back(legal[l]);
                two.targets.push_back(legal[hi]);
                two.label = labels[l] + " + " + labels[hi];
                opts.push_back(std::move(two));
            }
        }
        return opts;
    }
    for (int mask = 1; mask < (1 << n) && opts.size() < 256; ++mask)
    {
        int bits = std::popcount(static_cast<unsigned>(mask));
        if (bits > cap || bits < lo) { continue; }
        TargetOption o; std::string lbl;
        for (int i = 0; i < n; ++i)
        {
            if (!(mask & (1 << i))) { continue; }
            o.targets.push_back(legal[i]);
            lbl += (lbl.empty() ? "" : " + ") + labels[i];
        }
        o.label = lbl;
        opts.push_back(std::move(o));
    }
    return opts;
}

// Emit a divided-damage allocation decision. Each option carries its per-target amounts; the player
// replies one option index. `total` = the total damage to divide. Default = all to the opponent face.
// Divided-damage decision (Fiery Justice / Magma Opus): the player allocates `total` damage among
// ANY number of the legal targets, each getting >= 1, on the board via editable per-target numbers.
// The answer is one integer PER legal target (in this `legal_targets` order), 0 = not targeted, so
// there is no target-count cap (a spell that says "any number of targets" is modelled faithfully).
// `default_amounts` (aligned to legal_targets) seeds the board with the heuristic pick (all to face).
static void WriteDivideDecisionJson(std::ostream& os, const GameState& s, const std::string& source,
                                    const std::vector<ChosenTarget>& legal, const std::vector<std::string>& legal_labels,
                                    int total, const std::vector<int>& default_amounts, int decision_index,
                                    bool allow_none = false, const std::string& note_override = std::string())
{
    DecisionJson d(os, decision_index);
    d.Type("divide").Source(source).Turn(s).Int("total_damage", total).Board(s);
    // "ANY NUMBER of target creatures" (Fury's ETB): choosing NO target is legal and deals no damage, so
    // an all-zero reply is accepted too. Absent for the "any number of targets" burn spells, which
    // name the opponent's face and are cast to be aimed.
    if (allow_none) { d.Bool("allow_none", true); }
    d.Array("legal_targets", legal.size(), [&](std::size_t i)
    {
        os << "{ \"kind\": \"" << (legal[i].kind == 0 ? "player" : legal[i].kind == 2 ? "spell" : "permanent")
           << "\", \"index\": " << legal[i].index << ", \"label\": "; JsonStr(os, legal_labels[i]);
        os << ", \"default\": " << (i < default_amounts.size() ? default_amounts[i] : 0) << " }";
    });
    if (!note_override.empty()) { d.Note(note_override); }   // the en-Kor shield divide (main.cpp target chooser)
    else if (allow_none)
    {
        d.Note("reply one integer per legal target (in this order), each >= 0, summing to "
               + std::to_string(total) + " -- or ALL ZERO for no targets (no damage). Default = the "
               "engine's allocation (no targets unless an opponent-death payoff is out).");
    }
    else
    {
        d.Note("reply one integer per legal target (in this order), each >= 0 and summing to "
               + std::to_string(total) + " -- the damage assigned to each. Default = all to the opponent face.");
    }
}

// Emit a board-click target decision for a uniform-damage spell. `options` (built by the caller)
// each map a target set + label; the player replies one index. `per_target` = damage each target
// takes (Crackle 5*X, else the fixed damage). `heuristic_default` = the option matching the AI pick.
static void WriteTargetDecisionJson(std::ostream& os, const GameState& s, const std::string& source,
                                    const std::vector<ChosenTarget>& legal, const std::vector<std::string>& legal_labels,
                                    const std::vector<TargetOption>& options, int per_target,
                                    int max_targets, int heuristic_default, int decision_index,
                                    const std::string& pump_desc = "", const std::string& remove_desc = "",
                                    int min_targets = 1, bool random_damage = false,
                                    const std::string& loyalty_desc = "",
                                    const std::string& copy_desc = "",
                                    const std::string& lifegain_desc = "",
                                    bool mills_target_player = false,
                                    const std::string& choose_player_desc = "",
                                    int pull_ask_again = -1,
                                    const std::string& enchant_player_desc = "")
{
    DecisionJson d(os, decision_index);
    // Every option-list note opens with this: a reply is an index into `options`, and
    // `legal_targets[].index` is a GAME-OBJECT index (player seat / battlefield slot), not a reply
    // (a Creature Burn sweep agent read one as the other; the field names are kept for the tools).
    static const std::string kReplyOpt =
        "reply an option index (options[].index, NOT legal_targets[].index -- that is the game-object index)";
    d.Type("target").Source(source).Turn(s);
    // Shaman en-Kor's pull (step 9f): the option index of "no pull now -- ask again at this chain's next damage
    // event"; the plain no-creature option declines for the rest of the chain. The viewer shows it as a button.
    if (pull_ask_again >= 0) { d.Int("pull_ask_again", pull_ask_again); }
    // A non-empty lifegain_desc (e.g. "gains 7 life") flags this as a "TARGET PLAYER gains N life"
    // spell (Heroes' Reunion / Rest for the Weary): the legal set is the two PLAYERS, nothing is
    // damaged, and the viewer must word it as life gained, not "N damage".
    if (!lifegain_desc.empty()) { d.Str("lifegain", lifegain_desc); }
    if (mills_target_player) { d.Int("mill_cards", per_target); }
    // A non-empty choose_player_desc flags Stuffy Doll's "As this creature enters, choose a player": the
    // legal set is the two PLAYERS, it is a CHOICE (not a target) and nothing is damaged now.
    if (!choose_player_desc.empty()) { d.Str("choose_player", choose_player_desc); }
    // A non-empty enchant_player_desc flags an "Enchant player" Aura's target (Curses, 2026-12-24): the legal set
    // is PLAYERS only (the opponent, 2HG's second head as {player, 2}, you); nothing is damaged now.
    if (!enchant_player_desc.empty()) { d.Str("enchant_player", enchant_player_desc); }
    // A non-empty loyalty_desc (e.g. "turned into a green 3/3 Elk with no abilities") flags this as
    // a PLANESWALKER LOYALTY ability's target: no damage number, and the legal set is whatever that
    // ability's printed restriction allows (artifacts and lands included), so the viewer must not
    // word it as "N damage" or assume the opponent's face is in the set.
    if (!loyalty_desc.empty()) { d.Str("loyalty", loyalty_desc); }
    // A non-empty copy_desc flags this as Sakashima's Protege's enter-as-a-copy choice: the
    // legal set is this-turn ENTRANTS (any permanent, either side), the "(no target)" option is
    // DECLINE (enter as printed), and no damage is dealt.
    if (!copy_desc.empty())   { d.Str("copy", copy_desc); }
    // A non-empty pump_desc (e.g. "+4/+4") flags this as an own-creature pump rather than damage, so
    // the viewer shows "gets +4/+4" and highlights your creatures instead of "N damage".
    if (!pump_desc.empty())   { d.Str("pump", pump_desc); }
    // A non-empty remove_desc (e.g. "exiled ...") flags this as a creature-removal target (Swords),
    // so the viewer highlights the OPPONENT's creatures and shows the removal wording, not "N damage".
    if (!remove_desc.empty()) { d.Str("remove", remove_desc); }
    // Soulfire Eruption: each target takes a RANDOM exiled card's mana value (not a fixed number), so
    // per_target_damage is meaningless -- the viewer shows "a random card's mana value each" instead.
    if (random_damage)        { d.Bool("random_damage", true); }
    // These three deliberately share one output line (historic layout) -- emitted raw. A LOYALTY-style
    // prompt (a planeswalker ability, or a Voracious Hydra fight that rides the same board-click chooser)
    // deals no fixed per-target damage, so it carries no `per_target_damage` at all: a literal 0 there
    // read as "this deals 0 damage" (Hydras sweep, seed 50002 T4). The viewer words those prompts from
    // `loyalty` and never reads the number.
    if (!loyalty_desc.empty() || mills_target_player || !choose_player_desc.empty() || !enchant_player_desc.empty())
    { os << "  \"max_targets\": " << max_targets << ", \"min_targets\": " << min_targets << ",\n"; }
    else
    {
        os << "  \"per_target_damage\": " << per_target << ", \"max_targets\": " << max_targets
           << ", \"min_targets\": " << min_targets << ",\n";
    }
    d.Board(s);
    d.Array("legal_targets", legal.size(), [&](std::size_t i)
    {
        os << "{ \"kind\": \"" << (legal[i].kind == 0 ? "player" : legal[i].kind == 2 ? "spell" : "permanent")
           << "\", \"index\": " << legal[i].index << ", \"label\": "; JsonStr(os, legal_labels[i]); os << " }";
    });
    d.HeuristicDefault(heuristic_default);
    d.Array("options", options.size(), [&](std::size_t oi)
    {
        os << "{ \"index\": " << oi << ", \"label\": "; JsonStr(os, options[oi].label);
        os << ", \"targets\": [";
        for (size_t ti = 0; ti < options[oi].targets.size(); ++ti)
        { if (ti) os << ", "; os << "{ \"kind\": \"" << (options[oi].targets[ti].kind == 0 ? "player" : options[oi].targets[ti].kind == 2 ? "spell"
                                                          : options[oi].targets[ti].kind == dmgrx::kPullAskAgainKind ? "ask_again" : "permanent")
                                  << "\", \"index\": " << options[oi].targets[ti].index << " }"; }
        os << "] }";
    });
    // Worded as "this ability", not "this loyalty ability": the same board-click chooser serves a
    // triggered ability's target too (Heliod, Sun-Crowned's "put a +1/+1 counter on target creature
    // or enchantment you control" -- the 5d sweep read the old wording as a mislabel, gi=14).
    // "TARGET PLAYER gains N life": its own wording. It used to fall through to the burn template
    // ("Each chosen target takes 7 damage ... (face)") -- the GUI words it from `lifegain`, but the
    // claude-play note misled sweep agents (SelesnyaLifegain v2 sweep, 8 of 16 agents, 2026-10-22).
    // `per_target_damage` still carries the amount for the historic layout; nothing is damaged.
    if (pull_ask_again >= 0)
    { d.Note(kReplyOpt + " -- the creatures whose damage from this event's source is dealt to " + source
             + " instead, one pull (and its mana) per creature. The (no target) option declines for the REST OF THIS "
             "DAMAGE CHAIN (this event and every event its triggers cause -- a Guilty Conscience loop is one chain); "
             "option " + std::to_string(pull_ask_again) + " declines only now and asks again at the chain's next "
             "event that damages a creature. Default = the AI's pick."); }
    else if (!enchant_player_desc.empty())
    { d.Note(kReplyOpt + " -- the PLAYER this Aura " + enchant_player_desc + " (a target; no damage is dealt now). "
             "Default = the AI's pick (heuristic_default)."); }
    else if (!choose_player_desc.empty())
    { d.Note(kReplyOpt + " -- the PLAYER " + choose_player_desc + " (a choice, not a target; "
             "no damage is dealt now). Default = the AI's pick (heuristic_default)."); }
    else if (!lifegain_desc.empty())
    { d.Note(kReplyOpt + " -- the PLAYER who " + lifegain_desc + " (no damage is dealt). "
             "Default = the AI's pick (heuristic_default)."); }
    else if (mills_target_player)
    { d.Note(kReplyOpt + " -- the chosen player mills " + std::to_string(per_target)
             + " cards (no damage is dealt). Default = the AI's pick (heuristic_default)."); }
    else if (!loyalty_desc.empty())
    { d.Note(kReplyOpt + " -- the permanent this ability (" + source + ") targets. It is "
             + loyalty_desc + ". Default = the AI's pick."); }
    else if (!pump_desc.empty())
    { d.Note(kReplyOpt + ". The chosen creature gets " + pump_desc
             + ". Default = the AI's pick (best attacker)."); }
    else if (source == "Sink into Stupor")
    { d.Note(kReplyOpt + " -- return the chosen spell on the stack or opponent nonland permanent to its owner's hand. Every legal target is offered."); }
    else if (!remove_desc.empty())
    { d.Note(kReplyOpt + ". The chosen "
             + (remove_desc.rfind("returned to its owner's hand", 0) == 0 ? "permanent" : "creature")
             + " is " + remove_desc
             + ". Only legal targets are listed. Default = the AI's pick."); }
    else if (random_damage)
    // The reply is NOT an option index: soulfire_chooser reads ONE 0/1 flag per legal_targets entry
    // (the capped option list cannot hold a wide set). The note used to say "reply an option index",
    // and a reader that sent heuristic_default as every flag targeted everything, its own side too.
    { d.Note("reply ONE 0/1 flag per legal_targets entry, in order (1 = target it; the frame repeats "
             "until all " + std::to_string(legal.size()) + " are in). Each chosen target is dealt a "
             "RANDOM exiled card's mana value (assigned positionally, not steerable); pick "
             + std::to_string(min_targets) + "-" + std::to_string(max_targets) + " targets. The options "
             "list only illustrates sets; options[heuristic_default] is the AI's pick."); }
    else if (!copy_desc.empty())
    { d.Note(kReplyOpt + ". This creature may enter as a copy of a listed permanent; "
             "pick the (no target) option to decline. Default = the AI's pick."); }
    // SEARING BLAZE (Targeting::Multi) asks its two targets as two frames (PrepareFixedBurnPin's
    // g_paired_burn_stage). The generic note below claimed "Default = the AI's pick (face)" while the
    // default was the menu plan's collapsed pin -- often YOUR face and YOUR creature (Creature Burn
    // sweep, seed 50009 gi 8). The default is now HumanPairedBurnDefault's, and the note says so.
    else if (g_paired_burn_stage == 1)
    { d.Note(kReplyOpt + ". " + source + ", target 1 of 2: the player or planeswalker, dealt "
             + std::to_string(per_target) + " damage. The creature (one that player, or that planeswalker's "
             "controller, controls) is asked next and takes the same damage. Default = an opponent-side "
             "target (the opponent's face first), the side the search aims at."); }
    else if (g_paired_burn_stage == 2)
    { d.Note(kReplyOpt + ". " + source + ", target 2 of 2: the creature, dealt " + std::to_string(per_target)
             + " damage; only creatures controlled by the player chosen first (or that planeswalker's "
             "controller) are listed. Default = the one with the most toughness left."); }
    // A non-damage target (Thoughtseize / Hymn / Consuming Vapors' player, a destroy spell's creature): no
    // damage line -- "takes 0 damage" misdescribed them (Black Drain sweep).
    else if (per_target <= 0)
    { d.Note(kReplyOpt + ". Choose the target(s) for " + source + " (up to " + std::to_string(max_targets)
             + "). Default = the AI's pick."); }
    else
    { d.Note(kReplyOpt + ". Each chosen target takes " + std::to_string(per_target)
             + " damage (up to " + std::to_string(max_targets) + " target(s)). Default = the AI's pick (face)."); }
}

// Emit a Karoo bounce-land return decision: which of the controller's lands goes back to hand.
// `legal` are battlefield indices; each option carries that index (so the GUI can highlight the
// permanent on the board) plus the land's name/tap state. `heuristic_default` indexes into `legal`.
static void WriteBounceDecisionJson(std::ostream& os, const GameState& s, const std::string& source,
                                    const std::vector<int>& legal, int heuristic_default, int decision_index,
                                    bool sacrifice = false, bool allow_decline = false)
{
    DecisionJson d(os, decision_index);
    const bool legend_keep = source.rfind("Legend rule: ", 0) == 0;
    const bool ring_bearer = source.rfind("Ring bearer: ", 0) == 0;
    // Global Ruin's per-type KEEP ("Keep a <Type> (<card>)"; ResolveGlobalRuin's GlobalRuinHumanKeep): the same
    // mandatory board chooser, the inverse verb -- the clicked land STAYS, every land kept for no type is sacrificed.
    const bool keep_land = source.rfind("Keep a ", 0) == 0;
    // A `sacrifice` variant reuses the identical board-land picker as the Karoo bounce, but the land
    // goes to the graveyard (Shard Volley's additional cost) and the viewer says "sacrifice".
    d.Type(keep_land ? "keep_land" : legend_keep ? "legend_keep" : (sacrifice ? "sacrifice" : "bounce"))
     .Source(source).Turn(s)
     .Board(s).HeuristicDefault(heuristic_default);
    // MACHINE-READABLE decline flag. This used to live only in the prose `note` below, which the
    // play viewer does not parse -- so Surtland Flinger's "you MAY sacrifice another creature"
    // rendered as a bare board-click picker with no way to say "none", and a human was FORCED to
    // fling. (The search could always decline via Plan::fling_victim_choice = -2, and the
    // --choices path accepts -1; it was only the GUI that had no route.) The viewer gates its
    // Decline button on this field, so the mandatory consumers -- Shard Volley's land-sac
    // additional cost, Natural Order, Mycoloth devour -- keep showing no decline, as they must.
    d.Bool("allow_decline", allow_decline);
    if (ring_bearer) { d.Str("role", "ring_bearer"); }
    // MULTI-VICTIM DISCLOSURE. When this sacrifice is one body of a BURST, say so: `pick_total` is
    // how many the activation eats in all and `pick_index` is which one this prompt decides. The
    // viewer uses them to open ONE multi-select ("pick 2") over the candidates instead of a run of
    // prompts that never states the total -- the shape that let Shroofus Sproutsire die unasked
    // (see SacBurstDisclosure in GameLogger.h for the report). Emitted only for a real burst, so
    // every ordinary single sacrifice serialises byte-identically and no saved reference moves.
    if (sacrifice && !legend_keep && !keep_land && g_sac_burst_disclosure.total > 1)
    {
        d.Int("pick_index", g_sac_burst_disclosure.index)
         .Int("pick_total", g_sac_burst_disclosure.total);
        // The engine's whole default for the bodies still owed, as option indices (see
        // SacBurstDisclosure::preferred). Absent when the site picks one victim at a time.
        if (const std::vector<int>* pref = g_sac_burst_disclosure.preferred)
        {
            std::vector<int> opt;
            for (int bi : *pref)
            {
                const auto it = std::find(legal.begin(), legal.end(), bi);
                if (it != legal.end()) { opt.push_back(static_cast<int>(it - legal.begin())); }
            }
            d.Array("burst_default", opt.size(), [&](std::size_t i) { os << opt[i]; });
        }
    }
    d.Array("options", legal.size(), [&](std::size_t i)
    {
        const Permanent& p = s.battlefield[legal[i]];
        os << "{ \"index\": " << i << ", \"perm_index\": " << legal[i] << ", \"tapped\": "
           << (p.tapped ? "true" : "false") << ", \"name\": "; JsonStr(os, p.card.m_name.str());
        os << ", \"label\": "; JsonStr(os, p.card.m_name.str());
        // A BURST's victims are told apart by the viewer when it replays picks 2..N onto the frames that
        // follow: same-name bodies are NOT fungible when some are summoning sick (Shadowborn s4 gi3 T4: the
        // name-only replay sacrificed the three attack-ready Apostles the USER had kept). `num` is the stable
        // card number (0 for tokens), `sick` the board's flag. Burst prompts only, like pick_total.
        if (sacrifice && !legend_keep && !keep_land && g_sac_burst_disclosure.total > 1)
        {
            bool sick = false;
            if ((p.card.IsCreature() || p.is_animated) && p.entered_this_turn)
            {
                Permanent q = p;
                q.tapped = false;
                q.temp_attack_despite_defender = true;   // sickness only, not defender
                sick = !CanAttackFull(q, s.battlefield, p.controller_index);
            }
            os << ", \"num\": " << p.card.m_number << ", \"sick\": " << (sick ? "true" : "false");
        }
        if (legend_keep)
        {
            os << ", \"card_num\": " << p.card.m_number << ", \"loyalty\": " << p.loyalty
               << ", \"can_activate\": " << (!p.loyalty_activated_this_turn ? "true" : "false");
            // Every legend (Boars I5b item 4), not just Chandra: what tells the copies apart, so the player can
            // see what each keep buys -- summoning sickness, combat, counters, attachments, end-step riders.
            int plus = 0, minus = 0;
            for (const Counter& c : p.counters)
            {
                if (c.type == Counter::Type::PlusOnePlusOne) { plus += c.count; }
                else if (c.type == Counter::Type::MinusOneMinusOne) { minus += c.count; }
            }
            bool sick = false;
            if ((p.card.IsCreature() || p.is_animated) && p.entered_this_turn)
            {
                Permanent q = p;
                q.tapped = false;
                q.temp_attack_despite_defender = true;   // sickness only, not defender
                sick = !CanAttackFull(q, s.battlefield, p.controller_index);
            }
            std::vector<std::string> attached;
            for (const Permanent& e : s.battlefield)
            {
                if (e.equipped_to == p.card.m_number || e.aura_attached_to == p.card.m_number)
                { attached.push_back(e.card.m_name.str()); }
            }
            os << ", \"is_creature\": " << (p.card.IsCreature() ? "true" : "false")
               << ", \"sick\": " << (sick ? "true" : "false")
               // declared this turn (the attack count, kept only for an attack-count deck) OR attacking in this
               // turn's combat -- incl. a body put onto the battlefield attacking (Boars 5d sweep, seed 97007)
               << ", \"attacked\": " << (p.AttacksThisTurn() != 0 || PlayCombatShownAttacking(s, p) ? "true" : "false")
               << ", \"plus_counters\": " << plus << ", \"minus_counters\": " << minus
               << ", \"damage\": " << p.damage
               << ", \"returns_at_end\": " << (p.return_at_end_step ? "true" : "false")
               << ", \"attached\": [";
            for (std::size_t k = 0; k < attached.size(); ++k) { if (k) { os << ", "; } JsonStr(os, attached[k]); }
            os << "]";
        }
        os << " }";
    });
    // Noun derived from the actual options: this writer is shared by the Karoo bounce (lands),
    // Shard Volley's land sacrifice AND the creature-sac-outlet victim picker (Carrion Feeder /
    // Bloodthrone) -- the hardcoded "land" wording on a creature list was flagged by three
    // independent 5d sweep agents (Melira Pod, 2026-09-04).
    std::string noun = "permanent";
    if (!legal.empty())
    {
        bool all_land = true, all_creature = true;
        for (int li : legal)
        {
            const Card& c = s.battlefield[li].card;
            all_land     = all_land && c.IsLand();
            all_creature = all_creature && c.IsCreature();
        }
        if (all_land) { noun = "land"; } else if (all_creature) { noun = "creature"; }
    }
    if (keep_land)
    {
        d.Note("reply an option index -- KEEP that land as your land of this basic type (a land may be kept for "
               "several types). Every land you keep for no type is sacrificed; an untapped one is first tapped for "
               "mana, which floats until the phase ends. Default = the AI's pick.");
        return;
    }
    if (ring_bearer)
    {
        d.Note("Choose a creature you control as your Ring-bearer. It becomes legendary; the Ring keeps its abilities when you choose a new bearer.");
        return;
    }
    else if (legend_keep)
    {
        // The group's name as the source says it ("Legend rule: choose <name> to keep") -- every legend, not just
        // Chandra (Boars I5b item 4).
        std::string who = source.substr(std::string("Legend rule: ").size());
        if (who.rfind("choose ", 0) == 0) { who = who.substr(7); }
        const std::size_t tail = who.rfind(" to keep");
        if (tail != std::string::npos) { who = who.substr(0, tail); }
        d.Note("reply an option index -- keep that " + who + "; the other copies go to the graveyard (a creature "
               "put there this way dies). Default = the AI's pick.");
        return;
    }
    d.Note(std::string("reply an option index -- the ") + noun + " to "
           + (sacrifice ? "sacrifice" : "return to your hand") + ". Default = the AI's pick."
           // Karoo tap-in-response: say what happens to an untapped land, so the human knows
           // returning it does not cost this phase's mana. The apply's own predicate
           // (KarooFloatModelled: the autonomous lever, or human play under the 2026-10-08 rule).
           + ((!sacrifice && noun == "land" && KarooFloatModelled())
              ? " An UNTAPPED land you return is first tapped for mana in response (it floats until"
                " the phase ends), unless tapping it has a cost or side effect (pain, energy, a"
                " depletion counter) or its mana is spend-restricted."
              : "")
           + (allow_decline
              ? " This one is OPTIONAL (\"you MAY sacrifice another creature\") -- reply -1 to"
                " DECLINE and keep the creature."
              : ""));
}

// Felidar flicker decision (PUT path only -- a cast variant carries the searched target): the
// player picks WHICH own permanent Felidar exiles-and-returns, or declines ("you may"). Options
// are the controller's other permanents; a tapped Birthing Pod / land returns UNTAPPED, a
// persisted Finks returns clean, a flickered Reveillark fires its LTB on the exile half.
static void WriteFlickerDecisionJson(std::ostream& os, const GameState& s, const std::string& source,
                                     const std::vector<int>& legal, int heuristic_default,
                                     int decision_index)
{
    DecisionJson d(os, decision_index);
    const bool lens = source == "Extraplanar Lens";
    const bool champion = source == "Wanderwine Prophets champion";
    d.Type(champion ? "champion" : "flicker").Source(source).Turn(s)
     .Board(s).HeuristicDefault(heuristic_default);
    // Every `flicker` decision may be declined (-1: Felidar's "you may", the Lens's "you may", the end-step blinkers'
    // "up to one" / "you may"), so the GUI must ask even with ONE option (ONE_OPTION_AUTO exempts optional:true).
    if (!champion) { d.Bool("optional", true); }
    d.Array("options", legal.size(), [&](std::size_t i)
    {
        const Permanent& p = s.battlefield[legal[i]];
        os << "{ \"index\": " << i << ", \"perm_index\": " << legal[i] << ", \"tapped\": "
           << (p.tapped ? "true" : "false") << ", \"name\": "; JsonStr(os, p.card.m_name.str());
        os << ", \"label\": "; JsonStr(os, p.card.m_name.str()); os << " }";
    });
    if (lens)
    { d.Note("reply a land option index to exile and imprint on this Lens, or -1 to decline. "
             "The Lens adds mana only for lands with that exact name. Default = the searched pick."); }
    else if (champion)
    { d.Note("reply a Merfolk option index to exile under this Prophets until it leaves, or -1 to sacrifice Prophets instead. A token ceases to exist on exile."); }
    else
    { d.Note("reply an option index -- the permanent to exile and return (it re-enters untapped and "
             "fresh; its ETB/LTB triggers fire; a token ceases to exist), or -1 to decline the flicker. "
             "Default = the AI's pick."); }
}

// MORPH -- turn face up at the OPPONENT'S END STEP (the `face_up` decision, SpellEffects.h
// PerformOpponentEndStepFaceUp): options = our face-down permanents whose morph / megamorph cost the mana we
// left untapped can pay now (the REAL name -- the owner sees the card, CR 708.5 -- and the cost). Reply an
// option index to flip it (re-asked after each flip), or -1 = done. Default = 0 (the provider's
// EotFaceUpOrder front: the autonomous playout flips every payable one in this order).
static void WriteFaceUpDecisionJson(std::ostream& os, const GameState& s, const std::vector<int>& face_down_idx,
                                    const std::vector<std::string>& costs, int decision_index)
{
    DecisionJson d(os, decision_index);
    d.Type("face_up").Source("Opponent's end step").Turn(s)
     .Board(s).HeuristicDefault(face_down_idx.empty() ? -1 : 0);
    d.Array("options", face_down_idx.size(), [&](std::size_t i)
    {
        const Permanent& p = s.battlefield[static_cast<std::size_t>(face_down_idx[i])];
        const CardDefinition* real = FaceDownRealDef(p);
        const std::string nm = real != nullptr ? real->card.m_name.str() : p.card.m_name.str();
        os << "{ \"index\": " << i << ", \"perm_index\": " << face_down_idx[i] << ", \"name\": "; JsonStr(os, nm);
        os << ", \"cost\": "; JsonStr(os, i < costs.size() ? costs[i] : std::string());
        os << ", \"megamorph\": " << (real != nullptr && real->params.megamorph_cost ? "true" : "false");
        os << ", \"label\": "; JsonStr(os, nm + " (" + (i < costs.size() ? costs[i] : std::string()) + ")"); os << " }";
    });
    d.Note("reply an option index to pay that face-down creature's morph cost from your untapped mana and turn it "
           "face up now (a Firecat turned up here missed this end step's sacrifice trigger and survives into your "
           "turn), or -1 = done. Asked again after each flip. Default = the AI's order.");
}

// INCANDESCENT SOULSTOKE at the OPPONENT'S END STEP (the `eot_put` decision, SpellEffects.h
// PerformOpponentEndStepEotPutsHuman; agent F 2026-11-14): `options` = the distinct Elemental creature card names in
// hand the untapped source can put now ({1}{R} payable from the mana left untapped). Reply an option index to
// activate it (re-asked while another untapped source remains), or -1 = put nothing. Default = 0 (the provider's
// EotPutOrder front).
static void WriteEotPutDecisionJson(std::ostream& os, const GameState& s, int source_idx,
                                    const std::vector<std::string>& names, int decision_index)
{
    DecisionJson d(os, decision_index);
    const std::string src = (source_idx >= 0 && source_idx < static_cast<int>(s.battlefield.size()))
        ? s.battlefield[static_cast<std::size_t>(source_idx)].card.m_name.str() : std::string("Incandescent Soulstoke");
    d.Type("eot_put").Source(src + " (opponent's end step)").Turn(s)
     .Board(s).HeuristicDefault(names.empty() ? -1 : 0).Int("source_perm_index", source_idx);
    d.Array("options", names.size(), [&](std::size_t i)
    {
        os << "{ \"index\": " << i << ", \"name\": "; JsonStr(os, names[i]);
        os << ", \"label\": "; JsonStr(os, "put " + names[i]); os << " }";
    });
    d.Note("reply an option index to pay {1}{R} from your untapped mana, tap the source and put that Elemental creature "
           "card from your hand onto the battlefield now (it survives into your turn and attacks then; it is sacrificed "
           "at the beginning of YOUR next end step), or -1 = put nothing. Asked again while another untapped source "
           "remains. Default = the AI's order.");
}

// Kitesail Larcenist `treasurify` decision: for ONE player's side, the human picks WHICH artifact or
// creature that player controls becomes a Treasure artifact (loses every other type and ability), or
// -1 for none ("up to one"). Fired for the OPPONENT side always, and for the own side on an Aether
// Vial put or the "choose on resolution" cast variant (a normal cast variant already carried the own
// pick). Options are every legal target on that side -- nothing narrowed.
static void WriteTreasurifyDecisionJson(std::ostream& os, const GameState& s, const std::string& source,
                                        int side_player, const std::vector<int>& legal,
                                        int heuristic_default, int decision_index)
{
    const bool yours = side_player == s.active_player_index;
    DecisionJson d(os, decision_index);
    d.Type("treasurify").Source(source).Turn(s)
     .Board(s).HeuristicDefault(heuristic_default);
    d.Str("side", yours ? "yours" : "opponent");
    d.Array("options", legal.size(), [&](std::size_t i)
    {
        const Permanent& p = s.battlefield[legal[i]];
        os << "{ \"index\": " << i << ", \"perm_index\": " << legal[i] << ", \"tapped\": "
           << (p.tapped ? "true" : "false") << ", \"name\": "; JsonStr(os, p.card.m_name.str());
        os << ", \"label\": ";
        JsonStr(os, (yours ? std::string("your ") : std::string("opponent's ")) + p.card.m_name.str());
        os << " }";
    });
    d.Note(std::string("reply an option index -- the ") + (yours ? "permanent of YOURS" : "OPPONENT's permanent")
           + " that becomes a Treasure artifact ({T}, sacrifice: one mana of any colour; it loses every"
             " other card type and ability -- a converted Vial stops being a Vial, a converted Pirate"
             " stops being a creature), or -1 for none (\"up to one\"). Default = the AI's pick.");
}

// A divide reply that does not sum to the total is replaced by the engine's allocation (the shield, Fury and
// divided-damage prompts). Say so on stderr: silently, a mistyped human / claude-play allocation became a different
// play with nothing to show it (Stuffy Doll claude-play sweep 2026-11-20, seed 930005).
static void WarnDivideFallback(const std::string& card, int sum, int total)
{
    std::cerr << "[claude-play] WARNING: the " << card << " divide reply sums to " << sum << ", not " << total
              << "; the engine's allocation was used instead\n";
}

// ETB-dig decision (Acclaimed Contender): the player picks WHICH examined card enters hand (or
// declines). Emits the examined cards as image options with a `legal` flag (only legal candidates
// are takeable); the reply is the examined index to take, or -1 to take nothing.
static void WriteDigDecisionJson(std::ostream& os, const GameState& s, const std::string& source,
                                 const std::vector<Card>& examined, const std::vector<int>& legal,
                                 int heuristic_default, int decision_index,
                                 const SearchDefaultInfo* sdi = nullptr)
{
    std::vector<bool> is_legal(examined.size(), false);
    for (int li : legal) { if (li >= 0 && li < static_cast<int>(examined.size())) { is_legal[li] = true; } }
    DecisionJson d(os, decision_index);
    d.Type("dig").Source(source).Turn(s).Board(s).HeuristicDefault(heuristic_default);
    WriteSearchDefaultJson(d, os, sdi);
    // The ROLE of a bare-name site (DigRoleScope, core/GameLogger.h): what the frame asks when the source alone
    // cannot say. Absent for every tagged source, so those frames are byte-identical to before.
    const std::string role = g_play_dig_role != nullptr ? std::string(g_play_dig_role) : std::string();
    if (!role.empty()) { d.Str("role", role); }
    d.Array("examined", examined.size(), [&](std::size_t i)
    {
        os << "{ \"index\": " << i << ", \"legal\": " << (is_legal[i] ? "true" : "false")
           << ", \"name\": "; JsonStr(os, examined[i].m_name.str());
        // The trigger-order prompt's per-entry label (host + amount; dmgrx::t_viewer_dig_labels), absent elsewhere.
        if (dmgrx::t_viewer_dig_labels != nullptr && i < dmgrx::t_viewer_dig_labels->size())
        { os << ", \"label\": "; JsonStr(os, (*dmgrx::t_viewer_dig_labels)[i]); }
        os << " }";
    });
    // The shared dig chooser serves two destinations: ETB digs put the pick INTO HAND
    // (Acclaimed Contender), the Skyhunter attack-dig and the Turntimber "(put)" look put it
    // ONTO THE BATTLEFIELD (Skyhunter's attach follows as its own attach_host decision). Say
    // the right one -- the 5d sweep flagged the fixed into-hand wording as contradicting
    // Skyhunter's oracle text.
    if (source.find("Surgical Extraction (target card in a graveyard)") == 0)
    {
        d.Note("reply an examined index to target that card in a graveyard. The target is mandatory; "
               "-1 takes the AI's pick. Afterward, choose which same-name cards to exile from each zone.");
    }
    else if (source.find("(take up to 1)") != std::string::npos)
    {
        // Ancient Stirrings' "may" is a real choice: the human chooser clears the pick on -1.
        d.Note("reply an examined index to put that card into your hand, or -1 to take nothing. "
               "The other cards go to the bottom of your library.");
    }
    else if (source.find("(take ") != std::string::npos)
    {
        d.Note("reply an examined index to put that card into your hand. This pick is mandatory; "
               "-1 takes the AI's pick. The other cards go to the bottom of your library.");
    }
    else if (source.find("(hideaway)") != std::string::npos)
    {
        // Mosswort Bridge's hideaway (SpellEffects.h PerformHideaway): the pick is EXILED face down under the land, not
        // put into hand, and the choice is mandatory.
        d.Note("reply an examined index to EXILE that card face down under the land (you may play it free later "
               "with {G},{T} once creatures you control have total power 10 or more); the rest go to the bottom "
               "in a random order. Mandatory: -1 takes the AI's pick.");
    }
    else if (source == "Archive Trap (opponent fetch)")
    {
        d.Note("reply 0 to cast Archive Trap for {0} now, during the opponent's turn, or -1 to hold it. "
               "The AI casts it by default.");
    }
    else if (source.find("(attack dig)") != std::string::npos || role == "attack_dig")
    {
        d.Note("reply an examined index to put that card onto the battlefield (attaching is the "
               "next decision), or -1 to take nothing. Default = the AI's pick.");
    }
    else if (source.find("(kinship reveal)") != std::string::npos)
    { d.Note("reply 0 to reveal the matching top card, then choose whether to play it for free; -1 leaves it unrevealed on top."); }
    else if (source.find("(Merfolk cast pay {1})") != std::string::npos)
    {
        // Emperor Mihail II reuses the dig menu for a yes/no trigger payment.
        // The examined card is the Merfolk spell that caused the trigger; it never moves zones.
        d.Note("reply 0 to pay {1} and create a 1/1 blue Merfolk token, or -1 to decline. "
               "The examined card is the spell you cast, not a card moving to your hand. "
               "Default = the search's pay choice.");
    }
    else if (source.find("aura swap") != std::string::npos)
    {
        // Arcanum Wings' in-combat swap reuses this modal (Bruna sweep H): the pick goes ONTO THE
        // BATTLEFIELD attached to the Wings' host and the Wings returns to HAND -- not "into your
        // hand" as the generic dig note said.
        d.Note("reply a hand index to swap that Aura onto the battlefield attached to the Wings' host "
               "(Arcanum Wings returns to your hand; the {2}{U} is paid now), or -1 for no swap. "
               "Default = the AI's pick (the damage-max Aura).");
    }
    else if (source.find("(put)") != std::string::npos)
    {
        d.Note("reply an examined index to put that card onto the battlefield, or -1 to put "
               "nothing; the rest go to the bottom. Default = the AI's pick.");
    }
    else if (source.find("(land onto the battlefield tapped)") != std::string::npos)
    {
        // Ignis Scientia's ETB dig (etb_dig_put_land_tapped; SpellEffects.cpp PerformEtbDig labels the source):
        // the taken land goes ONTO THE BATTLEFIELD TAPPED, not into the hand the generic note promised (Last
        // Stand claude-play sweep, seed 52004 gi4). Note text only.
        d.Note("reply an examined index to put that land onto the battlefield TAPPED (not into your hand), or -1 "
               "to put nothing; the rest go to the bottom in a random order. Default = the AI's pick.");
    }
    else if (source.find("(ripple reveal)") != std::string::npos)
    {
        // RIPPLE (Thrumming Stone; Shadowborn INT-3) reuses this modal: the one examined card is the SPELL
        // whose ripple trigger is resolving (the top cards are not seen before deciding). Asked once per
        // trigger at its resolution (SpellEffects.h RippleRevealDecision, every ripple site); WHICH revealed
        // same-name cards to cast is the next decision (`free_cast`, re-asked after each cast).
        d.Note("reply 0 to reveal the top four cards of your library (you may then cast any with the same "
               "name for free; the rest go to the bottom in the order revealed), or -1 not to reveal "
               "(nothing moves). Default = the AI's pick.");
    }
    else if (source.find("(galadriel reveal)") != std::string::npos)
    {
        // Galadriel of Lothlorien's scry trigger (SpellEffects.h FireScryWatchers) reuses this modal:
        // the one examined card is the library TOP, a land, and taking it reveals it and puts it onto
        // the battlefield tapped (its own enter scry then chains). Asked only when the top is a land.
        d.Note("reply 0 to reveal the top card and put that land onto the battlefield tapped (its own "
               "enter trigger -- a scry -- triggers Galadriel again), or -1 not to reveal (the land "
               "stays on top). Default = reveal.");
    }
    else if (source.find("(look-top land)") != std::string::npos)
    {
        // Risen Reef's enter watcher (SpellEffects.h ResolveOneLookTop) reuses this modal: the one
        // examined card is the library TOP, a land. Asked only when the top IS a land (a nonland goes
        // to hand -- no choice). 0 = onto the battlefield tapped (a landfall now, not a land drop),
        // -1 = into your hand (it can be your land drop).
        d.Note("reply 0 to put the top card -- a land -- onto the battlefield TAPPED (landfall triggers; "
               "it is not your land drop), or -1 to put it into your HAND instead (you may then play it "
               "as your land drop). Default = the AI's pick.");
    }
    else if (source.find("(may destroy)") != std::string::npos)
    {
        // Foundation Breaker's optional ETB (SpellEffects.h ResolveEtbDestroyOptional) reuses this
        // modal: `examined` = every legal artifact or enchantment on the battlefield, BOTH sides (yours
        // included -- the board-click `target` shape has no decline, this one does).
        d.Note("reply an examined index to DESTROY that artifact or enchantment (yours or the "
               "opponent's -- check whose before you pick), or -1 to destroy nothing (\"you may\"). "
               "Default = the AI's pick (an opponent's, else nothing).");
    }
    else if (source.find("(champion)") != std::string::npos)
    {
        // CHAMPION (SpellEffects.h ResolveChampionEtb; Nova Chaser): `examined` = every other permanent
        // you control with the champion subtype (a Mimic that chose it and tokens included).
        d.Note("reply an examined index to EXILE (champion) that permanent -- it returns to the battlefield "
               "as a new object when the champion leaves -- or -1 to exile nothing, which SACRIFICES the "
               "champion. Default = the AI's pick.");
    }
    else if (source.find("(may exile until leaves)") != std::string::npos)
    {
        // Fiend Hunter / Leonin Relic-Warder's ETB (SpellEffects.h ResolveEtbExileNonlandUntilLeaves, optional):
        // `examined` = every legal target on EITHER side (another creature / an artifact or enchantment).
        d.Note("reply an examined index to EXILE that permanent until the source leaves the battlefield (it then "
               "returns under its owner's control as a new object; a token exiled ceases to exist), or -1 to exile "
               "nothing (\"you may\"). Default = the AI's pick.");
    }
    else if (source.find("(may exile)") != std::string::npos)
    {
        // Skyclave Apparition's ETB (SpellEffects.h ResolveEtbExileUpToOne): `examined` = every legal
        // target -- a nonland, nontoken permanent the opponent controls with MV <= 4. "Up to one".
        d.Note("reply an examined index to EXILE that permanent (the opponent's), or -1 to exile nothing "
               "(\"up to one\"). When the Apparition later leaves the battlefield, the exiled card's owner "
               "creates an X/X Illusion (X = its mana value). Default = the AI's pick (the largest).");
    }
    else if (source.find("(may destroy nonbasic land)") != std::string::npos)
    {
        // White Orchid Phantom's ETB (SpellEffects.h ResolveEtbDestroyNonbasicLandOptional): `examined`
        // = every nonbasic land on the battlefield, BOTH sides (yours included). "Up to one".
        d.Note("reply an examined index to DESTROY that nonbasic land (yours or the opponent's -- check "
               "whose before you pick; its controller may then search for a basic land, which enters "
               "tapped -- you are asked separately if it is yours), or -1 to destroy nothing. Default = "
               "the AI's pick (an opponent's, else nothing).");
    }
    else if (source.find("(end-step trigger order)") != std::string::npos)
    {
        // Every beginning-of-end-step trigger the player controls (core/EndStepHuman.h PerformEndStepHuman; Flicker
        // items 10/15, generalised 2026-12-20): blinks, Venser's returns, self-sacrifices, unearth, delayed sacrifices /
        // returns, Berserk, tokens, Pyrohemia, Manabond, Abiding Grace, Reaper, Sire, Reclamation go on the stack together
        // (CR 603.3b), every target and mode already chosen. examined = one entry per still-unplaced trigger (its source
        // or the card it moves; `label` says what it does); asked repeatedly UP FRONT, before any resolves. Mandatory.
        d.Note("order the end-step triggers: reply the examined index of the trigger that resolves NEXT (each label says "
               "what it does; every target was chosen already). A trigger whose target is gone, or left the battlefield "
               "and came back as a new object, does nothing; an 'if' condition (Pyrohemia's 'no creatures', Ocelot "
               "Pride's 'gained life') is checked again as it resolves. You are asked again until the rest are "
               "interchangeable. Nothing has resolved yet. -1 = the AI's order for the rest (the engine's fixed end-step "
               "order). Default = the AI's order.");
    }
    else if (source.find("(reflection order)") != std::string::npos)
    {
        // Step 9f (dmgrx::OrderSimultaneousTriggers): one damage event raised several triggers whose ORDER can change
        // the outcome. examined = the source of each still-unplaced trigger (a reflector by last-known information,
        // or a Guilty Conscience); asked repeatedly UP FRONT, before any of them resolves. Mandatory.
        d.Note("order the simultaneous damage triggers: reply the examined index of the trigger that resolves NEXT "
               "(its whole chain resolves before the next one starts; each one's target is chosen as it resolves). "
               "You are asked again until one is left. Nothing has resolved yet. -1 = the AI's order for the rest. "
               "Default = the AI's order.");
    }
    else if (source.find("(trigger order)") != std::string::npos)
    {
        // The CR 603.3b order of an entering creature's own top-of-library tutor (Flamekin Harbinger)
        // against the look-top triggers (Risen Reef) the same entry raised (SpellEffects.h
        // ResolveLookTopGroup). examined = [the tutor's source, the look-top watcher]; asked
        // repeatedly UP FRONT, before any trigger resolves. Mandatory: -1 keeps the AI's order.
        d.Note("order the simultaneous triggers: reply 0 if the SEARCH (examined[0]) resolves next -- "
               "a look-top trigger after it then sees the card you put on top -- or 1 if a LOOK-TOP "
               "trigger (examined[1]) resolves next, taking today's top card first. You are asked again "
               "until the search is placed or every look-top trigger is. Nothing has resolved yet. "
               "-1 = the AI's order. Default = the AI's order.");
    }
    else if (source.find("(return Equipment from graveyard)") != std::string::npos)
    {
        // Forge Anew's ETB (ResolveEtbReturnGyEquipment): `examined` is the WHOLE graveyard, only its
        // Equipment cards are legal, and the return is MANDATORY (targeted, no "up to") -- so -1 is
        // not "nothing", it takes the AI's pick. The card goes ONTO THE BATTLEFIELD, unattached.
        d.Note("reply a graveyard index to return that Equipment card to the battlefield (it enters "
               "unattached; Sigarda's Aid may then attach it). The return is mandatory, so -1 takes "
               "the AI's pick. Default = the AI's pick.");
    }
    else if (source.find("(put back:") != std::string::npos)
    {
        // Brainstorm's "then put two cards from your hand on top of your library in any order"
        // (SpellEffects.h ResolvePutBackFromHand) reuses this modal: `examined` is the HAND after the
        // three draws, every card is legal, asked twice -- "(put back: top)" first, then "(put back:
        // second)" over the cards left. Mandatory, so -1 takes the AI's pick for that slot.
        const bool top = source.find("(put back: top)") != std::string::npos;
        // The reply indexes `examined` (ResolvePutBackFromHand maps it back to the hand), NOT the hand:
        // the second ask omits the card already chosen, so the two differ (claude-play sweep, s71010).
        d.Note(top ? "reply an index into `examined` (your hand's eligible cards) to put that card on TOP of "
                     "your library (it is the next card you draw); you then choose the card to go beneath "
                     "it. The put-back is mandatory, so -1 takes the AI's pick. Default = the AI's pick."
                   : "reply an index into `examined` (the cards left -- the one you put on top is no longer "
                     "listed) to put that card on top of your library BENEATH the one you just chose (it is "
                     "the second card you draw). Mandatory: -1 takes the AI's pick. Default = the AI's pick.");
    }
    else if (source.find("(search lands?)") != std::string::npos)
    {
        // Trench Gorger's optional ETB search (core/LandSearch.h PerformExileLibraryLands; Sea Creatures I6) reuses
        // this modal as a yes/no: `examined[0]` is the Gorger itself. The exile pick follows as a `dragon` decision.
        d.Note("reply 0 to SEARCH your library: you then pick any number of land cards to exile (a separate "
               "decision), the library is shuffled, and its base power and toughness become the number exiled "
               "(exiling none makes it 0/0 and it dies). Reply -1 to DECLINE: no search, no shuffle, it stays at "
               "its printed size. Default = the AI's pick.");
    }
    else if (source.find("(dies to library)") != std::string::npos)
    {
        // Ilharg, the Raze-Boar's death "may" (SpellEffects.h ResolveDiesToLibraryPosition; Boars I5b item 3) reuses
        // this modal as a yes/no: `examined[0]` is the card that just died (already in the graveyard).
        d.Note("reply 0 to put this card (which just died and is in your graveyard) into your library at the "
               "position named in the source (third from the top; the bottom if your library is shorter). Reply "
               "-1 to leave it in the graveyard. Default = the search's pick when it pinned one, otherwise the AI's "
               "default (tuck unless another copy stays on your battlefield).");
    }
    else if (source.find("(may attack)") != std::string::npos)
    {
        // The attack HOLD (Combat.cpp AskHumanAttackHolds; Stuffy Doll step 9e, USER 2026-11-18): asked at the
        // attack declaration, once per would-attack creature the deck's provider names (DecisionProvider::
        // MayDeclineAttack; Stuffy Doll: a creature of ours enchanted by Guilty Conscience that is not
        // indestructible). examined[0] is that creature.
        d.Note("reply 0 to ATTACK with this creature (examined[0]) this combat, or -1 to keep it home (it does "
               "not attack this turn). Every other creature attacks as usual. Guilty Conscience deals the "
               "combat damage it deals back to it, so an attacker that is not indestructible may die; keeping "
               "it home saves it for a later turn (e.g. after Loran's Escape makes it indestructible). "
               "Default = attack (on a reference replay: the recorded declaration).");
    }
    else if (source.find("(attack pay)") != std::string::npos)
    {
        d.Note("reply 0 to pay {W} for this declared nontoken attacker's Militia's Pride trigger. "
               "Create a tapped and attacking 1/1 white Kithkin Soldier token before combat damage. "
               "Reply -1 to decline this trigger; each Pride and attacker pair is asked separately. "
               "Default = the search pin when present, otherwise decline.");
    }
    else if (source.find("(combat transform)") != std::string::npos)
    {
        // Bloodline Keeper's in-combat window (SpellEffects.h ApplyCombatTransforms; Vampires B) reuses
        // this modal: nothing is dug -- the pick is a Bloodline Keeper on the battlefield to TRANSFORM
        // (pay {B}). Asked only while the five-Vampire restriction holds and {B} is affordable. The
        // default is -1 (hold), the engine's own unpinned behaviour.
        d.Note("reply an examined index to pay {B} and transform that Bloodline Keeper into Lord of "
               "Lineage now, before combat damage (its +2/+2 reaches this combat's attackers), or -1 "
               "to keep it as it is. You are asked again after each transform. Default = keep it (the "
               "AI transforms in combat only when its search committed to it).");
    }
    else if (source.find("(combat crack)") != std::string::npos)
    {
        // Khalni Heart Expedition's in-combat window (LandSearch.h FireCombatLandSearchCracks) reuses
        // this modal: nothing is dug -- the pick is an Expedition on the battlefield to CRACK. The
        // default is -1 (keep), the engine's own unpinned behaviour (Landfall sweep gi10).
        d.Note("reply an examined index to crack that Khalni Heart Expedition now -- remove three quest "
               "counters and sacrifice it, search your library for up to two basic land cards and put "
               "them onto the battlefield tapped (their landfall triggers resolve before combat damage, "
               "so the attacking Plants get Avenger's / Phylath's counters) -- or -1 to keep it. You are "
               "asked again after each crack. Default = keep it (the AI cracks in combat only when its "
               "search committed to it; without that it holds).");
    }
    // USER 2026-11-19 ("Message for Manabond makes no sense"): every non-dig reuse below used to fall through to
    // the generic into-hand dig note (and the viewer's matching "look at the top N" text).
    else if (source.rfind("Manabond (end step)", 0) == 0)
    {
        d.Note("reply 0 for YES: reveal your hand, put ALL its land cards onto the battlefield (the counts are in "
               "the source), then discard the rest of your hand. Reply -1 for NO: nothing happens. The examined "
               "card is Manabond itself. Default = the AI's pick.");
    }
    else if (source.rfind("Maze's End: activate", 0) == 0)
    {
        d.Note("reply an examined index to activate Maze's End now ({3}, {T}, return it to your hand) and put THAT "
               "Gate from your library onto the battlefield (you win if you then control ten or more Gates with "
               "different names), or -1 to not activate. The source says when (in response to a trigger that "
               "will put it back, after an off-main put with no redeploy, or a fetch that wins). Default = the "
               "AI's pick.");
    }
    else if (source == "Burgeoning (opponent played a land)")
    {
        d.Note("reply an examined index to put that land card from your hand onto the battlefield, or -1 to put "
               "nothing. Default = the AI's pick.");
    }
    else if (source.find(" or sacrifice it)") != std::string::npos)
    {
        d.Note("reply 0 to PAY the cost named in the source and keep the examined permanent, or -1 to SACRIFICE it. "
               "Default = the AI's pick.");
    }
    else if (source.find("(upkeep reveal)") != std::string::npos)
    {
        d.Note("reply 0 to reveal the examined top card of your library and put it into your hand, or -1 to leave "
               "it on top. Default = the AI's pick.");
    }
    else if (source.find("(return from graveyard)") != std::string::npos)
    {
        d.Note("reply a graveyard index to return that card to your hand. The return is mandatory: -1 takes the "
               "AI's pick. Default = the AI's pick.");
    }
    else if (role == "outlet_haste" || role == "outlet_shrink")
    {
        d.Note(role == "outlet_haste"
               ? "reply an examined index: that creature gains haste until end of turn (the sacrifice is already "
                 "paid). -1 takes the AI's pick. Default = the AI's pick."
               : "reply an examined index: that creature gets the outlet's -X/-X until end of turn (the sacrifice is "
                 "already paid). -1 takes the AI's pick. Default = the AI's pick.");
    }
    else if (role == "ice_counter")
    {
        d.Note("reply an examined index to put an ice counter on that permanent (it becomes snow). -1 takes the "
               "AI's pick. Default = the AI's pick.");
    }
    else if (role == "impulse_keep")
    {
        d.Note("the examined cards were exiled from the top of your library: reply the index of the one you may "
               "play until the end of your next turn (the other stays exiled). -1 takes the AI's pick. Default = "
               "the AI's pick.");
    }
    else if (role == "exile_from_hand")
    {
        // Karn Liberated +4 targeting you (Planeswalkers batch C1): the card is exiled, never put into the hand.
        d.Note("the examined cards are your hand: reply the index of the card to EXILE (it is not put into your hand). "
               "-1 takes the AI's pick. Default = the AI's pick.");
    }
    else if (role == "exile_from_graveyard")
    {
        // Kaya, Orzhov Usurper +1 (Planeswalkers batch C1): up to two cards, one pick at a time.
        d.Note("the examined cards are the chosen graveyard's cards: reply an index to EXILE that card (you gain 2 life "
               "if at least one exiled card is a creature card), or -1 to stop exiling. Asked once per card, up to the "
               "ability's maximum. Default = the AI's pick.");
    }
    else if (role == "reveal_top")
    {
        d.Note("reply 0 to reveal the examined top card of your library and put it into your hand, or -1 to leave "
               "it on top. Default = the AI's pick.");
    }
    else if (source.find("(cast it from your library while searching with ") != std::string::npos)
    {
        // Panglacial Wurm (LibrarySearchCasts, the same dig chooser). Note text only.
        d.Note("you are searching your library: reply an examined index to CAST that card now, paying its mana cost "
               "(it goes on the stack, not to your hand; mana you planned for later spells this turn is spent), or -1 "
               "to go on searching without casting it. Default = the AI's pick.");
    }
    else if (source.find("(extort: pay ") != std::string::npos)
    {
        // Crypt Ghast's extort rides the dig chooser (SpellEffects ResolveExtortTrigger; the viewer's linebuild.js
        // digPrompt renders it as a yes/no on this same source string). The generic "put that card into your hand"
        // note misdescribed it to protocol players (Shades claude-play sweep, 2026-12-16). Note text only.
        d.Note("extort trigger for the examined spell you cast: reply 0 to PAY the cost named in the source (each "
               "opponent loses 1 life and you gain that much), or -1 to decline. The card stays where it is. "
               "Default = the AI's pick.");
    }
    else
    {
        d.Note("reply an examined index to put that card into your hand, or -1 to take nothing. "
               "Default = the AI's pick.");
    }
}

// "As this permanent enters, choose a color" decision (Coldsteel Heart, CardParams::
// etb_choose_color). The colour is LOCKED for that permanent's lifetime, so this is a real
// decision rather than a formality: it is the one choice that decides what the rock can pay for
// the rest of the game. Emits the card's colour MENU as options; reply = a Color ordinal
// (0=W 1=U 2=B 3=R 4=G), or anything off the menu to keep the AI's pick.
static void WriteEtbColorDecisionJson(std::ostream& os, const GameState& s, const std::string& source,
                                      const std::vector<int>& menu, int heuristic_default,
                                      int decision_index)
{
    static const char* kNames[6] = { "White", "Blue", "Black", "Red", "Green", "Colorless" };
    DecisionJson d(os, decision_index);
    d.Type("choose_color").Source(source).Turn(s).Board(s)
     .HeuristicDefault(heuristic_default);
    d.Array("colors", menu.size(), [&](std::size_t i)
    {
        const int ci = menu[i];
        os << "{ \"ordinal\": " << ci << ", \"name\": ";
        JsonStr(os, (ci >= 0 && ci < 6) ? kNames[ci] : "?");
        os << " }";
    });
    const auto* color_source = CardDatabase::Instance().Lookup(source);
    if (color_source && color_source->params.ritual_float_any_combination)
    {
        d.Str("context", "mana");
        d.Note("choose one mana color (0=W 1=U 2=B 3=R 4=G). Each unit is chosen independently before drawing.");
    }
    else
    if (source.find("Klothys, God of Destiny") != std::string::npos)
    { d.Note("reply 3 for red or 4 for green mana from the exiled land. The mana is available this turn. Default = red."); }
    else
    { d.Note("reply a color ORDINAL (0=W 1=U 2=B 3=R 4=G) to lock that color in for this permanent "
             "for the rest of the game. Default = the AI's pick."); }
}

static void WriteEtbTypeDecisionJson(std::ostream& os, const GameState& s,
                                     const std::string& source, const std::vector<std::string>& menu,
                                     int heuristic_default, int decision_index)
{
    DecisionJson d(os, decision_index);
    d.Type("choose_creature_type").Source(source).Turn(s).Board(s).HeuristicDefault(heuristic_default);
    d.Array("options", menu.size(), [&](std::size_t i)
    {
        os << "{ \"index\": " << i << ", \"name\": ";
        JsonStr(os, menu[i]);
        os << " }";
    });
    d.Note("Reply with the index of any creature type. The chosen type is locked to this permanent.");
}

// Serra's Emissary (Wild Pair B4): "As this creature enters, choose a card type. You and creatures you control have
// protection from the chosen card type." All nine card types, alphabetical; reply = an option index (anything out of
// range keeps the AI's pick). The type is locked to this permanent.
static void WriteCardTypeDecisionJson(std::ostream& os, const GameState& s,
                                      const std::string& source, const std::vector<std::string>& menu,
                                      int heuristic_default, int decision_index)
{
    DecisionJson d(os, decision_index);
    d.Type("choose_card_type").Source(source).Turn(s).Board(s).HeuristicDefault(heuristic_default);
    d.Array("options", menu.size(), [&](std::size_t i)
    {
        os << "{ \"index\": " << i << ", \"name\": ";
        JsonStr(os, menu[i]);
        os << " }";
    });
    d.Note("Reply with the index of a card type. You and the creatures you control get protection from sources of that "
           "type (damage from them is prevented; they cannot target you or your creatures). Locked for this permanent. "
           "Default = the AI's pick.");
}

// Herald's Horn and other type choices with a deck-based creature-type menu.
static void WriteCreatureTypeDecisionJson(std::ostream& os, const GameState& s,
                                          const std::string& source, const std::vector<std::string>& menu,
                                          int heuristic_default, int decision_index)
{
    DecisionJson d(os, decision_index);
    d.Type("creature_type").Source(source).Turn(s).Board(s).HeuristicDefault(heuristic_default);
    d.Array("types", menu.size(), [&](std::size_t i)
    {
        os << "{ \"index\": " << i << ", \"name\": ";
        JsonStr(os, menu[i]);
        os << " }";
    });
    d.Note("Reply with a type index to lock that type for this permanent. Default is the AI pick.");
}

// "As this enters, choose two abilities" decision (Rick, Steadfast Leader / Greymond, Avacyn's
// Stalwart; CardParams::etb_choose_keyword_count). The pair is LOCKED for that permanent's lifetime
// and granted to every Human you control. Emits the enumerated legal pairs; reply = an option INDEX,
// or anything out of range to keep the AI's pick.
static void WriteEtbKeywordsDecisionJson(std::ostream& os, const GameState& s, const std::string& source,
                                         const std::vector<int>& option_masks, int heuristic_default,
                                         int decision_index)
{
    DecisionJson d(os, decision_index);
    d.Type("choose_abilities").Source(source).Turn(s).Board(s)
     .HeuristicDefault(heuristic_default);
    d.Array("options", option_masks.size(), [&](std::size_t i)
    {
        const int m = option_masks[i];
        std::string label;
        auto add = [&label](const char* k) { if (!label.empty()) { label += " + "; } label += k; };
        if (m & kChosenKwFirstStrike) { add("First strike"); }
        if (m & kChosenKwVigilance)   { add("Vigilance"); }
        if (m & kChosenKwLifelink)    { add("Lifelink"); }
        os << "{ \"index\": " << i << ", \"mask\": " << m << ", \"label\": ";
        JsonStr(os, label);
        os << " }";
    });
    d.Note("reply an option INDEX to lock that pair of abilities in for this permanent (Humans you "
           "control have them) for the rest of the game. Default = the AI's pick.");
}

// Light-Paws tutor-attach decision (Light-Paws, Emperor's Voice): the player picks WHICH library Aura
// Light-Paws fetches and attaches to itself (or declines -- it is a "may search"). Emits the library
// Aura pool as image options with a `legal` flag (only fetchable Auras are pickable -- MV <= the cast
// Aura, a name you don't already control, whose restriction Light-Paws satisfies); reply = a pool
// index to fetch, or -1 to fetch nothing.
static void WriteLightPawsDecisionJson(std::ostream& os, const GameState& s, const std::string& source,
                                       const std::vector<Card>& pool, const std::vector<int>& legal,
                                       int heuristic_default, int decision_index)
{
    std::vector<bool> is_legal(pool.size(), false);
    for (int li : legal) { if (li >= 0 && li < static_cast<int>(pool.size())) { is_legal[li] = true; } }
    DecisionJson d(os, decision_index);
    d.Type("lightpaws").Source(source).Turn(s).Board(s).HeuristicDefault(heuristic_default);
    d.Array("pool", pool.size(), [&](std::size_t i)
    {
        os << "{ \"index\": " << i << ", \"legal\": " << (is_legal[i] ? "true" : "false")
           << ", \"name\": "; JsonStr(os, pool[i].m_name.str()); os << " }";
    });
    d.Note("reply a pool index to fetch that Aura and attach it to Light-Paws, or -1 to fetch nothing. Default = the AI's pick.");
}

// Goblin Lackey combat-cheat decision: on combat damage to a player, the player MAY put a Goblin
// permanent card from hand onto the battlefield. Emits the matching hand cards as image options; the
// reply is a candidate index to put that card, or -1 to decline (it is a "may"). `heuristic_default`
// = the engine's highest-MV pick (pre-selected in the viewer).
static void WriteLackeyDecisionJson(std::ostream& os, const GameState& s, const std::string& source,
                                    const std::vector<Card>& candidates, int heuristic_default,
                                    int decision_index)
{
    DecisionJson d(os, decision_index);
    d.Type("lackey_put").Source(source).Turn(s).Board(s).HeuristicDefault(heuristic_default);
    d.Array("candidates", candidates.size(), [&](std::size_t i)
    {
        os << "{ \"index\": " << i << ", \"name\": "; JsonStr(os, candidates[i].m_name.str()); os << " }";
    });
    // Ilharg, the Raze-Boar's attack put (Boars I5a) reuses this decision: the shared FireAttackPutFromHand passes a
    // source ending in "(attack)". The candidates are creature cards and the put is tapped and attacking.
    const bool attack = source.size() >= 8 && source.compare(source.size() - 8, 8, "(attack)") == 0;
    if (attack)
    {
        d.Word("trigger", "attack");
        d.Note("reply a candidate index to put that creature card from hand onto the battlefield tapped and attacking (it returns to hand at the beginning of the next end step), or -1 to decline. Default = the AI's pick.");
        return;
    }
    d.Note("reply a candidate index to put that Goblin permanent from hand onto the battlefield, or -1 to decline. Default = the AI's pick.");
}

// Maelstrom Archangel free-cast decision: the combat-damage trigger's "you MAY cast a spell from your
// hand without paying its mana cost". A ONE-TIME choice (see AIEngine's fire point and the
// FreeCastChooser note) -- not a standing plan-menu option, which is what let the charge be spent at
// any moment in the phase or silently lost. Emits the castable hand cards as image options; the reply
// is a candidate index to cast that spell for free, or -1 to decline. `heuristic_default` = the
// engine's highest-MV pick (the charge is worth most on what you could least afford).
// Shared "reveals" field emitter (the DecisionJson trailing-",\n" contract): the reveals
// accumulated since the last CARRYING decision. Historically only main_phase carried them, so a
// cascade chain's walks all surfaced in one batch at the next re-prompt; the free_cast and
// demonstrate frames now carry (and their choosers clear) the pending list too, so the viewer's
// history stays current through a 20-decision chain (USER request 2026-09-03). Same bytes as
// WriteDecisionJson's inline block.
static void EmitDrawsField(std::ostream& os,
                           const std::vector<std::pair<int, std::string>>& drew,
                           const char* field = "drew", bool trailing_comma = true)
{
    if (drew.empty()) { return; }
    os << "  \"" << field << "\": [";
    for (size_t i = 0; i < drew.size(); ++i)
    {
        if (i) { os << ", "; }
        os << "{ \"turn\": " << drew[i].first << ", \"card\": ";
        JsonStr(os, drew[i].second);
        os << " }";
    }
    os << "]" << (trailing_comma ? ",\n" : "");
}

static void EmitRevealsField(std::ostream& os, const std::vector<PlayReveal>& reveals,
                             const char* field = "reveals", bool trailing_comma = true)
{
    if (reveals.empty()) { return; }
    os << "  \"" << field << "\": [";
    for (size_t ri = 0; ri < reveals.size(); ++ri)
    {
        if (ri) { os << ", "; }
        const PlayReveal& r = reveals[ri];
        os << "{ \"turn\": " << r.turn << ", \"source\": "; JsonStr(os, r.source);
        os << ", \"cards\": [";
        for (size_t ci = 0; ci < r.cards.size(); ++ci)
        {
            if (ci) { os << ", "; }
            os << "{ \"name\": "; JsonStr(os, r.cards[ci]);
            os << ", \"disposition\": ";
            JsonStr(os, ci < r.disposition.size() ? r.disposition[ci] : std::string());
            os << " }";
        }
        os << "] }";
    }
    os << "]" << (trailing_comma ? ",\n" : "");
}

static void WriteFreeCastDecisionJson(std::ostream& os, const GameState& s,
                                      const std::string& source,
                                      const std::vector<Card>& candidates, int heuristic_default,
                                      int decision_index,
                                      const std::vector<std::string>& walked = {},
                                      const std::vector<PlayReveal>& reveals = {})
{
    DecisionJson d(os, decision_index);
    // heuristic_default doubles as the PREDATES-DEFAULT: the answer used for any reference that
    // predates this decision type. The rule is that it must reproduce what the engine DID before
    // the decision existed -- and that differs per mechanic, which is why it is source-keyed:
    //
    //  * "Maelstrom Archangel" (from-hand charge): -1 (decline). Before this decision existed
    //    the engine had NO such trigger, so the no-op is the old behaviour. Learned on the
    //    seed-6 FiveColour reference: with the AI pick as default, Faeburrow Elder was cast for
    //    free at T4, the recorded T5 line ("land=Wooded Foothills; cast: Faeburrow Elder")
    //    became unplayable, and the checker misreported it as `shuffle-dead` -- nothing had
    //    reshuffled; the default had spent a card from the recorded hand.
    //  * cascade / Breaching Dragonstorm / Creative Technique trigger resolutions: the AI pick
    //    (take). Before the decision existed these mechanics AUTO-TOOK the free cast inline
    //    (provider auto-YES, no dialog), so declining is what rewrites the recorded game.
    //    Learned on the treasure_hunt claude_s6_gi5 reference (2026-09-03): -1 declined five
    //    Throes of Chaos cascade casts the recorded game had actually made, bottoming the hits
    //    and replaying a won game into a loss (`play-drift`).
    //
    // The AI's suggestion also ships as `ai_pick` for the viewer's badge either way.
    d.Type("free_cast").Source(source).Turn(s).Board(s)
     .HeuristicDefault(source == "Maelstrom Archangel" ? -1 : heuristic_default);
    if (source == "Isochron Scepter (imprint)") { d.Word("operation", "scepter_imprint"); }
    else if (source == "Semblance Anvil (imprint)") { d.Word("operation", "anvil_imprint"); }
    else if (source == "Pyromancer Ascension (copy spell)") { d.Word("operation", "ascension_copy"); }
    else if (source == "Chain Lightning (pay {R}{R})") { d.Word("operation", "pay_rr"); }
    else if (source == "Chain Lightning (copy spell)") { d.Word("operation", "copy"); }
    else if (source.find("(kinship look)") != std::string::npos)
    { d.Word("operation", "kinship_look"); }
    d.Int("ai_pick", heuristic_default);
    if (g_paid_exile_cast_prompt) { d.Bool("paid_cast", true); }
    // WHERE THE CANDIDATES LIVE, so the viewer can offer the choice IN THAT ZONE rather than in a
    // modal (USER 2026-09-17: *"All of these decisions should be done on the board or hand"*,
    // *"(not in a separate dialog)"*). Four mechanics share this decision and they do NOT share a
    // zone: Maelstrom Archangel's banked charge and World War Hulk's chapter I offer cards that are
    // IN YOUR HAND and can simply be clicked there, while cascade / Breaching Dragonstorm / Creative
    // Technique offer a card their library walk just turned up, which is in no visible zone at all
    // and necessarily needs a dialog. DERIVED from the state rather than passed per-site, so a new
    // free-cast site cannot forget it. Absent key => modal, which is every walk-based site today.
    bool all_in_hand = !candidates.empty();
    for (const Card& c : candidates)
    {
        bool found = false;
        for (const Card& h : s.players[s.active_player_index].hand)
        { if (h.m_number == c.m_number) { found = true; break; } }
        if (!found) { all_in_hand = false; break; }
    }
    if (all_in_hand) { d.Word("zone", "hand"); }
    d.Array("candidates", candidates.size(), [&](std::size_t i)
    {
        os << "{ \"index\": " << i << ", \"name\": "; JsonStr(os, candidates[i].m_name.str());
        if (g_paid_exile_cast_labels && i < g_paid_exile_cast_labels->size())
        { os << ", \"cost_label\": "; JsonStr(os, (*g_paid_exile_cast_labels)[i]); }
        os << " }";
    });
    // The library walk's NON-HIT cards, in walk order (empty for Archangel's from-hand charge).
    // Informational: the walk just made these public, so the dialog shows them beside the hit
    // (their disposition is per-mechanic -- cascade: bottomed; Breaching Dragonstorm: stay in
    // exile; Creative Technique: bottomed -- worded by the viewer panel off `source`).
    if (!walked.empty())
    {
        d.Array("walked", walked.size(), [&](std::size_t i) { JsonStr(os, walked[i]); });
    }
    // A PAID follow-up (FreeCastPaidInfo): the candidate is cast FOR ITS COST, not free -- say so.
    if (g_play_free_cast_paid != nullptr)
    {
        d.Str("paid_cost", g_play_free_cast_paid->cost);
        d.Str("paid_target", g_play_free_cast_paid->target);
        d.Str("paid_outcome", g_play_free_cast_paid->outcome);
    }
    EmitRevealsField(os, reveals);
    if (g_play_free_cast_paid != nullptr)
    {
        d.Note("reply 0 to cast it PAYING " + g_play_free_cast_paid->cost + " (targeting "
               + g_play_free_cast_paid->target + "), or -1 to decline. Default = the AI's pick.");
        return;
    }
    if (source == "Chain Lightning (pay {R}{R})")
    { d.Note("reply 0 to pay {R}{R}, or -1 to decline. Paying permits a separate optional copy choice."); }
    else if (source == "Chain Lightning (copy spell)")
    { d.Note("reply 0 to copy Chain Lightning, or -1 to decline. Copying is not casting; choose the copy's target next."); }
    else if (source.find("(kinship look)") != std::string::npos)
    { d.Note("reply 0 to look at the hidden top card, or -1 to decline. The candidate names the kinship source, not the unknown top card. Looking does not cast anything; if the card shares a creature type, reveal and cast choices follow."); }
    else if (g_paid_exile_cast_prompt)
    { d.Note("reply a candidate index to cast the exiled card paying its listed cost, or -1 to decline and deal 2 damage to each opponent. Default = the AI's pick."); }
    else
    { d.Note("reply a candidate index to cast that spell WITHOUT paying its mana cost, or -1 to decline. Default = the AI's pick."); }
}

// MADNESS decision (Vampires A1, 2026-10-18; CR 702.35): a discarded card with madness is in EXILE and its
// trigger offers "cast it for its madness cost or put it into your graveyard". Asked from the shared
// ResolvePendingMadness at every UNPINNED madness trigger of a real resolution -- an outlet's discard
// cost (Falkenrath Pit Fighter / Stromkirk Condemned / the Blood token -- human play emits ONE unpinned
// outlet entry, so the answer is given here), the cleanup discard, any resolving discard. `options` = the
// payable casts (one per distinct madness cost x convoke arm); reply an option index to cast, or -1 to put
// the card into the graveyard. `heuristic_default` = the provider's pick (MadnessCastDefault; -1 =
// decline). No reference predates this type (no madness card was in any recorded deck), so the default
// needs no predates-rule. The card is in no visible zone, so the viewer asks in a MODAL with its image
// (the cascade free_cast precedent).
static void WriteMadnessDecisionJson(std::ostream& os, const GameState& s, const std::string& source,
                                     const Card& card, const std::vector<MadnessChoice>& options,
                                     int heuristic_default, int decision_index,
                                     const std::vector<PlayReveal>& reveals = {})
{
    DecisionJson d(os, decision_index);
    d.Type("madness").Source(source).Turn(s).Board(s).HeuristicDefault(heuristic_default);
    d.Int("ai_pick", heuristic_default);
    d.Str("card", card.m_name.str());
    d.Int("card_number", card.m_number);
    d.Array("options", options.size(), [&](std::size_t i)
    {
        os << "{ \"index\": " << i << ", \"cost\": "; JsonStr(os, options[i].cost_text);
        os << ", \"convoke_taps\": " << options[i].convoke_taps << ", \"label\": ";
        JsonStr(os, options[i].label); os << " }";
    });
    EmitRevealsField(os, reveals);
    d.Note("reply an option index to CAST the card for its madness cost (the label says what it pays and taps), or -1 to put it into the graveyard. Default = the AI's pick.");
}

// Creative Technique demonstrate decision (CR 702.145): "you may copy this spell" -- a yes/no
// asked as the demonstrate trigger resolves, BEFORE the spell's payload runs. Reply 1 = copy
// (the near-dominant line and the engine default), 0/-1 = don't. The opponent's copy is inert
// (the goldfish opponent is never dealt a library), so this only gates YOUR extra payload.
static void WriteDemonstrateDecisionJson(std::ostream& os, const GameState& s,
                                         const std::string& source, bool heuristic_default,
                                         int decision_index,
                                         const std::vector<PlayReveal>& reveals = {})
{
    DecisionJson d(os, decision_index);
    d.Type("demonstrate").Source(source).Turn(s).Board(s)
     .HeuristicDefault(heuristic_default ? 1 : 0);
    EmitRevealsField(os, reveals);   // pending walk reveals stay current mid-chain (see helper)
    d.Note("reply 1 to copy the spell (the copy resolves first, with its own free cast), or 0 to decline. Default = copy.");
}

// Tectonic Giant's modal attack trigger (CR 700.2, "choose one"): asked at declare-attackers,
// once per attacking copy, BEFORE the combat-damage step -- so a mode-0 kill lands before combat
// and a mode-1 card reaches hand in time for the post-combat main. Reply 0 = "deals 3 damage to
// each opponent", 1 = "exile the top two cards, play one of them". Enumerated indices, so it
// rides the existing integer --choices stream with no new input model.
static void WriteAttackModeDecisionJson(std::ostream& os, const GameState& s,
                                        const std::string& source, int heuristic_default,
                                        int decision_index,
                                        const std::vector<PlayReveal>& reveals = {})
{
    DecisionJson d(os, decision_index);
    d.Type("attack_mode").Source(source).Turn(s).Board(s)
     .HeuristicDefault(heuristic_default);
    // DecisionJson contract (see the class comment): the PRECEDING field already wrote its own
    // ",\n", and this one must write its own trailing ",\n" so Note() can close the object. An
    // earlier draft opened with ",\"options\"" and closed with a bare "]", which emitted a
    // DOUBLE comma before the array and NO separator after it -- invalid JSON, so
    // tools/play/server.js's JSON.parse threw on every Tectonic Giant attack and the deck could
    // not be hand-played past one. Caught by two independent Stage 5d sweep agents.
    // GENERALISED (AccomplishedAlchemist 2026-10-18) to a modal ENTER trigger -- Trufflesnout's "When
    // this creature enters, choose one -- +1/+1 counter; or you gain 4 life" (etb_modal_self_counters +
    // etb_modal_lifegain), asked from FireOwnEtbTriggers. Recognised off the SOURCE card's params; that
    // branch adds a "trigger":"etb" field and its own option texts. Tectonic Giant's payload is
    // byte-identical (the attack branch below is the original text, unchanged).
    const CardDefinition* src_def = CardDatabase::Instance().Lookup(source);
    if (src_def != nullptr && src_def->params.finale_of_devastation)
    {
        os << "  \"trigger\":\"spell\",\n";
        os << "  \"options\":[{\"index\":0,\"text\":\"Search only the graveyard (no shuffle)\"},"
              "{\"index\":1,\"text\":\"Also search and shuffle your library\"}],\n";
        EmitRevealsField(os, reveals);
        d.Note("reply 0 to search only the graveyard, or 1 to also search and shuffle your library.");
        return;
    }
    if (src_def != nullptr && src_def->params.etb_modal_self_counters > 0
        && src_def->params.etb_modal_lifegain > 0)
    {
        const int n = src_def->params.etb_modal_self_counters;
        os << "  \"trigger\":\"etb\",\n";
        os << "  \"options\":[";
        os << "{\"index\":0,\"text\":\"Put " << (n == 1 ? std::string("a") : std::to_string(n))
           << " +1/+1 counter" << (n == 1 ? "" : "s") << " on this creature\"},";
        os << "{\"index\":1,\"text\":\"You gain " << src_def->params.etb_modal_lifegain << " life\"}";
        os << "],\n";
        EmitRevealsField(os, reveals);
        d.Note("reply 0 for the +1/+1 counter mode or 1 for the life-gain mode.");
        return;
    }
    // Atsushi's modal DEATH trigger (dies_choice_*), asked from ResolveDiesChoice when the legend rule kills a copy.
    if (src_def != nullptr && src_def->params.dies_choice_treasures > 0)
    {
        os << "  \"trigger\":\"dies\",\n";
        os << "  \"options\":[{\"index\":0,\"text\":\"Exile the top " << src_def->params.dies_choice_exile_play
           << " cards of your library; you may play them until the end of your next turn\"},"
           << "{\"index\":1,\"text\":\"Create " << src_def->params.dies_choice_treasures << " Treasure tokens\"}],\n";
        EmitRevealsField(os, reveals);
        d.Note("reply 0 to exile the cards and play them, or 1 for the Treasures.");
        return;
    }
    // Aether Channeler's modal ENTER trigger (Flicker int#4, etb_choose_one): "choose one -- Bird token / return another
    // target nonland permanent to its owner's hand / draw a card", asked from ChooseEtbChooseOneInstance once per trigger
    // INSTANCE (Panharmonicon). Mode ids 0 token, 1 bounce, 2 draw; the bounce mode is listed only while a legal target
    // exists; its target is the following board-target decision.
    if (src_def != nullptr && src_def->params.etb_choose_one)
    {
        const CardParams& cp = src_def->params;
        os << "  \"trigger\":\"etb\",\n";
        os << "  \"options\":[";
        bool first = true;
        auto opt = [&](int idx, const std::string& text)
        {
            os << (first ? "" : ",") << "{\"index\":" << idx << ",\"text\":\"" << text << "\"}";
            first = false;
        };
        if (cp.etb_choose_token_power > 0 || cp.etb_choose_token_toughness > 0)
        {
            std::string kind;
            for (const std::string& st : cp.etb_choose_token_subtypes) { kind += (kind.empty() ? "" : " ") + st; }
            std::string kw;
            for (const std::string& k : cp.etb_choose_token_keywords) { kw += (kw.empty() ? " with " : ", ") + k; }
            opt(0, "Create a " + std::to_string(cp.etb_choose_token_power) + "/"
                   + std::to_string(cp.etb_choose_token_toughness) + " " + kind + " creature token" + kw);
        }
        bool bounce_legal = false;
        if (cp.etb_choose_bounce_other_nonland)
        {
            for (const Permanent& q : s.battlefield)
            {
                if (q.card.m_name.str() == source) { continue; }   // "another" (any copy: the entrant is not targetable)
                if (EtbChooseBounceLegal(s, s.active_player_index, -1, q)) { bounce_legal = true; break; }
            }
            if (!bounce_legal)   // only other copies of the source on the board: still legal targets
            {
                int copies = 0;
                for (const Permanent& q : s.battlefield) { if (q.card.m_name.str() == source) { ++copies; } }
                bounce_legal = copies > 1;
            }
        }
        if (bounce_legal) { opt(1, "Return another target nonland permanent to its owner's hand"); }
        if (cp.etb_choose_draw > 0)
        { opt(2, cp.etb_choose_draw == 1 ? std::string("Draw a card") : "Draw " + std::to_string(cp.etb_choose_draw) + " cards"); }
        os << "],\n";
        EmitRevealsField(os, reveals);
        d.Note("reply 0 for the token, 1 to return a permanent (its target is the next board decision) or 2 to draw.");
        return;
    }
    // Voracious Hydra's modal ENTER trigger (Hydras 2026-11-11): "double the +1/+1 counters on this
    // creature" or "this creature fights target creature you don't control" -- asked from FireOwnEtbTriggers
    // only when a fight target exists; the target itself is the following board-target decision.
    if (src_def != nullptr && src_def->params.etb_modal_double_self_counters)
    {
        os << "  \"trigger\":\"etb\",\n";
        os << "  \"options\":[{\"index\":0,\"text\":\"Double the number of +1/+1 counters on this creature\"},"
              "{\"index\":1,\"text\":\"This creature fights target creature you don't control\"}],\n";
        EmitRevealsField(os, reveals);
        d.Note("reply 0 to double its +1/+1 counters or 1 to fight; the fight target is a separate board decision.");
        return;
    }
    // Elder Gargaroth (Beasts C, 2026-11-21): "Whenever this creature attacks or blocks, choose one -- token /
    // life / draw" (attack_choose_one), asked from ApplyAttackChooseOneTriggers. THREE options (mode ids 0 token,
    // 1 life, 2 draw -- the human always gets the full legal menu; the search's life-mode fold is the provider's,
    // autonomous play only). Only the legal modes are listed (a mode whose payload param is unset is absent).
    if (src_def != nullptr && src_def->params.attack_choose_one)
    {
        const CardParams& gp = src_def->params;
        os << "  \"options\":[";
        bool first = true;
        auto opt = [&](int idx, const std::string& text)
        {
            os << (first ? "" : ",") << "{\"index\":" << idx << ",\"text\":\"" << text << "\"}";
            first = false;
        };
        if (gp.attack_choose_token_power > 0 || gp.attack_choose_token_toughness > 0)
        {
            std::string kind;
            for (const std::string& st : gp.attack_choose_token_subtypes) { kind += (kind.empty() ? "" : " ") + st; }
            opt(0, "Create a " + std::to_string(gp.attack_choose_token_power) + "/"
                   + std::to_string(gp.attack_choose_token_toughness) + " " + kind + " creature token");
        }
        if (gp.attack_choose_lifegain > 0)
        { opt(1, "You gain " + std::to_string(gp.attack_choose_lifegain) + " life"); }
        if (gp.attack_choose_draw > 0)
        { opt(2, gp.attack_choose_draw == 1 ? std::string("Draw a card")
                                            : "Draw " + std::to_string(gp.attack_choose_draw) + " cards"); }
        os << "],\n";
        EmitRevealsField(os, reveals);
        d.Note("reply 0 for the token, 1 to gain life or 2 to draw. The trigger resolves before combat damage; the token does not attack.");
        return;
    }
    os << "  \"options\":[";
    os << "{\"index\":0,\"text\":\"Deal 3 damage to each opponent\"},";
    os << "{\"index\":1,\"text\":\"Exile the top two cards; play one until end of your next turn\"}";
    os << "],\n";
    EmitRevealsField(os, reveals);
    d.Note("reply 0 for the damage mode or 1 for the impulse mode. The card you keep in mode 1 is a separate `dig` decision.");
}

// Nykthos Paragon's once-each-turn team wave: "Whenever you gain life, you MAY put that many +1/+1
// counters on each creature you control. Do this only once each turn." Asked at the SHARED resolution
// site (FireLifegainWatchers), once per life-gain EVENT, only while an unused copy is out. Reply is
// HOW MANY of the unused copies to spend, 0..copies_unused; 0 declines and does NOT consume a use,
// so banking it for a bigger gain later this turn is expressible. Enumerated indices, so it rides
// the existing integer --choices stream with no new input model.
static void WriteLifegainCountersDecisionJson(std::ostream& os, const GameState& s,
                                             const std::string& source, int amount,
                                             int copies_unused, int heuristic_count,
                                             int decision_index,
                                             const std::vector<PlayReveal>& reveals = {})
{
    DecisionJson d(os, decision_index);
    d.Type("lifegain_counters").Source(source).Turn(s).Board(s)
     .HeuristicDefault(heuristic_count);
    // DecisionJson contract (see the class comment, and WriteAttackModeDecisionJson's scar): the
    // PRECEDING field already wrote its own ",\n", so this one opens with a bare "  \"...\"" and
    // must write its own TRAILING ",\n". An earlier attack_mode draft opened with ",\"options\""
    // and closed with a bare "]", emitting a DOUBLE comma before the array and NO separator after
    // it -- invalid JSON, so tools/play/server.js's JSON.parse threw on every such decision.
    os << "  \"amount\":" << amount << ",\n";
    os << "  \"copies_unused\":" << copies_unused << ",\n";
    os << "  \"options\":[";
    for (int k = 0; k <= copies_unused; ++k)
    {
        if (k > 0) { os << ","; }
        os << "{\"index\":" << k << ",\"text\":";
        if (k == 0)
        {
            JsonStr(os, "Decline (the use is NOT consumed -- bank it for a bigger gain this turn)");
        }
        else
        {
            JsonStr(os, "Spend " + std::to_string(k) + " of " + std::to_string(copies_unused)
                        + "  ->  +" + std::to_string(k * amount) + "/+"
                        + std::to_string(k * amount) + " on each creature you control");
        }
        os << "}";
    }
    os << "],\n";
    EmitRevealsField(os, reveals);
    d.Note("reply how many unused copies to spend on this life-gain event (0 declines without "
           "consuming a use; each spent copy adds `amount` +1/+1 counters to every creature you "
           "control). Default = the AI's count (greedy: spend them all).");
}

// Tutor pick: the player picks WHICH card to search up, or declines. TWO routes reach here.
//   * ETB off a PUT (a Lackey combat cheat / Vial deploy / Muxus reveal dropping a Goblin Matron):
//     no plan variant existed, so this path used to pick silently.
//   * A CAST resolving from a committed plan (PerformTutor's `human_repick`). One frame per cast
//     INSTANCE, in cast order, with the plan's baked target as `heuristic_default` -- so two copies
//     of one tutor in a single plan each get their own pick, each against the LIVE zone. (Before
//     2026-09-10 a cast never reached here at all: the plan baked the target, and two Living Wishes
//     in one plan were handed the SAME name, so the second silently whiffed on a spent singleton.)
// `heuristic_default` = the engine's pick, pre-selected in the viewer; -1 = decline for optional
// searches. For targeted graveyard returns, -1 uses the AI target instead.
// `suggested` (indices into `candidates`) = the provider's narrowed set (Bruna's Glittering Wish
// candidate rule): emitted as `"suggested": true` on those candidates ONLY, so every other tutor's
// payload is byte-identical. A badge in the viewer; the order is never changed.
static void WriteAttackDefenderDecisionJson(std::ostream& os, const GameState& state,
    int attacker_number, const std::vector<int>& heads, int decision_index)
{
    const auto attacker = std::find_if(state.battlefield.begin(),state.battlefield.end(),
        [&](const auto& p) { return p.controller_index == state.active_player_index
            && p.card.m_number == attacker_number; });
    if (attacker == state.battlefield.end()) { throw std::runtime_error("missing declared attacker"); }
    const std::string name = attacker->card.m_name.str();
    DecisionJson json(os,decision_index);
    json.Type("attack_defender").Source(name).Turn(state).Board(state)
        .Int("attacker_number",attacker_number);
    json.Array("options",heads.size(),[&](std::size_t i)
    {
        const std::string label = name + " #" + std::to_string(attacker_number)
            + " attacks opponent head " + std::to_string(heads[i]);
        os << "{\"index\":" << i << ",\"defender_head\":" << heads[i] << ",\"name\":";
        JsonStr(os,name); os << ",\"label\":"; JsonStr(os,label); os << "}";
    });
    json.Note("Choose this creature's defending player before attack triggers resolve.");
}

static void WriteUpkeepPriorityDecisionJson(std::ostream& os, const GameState& state,
                                            const std::vector<UpkeepResponseChoice>& choices,
                                            int decision_index)
{
    const bool cleanup = state.phase == Phase::Ending && state.step == Step::Cleanup;
    const bool main_phase = state.phase == Phase::PreCombatMain || state.phase == Phase::PostCombatMain;
    const bool attack = state.phase == Phase::Combat && state.step == Step::DeclareAttackers;
    const char* window = attack ? "attack" : cleanup ? "cleanup" : main_phase ? "main" : "upkeep";
    DecisionJson json(os, decision_index);
    json.Type("upkeep_priority").Source(attack ? "Declare attackers" : cleanup ? "Cleanup" : main_phase ? "Main phase" : "Upkeep")
        .Turn(state).Board(state).Str("priority_window", window)
        .Int("stack_size", static_cast<int>(state.stack.size()))
        // Ordinary viewer plans resolve their own casts one at a time. An
        // opposing entry anywhere below our response still needs human priority.
        .Bool("opponent_stack_pending", std::any_of(state.stack.begin(), state.stack.end(),
            [&](const StackEntry& entry) { return entry.controller_index != state.active_player_index; }));
    static constexpr const char* colors[]{"white", "blue", "black", "red", "green", "colorless"};
    const auto searches = GameEngine::UpkeepLandSearchOptions(state);
    json.Array("options", choices.size(), [&](std::size_t i)
    {
        const auto& choice = choices[i];
        std::string label, card, kind, mana_note;
        int mana_amount = 0;
        bool mana_sacrifice = false;
        using Kind = UpkeepResponseChoice::Kind;
        switch (choice.kind)
        {
            case Kind::AttackTrigger:
                kind = "attack_trigger"; card = choice.attack_trigger.source.m_name.str();
                if (choice.attack_trigger.trigger_kind == StackEntry::TriggerKind::RingAttackLoot)
                { label = "Put on top: Ring attack loot — " + card; break; }
                label = "Put on top: " + card + " #" + std::to_string(choice.attack_trigger.source.m_number)
                    + (choice.attack_trigger.trigger_kind == StackEntry::TriggerKind::DeclaredAnnihilator
                        ? " — defending head sacrifices " : " — defending head exiles top ")
                    + std::to_string(choice.attack_trigger.chosen_x.value_or(0))
                    + " (head " + std::to_string(choice.attack_trigger.player_target) + ")";
                break;
            case Kind::SpellResolve:
                kind = "spell_resolve"; label = "Resolve spell with disposition " + std::to_string(choice.search_pin); break;
            case Kind::RingResolve:
            {
                kind = "ring_resolve";
                const int index = BattlefieldIndexOfNumber(state,choice.card_number);
                card = index < 0 ? "" : state.battlefield[index].card.m_name.str();
                label = choice.card_number == 0 ? "Resolve Ring ability"
                    : "Resolve temptation; choose " + card + " #" + std::to_string(choice.card_number) + " as Ring-bearer";
                break;
            }
            case Kind::Pass:
                kind = "pass";
                label = state.stack.empty()
                    ? attack ? "Pass — continue combat" : cleanup ? "Pass — start another cleanup" : main_phase ? "Pass — continue main phase" : "Pass — end upkeep"
                    : "Pass — resolve " + state.stack.back().source.m_name.str();
                break;
            case Kind::Spell:
            case Kind::Activation:
            {
                kind = choice.kind == Kind::Spell ? "spell" : "activation";
                card = choice.action.card_name.str();
                TurnSolver::Plan plan; plan.land_decided = true; plan.actions.push_back(choice.action);
                label = SummarizePlan(plan, state);
                if (choice.kind == Kind::Activation)
                {
                    label += " (source #" + std::to_string(choice.action.sac_source_id);
                    if (choice.action.sac_victim_id > 0)
                    { label += ", target #" + std::to_string(choice.action.sac_victim_id); }
                    label += ")";
                }
                if (choice.action.exile_cast_source_number > 0)
                { label += " (from exile #" + std::to_string(choice.action.exile_cast_source_number) + ")"; }
                else if (choice.action.cast_from_top) { label += " (from library top)"; }
                if (choice.action.free_mana_source_number > 0)
                { label += " (One with the Multiverse #" + std::to_string(choice.action.free_mana_source_number) + ")"; }
                break;
            }
            case Kind::Firebreath:
            {
                kind = "activation";
                const auto source = std::find_if(state.battlefield.begin(), state.battlefield.end(),
                    [&](const Permanent& p)
                    { return p.controller_index == state.active_player_index
                        && p.card.m_number == choice.card_number; });
                if (source != state.battlefield.end())
                {
                    card = source->card.m_name.str();
                    const CardDefinition* d = CardDatabase::Instance().LookupCached(source->card);
                    if (d && d->params.firebreathing_cost.has_value())
                    {
                        label = "Firebreathing — " + card + " #" + std::to_string(choice.card_number)
                            + " — pay " + d->params.firebreathing_cost->ToString()
                            + " for +" + std::to_string(d->params.firebreathing_power)
                            + "/+" + std::to_string(d->params.firebreathing_tough)
                            + " until end of turn";
                    }
                }
                break;
            }
            case Kind::Mana:
            {
                kind = "mana"; card = choice.mana.name;
                const auto source = std::find_if(state.battlefield.begin(), state.battlefield.end(), [&](const auto& p)
                { return p.controller_index == state.active_player_index && p.card.m_number == choice.mana.num; });
                if (source != state.battlefield.end())
                {
                    const auto offer = HumanPreTapOfferFor(state, *source);
                    mana_sacrifice = offer.sacrifice; mana_note = offer.note;
                    if (offer.sacrifice) { mana_amount = offer.sac_amount; }
                    else if (source->card.IsLand())
                    {
                        const auto modes = LandManaModeRecipesFor(state, *source);
                        const auto mode = std::find_if(modes.modes.begin(), modes.modes.end(), [&](const auto& value)
                        { return value.tap.color == choice.mana.color && value.tap.combo == choice.mana.combo; });
                        if (modes.Complete() && mode != modes.modes.end()) { mana_amount = mode->Total(); }
                    }
                    else if (const auto* def = CardDatabase::Instance().LookupCached(source->card))
                    { mana_amount = PermanentManaYield(state, *source, *def); }
                }
                label = (mana_sacrifice ? "Sacrifice " : "Activate mana: ") + card + " #"
                    + std::to_string(choice.mana.num) + " — ";
                if (mana_amount > 0) { label += std::to_string(mana_amount) + " mana, "; }
                label += "selected ";
                if (choice.mana.combo.empty())
                { label += choice.mana.color >= 0 && choice.mana.color < 6 ? colors[choice.mana.color] : "mana"; }
                else
                {
                    for (const int color : choice.mana.combo)
                    { if (color >= 0 && color < 6) { label += std::string(colors[color]) + " "; } }
                }
                for (const int color : choice.mana.aura_colors)
                { if (color >= 0 && color < 6) { label += " + " + std::string(colors[color]) + " from Aura"; } }
                if (!mana_note.empty()) { label += " — " + mana_note; }
                break;
            }
            case Kind::MiracleAccept:
            case Kind::MiracleDecline:
                kind = "miracle";
                for (const auto& c : state.ActivePlayer().hand)
                { if (c.m_number == choice.card_number) { card = c.m_name.str(); break; } }
                label = (choice.kind == Kind::MiracleAccept ? "Cast for its miracle cost: " : "Decline miracle: ") + card;
                break;
            case Kind::TutorResolve:
                kind = "tutor_resolution"; card = choice.action.card_name.str();
                label = "Resolve " + card + " #" + std::to_string(choice.card_number) + " — ";
                if (choice.action.tutor_target == kTutorDeclineTarget)
                { label += "find nothing, then shuffle"; }
                else
                {
                    const auto* def = CardDatabase::Instance().Lookup(card);
                    const auto names = def && def->params.tutor_top_count > 1
                        ? orderedtutor::Decode(choice.action.tutor_target.str())
                        : std::vector<std::string>{choice.action.tutor_target.str()};
                    if (names.empty()) { label += "find nothing, then shuffle"; }
                    else
                    {
                        label += def && def->params.tutor_to_hand
                            ? "put into your hand: " : "put on top (first to last): ";
                        for (std::size_t n = 0; n < names.size(); ++n)
                        { if (n) { label += ", "; } label += names[n]; }
                    }
                }
                break;
            case Kind::LandSearch:
            {
                kind = "land_search";
                const auto selected = std::find_if(searches.begin(), searches.end(), [&](const auto& value)
                { return value.first == choice.search_pin; });
                label = "Search, find nothing, then shuffle";
                if (selected != searches.end() && !selected->second.empty())
                {
                    card = selected->second.front(); label = "Find ";
                    for (std::size_t n = 0; n != selected->second.size(); ++n)
                    { if (n) { label += ", "; } label += selected->second[n]; }
                    const auto* printed = CardDatabase::Instance().Lookup(card);
                    if (printed)
                    {
                        const auto& def = EffectiveLandDef(state, *printed);
                        if (choice.shock_choice >= 0)
                        { label += choice.shock_choice ? " — pay " + std::to_string(def.params.etb_pay_life_to_untap) + " life, enter untapped"
                                                       : " — enter tapped"; }
                        if (choice.entry_pin >= 0)
                        {
                            if (def.params.etb_choose_color && choice.entry_pin < 6)
                            { label += " — choose " + std::string(colors[choice.entry_pin]); }
                            else if (def.params.etb_sacrifice_unless_pay)
                            { label += choice.entry_pin ? " — pay " + def.params.etb_sacrifice_unless_pay->ToString()
                                                        : " — sacrifice it"; }
                            else if (LandLotusSacrificeCount(def.params) > 0)
                            {
                                const auto picks = LotusSacrificePicks(state,state.active_player_index,def,-1);
                                if (static_cast<std::size_t>(choice.entry_pin) < picks.size())
                                {
                                    label += " — sacrifice ";
                                    for (const int index : picks[static_cast<std::size_t>(choice.entry_pin)])
                                    {
                                        if (index >= 0 && static_cast<std::size_t>(index) < state.battlefield.size())
                                        {
                                            const auto& land = state.battlefield[static_cast<std::size_t>(index)].card;
                                            label += land.m_name.str() + " #" + std::to_string(land.m_number) + " ";
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
                break;
            }
        }
        os << "{\"index\":" << i << ",\"kind\":"; JsonStr(os,kind);
        os << ",\"name\":"; JsonStr(os,card);
        os << ",\"label\":"; JsonStr(os,label);
        FixedBurnPin burn_target;
        const bool pinned_burn_target = choice.kind == Kind::Spell
            && DecodeFixedBurnPin(choice.action.tutor_target.str(), burn_target);
        const int board_target = choice.kind == Kind::Spell ? choice.action.enchant_target : 0;
        os << ",\"target_first\":" << (pinned_burn_target ? burn_target.first
                                             : board_target > 0 ? board_target : -2)
           << ",\"target_second\":" << (pinned_burn_target ? burn_target.second : -2);
        os << ",\"card_number\":" << (choice.kind == Kind::Mana ? choice.mana.num : choice.kind == Kind::AttackTrigger
               ? choice.attack_trigger.source.m_number : choice.card_number)
           << ",\"activation_source_number\":" << choice.action.sac_source_id
           << ",\"activation_target_number\":" << choice.action.sac_victim_id
           << ",\"cast_card_number\":" << choice.action.cast_card_number
           << ",\"exile_card_number\":" << choice.action.exile_cast_source_number
           << ",\"free_source_number\":" << choice.action.free_mana_source_number
           << ",\"search_pin\":" << choice.search_pin << ",\"entry_pin\":" << choice.entry_pin
           << ",\"defender_head\":" << (choice.kind == Kind::AttackTrigger ? choice.attack_trigger.player_target : 0)
           << ",\"trigger_count\":" << (choice.kind == Kind::AttackTrigger ? choice.attack_trigger.chosen_x.value_or(0) : 0)
           << ",\"shock_choice\":" << choice.shock_choice
           << ",\"mana_amount\":" << mana_amount
           << ",\"mana_sacrifice\":" << (mana_sacrifice ? "true" : "false")
           << ",\"mana_note\":"; JsonStr(os, mana_note); os << "}";
    });
    json.Note(!state.waiting_declared_attack_triggers.empty()
        ? "Place every waiting attack trigger before taking priority. Each selected trigger goes on top."
        : attack ? "Choose a response, or pass to resolve one object. An empty-stack pass continues combat."
        : cleanup ? "Choose a response, or pass to resolve one object. An empty-stack pass starts another cleanup."
        : main_phase ? "Choose a response, or pass to resolve one object. An empty-stack pass continues main phase."
        : "Choose a response, or pass to resolve one object. An empty-stack pass ends upkeep.");
}

static void WriteTutorDecisionJson(std::ostream& os, const GameState& s, const std::string& source,
                                   const std::vector<std::string>& candidates, int heuristic_default,
                                   int decision_index, const std::vector<int>& suggested)
{
    DecisionJson d(os, decision_index);
    d.Type("tutor_etb").Source(source).Turn(s).Board(s).HeuristicDefault(heuristic_default);
    const bool upkeep_cast = source.find(" (upkeep cast)") != std::string::npos;
    if (upkeep_cast) { d.Bool("upkeep_cast", true); }
    const bool upkeep_ability = source == "Magus of the Bazaar (upkeep ability)";
    if (upkeep_ability) { d.Bool("upkeep_ability", true); }
    const CardDefinition* source_def = CardDatabase::Instance().Lookup(source);
    const bool from_graveyard = source_def != nullptr && source_def->params.tutor_from_graveyard
                             && source_def->params.tutor_to_hand;
    if (from_graveyard) { d.Bool("from_graveyard", true); }
    d.Array("candidates", candidates.size(), [&](std::size_t i)
    {
        os << "{ \"index\": " << i << ", \"name\": "; JsonStr(os, candidates[i]);
        if (candidates[i] == kCurseTutorFailToFind) { os << ", \"search_fail\": true"; }
        if (std::find(suggested.begin(), suggested.end(), static_cast<int>(i)) != suggested.end())
        { os << ", \"suggested\": true"; }
        os << " }";
    });
    if (upkeep_ability)
    { d.Note("reply 0 to tap Magus of the Bazaar before the draw step, drawing two and discarding three; -1 to leave it untapped. Dredge choices are offered for each draw."); }
    else if (source == "Klothys, God of Destiny")
    { d.Note("reply a candidate index to exile that graveyard card. Exiling a land adds red or green mana; exiling a nonland gains 2 life and deals 2 damage to each opponent. This choice is mandatory; -1 uses the default."); }
    else if (from_graveyard)
    { d.Note("reply a candidate index to return that target card from your graveyard to your hand. This choice is mandatory; -1 uses the AI's target."); }
    else if (upkeep_cast)
    { d.Note("reply a candidate index to cast this tutor during upkeep and put that card on top before your draw, or -1 to hold the tutor. The chosen cast pays its mana cost now."); }
    else if (std::find(candidates.begin(), candidates.end(), kCurseTutorFailToFind) != candidates.end())
    { d.Note("reply a card index to find that card, or the explicit search/fail index to find nothing and shuffle; -1 declines without searching or shuffling."); }
    else
    { d.Note("reply a candidate index to search that card up, or -1 to decline the optional search. Default = the AI's pick."); }
}

// Dragonstorm put-order decision (the Dragon override dialog): the player picks WHICH library Dragons
// enter the battlefield (up to `max_puts`); the engine keeps the rule's fixed play order (Lathliss ->
// Scourges -> Utvara -> haste). Emits the candidate Dragon copies as image options IN THAT ORDER, each
// with a `def` flag (in the rule's default selection). The reply is ONE int per candidate (1 = put this
// copy), read positionally like the divide / Soulfire decisions -- so any subset up to max_puts is
// expressible. `ai_set` lists the default-selected candidate indices (the viewer pre-checks them).
static void WriteDragonDecisionJson(std::ostream& os, const GameState& s, const std::string& source,
                                    const std::vector<Card>& candidates, int max_puts,
                                    const std::vector<int>& heuristic_subset, int decision_index)
{
    std::vector<bool> is_def(candidates.size(), false);
    for (int di : heuristic_subset)
    { if (di >= 0 && di < static_cast<int>(candidates.size())) { is_def[di] = true; } }
    DecisionJson d(os, decision_index);
    d.Type("dragon").Source(source).Turn(s).Board(s).Int("max_puts", max_puts);
    d.Array("ai_set", heuristic_subset.size(), [&](std::size_t i) { os << heuristic_subset[i]; });
    d.Array("candidates", candidates.size(), [&](std::size_t i)
    {
        os << "{ \"index\": " << i << ", \"def\": " << (is_def[i] ? "true" : "false")
           << ", \"name\": "; JsonStr(os, candidates[i].m_name.str()); os << " }";
    });
    // Note generalised: this emitter is THE generic multi-pick and is reused by Bilbo ("any number
    // of creature cards") and Genesis Wave ("any number of permanent cards with mana value X or
    // less"), neither of which puts a Dragon. Display-only -- the decision JSON is protocol, not
    // play, so no digest moves.
        if (source.find("(exile lands)") != std::string::npos)
    { d.Note("reply one 0/1 flag per candidate (1 = exile this land card from your library). Its base power and "
             "toughness become the number exiled; exiling none makes it 0/0 and it dies. Then the library is "
             "shuffled. Default = the AI's pick (exile all)."); }
    else if (source.find("(proliferate)") != std::string::npos)
    { d.Note("reply one 0/1 flag per candidate (1 = give this permanent / player one more counter of EACH kind it "
             "already has). Any number, including none. A candidate named 'Opponent' / 'You' is that PLAYER (its "
             "poison / energy / rad counters). Default = the AI's pick."); }
    else if (source.find("Surgical Extraction (exile from ") == 0)
    { d.Note("reply one 0/1 flag per candidate (1 = exile this same-name card, 0 = leave it). "
             "You may choose any number. Default = the AI's pick."); }
    else if (source.find(" cards to HAND") != std::string::npos)   // Diabolic Revelation (PerformTutorPackageToHand)
    { d.Note("reply one 0/1 flag per candidate (1 = put this card into your hand), up to max_puts total (any "
             "number, none included). Then the library is shuffled. Default = the AI's pick."); }
    else
    { d.Note("reply one int per candidate (1 = put this card onto the battlefield), up to max_puts "
             "total. The engine keeps the rule's play order. Default = the AI's pick."); }
}

// Defense of the Heart upkeep sac-tutor decision: the player picks WHICH library creature cards
// (up to `max_puts`, possibly none -- "up to two") are put onto the battlefield when the
// enchantment's upkeep trigger resolves. Same payload + reply shape as the Dragon put override:
// candidates are library creature copies (image options), the reply is ONE int per candidate
// (1 = put this copy), `ai_set` = the provider heuristic's default subset (pre-checked).
static void WriteSacTutorDecisionJson(std::ostream& os, const GameState& s, const std::string& source,
                                      const std::vector<Card>& candidates, int max_puts,
                                      const std::vector<int>& heuristic_subset, int decision_index)
{
    std::vector<bool> is_def(candidates.size(), false);
    for (int di : heuristic_subset)
    { if (di >= 0 && di < static_cast<int>(candidates.size())) { is_def[di] = true; } }
    DecisionJson d(os, decision_index);
    d.Type("sac_tutor").Source(source).Turn(s).Board(s).Int("max_puts", max_puts);
    d.Array("ai_set", heuristic_subset.size(), [&](std::size_t i) { os << heuristic_subset[i]; });
    d.Array("candidates", candidates.size(), [&](std::size_t i)
    {
        os << "{ \"index\": " << i << ", \"def\": " << (is_def[i] ? "true" : "false")
           << ", \"name\": "; JsonStr(os, candidates[i].m_name.str());
        if (source == "Finale of Devastation")
        {
            bool in_library = false;
            for (const Card& c : s.ActivePlayer().library)
            { if (c.m_number == candidates[i].m_number) { in_library = true; break; } }
            os << ", \"zone\": "; JsonStr(os, in_library ? "library" : "graveyard");
        }
        os << " }";
    });
    if (source == "Tooth and Nail (to hand)")
    { d.Note("reply one int per candidate (1 = take this library creature into hand), up to max_puts total. Default = the AI's pick."); }
    else if (source == "Finale of Devastation")
    { d.Note("reply one int per candidate (1 = put this library or graveyard creature onto the battlefield), at most one. Choosing none may offer a library-search choice. Default = the AI's pick."); }
    else if (source.size() >= 13 && source.compare(source.size() - 13, 13, "(put in HAND)") == 0)
    { d.Note("reply one int per candidate (1 = put this card into your hand), up to max_puts total. Default = the AI's pick."); }
    else if (source.ends_with("(put on TOP)"))
    { d.Note("Choose up to max_puts library creatures to reveal. Shuffle once, then choose their top-first order in the next prompt."); }
    else
    { d.Note("reply one int per candidate (1 = put this creature onto the battlefield), up to max_puts total. They enter in ascending candidate order. Default = the AI's pick."); }
}

// Reveillark revive decision: the player picks WHICH qualifying graveyard creature cards (printed
// power <= 2; up to `max_puts`, possibly none -- "up to two") return to the battlefield when the
// LTB resolves. Same payload + reply shape as the sac_tutor put override: candidates are graveyard
// copies (image options, graveyard order), the reply is ONE int per candidate (1 = return this
// copy), `ai_set` = the provider heuristic's default subset (pre-checked in the GUI).
static void WriteReviveDecisionJson(std::ostream& os, const GameState& s, const std::string& source,
                                    const std::vector<Card>& candidates, int max_puts,
                                    const std::vector<int>& heuristic_subset, int decision_index)
{
    std::vector<bool> is_def(candidates.size(), false);
    for (int di : heuristic_subset)
    { if (di >= 0 && di < static_cast<int>(candidates.size())) { is_def[di] = true; } }
    DecisionJson d(os, decision_index);
    d.Type("revive").Source(source).Turn(s).Board(s).Int("max_puts", max_puts);
    d.Array("ai_set", heuristic_subset.size(), [&](std::size_t i) { os << heuristic_subset[i]; });
    d.Array("candidates", candidates.size(), [&](std::size_t i)
    {
        os << "{ \"index\": " << i << ", \"def\": " << (is_def[i] ? "true" : "false")
           << ", \"name\": "; JsonStr(os, candidates[i].m_name.str()); os << " }";
    });
    d.Note("reply one int per candidate (1 = return this creature card to the battlefield), up to "
           "max_puts total. Default = the AI's pick (missing combo pieces first).");
}

// `gy_return_one`: ONE graveyard -> battlefield return with ONE alternative (Abiding Grace's end-step
// "choose one": alt = "Gain 1 life"; Emeria, the Sky Ruin's upkeep "you may": alt = "Return nothing").
// Reply 0 = the alternative, i >= 1 = return candidates[i-1] (one per graveyard copy, graveyard order).
// Enumerated indices, so it rides the existing integer --choices stream.
static void WriteGyReturnOneDecisionJson(std::ostream& os, const GameState& s, const std::string& source,
                                         const std::string& alt_text, const std::vector<Card>& candidates,
                                         int heuristic_default, int decision_index)
{
    DecisionJson d(os, decision_index);
    d.Type("gy_return_one").Source(source).Turn(s.turn_number).Board(s)
     .HeuristicDefault(heuristic_default).Str("alt_text", alt_text);
    if (g_graveyard_exile_cost_prompt > 0)
    { d.Bool("exile_cost", true).Int("cost_number", g_graveyard_exile_cost_prompt); }
    d.Array("candidates", candidates.size(), [&](std::size_t i)
    {
        os << "{ \"index\": " << (i + 1) << ", \"name\": "; JsonStr(os, candidates[i].m_name.str()); os << " }";
    });
    // Squee / Master of Death / Krovikan Horror return THEMSELVES to HAND (Recursion I21 sweep: the note said
    // "battlefield" for them).
    bool to_hand = !candidates.empty();
    for (const Card& c : candidates)
    {
        const CardDefinition* cd = CardDatabase::Instance().LookupCached(c);
        if (cd == nullptr || !(cd->params.upkeep_return_self_gy_to_hand || cd->params.endstep_return_self_gy_if_creature_above))
        { to_hand = false; break; }
    }
    d.Note(g_graveyard_exile_cost_prompt > 0
        ? "reply with the index (1..n) of a graveyard card to exile as an activation cost; two cards are exiled."
        : to_hand
        ? "reply 0 for the alternative (alt_text), or the index (1..n) of the graveyard card to return to your HAND."
        : "reply 0 for the alternative (alt_text), or the index (1..n) of the graveyard card to return to the battlefield.");
}

// Celes rummage decision: the player picks WHICH hand cards to discard ("discard any number of
// cards, then draw that many cards plus one" -- zero is legal and still draws the bonus).
// Candidates = the whole hand in hand order; ai_set = the excess-lands heuristic's picks.
static void WriteRummageDecisionJson(std::ostream& os, const GameState& s, const std::string& source,
                                     const std::vector<Card>& candidates, int max_puts,
                                     const std::vector<int>& heuristic_subset, int decision_index)
{
    std::vector<bool> is_def(candidates.size(), false);
    for (int di : heuristic_subset)
    { if (di >= 0 && di < static_cast<int>(candidates.size())) { is_def[di] = true; } }
    DecisionJson d(os, decision_index);
    d.Type("rummage").Source(source).Turn(s).Board(s).Int("max_puts", max_puts);
    d.Array("ai_set", heuristic_subset.size(), [&](std::size_t i) { os << heuristic_subset[i]; });
    d.Array("candidates", candidates.size(), [&](std::size_t i)
    {
        os << "{ \"index\": " << i << ", \"def\": " << (is_def[i] ? "true" : "false")
           << ", \"name\": "; JsonStr(os, candidates[i].m_name.str()); os << " }";
    });
    // The draw bonus is the source's (Celes +1; Cavalier of Flame none -- Recursion I21 sweep, seed 71005).
    const CardDefinition* sd = CardDatabase::Instance().Lookup(source);
    const int bonus = sd != nullptr ? sd->params.etb_discard_any_draw_bonus : 0;
    d.Note(bonus > 0
        ? "reply one int per candidate (1 = discard this card). Any number is legal, including "
          "none; you draw (discards + " + std::to_string(bonus) + ") either way. Default = the AI's pick (excess lands)."
        : std::string("reply one int per candidate (1 = discard this card). Any number is legal, including "
          "none; you draw exactly as many cards as you discard. Default = the AI's pick."));
}

// Cleanup-discard decision (#2): the player picks WHICH hand card to discard down to maximum hand
// size. Emits every hand card as an image option; the reply is the hand index to discard. One such
// decision fires per over-limit card.
static void WriteDiscardDecisionJson(std::ostream& os, const GameState& s,
                                     const std::vector<int>& hand_indices, int heuristic_default,
                                     int decision_index,
                                     const std::vector<std::pair<int, std::string>>& drew)
{
    const Player& ap = s.players[s.active_player_index];
    DecisionJson d(os, decision_index);
    // A COST/TRIGGER discard (Burning-Fist's activation, Neheb's combat trigger) reuses this
    // decision type but is NOT a hand-size shed: it is always exactly ONE card, and the cleanup
    // framing's over_by (hand - 7) goes negative on a small hand ("Select -5 cards", Minotaur
    // seed 1). The context carries the ability's source so the viewer can title it honestly.
    const bool cost_discard = !NonCleanupDiscardContext().empty();
    const bool effect_discard = cost_discard && NonCleanupDiscardIsEffect();
    d.Type("discard").Turn(s)
     .Int("over_by", cost_discard ? (effect_discard ? NonCleanupDiscardRemaining() : 1)
                                   : static_cast<int>(ap.hand.size()) - 7);
    if (cost_discard)
    {
        d.Word("discard_context", effect_discard ? "effect" : "cost");
        d.Str("source", NonCleanupDiscardContext());
    }
    d.Board(s);
    // An effect can draw before asking for a discard (Blast of Genius). Surface those
    // cards now: the game may end before another main-phase decision is emitted.
    d.Array("drew", drew.size(), [&](std::size_t i)
    {
        os << "{ \"turn\": " << drew[i].first << ", \"card\": ";
        JsonStr(os, drew[i].second);
        os << " }";
    });
    // AI's FULL cleanup-discard set (original hand indices), by simulating the shared selector forward
    // on a state copy: record the pick, erase it from the copy's hand, repeat until at max hand size.
    // Lets the viewer pre-select and commit the whole set in ONE step instead of one card per engine
    // round-trip. ai_set[0] equals heuristic_default (same selector, same starting state).
    std::vector<int> ai_set;
    if (effect_discard)
    { ai_set = NonCleanupDiscardAiSet(); }
    else if (cost_discard)
    { ai_set.push_back(heuristic_default); }
    else
    {
        GameState copy = s;
        Player& cp = copy.players[copy.active_player_index];
        std::vector<int> orig(cp.hand.size());
        for (int i = 0; i < static_cast<int>(cp.hand.size()); ++i) { orig[i] = i; }
        while (static_cast<int>(cp.hand.size()) > 7)
        {
            int idx = SelectCleanupDiscardIndex(copy, s.m_required_pieces);
            if (idx < 0 || idx >= static_cast<int>(cp.hand.size())) { break; }
            ai_set.push_back(orig[idx]);
            cp.hand.erase(cp.hand.begin() + idx);
            orig.erase(orig.begin() + idx);
        }
    }
    d.Array("ai_set", ai_set.size(), [&](std::size_t i) { os << ai_set[i]; });
    d.HeuristicDefault(heuristic_default);
    d.Array("options", hand_indices.size(), [&](std::size_t i)
    {
        int hi = hand_indices[i];
        os << "{ \"index\": " << hi << ", \"name\": ";
        JsonStr(os, (hi >= 0 && hi < static_cast<int>(ap.hand.size())) ? ap.hand[hi].m_name.str() : std::string());
        os << " }";
    });
    // "a hand index" was AMBIGUOUS and the ambiguity was load-bearing: the reply is matched against
    // `options[].index`, which is the engine's DRAW-ORDER hand index, while `me.hand` in the board
    // JSON right above is sorted ALPHABETICALLY by name. So counting positions in the displayed hand
    // yields the wrong card. Worse, an index that is not in options does NOT error -- the chooser
    // silently substitutes the heuristic pick -- so the mistake shows up as an unexplained discard
    // several turns later. That cost a Stage-5d sweep agent five wrong discards on WhiteKnights.
    d.Note("reply the `index` VALUE of one of the options below (the engine's draw-order hand index) "
           "-- NOT a position in the displayed `me.hand`, which is sorted by name. An index that is "
           "not in options is silently replaced by the AI's pick. Default = the AI's pick.");
}

static void WriteDredgeDecisionJson(std::ostream& os, const GameState& s,
                                    int player_index, const std::vector<int>& numbers,
                                    int decision_index)
{
    DecisionJson d(os, decision_index);
    const int suggestion = ResolveProvider(s).DredgeHumanDefault(s, player_index, numbers);
    d.Type("dredge").SourceLiteral("Draw replacement").Turn(s).Board(s)
     .Int("player_index", player_index).HeuristicDefault(suggestion);
    const Player& player = s.players[static_cast<std::size_t>(player_index)];
    d.Array("options", numbers.size() + 1, [&](std::size_t i)
    {
        if (i == 0) { os << "{ \"index\": 0, \"name\": \"Draw a card\" }"; return; }
        const int number = numbers[i - 1];
        const auto it = std::find_if(player.graveyard.begin(), player.graveyard.end(),
            [number](const Card& card) { return card.m_number == number; });
        os << "{ \"index\": " << i << ", \"name\": ";
        JsonStr(os, it == player.graveyard.end() ? "" : it->m_name.str());
        os << " }";
    });
    d.Note("Reply 0 to draw normally, or 1..n to mill the listed card's dredge number and return it to hand. Each draw has its own choice.");
}

// Expressive Iteration: enumerate the legal (hand_idx, exile_idx) splits over `look` looked cards
// (the remaining index -> bottom). Deterministic order, shared by the decision JSON and the chooser,
// so a --choices option index maps back to the same split.
static std::vector<std::pair<int,int>> EIAssignments(int look)
{
    std::vector<std::pair<int,int>> out;
    for (int h = 0; h < look; ++h)
        for (int e = 0; e < look; ++e)
            if (e != h) { out.emplace_back(h, e); }
    return out;
}

// Expressive Iteration decision: the player looks at the top cards and assigns one to HAND
// (banked), one to EXILE (playable this turn), the rest to the BOTTOM. Each option is one legal
// split; the reply is an option index. heur_option = the index of the AI's default split.
static void WriteEIDecisionJson(std::ostream& os, const GameState& s,
                                const std::vector<Card>& looked, int heur_option, int decision_index)
{
    const int look = static_cast<int>(looked.size());
    std::vector<std::pair<int,int>> asg = EIAssignments(look);
    DecisionJson d(os, decision_index);
    d.Type("expressive_iteration").SourceLiteral("Expressive Iteration").Turn(s).Board(s);
    d.Array("looked", static_cast<std::size_t>(look), [&](std::size_t i)
    { os << "{ \"index\": " << i << ", \"name\": "; JsonStr(os, looked[i].m_name.str()); os << " }"; });
    d.HeuristicDefault(heur_option);
    d.Array("options", asg.size(), [&](std::size_t oi)
    {
        int h = asg[oi].first, e = asg[oi].second, b = -1;
        for (int i = 0; i < look; ++i) { if (i != h && i != e) { b = i; break; } }
        os << "{ \"index\": " << oi << ", \"hand\": ";   JsonStr(os, looked[h].m_name.str());
        os << ", \"exile\": ";  JsonStr(os, looked[e].m_name.str());
        os << ", \"bottom\": "; if (b >= 0) { JsonStr(os, looked[b].m_name.str()); } else { os << "null"; }
        os << " }";
    });
    d.Note("reply an option index: 'hand' is banked, 'exile' is playable this turn, 'bottom' goes to the library bottom. Default = the AI's pick.");
}

// Retrace discard decision (Throes of Chaos): the player picks WHICH land in hand to discard as
// Retrace's additional cost. Emits the discardable lands as image options; the reply is the hand
// index to discard. One decision fires per land the retrace cast must discard (retrace = 1).
static void WriteRetraceDiscardDecisionJson(std::ostream& os, const GameState& s, const std::string& source,
                                            const std::vector<int>& hand_land_indices,
                                            int heuristic_default, int decision_index)
{
    const Player& ap = s.players[s.active_player_index];
    DecisionJson d(os, decision_index);
    d.Type("retrace_discard").Source(source).Turn(s).Board(s)
     .HeuristicDefault(heuristic_default);
    d.Array("options", hand_land_indices.size(), [&](std::size_t i)
    {
        int hi = hand_land_indices[i];
        os << "{ \"index\": " << hi << ", \"name\": ";
        JsonStr(os, (hi >= 0 && hi < static_cast<int>(ap.hand.size())) ? ap.hand[hi].m_name.str() : std::string());
        os << " }";
    });
    // Same trap as the cleanup discard above, and SHARPER here: these options are only the LANDS in
    // hand, so the indices are never the contiguous 0..n-1 that make a position-count accidentally
    // work. See the comment on WriteDiscardDecisionJson's note.
    d.Note("reply the `index` VALUE of one of the options below (the engine's draw-order hand index) "
           "-- NOT a position in this options list and NOT a position in the displayed `me.hand`, "
           "which is sorted by name. This is the land to discard as this spell's Retrace additional "
           "cost. Default = the AI's pick.");
}

// Replicate decision (Hatchery Sliver, and any Sliver spell it grants replicate to): the player picks
// HOW MANY times to pay the replicate cost when casting, each making a token copy. The AI default is
// greedy (max affordable). The reply is the chosen count in [0, max_count]; one decision fires per
// replicate-eligible cast that can afford at least one extra copy.
static void WriteReplicateDecisionJson(std::ostream& os, const GameState& s, const std::string& source,
                                       int max_count, int decision_index)
{
    DecisionJson d(os, decision_index);
    d.Type("replicate").Source(source).Turn(s).Board(s)
     .Int("max_count", max_count).HeuristicDefault(max_count);
    d.Note("reply how many times to replicate this Sliver spell (0.." + std::to_string(max_count)
           + "); each pays the replicate cost again to make a token copy. Default = replicate the maximum.");
}

// X-value decision ("target player draws X": Stroke of Genius; AccomplishedAlchemist 2026-10-19). Under
// human play X is not a plan axis -- the menu carries one representative cast per target player -- so the
// X is picked here, at the cast's payment, from EVERY legal value 0..max_x (what the live pool pays over
// the base cost right now). Reply = the X value itself (0..max_x); -1 / out of range = heuristic_default.
// `lethal_x` = the minimal X that decks the opponent (present only for the opponent target, when known);
// `library_size` / `opponent_library_size` let a client label "draw past your library" / "decks them".
static void WriteXValueDecisionJson(std::ostream& os, const GameState& s, const std::string& source,
                                    int target, int max_x, int default_x, int lethal_x, int decision_index)
{
    DecisionJson d(os, decision_index);
    if (target == 2)
    {
        // Martyr of Sands: "Reveal X white cards from your hand ... gain three times X life". The
        // chooser's lethal_x slot carries the life per revealed card.
        d.Type("x_value").Source(source).Turn(s).Board(s)
         .Word("x_kind", "reveal_gain").Int("life_per_x", lethal_x)
         .Int("min_x", 0).Int("max_x", max_x);
        d.HeuristicDefault(default_x);
        d.Note(std::string("reply how many white cards to reveal for ") + source + " (0.."
               + std::to_string(max_x) + "; you gain " + std::to_string(lethal_x)
               + " life per card), or -1 for the default (" + std::to_string(default_x) + ").");
        return;
    }
    if (target == 3)
    {
        d.Type("x_value").Source(source).Turn(s).Board(s)
         .Word("x_kind", "etb_destroy_k").Int("min_x", 0).Int("max_x", max_x);
        d.HeuristicDefault(default_x);
        d.Note("reply how many noncreature permanents Terastodon targets (0..max_x). Target choices follow. This is an enter-the-battlefield trigger, not a mana payment.");
        return;
    }
    if (target == 5)
    {
        // Guild Summit's ETB: "you may tap any number of untapped Gates you control. Draw a card for each
        // Gate tapped this way." The count; the Gates themselves follow as `target` board picks.
        d.Type("x_value").Source(source).Turn(s).Board(s)
         .Word("x_kind", "etb_tap_draw").Int("min_x", 0).Int("max_x", max_x);
        d.HeuristicDefault(default_x);
        d.Note("reply how many untapped Gates to tap (0..max_x); you draw a card for each. You then choose each Gate on the board. Tapped Gates cannot make mana this turn.");
        return;
    }
    if (target == 6)
    {
        // Well of Lost Dreams (Clerics D): "Whenever you gain life, you may pay {X}, where X is less than or equal to
        // the amount of life you gained. If you do, draw X cards." Asked once per Well per life-gain event, only when
        // {1} is payable; max_x = min(life gained, what the pool pays now, library). The lethal_x slot carries the
        // life gained.
        d.Type("x_value").Source(source).Turn(s).Board(s)
         .Word("x_kind", "lifegain_draw").Int("life_gained", lethal_x).Int("min_x", 0).Int("max_x", max_x);
        d.Int("library_size", static_cast<int>(s.ActivePlayer().library.size()));
        d.HeuristicDefault(default_x);
        d.Note("reply the X to pay for " + source + " (0.." + std::to_string(max_x) + "; you gained "
               + std::to_string(lethal_x) + " life): pay {X} generic and draw X cards. 0 declines.");
        return;
    }
    if (target == 4)
    {
        d.Type("x_value").Source(source).Turn(s).Board(s)
         .Word("x_kind", "finale").Int("min_x", 0).Int("max_x", max_x);
        d.HeuristicDefault(default_x);
        d.Note("reply the X paid for Finale of Devastation (0..max_x). A creature with mana value up to X can enter; at X=10 or more your team gains +X/+X and haste.");
        return;
    }
    d.Type("x_value").Source(source).Turn(s).Board(s)
     .Word("draw_target", target != 0 ? "opponent" : "self")
     .Int("min_x", 0).Int("max_x", max_x);
    if (target != 0 && lethal_x > 0) { d.Int("lethal_x", lethal_x); }
    d.Int("library_size", static_cast<int>(s.ActivePlayer().library.size()));
    if (s.opponent_library_dealt)
    { d.Int("opponent_library_size", static_cast<int>(s.players[1].library.size())); }
    d.HeuristicDefault(default_x);
    d.Note(std::string("reply the X to pay for ") + source + " (0.." + std::to_string(max_x) + "; "
           + (target != 0 ? "the OPPONENT draws X -- X >= lethal_x decks them"
                          : "YOU draw X -- drawing past your library loses the game")
           + "), or -1 for the default (" + std::to_string(default_x) + ").");
}

// Attach-host decision (Armored Skyhunter): the attack-dig put an Equipment onto the
// battlefield; the player picks WHICH controlled creature it attaches to (board-click, like the
// bounce picker), or -1 to leave it unattached. Rides the positional --choices stream (the
// trigger fires in chronological decision order).
static void WriteAttachHostDecisionJson(std::ostream& os, const GameState& s,
                                        const std::string& source,
                                        const std::vector<int>& legal, int heuristic_default,
                                        int decision_index)
{
    DecisionJson d(os, decision_index);
    d.Type("attach_host").Source(source).Turn(s)
     .Board(s).HeuristicDefault(heuristic_default);
    d.Array("options", legal.size(), [&](std::size_t i)
    {
        const Permanent& p = s.battlefield[legal[i]];
        os << "{ \"index\": " << i << ", \"perm_index\": " << legal[i] << ", \"name\": ";
        JsonStr(os, p.card.m_name.str());
        os << ", \"label\": "; JsonStr(os, p.card.m_name.str()); os << " }";
    });
    // TWO CONSUMERS SHARE THIS TYPE, and the note has to say which one is asking. The original is
    // Armored Skyhunter's attack-dig ("attach this put Equipment to a creature"); soulbond
    // (Silverblade Paladin) reuses the same board-click shape for "pair with a creature". Flagged by
    // the Stage-5d sweep: a soulbond prompt reading "the creature to attach the put Equipment to",
    // with no Equipment anywhere in the game, is read by humans AND by future sweep agents.
    // Discriminated on the SOURCE card's own param -- for the Skyhunter path `source` is the
    // Equipment's name (soulbond false); for soulbond it is the pairing creature's.
    const CardDefinition* sd = CardDatabase::Instance().Lookup(source);
    // `soulbond` is a FIELD, not just a note, because the viewer treats the two consumers
    // differently: a one-option Equipment attach is auto-taken (USER 2026-08-27), while a soulbond
    // pairing is ALWAYS a dialog -- "We should always be able to choose to pair with any creature OR
    // not pair at all" (USER 2026-10-06, WhiteKnights viewer seed 13 T3: the Paladin's only legal
    // partner was Adeline and the pairing was taken silently).
    d.Bool("soulbond", sd != nullptr && sd->params.soulbond);
    // A TWO-STAGE consumer names its stage (GameLogger.h g_attach_host_pick): Raubahn, Bull of Ala
    // Mhigo's attack attach asks "equipment" (source = Raubahn) and then "attacker" (source = the
    // chosen Equipment). Absent for every single-stage consumer, so their JSON is unchanged. The
    // viewer keys its wording on it, and exempts the "equipment" stage from the one-option auto-take:
    // attaching NOTHING is always on the table ("up to one"), so a lone Equipment is still a choice.
    if (g_attach_host_pick != nullptr && std::string(g_attach_host_pick) == "equipment")
    {
        d.Str("pick", "equipment");
        d.Note("reply an option index -- the Equipment you control that " + source + "'s attack "
               "trigger attaches to an attacking creature (an attached one MOVES; free -- not an equip "
               "ability), or -1 to attach NOTHING (\"up to one\"). The attacking creature is asked "
               "next. Default = the AI's pick (-1 when it would attach nothing).");
        return;
    }
    if (g_attach_host_pick != nullptr && std::string(g_attach_host_pick) == "attacker")
    {
        d.Str("pick", "attacker");
        d.Note("reply an option index -- the ATTACKING creature that " + source + " attaches to (an "
               "attacking Lizard Blades attached this way stops being a creature and leaves combat), "
               "or -1 to attach nothing after all. Default = the AI's pick (best attacker for it).");
        return;
    }
    if (sd != nullptr && sd->params.soulbond)
    {
        d.Note("reply an option index -- the unpaired creature to PAIR with (soulbond, CR 702.46b), "
               "or -1 to decline the pairing. While paired, both creatures keep the bonus for as "
               "long as you control both. Default = the AI's pick (highest effective power; a Tandem "
               "Lookout ranks a Niv first, and under MTG_NIV_LOOKOUT_NIV_ONLY waits -- -1 -- rather than "
               "pair with anything else while a Niv can still arrive).");
    }
    else
    {
        d.Note("reply an option index -- the creature to attach the put Equipment to, or -1 to "
               "leave it unattached. Default = the AI's pick (best attacker).");
    }
}

// Jitte counter-spend decision (Umezawa's Jitte): at combat, how many charge counters to spend
// on +2/+2 for this attacker. Reply = count in [0, max_count]; -1/default = greedy spend-all
// (incl. double-strike mid-step earnings). Rides the turn-keyed --jitte side-channel, NOT
// --choices (fires mid-combat; existing references replay byte-identically as greedy).
static void WriteJitteDecisionJson(std::ostream& os, const GameState& s,
                                   const std::vector<int>& attacker_indices,
                                   int max_count, int decision_index, bool mid_step)
{
    DecisionJson d(os, decision_index);
    d.Type("jitte").Turn(s).Board(s)
     .Int("max_count", max_count).Bool("mid_step", mid_step).HeuristicDefault(-1);
    d.Array("attackers", attacker_indices.size(), [&](std::size_t j)
    {
        const Permanent& p = s.battlefield[attacker_indices[j]];
        os << "{ \"name\": "; JsonStr(os, p.card.m_name.str()); os << " }";
    });
    d.Note("reply how many Jitte charge counters to spend pre-strike on +2/+2 (0..max_count; the "
           "counters the first strike earns are then banked), or -1 to spend as the counters arrive "
           "(all pre-strike, then the first strike's earnings on the regular half -- the AI's default).");
}

// True when a Jitte-carrying attacker has double strike: the only combat in which the counter spend is
// a decision a main-phase activation cannot make, because the counters its first strike earns can be
// spent on its regular-damage half (JitteDamageMath's s1). Pre-strike spending is an until-EOT pump,
// which a main-phase JitteModeAbility activation already expresses.
static bool JitteMidStepSpendable(const GameState& s, const std::vector<int>& attacker_indices)
{
    for (int idx : attacker_indices)
    {
        const Permanent& p = s.battlefield[idx];
        if (FindAttachedChargeEquip(s, p) >= 0 && CreatureHasDoubleStrike(p, s)) { return true; }
    }
    return false;
}

// Firebreathe-amount decision (#4): at combat, how many pump ACTIVATIONS to buy with leftover mana
// (Scourge {R}:+1/+0 self, Lathliss {1}{R}: team +1/+0). Reply = count in [0, max_count]; default =
// max (the current greedy spend). Rides the turn-keyed --firebreathe side-channel, NOT --choices.
static void WriteFirebreatheDecisionJson(std::ostream& os, const GameState& s,
                                         const std::vector<int>& attacker_indices,
                                         int max_count, int decision_index)
{
    DecisionJson d(os, decision_index);
    d.Type("firebreathe").Turn(s).Board(s)
     .Int("max_count", max_count).HeuristicDefault(max_count);
    d.Array("attackers", attacker_indices.size(), [&](std::size_t j)
    {
        const Permanent& p = s.battlefield[attacker_indices[j]];
        os << "{ \"name\": "; JsonStr(os, p.card.m_name.str()); os << " }";
    });
    // WHICH pumps the activations buy (AccomplishedAlchemist sweep: Ezuri's team pump "+3/+3 to every
    // Elf" read as an unexplained count). One entry per pump source we control, with its cost and effect.
    {
        std::vector<std::pair<std::string, std::string>> src;
        for (const Permanent& p : s.battlefield)
        {
            if (p.controller_index != s.active_player_index) { continue; }
            const CardDefinition* pd = CardDatabase::Instance().LookupCached(p.card);
            if (pd == nullptr) { continue; }
            const CardParams& pp = pd->params;
            if (pp.team_pump_cost.has_value())
            {
                std::string who = "creatures";
                if (!pp.team_pump_subtypes.empty())
                {
                    who = pp.team_pump_subtypes.front();   // "Elf" -> "Elves", "Dragon" -> "Dragons"
                    if (!who.empty() && who.back() == 'f') { who.pop_back(); who += "ves"; } else { who += "s"; }
                }
                src.emplace_back(p.card.m_name.str(),
                                 pp.team_pump_cost->ToDisplayString() + ": " + who + " you control get +"
                                 + std::to_string(pp.team_pump_power) + "/+" + std::to_string(pp.team_pump_tough));
            }
            // Migloz's oil pump is a searched MAIN-PHASE activation (ActivatePump mode 7), never bought here.
            else if (pp.firebreathing_cost.has_value() && pp.firebreathing_remove_oil_counters <= 0)
            {
                src.emplace_back(p.card.m_name.str(),
                                 pp.firebreathing_cost->ToDisplayString() + ": this creature gets +"
                                 + std::to_string(std::max(1, pp.firebreathing_power)) + "/+"
                                 + std::to_string(pp.firebreathing_tough));   // Nirkana: +1/+1
            }
        }
        d.Array("pump_sources", src.size(), [&](std::size_t j)
        {
            os << "{ \"name\": "; JsonStr(os, src[j].first);
            os << ", \"effect\": "; JsonStr(os, src[j].second); os << " }";
        });
    }
    d.Note("reply how many pump activations to buy with leftover combat mana (0.."
           + std::to_string(max_count) + "); each is one activation of a pump_sources ability "
           "(a team pump hits every matching attacker). Default = spend the maximum.");
}

// Storage-land tap-vs-charge decision (#6, Dwarven Hold / Mercadian Bazaar): a charged storage land can
// either BURST this turn (tap, spend counters as {R}) or CHARGE (stay untapped -> +1 counter at end of
// turn). Reply = 1 to HOLD (charge / build the battery), 0 to allow the normal tap/burst. Default = 0
// (the current heuristic: burst when a committed line needs it, reserve otherwise). Rides the
// (turn, land number)-keyed --storage-hold side-channel, NOT --choices.
static void WriteStorageHoldDecisionJson(std::ostream& os, const GameState& s,
                                         const Permanent& land, int counters, int decision_index)
{
    DecisionJson d(os, decision_index);
    d.Type("storage_hold").Turn(s).Str("land", land.card.m_name.str());
    // Side-channel key: the land's BATTLEFIELD INDEX (its position in state.battlefield). Unique per
    // permanent and deterministic across the stateless replay (same seed/choices/holds => same board =>
    // same index at this consult), so it distinguishes two storage lands charged the same turn -- unlike
    // the card m_number, which is 0 for a played land and whose preservation would perturb the autonomous
    // behaviour digest. Computed from the reference's position (land is always an element of s.battlefield).
    d.Int("land_idx", static_cast<int>(&land - s.battlefield.data()));
    d.Int("counters", counters).HeuristicDefault(0);
    // Charge-mode drives the decision TIMING: "upkeep_if_tapped" (Dwarven Hold) is decided PRE-DRAW
    // (at upkeep -- the human commits without seeing this turn's draw); "tap" (Mercadian Bazaar) is a
    // post-draw main-phase tap. The viewer uses pre_draw to label the harder blind commitment.
    const CardDefinition* ld = CardDatabase::Instance().LookupCached(land.card);
    const bool pre_draw = ld && ld->params.storage_charge_mode == "upkeep_if_tapped";
    d.Str("charge_mode", ld ? ld->params.storage_charge_mode : std::string());
    d.Bool("pre_draw", pre_draw).Board(s);
    d.Note(std::string("reply 1 to HOLD this storage land untapped this turn (charge it: +1 counter at"
                       " end of turn), or 0 to let it tap/burst as needed. ")
           + (pre_draw
              ? "NOTE: decided at UPKEEP, BEFORE your draw -- you commit without seeing this turn's card."
              : "Holding forgoes bursting now to build toward a bigger future burst."));
}

// Land-entry decision (shock lands, and reveal lands like Frostboil Snarl): as the land enters you may
// pay a cost to have it enter UNTAPPED, or let it enter tapped. Shock lands pay `pay_life` life; reveal
// lands reveal a card of one of `reveal_types` (a land type, or a creature type for Fortified Beachhead) already in hand -- free, but shown as a choice. The AI
// default (heuristic_default = 1 untapped / 0 tapped) is: shock -> pay iff mana is needed this turn;
// reveal -> reveal iff able. The reply is 1 (enter untapped, pay the cost) or 0 (enter tapped).
static void WriteLandEntryDecisionJson(std::ostream& os, const GameState& s, const std::string& source,
                                       int pay_life, const std::vector<std::string>& reveal_types,
                                       bool heuristic_untapped, int decision_index)
{
    DecisionJson d(os, decision_index);
    d.Type("land_entry").Source(source).Turn(s).Board(s).Int("pay_life", pay_life);
    d.Array("reveal_types", reveal_types.size(), [&](std::size_t i) { JsonStr(os, reveal_types[i]); });
    d.HeuristicDefault(heuristic_untapped ? 1 : 0);
    // Name WHAT is revealed, from reveal_types: a Snarl reveals "an Island or a Mountain card",
    // Fortified Beachhead "a Soldier card" (Soldiers 5d sweep: the note said "a matching land" for a
    // creature-type reveal). Each type takes its own article, as the oracle text reads.
    std::string reveal_what;
    for (std::size_t i = 0; i < reveal_types.size(); ++i)
    {
        const std::string& t = reveal_types[i];
        if (i > 0) { reveal_what += (i + 1 == reveal_types.size()) ? " or " : ", "; }
        const bool vowel = !t.empty() && std::string("AEIOUaeiou").find(t[0]) != std::string::npos;
        reveal_what += (vowel ? "an " : "a ") + t;
    }
    reveal_what = reveal_what.empty() ? std::string("reveal a matching card from your hand")
                                      : "reveal " + reveal_what + " card from your hand";
    d.Note("reply 1 to enter UNTAPPED ("
           + (pay_life > 0 ? "pay " + std::to_string(pay_life) + " life" : reveal_what)
           + "), or 0 to enter tapped. Default = the AI's pick.");
}


// Parse a --validate-line spec into a LineSpec. Tokens are ';'-separated; each is
// "land=<name>", "landafter=<name>" (the land played AFTER the casts -- Plan::land_slot -1),
// "landtop=<name>" (the land is the library TOP -- Plan::land_from_top, Courser of Kruphix),
// "landat=all" | "landat=<k>" (POSITION modifier for the line's land, hand or top: after all the
// casts, or right after the line's k-th cast -- Plan::land_slot),
// "cast=<name>", "act=<board source name>" (a cast= that must be an ACTIVATION), "vial=<name>", "retrace=<name>", "landsedge=<n>",
// "sacout=<outlet name>" (repeat for repeat activations),
// "equip=<equipment name>[#<source m_number>][@<host m_number>]",
// "attachall=<name>", "equipallfree=<host m_number>", "sfput=<equipment name>",
// "jittemode=<1|2>", "gyexile=<1|2>",
// "channel=<card name>", "cycle=<card name>" (cycle it from hand), "sacdraw=<land name>",
// "tap=<name>#<m_number>:<W|U|B|R|G|C>" (the manual tap/pay fallback --
// docs/design/viewer-manual-tap-pay.md), or the bare word "pass". Card
// names may contain spaces and commas (no MTG name contains ';' or '='), so they pass through
// verbatim.
static TurnSolver::LineSpec ParseLineSpec(const std::string& spec)
{
    TurnSolver::LineSpec ls;
    std::stringstream ss(spec);
    std::string tok;
    while (std::getline(ss, tok, ';'))
    {
        // trim surrounding whitespace
        size_t b = tok.find_first_not_of(" \t");
        size_t e = tok.find_last_not_of(" \t");
        if (b == std::string::npos) { continue; }
        tok = tok.substr(b, e - b + 1);
        if (tok == "pass") { ls.pass = true; continue; }
        auto eq = tok.find('=');
        if (eq == std::string::npos) { continue; }
        std::string key = tok.substr(0, eq);
        std::string val = tok.substr(eq + 1);
        if      (key == "land")      { ls.has_land = true; ls.land = val; }
        // "landafter=<name>": the same land, played AFTER the line's casts (Plan::land_slot -1)
        // -- "cast Rampaging Baloths, then play the Forest". `land=` keeps meaning land-FIRST, so
        // every saved reference replays unchanged.
        else if (key == "landafter") { ls.has_land = true; ls.land = val; ls.land_slot = TurnSolver::kLandSlotAfterCasts; }
        // "landtop=<name>": the land is the library TOP (Plan::land_from_top, Courser of Kruphix).
        // `land=` / `landafter=` keep meaning a HAND copy, so every saved reference replays unchanged.
        else if (key == "landtop")   { ls.has_land = true; ls.land = val; ls.land_from_top = true; }
        else if (key == "landexile")
        {
            const auto pin = val.rfind('#');
            ls.has_land = true;
            ls.land = val.substr(0, pin);
            if (pin != std::string::npos)
            {
                try
                {
                    const std::string number = val.substr(pin + 1);
                    std::size_t used = 0;
                    ls.land_exile_number = std::stoi(number, &used);
                    if (used != number.size() || ls.land_exile_number <= 0) { ls.land_exile_number = -1; }
                }
                catch (...) { ls.land_exile_number = -1; }
            }
            else { ls.land_exile_number = -1; }
        }
        // "landat=all" / "landat=<k>": POSITION modifier for whichever land token the line carries --
        // after all the casts, or right after the line's k-th cast (click order; CheckLine maps k onto
        // Plan::land_slot's watcher count). `landtop=<name>;landat=all` is a top land after the casts
        // (`landafter=` names only a hand copy, and keeps doing so).
        else if (key == "landat")
        {
            if (val == "all") { ls.land_slot = TurnSolver::kLandSlotAfterCasts; }
            else
            {
                ls.land_at_cast = std::max(0, std::atoi(val.c_str()));
                ls.land_at_raw  = ls.land_at_cast;   // 0 kept: a Karoo before every cast (Plan::land_slot <= -2)
            }
        }
        // "seq=<step>|<step>|...": the viewer's "**" whole-sequence pin for THIS line (the committing
        // segment, one `<verb>=<name>` step per queued entry in queue order -- linebuild.js
        // validationLine). Not a matching key: CheckLine matches as always, and the validation then
        // previews the commit in exactly this order (ValidateHumanSequence below) so a step that
        // cannot be applied where it was queued is rejected HERE, with its reason, instead of being
        // dropped at the commit. Absent on every line written before 2026-10-22.
        else if (key == "seq")
        {
            std::stringstream ss(val);
            std::string step;
            while (std::getline(ss, step, '|'))
            {
                if (step.empty()) { continue; }
                // The on-demand crack is not a step (see `sacout` below).
                if (step.rfind("sacout=", 0) == 0)
                {
                    const CardDefinition* od = CardDatabase::Instance().Lookup(step.substr(7));
                    if (od && IsOnDemandSacDef(*od)) { continue; }
                }
                ls.sequence.push_back(step);
            }
        }
        else if (key == "cast")      { ls.casts.push_back(val); }
        else if (key == "casttop")   { ls.casts.push_back(val); ls.cast_tops.push_back(val); }
        else if (key == "castexile") { ls.casts.push_back(val); ls.cast_exiles.push_back(val); }
        else if (key == "act")       { ls.casts.push_back(val); ls.board_acts.push_back(val); }  // board activation
        else if (key == "landsedge") { ls.lands_edge = std::atoi(val.c_str()); }
        else if (key == "delve")
        {
            const std::size_t colon = val.rfind(':');
            if (colon != std::string::npos)
            {
                const std::string cnt = val.substr(colon + 1);
                ls.delve_counts.emplace_back(val.substr(0, colon), cnt == "max" ? -1 : std::atoi(cnt.c_str()));
            }
        }
        else if (key == "vial")      { ls.vial_deploys.push_back(val); }
        else if (key == "retrace")   { ls.retrace_casts.push_back(val); }
        // "gycast=<name>": a Lurrus graveyard cast. It matches the same CastFromGraveyard action set as
        // retrace= (a retrace card is never a permanent, so one name can never mean both).
        else if (key == "gycast")    { ls.retrace_casts.push_back(val); }
        // An ON-DEMAND source's crack (Lotus Bloom, Lake of the Dead) is the payer's, never a plan action
        // (IsOnDemandSacDef; USER 2026-11-04 "it should be on-demand and only done that way"): a recorded
        // `sacout=` of one is implicit payment now, so it is dropped here -- the payer cracks it at the cast
        // that needs it. Every other outlet keeps its token.
        else if (key == "sacout")
        {
            const CardDefinition* od = CardDatabase::Instance().Lookup(val);
            if (!(od && IsOnDemandSacDef(*od))) { ls.sac_outlets.push_back(val); }
        }
        else if (key == "attachall") { ls.attach_all.push_back(val); }    // Balan attach-all
        else if (key == "sfput")     { ls.sf_puts.push_back(val); }       // Stoneforge put (card name)
        else if (key == "auraswap")  { ls.aura_swaps.push_back(val); }    // Arcanum Wings' swap (Aura in)
        else if (key == "jittemode") { ls.jitte_modes.push_back(std::atoi(val.c_str())); }
        else if (key == "figure")
        {
            const auto hash = val.find('#');
            ls.figure_modes.push_back({ std::atoi(val.substr(0, hash).c_str()),
                hash == std::string::npos ? 0 : std::atoi(val.substr(hash + 1).c_str()) });
        }
        // "equipallfree=<host m_number>": the mass-attach bundle. 0 (or an unparseable value) is
        // the "any host" wildcard every other verb already honours, which is what lets a scenario
        // fixture ask for the gesture without hard-coding a card number.
        else if (key == "equipallfree")
        { ls.equip_all_free.push_back(std::atoi(val.c_str())); }
        // "equip=<name>[#<source num>][@<host num>]": equip an Equipment already in play. The two
        // optional m_numbers pin WHICH copy attaches to WHICH creature -- see LineSpec::EquipSpec.
        // No MTG card name contains '#' or '@', so splitting on them cannot tear a name in half;
        // a bare "equip=<name>" still parses to the any-source/any-host wildcard it always was.
        else if (key == "equip")
        {
            TurnSolver::LineSpec::EquipSpec es;
            const size_t at = val.rfind('@');
            if (at != std::string::npos)
            { es.host = std::atoi(val.c_str() + at + 1); val = val.substr(0, at); }
            const size_t hash = val.rfind('#');
            if (hash != std::string::npos)
            { es.source = std::atoi(val.c_str() + hash + 1); val = val.substr(0, hash); }
            es.name = val;
            ls.equips.push_back(std::move(es));
        }
        else if (key == "gyexile")   { ls.gy_exiles.push_back(std::atoi(val.c_str())); }  // Deathrite mode
        else if (key == "gyreturn")  { ls.gy_returns.push_back(val); }    // Haven rebuy (returned card)
        else if (key == "gyplay")    { ls.gy_plays.push_back(val); }      // Kaldring gy-play (played card)
        else if (key == "companion") { ls.companion_hands.push_back(val); }
        else if (key == "companioncast") { ls.companion_casts.push_back(val); }
        else if (key == "channel")   { ls.channels.push_back(val); }      // from-hand channel ability
        else if (key == "cycle")     { ls.cycles.push_back(val); }        // cycle a card from hand (DigDraw)
        else if (key == "sacdraw")   { ls.sac_draws.push_back(val); }     // sacrifice a land to draw (DigDraw)
        // Adventure (CR 715): cast the adventure half rather than the creature. See LineSpec.
        else if (key == "adventure") { ls.adventures.push_back(val); }
        // Kicker (CR 702.33): PAY the kicker on this cast. See LineSpec::kickeds -- like
        // adventure=, and unlike every optional verb, an absent key MEANS "unkicked" and is
        // enforced, because by card name the two modes are the same cast.
        else if (key == "kicked")    { ls.kickeds.push_back(val); }
        // Buyback (CR 702.27): PAY the buyback on this cast. See LineSpec::buybacks -- the kicked= shape.
        else if (key == "buyback")   { ls.buybacks.push_back(val); }
        else if (key == "suspend")   { ls.suspends.push_back(val); }      // from-hand Suspend (Lotus Bloom)
        else if (key == "animate")   { ls.animates.push_back(val); }      // Mutavault "{1}: 2/2"
        else if (key == "taptoken")  { ls.tap_tokens.push_back(val); }    // Sliver Hive "{5},{T}: token"
        else if (key == "taplife")   { ls.tap_lifes.push_back(val); }     // Wellwisher "{T}: gain 1 per Elf"
        else if (key == "landsearch"){ ls.land_searches.push_back(val); }
        else if (key == "steal")     { ls.steals.push_back(val); }       // Captivating Vampire's steal (Vampires B)
        else if (key == "tapgain")   { ls.tap_gains.push_back(val); }    // Ancestor's Prophet (Clerics C)
        else if (key == "sacnamed")  { ls.sac_nameds.push_back(val); }   // Shadowborn Apostle (the Demon)
        else if (key == "transform") { ls.transforms.push_back(val); }
        // Morph (CR 702.37a): this cast of <name> is the face-down cast (facedown=) / the face-down cast turned
        // face up at once (facedownup=). See LineSpec::face_downs -- like kicked=, an absent key MEANS the hard
        // cast and is enforced, because by card name the three modes are the same cast.
        else if (key == "facedown")   { ls.face_downs.push_back(val); }
        else if (key == "facedownup") { ls.face_down_ups.push_back(val); }
        else if (key == "faceup" || key == "face_up") { ls.face_ups.push_back(val); }   // morph: turn <real name> face up   // Bloodline Keeper's {B} transform // Wilds / Myriad / Khalni crack
        // "pod=<fetch>[#<victim num>]": Birthing Pod activation (fetch name + optional victim id).
        else if (key == "pod")
        {
            TurnSolver::LineSpec::PodSpec ps;
            const size_t hash = val.rfind('#');
            if (hash != std::string::npos)
            { ps.victim = std::atoi(val.c_str() + hash + 1); val = val.substr(0, hash); }
            ps.fetch = val;
            ls.pods.push_back(std::move(ps));
        }
        else if (key == "ooze")      { ls.ooze_exiles.push_back(val); }   // Scavenging Ooze exile
        else if (key == "eternalize") { ls.eternalizes.push_back(val); }  // Timeless Witness (graveyard)
        else if (key == "unearth")    { ls.unearths.push_back(val); }     // Hellspark Elemental (graveyard)
        // "tap=<name>#<m_number>:<W|U|B|R|G|C>" (or a filter's multi-letter output, ":UR"): the MANUAL
        // TAP/PAY fallback -- tap this source for this face into the float before the line's payments
        // run. Parsed by the SHARED reader
        // (ManaPayment.h), which is the same one AIEngine's --cast-order full-order walk uses, so
        // one token string cannot mean two different things on the validate and commit paths.
        // A MALFORMED token is pushed anyway (with an empty name) rather than skipped like every
        // other verb here: a pre-tap the human wrote and the engine silently dropped is precisely
        // the mis-allocation this fallback exists to fix, so it must come back as a REJECTION.
        else if (key == "tap")
        {
            TurnSolver::PreTap pt;
            ParseHumanPreTapToken(tok, pt);
            ls.pre_taps.push_back(std::move(pt));
            // Where it stands among the line's board activations (CheckPreTapsPositional, item B (c)).
            ls.pre_tap_acts_before.push_back(static_cast<int>(ls.board_acts.size()));
        }
        // "blink=<outlet>[@<target num>]": Emiel / Eldrazi Displacer exile-and-return. Same '@'
        // convention as equip= (no MTG name contains it), and a bare "blink=<outlet>" is the
        // any-target wildcard. See LineSpec::BlinkSpec.
        else if (key == "blink")
        {
            TurnSolver::LineSpec::BlinkSpec bs;
            // Optional "*<count>" tail, parsed BEFORE the '@' so "Emiel@42*9" splits correctly.
            // '*' cannot occur in an MTG card name, same argument as '@'. Absent = 0 = wildcard,
            // which is what keeps every pre-existing `blink=<outlet>@<target>` reference matching.
            const size_t star = val.rfind('*');
            if (star != std::string::npos)
            { bs.count = std::atoi(val.c_str() + star + 1); val = val.substr(0, star); }
            const size_t at = val.rfind('@');
            if (at != std::string::npos)
            { bs.target = std::atoi(val.c_str() + at + 1); val = val.substr(0, at); }
            bs.name = val;
            ls.blinks.push_back(std::move(bs));
        }
        // "untapact=<source>[#<source num>][@<target num>]": an activated untapper (Crab Umbra,
        // Galvanic Alchemist's soulbond grant, Staff of Domination, Seedcradle Witch). The equip=
        // '#'/'@' convention: both numbers optional, 0 = wildcard. See LineSpec::UntapActSpec.
        // "untaploop=..." (chunk C2b): the same shape, naming the closed-form LOOP variant.
        else if (key == "untapact" || key == "untaploop")
        {
            TurnSolver::LineSpec::UntapActSpec us;
            us.loop = (key == "untaploop");
            const size_t at = val.rfind('@');
            if (at != std::string::npos)
            { us.target = std::atoi(val.c_str() + at + 1); val = val.substr(0, at); }
            const size_t hash = val.rfind('#');
            if (hash != std::string::npos)
            { us.source = std::atoi(val.c_str() + hash + 1); val = val.substr(0, hash); }
            us.name = val;
            ls.untap_acts.push_back(std::move(us));
        }
        // "tapdraw=<source>": a {T}-draw board activation (PermAbilityMode::TapDraw) whose SOURCE
        // is a castable nonland card (Staff of Domination's "{5}, {T}: Draw a card") -- the
        // taplife= reason. A LAND tap-draw source keeps the verbless cast= matching.
        else if (key == "tapdraw")   { ls.tap_draws.push_back(val); }
        else if (key == "selfping")  { ls.self_pings.push_back(val); }    // Stuffy Doll "{T}: 1 damage to itself"
        else if (key == "tapping")   { ls.tap_pings.push_back(val); }     // a tap pinger's manual {T} (human play)
        else if (key == "teampump")  { ls.team_pumps.push_back(val); }    // a main-phase team pump (human play, mode 9)
    }
    return ls;
}

// THE VALIDATION PREVIEWS THE COMMIT IN THE HUMAN'S ORDER (review of the "**" pin, 2026-10-22: "an
// unpayable order must be rejected at validation with its reason, not dropped at commit"). A line that
// carries its "**" sequence (`seq=`, linebuild.js validationLine) is matched by CheckLine as always;
// then, for the matched plan (or each `choose` variant), the commit is previewed through the SAME body
// the commit runs (PrepareHumanCommit: the pin, the "your order cannot pay" fallback, one trial apply of
// what would really be applied). A queued step that matches nothing or could mean two plays, a cast the
// order cannot pay at its position (USER 2026-10-22: rejected, never reordered -- "The user should make
// their line playable"), or a step that does not happen where it was queued (an equip with no mana yet, a
// Land's Edge discard of a land not in hand, a land that cannot be played) makes the line ILLEGAL here,
// with every reason -- the commit would otherwise drop it. Human play only; a line
// without `seq=` (every line written before 2026-10-22, and every one-step line) is untouched.
// THE ONE-STEP LINE IS PREVIEWED TOO (Q37, USER 2026-10-29: "Seething Song plans should error properly if cast
// with 1 mana"). A line of a single step carries no `seq=` (there is no order to keep), so it skipped the preview
// below -- and TurnSolver's order-free ritual affordability credit (a ritual's float counts toward its OWN cost:
// load-bearing as a PROPOSAL in the autonomous search, whose re-sim verifies it) enumerates "cast: Seething Song"
// off one Mountain. CheckLine matched that plan, the viewer committed it, and the commit dropped the cast and
// rolled the line back with a generic "not enough mana". Now such a line previews the commit exactly as the
// commit will run it (PrepareHumanCommit with the empty pin an unpinned segment commits under, one trial apply)
// and a cast or activation the apply drops makes it ILLEGAL here, with the board's own reason ("Seething Song
// costs {2}{R}; only 1 mana available"). The menu is untouched -- the plan stays offered at the same index, so
// every saved reference replays as recorded -- and the autonomous search never reaches this (human play only).
// SCOPE: exactly the gap -- a line with no land step whose plan is ONE action. The viewer pins every line of two
// or more steps (`seq=`, previewed below in the human's order), and an unpinned multi-step line (a scenario, an
// old client) is not previewed: its trial, with the choosers nulled and no human cast order, under-reports what a
// commit realises (the untapper-hoisted Reality Spasm line of hinata_spasm_hoisted_before_sol_ring, the Karoo
// float of bruna_human_karoo_float_legacy), and a false "cannot be paid" would block a line the board can play.
static void ValidateUnpinnedHumanLine(const GameState& s, bool is_pre, const TurnSolver::LineSpec& spec,
                                      const std::vector<TurnSolver::Plan>& plans, TurnSolver::LineCheck& chk)
{
    using Vd = TurnSolver::LineCheck::Verdict;
    if (spec.has_land) { return; }
    auto problems = [&](int idx, std::string& first_drop) -> std::vector<std::string>
    {
        std::vector<std::string> out;
        if (idx < 0 || idx >= static_cast<int>(plans.size())) { return out; }
        if (plans[static_cast<std::size_t>(idx)].actions.size() != 1) { return out; }   // one-step plans only
        const HumanCommitPreview pv =
            PrepareHumanCommit(s, plans[static_cast<std::size_t>(idx)], std::vector<std::string>{}, is_pre, true);
        for (std::size_t k = 0; k < pv.dropped.size(); ++k)
        {
            const std::string& why = k < pv.dropped_reasons.size() ? pv.dropped_reasons[k] : std::string();
            out.push_back(why.empty() ? pv.dropped[k] + " cannot be paid" : why);
            if (first_drop.empty()) { first_drop = pv.dropped[k]; }
        }
        return out;
    };
    auto reject = [&](const std::vector<std::string>& why, const std::string& first_drop) {
        std::string r;
        for (const std::string& x : why) { r += (r.empty() ? "" : "; ") + x; }
        chk.verdict       = Vd::Illegal;
        chk.failed_action = first_drop.find(" (activation)") != std::string::npos ? first_drop : "cast " + first_drop;
        chk.reason        = "this line cannot be paid: " + r;
        chk.variants.clear();
        chk.plan_index    = -1;
    };
    if (chk.verdict == Vd::Accept)
    {
        std::string first_drop;
        const std::vector<std::string> why = problems(chk.plan_index, first_drop);
        if (!why.empty()) { reject(why, first_drop); }
        return;
    }
    std::vector<TurnSolver::LineVariant> keep;
    std::vector<std::string> first_why;
    std::string first_drop;
    for (const TurnSolver::LineVariant& v : chk.variants)
    {
        std::string fd;
        const std::vector<std::string> why = problems(v.plan_index, fd);
        if (why.empty()) { keep.push_back(v); }
        else if (first_why.empty()) { first_why = why; first_drop = fd; }
    }
    if (keep.empty()) { reject(first_why, first_drop); return; }
    chk.variants = std::move(keep);   // (the "**" preview below keeps a Choose the same way)
}

// `unpaid_order` (optional): when the line is rejected because the queued order cannot PAY (a cast
// unpayable at its position, or one the trial commit drops), the plan that commit would have applied --
// the human's order -- so the validation can ask the mana oracle whether ANY taps pay it.
static void ValidateHumanSequence(const GameState& s, bool is_pre, const TurnSolver::LineSpec& spec,
                                  const std::vector<TurnSolver::Plan>& plans, TurnSolver::LineCheck& chk,
                                  std::optional<TurnSolver::Plan>* unpaid_order = nullptr)
{
    using Vd = TurnSolver::LineCheck::Verdict;
    if (!HumanPlayActive()) { return; }
    if (chk.verdict != Vd::Accept && chk.verdict != Vd::Choose) { return; }
    if (spec.sequence.empty()) { ValidateUnpinnedHumanLine(s, is_pre, spec, plans, chk); return; }
    std::vector<std::string> ord{ "**" };
    ord.insert(ord.end(), spec.sequence.begin(), spec.sequence.end());
    std::optional<TurnSolver::Plan> first_unpaid;
    // THE HISTORY LINE IS THE LINE THE COMMIT PLAYS (Morph; USER 2026-11-13: "It worked, but the history still
    // shows the other order for some reason."). The viewer writes an accepted line's matched_summary (or the
    // committed variant's label) into its history, and both were the ENUMERATED plan's summary -- the plan's own
    // action order -- while the commit plays the pinned plan (pv.plan: the queued steps in queue order, with
    // whatever nobody queued placed by ApplyHumanSequencePin). So both are relabelled from pv.plan. Display only:
    // plan_index, the verdict and every recorded field are untouched.
    auto relabel = [&](int idx, const TurnSolver::Plan& pinned, std::string& label)
    {
        const TurnSolver::Plan& orig = plans[static_cast<std::size_t>(idx)];
        const bool swap = is_pre && TurnSolver::HumanSwapDefersToCombat(s, orig) >= 0;
        const std::string was = TurnSolver::PlanLineSummary(orig, s, swap);
        if (label.compare(0, was.size(), was) != 0) { return; }   // not a summary-prefixed label: leave it
        label = TurnSolver::PlanLineSummary(pinned, s, swap) + label.substr(was.size());
    };
    auto problems = [&](int idx, std::string* label = nullptr) -> std::vector<std::string>
    {
        std::vector<std::string> out;
        if (idx < 0 || idx >= static_cast<int>(plans.size())) { return out; }
        const HumanCommitPreview pv = PrepareHumanCommit(s, plans[static_cast<std::size_t>(idx)], ord, is_pre, true);
        if (label != nullptr && pv.sequence && !pv.fallback) { relabel(idx, pv.plan, *label); }
        if ((pv.unpayable || !pv.dropped.empty()) && !first_unpaid) { first_unpaid = pv.plan; }
        out = pv.errors;
        if (!pv.unpayable)   // (an unpayable order's errors already name each cast it cannot pay)
        {
            for (const std::string& d : pv.dropped)
            { out.push_back("cast " + d + ": it cannot be paid at its position in your order"); }
        }
        out.insert(out.end(), pv.failed.begin(), pv.failed.end());
        return out;
    };
    auto join = [](const std::vector<std::string>& v) {
        std::string r;
        for (const std::string& x : v) { r += (r.empty() ? "" : "; ") + x; }
        return r;
    };
    auto reject = [&](const std::vector<std::string>& why) {
        if (unpaid_order != nullptr) { *unpaid_order = first_unpaid; }
        chk.verdict       = Vd::Illegal;
        chk.failed_action = why.empty() ? std::string() : why.front().substr(0, why.front().find(':'));
        chk.reason        = "your order cannot be played as queued: " + join(why);
        chk.variants.clear();
        chk.plan_index    = -1;
    };
    if (chk.verdict == Vd::Accept)
    {
        std::string label = chk.matched_summary;
        const std::vector<std::string> why = problems(chk.plan_index, &label);
        if (!why.empty()) { reject(why); return; }
        // ...and the accepted variant's label (the "— <sub-decisions>" suffix kept), so the two never disagree.
        for (TurnSolver::LineVariant& v : chk.variants)
        {
            if (v.plan_index == chk.plan_index && v.label.compare(0, chk.matched_summary.size(), chk.matched_summary) == 0)
            { v.label = label + v.label.substr(chk.matched_summary.size()); }
        }
        chk.matched_summary = label;
        return;
    }
    std::vector<TurnSolver::LineVariant> keep;
    std::vector<std::string> first_why;
    for (const TurnSolver::LineVariant& v : chk.variants)
    {
        std::string label = v.label;
        const std::vector<std::string> why = problems(v.plan_index, &label);
        if (why.empty()) { keep.push_back(v); keep.back().label = label; }
        else if (first_why.empty()) { first_why = why; }
    }
    if (keep.empty()) { reject(first_why); return; }
    chk.variants = std::move(keep);
}

// ---- --claude-play side-channel spec parsers ----------------------------------------------------
// Each turns one CLI string into the lookup its chooser consults. Pure string -> map: they touch no
// game state, and they were inline blocks inside RunClaudePlay. Every one of them SKIPS a malformed
// token rather than failing -- deliberate (a replay should not die on a stale spec), and preserved.

// --force-mulligan's parser now lives in runner/GoldFishRunner.h (ParseForcedMulliganSpec), so the
// CLI and the pooled batch runner share one implementation of the spec format.

// --firebreathe "<turn>:<count>,..." -> turn -> pump count.
std::map<int, int> ParseFirebreatheSpec(const std::string& firebreathe_spec)
{
    std::map<int, int> firebreathe_by_turn;
    std::stringstream fs(firebreathe_spec);
    std::string ftok;
    while (std::getline(fs, ftok, ','))
    {
        auto fc = ftok.find(':');
        if (fc == std::string::npos) { continue; }
        try { firebreathe_by_turn[std::stoi(ftok.substr(0, fc))] = std::stoi(ftok.substr(fc + 1)); }
        catch (...) { /* skip malformed token */ }
    }
    return firebreathe_by_turn;
}

// --cast-order "<ord>:A|B|C;<ord>:X|Y" -> main-phase ordinal -> card names, in cast order. Names are
// pipe-separated because ',' appears inside real card names.
std::map<int, std::vector<std::string>> ParseCastOrderSpec(const std::string& cast_order_spec)
{
    std::map<int, std::vector<std::string>> cast_order_by_main;
    std::stringstream cs(cast_order_spec);
    std::string entry;
    while (std::getline(cs, entry, ';'))
    {
        auto colon = entry.find(':');
        if (colon == std::string::npos) { continue; }
        int ord = 0;
        try { ord = std::stoi(entry.substr(0, colon)); }
        catch (...) { continue; }
        std::vector<std::string> names;
        std::stringstream ns(entry.substr(colon + 1));
        std::string nm;
        while (std::getline(ns, nm, '|')) { if (!nm.empty()) { names.push_back(nm); } }
        if (!names.empty()) { cast_order_by_main[ord] = std::move(names); }
    }
    return cast_order_by_main;
}

// --force-attackers "<turn>:A|B;<turn>:" -> turn -> the recorded attacker names for that combat
// (empty after ':' = attack with nobody). Same pipe/semicolon discipline as --cast-order (card
// names carry commas, never '|' or ';'). Turns NOT listed keep the natural declaration -- absence
// and "no attack" are different statements, which is why an empty name list is preserved as an
// entry rather than skipped.
std::map<int, std::vector<std::string>> ParseForceAttackersSpec(const std::string& spec)
{
    std::map<int, std::vector<std::string>> attackers_by_turn;
    std::stringstream cs(spec);
    std::string entry;
    while (std::getline(cs, entry, ';'))
    {
        auto colon = entry.find(':');
        if (colon == std::string::npos) { continue; }
        int turn = 0;
        try { turn = std::stoi(entry.substr(0, colon)); }
        catch (...) { continue; }
        std::vector<std::string> names;
        std::stringstream ns(entry.substr(colon + 1));
        std::string nm;
        while (std::getline(ns, nm, '|')) { if (!nm.empty()) { names.push_back(nm); } }
        attackers_by_turn[turn] = std::move(names);
    }
    return attackers_by_turn;
}

// --tap-pref "<turn>:<pre|post>[:<ordinal>]:<card#>,<card#>;..." -> (turn, is_post_main, ordinal) ->
// the CARD NUMBERS of the sources the RECORDING tapped in that main phase (the tapped-delta between
// two same-phase recorded frames). The payment greedy prefers those sources; see TapPrefChooser
// (GameLogger.h). Two accepted forms per ';'-entry:
//   "turn:pre|post:num,num"          -- phase-scoped (ordinal -1 = every payment of the phase)
//   "turn:pre|post:ordinal:num,num"  -- ORDINAL-scoped: only payments of the committed line chosen
//                                       at that main ordinal (g_play_cur_main_ordinal)
// The ordinal form exists because a phase-scoped pref is payment-BLIND: Fluctuator s10_gi9's
// recording tapped Canyon Slough for the Fluctuator and Fetid Pools only LATER for Unearth, and
// the aggregated "prefer {both}" spent both on the first {2} -- stranding the recorded Unearth's
// {B} and killing the reference replay. Keyed per tuple, each payment prefers only the sources its
// own bracketing frames witnessed.
//
// THESE ARE CARD NUMBERS (Card::m_number), NOT battlefield indices, and the difference is the whole
// point. The old form pinned a position in `state.battlefield` -- a vector the replay rebuilds --
// so a replay that assembled the board in any different order pinned whatever now sat in that slot.
// Diagnosed 2026-09-08 on references/Snow/claude_s4_gi3.json: `5:pre:1,4,7,9` steered the payer onto
// Snow-Covered Islands where the human had tapped Scrying Sheets, spending the {U} the recorded
// Frost Augur needed; the reference then died several frames later as an opaque "board differs",
// which is why it sat misfiled as an accepted `shuffle-dead` (nothing about the shuffle had moved --
// the checker's own message said the hand was identical). Same stale-index class that once cost
// five Mirrorwing references, and the same lesson the plan matcher already learned: a reference
// stores WHAT it chose, so the index it was stored under must not be load-bearing.
//
// m_number is the repo's established stable per-copy id (it is why `aura_attached_to` holds one
// instead of a Permanent*), so this keeps the recording's EXACT per-copy split -- "these two
// Scrying Sheets" -- which a card-name pin would have collapsed. No back-compat tier is needed:
// the spec is rebuilt by test/viewer_protocol_check.py on every run and never stored on disk.
std::map<std::tuple<int, int, int>, std::set<int>> ParseTapPrefSpec(const std::string& spec)
{
    std::map<std::tuple<int, int, int>, std::set<int>> pref;
    std::stringstream cs(spec);
    std::string entry;
    while (std::getline(cs, entry, ';'))
    {
        auto c1 = entry.find(':');
        if (c1 == std::string::npos) { continue; }
        auto c2 = entry.find(':', c1 + 1);
        if (c2 == std::string::npos) { continue; }
        int turn = 0;
        try { turn = std::stoi(entry.substr(0, c1)); }
        catch (...) { continue; }
        const int post = (entry.substr(c1 + 1, c2 - c1 - 1) == "post") ? 1 : 0;
        int  ordinal = -1;
        auto c3 = entry.find(':', c2 + 1);
        std::string idx_part = entry.substr(c2 + 1);
        if (c3 != std::string::npos)
        {
            try
            {
                ordinal  = std::stoi(entry.substr(c2 + 1, c3 - c2 - 1));
                idx_part = entry.substr(c3 + 1);
            }
            catch (...) { ordinal = -1; }   // 3-field form whose idx list just isn't numeric-first
        }
        std::set<int> idxs;
        std::stringstream ns(idx_part);
        std::string tok;
        while (std::getline(ns, tok, ','))
        { try { idxs.insert(std::stoi(tok)); } catch (...) { /* skip malformed token */ } }
        if (!idxs.empty())
        {
            auto& slot = pref[{ turn, post, ordinal }];
            slot.insert(idxs.begin(), idxs.end());
        }
    }
    return pref;
}

// --storage-hold "<turn>:<land#>:<0|1>,..." -> (turn, land battlefield index) -> hold the counter?
std::map<std::pair<int, int>, bool> ParseStorageHoldSpec(const std::string& storage_hold_spec)
{
    std::map<std::pair<int, int>, bool> storage_hold_by_land;
    std::stringstream ss(storage_hold_spec);
    std::string tok;
    while (std::getline(ss, tok, ','))
    {
        auto c1 = tok.find(':');
        if (c1 == std::string::npos) { continue; }
        auto c2 = tok.find(':', c1 + 1);
        if (c2 == std::string::npos) { continue; }
        try
        {
            int t = std::stoi(tok.substr(0, c1));
            int n = std::stoi(tok.substr(c1 + 1, c2 - c1 - 1));
            int v = std::stoi(tok.substr(c2 + 1));
            storage_hold_by_land[{ t, n }] = (v != 0);
        }
        catch (...) { /* skip malformed token */ }
    }
    return storage_hold_by_land;
}

// ---- --claude-play teardown + output ------------------------------------------------------------
// The engine holds RAW POINTERS to the chooser objects RunClaudePlay owns on its stack, so every one
// has to be cleared before those objects go out of scope. Keeping the full list in one function makes
// a missed entry visible instead of buried at the end of a 1100-line body.
void ClearClaudePlayChoosers(bool keep_sinks)
{
g_play_top_chooser = nullptr;
g_play_target_chooser = nullptr;
g_play_bounce_chooser = nullptr;
g_play_sacrifice_chooser = nullptr;
g_play_dig_chooser = nullptr;
g_play_etb_color_chooser = nullptr;
g_play_etb_type_chooser = nullptr;
g_play_etb_keywords_chooser = nullptr;
g_play_creature_type_chooser = nullptr;
g_play_card_type_chooser = nullptr;
g_play_discard_chooser = nullptr;
g_dredge_chooser = nullptr;
g_play_ei_chooser = nullptr;
g_play_retrace_chooser = nullptr;
g_play_replicate_chooser = nullptr;
g_play_x_value_chooser = nullptr;
g_play_land_entry_chooser = nullptr;
g_play_dragon_chooser = nullptr;
g_play_sac_tutor_chooser = nullptr;
g_play_revive_chooser = nullptr;
g_play_gy_return_one_chooser = nullptr;
g_play_flicker_chooser = nullptr;
g_play_treasurify_chooser = nullptr;
g_play_rummage_chooser = nullptr;
g_play_lackey_chooser = nullptr;
g_play_free_cast_chooser = nullptr;
g_play_madness_chooser = nullptr;
g_play_demonstrate_chooser = nullptr;
g_play_attack_mode_chooser = nullptr;
g_play_lifegain_counters_chooser = nullptr;
g_play_fling_chooser = nullptr;
g_play_tutor_chooser = nullptr;
g_play_upkeep_response_chooser = nullptr;
g_play_attack_defender_chooser = nullptr;
g_play_lightpaws_chooser = nullptr;
g_play_firebreathe_chooser = nullptr;
g_play_jitte_chooser = nullptr;
g_play_attach_host_chooser = nullptr;
g_play_loyalty_chooser = nullptr;
g_play_cast_order_chooser = nullptr;
g_play_attackers_chooser = nullptr;
g_play_tap_pref_chooser = nullptr;
g_play_storage_hold_chooser = nullptr;
g_play_face_up_chooser = nullptr;
g_play_eot_put_chooser = nullptr;
if (!keep_sinks)   // --choices-then-auto keeps them: the search's turns still narrate final_events
{
    g_play_draw_sink = nullptr;
    g_play_reveal_sink = nullptr;
    g_play_event_sink = nullptr;
    g_play_dropped_cast_sink = nullptr;
    g_play_dropped_reason_sink = nullptr;
    g_play_dropped_reason_pair = nullptr;
}
// Was MISSING: installed at RunClaudePlay (the only g_play_* hook set outside Install), so the
// global outlived the harness it pointed into. Harmless only because the process returns from main
// straight after -- but this function's whole point is that one list makes a gap visible.
g_play_soulfire_chooser = nullptr;
// NOTE: g_play_hooks_installed is deliberately NOT reset here -- it is sticky by design (see
// GameLogger.h). Clearing it would be the one unsafe direction if a hook were ever re-installed.
}

// The per-game trace file a --log-dir run writes: the reference format the play viewer and
// test/viewer_protocol_check.py read back.
// `final_events`: the narration of everything that happened AFTER the last recorded decision --
// i.e. the winning turn itself. The harness clears its event buffer each time a decision is written,
// so this vector holds exactly the tail, and without it the tail was simply LOST on save.
//
// That gap is what made a saved COMBO OFF unreadable (USER, 2026-09-10: *"Combo Off needs to list
// exactly how we reached the win"*). The click is the LAST decision of the game, so every action it
// performed -- fifty blinks and their outlet, the Living Wish and what it fetched, each exile, the
// deck-out -- happened after it and reached no decision frame. The file recorded that the human
// picked plan N and then won, and nothing whatsoever about how. Additive key: every existing
// reference simply lacks it, and nothing that reads these files validates the schema.
void WriteClaudePlayTrace(const std::filesystem::path& log_dir, uint64_t seed, int game_index,
                          bool won, int win_turn, const std::string& mulligan_json,
                          const std::vector<std::string>& trace,
                          const std::vector<std::pair<int, std::string>>& final_draws,
                          const std::vector<PlayReveal>& final_reveals,
                          const std::vector<PlayEvent>& final_events,
                          bool opponent_land_model, bool opponent_shuffle_ordinal)
{
if (!log_dir.empty())
{
    std::error_code ec;
    std::filesystem::create_directories(log_dir, ec);
    std::ostringstream fn;
    fn << "claude_s" << seed << "_gi" << game_index << ".json";
    std::ofstream out(log_dir / fn.str());
    out << "{\n  \"seed\": " << seed << ", \"game_index\": " << game_index
        << ", \"win_turn\": " << (won ? win_turn : -1)
        << ", \"won\": " << (won ? "true" : "false")
        << ",\n  \"mulligan\": " << mulligan_json;
    // RECORDING-RULE STAMP: this game was played under the 2026-10-06..22 human-play Aura-swap
    // DEFERRAL (HumanCombatSwapOn -- a main-phase host-tapping swap onto a would-be attacker moved to
    // combat). Live play no longer defers (USER 2026-10-22: no option may be lost), so only a replay
    // of a stamped reference (--legacy-combat-swap-defer) writes it again -- re-writing that recording
    // keeps its label; a new recording carries no key and replays without the flag.
    if (HumanCombatSwapOn()) { out << ", \"combat_swap_timing\": 1"; }
    // Same pattern for the human Karoo TAP-IN-RESPONSE float (HumanKarooFloatOn, 2026-10-08): a
    // reference without `karoo_float` predates it and replays under --legacy-karoo-float.
    if (HumanKarooFloatRuleOn()) { out << ", \"karoo_float\": 1"; }
    // A new recording uses held fetchlands and their separate activation. Earlier references
    // carry no stamp and replay through the old immediate-fetch path.
    if (!LegacyFetchImmediateOn()) { out << ", \"fetch_activation\": 1"; }
    if (opponent_land_model) { out << ", \"opponent_land_model\": 1"; }
    // The opponent's land drop follows each land's entry rules (ce5866171; OpponentLandEntryRulesOn, GameLogger.h).
    // A reference without `opponent_land_entry` predates them and replays under --legacy-opponent-land-entry.
    if (opponent_land_model && OpponentLandEntryRulesOn()) { out << ", \"opponent_land_entry\": 1"; }
    // Played under the free-turn rule (MTG_FREE_TURNS: hurdled opening hand, credited rounds). A reference without
    // `free_turns` was played with the rule off and replays under --legacy-no-free-turns.
    if (FreeTurnsOn()) { out << ", \"free_turns\": 1"; }
    // Played while the opponent-spawn land requirement could act (MTG_OPP_SPAWN_NEEDS_LAND=1, or MTG_FREE_TURNS with it
    // unset; freeturn::SpawnNeedsLand). A reference without `opponent_spawn_land` saw every scheduled spawn appear and
    // replays under --legacy-opponent-spawn-any.
    if (!g_play_legacy_opponent_spawn_any
        && (OppSpawnNeedsLandEnv() == 1 || (OppSpawnNeedsLandEnv() < 0 && FreeTurnsOn())))
    { out << ", \"opponent_spawn_land\": 1"; }
    // Dealt under the every-game bounceland opening rule (MTG_OPP_BOUNCE_OPENING, OppOpeningBounceBasicOn). A reference
    // without `opponent_bounce_opening` was dealt its opponent's opening hand unchanged and replays under
    // --legacy-opponent-bounce-opening.
    if (OppOpeningBounceBasicOn()) { out << ", \"opponent_bounce_opening\": 1"; }
    // The opponent's library shuffles on its OWN ordinal (2ad8c3d41, ShuffleAfterSearch). A reference
    // recorded before shuffled it on the shared search_count, carries no `opponent_shuffle_ordinal`,
    // and replays under --legacy-shared-shuffle-ordinal.
    if (opponent_shuffle_ordinal) { out << ", \"opponent_shuffle_ordinal\": 1"; }
    // ...and since USER 2026-11-14 a human-play fetch's land drop offers each target (resolve ON PLAY) and a
    // hold (kFetchHoldTarget). A `fetch_activation` reference without `fetch_on_play` was played under the
    // earlier forced hold and replays under --legacy-human-fetch-hold.
    if (!LegacyFetchImmediateOn() && !LegacyHumanFetchHoldOn()) { out << ", \"fetch_on_play\": 1"; }
    // Same contract for the CR 510.4 two-step combat damage (CombatDamageStepsOn, GameLogger.h): a
    // reference without `combat_damage_steps` predates it and replays under --legacy-single-damage-step.
    if (CombatDamageStepsOn()) { out << ", \"combat_damage_steps\": 1"; }
    if (HumanReservoirManualActivationOn()) { out << ", \"reservoir_manual_activation\": 1"; }
    // ...and for Forbidden Orchard's tap trigger (OrchardTapTriggerStampOn, GameLogger.h): a reference without
    // `orchard_tap_trigger` was played while the engine credited an Orchard's Spirits at entry and turn start; if it
    // fails to replay as recorded, the checker's fallback retries it under --legacy-orchard-turn-tap, which performs
    // those taps legally.
    if (OrchardTapTriggerStampOn()) { out << ", \"orchard_tap_trigger\": 1"; }
    // RECORDING-RULE STAMP: this game's auto-payments ran under the Prevent Damage PAIN DEFERRAL
    // (dmgev::PainDeferEnabled -- keep the painful lands for after a lifegain amplifier resolves).
    // A reference WITHOUT the key predates it and is replayed with --legacy-pain-pay. Same contract
    // as the key above; inert on every deck without an armed damage-event model.
    if (dmgev::PainDeferEnabled()) { out << ", \"pain_defer\": 1"; }
    // Same contract for the Green Sun's Zenith self-shuffle COPY ID (GszShuffleCopyIdOn, GameLogger.h):
    // a reference without `gsz_copy_id` predates it and replays under --legacy-gsz-shuffle.
    if (GszShuffleCopyIdOn()) { out << ", \"gsz_copy_id\": 1"; }
    // ...and for a resolved spell's COPY ID in the graveyard / exile (SpellCopyIdOn, GameLogger.h, Cyclone Q53):
    // a reference without `spell_copy_id` predates it and replays under --legacy-spell-copy.
    if (SpellCopyIdOn()) { out << ", \"spell_copy_id\": 1"; }
    // ...and for Cavern of Souls' stored chosen type + its human `creature_type` prompt (g_play_legacy_cavern_type,
    // GameLogger.h): a reference without `cavern_type` predates it and replays under --legacy-cavern-type.
    if (!g_play_legacy_cavern_type) { out << ", \"cavern_type\": 1"; }
    // This adds a positional pre-draw decision only to viewer sessions that opted in.
    // Reference replay must pass the same flag; older games omit the stamp and keep their choices.
    if (g_play_magus_upkeep_prompt) { out << ", \"magus_upkeep_prompt\": 1"; }
    out << ",\n  \"decisions\": [\n";
    for (size_t i = 0; i < trace.size(); ++i)
    {
        out << "    " << trace[i] << (i + 1 < trace.size() ? ",\n" : "\n");
    }
    out << "  ]";
    if (!final_draws.empty())
    {
        out << ",\n";
        EmitDrawsField(out, final_draws, "final_draws", false);
    }
    if (!final_reveals.empty())
    {
        out << ",\n";
        EmitRevealsField(out, final_reveals, "final_reveals", false);
    }
    if (!final_events.empty())
    {
        out << ",\n  \"final_events\": [\n";
        for (size_t ei = 0; ei < final_events.size(); ++ei)
        {
            out << "    { \"turn\": " << final_events[ei].turn << ", \"kind\": ";
            JsonStr(out, final_events[ei].kind);
            if (final_events[ei].extra > 0) { out << ", \"turn_seq\": " << (final_events[ei].turn + final_events[ei].extra); }
            out << ", \"text\": ";
            JsonStr(out, final_events[ei].text);
            out << " }" << (ei + 1 < final_events.size() ? ",\n" : "\n");
        }
        out << "  ]";
    }
    out << "\n}\n";
    std::cerr << "Claude-play trace written to " << (log_dir / fn.str()).string() << "\n";
}
}

// The <<<CLAUDE_RESULT>>> frame. Takes `state` by non-const reference because it temporarily forces
// the goldfish perspective for the board dump and restores it -- the original did the same inline.
void WriteClaudePlayResult(GameState& state,
                           const std::vector<std::pair<int, std::string>>& draw_log,
                           const std::vector<PlayReveal>& reveal_log,
                           const std::vector<PlayEvent>& event_log,
                           const std::vector<std::string>& dropped_log, bool won, int win_turn,
                           int decisions_made, const std::string& mulligan_json,
                           const std::vector<std::string>& dropped_reason_log)
{
// Final life totals (player 0 = goldfish, player 1 = opponent) so the GUI can show the
// opponent at 0/negative on a win, making the lethal blow visible rather than freezing the
// board at the pre-win life.
// Include the FINAL board (the post-final-turn state) so the win screen shows the permanents
// actually in play at the end -- including those played on the winning turn -- rather than
// freezing on the last decision's board. Force the player's (player 0) perspective so "me" is
// always the goldfish regardless of whose turn the game ended on.
int saved_ap = state.active_player_index;
state.active_player_index = 0;
std::cout << "<<<CLAUDE_RESULT>>>\n{\n";
WriteBoardContext(std::cout, state, 0);   // emits "me": {...}, "opponent": {...},
state.active_player_index = saved_ap;
// A reveal or draw after the final choice has no following main-phase frame to carry it.
EmitDrawsField(std::cout, draw_log);
EmitRevealsField(std::cout, reveal_log);
// Events since the last decision -- crucially the WINNING turn's combat/damage/life swings, which
// happen after the final chooser call and would otherwise be dropped (no next decision to carry them).
if (!event_log.empty())
{
    std::cout << "  \"events\": [";
    for (size_t ei = 0; ei < event_log.size(); ++ei)
    {
        if (ei) { std::cout << ", "; }
        std::cout << "{ \"turn\": " << event_log[ei].turn << ", \"kind\": ";
        JsonStr(std::cout, event_log[ei].kind);
        if (event_log[ei].extra > 0) { std::cout << ", \"turn_seq\": " << (event_log[ei].turn + event_log[ei].extra); }
        std::cout << ", \"text\": ";
        JsonStr(std::cout, event_log[ei].text);
        std::cout << " }";
    }
    std::cout << "],\n";
}
// Server-truth: casts of the final committed line the executor couldn't pay (dropped). Carried on
// the result too so a line that drops a cast AS the game ends is still caught by the viewer (parity
// with the per-decision dropped_casts). Empty (the common case) => the final line fully resolved.
if (!dropped_log.empty())
{
    std::cout << "  \"dropped_casts\": [";
    for (size_t di = 0; di < dropped_log.size(); ++di)
    {
        if (di) { std::cout << ", "; }
        JsonStr(std::cout, dropped_log[di]);
    }
    std::cout << "],\n";
    // ...and why (Q37; see WriteDecisionJson's dropped_reasons).
    bool any_reason = false;
    for (size_t di = 0; di < dropped_log.size() && di < dropped_reason_log.size(); ++di)
    { if (!dropped_reason_log[di].empty()) { any_reason = true; break; } }
    if (any_reason)
    {
        std::cout << "  \"dropped_reasons\": [";
        for (size_t di = 0; di < dropped_log.size(); ++di)
        {
            if (di) { std::cout << ", "; }
            JsonStr(std::cout, di < dropped_reason_log.size() ? dropped_reason_log[di] : std::string());
        }
        std::cout << "],\n";
    }
}
std::cout << "  \"win_turn\": " << (won ? win_turn : -1)
          << ", \"won\": " << (won ? "true" : "false")
          << ", \"decisions_made\": " << decisions_made
          << ", \"opponent_life\": " << state.players[1].life
          << ", \"player_life\": " << state.players[0].life
          << ", \"mulligan\": " << mulligan_json
          << "\n}\n<<<END_RESULT>>>\n";
}


// Soulfire Eruption's target encoding: SoulfireDig speaks sentinels for the two faces plus raw
// battlefield indices; the generic target decision speaks ChosenTarget. These two map between them.
// Free functions rather than capture-less lambdas inside the harness -- a chooser that captured them
// by reference would dangle the moment the installer returned.
ChosenTarget SentinelToChosen(int t, int ci)
{
    if (t == TARGET_OPP_FACE)  { return ChosenTarget{ 0, 1 - ci, 0 }; }
    if (t == TARGET_OPP_FACE2) { return ChosenTarget{ 0, 2,      0 }; }  // 2HG head 2 (shared pool)
    if (t == TARGET_SELF_FACE) { return ChosenTarget{ 0, ci,     0 }; }
    return ChosenTarget{ 1, t, 0 };
}

int ChosenToSentinel(const ChosenTarget& c, int ci)
{
    if (c.kind == 0)
    {
        return (c.index == ci) ? TARGET_SELF_FACE
             : (c.index == 2)  ? TARGET_OPP_FACE2   // 2HG head 2
                               : TARGET_OPP_FACE;
    }
    return c.index;
}


// ---- --claude-play harness ----------------------------------------------------------------------
// The eighteen decision choosers plus the state they thread. This exists as ONE object because of a
// lifetime constraint that is easy to miss: the engine stores RAW POINTERS to the chooser objects
// (the g_play_* globals, and AIEngine's external-chooser slots), so every chooser must outlive the
// game. As eighteen separate locals inside RunClaudePlay whose addresses were taken, that was implied
// by nothing; here the harness owns them and the caller owns the harness.
//
// The choosers capture `this` only. That is deliberate and load-bearing: a `[&]` lambda built inside
// a helper function would capture that helper's REFERENCE PARAMETERS, which die when it returns --
// so the naive "pass the context in by reference" split would leave every chooser dangling.
struct PlayDredgeChooser final : DredgeChooser
{
    std::function<int(const GameState&, int, const std::vector<int>&)> callback;
    int Choose(const GameState& state, int player_index,
               const std::vector<int>& numbers) override
    { return callback ? callback(state, player_index, numbers) : 0; }
};

struct ClaudePlayHarness
{
    // ---- context the choosers thread ----
    std::vector<int>       choices;         // the positional --choices stream
    std::filesystem::path  log_dir;
    std::string            validate_line;
    const GameState*       state   = nullptr;
    const MulliganProfile* profile = nullptr;
    int         reveal_count   = 0;
    std::size_t cursor         = 0;         // next unconsumed --choices index
    int         decisions_made = 0;
    // --interactive (the viewer's persistent-child mode): instead of exiting 70 after emitting a
    // decision, the process blocks for the NEXT picks on stdin and continues the same game. This
    // is what removes the viewer's quadratic step cost: the stateless protocol re-spawns and
    // re-simulates the whole choice prefix on every step, so step N pays for re-enumerating all
    // N-1 earlier plan fans; a persistent child pays only for its own frame. Same code path as a
    // continuous game -- the choosers just loop back into their consume branch instead of exiting.
    bool        interactive    = false;
    // --choices-then-auto: when the --choices stream runs out at a MAIN-PHASE frame, instead of
    // emitting the frame and exiting 70, hand the game to the shipped search (AIEngine::
    // kHandBackToSearch) -- human-play widening off, every human chooser uninstalled -- so a
    // reference's recorded prefix puts the autonomous engine on the human's exact board. The
    // diagnostic behind "can the search win from here, and at what budget?".
    bool        then_auto      = false;
    bool        handed_back    = false;
    // The search's settings from the hand-back on (the deck's shipped play settings). The prefix
    // runs at the VIEWER's depth instead: depth > 0 turns on TurnSolver::SetSearchedPlay, which
    // reorders the plan menus, so at the shipped depth a recorded index can name a different plan
    // (StompySurprise v1 s2_gi1 T3: index 851 of 980 was "Natural Order -> Worldspine Wurm" at depth 0
    // and "-> Hornet Queen" at depth 6; the review's human line and hand-off rungs left the game).
    int         auto_depth     = -1;
    int         auto_budget_ms = -1;
    // The searched SECOND MAIN the shipped goldfish runner turns on for this deck
    // (GoldFishRunner::DeckUsesSecondMain -> AIEngine::SetSearchPostCombat; BatchRunner sets it per job,
    // the scenario harness mirrors it). Applied at the hand-back. Before 2026-11-04 the hand-off never
    // set it, so for every second-main deck "what the search does from here" was a DIFFERENT engine
    // from the one the suite and ref_bench run: Shadowborn Apostle s7_gi6 at d5 b20 handed off at T1
    // frame 0 won T5 while the real game (CLI and --batch) wins T6. Prefix frames are unaffected (the
    // human answers both mains regardless).
    bool        auto_second_main = false;
    AIEngine*   engine         = nullptr;   // set by Install; needed to uninstall its own choosers
    int HandBackToSearch(const GameState& s)
    {
        handed_back = true;
        if (engine && auto_depth >= 0) { engine->SetSearchSettings(auto_depth, auto_budget_ms); }
        if (engine) { engine->SetSearchPostCombat(auto_second_main); }
        // The rest of the game is AUTONOMOUS: HumanPlayActive() false and MTG_UNPRUNED suppressed
        // (DecisionUnpruned reads the same flag), exactly as inside the engine's own rollouts --
        // set permanently rather than scoped.
        g_human_play_suppressed = true;
        ClearClaudePlayChoosers(/*keep_sinks=*/true);
        if (engine)
        {
            engine->SetExternalVialChooser(nullptr);
            engine->SetExternalEchoChooser(nullptr);
            engine->SetExternalMulliganChooser(nullptr);
            engine->SetExternalBottomChooser(nullptr);
            // NOT the main chooser: this call is running inside it; AIEngine drops it on return.
        }
        std::cerr << "[then-auto] --choices exhausted after " << decisions_made
                  << " picks (main_ordinal " << main_ordinal << ") at turn " << s.turn_number
                  << " -- handing the board to the search\n";
        return AIEngine::kHandBackToSearch;
    }
    // #10: ordinal of the current main-phase decision among all main-phase decisions (the external
    // chooser is called once per main-phase decision, exactly mirroring AIEngine::m_ext_main_ordinal).
    // Emitted in the decision JSON so the viewer keys --cast-order by it. Post-incremented per call.
    int         main_ordinal   = 0;
    std::vector<std::string> trace;   // one entry per RESOLVED decision (for --log-dir)
    // Accurate per-draw reporting: the real draw sites append (turn, card_name) here as cards are
    // drawn (see g_play_draw_sink). It accumulates the draws since the last RESOLVED main-phase
    // decision, so the NEXT emitted main-phase decision reports exactly the new draws for the
    // viewer history. Nulled by RevealLogPause during the search, so only real draws land here.
    std::vector<std::pair<int, std::string>> draw_log;
    // Reveals since the last decision -> the viewer history (see GameLogger.h PlayReveal).
    std::vector<PlayReveal> reveal_log;
    // Life-affecting events (combat/burn/lifegain-loss) since the last resolved main decision, for the
    // viewer history. Same lifecycle as draw_log: real sites append, cleared when a decision is consumed.
    std::vector<PlayEvent> event_log;
    // Server-truth resolution: the DECLARED casts of the last-applied committed plan that the executor
    // could not pay (dropped, left in hand). Same lifecycle as draw_log -- the apply site appends, and
    // it is cleared when a decision is consumed, so the next emitted decision carries exactly the
    // just-committed plan's dropped casts. The browser reads this instead of guessing via detectDropped.
    std::vector<std::string> dropped_log;
    // ...and why each one dropped, index-aligned (Q37; g_play_dropped_reason_sink). Same lifecycle.
    std::vector<std::string> dropped_reason_log;
    // ---- parsed side channels (keyed args, not the positional --choices stream) ----
    std::map<int, int>                      firebreathe_by_turn;
    std::map<int, std::vector<std::string>> cast_order_by_main;
    std::map<std::pair<int, int>, bool>     storage_hold_by_land;
    std::map<int, int>                      jitte_by_turn;   // Umezawa's Jitte counter-spend
    std::map<int, std::vector<std::string>> attackers_by_turn;   // --force-attackers (ref replay)
    std::map<std::tuple<int, int, int>, std::set<int>> tap_pref_by_phase;   // --tap-pref (ref replay; (turn, post, ordinal|-1))
    bool firebreathe_prompt  = false;
    bool storage_hold_prompt = false;
    bool jitte_prompt        = false;

    // ---- the chooser objects themselves; the engine holds their addresses ----
    TopChooser            top_chooser;
    TargetChooser         target_chooser;
    BounceChooser         bounce_chooser;
    BounceChooser         sacrifice_chooser;
    DigChooser            dig_chooser;
    EtbColorChooser       etb_color_chooser;
    EtbTypeChooser        etb_type_chooser;
    EtbKeywordsChooser    etb_keywords_chooser;
    CreatureTypeChooser   creature_type_chooser;
    CardTypeChooser       card_type_chooser;    // Serra's Emissary (Wild Pair B4)
    LightPawsChooser      lightpaws_chooser;
    LackeyChooser         lackey_chooser;
    FreeCastChooser       free_cast_chooser;
    MadnessChooser        madness_chooser;      // Vampires A1
    DemonstrateChooser    demonstrate_chooser;
    AttackModeChooser     attack_mode_chooser;
    LifegainCountersChooser lifegain_counters_chooser;
    BounceChooser         fling_chooser;
    TutorChooser          tutor_chooser;
    UpkeepResponseChooser upkeep_response_chooser;
    AttackDefenderChooser attack_defender_chooser;
    DragonChooser         dragon_chooser;
    SacTutorChooser       sac_tutor_chooser;
    ReviveChooser         revive_chooser;
    GyReturnOneChooser    gy_return_one_chooser;   // Abiding Grace / Emeria (gy_return_one)
    BounceChooser         flicker_chooser;
    BounceChooser         treasurify_chooser;
    RummageChooser        rummage_chooser;
    DiscardChooser        discard_chooser;
    PlayDredgeChooser     dredge_chooser;
    EIChooser             ei_chooser;
    RetraceDiscardChooser retrace_chooser;
    ReplicateChooser      replicate_chooser;
    XValueChooser         x_value_chooser;
    FirebreatheChooser    firebreathe_chooser;
    FirebreatheChooser    jitte_chooser;        // Umezawa's Jitte counter-spend (same shape)
    BounceChooser         attach_host_chooser;  // Skyhunter attach-host (same shape as bounce)
    LoyaltyTargetChooser  loyalty_chooser;      // planeswalker loyalty-ability target (board click)
    CastOrderChooser      cast_order_chooser;
    AttackersChooser      attackers_chooser;    // --force-attackers (reference replay)
    TapPrefChooser        tap_pref_chooser;     // --tap-pref (reference replay)
    StorageHoldChooser    storage_hold_chooser;
    FaceUpChooser         face_up_chooser;
    EotPutChooser         eot_put_chooser;
    LandEntryChooser      land_entry_chooser;
    SoulfireTargetChooser soulfire_chooser;

    void Install(AIEngine& ai);

    // --interactive: after a chooser emits its decision block, block on stdin until the viewer
    // says what to do next, then either jump back to the consume branch (the claude_retry label)
    // or exit 70. Stateless mode gives up immediately, so every emission site still exits 70
    // exactly as before. EOF, a blank line or an unparseable token also give up: the server treats
    // the child as dead and falls back to a full stateless respawn. The three side-channel PROMPT
    // frames (firebreathe / jitte / storage-hold) deliberately keep their unconditional exit(70):
    // their answers arrive as keyed args (--firebreathe "turn:count", never a --choices slot), so
    // a respawn is the only way to deliver them -- they are rare, and the fallback is exactly
    // today's behaviour.
    //
    // A line is either PICKS (comma-separated, appended to the --choices stream) or a DIRECTIVE
    // beginning '@' -- see pending_validate_line below for the two directives and why they exist.
    //
    // What broke the wait: Picks = resume the game; Validate = answer `pending_validate_line`
    // against THIS frame and keep waiting; Give_up = exit 70 and let the server respawn.
    enum class Await { Give_up, Picks, Validate };

    Await AwaitNext()
    {
        if (!interactive) { return Await::Give_up; }
        std::string line;
        while (std::getline(std::cin, line))
        {
            if (!line.empty() && line.back() == '\r') { line.pop_back(); }   // defensive
            // A line beginning '@' is a DIRECTIVE, not picks.
            if (!line.empty() && line[0] == '@')
            {
                const std::size_t sp   = line.find(' ');
                const std::string name = line.substr(1, sp == std::string::npos
                                                            ? std::string::npos : sp - 1);
                const std::string payload = (sp == std::string::npos) ? std::string()
                                                                      : line.substr(sp + 1);
                if (name == "cast-order")
                {
                    for (auto& kv : ParseCastOrderSpec(payload))
                    { cast_order_by_main[kv.first] = kv.second; }
                    continue;
                }
                if (name == "validate-line")
                {
                    pending_validate_line = payload;
                    return Await::Validate;
                }
                // NO `@full-enum` DIRECTIVE, deliberately. The full-enum override arrives as the
                // `--full-enum` SIDE CHANNEL instead, which changes the session key and so makes the
                // server respawn this child with the pins already set. That costs a replay of the
                // prefix, and buys the property that matters: step, validate, save and reference
                // replay all carry the same pins, so the menu -- and therefore every plan INDEX --
                // is identical in every process that touches the game. An in-place directive would
                // have made the parked frame's menu disagree with the next /api/step's.
                return Await::Give_up;   // unknown directive -> stateless fallback
            }
            const std::size_t before = choices.size();
            std::stringstream ss(line);
            std::string tok;
            while (std::getline(ss, tok, ','))
            {
                try { choices.push_back(std::stoi(tok)); }
                catch (...) { return Await::Give_up; }
            }
            return choices.size() > before ? Await::Picks : Await::Give_up;
        }
        return Await::Give_up;   // EOF -> the server treats the child as dead and respawns
    }

    // The 28 non-main-phase emission sites: only PICKS can resume them. A validate directive
    // reaching one of them is the server asking a question this frame cannot answer, so it falls
    // through to exit 70 and the stateless `runValidate` spawn handles it -- the same
    // "anything unusual is the fallback's job" rule the rest of --interactive follows.
    bool AwaitMoreChoices() { return AwaitNext() == Await::Picks; }

    // Emit the <<<CLAUDE_VALIDATION>>> block for `line` against the frame currently on offer.
    // ONE writer for both routes -- the argv `--validate-line` spawn and the interactive
    // `@validate-line` directive -- because the whole point of answering a validation in the live
    // child is that the verdict is the SAME verdict, and two copies of this could not stay that way.
    void WriteValidation(std::ostream& os, const std::string& line, const GameState& s,
                         const std::vector<TurnSolver::Plan>& plans, bool is_pre, int di,
                         int this_main_ordinal);

    // --interactive SIDE-CHANNEL DIRECTIVES.
    //
    // `@cast-order <spec>` -- the same "<ord>:A|B;<ord>:X" string --cast-order takes, merged into
    // cast_order_by_main before the picks on the NEXT line are consumed.
    //
    // WHY THE PROTOCOL NEEDED THIS. The keyed side channels are argv-baked, and the viewer's
    // session key is "every argv except --choices" -- so a click that records a new cast-order pin
    // changed the key and forced a full stateless respawn, which re-simulates the ENTIRE prefix.
    // On EldraziDisplacerFlicker that is not an edge case: the human sequences almost every
    // go-off line by hand, and claude_s12_gi11 records a pin on 31 of its 60 decisions -- so 31 of
    // 61 clicks paid a whole-game replay (measured 2026-09-11: 100-190 ms per pinning click against
    // 5-20 ms for a cached one, 32 engine spawns for 61 clicks). The persistent child exists
    // precisely to stop that, and this is what lets it hold.
    //
    // TIMING IS THE WHOLE CORRECTNESS ARGUMENT, and it is exact rather than lucky: a pin is keyed
    // by MAIN-PHASE ORDINAL and is read at ONE place -- AIEngine's segment loop, immediately AFTER
    // m_external_chooser returns that ordinal's pick. The pick for ordinal N arrives on the very
    // line this directive precedes, so the pin is in the map strictly before its only reader runs,
    // and no ALREADY-CONSUMED decision can see it (their reads are long past). A pin that CHANGES
    // or REMOVES an earlier ordinal would be a different statement about a decision already
    // applied; the server refuses to deliver one and respawns instead (see runStepCached), and a
    // rewind fails the prefix-extension test there anyway.
    //
    // `@validate-line <spec>` -- the same string --validate-line takes, answered AGAINST THE FRAME
    // THE CHILD IS PARKED ON and without consuming a pick, so the child stays exactly where it was.
    //
    // This is the OTHER full-prefix spawn a viewer click paid for, and on this deck it is the one
    // that survived the cache fix above: the queue workflow commits through `Commit Line`, which
    // POSTs /api/validate first and /api/step only after the verdict -- so every committed line
    // cost one whole-game stateless replay before the (now cached) step. The frame the stateless
    // spawn would reconcile against is BY CONSTRUCTION the frame the live child is holding (both
    // are "the first un-chosen main-phase decision" for the same prefix), so the verdict is the
    // same verdict -- and one writer, WriteValidation, guarantees it byte-for-byte.
    //
    // Unknown directive -> Give_up -> exit 70 -> the server's stateless fallback, which is the
    // same "anything unusual is the fallback's job" rule the rest of --interactive follows.
    std::string pending_validate_line;
    // Main ordinal -> the CARD NAMES whose groups the plan valve must keep: the player's "my line
    // is legal, let me play it" override. Populated on replay by
    // `--full-enum "<ord>:<name>|<name>;<ord>:..."`, so a saved reference reproduces the same menu
    // and the same index.
    //
    // NAMES, not a bare "enumerate this frame in full". The first cut of this feature suspended the
    // valve for the frame, and the user's very next frame -- the same seed-15 game, T5 -- was priced
    // at 768,000,000 positions: the process reached 17.78 GB and the RSS cap aborted it. The pin
    // bounds the re-enumeration at the valve's ordinary cap while still containing the line; the
    // argument is written out beside viewerplancap::PinScope in EngineFlags.h.
    std::map<int, std::vector<std::string>> full_enum_pins;
    // Re-enumerate one frame with the player's cards PINNED into the valve's keep set and REPLACE
    // the menu, recording that the search failed to offer the line. See the call site for why it is
    // in-place.
    void ApplyFullEnum(const GameState& s, std::vector<TurnSolver::Plan>& plans, bool is_pre,
                       int ordinal)
    {
        const std::map<int, std::vector<std::string>>::const_iterator it =
            full_enum_pins.find(ordinal);
        if (it == full_enum_pins.end() || it->second.empty()) { return; }
        const std::size_t before = plans.size();
        std::vector<TurnSolver::Plan> full;
        {
            viewerplancap::PinScope scope(it->second);
            full = TurnSolver::EnumerateMainPlans(s, is_pre);
        }
        // An EMPTY re-enumeration is not an improvement -- keep the valved menu rather than hand the
        // player a dead board. Same rule as the executor fallback in AIEngine.cpp.
        if (full.empty()) { return; }
        plans.swap(full);
        std::string pinned;
        for (const std::string& n : it->second)
        { if (!pinned.empty()) { pinned += ", "; } pinned += n; }
        // RECORD THE SEARCH FAILURE. This is the half of the user's request that is not "let me
        // proceed": the line being playable must not make the enumeration gap invisible. One event
        // per frame, carrying both sizes so the gap is quantified rather than merely named.
        EmitPlayEvent(s.turn_number, "search_gap",
            "⚠ The search did not enumerate your line, so this frame (main ordinal "
            + std::to_string(ordinal) + ") was RE-ENUMERATED with your cards pinned into the "
              "plan-space valve's keep set (" + pinned + "): "
            + std::to_string(before) + " plans -> " + std::to_string(plans.size())
            + ". The line is rules-legal and is being played; the valve had dropped the group that "
              "carried it. This is recorded as an enumeration gap, not a clean play.");
    }

    // ---- THE SEARCH-BACKED RESOLUTION DEFAULT (--search-defaults; the play viewer passes it) ----------------------
    // USER 2026-12-13 (Donate references): "A lot of the recommendations in Donate games don't make sense for Ponder,
    // Preordain or Brainstorm." A Ponder order / shuffle, a Preordain scry and a Brainstorm put-back used to default to
    // the provider's static rule (HeuristicTopDisposition / PutBackCandidates' candidate 0), while autonomous play
    // SEARCHES those answers. Under this flag the frame's default is instead the answer the SHIPPED search values best
    // from the state each answer leaves, valued WITHOUT clairvoyance: every answer is resolved on copies of the state
    // the spell began resolving from (HumanDrawSpellSnapshot) whose unknown library positions are re-randomised
    // (sd_samples blind samples, common to every answer), then valued by the game the deck's shipped engine PLAYS on
    // from there (AIEngine::ValueHumanResolutionSample; sd_depth / sd_budget_ms = the deck's play settings). The
    // human's whole menu is valued (no resolution prune): a prune restricts what the SEARCH explores, not what a human
    // may pick. The static rule's pick stands unless an answer beats it CONVINCINGLY (paired t >= 2 over the samples;
    // SdBeats). Each (answer, sample) runs on a FRESH thread with a fresh engine (at most sd_threads at once), so the
    // result is independent of the thread count and the real game's thread is untouched.
    // Off by default: autonomous play, every tier and every reference replay without the flag are byte-identical.
    bool search_defaults = false;
    // --search-defaults-defer (the play viewer; USER 2026-12-15, hand-playing Buyback: "Why is casting Brainstorm so
    // insanely slow in the viewer?"). The valuation is hundreds of rest-of-game playouts per frame -- minutes on a
    // combo deck -- so it must never run inside the step that SHOWS the frame, nor inside a replay of picks the human
    // already made (the save replay, a validate, a stateless fallback). Under this flag the emitted frame and the
    // --log-dir trace entry of an explicit pick carry the STATIC default plus `search_deferred: true` and the search is
    // not run; only a reply of -1 ("take the AI's pick", which must mean the pick the eager flag would have shown)
    // still computes it, so a recorded -1 replays exactly as it did before. The viewer fetches the recommendation
    // separately with the eager flag and always replies an explicit index.
    bool sd_defer        = false;
    int  sd_depth        = 5;
    int  sd_budget_ms    = 20;
    int  sd_max_turns    = 20;
    int  sd_samples      = 8;
    int  sd_threads      = 1;   // resolved from MTG_SEARCH_DEFAULT_THREADS (0 / unset = every usable CPU)
    // Per-resolution memo (keyed by the snapshot serial and the answer): a Brainstorm's second put-back frame and an
    // interactive child's re-test of a frame reuse the first frame's work.
    std::map<std::pair<std::uint64_t, std::string>, std::vector<int>> sd_memo;
    struct SdAnswer
    {
        std::string    key;            // the answer's identity (option signature / put-back pair classes)
        TopDisposition disp;           // a look's disposition
        int            pb_top    = -1; // a put-back pair: the card numbers put on top / second
        int            pb_second = -1;
    };
    // Per answer, the realised win turn on each blind sample (sample order common to every answer), or an empty vector
    // when the snapshot does not apply.
    std::vector<std::vector<int>> SearchDefaultValues(const HumanDrawSpellSnapshot& snap, int known_top,
                                                               bool is_pre, const std::vector<SdAnswer>& answers);
    // The look frames (scry / Ponder reorder): fills `out` and returns the default option index, or `static_def`
    // when the search does not apply to this look.
    // `compute` false = only decide whether the search applies (out.deferred) and keep `static_def` (sd_defer).
    int SearchTopDefault(const GameState& s, const std::vector<Card>& looked, LookKind kind,
                         const std::vector<TopOption>& opts, int static_def, bool compute, SearchDefaultInfo& out);
    // The put-back frames ("(put back: top)" / "(put back: second)"): the examined index to default to.
    int SearchPutBackDefault(const GameState& s, int controller, const std::string& source,
                             const std::vector<Card>& examined, int static_def, bool compute,
                             SearchDefaultInfo& out);

  private:
    // Install() in five parts, grouped by how a chooser gets its answer. Member functions, so
    // each chooser still captures only `this`.
    void InstallEngineChoosers(AIEngine& ai);
    void InstallResolutionChoosers(AIEngine& ai);
    void InstallCardChoosers(AIEngine& ai);
    void InstallSideChannelChoosers(AIEngine& ai);
    void InstallLandAndSoulfireChoosers(AIEngine& ai);
};

// One manaoracle::LineAudit as the validation's JSON (the viewer's "can the search find this line").
static void WriteLineAuditJson(std::ostream& os, const manaoracle::LineAudit& a)
{
    auto b = [](bool v) { return v ? "true" : "false"; };
    os << "\"audited\": " << b(a.audited) << ", \"engine_full\": " << b(a.engine_full)
       << ", \"sibling\": " << a.sibling << ", \"dropped\": ";
    JsonStr(os, a.dropped);
    os << ", \"payable\": " << b(a.payable) << ", \"other_order\": ";
    JsonStr(os, a.other_order);
    os << ", \"pays\": [";
    for (std::size_t i = 0; i < a.pays.size(); ++i)
    {
        const manaoracle::LinePayment& p = a.pays[i];
        os << (i ? ", " : "") << "{ \"what\": ";
        JsonStr(os, p.what);
        os << ", \"engine\": " << b(p.engine) << ", \"fail\": " << b(p.fail) << ", \"taps\": [";
        for (std::size_t t = 0; t < p.taps.size(); ++t) { if (t) { os << ", "; } JsonStr(os, p.taps[t]); }
        os << "], \"text\": ";
        JsonStr(os, p.text);
        os << ", \"keep_floating\": ";
        JsonStr(os, p.keep_floating);
        os << ", \"step\": " << p.step << " }";
    }
    os << "], \"rollback\": ";
    JsonStr(os, a.rollback);
    os << ", \"keep\": " << a.keep << ", \"failed\": " << a.failed << ", \"later\": " << b(a.later)
       << ", \"partial\": ";
    JsonStr(os, a.partial);
}

// ONE writer for both validation routes (see the declaration). Byte-identical output to the
// pre-2026-09-11 inline block it was lifted from -- the extraction is what lets the interactive
// `@validate-line` directive answer with the same verdict the `--validate-line` spawn would.
void ClaudePlayHarness::WriteValidation(std::ostream& os, const std::string& line,
                                        const GameState& s,
                                        const std::vector<TurnSolver::Plan>& plans, bool is_pre,
                                        int di, int this_main_ordinal)
{
    // Validation previews a copy of the board. A draw spell in that preview must
    // not consume or emit a human dredge choice before the validation verdict.
    // The real commit will prompt for each draw after its plan index is chosen.
    struct DredgePreviewGuard
    {
        DredgeChooser* saved = g_dredge_chooser;
        DredgePreviewGuard() { g_dredge_chooser = nullptr; }
        ~DredgePreviewGuard() { g_dredge_chooser = saved; }
    } dredge_preview_guard;
    TurnSolver::LineSpec spec = ParseLineSpec(line);
    // Hand CheckLine the menu the engine just enumerated -- the SAME list `--choices`
    // will index when the viewer commits the variant it picks. Without this the two
    // lists disagree and the human's chosen variant applies a different plan.
    TurnSolver::LineCheck chk = TurnSolver::CheckLine(s, is_pre, spec, &plans);
    std::optional<TurnSolver::Plan> unpaid_order;
    ValidateHumanSequence(s, is_pre, spec, plans, chk, &unpaid_order);   // a `seq=` line: preview the commit in its order
    using Vd = TurnSolver::LineCheck::Verdict;
    const char* vstr =
        chk.verdict == Vd::Accept             ? "accept" :
        chk.verdict == Vd::Choose             ? "choose" :
        chk.verdict == Vd::LegalNotEnumerated ? "legal_not_enumerated" :
        chk.verdict == Vd::Unsupported        ? "unsupported" :
                                                "illegal";
    os << "<<<CLAUDE_VALIDATION>>>\n{\n";
    os << "  \"decision_index\": " << di << ",\n";
    os << "  \"verdict\": \""  << vstr << "\",\n";
    os << "  \"plan_index\": " << chk.plan_index << ",\n";
    os << "  \"matched_summary\": "; JsonStr(os, chk.matched_summary); os << ",\n";
    os << "  \"failed_action\": ";   JsonStr(os, chk.failed_action);   os << ",\n";
    os << "  \"reason\": ";          JsonStr(os, chk.reason);          os << ",\n";
    os << "  \"variants\": [";
    for (size_t vi = 0; vi < chk.variants.size(); ++vi)
    {
        if (vi) { os << ", "; }
        os << "{ \"plan_index\": " << chk.variants[vi].plan_index
           << ", \"label\": "; JsonStr(os, chk.variants[vi].label);
        os << ", \"cards\": [";
        for (size_t ci = 0; ci < chk.variants[vi].cards.size(); ++ci)
        { if (ci) os << ", "; JsonStr(os, chk.variants[vi].cards[ci]); }
        os << "]";
        // Structured sub-decision breakdown so the GUI can ask one dimension at a time
        // (fetch target, then tutor target, ...) and filter variants after each pick.
        os << ", \"subs\": [";
        for (size_t si = 0; si < chk.variants[vi].subs.size(); ++si)
        {
            const auto& sub = chk.variants[vi].subs[si];
            if (si) { os << ", "; }
            os << "{ \"key\": ";    JsonStr(os, sub.key);
            os << ", \"choice\": "; JsonStr(os, sub.choice);
            os << ", \"card\": ";   JsonStr(os, sub.card);
            os << ", \"kind\": ";   JsonStr(os, sub.kind);
            // `num` = the m_number the choice names (an enchant/equip host, a sacrifice
            // victim), so the GUI can auto-resolve a DRAGGED attach target by identity
            // rather than by a display name two creatures can share. Omitted when the
            // choice names no board object (an X value, a mode, a count).
            if (sub.num != 0) { os << ", \"num\": " << sub.num; }
            // The AURA HOST RANKING's pick for this variant's class (MarkSuggestedAuraHosts):
            // the viewer badges it; the menu order is untouched. Omitted when false.
            if (sub.suggested) { os << ", \"suggested\": true"; }
            os << " }";
        }
        os << "] }";
    }
    os << "],\n";
    // MATCHED-PLAN VIEW: the engine's own `actions` / `cast_order_canonical` for every plan THIS
    // VERDICT CAN COMMIT -- the accepted plan, and each `choose` variant's. Purely ADDITIVE: every
    // key above is untouched, and a consumer that ignores this one behaves exactly as before.
    //
    // WHY THE VALIDATION HAS TO CARRY IT. The viewer decides whether to pin the human's declared
    // sequence by comparing the queued entries against the matched plan's ACTIONS (index.html's
    // applyAccepted; docs/design/human-line-order-as-is.md). It used to find that plan in the
    // decision JSON's `plans` list -- but that list is a RANKED TOP SLICE once a frame exceeds
    // MTG_PLAY_PLANS_CAP (200 by default; `plans_total` carries the real count), so a plan past the
    // cap is not in it at all, the comparison could not be made, and NO pin was emitted: the
    // human's order silently reverted to enumerator order on exactly the rich combo frames where
    // sequencing is the whole point. Measured on EldraziDisplacerFlicker seed 16 / game-index 15,
    // turn 4, main_ordinal 62 (the user's own frame): 772 plans, 200 emitted, and the two-Aura
    // line's nine `choose` variants are 734..750 -- eight of the nine outside the slice, including
    // the 742 the human resolves to.
    //
    // THE CLIENT CANNOT FILL THIS IN FOR ITSELF. Deriving the plan's actions from the queue would
    // make the multiset comparison compare the queue against itself -- it would pin every line
    // unconditionally, which is precisely the check it exists to be.
    //
    // DELIBERATELY PARTIAL, and not a second plan serialiser: ONLY the two fields that guard reads.
    // No summary, no land, no per-action variant params -- anything needing those must use
    // `decision.plans`, which is the one full serialisation and stays the one full serialisation.
    os << "  \"matched_plans\": [";
    {
        std::vector<int> want;
        if (chk.plan_index >= 0) { want.push_back(chk.plan_index); }
        for (const TurnSolver::LineVariant& lv : chk.variants)
        { if (lv.plan_index >= 0) { want.push_back(lv.plan_index); } }
        std::sort(want.begin(), want.end());
        want.erase(std::unique(want.begin(), want.end()), want.end());
        bool first_mp = true;
        for (int idx : want)
        {
            if (static_cast<size_t>(idx) >= plans.size()) { continue; }
            const TurnSolver::Plan& mp = plans[static_cast<size_t>(idx)];
            if (!first_mp) { os << ", "; }
            first_mp = false;
            os << "{ \"index\": " << idx << ", \"actions\": [";
            for (size_t a = 0; a < mp.actions.size(); ++a)
            {
                if (a) { os << ", "; }
                const Action& action = mp.actions[a];
                os << "{ \"card\": "; JsonStr(os, action.card_name);
                os << ", \"is_cast\": " << (action.kind == Action::Kind::CastFromHand ? "true" : "false")
                   << ", \"cast_from_top\": " << (action.cast_from_top ? "true" : "false")
                   << ", \"cast_card_number\": " << action.cast_card_number
                   << ", \"free_mana_source_number\": " << action.free_mana_source_number
                   << ", \"exile_cast_source_number\": " << action.exile_cast_source_number
                   << ", \"free_mana_choice\": " << (action.free_mana_source_number > 0
                        || (action.kind == Action::Kind::CastFromHand && !FreeHandOrTopCastSourceNumbers(s).empty()) ? "true" : "false");
                os << " }";
            }
            os << "]";
            // Same >=2 gate as the `plans` entry above, so the two views of one plan agree field
            // for field: below that the client's cast-only fallback pin does not apply anyway.
            std::vector<std::string> canon = TurnSolver::RealisedNonSacCastOrder(s, mp);
            if (canon.size() >= 2)
            {
                os << ", \"cast_order_canonical\": [";
                for (size_t ci = 0; ci < canon.size(); ++ci)
                { if (ci) { os << ", "; } JsonStr(os, canon[ci]); }
                os << "]";
            }
            os << " }";
        }
    }
    os << "],\n";
    // CAN THE SEARCH FIND THIS LINE (USER 2026-10-27: "a user using the viewer should be able to tell: 'Can
    // the search actually find this line' while using it"). For every plan this verdict can commit: does
    // the engine's own payment of it -- what the search scores -- cast everything, or does another menu
    // entry with the same actions; and when neither, the mana oracle's answer (can the board pay it, with
    // which taps, and how many of the engine's own mana decisions a rollback has to re-make). The human's
    // commit pays in the human's order with the human's taps, so a line can play here and still be one the
    // search never reaches. Mana only (manaoracle::AuditLine). Additive: a consumer ignoring it is unchanged.
    os << "  \"search_lines\": [";
    {
        std::vector<int> want;
        if (chk.plan_index >= 0) { want.push_back(chk.plan_index); }
        for (const TurnSolver::LineVariant& lv : chk.variants)
        { if (lv.plan_index >= 0) { want.push_back(lv.plan_index); } }
        std::sort(want.begin(), want.end());
        want.erase(std::unique(want.begin(), want.end()), want.end());
        int deep_left = 3;   // the oracle proper is asked about the first few dropping lines of a frame
        bool first_sl = true;
        for (int idx : want)
        {
            if (static_cast<size_t>(idx) >= plans.size()) { continue; }
            const manaoracle::LineAudit a =
                manaoracle::AuditLine(s, is_pre, plans[static_cast<size_t>(idx)], &plans, 400, deep_left > 0);
            if (!a.engine_full && a.sibling < 0) { --deep_left; }
            os << (first_sl ? "" : ", ") << "{ \"plan_index\": " << idx << ", ";
            first_sl = false;
            WriteLineAuditJson(os, a);
            os << " }";
        }
    }
    os << "],\n";
    // ...and for a line REJECTED because its queued order cannot pay: can ANY taps pay that order (the
    // human's own taps left out, so the oracle chooses every one)? Null otherwise.
    os << "  \"order_audit\": ";
    if (unpaid_order)
    {
        GameState g = s;
        TurnSolver::Plan t = *unpaid_order;
        t.human_pre_taps.clear();
        if (is_pre) { TurnSolver::DeferHumanAuraSwapToCombat(g, t, nullptr); }
        os << "{ ";
        WriteLineAuditJson(os, manaoracle::AuditLine(g, is_pre, t));
        os << " }";
    }
    else { os << "null"; }
    os << ",\n";
    os << "  \"decision\": ";
    WriteDecisionJson(os, s, plans, is_pre, di, reveal_count, draw_log, event_log, dropped_log,
                      this_main_ordinal, reveal_log, -1, dropped_reason_log);
    os << "}\n<<<END_VALIDATION>>>\n";
    os.flush();
}

void ClaudePlayHarness::Install(AIEngine& ai)
{
    // MUST precede every hook install (see g_play_hooks_installed in GameLogger.h): this is what
    // tells RevealLogPause it can no longer take the "nothing is installed" fast path. Set once,
    // never cleared -- ClearClaudePlayChoosers deliberately leaves it true (sticky by design).
    g_play_hooks_installed   = true;
    engine                   = &ai;
    g_play_draw_sink         = &draw_log;
    g_play_reveal_sink       = &reveal_log;
    g_play_event_sink        = &event_log;
    g_play_dropped_cast_sink = &dropped_log;
    g_play_dropped_reason_sink = &dropped_reason_log;   // paired with dropped_log (GameLogger.h)
    g_play_dropped_reason_pair = &dropped_log;

    InstallEngineChoosers(ai);
    InstallResolutionChoosers(ai);
    InstallCardChoosers(ai);
    InstallSideChannelChoosers(ai);
    InstallLandAndSoulfireChoosers(ai);

    // A plan whose apply is rewound (the line payer's restart) is replayed from its entry: the replies already given
    // answer the same prompts again instead of the next --choices index (PlayReplyTape.h). Every chooser that reads the
    // positional stream and can be asked while a main-phase plan is applied; the keyed side channels re-read their own
    // pin, and the upkeep / combat / end-step choosers are never asked inside an apply. `true` = its options are
    // battlefield or hand indices.
    TapeReplies(top_chooser, "top", false);
    TapeReplies(target_chooser, "target", true);
    TapeReplies(bounce_chooser, "bounce", true);
    TapeReplies(sacrifice_chooser, "sacrifice", true);
    TapeReplies(dig_chooser, "dig", false);
    TapeReplies(etb_color_chooser, "etb_color", false);
    TapeReplies(etb_type_chooser, "etb_type", false);
    TapeReplies(etb_keywords_chooser, "etb_keywords", false);
    TapeReplies(creature_type_chooser, "creature_type", false);
    TapeReplies(lightpaws_chooser, "lightpaws", false);
    TapeReplies(lackey_chooser, "lackey", false);
    TapeReplies(free_cast_chooser, "free_cast", false);
    TapeReplies(madness_chooser, "madness", false);
    TapeReplies(demonstrate_chooser, "demonstrate", false);
    TapeReplies(attack_mode_chooser, "attack_mode", false);
    TapeReplies(lifegain_counters_chooser, "lifegain_counters", false);
    TapeReplies(fling_chooser, "fling", true);
    TapeReplies(tutor_chooser, "tutor", false);
    TapeReplies(dragon_chooser, "dragon", false);
    TapeReplies(sac_tutor_chooser, "sac_tutor", false);
    TapeReplies(revive_chooser, "revive", false);
    TapeReplies(gy_return_one_chooser, "gy_return_one", false);
    TapeReplies(flicker_chooser, "flicker", true);
    TapeReplies(treasurify_chooser, "treasurify", true);
    TapeReplies(rummage_chooser, "rummage", false);
    TapeReplies(discard_chooser, "discard", true);
    TapeReplies(dredge_chooser.callback, "dredge", false);
    TapeReplies(ei_chooser, "ei", false);
    TapeReplies(retrace_chooser, "retrace", true);
    TapeReplies(replicate_chooser, "replicate", false);
    TapeReplies(x_value_chooser, "x_value", false);
    TapeReplies(attach_host_chooser, "attach_host", true);
    TapeReplies(loyalty_chooser, "loyalty", true);
    TapeReplies(land_entry_chooser, "land_entry", false);
    TapeReplies(soulfire_chooser, "soulfire", true);
}

// The five choosers AIEngine owns directly (it stores them, so these are not g_play_* globals):
// the main-phase plan pick plus vial, echo, mulligan and bottom.
void ClaudePlayHarness::InstallEngineChoosers(AIEngine& ai)
{
    ai.SetExternalChooser(
        [this](const GameState& s, std::vector<TurnSolver::Plan>& plans, bool is_pre) -> int
        {
            int di = static_cast<int>(cursor);
            // #10: this decision's main-phase ordinal -- SKIPPED for a frame the engine is showing
            // only so the human can look at the board (g_play_frame_no_ordinal). Those frames were
            // added on 2026-09-04 so Commit Line stops at the line; numbering them would renumber
            // every later decision and misfile the cast-order pins a saved reference replays by
            // ordinal. -1 => WriteDecisionJson omits the field, which is what "carries no pin" means.
            const int this_main_ordinal = g_play_frame_no_ordinal ? -1 : main_ordinal++;
            // ---- FULL-ENUM OVERRIDE (USER 2026-10-03) ------------------------------------------
            // *"I would like to change things in a way that allows these lines to be played, but to
            // record that the search failed rather than preventing me from proceeding."*
            //
            // The viewer valve must drop a group on any frame over its bound, and whatever it drops
            // makes some rules-legal line unreachable -- on the reported frame it dropped the SECOND
            // hand copy of Golem-Skin Gauntlets, so "cast two this turn" could not be played at all.
            // This re-enumerates THIS frame with the player's own cards pinned into the valve's keep
            // set, so the line is there to be indexed.
            //
            // REPLACED IN PLACE, and keyed on the MAIN ORDINAL, because the index has to survive a
            // replay: AIEngine applies `plans[idx]` from this very vector, and a saved reference
            // re-runs with `--full-enum "<ord>:<names>"` so the same ordinal is re-enumerated the
            // same way before its recorded pick is consumed. Anything else re-opens the index-drift
            // bug CheckLine's `menu` parameter exists to close.
            //
            // It runs BEFORE the pick is consumed, which is what makes the live frame and the replay
            // agree -- the live path reaches it again through the directive below.
            if (this_main_ordinal >= 0) { ApplyFullEnum(s, plans, is_pre, this_main_ordinal); }
        claude_retry_1:  // --interactive: new picks arrived on stdin; re-test the consume branch
            if (cursor < choices.size())
            {
                int chosen = choices[cursor++];
                ++decisions_made;
                if (!log_dir.empty())
                {
                    // Record this resolved decision (state + plans + the chosen index).
                    // Only the completing full-CSV run writes the trace file (below).
                    std::ostringstream ss;
                    ss << "{ \"chosen\": " << chosen;
                    // #10 reference round-trip: record the APPLIED cast order (the human's pin) on the
                    // main-phase trace entry, so a saved reference that reordered can be replayed by the
                    // reference checks (which reconstruct --cast-order "<main_ordinal>:names" from this).
                    // Absent (no reorder) => omitted => the reference replays in canonical order unchanged.
                    if (g_play_cast_order_chooser)
                    {
                        std::vector<std::string> ord = (*g_play_cast_order_chooser)(this_main_ordinal);
                        if (!ord.empty())
                        {
                            ss << ", \"cast_order\": [";
                            for (size_t j = 0; j < ord.size(); ++j) { if (j) ss << ", "; JsonStr(ss, ord[j]); }
                            ss << "]";
                        }
                    }
                    // FULL-ENUM round-trip, for exactly the reason cast_order has one: `chosen` is
                    // a POSITIONAL index, so a replay that does not reproduce THIS frame's menu
                    // applies a different line. A frame whose valve kept a PINNED set of groups has
                    // a different menu from the same frame enumerated normally, so a reference that
                    // used the override and did not say so would silently drift -- which is the
                    // play-drift class, not a cosmetic omission.
                    //
                    // THE NAMES, not a bare `true`: the pin is what shapes the menu, so a replay
                    // needs the same names to rebuild the same list. (The bare flag belonged to the
                    // suspend route, where the frame's menu was a function of the frame alone.) The
                    // reference checks reconstruct `--full-enum "<ord>:<names>"` from this. Omitted
                    // (the overwhelming majority) => never overridden => replays unchanged.
                    {
                        const std::map<int, std::vector<std::string>>::const_iterator fe =
                            full_enum_pins.find(this_main_ordinal);
                        if (this_main_ordinal >= 0 && fe != full_enum_pins.end()
                            && !fe->second.empty())
                        {
                            ss << ", \"full_enum\": [";
                            for (size_t j = 0; j < fe->second.size(); ++j)
                            { if (j) ss << ", "; JsonStr(ss, fe->second[j]); }
                            ss << "]";
                        }
                    }
                    ss << ", \"decision\": ";
                    WriteDecisionJson(ss, s, plans, is_pre, di, reveal_count, draw_log, event_log, dropped_log, this_main_ordinal, reveal_log, chosen, dropped_reason_log);
                    ss << "}";
                    trace.push_back(ss.str());
                }
                // This main-phase decision has been consumed (it was shown in a prior viewer step);
                // its draws were already reported. Clear so the NEXT emitted decision reports only
                // the draws that happen AFTER it (turn draw / cantrip draws of the next segment).
                draw_log.clear();
                reveal_log.clear();
                event_log.clear();
                dropped_log.clear();
                dropped_reason_log.clear();
                return chosen;
            }
            // --choices-then-auto: the scripted prefix ends HERE; the search plays the rest.
            if (then_auto) { return HandBackToSearch(s); }
            // Human-play line reconciliation: if a --validate-line was supplied, this is the
            // FIRST un-chosen main-phase decision -- reconcile the hand-assembled line against
            // the model instead of dumping the plan menu. Accept -> emit the matched plan index
            // (the bridge records it and the game proceeds); reject -> classify (illegal vs
            // legal-but-not-enumerated) so the GUI can offer to store it as an artifact.
            if (!validate_line.empty())
            {
                WriteValidation(std::cout, validate_line, s, plans, is_pre, di, this_main_ordinal);
                std::exit(71);   // distinct code: "validation verdict emitted"
            }
            std::cout << "<<<CLAUDE_DECISION>>>\n";
            WriteDecisionJson(std::cout, s, plans, is_pre, di, reveal_count, draw_log, event_log, dropped_log, this_main_ordinal, reveal_log, -1, dropped_reason_log);
            std::cout << "<<<END_DECISION>>>\n";
            std::cout.flush();
            // --interactive: the wait can be broken by PICKS (resume the game) or by a
            // `@validate-line` DIRECTIVE, which is answered in place and does NOT consume a pick
            // -- the child stays parked on this same frame and waits again. See AwaitNext.
            for (;;)
            {
                const Await a = AwaitNext();
                if (a == Await::Picks) { goto claude_retry_1; }
                if (a != Await::Validate) { std::exit(70); }   // "more input needed"
                WriteValidation(std::cout, pending_validate_line, s, plans, is_pre, di,
                                this_main_ordinal);
            }
        });

    // Vial-as-a-choice: claude decides each Aether Vial upkeep charge. Shares the single
    // --choices stream + cursor with the main chooser (consulted at upkeep, before the
    // main phase). Reply 1 = add a counter, 0 = hold. (Future default: only surface this
    // when the decision is genuinely ambiguous, not every upkeep.)
    ai.SetExternalVialChooser(
        [this](const GameState& s, const Permanent& vial, bool heuristic) -> bool
        {
            int di = static_cast<int>(cursor);
        claude_retry_2:  // --interactive: new picks arrived on stdin; re-test the consume branch
            if (cursor < choices.size())
            {
                int chosen = choices[cursor++];
                ++decisions_made;
                if (!log_dir.empty())
                {
                    std::ostringstream ss;
                    ss << "{ \"chosen\": " << chosen << ", \"decision\": ";
                    WriteVialDecisionJson(ss, s, vial, di, heuristic);
                    ss << "}";
                    trace.push_back(ss.str());
                }
                return chosen != 0;
            }
            std::cout << "<<<CLAUDE_DECISION>>>\n";
            WriteVialDecisionJson(std::cout, s, vial, di, heuristic);
            std::cout << "<<<END_DECISION>>>\n";
            std::cout.flush();
            if (AwaitMoreChoices()) { goto claude_retry_2; }
            std::exit(70);
        });

    // Echo pay-or-sacrifice (claude-play): the human decides whether to pay each echo creature's upkeep
    // cost. Shares the single --choices stream + cursor with the main chooser (consulted at upkeep,
    // before the main phase). Reply 1 = pay (keep), 0 = sacrifice. AIEngine only calls this when paying
    // is affordable, so every emission is a genuine choice.
    ai.SetExternalEchoChooser(
        [this](const GameState& s, const Permanent& creature, bool heuristic) -> bool
        {
            std::string echo_cost;
            const CardDefinition* d = CardDatabase::Instance().LookupCached(creature.card);
            if (d && d->params.echo_cost) { echo_cost = d->params.echo_cost->ToString(); }
            // Illusions of Grandeur's cumulative upkeep rides the echo prompt: the total ({2} x age counters, the
            // counter already added) and how it was reached.
            else if (d && d->params.cumulative_upkeep_cost)
            {
                echo_cost = UpkeepSacUnlessPayCost(s, *d, creature).ToString() + " (cumulative upkeep "
                          + d->params.cumulative_upkeep_cost->ToString() + " x " + std::to_string(creature.age_counters)
                          + " age counters)";
            }
            int di = static_cast<int>(cursor);
        claude_retry_3:  // --interactive: new picks arrived on stdin; re-test the consume branch
            if (cursor < choices.size())
            {
                int chosen = choices[cursor++];
                ++decisions_made;
                if (!log_dir.empty())
                {
                    std::ostringstream ss;
                    ss << "{ \"chosen\": " << chosen << ", \"decision\": ";
                    WriteEchoDecisionJson(ss, s, creature, echo_cost, di, heuristic);
                    ss << "}";
                    trace.push_back(ss.str());
                }
                return chosen != 0;
            }
            std::cout << "<<<CLAUDE_DECISION>>>\n";
            WriteEchoDecisionJson(std::cout, s, creature, echo_cost, di, heuristic);
            std::cout << "<<<END_DECISION>>>\n";
            std::cout.flush();
            if (AwaitMoreChoices()) { goto claude_retry_3; }
            std::exit(70);
        });

    // Mulligan keep/mulligan (claude-play): the human drives each London-mulligan attempt, sharing
    // the one --choices stream (these fire FIRST, before any turn decision). Reply 1 keep / 0 mulligan.
    // Skipped entirely under --force-mulligan (that reconstructs an exact recorded hand on the engine).
    ai.SetExternalMulliganChooser(
        [this](const std::vector<Card>& hand, int mull_count, bool on_play, bool ai_keep) -> bool
        {
            int di = static_cast<int>(cursor);
        claude_retry_4:  // --interactive: new picks arrived on stdin; re-test the consume branch
            if (cursor < choices.size())
            {
                int chosen = choices[cursor++];
                ++decisions_made;
                if (!log_dir.empty())
                {
                    std::ostringstream ss;
                    ss << "{ \"chosen\": " << chosen << ", \"decision\": ";
                    WriteMulliganDecisionJson(ss, hand, mull_count, on_play, ai_keep, di);
                    ss << "}";
                    trace.push_back(ss.str());
                }
                return chosen != 0;
            }
            std::cout << "<<<CLAUDE_DECISION>>>\n";
            WriteMulliganDecisionJson(std::cout, hand, mull_count, on_play, ai_keep, di);
            std::cout << "<<<END_DECISION>>>\n";
            std::cout.flush();
            if (AwaitMoreChoices()) { goto claude_retry_4; }
            std::exit(70);
        });

    // London bottoming (claude-play): after the kept hand, the human bottoms one card at a time.
    // Reply the hand INDEX to bottom. Shares the --choices stream, consumed right after the keep.
    ai.SetExternalBottomChooser(
        [this](const std::vector<Card>& hand, int ai_pick, const std::vector<char>& win_opt,
            int step, int total) -> int
        {
            int di = static_cast<int>(cursor);
            // The exhaustive table's joint recommendation (all K at once) when this deck is tabled -- the
            // GUI pre-selects it. Empty for a table-less deck (GUI falls back to the per-step deep hint).
            static const ExhaustiveKeepPolicy kNoExhaustive;   // fallback when the deck has no sidecar
            std::vector<int> ai_set = ExhaustiveBottomSet(
                hand, profile->exhaustive_keep ? *profile->exhaustive_keep : kNoExhaustive,
                total, state->on_the_play);
        claude_retry_5:  // --interactive: new picks arrived on stdin; re-test the consume branch
            if (cursor < choices.size())
            {
                int chosen = choices[cursor++];
                ++decisions_made;
                if (!log_dir.empty())
                {
                    std::ostringstream ss;
                    ss << "{ \"chosen\": " << chosen << ", \"decision\": ";
                    WriteBottomDecisionJson(ss, hand, ai_pick, win_opt, step, total, di, ai_set);
                    ss << "}";
                    trace.push_back(ss.str());
                }
                return chosen;
            }
            std::cout << "<<<CLAUDE_DECISION>>>\n";
            WriteBottomDecisionJson(std::cout, hand, ai_pick, win_opt, step, total, di, ai_set);
            std::cout << "<<<END_DECISION>>>\n";
            std::cout.flush();
            if (AwaitMoreChoices()) { goto claude_retry_5; }
            std::exit(70);
        });
}

// Resolution-time choosers that share the positional --choices stream: look-at-top dispositions
// (scry / surveil / reorder) and board-click targeting.
// ---- THE SEARCH-BACKED RESOLUTION DEFAULT (see the members) -------------------------------------------------------
static std::uint64_t SdMix(std::uint64_t h, std::uint64_t v)
{
    h ^= v + 0x9e3779b97f4a7c15ull + (h << 6) + (h >> 2);
    h *= 0x100000001b3ull;
    return h ^ (h >> 29);
}

std::vector<std::vector<int>> ClaudePlayHarness::SearchDefaultValues(
    const HumanDrawSpellSnapshot& snap, int known_top, bool is_pre, const std::vector<SdAnswer>& answers)
{
    std::vector<std::vector<int>> out(answers.size());
    if (profile == nullptr || snap.def == nullptr || answers.empty()) { return {}; }
    const int samples = std::max(1, sd_samples);
    // ONE blind sample per sample index, COMMON to every answer (the keyed refill keeps the unknown cards' relative
    // order), so answers differ by what they do, not by sample noise. Keyed off the visible state only.
    const int me = snap.entry.controller_index;
    std::uint64_t base = SdMix(0x5EA4C4DEF0ull, snap.pre.game_seed);
    base = SdMix(base, static_cast<std::uint64_t>(snap.pre.TurnSeq()));
    base = SdMix(base, static_cast<std::uint64_t>(snap.entry.source.m_number));
    base = SdMix(base, static_cast<std::uint64_t>(snap.pre.players[static_cast<std::size_t>(me)].library.size()));
    for (const Card& c : snap.pre.players[static_cast<std::size_t>(me)].hand)
    { base = SdMix(base, static_cast<std::uint64_t>(c.m_number)); }
    std::vector<std::size_t> todo;
    for (std::size_t a = 0; a < answers.size(); ++a)
    {
        const auto it = sd_memo.find({ snap.serial, answers[a].key });
        if (it != sd_memo.end()) { out[a] = it->second; } else { todo.push_back(a); }
    }
    const std::size_t njobs = todo.size() * static_cast<std::size_t>(samples);
    std::vector<int>       win(njobs, 0);
    std::vector<long long> tie(njobs, std::numeric_limits<long long>::max());
    std::atomic<std::size_t> next{ 0 };
    auto run_job = [&](std::size_t job)
    {
        const SdAnswer& ans = answers[todo[job / static_cast<std::size_t>(samples)]];
        const int j = static_cast<int>(job % static_cast<std::size_t>(samples));
        AIEngine eng(*profile, sd_depth, sd_budget_ms);
        eng.SetMaxTurns(sd_max_turns);
        eng.SetSearchPostCombat(auto_second_main);
        bool served = false;
        TopChooser tc = [&ans, &served](const GameState& st, const std::string&, const std::vector<Card>& lk,
                                        LookKind k) -> TopDisposition
        {
            if (!served) { served = true; return ans.disp; }
            return HeuristicTopDisposition(st, lk, k);
        };
        int calls = 0;
        DigChooser dc = [&ans, &calls](const GameState&, int, const std::string&, const std::vector<Card>& ex,
                                       const std::vector<int>&, int hp) -> int
        {
            const int want = (calls++ == 0) ? ans.pb_top : ans.pb_second;
            for (std::size_t e = 0; e < ex.size(); ++e) { if (ex[e].m_number == want) { return static_cast<int>(e); } }
            return hp;
        };
        const bool pb = ans.pb_top >= 0;
        try
        {
            win[job] = eng.ValueHumanResolutionSample(snap.pre, snap.entry, *snap.def, known_top, is_pre,
                                                      SdMix(base, static_cast<std::uint64_t>(j) + 1),
                                                      pb ? nullptr : &tc, pb ? &dc : nullptr, &tie[job]);
        }
        catch (const std::exception&) { win[job] = sd_max_turns + 1; }
    };
    // Every job on a FRESH thread (fresh thread-local search state => the value does not depend on which jobs shared
    // a thread, so neither does the default), at most sd_threads at once.
    const int lanes = std::max(1, std::min<int>(sd_threads, static_cast<int>(njobs)));
    std::vector<std::thread> lane_threads;
    for (int l = 0; l < lanes; ++l)
    {
        lane_threads.emplace_back([&]()
        {
            for (std::size_t job = next++; job < njobs; job = next++)
            {
                std::thread t(run_job, job);
                t.join();
            }
        });
    }
    for (std::thread& t : lane_threads) { t.join(); }
    for (std::size_t i = 0; i < todo.size(); ++i)
    {
        std::vector<int> w(static_cast<std::size_t>(samples));
        for (int j = 0; j < samples; ++j)
        { w[static_cast<std::size_t>(j)] = win[i * static_cast<std::size_t>(samples) + static_cast<std::size_t>(j)]; }
        out[todo[i]] = w;
        sd_memo[{ snap.serial, answers[todo[i]].key }] = std::move(w);
    }
    return out;
}

static double SdMean(const std::vector<int>& v)
{
    if (v.empty()) { return std::numeric_limits<double>::infinity(); }
    double t = 0.0;
    for (int x : v) { t += x; }
    return t / static_cast<double>(v.size());
}

// Does `a` CONVINCINGLY beat the static rule's answer `inc`? The samples are paired (common random numbers), so the
// test is on the per-sample differences: a lower mean AND a paired t >= 2 (differences all equal and positive count).
// A handful of samples is noisy; without this guard a single lucky sample would overrule the deck's rule.
static bool SdBeats(const std::vector<int>& a, const std::vector<int>& inc)
{
    const std::size_t n = std::min(a.size(), inc.size());
    if (n == 0) { return false; }
    double m = 0.0;
    for (std::size_t j = 0; j < n; ++j) { m += static_cast<double>(inc[j] - a[j]); }
    m /= static_cast<double>(n);
    if (m <= 1e-9) { return false; }
    if (n == 1) { return true; }
    double var = 0.0;
    for (std::size_t j = 0; j < n; ++j) { const double d = static_cast<double>(inc[j] - a[j]) - m; var += d * d; }
    var /= static_cast<double>(n - 1);
    if (var <= 1e-12) { return true; }
    return m / std::sqrt(var / static_cast<double>(n)) >= 2.0;
}

// The default among `vals` (one sample vector per displayed option): the static rule's pick unless some option
// convincingly beats it (SdBeats); then the lowest mean among those that do (ties to the lowest index).
static int SdPick(const std::vector<std::vector<int>>& vals, int static_def)
{
    if (static_def < 0 || static_def >= static_cast<int>(vals.size())) { return static_def; }
    int best = static_def;
    double best_mean = std::numeric_limits<double>::infinity();
    for (std::size_t k = 0; k < vals.size(); ++k)
    {
        if (static_cast<int>(k) == static_def || !SdBeats(vals[k], vals[static_cast<std::size_t>(static_def)])) { continue; }
        const double mk = SdMean(vals[k]);
        if (mk < best_mean - 1e-9) { best_mean = mk; best = static_cast<int>(k); }
    }
    return best;
}

int ClaudePlayHarness::SearchTopDefault(const GameState& s, const std::vector<Card>& looked, LookKind kind,
                                        const std::vector<TopOption>& opts, int static_def, bool compute,
                                        SearchDefaultInfo& out)
{
    out = SearchDefaultInfo{};
    const HumanDrawSpellSnapshot* snap = g_human_draw_spell;
    if (!search_defaults || snap == nullptr || snap->def == nullptr || opts.size() < 2 || looked.empty()) { return static_def; }
    // Only the spell's OWN look (Ponder's reorder, Preordain's scry), and only its first: the snapshot's library top
    // must be exactly what is being looked at. A scry land's ETB look, a watcher's chained look, anything else keeps
    // the static rule.
    const bool own_look = (kind == LookKind::Reorder && snap->def->params.cast_reorder > 0)
                       || (kind == LookKind::Scry    && snap->def->params.cast_scry    > 0);
    if (!own_look) { return static_def; }
    if (s.phase != Phase::PreCombatMain && s.phase != Phase::PostCombatMain) { return static_def; }
    const Library& lib = snap->pre.players[static_cast<std::size_t>(snap->entry.controller_index)].library;
    if (lib.size() < looked.size()) { return static_def; }
    for (std::size_t i = 0; i < looked.size(); ++i)
    { if (lib.RawAt(i).m_number != looked[i].m_number) { return static_def; } }
    // Fold the options by WHAT THEY DO (identical copies in the look make identical options).
    const int m = static_cast<int>(looked.size());
    std::vector<SdAnswer> answers;
    std::vector<int> answer_of(opts.size(), -1);
    std::map<std::string, int> by_key;
    for (std::size_t k = 0; k < opts.size(); ++k)
    {
        const TopDisposition& d = opts[k].disp;
        std::string key = d.shuffle ? "shuffle" : "top:";
        if (!d.shuffle)
        {
            std::vector<char> on(static_cast<std::size_t>(m), 0);
            for (int idx : d.top_order)
            { if (idx >= 0 && idx < m && !on[static_cast<std::size_t>(idx)]) { on[static_cast<std::size_t>(idx)] = 1; key += looked[static_cast<std::size_t>(idx)].m_name.str() + ","; } }
            key += "|away:";
            for (int i = 0; i < m; ++i) { if (!on[static_cast<std::size_t>(i)]) { key += looked[static_cast<std::size_t>(i)].m_name.str() + ","; } }
        }
        const auto it = by_key.find(key);
        if (it != by_key.end()) { answer_of[k] = it->second; continue; }
        answer_of[k] = static_cast<int>(answers.size());
        by_key[key] = answer_of[k];
        SdAnswer a;
        a.key  = key;
        a.disp = d;
        answers.push_back(std::move(a));
    }
    if (answers.size() < 2) { return static_def; }
    if (!compute) { out.deferred = true; out.static_default = static_def; return static_def; }   // sd_defer
    const std::vector<std::vector<int>> vals =
        SearchDefaultValues(*snap, m, s.phase == Phase::PreCombatMain, answers);
    if (vals.size() != answers.size()) { return static_def; }
    std::vector<std::vector<int>> per(opts.size());
    for (std::size_t k = 0; k < opts.size(); ++k) { per[k] = vals[static_cast<std::size_t>(answer_of[k])]; }
    const int best = SdPick(per, static_def);
    out.on = true;
    out.static_default = static_def;
    out.depth = sd_depth; out.budget_ms = sd_budget_ms; out.samples = std::max(1, sd_samples);
    out.values.assign(opts.size(), std::numeric_limits<double>::quiet_NaN());
    for (std::size_t k = 0; k < opts.size(); ++k) { out.values[k] = SdMean(per[k]); }
    return best;
}

int ClaudePlayHarness::SearchPutBackDefault(const GameState& s, int controller, const std::string& source,
                                            const std::vector<Card>& examined, int static_def, bool compute,
                                            SearchDefaultInfo& out)
{
    out = SearchDefaultInfo{};
    const HumanDrawSpellSnapshot* snap = g_human_draw_spell;
    if (!search_defaults || snap == nullptr || snap->def == nullptr || examined.empty()) { return static_def; }
    const bool top_slot    = source.find("(put back: top)")    != std::string::npos;
    const bool second_slot = source.find("(put back: second)") != std::string::npos;
    if (!top_slot && !second_slot) { return static_def; }
    // Brainstorm's shape (draw, then put back TWO, top first); a put-back-as-discard (Careful Study) is not this.
    if (snap->def->params.put_back_from_hand != 2 || snap->def->params.post_draw_discard > 0) { return static_def; }
    if (snap->entry.controller_index != controller) { return static_def; }
    if (s.phase != Phase::PreCombatMain && s.phase != Phase::PostCombatMain) { return static_def; }
    const Player& hp = s.players[static_cast<std::size_t>(controller)];
    // The eligible hand; at the second slot, the one eligible card no longer examined is the one put on top.
    std::vector<const Card*> elig;
    for (const Card& c : hp.hand) { if (PutBackEligible(c)) { elig.push_back(&c); } }
    auto examined_has = [&](int num)
    { for (const Card& c : examined) { if (c.m_number == num) { return true; } } return false; };
    int top_num = -1;
    if (second_slot)
    {
        for (const Card* c : elig)
        {
            if (examined_has(c->m_number)) { continue; }
            if (top_num >= 0) { return static_def; }   // more than one missing: not the shape we know
            top_num = c->m_number;
        }
        if (top_num < 0) { return static_def; }
    }
    // Identity classes (PutBackClassKey: the put-back fold's own), members in hand order.
    struct Cls { std::uint64_t key; std::vector<int> nums; };
    std::vector<Cls> classes;
    auto class_of = [&](const Card& c) -> std::uint64_t { return PutBackClassKey(s, c); };
    for (const Card* c : elig)
    {
        if (second_slot && c->m_number == top_num) { continue; }
        const std::uint64_t k = class_of(*c);
        auto it = std::find_if(classes.begin(), classes.end(), [&](const Cls& x) { return x.key == k; });
        if (it == classes.end()) { classes.push_back({ k, { c->m_number } }); } else { it->nums.push_back(c->m_number); }
    }
    std::uint64_t top_key = 0;
    if (second_slot) { for (const Card* c : elig) { if (c->m_number == top_num) { top_key = class_of(*c); } } }
    std::vector<SdAnswer> answers;
    std::vector<std::pair<std::uint64_t, std::uint64_t>> answer_cls;   // (top class, second class)
    auto add = [&](std::uint64_t ka, int a, std::uint64_t kb, int b)
    {
        SdAnswer x;
        x.key = "pb:" + std::to_string(ka) + ">" + std::to_string(kb);
        x.pb_top = a; x.pb_second = b;
        answers.push_back(std::move(x));
        answer_cls.push_back({ ka, kb });
    };
    if (top_slot)
    {
        for (const Cls& ca : classes)
            for (const Cls& cb : classes)
            {
                if (&ca == &cb) { if (ca.nums.size() >= 2) { add(ca.key, ca.nums[0], cb.key, ca.nums[1]); } continue; }
                add(ca.key, ca.nums[0], cb.key, cb.nums[0]);
            }
    }
    else
    {
        for (const Cls& cb : classes) { add(top_key, top_num, cb.key, cb.nums[0]); }
    }
    if (answers.size() < 2) { return static_def; }
    if (!compute) { out.deferred = true; out.static_default = static_def; return static_def; }   // sd_defer
    const std::vector<std::vector<int>> vals =
        SearchDefaultValues(*snap, SpellDrawCount(snap->pre, snap->def->params), s.phase == Phase::PreCombatMain, answers);
    if (vals.size() != answers.size()) { return static_def; }
    // Each examined card's samples: the best pair (lowest mean) it heads (top slot), or the pair it completes (second).
    std::vector<std::vector<int>> per(examined.size());
    for (std::size_t e = 0; e < examined.size(); ++e)
    {
        const std::uint64_t k = class_of(examined[e]);
        for (std::size_t a = 0; a < answers.size(); ++a)
        {
            const bool mine = top_slot ? answer_cls[a].first == k : answer_cls[a].second == k;
            if (mine && SdMean(vals[a]) < SdMean(per[e]) - 1e-9) { per[e] = vals[a]; }
        }
    }
    const int best = SdPick(per, static_def);
    out.on = true;
    out.static_default = static_def;
    out.depth = sd_depth; out.budget_ms = sd_budget_ms; out.samples = std::max(1, sd_samples);
    out.values.assign(examined.size(), std::numeric_limits<double>::quiet_NaN());
    for (std::size_t e = 0; e < examined.size(); ++e) { if (!per[e].empty()) { out.values[e] = SdMean(per[e]); } }
    return best;
}

void ClaudePlayHarness::InstallResolutionChoosers(AIEngine& ai)
{
    (void)ai;
    // Look-at-top resolution decisions (Scry / Surveil / Ponder-reorder). Fired from inside
    // ScryTop/SurveilTop/ReorderTopOrShuffle during REAL resolution (gated by g_reveal_logger, so
    // never the search). The player replies one option index into the enumerated dispositions;
    // shares the single --choices stream, consumed in resolution order like the vial decision.
    top_chooser =
        [this](const GameState& s, const std::string& source, const std::vector<Card>& looked,
            LookKind kind) -> TopDisposition
        {
            std::vector<TopOption> opts = EnumerateTopDispositions(kind, looked);
            // The STATIC default (the frame's heuristic_default and the search default's tie fallback): a provider
            // may give the human its own rule (DecisionProvider::HumanLookDefault -- Donate's keep buckets, USER
            // 2026-12-15); otherwise the autonomous rule.
            TopDisposition hd;
            if (!ResolveProvider(s).HumanLookDefault(s, looked, kind, hd)) { hd = HeuristicTopDisposition(s, looked, kind); }
            int def = 0;
            for (size_t i = 0; i < opts.size(); ++i)
            {
                if (opts[i].disp.shuffle == hd.shuffle && opts[i].disp.top_order == hd.top_order) { def = static_cast<int>(i); break; }
            }
            // --search-defaults: the search-backed default, computed only where it is read -- the emitted frame,
            // a reply that takes the default, and the saved trace -- never for a recorded pick replayed silently.
            // Under --search-defaults-defer (sd_defer) only a reply that takes the default (`need`) computes it; the
            // emitted frame and the trace of an explicit pick show the static rule with `search_deferred`.
            // sd_state: 0 = not asked, 1 = applicability only (deferred), 2 = computed.
            const int static_def = def;
            SearchDefaultInfo sdi;
            int sd_state = 0;
            auto search_def = [&](bool need)
            {
                const bool compute = need || !sd_defer;
                if (sd_state == 0 || (compute && sd_state == 1))
                {
                    sd_state = compute ? 2 : 1;
                    def = SearchTopDefault(s, looked, kind, opts, static_def, compute, sdi);
                }
                return def;
            };
            int di = static_cast<int>(cursor);
        claude_retry_6:  // --interactive: new picks arrived on stdin; re-test the consume branch
            if (cursor < choices.size())
            {
                int chosen = choices[cursor++];
                ++decisions_made;
                if (chosen < 0 || chosen >= static_cast<int>(opts.size())) { chosen = search_def(true); }
                if (!log_dir.empty())
                {
                    std::ostringstream ss;
                    ss << "{ \"chosen\": " << chosen << ", \"decision\": ";
                    WriteTopDecisionJson(ss, s, source, looked, kind, opts, search_def(false), di, &sdi);
                    ss << "}";
                    trace.push_back(ss.str());
                }
                return opts[chosen].disp;
            }
            std::cout << "<<<CLAUDE_DECISION>>>\n";
            WriteTopDecisionJson(std::cout, s, source, looked, kind, opts, search_def(false), di, &sdi);
            std::cout << "<<<END_DECISION>>>\n";
            std::cout.flush();
            if (AwaitMoreChoices()) { goto claude_retry_6; }
            std::exit(70);
        };
    g_play_top_chooser = &top_chooser;

    // Board-click targeting for uniform-damage spells (fixed burn, Crackle). Fired from
    // CastSpellFromHand during the real cast; shares the --choices stream. The player replies one
    // option index (a target set). Prepopulated default = the AI's heuristic pick (usually face).
    target_chooser =
        [this](const GameState& s, const CardDefinition& def, int controller, int max_targets,
            int per_target_damage, const std::vector<ChosenTarget>& heuristic) -> std::vector<ChosenTarget>
        {
            // en-Kor shields (Nomads / Shaman en-Kor's {0}, dmgrx::AddShieldRider): a damage event (any source --
            // a sweeper, a reflection trigger, Guilty Conscience, the Doll's ping; step 9b) is about to
            // deal `per_target_damage` to the en-Kor; the player divides it between the en-Kor itself (= no
            // shield) and the other creatures they control (one {0} activation per point moved). The
            // `divide` decision over dmgrx::t_viewer_shield's legal set (the en-Kor FIRST), the reply one
            // integer per legal creature summing to the total. Default = the engine's allocation.
            if (dmgrx::t_viewer_shield != nullptr && def.params.redirect_shield)
            {
                const dmgrx::ShieldPrompt& pr = *dmgrx::t_viewer_shield;
                std::vector<ChosenTarget> legal; std::vector<std::string> legal_labels;
                for (std::size_t k = 0; k < pr.legal.size(); ++k)
                {
                    const Permanent& p = s.battlefield[static_cast<std::size_t>(pr.legal[k])];
                    legal.push_back({ 1, pr.legal[k], 0 });
                    legal_labels.push_back(ProtocolPTLabel(p, s) + (k == 0 ? " (keep: not redirected)" : ""));
                }
                const int total = pr.total;
                const int need  = static_cast<int>(legal.size());
                const std::vector<int>& defaults = pr.defaults;
                const std::string note = "reply one integer per creature (in this order), each >= 0, summing to "
                    + std::to_string(total) + ": how much of the " + std::to_string(total) + " damage about to be "
                    "dealt to " + def.card.m_name.str() + " stays on it (the first entry) or is redirected onto "
                    "each other creature you control (one {0} activation per point). Default = the engine's allocation.";
                int di = static_cast<int>(cursor);
            claude_retry_shield:  // --interactive: new picks arrived on stdin; re-test the consume branch
                if (cursor + need <= static_cast<int>(choices.size()))
                {
                    std::vector<int> amts(need);
                    int sum = 0;
                    for (int i = 0; i < need; ++i) { int a = choices[cursor++]; if (a < 0) { a = 0; } amts[i] = a; sum += a; }
                    ++decisions_made;
                    std::vector<ChosenTarget> built;
                    for (int i = 0; i < need; ++i)
                    { if (amts[i] > 0) { ChosenTarget c = legal[i]; c.amount = amts[i]; built.push_back(c); } }
                    if (!log_dir.empty())
                    {
                        std::ostringstream ss;
                        // A reply that does not sum is replaced by the engine's allocation (`defaults`): the trace records
                        // what was APPLIED, with the bad reply kept under "rejected" (sweep 930005, 2026-11-20).
                        const bool applied_reply = (sum == total);
                        const std::vector<int>& applied = applied_reply ? amts : defaults;
                        ss << "{ \"chosen\": [";
                        for (int i = 0; i < need; ++i) { if (i) ss << ", "; ss << applied[i]; }
                        ss << "]";
                        if (!applied_reply)
                        {
                            ss << ", \"rejected\": [";
                            for (int i = 0; i < need; ++i) { if (i) ss << ", "; ss << amts[i]; }
                            ss << "]";
                        }
                        ss << ", \"decision\": ";
                        WriteDivideDecisionJson(ss, s, def.card.m_name.str(), legal, legal_labels, total, defaults, di,
                                                /*allow_none=*/false, note);
                        ss << "}";
                        trace.push_back(ss.str());
                    }
                    if (sum != total) { WarnDivideFallback(def.card.m_name.str(), sum, total); }
                    return sum == total ? built : heuristic;
                }
                std::cout << "<<<CLAUDE_DECISION>>>\n";
                WriteDivideDecisionJson(std::cout, s, def.card.m_name.str(), legal, legal_labels, total, defaults, di,
                                        /*allow_none=*/false, note);
                std::cout << "<<<END_DECISION>>>\n";
                std::cout.flush();
                if (AwaitMoreChoices()) { goto claude_retry_shield; }
                std::exit(70);
            }
            // Forgotten Ancient's upkeep move (upkeep_move_self_plus_counters; SpellEffects.h
            // PerformUpkeepMoveSelfCounters): "you may move any number of +1/+1 counters from this creature onto
            // other creatures". The `divide` decision over the resolver's UNFOLDED legal set, passed as `heuristic`
            // (Forgotten Ancient FIRST = kept, then every other creature, ours then the opponent's), each entry's
            // amount = the engine's pick. The reply is one integer per entry summing to the counters on it.
            if (def.params.upkeep_move_self_plus_counters)
            {
                (void)max_targets;
                std::vector<ChosenTarget> legal; std::vector<std::string> legal_labels; std::vector<int> defaults;
                for (std::size_t k = 0; k < heuristic.size(); ++k)
                {
                    const ChosenTarget& h = heuristic[k];
                    const Permanent& p = s.battlefield[static_cast<std::size_t>(h.index)];
                    legal.push_back({ 1, h.index, 0 });
                    defaults.push_back(h.amount);
                    legal_labels.push_back(ProtocolPTLabel(p, s)
                                           + (k == 0 ? " (keep on " + def.card.m_name.str() + ")"
                                              : p.controller_index == controller ? " (yours)" : " (opponent's)"));
                }
                if (legal.empty()) { return heuristic; }
                const int total = per_target_damage;
                const int need  = static_cast<int>(legal.size());
                const std::string note = "reply one integer per creature (in this order), each >= 0, summing to "
                    + std::to_string(total) + ": how many of the " + std::to_string(total) + " +1/+1 counters on "
                    + def.card.m_name.str() + " stay on it (the first entry) or move onto each other creature. "
                    "Default = the engine's move.";
                int di = static_cast<int>(cursor);
            claude_retry_fa_move:  // --interactive: new picks arrived on stdin; re-test the consume branch
                if (cursor + need <= static_cast<int>(choices.size()))
                {
                    std::vector<int> amts(need);
                    int sum = 0;
                    for (int i = 0; i < need; ++i) { int a = choices[cursor++]; if (a < 0) { a = 0; } amts[i] = a; sum += a; }
                    ++decisions_made;
                    std::vector<ChosenTarget> built;
                    for (int i = 0; i < need; ++i)
                    { if (amts[i] > 0) { ChosenTarget c = legal[i]; c.amount = amts[i]; built.push_back(c); } }
                    if (!log_dir.empty())
                    {
                        std::ostringstream ss;
                        const bool applied_reply = (sum == total);
                        const std::vector<int>& applied = applied_reply ? amts : defaults;
                        ss << "{ \"chosen\": [";
                        for (int i = 0; i < need; ++i) { if (i) ss << ", "; ss << applied[i]; }
                        ss << "]";
                        if (!applied_reply)
                        {
                            ss << ", \"rejected\": [";
                            for (int i = 0; i < need; ++i) { if (i) ss << ", "; ss << amts[i]; }
                            ss << "]";
                        }
                        ss << ", \"decision\": ";
                        WriteDivideDecisionJson(ss, s, def.card.m_name.str(), legal, legal_labels, total, defaults, di,
                                                /*allow_none=*/false, note);
                        ss << "}";
                        trace.push_back(ss.str());
                    }
                    if (sum != total) { WarnDivideFallback(def.card.m_name.str(), sum, total); }
                    return sum == total ? built : heuristic;
                }
                std::cout << "<<<CLAUDE_DECISION>>>\n";
                WriteDivideDecisionJson(std::cout, s, def.card.m_name.str(), legal, legal_labels, total, defaults, di,
                                        /*allow_none=*/false, note);
                std::cout << "<<<END_DECISION>>>\n";
                std::cout.flush();
                if (AwaitMoreChoices()) { goto claude_retry_fa_move; }
                std::exit(70);
            }
            // Fury's ETB (etb_damage_divided_creatures): "N damage divided as you choose among any
            // number of target creatures and/or planeswalkers". The `divide` decision with the
            // resolver's OWN legal set (DividedCreatureDamageTargets -- creatures of both sides, no
            // faces) and allow_none: an all-zero reply chooses no targets. Default = the engine's
            // allocation (`heuristic`). One integer per legal target, read positionally.
            if (def.params.etb_damage_divided_creatures > 0)
            {
                (void)max_targets;
                std::vector<ChosenTarget> legal; std::vector<std::string> legal_labels;
                for (int bi : DividedCreatureDamageTargets(s, controller))
                {
                    const Permanent& p = s.battlefield[static_cast<std::size_t>(bi)];
                    legal.push_back({ 1, bi, 0 });
                    legal_labels.push_back(ProtocolPTLabel(p, s)
                                           + (p.controller_index == controller ? " (yours)" : ""));
                }
                if (legal.empty()) { return heuristic; }
                const int total = per_target_damage;
                const int need  = static_cast<int>(legal.size());
                std::vector<int> defaults(need, 0);
                for (const ChosenTarget& h : heuristic)
                {
                    for (int i = 0; i < need; ++i)
                    { if (legal[i].index == h.index) { defaults[i] += h.amount; } }
                }
                int di = static_cast<int>(cursor);
            claude_retry_fury:  // --interactive: new picks arrived on stdin; re-test the consume branch
                if (cursor + need <= static_cast<int>(choices.size()))
                {
                    std::vector<int> amts(need);
                    int sum = 0;
                    for (int i = 0; i < need; ++i) { int a = choices[cursor++]; if (a < 0) { a = 0; } amts[i] = a; sum += a; }
                    ++decisions_made;
                    std::vector<ChosenTarget> built;
                    for (int i = 0; i < need; ++i)
                    { if (amts[i] > 0) { ChosenTarget c = legal[i]; c.amount = amts[i]; built.push_back(c); } }
                    const bool ok = (sum == total) || (sum == 0);   // all-zero = no targets (legal)
                    if (!log_dir.empty())
                    {
                        std::ostringstream ss;
                        // A reply that does not sum is replaced by the engine's allocation (`defaults`): the trace records
                        // what was APPLIED, with the bad reply kept under "rejected" (sweep 930005, 2026-11-20).
                        const bool applied_reply = (ok);
                        const std::vector<int>& applied = applied_reply ? amts : defaults;
                        ss << "{ \"chosen\": [";
                        for (int i = 0; i < need; ++i) { if (i) ss << ", "; ss << applied[i]; }
                        ss << "]";
                        if (!applied_reply)
                        {
                            ss << ", \"rejected\": [";
                            for (int i = 0; i < need; ++i) { if (i) ss << ", "; ss << amts[i]; }
                            ss << "]";
                        }
                        ss << ", \"decision\": ";
                        WriteDivideDecisionJson(ss, s, def.card.m_name.str(), legal, legal_labels, total, defaults, di,
                                                /*allow_none=*/true);
                        ss << "}";
                        trace.push_back(ss.str());
                    }
                    if (!ok) { WarnDivideFallback(def.card.m_name.str(), sum, total); }
                    return ok ? built : heuristic;
                }
                std::cout << "<<<CLAUDE_DECISION>>>\n";
                WriteDivideDecisionJson(std::cout, s, def.card.m_name.str(), legal, legal_labels, total, defaults, di,
                                        /*allow_none=*/true);
                std::cout << "<<<END_DECISION>>>\n";
                std::cout.flush();
                if (AwaitMoreChoices()) { goto claude_retry_fury; }
                std::exit(70);
            }
            // Own-creature pump (Invigorate): legal targets are the controller's creatures, not
            // damage targets, and the dialog reads "+P/+T" rather than "N damage".
            const bool own_pump = (def.tmpl == CardTemplate::PumpSpell) && def.params.target_own_creature;
            const std::string pump_desc = own_pump
                ? ("+" + std::to_string(def.params.power_bonus) + "/+" + std::to_string(def.params.tough_bonus))
                : std::string();
            // Creature removal (Swords to Plowshares): legal targets are the OPPONENT's creatures; the
            // exile makes the opponent gain life = the creature's power (a Tainted Remedy flips that to
            // a loss -- the whole point of the deck), so surface the target as a human choice.
            const bool exile_removal = (def.tmpl == CardTemplate::Removal);
            const bool mill_removal = IsTargetedDestroy(def.params);
            // Tuck removal (Unexpectedly Absent) neither exiles nor gains life -- the Swords wording
            // here was actively misleading in a lifegain-trigger deck (5d sweep, gi=9).
            // With allow_self_target the wording must not say "you" for a target whose controller may be
            // EITHER side -- the rider gives the life to the exiled creature's CONTROLLER (CR: "its
            // controller"), so self-targeting gains US life and is a real line in a lifegain deck.
            // Path to Exile (land_search_for_removal_controller): the rider is a LAND SEARCH by the exiled
            // creature's controller -- the Swords life wording would be wrong for it.
            // Hullbreaker Horror / Brinelin (Sea Creatures I4): the optional bounce TRIGGER, asked by
            // FireBounceTriggerInstance with the source's def. Either side, (no target) declines.
            const bool bounce_trigger = def.params.cast_trigger_bounce_nonland || def.params.etb_bounce_nonland;
            const std::string remove_desc = bounce_trigger
                ? std::string("returned to its owner's hand (a token ceases to exist; counters and Auras are lost) "
                              "-- pick the (no target) option to decline")
                : def.params.bounce_target_permanent
                ? std::string("returned to its owner's hand (tokens cease to exist)")
                : def.params.bounce_opponent_nonland_permanent
                ? std::string("returned to its owner's hand (tokens cease to exist)")
                : mill_removal && def.params.destroy_same_name_too
                ? std::string("destroyed together with every other permanent with the same name, either side "
                              "(tokens cease to exist)")
                : mill_removal && def.params.destroy_target && def.params.destroy_target_creature_max_mv <= 0
                    && !def.params.modal_counter_or_destroy_by_controller_graveyard
                ? std::string("destroyed (a token ceases to exist; its dies triggers -- undying -- apply)")
                : mill_removal ? std::string("destroyed if it still meets the mana-value limit at resolution")
                : !exile_removal ? std::string()
                : def.params.tuck_to_library
                ? std::string("put into its owner's library just beneath the top X cards (a token ceases to exist); no life gain")
                : def.params.land_search_for_removal_controller
                ? std::string("exiled; ITS CONTROLLER may search for a basic land, put it onto the battlefield "
                              "tapped, then shuffle -- so your OWN creature fetches YOU one (the opponent's "
                              "search does nothing here)")
                : def.params.allow_self_target
                ? std::string("exiled; ITS CONTROLLER gains life equal to its power -- so targeting your OWN "
                              "creature gains YOU that life (a Tainted Remedy / Plague Drone flips an "
                              "opponent's gain to a loss)")
                : std::string("exiled; you gain life equal to its power (a Tainted Remedy / Plague Drone flips that to a life loss)");
            // Creature-targeting burn (Searing Blood "target creature"; Searing Blaze "... that player
            // controls"): the human picks WHICH creature takes the damage. Own creatures are offered too
            // (cast for prowess with no opponent creature). Not the face-inclusive damage-target set.
            const bool creature_burn = (def.tmpl == CardTemplate::DirectDamage)
                && (def.params.targeting == Targeting::Creature || def.params.targeting == Targeting::Multi)
                && !def.params.damage_divided;
            const bool players_only = (def.params.targeting == Targeting::Player);
            // Crackle with Power: a generic "up to X targets, 5X each" spell. The opponent FACE is a
            // NORMAL, optional target (CrackleTargetOrder[0]), NOT a forced hit -- the human may target
            // it, deselect it, and add creatures/self. Legal set + order come from CrackleTargetOrder
            // (opponent face, opponent creatures, own non-Hinata, self-if-safe, Hinata last). The count
            // is bounded [min, max]: min = the committed plan's paid discount (heuristic.size()), max =
            // max_targets (= min(X, #legal)). No separate count dialog -- the count IS the selection.
            const bool crackle = IsXCountTargetSpell(def);   // + a fixed up-to-N X burn (Fall of the Titans)
            // Zada/Mirrorwing solo-target trick (viewer feedback 2026-08-12 #2/#3): the legal set is
            // EVERY own creature (the rules-legal board, like Invigorate's own-pump) -- the searched
            // variant target arrives only as the preselected heuristic default. Strive (Twinflame)
            // passes max_targets = 1 + paid extras with the floor equal to the ceiling; an up-to-one
            // trick (Gold Rush / Scale the Heights) allows an EMPTY pick (untargeted cast).
            const bool trick = def.params.solo_target_trick;
            const bool activated_target = def.params.tap_target_pump_cost.has_value();
            // Shaman en-Kor's {1}{W} source pull (dmgrx::AddPullRider, at ANY damage event -- step 9b): "any number" of target
            // creatures, either side, up to what the mana affords (max_targets); min 0 = no pull.
            const bool pull_viewer = dmgrx::t_viewer_pull != nullptr && def.params.redirect_pull_cost.has_value();
            // The cipher decisions (Hidden Strings, Stolen Identity, Hands of Binding, every encode): the engine's own list.
            const CipherPrompt* cipher_ask = t_cipher_prompt;
            const std::string ability_desc = cipher_ask != nullptr ? cipher_ask->desc : pull_viewer
                ? "pulled: the damage this event's source would deal it is dealt to " + def.card.m_name.str()
                  + " instead (one " + def.params.redirect_pull_cost->ToString() + " activation per creature chosen; "
                  "its {0} shields can then move that damage on)"
                : (trick && def.params.grants_temp_indestructible)
                ? std::string("given indestructible (and hexproof) until end of turn")
                  + (def.params.cast_scry > 0 ? "; then you scry " + std::to_string(def.params.cast_scry) : std::string())
                : !activated_target ? std::string()
                : def.params.tap_target_pump_sets_island ? "made an Island until end of turn"
                : def.params.tap_target_pump_taps_target_land ? "tapped"
                : def.params.tap_target_pump_grants_unblockable ? "unblockable this turn"
                : !def.params.tap_target_pump_power_per_subtype.empty() ? "given the ability's power change"
                : "given the ability's pump";
            // Sakashima's Protege "enter as a copy of any permanent that entered this turn"
            // (ChooseCopyEntrantIndex routes here with the Protege's own def, e.g. off a cascade
            // flip): the legal set is EVERY battlefield permanent with entered_this_turn -- either
            // side, creature or not (a Breaching Dragonstorm copy re-fires its exile trigger; a
            // land entrant is legal too) -- plus DECLINE (min 0: enter as the printed 3/1). The
            // 5d sweep found the old fall-through to CollectDamageTargets offered faces + stale
            // creatures (silent no-ops) while hiding the real noncreature entrants.
            const bool copy_entrant = def.params.enter_as_copy_of_entrant
                                   || def.params.enter_as_copy_of_creature;
            const std::string copy_desc = def.params.enter_as_copy_of_creature
                ? std::string("enters as a copy of the chosen creature")
                : copy_entrant ? std::string("enters as a copy of the chosen this-turn entrant")
                               : std::string();
            // "TARGET PLAYER gains N life" (Heroes' Reunion, Rest for the Weary; ApplyCastLifegain asks
            // at resolution with per_target_damage = the amount): the legal set is BOTH players --
            // human play is never pruned, so the autonomous self-target prune does not apply here.
            const bool lifegain_player = def.params.cast_lifegain_target_player;
            const std::string lifegain_desc = lifegain_player
                ? ("gains " + std::to_string(per_target_damage) + " life") : std::string();
            // Stuffy Doll's as-enters choice (dmgrx::EtbChoosePlayer sets t_viewer_legal to the two players).
            // The Doll's reflection itself never prompts: its recipient is this choice, fixed.
            const std::string choose_player_desc = (dmgrx::t_viewer_legal != nullptr && def.params.etb_choose_player)
                ? std::string("this creature deals the damage it is dealt to") : std::string();
            // "Enchant player" Aura (Curses; ResolveCurseEnchantedPlayer asks at resolution): players only.
            const std::string enchant_player_desc = def.params.enchant_player
                ? std::string("enchants (its triggers and static apply to that player)") : std::string();
            std::vector<ChosenTarget> legal; std::vector<std::string> legal_labels;
            // The Doll's as-enters choice reads the same engine list (its two players). It used to fall through to
            // the generic target list, offering creatures that EtbChoosePlayer then silently turned into 'the
            // opponent' (Stuffy Doll claude-play sweep 2026-11-20, seed 930004).
            if (cipher_ask != nullptr)
            {
                for (int bi : cipher_ask->legal)
                {
                    const Permanent& p = s.battlefield[static_cast<std::size_t>(bi)];
                    legal.push_back({ 1, bi, 0 });
                    legal_labels.push_back((p.card.IsCreature() ? ProtocolPTLabel(p, s) : p.card.m_name.str())
                        + (p.tapped ? " [tapped]" : "")
                        + (p.controller_index == controller ? " (yours)" : " (opponent)"));
                }
            }
            else if (dmgrx::t_viewer_legal != nullptr && (dmgrx::t_viewer_reflection || !choose_player_desc.empty()))
            {
                // (Keyed on the resolver's flag, not on def.params.reflect_dealt_damage: a Spiteful Sliver's
                // GRANTED reflection resolves with the damaged Sliver's def, which carries no own reflection.)
                // A damage-reflection trigger resolving (dmgrx::ResolveTrig, design 4.1 / 6): "whenever this
                // creature is dealt damage, it deals that much damage to <target>". The legal set is the
                // ENGINE's own (stable ids, opponent's face first; human play lifts F1 and the provider
                // prune, so our own face and every creature it may target are offered).
                for (int id : *dmgrx::t_viewer_legal)
                {
                    if (id < 0)
                    {
                        const int pl = -1 - id;
                        legal.push_back({ 0, pl, 0 });
                        legal_labels.push_back(pl == controller ? "You (face)" : "Opponent (face)");
                        continue;
                    }
                    for (int bi = 0; bi < static_cast<int>(s.battlefield.size()); ++bi)
                    {
                        const Permanent& p = s.battlefield[static_cast<std::size_t>(bi)];
                        if (p.card.m_number != id) { continue; }
                        legal.push_back({ 1, bi, 0 });
                        legal_labels.push_back(ProtocolPTLabel(p, s)
                            + (p.controller_index == controller ? " (yours)" : " (opponent)"));
                        break;
                    }
                }
            }
            else if (pull_viewer)
            {
                for (int bi : dmgrx::t_viewer_pull->legal)
                {
                    const Permanent& p = s.battlefield[static_cast<std::size_t>(bi)];
                    legal.push_back({ 1, bi, 0 });
                    legal_labels.push_back(ProtocolPTLabel(p, s)
                        + (p.controller_index == controller ? " (yours)" : " (opponent)"));
                }
            }
            else if (def.params.incinerator_damage_trigger)
            {
                for (int bi = 0; bi < static_cast<int>(s.battlefield.size()); ++bi)
                {
                    const Permanent& p = s.battlefield[bi];
                    if (p.controller_index == controller || !BurnPermanentTargetLegal(s, controller, p)) { continue; }
                    legal.push_back({1, bi, 0}); legal_labels.push_back(p.card.m_name.str() + " (opponent)");
                }
            }
            else if (FixedTargetedBurn(def))
            {
                const auto pins = FixedBurnCandidates(s, controller, def);
                for (const auto& pin : pins)
                {
                    if (g_paired_burn_stage == 2 && pin.paired_controller != g_paired_burn_controller) { continue; }
                    const int target = g_paired_burn_stage == 2 ? pin.second : pin.first;
                    const ChosenTarget t = BurnChoiceForPin(s, controller, target);
                    bool seen = false;
                    for (const auto& old : legal)
                    { if (old.kind == t.kind && old.index == t.index) { seen = true; break; } }
                    if (seen) { continue; }
                    legal.push_back(t);
                    legal_labels.push_back(t.kind == 0 ? (t.index == controller ? "You (face)"
                                                          : t.index == 2 ? "Opponent head 2 (face)" : "Opponent (face)")
                        : s.battlefield[t.index].card.m_name.str()
                          + (s.battlefield[t.index].controller_index == controller ? " (yours)" : " (opponent)"));
                }
            }
            else if (lifegain_player)
            {
                legal.push_back({ 0, controller, 0 });     legal_labels.push_back("You (self)");
                legal.push_back({ 0, 1 - controller, 0 }); legal_labels.push_back("Opponent");
            }
            else if (def.params.enchant_player)
            {
                // "Enchant player" (Curses): every player, never a permanent. 2HG adds the opposing team's second head
                // (ChosenTarget{0,2}, the head-2 encoding Permanent::enchanted_player uses).
                const int opp = 1 - controller;
                legal.push_back({ 0, opp, 0 });        legal_labels.push_back("Opponent");
                if (gamesetup::OpponentHeads() >= 2 && controller == 0)
                { legal.push_back({ 0, 2, 0 });        legal_labels.push_back("Opponent head 2 (second head)"); }
                legal.push_back({ 0, controller, 0 }); legal_labels.push_back("You (self)");
            }
            else if (copy_entrant)
            {
                for (int bi = 0; bi < static_cast<int>(s.battlefield.size()); ++bi)
                {
                    const Permanent& p = s.battlefield[bi];
                    if (def.params.enter_as_copy_of_creature)
                    { if (!p.card.IsCreature()) { continue; } }
                    else if (!p.entered_this_turn) { continue; }
                    // Legend-rule self-destruction warning (user's s3 game, 2026-09-04: both
                    // Protegés copied the Maelstrom Wanderer already in play and silently died).
                    // The choice is LEGAL (CR 704.5j resolves it), so it stays offered -- but the
                    // heuristic skips such candidates (ChooseCopyEntrantIndex's legal()), and a
                    // human picking one deserves to know the copy is dead on arrival.
                    // Doom iff the controller ends up with TWO of the name once the copy enters:
                    // any permanent THEY control with the candidate's name counts -- INCLUDING the
                    // candidate itself when it is theirs (copying your own sole Wanderer makes the
                    // fatal pair; the s3 game hit exactly this shape).
                    bool legend_doom = false;
                    if (p.card.HasSupertype(Supertype::Legendary))
                    {
                        for (const Permanent& own : s.battlefield)
                        {
                            if (own.controller_index == controller
                                && own.card.m_name == p.card.m_name) { legend_doom = true; break; }
                        }
                    }
                    legal.push_back({ 1, bi, 0 });
                    legal_labels.push_back(p.card.m_name.str()
                        + (p.controller_index == controller ? " (yours" : " (opponent")
                        + (legend_doom ? " -- copy would immediately die to the legend rule!)"
                                       : ")"));
                }
            }
            else if (crackle)
            {
                for (int t : CrackleTargetOrder(s, controller, per_target_damage, def))
                {
                    if      (t == CRACKLE_OPP_FACE)  { legal.push_back({ 0, 1 - controller, 0 }); legal_labels.push_back("Opponent"); }
                    else if (t == CRACKLE_SELF_FACE) { legal.push_back({ 0, controller, 0 });     legal_labels.push_back("You (self)"); }
                    // 2HG's second opposing head (the rollout maps ChosenTarget{0, 2} back to it). Before
                    // 2026-11-28 this fell through to the creature branch with index -3 (s.battlefield[-3]).
                    else if (t == CRACKLE_OPP_FACE2) { legal.push_back({ 0, 2, 0 });              legal_labels.push_back("Opponent (second head)"); }
                    else                             { legal.push_back({ 1, t, 0 });              legal_labels.push_back(s.battlefield[t].card.m_name.str()); }
                }
                // "Any target" includes yourself at ANY damage (CR 115.4). CrackleExtraTargetOrder leaves the self
                // face out once the hit would be lethal -- an autonomous-order rule (its count-based extras must
                // never kill us) -- so a big Crackle's menu lacked "You (self)" while a small Fall of the Titans'
                // had it (Storage Lands claude-play sweep). The human still may pick it; appended LAST so every
                // existing option keeps its index.
                bool self_listed = false;
                for (const ChosenTarget& t : legal) { if (t.kind == 0 && t.index == controller) { self_listed = true; } }
                if (!self_listed) { legal.push_back({ 0, controller, 0 }); legal_labels.push_back("You (self) -- lethal to you"); }
            }
            else if (activated_target)
            {
                for (int bi = 0; bi < static_cast<int>(s.battlefield.size()); ++bi)
                {
                    const Permanent& p = s.battlefield[static_cast<std::size_t>(bi)];
                    if (!TapTargetPumpTargetLegalFor(s, p, controller, def, g_tap_target_pump_chooser_source))
                    { continue; }
                    legal.push_back({1, bi, 0});
                    legal_labels.push_back(p.card.m_name.str()
                        + (p.controller_index == controller ? " (yours)" : " (opponent)"));
                }
            }
            else if (trick && def.params.trick_targets_artifact_or_creature)
            {
                // Loran's Escape: "target artifact or creature" -- every artifact or creature, EITHER side, the
                // engine's own legality predicate (shroud; an opponent's hexproof, incl. an earlier Escape's).
                for (int bi = 0; bi < static_cast<int>(s.battlefield.size()); ++bi)
                {
                    const Permanent& p = s.battlefield[static_cast<std::size_t>(bi)];
                    if (!ArtifactOrCreatureTrickTargetLegal(s, controller, p)) { continue; }
                    legal.push_back({ 1, bi, 0 });
                    legal_labels.push_back(ProtocolPTLabel(p, s)
                        + (p.controller_index == controller ? " (yours)" : " (opponent)"));
                }
            }
            else if (trick)          { CollectOwnCreatureTargets(s, controller, legal, legal_labels); }
            else if (own_pump)       { CollectOwnCreatureTargets(s, controller, legal, legal_labels); }
            // Self-targeting removal (user, 2026-09-18): with allow_self_target the human sees BOTH
            // sides -- Swords on our own creature gains US its power in life. CollectCreatureTargets is
            // the existing both-sides collector and already filters shroud on the own side.
            else if (bounce_trigger)
            {
                // Every nonland permanent, BOTH sides (the shared legal test of BounceTriggerLegal, unfolded), plus
                // Hullbreaker's mode 1: each spell on the stack the controller does not control (never present
                // against the goldfish).
                for (int bi = 0; bi < static_cast<int>(s.battlefield.size()); ++bi)
                {
                    const Permanent& p = s.battlefield[bi];
                    if (p.card.IsLand() || !SpellCanTargetPermanent(s, controller, p) || DoomedEntrant(p, s)) { continue; }
                    legal.push_back({ 1, bi, 0 });
                    legal_labels.push_back(ProtocolPTLabel(p, s)
                        + (p.controller_index == controller ? " (yours)" : " (opponent)"));
                }
                if (def.params.cast_trigger_bounce_spell_opponent)
                {
                    for (int si = 0; si < static_cast<int>(s.stack.size()); ++si)
                    {
                        const StackEntry& spell = s.stack[si];
                        if (spell.type != StackEntry::EntryType::Spell || spell.controller_index == controller) { continue; }
                        legal.push_back({ 2, si, 0 });
                        legal_labels.push_back(spell.source.m_name.str() + " (opponent's spell on stack)");
                    }
                }
            }
            else if (def.params.bounce_target_permanent)
            {
                for (int bi = 0; bi < static_cast<int>(s.battlefield.size()); ++bi)
                {
                    const Permanent& p = s.battlefield[bi];
                    if (!SpellCanTargetPermanent(s, controller, p)) { continue; }
                    legal.push_back({1, bi, 0});
                    legal_labels.push_back(ProtocolPTLabel(p, s)
                        + (p.controller_index == controller ? " (yours)" : " (opponent)"));
                }
            }
            else if (def.params.bounce_opponent_nonland_permanent)
            {
                for (int bi = 0; bi < static_cast<int>(s.battlefield.size()); ++bi)
                {
                    const Permanent& p = s.battlefield[bi];
                    if (p.controller_index == controller || p.card.IsLand()
                        || !SpellCanTargetPermanent(s, controller, p)) { continue; }
                    legal.push_back({ 1, bi, 0 });
                    legal_labels.push_back(ProtocolPTLabel(p, s) + " (opponent)");
                }
                if (def.params.bounce_target_spell)
                {
                    for (int si = 0; si < static_cast<int>(s.stack.size()); ++si)
                    {
                        const StackEntry& spell = s.stack[si];
                        if (spell.type != StackEntry::EntryType::Spell) { continue; }
                        legal.push_back({ 2, si, 0 });
                        legal_labels.push_back(spell.source.m_name.str() + " (spell on stack)");
                    }
                }
            }
            else if (mill_removal)
            {
                for (int bi = 0; bi < static_cast<int>(s.battlefield.size()); ++bi)
                {
                    const Permanent& p = s.battlefield[bi];
                    if (!MillRemovalTargetLegal(s, controller, def, p)) { continue; }
                    legal.push_back({ 1, bi, 0 });
                    legal_labels.push_back(ProtocolPTLabel(p, s)
                        + (p.controller_index == controller ? " (yours)" : " (opponent)"));
                }
            }
            else if (exile_removal && def.params.allow_self_target)
                                     { CollectCreatureTargets(s, controller, legal, legal_labels); }
            else if (exile_removal)  { CollectOpponentCreatureTargets(s, controller, legal, legal_labels); }
            else if (PerLandTypeNeedsCreatureTarget(def.params))
            {
                // Last Stand's "target creature" (either side; never a player): the SAME legality the engine
                // re-checks at resolution (PerLandTypeTargetLegalAt), so no offered option is refused.
                for (int bi = 0; bi < static_cast<int>(s.battlefield.size()); ++bi)
                {
                    const Permanent& p = s.battlefield[static_cast<std::size_t>(bi)];
                    if (!p.card.IsCreature() || !PerLandTypeTargetLegalAt(s, controller, p)) { continue; }
                    legal.push_back({ 1, bi, 0 });
                    legal_labels.push_back(ProtocolPTLabel(p, s)
                        + (p.controller_index == controller ? " (yours)" : " (opponent)"));
                }
            }
            else if (creature_burn)
            {
                CollectCreatureTargets(s, controller, legal, legal_labels);
                // Emrakul's protection from colored spells (CR 702.16b): drop what this colored spell can't target.
                for (std::size_t k = legal.size(); k-- > 0;)
                {
                    if (legal[k].kind == 1 && SpellTargetBlockedByProtection(s.battlefield[static_cast<std::size_t>(legal[k].index)], def))
                    { legal.erase(legal.begin() + static_cast<std::ptrdiff_t>(k)); legal_labels.erase(legal_labels.begin() + static_cast<std::ptrdiff_t>(k)); }
                }
            }
            else                     { CollectDamageTargets(s, controller, players_only, legal, legal_labels, &def); }

            // Divided damage (Fiery Justice / Magma Opus): the player allocates `per_target_damage`
            // (the TOTAL here) among ANY number of the legal targets, each >= 1. The answer is ONE
            // integer per legal target (in `legal` order), 0 = untargeted -- so there is no
            // target-count cap. The board GUI edits these numbers directly. Default = all to opp face.
            if (def.params.damage_divided)
            {
                if (legal.empty()) { return heuristic; }
                const int total = per_target_damage;
                const int need  = static_cast<int>(legal.size());
                std::vector<int> defaults(need, 0);
                defaults[0] = total;   // legal[0] is the opponent face (CollectDamageTargets order)
                std::vector<ChosenTarget> heur_alloc = { legal[0] }; heur_alloc[0].amount = total;
                int di = static_cast<int>(cursor);
            claude_retry_7:  // --interactive: new picks arrived on stdin; re-test the consume branch
                if (cursor + need <= static_cast<int>(choices.size()))
                {
                    std::vector<int> amts(need);
                    int sum = 0;
                    for (int i = 0; i < need; ++i) { int a = choices[cursor++]; if (a < 0) { a = 0; } amts[i] = a; sum += a; }
                    ++decisions_made;
                    std::vector<ChosenTarget> built;
                    for (int i = 0; i < need; ++i)
                    { if (amts[i] > 0) { ChosenTarget c = legal[i]; c.amount = amts[i]; built.push_back(c); } }
                    const bool ok = (sum == total) && !built.empty();   // else fall back to all-to-face
                    if (!log_dir.empty())
                    {
                        std::ostringstream ss;
                        // A reply that does not sum is replaced by the engine's allocation (`defaults`): the trace records
                        // what was APPLIED, with the bad reply kept under "rejected" (sweep 930005, 2026-11-20).
                        const bool applied_reply = (ok);
                        const std::vector<int>& applied = applied_reply ? amts : defaults;
                        ss << "{ \"chosen\": [";
                        for (int i = 0; i < need; ++i) { if (i) ss << ", "; ss << applied[i]; }
                        ss << "]";
                        if (!applied_reply)
                        {
                            ss << ", \"rejected\": [";
                            for (int i = 0; i < need; ++i) { if (i) ss << ", "; ss << amts[i]; }
                            ss << "]";
                        }
                        ss << ", \"decision\": ";
                        WriteDivideDecisionJson(ss, s, def.card.m_name.str(), legal, legal_labels, total, defaults, di);
                        ss << "}";
                        trace.push_back(ss.str());
                    }
                    if (!ok) { WarnDivideFallback(def.card.m_name.str(), sum, total); }
                    return ok ? built : heur_alloc;
                }
                std::cout << "<<<CLAUDE_DECISION>>>\n";
                WriteDivideDecisionJson(std::cout, s, def.card.m_name.str(), legal, legal_labels, total, defaults, di);
                std::cout << "<<<END_DECISION>>>\n";
                std::cout.flush();
                if (AwaitMoreChoices()) { goto claude_retry_7; }
                std::exit(70);
            }

            // Crackle: floor the count at the committed plan's discount (heuristic.size()); every other
            // burn offers 1..max. max_targets is min(X, #legal) for Crackle, 1 for a single-target burn.
            // Tricks: strive's floor == ceiling == the paid count (heuristic.size() = 1 + extras);
            // an up-to-one single-target trick floors at ZERO (the untargeted cast is a real option).
            const int min_targets =
                  cipher_ask != nullptr ? cipher_ask->min_targets
                : crackle ? std::max(1, static_cast<int>(heuristic.size()))
                : copy_entrant ? 0   // "you MAY have it enter as a copy": decline is a real option
                : bounce_trigger ? 0 // Hullbreaker's "choose up to one" / Brinelin's "you may"
                : pull_viewer  ? 0   // Shaman en-Kor's pull: activating none is a real option
                : def.params.damage_reveal_nonland_ordered ? 0
                : (trick && def.params.trick_up_to_one && max_targets == 1) ? 0
                : trick   ? std::min(max_targets, std::max(1, static_cast<int>(heuristic.size())))
                : 1;
            std::vector<TargetOption> opts;
            if (def.params.bounce_target_spell)
            {
                // Sink has exactly one target. Keep every legal spell/permanent visible even
                // when the general subset enumerator's 256-option cap would truncate a board.
                for (std::size_t i = 0; i < legal.size(); ++i)
                { opts.push_back(TargetOption{{legal[i]}, legal_labels[i]}); }
            }
            else { opts = EnumerateTargetSets(legal, legal_labels, max_targets, min_targets); }
            // Shaman en-Kor's pull (step 9f): the decline stands for the rest of the damage chain; one extra option
            // declines only now and asks again at the chain's next event (dmgrx::kPullAskAgainKind).
            int pull_ask_again = -1;
            if (pull_viewer && !opts.empty())
            {
                for (TargetOption& o : opts)
                { if (o.targets.empty()) { o.label = "(no target) -- no pull, and not again in this damage chain"; } }
                pull_ask_again = static_cast<int>(opts.size());
                opts.push_back(TargetOption{ { ChosenTarget{ dmgrx::kPullAskAgainKind, -1, 0 } },
                                             "No pull now -- ask again at this chain's next damage event" });
            }
            // No legal target at all: nothing to ask (min 0 would otherwise offer a lone,
            // pointless "(no target)" confirm for an empty-board up-to-one trick).
            if (opts.empty() || legal.empty()) { return heuristic; }
            const bool mills_target_player = def.params.landfall_mill_target_player
                || def.params.spell_mill_target_player;
            const int per_target = def.params.spell_mill_target_player
                ? def.params.spell_mill_opponent : per_target_damage;
            // Default index = the option whose target set matches the heuristic pick.
            auto same = [](const std::vector<ChosenTarget>& a, const std::vector<ChosenTarget>& b) {
                if (a.size() != b.size()) { return false; }
                for (size_t i = 0; i < a.size(); ++i) { if (a[i].kind != b[i].kind || a[i].index != b[i].index) { return false; } }
                return true; };
            int def_idx = 0;
            for (size_t i = 0; i < opts.size(); ++i) { if (same(opts[i].targets, heuristic)) { def_idx = static_cast<int>(i); break; } }
            int di = static_cast<int>(cursor);
        claude_retry_8:  // --interactive: new picks arrived on stdin; re-test the consume branch
            if (cursor < choices.size())
            {
                int chosen = choices[cursor++];
                ++decisions_made;
                if (chosen < 0 || chosen >= static_cast<int>(opts.size())) { chosen = def_idx; }
                if (!log_dir.empty())
                {
                    std::ostringstream ss;
                    ss << "{ \"chosen\": " << chosen << ", \"decision\": ";
                    WriteTargetDecisionJson(ss, s, def.card.m_name.str(), legal, legal_labels, opts, per_target, max_targets, def_idx, di, pump_desc, remove_desc, min_targets, false, ability_desc, copy_desc, lifegain_desc, mills_target_player, choose_player_desc, pull_ask_again, enchant_player_desc);
                    ss << "}";
                    trace.push_back(ss.str());
                }
                return opts[chosen].targets;
            }
            std::cout << "<<<CLAUDE_DECISION>>>\n";
            WriteTargetDecisionJson(std::cout, s, def.card.m_name.str(), legal, legal_labels, opts, per_target, max_targets, def_idx, di, pump_desc, remove_desc, min_targets, false, ability_desc, copy_desc, lifegain_desc, mills_target_player, choose_player_desc, pull_ask_again, enchant_player_desc);
            std::cout << "<<<END_DECISION>>>\n";
            std::cout.flush();
            if (AwaitMoreChoices()) { goto claude_retry_8; }
            std::exit(70);
        };
    g_play_target_chooser = &target_chooser;
}

// Per-card choosers, all the same shape: enumerate the options, take the recorded pick if the
// --choices stream still has one, else emit the decision and exit(70).
void ClaudePlayHarness::InstallCardChoosers(AIEngine& ai)
{
    (void)ai;
    // Karoo bounce-land return: the player picks which land goes back to hand. Shares the --choices
    // stream; replies one option index into the legal lands. Default = the engine's heuristic pick.
    bounce_chooser =
        [this](const GameState& s, int controller, const std::string& source,
            const std::vector<int>& legal, int heuristic_pick) -> int
        {
            (void)controller;
            int di = static_cast<int>(cursor);
        claude_retry_9:  // --interactive: new picks arrived on stdin; re-test the consume branch
            if (cursor < choices.size())
            {
                int chosen = choices[cursor++];
                ++decisions_made;
                if (chosen < 0 || chosen >= static_cast<int>(legal.size())) { chosen = heuristic_pick; }
                if (!log_dir.empty())
                {
                    std::ostringstream ss;
                    ss << "{ \"chosen\": " << chosen << ", \"decision\": ";
                    WriteBounceDecisionJson(ss, s, source, legal, heuristic_pick, di);
                    ss << "}";
                    trace.push_back(ss.str());
                }
                return chosen;
            }
            std::cout << "<<<CLAUDE_DECISION>>>\n";
            WriteBounceDecisionJson(std::cout, s, source, legal, heuristic_pick, di);
            std::cout << "<<<END_DECISION>>>\n";
            std::cout.flush();
            if (AwaitMoreChoices()) { goto claude_retry_9; }
            std::exit(70);
        };
    g_play_bounce_chooser = &bounce_chooser;

    // Sacrifice-a-land (Shard Volley's additional cost): identical board-land picker as bounce, but the
    // land is sacrificed (to graveyard). Shares the --choices stream; reply an option index into the
    // legal lands. Default = the engine's pick (a tapped land if any). Nulled for search by RevealLogPause.
    sacrifice_chooser =
        [this](const GameState& s, int controller, const std::string& source,
            const std::vector<int>& legal, int heuristic_pick) -> int
        {
            (void)controller;
            int di = static_cast<int>(cursor);
        claude_retry_10:  // --interactive: new picks arrived on stdin; re-test the consume branch
            if (cursor < choices.size())
            {
                int chosen = choices[cursor++];
                ++decisions_made;
                if (chosen < 0 || chosen >= static_cast<int>(legal.size())) { chosen = heuristic_pick; }
                if (!log_dir.empty())
                {
                    std::ostringstream ss;
                    ss << "{ \"chosen\": " << chosen << ", \"decision\": ";
                    WriteBounceDecisionJson(ss, s, source, legal, heuristic_pick, di, /*sacrifice=*/true);
                    ss << "}";
                    trace.push_back(ss.str());
                }
                return chosen;
            }
            std::cout << "<<<CLAUDE_DECISION>>>\n";
            WriteBounceDecisionJson(std::cout, s, source, legal, heuristic_pick, di, /*sacrifice=*/true);
            std::cout << "<<<END_DECISION>>>\n";
            std::cout.flush();
            if (AwaitMoreChoices()) { goto claude_retry_10; }
            std::exit(70);
        };
    g_play_sacrifice_chooser = &sacrifice_chooser;

    // Surtland Flinger's attack-trigger fling. A SEPARATE chooser from sacrifice_chooser above,
    // clamping with `chosen < -1` (the flicker chooser's precedent) so a reply of -1 survives as
    // the "you MAY sacrifice another creature" DECLINE. sacrifice_chooser must keep its `< 0`
    // clamp because its consumers -- Shard Volley's land-sac additional cost, Natural Order,
    // Mycoloth devour -- are MANDATORY. Reusing it here made the engine's decline branch dead
    // code on the human path while the SEARCH could still decline (Plan::fling_victim_choice
    // = -2): a search/human capability asymmetry found by the Stage-5d sweep, 2026-09-22.
    fling_chooser =
        [this](const GameState& s, int controller, const std::string& source,
            const std::vector<int>& legal, int heuristic_pick) -> int
        {
            (void)controller;
            int di = static_cast<int>(cursor);
        claude_retry_fling:
            if (cursor < choices.size())
            {
                int chosen = choices[cursor++];
                ++decisions_made;
                if (chosen < -1 || chosen >= static_cast<int>(legal.size()))
                { chosen = heuristic_pick; }
                if (!log_dir.empty())
                {
                    std::ostringstream ss;
                    ss << "{ \"chosen\": " << chosen << ", \"decision\": ";
                    WriteBounceDecisionJson(ss, s, source, legal, heuristic_pick, di,
                                            /*sacrifice=*/true, /*allow_decline=*/true);
                    ss << "}";
                    trace.push_back(ss.str());
                }
                return chosen;
            }
            std::cout << "<<<CLAUDE_DECISION>>>\n";
            WriteBounceDecisionJson(std::cout, s, source, legal, heuristic_pick, di,
                                    /*sacrifice=*/true, /*allow_decline=*/true);
            std::cout << "<<<END_DECISION>>>\n";
            std::cout.flush();
            if (AwaitMoreChoices()) { goto claude_retry_fling; }
            std::exit(70);
        };
    g_play_fling_chooser = &fling_chooser;

    // ETB dig (Acclaimed Contender): the player picks which examined card enters hand (or declines).
    // Shares the --choices stream; the reply is an examined index, or -1 to take nothing. Default =
    // the engine's heuristic pick (the first legal match).
    dig_chooser =
        [this](const GameState& s, int controller, const std::string& source,
            const std::vector<Card>& examined, const std::vector<int>& legal, int heuristic_pick) -> int
        {
            // --search-defaults: a Brainstorm put-back frame's default is the search's (SearchPutBackDefault),
            // computed only where it is read (the emitted frame, a -1 reply, the saved trace). Every other dig frame,
            // and every frame without the flag, keeps the engine's pick untouched.
            // Under --search-defaults-defer (sd_defer) only a -1 reply (`need`) computes it; the emitted frame and the
            // trace of an explicit pick show the static pick with `search_deferred` (see the top chooser's sd_state).
            const bool putback_frame = search_defaults && source.find("(put back: ") != std::string::npos;
            SearchDefaultInfo sdi;
            int  sd_state = 0;
            int  sd_pick = heuristic_pick;
            auto search_def = [&](bool need)
            {
                const bool compute = need || !sd_defer;
                if (putback_frame && (sd_state == 0 || (compute && sd_state == 1)))
                {
                    sd_state = compute ? 2 : 1;
                    sd_pick = SearchPutBackDefault(s, controller, source, examined, heuristic_pick, compute, sdi);
                }
                return sd_pick;
            };
            int di = static_cast<int>(cursor);
        claude_retry_11:  // --interactive: new picks arrived on stdin; re-test the consume branch
            if (cursor < choices.size())
            {
                int chosen = choices[cursor++];
                ++decisions_made;
                bool ok = (chosen == -1);
                for (int li : legal) { if (li == chosen) { ok = true; break; } }
                if (!ok) { chosen = heuristic_pick; }
                // "Take the AI's pick" (-1) takes the default the frame SHOWED. Without the flag -1 passes through and
                // the resolver applies its own default, exactly as before.
                if (chosen == -1 && putback_frame) { chosen = search_def(true); }
                if (!log_dir.empty())
                {
                    std::ostringstream ss;
                    ss << "{ \"chosen\": " << chosen << ", \"decision\": ";
                    WriteDigDecisionJson(ss, s, source, examined, legal, search_def(false), di, &sdi);
                    ss << "}";
                    trace.push_back(ss.str());
                }
                return chosen;
            }
            std::cout << "<<<CLAUDE_DECISION>>>\n";
            WriteDigDecisionJson(std::cout, s, source, examined, legal, search_def(false), di, &sdi);
            std::cout << "<<<END_DECISION>>>\n";
            std::cout.flush();
            if (AwaitMoreChoices()) { goto claude_retry_11; }
            std::exit(70);
        };
    g_play_dig_chooser = &dig_chooser;

    // "As this enters, choose a color" (Coldsteel Heart). Shares the --choices stream; the reply is
    // a Color ORDINAL, and anything off the card's menu keeps the engine's heuristic pick (the
    // provider's "fewest sources of a colour you demand"). This is a genuinely consequential human
    // choice -- the colour is locked for the permanent's lifetime -- which is exactly why the human
    // is asked rather than handed the heuristic silently. USER 2026-09-08: "Coldsteel heart is also
    // not asking for a colour. That is kind of an issue."
    etb_color_chooser =
        [this](const GameState& s, int controller, const std::string& source,
               const std::vector<int>& menu, int heuristic_pick) -> int
        {
            (void)controller;
            int di = static_cast<int>(cursor);
        claude_retry_etbcolor:  // --interactive: new picks arrived on stdin; re-test the consume branch
            if (cursor < choices.size())
            {
                int chosen = choices[cursor++];
                ++decisions_made;
                if (!log_dir.empty())
                {
                    std::ostringstream ss;
                    ss << "{ \"chosen\": " << chosen << ", \"decision\": ";
                    WriteEtbColorDecisionJson(ss, s, source, menu, heuristic_pick, di);
                    ss << "}";
                    trace.push_back(ss.str());
                }
                return chosen;
            }
            std::cout << "<<<CLAUDE_DECISION>>>\n";
            WriteEtbColorDecisionJson(std::cout, s, source, menu, heuristic_pick, di);
            std::cout << "<<<END_DECISION>>>\n";
            std::cout.flush();
            if (AwaitMoreChoices()) { goto claude_retry_etbcolor; }
            std::exit(70);
        };
    g_play_etb_color_chooser = &etb_color_chooser;

    etb_type_chooser =
        [this](const GameState& s, int controller, const std::string& source,
               const std::vector<std::string>& menu, int heuristic_index) -> int
        {
            (void)controller;
            const int di = static_cast<int>(cursor);
        claude_retry_etbtype:  // --interactive: new picks arrived on stdin; re-test the consume branch
            if (cursor < choices.size())
            {
                int chosen = choices[cursor++];
                ++decisions_made;
                if (chosen < 0 || chosen >= static_cast<int>(menu.size()))
                { chosen = heuristic_index; }
                if (!log_dir.empty())
                {
                    std::ostringstream ss;
                    ss << "{ \"chosen\": " << chosen << ", \"decision\": ";
                    WriteEtbTypeDecisionJson(ss, s, source, menu, heuristic_index, di);
                    ss << "}";
                    trace.push_back(ss.str());
                }
                return chosen;
            }
            std::cout << "<<<CLAUDE_DECISION>>>\n";
            WriteEtbTypeDecisionJson(std::cout, s, source, menu, heuristic_index, di);
            std::cout << "<<<END_DECISION>>>\n";
            std::cout.flush();
            if (AwaitMoreChoices()) { goto claude_retry_etbtype; }
            std::exit(70);
        };
    g_play_etb_type_chooser = &etb_type_chooser;

    // "As this enters, choose two abilities" (Rick, Steadfast Leader). Shares the --choices stream;
    // the reply is an OPTION INDEX into the enumerated pairs, anything out of range keeps the
    // provider's pick (live-reader keywords first).
    etb_keywords_chooser =
        [this](const GameState& s, int controller, const std::string& source,
               const std::vector<int>& option_masks, int heuristic_index) -> int
        {
            (void)controller;
            int di = static_cast<int>(cursor);
        claude_retry_etbkw:  // --interactive: new picks arrived on stdin; re-test the consume branch
            if (cursor < choices.size())
            {
                int chosen = choices[cursor++];
                ++decisions_made;
                if (!log_dir.empty())
                {
                    std::ostringstream ss;
                    ss << "{ \"chosen\": " << chosen << ", \"decision\": ";
                    WriteEtbKeywordsDecisionJson(ss, s, source, option_masks, heuristic_index, di);
                    ss << "}";
                    trace.push_back(ss.str());
                }
                return chosen;
            }
            std::cout << "<<<CLAUDE_DECISION>>>\n";
            WriteEtbKeywordsDecisionJson(std::cout, s, source, option_masks, heuristic_index, di);
            std::cout << "<<<END_DECISION>>>\n";
            std::cout.flush();
            if (AwaitMoreChoices()) { goto claude_retry_etbkw; }
            std::exit(70);
        };
    g_play_etb_keywords_chooser = &etb_keywords_chooser;

    // "As this enters, choose a creature type" (Herald's Horn / Urza's Incubator / Metallic Mimic / Adaptive
    // Automaton). Shares the --choices stream; the reply is a MENU INDEX, anything out of range keeps the
    // provider's pick. Locked for the permanent's lifetime, so the human is asked (Boars I1).
    creature_type_chooser =
        [this](const GameState& s, int controller, const std::string& source,
               const std::vector<std::string>& menu, int heuristic_index) -> int
        {
            (void)controller;
            int di = static_cast<int>(cursor);
        claude_retry_ctype:  // --interactive: new picks arrived on stdin; re-test the consume branch
            if (cursor < choices.size())
            {
                int chosen = choices[cursor++];
                ++decisions_made;
                if (!log_dir.empty())
                {
                    std::ostringstream ss;
                    ss << "{ \"chosen\": " << chosen << ", \"decision\": ";
                    WriteCreatureTypeDecisionJson(ss, s, source, menu, heuristic_index, di);
                    ss << "}";
                    trace.push_back(ss.str());
                }
                return chosen;
            }
            std::cout << "<<<CLAUDE_DECISION>>>\n";
            WriteCreatureTypeDecisionJson(std::cout, s, source, menu, heuristic_index, di);
            std::cout << "<<<END_DECISION>>>\n";
            std::cout.flush();
            if (AwaitMoreChoices()) { goto claude_retry_ctype; }
            std::exit(70);
        };
    g_play_creature_type_chooser = &creature_type_chooser;

    // "As this creature enters, choose a card type" (Serra's Emissary, Wild Pair B4). Shares the --choices stream; the
    // reply is an index into all nine card types (alphabetical), anything out of range keeps the engine's pick. Locked for
    // the permanent's lifetime, so the human is asked on every entry route (cast and Wild Pair put alike).
    card_type_chooser =
        [this](const GameState& s, int controller, const std::string& source,
               const std::vector<std::string>& menu, int heuristic_index) -> int
        {
            (void)controller;
            int di = static_cast<int>(cursor);
        claude_retry_cardtype:  // --interactive: new picks arrived on stdin; re-test the consume branch
            if (cursor < choices.size())
            {
                int chosen = choices[cursor++];
                ++decisions_made;
                if (!log_dir.empty())
                {
                    std::ostringstream ss;
                    ss << "{ \"chosen\": " << chosen << ", \"decision\": ";
                    WriteCardTypeDecisionJson(ss, s, source, menu, heuristic_index, di);
                    ss << "}";
                    trace.push_back(ss.str());
                }
                return chosen;
            }
            std::cout << "<<<CLAUDE_DECISION>>>\n";
            WriteCardTypeDecisionJson(std::cout, s, source, menu, heuristic_index, di);
            std::cout << "<<<END_DECISION>>>\n";
            std::cout.flush();
            if (AwaitMoreChoices()) { goto claude_retry_cardtype; }
            std::exit(70);
        };
    g_play_card_type_chooser = &card_type_chooser;


    // Light-Paws tutor-attach (Light-Paws, Emperor's Voice): the player picks which library Aura it
    // fetches + attaches to itself (or -1 to decline). Shares the --choices stream; the reply is a pool
    // index, or -1. Default = the engine's heuristic pick (the highest static-power eligible Aura).
    lightpaws_chooser =
        [this](const GameState& s, int controller, const std::string& source,
            const std::vector<Card>& pool, const std::vector<int>& legal, int heuristic_pick) -> int
        {
            (void)controller;
            int di = static_cast<int>(cursor);
        claude_retry_12:  // --interactive: new picks arrived on stdin; re-test the consume branch
            if (cursor < choices.size())
            {
                int chosen = choices[cursor++];
                ++decisions_made;
                bool ok = (chosen == -1);
                for (int li : legal) { if (li == chosen) { ok = true; break; } }
                if (!ok) { chosen = heuristic_pick; }
                if (!log_dir.empty())
                {
                    std::ostringstream ss;
                    ss << "{ \"chosen\": " << chosen << ", \"decision\": ";
                    WriteLightPawsDecisionJson(ss, s, source, pool, legal, heuristic_pick, di);
                    ss << "}";
                    trace.push_back(ss.str());
                }
                return chosen;
            }
            std::cout << "<<<CLAUDE_DECISION>>>\n";
            WriteLightPawsDecisionJson(std::cout, s, source, pool, legal, heuristic_pick, di);
            std::cout << "<<<END_DECISION>>>\n";
            std::cout.flush();
            if (AwaitMoreChoices()) { goto claude_retry_12; }
            std::exit(70);
        };
    g_play_lightpaws_chooser = &lightpaws_chooser;

    // Goblin Lackey combat-cheat: on combat damage, the player picks WHICH Goblin permanent to put from
    // hand (or -1 to decline). Shares the --choices stream; the reply is a candidate index, or -1.
    // Default = the engine's heuristic pick (highest-MV matching hand card). Human-play only (nulled for
    // search/rollout), so batch ground truth is unaffected.
    lackey_chooser =
        [this](const GameState& s, int controller, const std::string& source,
            const std::vector<Card>& candidates, int heuristic_index) -> int
        {
            (void)controller;
            int di = static_cast<int>(cursor);
        claude_retry_13:  // --interactive: new picks arrived on stdin; re-test the consume branch
            if (cursor < choices.size())
            {
                int chosen = choices[cursor++];
                ++decisions_made;
                bool ok = (chosen == -1)
                       || (chosen >= 0 && chosen < static_cast<int>(candidates.size()));
                if (!ok) { chosen = heuristic_index; }
                if (!log_dir.empty())
                {
                    std::ostringstream ss;
                    ss << "{ \"chosen\": " << chosen << ", \"decision\": ";
                    WriteLackeyDecisionJson(ss, s, source, candidates, heuristic_index, di);
                    ss << "}";
                    trace.push_back(ss.str());
                }
                return chosen;
            }
            std::cout << "<<<CLAUDE_DECISION>>>\n";
            WriteLackeyDecisionJson(std::cout, s, source, candidates, heuristic_index, di);
            std::cout << "<<<END_DECISION>>>\n";
            std::cout.flush();
            if (AwaitMoreChoices()) { goto claude_retry_13; }
            std::exit(70);
        };
    g_play_lackey_chooser = &lackey_chooser;

    // Maelstrom Archangel free cast (one-time triggered choice; see WriteFreeCastDecisionJson).
    // Default = the engine's highest-MV pick. Human-play only, so ground truth is unaffected.
    free_cast_chooser =
        [this](const GameState& s, int controller, const std::string& source,
            const std::vector<Card>& candidates, int heuristic_index,
            const std::vector<std::string>& walked) -> int
        {
            (void)controller;
            int di = static_cast<int>(cursor);
        claude_retry_14:  // --interactive: new picks arrived on stdin; re-test the consume branch
            if (cursor < choices.size())
            {
                int chosen = choices[cursor++];
                ++decisions_made;
                bool ok = (chosen == -1)
                       || (chosen >= 0 && chosen < static_cast<int>(candidates.size()));
                if (!ok) { chosen = -1; }        // unusable index -> decline (the no-op), never a cast
                if (!log_dir.empty())
                {
                    std::ostringstream ss;
                    ss << "{ \"chosen\": " << chosen << ", \"decision\": ";
                    WriteFreeCastDecisionJson(ss, s, source, candidates, heuristic_index, di, walked, reveal_log);
                    ss << "}";
                    trace.push_back(ss.str());
                }
                // This frame CARRIED the pending reveals (see EmitRevealsField): clear so the
                // next carrying decision reports only what happens after it -- lockstep with the
                // main-phase chooser's clear.
                reveal_log.clear();
                return chosen;
            }
            std::cout << "<<<CLAUDE_DECISION>>>\n";
            WriteFreeCastDecisionJson(std::cout, s, source, candidates, heuristic_index, di, walked, reveal_log);
            std::cout << "<<<END_DECISION>>>\n";
            std::cout.flush();
            if (AwaitMoreChoices()) { goto claude_retry_14; }
            std::exit(70);
        };
    g_play_free_cast_chooser = &free_cast_chooser;

    // Madness (Vampires A1; see WriteMadnessDecisionJson). Default = the provider's MadnessCastDefault.
    // Fires only from a REAL resolution (RevealLogPause nulls it in every search/rollout scope).
    madness_chooser =
        [this](const GameState& s, int controller, const std::string& source, const Card& card,
               const std::vector<MadnessChoice>& options, int heuristic_index) -> int
        {
            (void)controller;
            int di = static_cast<int>(cursor);
        claude_retry_31:  // --interactive: new picks arrived on stdin; re-test the consume branch
            if (cursor < choices.size())
            {
                int chosen = choices[cursor++];
                ++decisions_made;
                const bool ok = (chosen == -1)
                             || (chosen >= 0 && chosen < static_cast<int>(options.size()));
                if (!ok) { chosen = -1; }   // unusable index -> decline (always legal), never a phantom cast
                if (!log_dir.empty())
                {
                    std::ostringstream ss;
                    ss << "{ \"chosen\": " << chosen << ", \"decision\": ";
                    WriteMadnessDecisionJson(ss, s, source, card, options, heuristic_index, di, reveal_log);
                    ss << "}";
                    trace.push_back(ss.str());
                }
                reveal_log.clear();   // this frame CARRIED the pending reveals (EmitRevealsField)
                return chosen;
            }
            std::cout << "<<<CLAUDE_DECISION>>>\n";
            WriteMadnessDecisionJson(std::cout, s, source, card, options, heuristic_index, di, reveal_log);
            std::cout << "<<<END_DECISION>>>\n";
            std::cout.flush();
            if (AwaitMoreChoices()) { goto claude_retry_31; }
            std::exit(70);
        };
    g_play_madness_chooser = &madness_chooser;

    // Creative Technique demonstrate (yes/no; see WriteDemonstrateDecisionJson). Default = copy
    // (the provider's call). Human-play only, so ground truth is unaffected.
    demonstrate_chooser =
        [this](const GameState& s, int controller, const Card& spell,
               bool heuristic_default) -> bool
        {
            (void)controller;
            int di = static_cast<int>(cursor);
        claude_retry_15:  // --interactive: new picks arrived on stdin; re-test the consume branch
            if (cursor < choices.size())
            {
                int chosen = choices[cursor++];
                ++decisions_made;
                const bool copy = (chosen != 0 && chosen != -1);   // 1 = copy; 0/-1 = decline
                if (!log_dir.empty())
                {
                    std::ostringstream ss;
                    ss << "{ \"chosen\": " << (copy ? 1 : 0) << ", \"decision\": ";
                    WriteDemonstrateDecisionJson(ss, s, spell.m_name.str(), heuristic_default, di, reveal_log);
                    ss << "}";
                    trace.push_back(ss.str());
                }
                // Carried the pending reveals -- clear, lockstep with the other carriers.
                reveal_log.clear();
                return copy;
            }
            std::cout << "<<<CLAUDE_DECISION>>>\n";
            WriteDemonstrateDecisionJson(std::cout, s, spell.m_name.str(), heuristic_default, di, reveal_log);
            std::cout << "<<<END_DECISION>>>\n";
            std::cout.flush();
            if (AwaitMoreChoices()) { goto claude_retry_15; }
            std::exit(70);
        };
    g_play_demonstrate_chooser = &demonstrate_chooser;

    // Tectonic Giant's "choose one" attack trigger. Wired at the SHARED resolution site
    // (ApplyAttackModalTriggers in SpellEffects.h, called from both GameEngine::CombatPhase and
    // TurnSolver::SimulateCombat), not the autonomous path -- a chooser added only to the
    // autonomous side compiles, stays byte-identical, and never fires in the viewer.
    attack_mode_chooser =
        [this](const GameState& s, int controller, const std::string& source,
               int heuristic_default) -> int
        {
            (void)controller;
            int di = static_cast<int>(cursor);
        claude_retry_am:  // --interactive: new picks arrived on stdin
            if (cursor < choices.size())
            {
                int chosen = choices[cursor++];
                ++decisions_made;
                // Elder Gargaroth's three-mode trigger (attack_choose_one) takes 0..2; every other source 0..1.
                const CardDefinition* am_def = CardDatabase::Instance().Lookup(source);
                const int n_modes = (am_def != nullptr && (am_def->params.attack_choose_one || am_def->params.etb_choose_one)) ? 3 : 2;
                const int mode = (chosen >= 0 && chosen < n_modes) ? chosen : heuristic_default;
                if (!log_dir.empty())
                {
                    std::ostringstream ss;
                    ss << "{ \"chosen\": " << mode << ", \"decision\": ";
                    WriteAttackModeDecisionJson(ss, s, source, heuristic_default, di, reveal_log);
                    ss << "}";
                    trace.push_back(ss.str());
                }
                reveal_log.clear();
                return mode;
            }
            std::cout << "<<<CLAUDE_DECISION>>>\n";
            WriteAttackModeDecisionJson(std::cout, s, source, heuristic_default, di, reveal_log);
            std::cout << "<<<END_DECISION>>>\n";
            std::cout.flush();
            if (AwaitMoreChoices()) { goto claude_retry_am; }
            std::exit(70);
        };
    g_play_attack_mode_chooser = &attack_mode_chooser;

    // Nykthos Paragon's once-each-turn "you may put that many +1/+1 counters on each creature you
    // control". Wired at the SHARED resolution site (FireLifegainWatchers in SpellEffects.h, reached
    // from the one GainLife hook every controller-side lifegain routes through), not the autonomous
    // path -- a chooser added only to the autonomous side compiles, stays byte-identical, and never
    // fires in the viewer. Fires ONCE per life-gain event (which copies are spent is unobservable,
    // only the count is a decision), and only while at least one unused copy is out.
    lifegain_counters_chooser =
        [this](const GameState& s, int controller, const std::string& source, int amount,
               int copies_unused, int heuristic_count) -> int
        {
            (void)controller;
            int di = static_cast<int>(cursor);
        claude_retry_lgc:  // --interactive: new picks arrived on stdin
            if (cursor < choices.size())
            {
                int chosen = choices[cursor++];
                ++decisions_made;
                const int count = (chosen >= 0 && chosen <= copies_unused) ? chosen
                                                                           : heuristic_count;
                if (!log_dir.empty())
                {
                    std::ostringstream ss;
                    ss << "{ \"chosen\": " << count << ", \"decision\": ";
                    WriteLifegainCountersDecisionJson(ss, s, source, amount, copies_unused,
                                                      heuristic_count, di, reveal_log);
                    ss << "}";
                    trace.push_back(ss.str());
                }
                reveal_log.clear();
                return count;
            }
            std::cout << "<<<CLAUDE_DECISION>>>\n";
            WriteLifegainCountersDecisionJson(std::cout, s, source, amount, copies_unused,
                                              heuristic_count, di, reveal_log);
            std::cout << "<<<END_DECISION>>>\n";
            std::cout.flush();
            if (AwaitMoreChoices()) { goto claude_retry_lgc; }
            std::exit(70);
        };
    g_play_lifegain_counters_chooser = &lifegain_counters_chooser;

    upkeep_response_chooser = [this](const GameState& state,
                                      const std::vector<UpkeepResponseChoice>& options) -> int
    {
        const int di = static_cast<int>(cursor);
        for (;;)
        {
            if (cursor < choices.size())
            {
                const int selected = choices[cursor++];
                if (selected < 0 || static_cast<std::size_t>(selected) >= options.size())
                { throw std::runtime_error("invalid upkeep priority choice"); }
                ++decisions_made;
                if (!log_dir.empty())
                {
                    std::ostringstream trace_entry;
                    trace_entry << "{\"chosen\":" << selected << ",\"decision\":";
                    WriteUpkeepPriorityDecisionJson(trace_entry,state,options,di);
                    trace_entry << "}"; trace.push_back(trace_entry.str());
                }
                return selected;
            }
            std::cout << "<<<CLAUDE_DECISION>>>\n";
            WriteUpkeepPriorityDecisionJson(std::cout,state,options,di);
            std::cout << "<<<END_DECISION>>>\n"; std::cout.flush();
            if (!AwaitMoreChoices()) { std::exit(70); }
        }
    };
    g_play_upkeep_response_chooser = &upkeep_response_chooser;

    attack_defender_chooser = [this](const GameState& state,int number,const std::vector<int>& heads)
    {
        const int di = static_cast<int>(cursor);
        for (;;)
        {
            if (cursor < choices.size())
            {
                const int selected = choices[cursor++];
                if (selected < 0 || static_cast<std::size_t>(selected) >= heads.size())
                { throw std::runtime_error("invalid attack defender choice"); }
                ++decisions_made;
                if (!log_dir.empty())
                {
                    std::ostringstream entry;
                    entry << "{\"chosen\":" << selected << ",\"decision\":";
                    WriteAttackDefenderDecisionJson(entry,state,number,heads,di);
                    entry << "}"; trace.push_back(entry.str());
                }
                return selected;
            }
            std::cout << "<<<CLAUDE_DECISION>>>\n";
            WriteAttackDefenderDecisionJson(std::cout,state,number,heads,di);
            std::cout << "<<<END_DECISION>>>\n"; std::cout.flush();
            if (!AwaitMoreChoices()) { std::exit(70); }
        }
    };
    g_play_attack_defender_chooser = &attack_defender_chooser;


    // Tutor pick: the human picks WHICH card to search up, or -1 to decline ("you MAY search").
    // Fires both for an ETB off a PUT (Lackey cheat / Vial deploy / Muxus reveal drops a Goblin
    // Matron) and, since 2026-09-10, for each CAST instance in a committed plan -- there the plan's
    // baked target is the default, so the pick is offered rather than assumed (see PerformTutor's
    // `human_repick`). Shares the --choices stream. Human-play only (nulled for search/rollout), so
    // ground truth is unaffected.
    tutor_chooser =
        [this](const GameState& s, int controller, const std::string& source,
            const std::vector<std::string>& candidates, int heuristic_index,
            const std::vector<int>& suggested) -> int
        {
            (void)controller;
            int di = static_cast<int>(cursor);
        claude_retry_16:  // --interactive: new picks arrived on stdin; re-test the consume branch
            if (cursor < choices.size())
            {
                int chosen = choices[cursor++];
                ++decisions_made;
                bool ok = (chosen == -1)
                       || (chosen >= 0 && chosen < static_cast<int>(candidates.size()));
                if (!ok) { chosen = heuristic_index; }
                if (!log_dir.empty())
                {
                    std::ostringstream ss;
                    ss << "{ \"chosen\": " << chosen << ", \"decision\": ";
                    WriteTutorDecisionJson(ss, s, source, candidates, heuristic_index, di, suggested);
                    ss << "}";
                    trace.push_back(ss.str());
                }
                return chosen;
            }
            std::cout << "<<<CLAUDE_DECISION>>>\n";
            WriteTutorDecisionJson(std::cout, s, source, candidates, heuristic_index, di, suggested);
            std::cout << "<<<END_DECISION>>>\n";
            std::cout.flush();
            if (AwaitMoreChoices()) { goto claude_retry_16; }
            std::exit(70);
        };
    g_play_tutor_chooser = &tutor_chooser;

    // Dragonstorm put override (the Dragon dialog): the player picks WHICH library Dragons enter (up to
    // max_puts); the engine keeps the rule's play order. Reply = one int per candidate (1 = put this
    // copy), read positionally like the divide / Soulfire decisions (any subset up to max_puts is
    // expressible). Default = the rule's selection (heuristic_subset). Human-play only (the chooser is
    // nulled for the search/rollout), so batch ground truth is unaffected.
    dragon_chooser =
        [this](const GameState& s, int controller, const std::string& source,
            const std::vector<Card>& candidates, int max_puts,
            const std::vector<int>& heuristic_subset) -> std::vector<int>
        {
            (void)controller;
            int di = static_cast<int>(cursor);
            const int need = static_cast<int>(candidates.size());
            // NO CANDIDATES = NO DECISION. A per-candidate pick over an empty list consumes no choice
            // and is never surfaced to the live viewer (it cannot exit 70), so recording it put a
            // phantom trace entry -- stamped with the NEXT real decision's index -- in front of that
            // decision, and the viewer's save audit refused the game (Martyr Lifegain s7 gi6,
            // 2026-11-11: a Squadron Hawk resolving after every Hawk was already fetched).
            if (need == 0) { return {}; }
        claude_retry_17:  // --interactive: new picks arrived on stdin; re-test the consume branch
            if (cursor + need <= static_cast<int>(choices.size()))
            {
                std::vector<int> flags(need);
                for (int i = 0; i < need; ++i) { flags[i] = choices[cursor++]; }
                ++decisions_made;
                std::vector<int> picked;
                for (int i = 0; i < need; ++i)
                { if (flags[i] > 0 && static_cast<int>(picked.size()) < max_puts) { picked.push_back(i); } }
                if (!log_dir.empty())
                {
                    std::ostringstream ss;
                    ss << "{ \"chosen\": [";
                    for (int i = 0; i < need; ++i) { if (i) ss << ", "; ss << flags[i]; }
                    ss << "], \"decision\": ";
                    WriteDragonDecisionJson(ss, s, source, candidates, max_puts, heuristic_subset, di);
                    ss << "}";
                    trace.push_back(ss.str());
                }
                return picked;
            }
            std::cout << "<<<CLAUDE_DECISION>>>\n";
            WriteDragonDecisionJson(std::cout, s, source, candidates, max_puts, heuristic_subset, di);
            std::cout << "<<<END_DECISION>>>\n";
            std::cout.flush();
            if (AwaitMoreChoices()) { goto claude_retry_17; }
            std::exit(70);
        };
    g_play_dragon_chooser = &dragon_chooser;

    // Defense of the Heart upkeep sac-tutor: the player picks WHICH library creature cards enter
    // (up to max_puts). Same reply shape as the Dragon put override: one 0/1 flag per candidate,
    // read positionally from the --choices stream. Default = the provider's SacTutorPutList pick.
    sac_tutor_chooser =
        [this](const GameState& s, int controller, const std::string& source,
            const std::vector<Card>& candidates, int max_puts,
            const std::vector<int>& heuristic_subset) -> std::vector<int>
        {
            (void)controller;
            int di = static_cast<int>(cursor);
            const int need = static_cast<int>(candidates.size());
            // NO CANDIDATES = NO DECISION. A per-candidate pick over an empty list consumes no choice
            // and is never surfaced to the live viewer (it cannot exit 70), so recording it put a
            // phantom trace entry -- stamped with the NEXT real decision's index -- in front of that
            // decision, and the viewer's save audit refused the game (Martyr Lifegain s7 gi6,
            // 2026-11-11: a Squadron Hawk resolving after every Hawk was already fetched).
            if (need == 0) { return {}; }
        claude_retry_18:  // --interactive: new picks arrived on stdin; re-test the consume branch
            if (cursor + need <= static_cast<int>(choices.size()))
            {
                std::vector<int> flags(need);
                for (int i = 0; i < need; ++i) { flags[i] = choices[cursor++]; }
                ++decisions_made;
                std::vector<int> picked;
                for (int i = 0; i < need; ++i)
                { if (flags[i] > 0 && static_cast<int>(picked.size()) < max_puts) { picked.push_back(i); } }
                if (!log_dir.empty())
                {
                    std::ostringstream ss;
                    ss << "{ \"chosen\": [";
                    for (int i = 0; i < need; ++i) { if (i) ss << ", "; ss << flags[i]; }
                    ss << "], \"decision\": ";
                    WriteSacTutorDecisionJson(ss, s, source, candidates, max_puts, heuristic_subset, di);
                    ss << "}";
                    trace.push_back(ss.str());
                }
                return picked;
            }
            std::cout << "<<<CLAUDE_DECISION>>>\n";
            WriteSacTutorDecisionJson(std::cout, s, source, candidates, max_puts, heuristic_subset, di);
            std::cout << "<<<END_DECISION>>>\n";
            std::cout.flush();
            if (AwaitMoreChoices()) { goto claude_retry_18; }
            std::exit(70);
        };
    g_play_sac_tutor_chooser = &sac_tutor_chooser;

    // Reveillark revive: the player picks WHICH qualifying graveyard creature cards return
    // (up to max_puts). Same reply shape as sac_tutor: one 0/1 flag per candidate, read
    // positionally from the --choices stream. Default = the provider's ReviveCandidates pick.
    revive_chooser =
        [this](const GameState& s, int controller, const std::string& source,
            const std::vector<Card>& candidates, int max_puts,
            const std::vector<int>& heuristic_subset) -> std::vector<int>
        {
            (void)controller;
            int di = static_cast<int>(cursor);
            const int need = static_cast<int>(candidates.size());
            // NO CANDIDATES = NO DECISION. A per-candidate pick over an empty list consumes no choice
            // and is never surfaced to the live viewer (it cannot exit 70), so recording it put a
            // phantom trace entry -- stamped with the NEXT real decision's index -- in front of that
            // decision, and the viewer's save audit refused the game (Martyr Lifegain s7 gi6,
            // 2026-11-11: a Squadron Hawk resolving after every Hawk was already fetched).
            if (need == 0) { return {}; }
        claude_retry_19:  // --interactive: new picks arrived on stdin; re-test the consume branch
            if (cursor + need <= static_cast<int>(choices.size()))
            {
                std::vector<int> flags(need);
                for (int i = 0; i < need; ++i) { flags[i] = choices[cursor++]; }
                ++decisions_made;
                std::vector<int> picked;
                for (int i = 0; i < need; ++i)
                { if (flags[i] > 0 && static_cast<int>(picked.size()) < max_puts) { picked.push_back(i); } }
                if (!log_dir.empty())
                {
                    std::ostringstream ss;
                    ss << "{ \"chosen\": [";
                    for (int i = 0; i < need; ++i) { if (i) ss << ", "; ss << flags[i]; }
                    ss << "], \"decision\": ";
                    WriteReviveDecisionJson(ss, s, source, candidates, max_puts, heuristic_subset, di);
                    ss << "}";
                    trace.push_back(ss.str());
                }
                return picked;
            }
            std::cout << "<<<CLAUDE_DECISION>>>\n";
            WriteReviveDecisionJson(std::cout, s, source, candidates, max_puts, heuristic_subset, di);
            std::cout << "<<<END_DECISION>>>\n";
            std::cout.flush();
            if (AwaitMoreChoices()) { goto claude_retry_19; }
            std::exit(70);
        };
    g_play_revive_chooser = &revive_chooser;

    // `gy_return_one` (Abiding Grace's end-step mode + target; Emeria's upkeep return). Wired at the
    // SHARED resolution site (PerformEndStepAbidingGrace in SpellEffects.h, called from both
    // GameEngine::EndStep and the rollout's SimulateEndAndStartNextTurn). Reply 0 = the alternative,
    // i >= 1 = candidates[i-1]; out of range keeps the default.
    gy_return_one_chooser =
        [this](const GameState& s, int controller, const std::string& source, const std::string& alt_text,
               const std::vector<Card>& candidates, int heuristic_default) -> int
        {
            (void)controller;
            int di = static_cast<int>(cursor);
        claude_retry_gyr:  // --interactive: new picks arrived on stdin
            if (cursor < choices.size())
            {
                int chosen = choices[cursor++];
                ++decisions_made;
                if (chosen < 0 || chosen > static_cast<int>(candidates.size())) { chosen = heuristic_default; }
                if (!log_dir.empty())
                {
                    std::ostringstream ss;
                    ss << "{ \"chosen\": " << chosen << ", \"decision\": ";
                    WriteGyReturnOneDecisionJson(ss, s, source, alt_text, candidates, heuristic_default, di);
                    ss << "}";
                    trace.push_back(ss.str());
                }
                reveal_log.clear();
                return chosen;
            }
            std::cout << "<<<CLAUDE_DECISION>>>\n";
            WriteGyReturnOneDecisionJson(std::cout, s, source, alt_text, candidates, heuristic_default, di);
            std::cout << "<<<END_DECISION>>>\n";
            std::cout.flush();
            if (AwaitMoreChoices()) { goto claude_retry_gyr; }
            std::exit(70);
        };
    g_play_gy_return_one_chooser = &gy_return_one_chooser;

    // Felidar flicker (PUT path): the player picks which own permanent is exiled-and-returned,
    // or -1 to decline. Shares the --choices stream; reply = option index or -1. Default = the
    // provider's FlickerTarget pick.
    flicker_chooser =
        [this](const GameState& s, int controller, const std::string& source,
            const std::vector<int>& legal, int heuristic_pick) -> int
        {
            (void)controller;
            int di = static_cast<int>(cursor);
        claude_retry_20:  // --interactive: new picks arrived on stdin; re-test the consume branch
            if (cursor < choices.size())
            {
                int chosen = choices[cursor++];
                ++decisions_made;
                if (chosen < -1 || chosen >= static_cast<int>(legal.size())) { chosen = heuristic_pick; }
                if (!log_dir.empty())
                {
                    std::ostringstream ss;
                    ss << "{ \"chosen\": " << chosen << ", \"decision\": ";
                    WriteFlickerDecisionJson(ss, s, source, legal, heuristic_pick, di);
                    ss << "}";
                    trace.push_back(ss.str());
                }
                return chosen;
            }
            std::cout << "<<<CLAUDE_DECISION>>>\n";
            WriteFlickerDecisionJson(std::cout, s, source, legal, heuristic_pick, di);
            std::cout << "<<<END_DECISION>>>\n";
            std::cout.flush();
            if (AwaitMoreChoices()) { goto claude_retry_20; }
            std::exit(70);
        };
    g_play_flicker_chooser = &flicker_chooser;

    // Morph's opponent-end-step flip: one face-down permanent per answer (re-asked after each flip), -1 = done.
    // Shares the --choices stream. Default = 0, the provider's front.
    face_up_chooser =
        [this](const GameState& s, const std::vector<int>& face_down_idx, const std::vector<std::string>& costs) -> int
        {
            int di = static_cast<int>(cursor);
            const int def = face_down_idx.empty() ? -1 : 0;
        claude_retry_faceup:
            if (cursor < choices.size())
            {
                int chosen = choices[cursor++];
                ++decisions_made;
                if (chosen < -1 || chosen >= static_cast<int>(face_down_idx.size())) { chosen = def; }
                if (!log_dir.empty())
                {
                    std::ostringstream ss;
                    ss << "{ \"chosen\": " << chosen << ", \"decision\": ";
                    WriteFaceUpDecisionJson(ss, s, face_down_idx, costs, di);
                    ss << "}";
                    trace.push_back(ss.str());
                }
                return chosen;
            }
            std::cout << "<<<CLAUDE_DECISION>>>\n";
            WriteFaceUpDecisionJson(std::cout, s, face_down_idx, costs, di);
            std::cout << "<<<END_DECISION>>>\n";
            std::cout.flush();
            if (AwaitMoreChoices()) { goto claude_retry_faceup; }
            std::exit(70);
        };
    g_play_face_up_chooser = &face_up_chooser;

    // Incandescent Soulstoke's put at the opponent's end step: one put per answer, -1 = done. Shares the
    // --choices stream. Default = 0, the provider's front.
    eot_put_chooser =
        [this](const GameState& s, int source_idx, const std::vector<std::string>& names) -> int
        {
            int di = static_cast<int>(cursor);
            const int def = names.empty() ? -1 : 0;
        claude_retry_eotput:
            if (cursor < choices.size())
            {
                int chosen = choices[cursor++];
                ++decisions_made;
                if (chosen < -1 || chosen >= static_cast<int>(names.size())) { chosen = def; }
                if (!log_dir.empty())
                {
                    std::ostringstream ss;
                    ss << "{ \"chosen\": " << chosen << ", \"decision\": ";
                    WriteEotPutDecisionJson(ss, s, source_idx, names, di);
                    ss << "}";
                    trace.push_back(ss.str());
                }
                return chosen;
            }
            std::cout << "<<<CLAUDE_DECISION>>>\n";
            WriteEotPutDecisionJson(std::cout, s, source_idx, names, di);
            std::cout << "<<<END_DECISION>>>\n";
            std::cout.flush();
            if (AwaitMoreChoices()) { goto claude_retry_eotput; }
            std::exit(70);
        };
    g_play_eot_put_chooser = &eot_put_chooser;

    // Kitesail Larcenist (treasurify): per side, the player picks which artifact/creature becomes a
    // Treasure, or -1 for none. `controller` here is the SIDE being chosen for (FireOwnEtbTriggers
    // passes it), so the prompt can say whose permanent it is. Shares the --choices stream; reply =
    // option index or -1. Default = the provider's TreasurifyTarget pick (none).
    treasurify_chooser =
        [this](const GameState& s, int controller, const std::string& source,
            const std::vector<int>& legal, int heuristic_pick) -> int
        {
            int di = static_cast<int>(cursor);
        claude_retry_30:  // --interactive: new picks arrived on stdin; re-test the consume branch
            if (cursor < choices.size())
            {
                int chosen = choices[cursor++];
                ++decisions_made;
                if (chosen < -1 || chosen >= static_cast<int>(legal.size())) { chosen = heuristic_pick; }
                if (!log_dir.empty())
                {
                    std::ostringstream ss;
                    ss << "{ \"chosen\": " << chosen << ", \"decision\": ";
                    WriteTreasurifyDecisionJson(ss, s, source, controller, legal, heuristic_pick, di);
                    ss << "}";
                    trace.push_back(ss.str());
                }
                return chosen;
            }
            std::cout << "<<<CLAUDE_DECISION>>>\n";
            WriteTreasurifyDecisionJson(std::cout, s, source, controller, legal, heuristic_pick, di);
            std::cout << "<<<END_DECISION>>>\n";
            std::cout.flush();
            if (AwaitMoreChoices()) { goto claude_retry_30; }
            std::exit(70);
        };
    g_play_treasurify_chooser = &treasurify_chooser;

    // Celes rummage: the player picks which hand cards to discard (any number; the +1 draw is
    // unconditional). Same reply shape as sac_tutor/revive: one 0/1 flag per candidate.
    rummage_chooser =
        [this](const GameState& s, int controller, const std::string& source,
            const std::vector<Card>& candidates, int max_puts,
            const std::vector<int>& heuristic_subset) -> std::vector<int>
        {
            (void)controller;
            int di = static_cast<int>(cursor);
            const int need = static_cast<int>(candidates.size());
            // NO CANDIDATES = NO DECISION. A per-candidate pick over an empty list consumes no choice
            // and is never surfaced to the live viewer (it cannot exit 70), so recording it put a
            // phantom trace entry -- stamped with the NEXT real decision's index -- in front of that
            // decision, and the viewer's save audit refused the game (Martyr Lifegain s7 gi6,
            // 2026-11-11: a Squadron Hawk resolving after every Hawk was already fetched).
            if (need == 0) { return {}; }
        claude_retry_21:  // --interactive: new picks arrived on stdin; re-test the consume branch
            if (cursor + need <= static_cast<int>(choices.size()))
            {
                std::vector<int> flags(need);
                for (int i = 0; i < need; ++i) { flags[i] = choices[cursor++]; }
                ++decisions_made;
                std::vector<int> picked;
                for (int i = 0; i < need; ++i)
                { if (flags[i] > 0 && static_cast<int>(picked.size()) < max_puts) { picked.push_back(i); } }
                if (!log_dir.empty())
                {
                    std::ostringstream ss;
                    ss << "{ \"chosen\": [";
                    for (int i = 0; i < need; ++i) { if (i) ss << ", "; ss << flags[i]; }
                    ss << "], \"decision\": ";
                    WriteRummageDecisionJson(ss, s, source, candidates, max_puts, heuristic_subset, di);
                    ss << "}";
                    trace.push_back(ss.str());
                }
                return picked;
            }
            std::cout << "<<<CLAUDE_DECISION>>>\n";
            WriteRummageDecisionJson(std::cout, s, source, candidates, max_puts, heuristic_subset, di);
            std::cout << "<<<END_DECISION>>>\n";
            std::cout.flush();
            if (AwaitMoreChoices()) { goto claude_retry_21; }
            std::exit(70);
        };
    g_play_rummage_chooser = &rummage_chooser;

    // Cleanup discard (#2): the player picks which hand card to discard to max hand size. Shares the
    // --choices stream; the reply is a hand index. Default = the engine's heuristic pick.
    discard_chooser =
        [this](const GameState& s, int controller, const std::vector<int>& hand_indices, int heuristic_pick) -> int
        {
            (void)controller;
            int di = static_cast<int>(cursor);
        claude_retry_22:  // --interactive: new picks arrived on stdin; re-test the consume branch
            if (cursor < choices.size())
            {
                int chosen = choices[cursor++];
                ++decisions_made;
                bool ok = false;
                for (int hi : hand_indices) { if (hi == chosen) { ok = true; break; } }
                if (!ok) { chosen = heuristic_pick; }
                if (!log_dir.empty())
                {
                    std::ostringstream ss;
                    ss << "{ \"chosen\": " << chosen << ", \"decision\": ";
                    WriteDiscardDecisionJson(ss, s, hand_indices, heuristic_pick, di, draw_log);
                    ss << "}";
                    trace.push_back(ss.str());
                }
                // The discard frame already displayed these draws. A later target or
                // main-phase frame must not report the same cards again.
                draw_log.clear();
                return chosen;
            }
            std::cout << "<<<CLAUDE_DECISION>>>\n";
            WriteDiscardDecisionJson(std::cout, s, hand_indices, heuristic_pick, di, draw_log);
            std::cout << "<<<END_DECISION>>>\n";
            std::cout.flush();
            if (AwaitMoreChoices()) { goto claude_retry_22; }
            std::exit(70);
        };
    g_play_discard_chooser = &discard_chooser;

    dredge_chooser.callback = [this](const GameState& s, int player_index,
                                     const std::vector<int>& numbers) -> int
    {
        const int di = static_cast<int>(cursor);
    claude_retry_dredge:
        if (cursor < choices.size())
        {
            int chosen = choices[cursor++];
            ++decisions_made;
            if (chosen < 0 || chosen > static_cast<int>(numbers.size())) { chosen = 0; }
            if (!log_dir.empty())
            {
                std::ostringstream ss;
                ss << "{ \"chosen\": " << chosen << ", \"decision\": ";
                WriteDredgeDecisionJson(ss, s, player_index, numbers, di);
                ss << "}";
                trace.push_back(ss.str());
            }
            return chosen;
        }
        std::cout << "<<<CLAUDE_DECISION>>>\n";
        WriteDredgeDecisionJson(std::cout, s, player_index, numbers, di);
        std::cout << "<<<END_DECISION>>>\n";
        std::cout.flush();
        if (AwaitMoreChoices()) { goto claude_retry_dredge; }
        std::exit(70);
    };
    g_dredge_chooser = &dredge_chooser;

    // Expressive Iteration (#): the player assigns the looked-at top cards to hand / exile (play this
    // turn) / bottom. Shares the --choices stream; the reply is an option index into the enumerated
    // splits. Default = the engine's heuristic split (heur_hand_idx, heur_exile_idx).
    ei_chooser =
        [this](const GameState& s, const std::vector<Card>& looked, int heur_hand, int heur_exile)
            -> std::pair<int,int>
        {
            std::vector<std::pair<int,int>> asg = EIAssignments(static_cast<int>(looked.size()));
            int heur_option = 0;
            for (size_t oi = 0; oi < asg.size(); ++oi)
            { if (asg[oi].first == heur_hand && asg[oi].second == heur_exile) { heur_option = static_cast<int>(oi); break; } }
            int di = static_cast<int>(cursor);
        claude_retry_23:  // --interactive: new picks arrived on stdin; re-test the consume branch
            if (cursor < choices.size())
            {
                int chosen = choices[cursor++];
                ++decisions_made;
                if (chosen < 0 || chosen >= static_cast<int>(asg.size())) { chosen = heur_option; }
                if (!log_dir.empty())
                {
                    std::ostringstream ss;
                    ss << "{ \"chosen\": " << chosen << ", \"decision\": ";
                    WriteEIDecisionJson(ss, s, looked, heur_option, di);
                    ss << "}";
                    trace.push_back(ss.str());
                }
                return asg[chosen];
            }
            std::cout << "<<<CLAUDE_DECISION>>>\n";
            WriteEIDecisionJson(std::cout, s, looked, heur_option, di);
            std::cout << "<<<END_DECISION>>>\n";
            std::cout.flush();
            if (AwaitMoreChoices()) { goto claude_retry_23; }
            std::exit(70);
        };
    g_play_ei_chooser = &ei_chooser;

    // Retrace discard: the player picks which land to discard as Throes of Chaos's additional cost.
    // Shares the --choices stream; the reply is a hand index. Default = the engine's heuristic (first
    // land in hand order).
    retrace_chooser =
        [this](const GameState& s, int controller, const std::string& source,
            const std::vector<int>& lands, int heuristic_pick) -> int
        {
            (void)controller;
            int di = static_cast<int>(cursor);
        claude_retry_24:  // --interactive: new picks arrived on stdin; re-test the consume branch
            if (cursor < choices.size())
            {
                int chosen = choices[cursor++];
                ++decisions_made;
                bool ok = false;
                for (int li : lands) { if (li == chosen) { ok = true; break; } }
                if (!ok) { chosen = heuristic_pick; }
                if (!log_dir.empty())
                {
                    std::ostringstream ss;
                    ss << "{ \"chosen\": " << chosen << ", \"decision\": ";
                    WriteRetraceDiscardDecisionJson(ss, s, source, lands, heuristic_pick, di);
                    ss << "}";
                    trace.push_back(ss.str());
                }
                return chosen;
            }
            std::cout << "<<<CLAUDE_DECISION>>>\n";
            WriteRetraceDiscardDecisionJson(std::cout, s, source, lands, heuristic_pick, di);
            std::cout << "<<<END_DECISION>>>\n";
            std::cout.flush();
            if (AwaitMoreChoices()) { goto claude_retry_24; }
            std::exit(70);
        };
    g_play_retrace_chooser = &retrace_chooser;

    // Replicate: the player picks how many times to replicate a Sliver spell on cast (each pays the
    // replicate cost again to make a token copy). Shares the --choices stream; the reply is the count in
    // [0, max_count]. Default (out-of-range or absent) = the engine's greedy heuristic (max affordable).
    replicate_chooser =
        [this](const GameState& s, int controller, const std::string& source, int max_count) -> int
        {
            (void)controller;
            int di = static_cast<int>(cursor);
        claude_retry_25:  // --interactive: new picks arrived on stdin; re-test the consume branch
            if (cursor < choices.size())
            {
                int chosen = choices[cursor++];
                ++decisions_made;
                if (chosen < 0 || chosen > max_count) { chosen = max_count; }
                if (!log_dir.empty())
                {
                    std::ostringstream ss;
                    ss << "{ \"chosen\": " << chosen << ", \"decision\": ";
                    WriteReplicateDecisionJson(ss, s, source, max_count, di);
                    ss << "}";
                    trace.push_back(ss.str());
                }
                return chosen;
            }
            std::cout << "<<<CLAUDE_DECISION>>>\n";
            WriteReplicateDecisionJson(std::cout, s, source, max_count, di);
            std::cout << "<<<END_DECISION>>>\n";
            std::cout.flush();
            if (AwaitMoreChoices()) { goto claude_retry_25; }
            std::exit(70);
        };
    g_play_replicate_chooser = &replicate_chooser;

    // X value of a "target player draws X" spell (Stroke of Genius): picked at the cast's payment, since
    // human play enumerates one representative cast per target (DrawXCandidates). Shares the --choices
    // stream; the reply is X itself in [0, max_x]; -1 / out of range = the default.
    x_value_chooser =
        [this](const GameState& s, int controller, const std::string& source, int target,
               int max_x, int default_x, int lethal_x) -> int
        {
            (void)controller;
            int di = static_cast<int>(cursor);
        claude_retry_xv:  // --interactive: new picks arrived on stdin; re-test the consume branch
            if (cursor < choices.size())
            {
                int chosen = choices[cursor++];
                ++decisions_made;
                if (chosen < 0 || chosen > max_x) { chosen = default_x; }
                if (!log_dir.empty())
                {
                    std::ostringstream ss;
                    ss << "{ \"chosen\": " << chosen << ", \"decision\": ";
                    WriteXValueDecisionJson(ss, s, source, target, max_x, default_x, lethal_x, di);
                    ss << "}";
                    trace.push_back(ss.str());
                }
                return chosen;
            }
            std::cout << "<<<CLAUDE_DECISION>>>\n";
            WriteXValueDecisionJson(std::cout, s, source, target, max_x, default_x, lethal_x, di);
            std::cout << "<<<END_DECISION>>>\n";
            std::cout.flush();
            if (AwaitMoreChoices()) { goto claude_retry_xv; }
            std::exit(70);
        };
    g_play_x_value_chooser = &x_value_chooser;
}

// The three KEYED side-channel choosers. They do NOT consume the positional --choices cursor, so
// installing them never shifts an existing reference; each is installed only when it has
// something to do (a recorded answer, or live prompting).
void ClaudePlayHarness::InstallSideChannelChoosers(AIEngine& ai)
{
    (void)ai;
    // #4 Firebreathe-amount: at combat, how many pump activations to buy with leftover mana. Rides a
    // TURN-keyed side-channel (--firebreathe "turn:count,..."), NOT the positional --choices cursor, so
    // it never shifts the stream and existing references (no --firebreathe) replay byte-identically as
    // greedy. Installed ONLY when there is something to do -- a recorded answer to apply (non-empty map)
    // or live prompting (--firebreathe-prompt). Otherwise left null -> AIEngine::Firebreathe stays greedy
    // (no probe, byte-identical) -- which is exactly the reference-check / autonomous case.
    firebreathe_chooser =
        [this](const GameState& s, int controller, const std::vector<int>& attackers, int max_count) -> int
        {
            (void)controller;
            int di = static_cast<int>(cursor);   // informational decision_index for the JSON/trace
            auto it = firebreathe_by_turn.find(s.TurnSeq());
            if (it != firebreathe_by_turn.end())
            {
                int chosen = it->second;
                if (chosen < 0 || chosen > max_count) { chosen = max_count; }
                if (!log_dir.empty())
                {
                    std::ostringstream ss;
                    ss << "{ \"chosen\": " << chosen << ", \"decision\": ";
                    WriteFirebreatheDecisionJson(ss, s, attackers, max_count, di);
                    ss << "}";
                    trace.push_back(ss.str());
                }
                return chosen;
            }
            if (!firebreathe_prompt) { return -1; }   // reference replay / not-yet-live -> greedy default
            std::cout << "<<<CLAUDE_DECISION>>>\n";
            WriteFirebreatheDecisionJson(std::cout, s, attackers, max_count, di);
            std::cout << "<<<END_DECISION>>>\n";
            std::cout.flush();
            std::exit(70);
        };
    if (firebreathe_prompt || !firebreathe_by_turn.empty()) { g_play_firebreathe_chooser = &firebreathe_chooser; }

    // Umezawa's Jitte counter-spend: same shape and side-channel discipline as firebreathe
    // (turn-keyed --jitte "turn:count,...", or live prompting via --jitte-prompt). Left null
    // otherwise -> the combat core's greedy spend-all stands (reference replay / autonomous).
    jitte_chooser =
        [this](const GameState& s, int controller, const std::vector<int>& attackers, int max_count) -> int
        {
            (void)controller;
            int di = static_cast<int>(cursor);   // informational decision_index for the JSON/trace
            const bool mid_step = JitteMidStepSpendable(s, attackers);
            auto it = jitte_by_turn.find(s.turn_number);
            if (it != jitte_by_turn.end())
            {
                // -1 = spend as the counters arrive (JitteDamageMath's greedy, incl. a double
                // striker's mid-step earnings); 0..max_count = exactly that many pre-strike.
                int chosen = it->second;
                if (chosen < -1 || chosen > max_count) { chosen = max_count; }
                if (!log_dir.empty())
                {
                    std::ostringstream ss;
                    ss << "{ \"chosen\": " << chosen << ", \"decision\": ";
                    WriteJitteDecisionJson(ss, s, attackers, max_count, di, mid_step);
                    ss << "}";
                    trace.push_back(ss.str());
                }
                return chosen;
            }
            // Unanswered: BANK, exactly as human play does with no chooser installed (Combat.cpp,
            // USER 2026-08-27) -- recording one turn's answer must not turn every other turn greedy.
            // The prompt fires only where the spend is a real combat decision (mid_step); everywhere
            // else the main-phase JitteModeAbility pumps already express it, and there is no dialog
            // on attack.
            if (!jitte_prompt || !mid_step) { return 0; }
            std::cout << "<<<CLAUDE_DECISION>>>\n";
            WriteJitteDecisionJson(std::cout, s, attackers, max_count, di, mid_step);
            std::cout << "<<<END_DECISION>>>\n";
            std::cout.flush();
            std::exit(70);
        };
    if (jitte_prompt || !jitte_by_turn.empty()) { g_play_jitte_chooser = &jitte_chooser; }

    // Skyhunter attach-host: which controlled creature the attack-dig's put Equipment attaches
    // to. Rides the positional --choices stream (chronological), exactly like the bounce picker.
    attach_host_chooser =
        [this](const GameState& s, int controller, const std::string& source,
            const std::vector<int>& legal, int heuristic_pick) -> int
        {
            (void)controller;
            int di = static_cast<int>(cursor);
        claude_retry_26:  // --interactive: new picks arrived on stdin; re-test the consume branch
            if (cursor < choices.size())
            {
                int chosen = choices[cursor++];
                ++decisions_made;
                if (chosen != -1 && (chosen < 0 || chosen >= static_cast<int>(legal.size())))
                { chosen = heuristic_pick; }
                if (!log_dir.empty())
                {
                    std::ostringstream ss;
                    ss << "{ \"chosen\": " << chosen << ", \"decision\": ";
                    WriteAttachHostDecisionJson(ss, s, source, legal, heuristic_pick, di);
                    ss << "}";
                    trace.push_back(ss.str());
                }
                return chosen;
            }
            std::cout << "<<<CLAUDE_DECISION>>>\n";
            WriteAttachHostDecisionJson(std::cout, s, source, legal, heuristic_pick, di);
            std::cout << "<<<END_DECISION>>>\n";
            std::cout.flush();
            if (AwaitMoreChoices()) { goto claude_retry_26; }
            std::exit(70);
        };
    g_play_attach_host_chooser = &attach_host_chooser;

    // PLANESWALKER LOYALTY TARGET (Oko's +1, Bolas's +3 and -2). The engine hands us the ability's
    // full RULES-legal target set as battlefield indices; we surface it as the ordinary `target`
    // decision so it is picked by CLICKING THE BOARD -- the play-viewer decision principle, and what
    // the player asked for ("use targeting on the board if a targeted ability is chosen",
    // 2026-09-02). Deliberately NOT a new decision type: `target` already owns board-click
    // selection, and a `loyalty` wording field is all the viewer needs (the Soulfire precedent,
    // where a full-board target set also reuses `target`). Rides the positional --choices stream.
    loyalty_chooser =
        [this](const GameState& s, int controller, const std::string& source,
            const std::string& prompt, const std::vector<int>& legal, int heuristic_pick) -> int
        {
            std::vector<ChosenTarget> legal_ct; std::vector<std::string> legal_labels;
            for (int bi : legal)
            {
                if (bi < 0 || bi >= static_cast<int>(s.battlefield.size())) { continue; }
                const Permanent& p = s.battlefield[bi];
                legal_ct.push_back({ 1, bi, 0 });
                // Power/toughness only for creatures -- a land or a Food token has none, and
                // "Island (0/0)" reads as a bug. "(yours)"/"(opponent)" is the same marker the
                // damage-target collector uses, so the viewer's label normaliser already knows it.
                std::string lbl = ProtocolPTLabel(p, s);
                lbl += (p.controller_index == controller ? " (yours)" : " (opponent)");
                legal_labels.push_back(lbl);
            }
            if (legal_ct.empty()) { return heuristic_pick; }
            // One option per legal target, built directly rather than via EnumerateTargetSets: that
            // helper walks all 2^n subset masks even when the cap is 1, and this set is every
            // noncreature PERMANENT for Bolas's +3 (both players' lands) -- 20+ by turn 8, i.e.
            // a million wasted masks for n singletons. Option k IS legal[k], which is also the
            // contract the caller's return value relies on.
            std::vector<TargetOption> opts;
            opts.reserve(legal_ct.size());
            for (std::size_t k = 0; k < legal_ct.size(); ++k)
            { opts.push_back({ { legal_ct[k] }, legal_labels[k] }); }
            const int def_idx = (heuristic_pick >= 0 && heuristic_pick < static_cast<int>(opts.size()))
                              ? heuristic_pick : 0;
            int di = static_cast<int>(cursor);
        claude_retry_27:  // --interactive: new picks arrived on stdin; re-test the consume branch
            if (cursor < choices.size())
            {
                int chosen = choices[cursor++];
                ++decisions_made;
                if (chosen < 0 || chosen >= static_cast<int>(opts.size())) { chosen = def_idx; }
                if (!log_dir.empty())
                {
                    std::ostringstream ss;
                    ss << "{ \"chosen\": " << chosen << ", \"decision\": ";
                    WriteTargetDecisionJson(ss, s, source, legal_ct, legal_labels, opts, 0, 1,
                                            def_idx, di, "", "", 1, false, prompt);
                    ss << "}";
                    trace.push_back(ss.str());
                }
                return chosen;
            }
            std::cout << "<<<CLAUDE_DECISION>>>\n";
            WriteTargetDecisionJson(std::cout, s, source, legal_ct, legal_labels, opts, 0, 1,
                                    def_idx, di, "", "", 1, false, prompt);
            std::cout << "<<<END_DECISION>>>\n";
            std::cout.flush();
            if (AwaitMoreChoices()) { goto claude_retry_27; }
            std::exit(70);
        };
    g_play_loyalty_chooser = &loyalty_chooser;

    // #10 Cast-order: the human-pinned execution order of a committed main plan's non-sacrifice hand
    // casts. Rides a MAIN-PHASE-ORDINAL-keyed side-channel (--cast-order "<ord>:A|B|C;<ord>:X|Y"),
    // NOT the positional --choices cursor -- the ordinal is the Nth main-phase decision (0-based),
    // names pipe-separated (pipe never appears in a card name, unlike ',' which some names carry).
    // Absent => the map is empty => the chooser returns {} for every ordinal => canonical order =>
    // existing references (no --cast-order) replay byte-identically. Installed only when non-empty.
    cast_order_chooser =
        [this](int main_ordinal) -> std::vector<std::string>
        {
            auto it = cast_order_by_main.find(main_ordinal);
            return it != cast_order_by_main.end() ? it->second : std::vector<std::string>{};
        };
    // ...and ALWAYS under --interactive, because there a pin can arrive AFTER install: the viewer
    // records it when the human commits the line and delivers it on stdin (`@cast-order`, see
    // AwaitMoreChoices). Gating the install on the map being non-empty at startup would silently
    // drop every pin of a session that began with none -- the common case, since the first
    // main-phase decision of a game is always un-pinned. Behaviour-neutral when the map stays
    // empty: the chooser returns {} and ReorderPlanCasts' first line is `if (order_in.empty())
    // return;`, so an unordered plan is untouched, and the trace writer's `cast_order` key is
    // likewise emitted only for a non-empty order. Stateless runs are unaffected (interactive is
    // false), which is what keeps every reference replay byte-identical.
    if (!cast_order_by_main.empty() || interactive)
    { g_play_cast_order_chooser = &cast_order_chooser; }

    // Forced attackers (reference replay): the recorded game's per-turn attack sets. Keyed by TURN
    // (--force-attackers "turn:A|B;turn:"), NOT the positional --choices stream -- absent turns
    // return nullptr so the natural declaration stands, and an empty recorded set (":"), meaning
    // "the recording attacked with nobody", pins exactly that. Installed only when non-empty, so
    // references replayed without the flag are byte-identical to before. See DeclareAttackerIndices
    // (Combat.cpp) for why: the attack heuristic reads the spare-mana pools, so mana-model work can
    // re-decide WHO attacks and tap a creature the recorded post-combat line needed as a source.
    attackers_chooser =
        [this](int turn) -> const std::vector<std::string>*
        {
            auto it = attackers_by_turn.find(turn);
            return it != attackers_by_turn.end() ? &it->second : nullptr;
        };
    if (!attackers_by_turn.empty()) { g_play_attackers_chooser = &attackers_chooser; }

    // Payment-tap preference (reference replay): where the recording brackets a main phase's
    // payment between two same-phase frames, the tapped-delta names the sources it spent
    // (--tap-pref "turn:pre|post[:ordinal]:card#,card#;..."). The scarcity greedy prefers those
    // CARD NUMBERS in that (turn, phase, main ordinal); everything else -- other phases, enumeration, the search
    // (chooser nulled by RevealLogPause) -- is untouched. Order bias only, never legality.
    tap_pref_chooser =
        [this](const GameState& s, const Permanent& p) -> bool
        {
            const int post = (s.phase == Phase::PostCombatMain) ? 1 : 0;
            // Match the permanent's STABLE CARD NUMBER, never its battlefield position -- see
            // ParseTapPrefSpec for the reference this broke.
            const int num = p.card.m_number;
            // ORDINAL-scoped entry first (the current committed line's own witnessed taps --
            // see ParseTapPrefSpec), then the phase-wide wildcard (legacy 3-field form).
            auto it = tap_pref_by_phase.find({ s.TurnSeq(), post, g_play_cur_main_ordinal });
            if (it != tap_pref_by_phase.end() && it->second.count(num) > 0) { return true; }
            it = tap_pref_by_phase.find({ s.TurnSeq(), post, -1 });
            return it != tap_pref_by_phase.end() && it->second.count(num) > 0;
        };
    if (!tap_pref_by_phase.empty()) { g_play_tap_pref_chooser = &tap_pref_chooser; }

    // #6 Storage-land tap-vs-charge: the human's per-(turn, land) tap-vs-charge answers. Keyed by
    // (turn, land BATTLEFIELD INDEX) on a side-channel (--storage-hold "turn:idx:val,...", val 1=HOLD/charge,
    // 0=allow tap), NOT the positional --choices cursor -> existing references (no --storage-hold) replay
    // byte-identically as the burst heuristic. BOTH answers are recorded (a 0 = an explicit "no hold")
    // so live prompting never re-asks an answered land. Installed only when there is a recorded answer or
    // live prompting (--storage-hold-prompt); otherwise null -> the engine never consults it (no hold).
    storage_hold_chooser =
        [this](const GameState& s, const Permanent& land, int counters) -> bool
        {
            int di = static_cast<int>(cursor);   // informational decision_index for the JSON/trace
            const int land_idx = static_cast<int>(&land - s.battlefield.data());   // #6 side-channel key
            auto it = storage_hold_by_land.find({ s.TurnSeq(), land_idx });
            if (it != storage_hold_by_land.end())
            {
                if (!log_dir.empty())
                {
                    std::ostringstream tss;
                    tss << "{ \"chosen\": " << (it->second ? 1 : 0) << ", \"decision\": ";
                    WriteStorageHoldDecisionJson(tss, s, land, counters, di);
                    tss << "}";
                    trace.push_back(tss.str());
                }
                return it->second;   // recorded answer (hold / allow)
            }
            if (!storage_hold_prompt) { return false; }   // reference replay / not-yet-live -> heuristic (no hold)
            std::cout << "<<<CLAUDE_DECISION>>>\n";
            WriteStorageHoldDecisionJson(std::cout, s, land, counters, di);
            std::cout << "<<<END_DECISION>>>\n";
            std::cout.flush();
            std::exit(70);
        };
    if (storage_hold_prompt || !storage_hold_by_land.empty()) { g_play_storage_hold_chooser = &storage_hold_chooser; }
}

// Land-entry (shock lands / Snarls) and Soulfire Eruption targeting.
void ClaudePlayHarness::InstallLandAndSoulfireChoosers(AIEngine& ai)
{
    (void)ai;
    // Land entry (shock lands / Frostboil Snarl): the player chooses whether the land enters untapped
    // (paying its life / revealing a matching land) or tapped. Shares the --choices stream; the reply
    // is 1 (untapped, pay) or 0 (tapped). Default (out-of-range or absent) = the engine's heuristic.
    land_entry_chooser =
        [this](const GameState& s, int controller, const std::string& source, int pay_life,
            const std::vector<std::string>& reveal_types, bool heuristic_untapped) -> bool
        {
            (void)controller;
            int di = static_cast<int>(cursor);
        claude_retry_28:  // --interactive: new picks arrived on stdin; re-test the consume branch
            if (cursor < choices.size())
            {
                int chosen = choices[cursor++];
                ++decisions_made;
                if (chosen != 0 && chosen != 1) { chosen = heuristic_untapped ? 1 : 0; }
                if (!log_dir.empty())
                {
                    std::ostringstream ss;
                    ss << "{ \"chosen\": " << chosen << ", \"decision\": ";
                    WriteLandEntryDecisionJson(ss, s, source, pay_life, reveal_types, heuristic_untapped, di);
                    ss << "}";
                    trace.push_back(ss.str());
                }
                return chosen == 1;
            }
            std::cout << "<<<CLAUDE_DECISION>>>\n";
            WriteLandEntryDecisionJson(std::cout, s, source, pay_life, reveal_types, heuristic_untapped, di);
            std::cout << "<<<END_DECISION>>>\n";
            std::cout.flush();
            if (AwaitMoreChoices()) { goto claude_retry_28; }
            std::exit(70);
        };
    g_play_land_entry_chooser = &land_entry_chooser;

    // Soulfire Eruption targeting: the player picks the FULL target set on the board, exactly like
    // Crackle. `legal` is the canonical target order (sentinels for the faces + battlefield indices);
    // `min_targets` is the affordability floor before paying the declared set's cost. We
    // reuse the generic `target` decision + EnumerateTargetSets, tagged random_damage so the viewer
    // shows "a random card's mana value each" instead of a fixed number. The reply is an option index;
    // we map the chosen target set back to the sentinel encoding SoulfireDig expects.
    soulfire_chooser =
        [this](const GameState& s, int controller, const std::string& source,
            const std::vector<int>& legal, int min_targets,
            const std::vector<int>& heuristic_subset) -> std::vector<int>
        {
            // Build the ChosenTarget legal set + labels in canonical order.
            std::vector<ChosenTarget> legal_ct; std::vector<std::string> legal_labels;
            for (int t : legal)
            {
                legal_ct.push_back(SentinelToChosen(t, controller));
                if      (t == TARGET_OPP_FACE)  { legal_labels.push_back("Opponent (face)"); }
                else if (t == TARGET_OPP_FACE2) { legal_labels.push_back("Opponent head 2 (face)"); }
                else if (t == TARGET_SELF_FACE) { legal_labels.push_back("You (face)"); }
                else if (t >= 0 && t < static_cast<int>(s.battlefield.size()))
                {
                    const Permanent& p = s.battlefield[t];
                    const bool mine = (p.controller_index == controller);
                    legal_labels.push_back(ProtocolPTLabel(p, s) + (mine ? " (yours)" : ""));
                }
                else { legal_labels.push_back("?"); }
            }
            const int max_targets = static_cast<int>(legal.size());
            std::vector<TargetOption> opts = EnumerateTargetSets(legal_ct, legal_labels, max_targets, min_targets);
            if (opts.empty()) { return heuristic_subset; }   // defensive
            // Default index = the option whose target set matches the heuristic (floor) subset.
            std::vector<ChosenTarget> heur;
            for (int t : heuristic_subset) { heur.push_back(SentinelToChosen(t, controller)); }
            auto same = [](const std::vector<ChosenTarget>& a, const std::vector<ChosenTarget>& b) {
                if (a.size() != b.size()) { return false; }
                for (size_t i = 0; i < a.size(); ++i) { if (a[i].kind != b[i].kind || a[i].index != b[i].index) { return false; } }
                return true; };
            int heur_option = -1;
            for (size_t oi = 0; oi < opts.size(); ++oi) { if (same(opts[oi].targets, heur)) { heur_option = static_cast<int>(oi); break; } }
            // The enumeration is CAPPED (EnumerateTargetSets, 256 options), and a wide default -- the
            // face, you, and EVERY opponent creature -- is exactly what falls off the end of it. The
            // viewer pre-selects options[heuristic_default], so heur_option silently stayed 0 and the
            // recommendation dropped most of the opponent's creatures (USER 2026-10-06, Hinata s4_gi3
            // T5: the AI pick targeted 2 of 8). Append the heuristic set as its own option instead. The
            // reply is per-target flags (below), so no recorded pick indexes this list.
            if (heur_option < 0 && !heur.empty())
            {
                TargetOption ho; ho.targets = heur;
                for (size_t i = 0; i < heur.size(); ++i)
                {
                    for (size_t j = 0; j < legal_ct.size(); ++j)
                    {
                        if (legal_ct[j].kind == heur[i].kind && legal_ct[j].index == heur[i].index)
                        { ho.label += (ho.label.empty() ? "" : " + ") + legal_labels[j]; break; }
                    }
                }
                opts.push_back(ho);
                heur_option = static_cast<int>(opts.size()) - 1;
            }
            if (heur_option < 0) { heur_option = 0; }
            auto toSentinels = [&](const std::vector<ChosenTarget>& ts) {
                std::vector<int> out; for (const ChosenTarget& c : ts) { out.push_back(ChosenToSentinel(c, controller)); } return out; };
            int di = static_cast<int>(cursor);
            // PER-TARGET reply (issue #8): Soulfire targets ANY number of the legal targets, but the
            // 256-option enumeration can't represent a wide set (with ~13 targets the largest enumerated
            // option was only 8), so a human wanting to hit all opponent creatures had their pick silently
            // dropped to the heuristic floor. Read ONE int per legal target (1 = targeted), like the
            // `divide` decision -- uncapped, so any subset (incl. all creatures) is expressible. The
            // caller (DeclareSoulfireTargets) validates the set before its cost is paid. Reference-
            // safe: no saved reference casts Soulfire (all replay Crackle single-target). This chooser is
            // human-play only (nulled for the search), so batch ground truth is unaffected.
            const int need = static_cast<int>(legal_ct.size());
        claude_retry_29:  // --interactive: new picks arrived on stdin; re-test the consume branch
            if (cursor + need <= static_cast<int>(choices.size()))
            {
                std::vector<int> flags(need);
                for (int i = 0; i < need; ++i) { flags[i] = choices[cursor++]; }
                ++decisions_made;
                std::vector<ChosenTarget> picked;
                for (int i = 0; i < need; ++i) { if (flags[i] > 0) { picked.push_back(legal_ct[i]); } }
                const int cnt = static_cast<int>(picked.size());
                const bool ok = cnt >= min_targets && cnt <= max_targets;
                if (!log_dir.empty())
                {
                    std::ostringstream ss;
                    ss << "{ \"chosen\": [";
                    for (int i = 0; i < need; ++i) { if (i) { ss << ", "; } ss << flags[i]; }
                    ss << "], \"decision\": ";
                    WriteTargetDecisionJson(ss, s, source, legal_ct, legal_labels, opts, 0, max_targets, heur_option, di, "", "", min_targets, /*random_damage=*/true);
                    ss << "}";
                    trace.push_back(ss.str());
                }
                return ok ? toSentinels(picked) : heuristic_subset;   // invalid count -> heuristic floor
            }
            std::cout << "<<<CLAUDE_DECISION>>>\n";
            WriteTargetDecisionJson(std::cout, s, source, legal_ct, legal_labels, opts, 0, max_targets, heur_option, di, "", "", min_targets, /*random_damage=*/true);
            std::cout << "<<<END_DECISION>>>\n";
            std::cout.flush();
            if (AwaitMoreChoices()) { goto claude_retry_29; }
            std::exit(70);
        };
    g_play_soulfire_chooser = &soulfire_chooser;
}

static int RunClaudePlay(const Decklist& deck, const MulliganProfile& profile,
                         uint64_t seed, int game_index, int max_turns,
                         int lookahead_depth, int timeout_ms, std::vector<int> choices,
                         int reveal_count, const std::filesystem::path& log_dir,
                         const std::string& validate_line = "",
                         const std::string& force_mulligan = "",
                         const std::string& firebreathe_spec = "",
                         bool firebreathe_prompt = false,
                         const std::string& cast_order_spec = "",
                         const std::string& storage_hold_spec = "",
                         bool storage_hold_prompt = false,
                         bool magus_upkeep_prompt = false,
                         const std::string& jitte_spec = "",
                         bool jitte_prompt = false,
                         const std::string& force_attackers_spec = "",
                         const std::string& tap_pref_spec = "",
                         bool interactive = false,
                         bool then_auto = false,
                         const std::string& full_enum_spec = "",
                         int auto_depth = -1, int auto_budget_ms = -1,
                         bool legacy_passive_opponent_lands = false,
                         bool legacy_shared_shuffle_ordinal = false,
                         bool search_defaults = false,
                         bool search_defaults_defer = false)
{
    g_play_magus_upkeep_prompt = magus_upkeep_prompt;
    GameState state = GoldFishRunner::SetupGame(deck, seed, game_index,
                                                legacy_passive_opponent_lands,
                                                legacy_shared_shuffle_ordinal);
    GoldFishRunner::PopulateOpponentSpawns(state, game_index);
    // Stamp stable per-copy card numbers (goldfish only does this under --log-dir). Claude-play needs
    // them so the emitted hand/decision JSON carries real "num"s and --force-mulligan can bottom a
    // specific card by number (mulligan reproducibility). See docs/design/claude-play-mulligan-*.
    const std::map<std::string, std::vector<int>> numbering = GoldFishRunner::BuildCardNumbering(deck);
    GoldFishRunner::AssignCardNumbers(state, numbering);

    AIEngine ai(profile, lookahead_depth, timeout_ms);
    // --choices-then-auto + --log-dir: ALSO write the ordinary goldfish action log (the search's
    // turns have no decision frames, so without this the hand-off's turns would be invisible).
    GameLogger then_auto_logger;
    const bool log_then_auto = then_auto && !log_dir.empty();
    if (log_then_auto)
    {
        then_auto_logger.StartGame("then_auto", game_index, "d1", seed, numbering);
        ai.SetLogger(&then_auto_logger);
    }

    // Mulligan reproducibility (--force-mulligan "<count>:<n1,n2,...>"): reconstruct a reference's
    // exact opening hand by keeping at <count> mulligans and bottoming the listed card numbers,
    // independent of the current keep/bottoming heuristics. See docs/design/claude-play-mulligan-*.
    if (!force_mulligan.empty())
    {
        int fcount = 0;
        std::vector<int> fbottom;
        ParseForcedMulliganSpec(force_mulligan, fcount, fbottom);
        ai.SetForcedMulligan(fcount, std::move(fbottom));
    }
    // The choosers and the state they thread. Owned here: the engine keeps raw pointers into it,
    // so it must outlive the game (see ClaudePlayHarness).
    ClaudePlayHarness h;
    h.choices              = std::move(choices);
    h.log_dir              = log_dir;
    h.validate_line        = validate_line;
    h.state                = &state;
    h.profile              = &profile;
    h.reveal_count         = reveal_count;
    h.firebreathe_by_turn  = ParseFirebreatheSpec(firebreathe_spec);
    h.cast_order_by_main   = ParseCastOrderSpec(cast_order_spec);
    // FULL-ENUM PINS (USER 2026-10-03): `"<ord>:<name>|<name>;<ord>:<name>"` -- the same
    // ordinal-keyed, pipe-separated shape `--cast-order` already uses, for the same reason (it must
    // never touch the positional `--choices` stream). These frames are re-enumerated with the named
    // cards pinned into the plan valve's keep set, because the valve had dropped the group carrying
    // the human's rules-legal line.
    //
    // PIPES, NOT COMMAS, between names, because card names contain commas ("Cid, Freeflier Pilot",
    // "Sram, Senior Edificer") and this deck plays both. A comma-separated name list would have
    // split them mid-name and pinned nothing.
    //
    // Parsed permissively and silently -- a malformed entry is skipped, the same rule every other
    // side-channel parser above follows, so a hand-edited reference cannot abort a replay. Unset =>
    // empty => every frame behaves exactly as before.
    {
        std::stringstream fs(full_enum_spec);
        std::string entry;
        while (std::getline(fs, entry, ';'))
        {
            const std::size_t eq = entry.find(':');
            if (eq == std::string::npos) { continue; }   // no names => nothing to pin
            int ord = -1;
            try { ord = std::stoi(entry.substr(0, eq)); }
            catch (...) { continue; }                    // skip a malformed ordinal
            if (ord < 0) { continue; }
            std::vector<std::string>& names = h.full_enum_pins[ord];
            std::stringstream ns(entry.substr(eq + 1));
            std::string nm;
            while (std::getline(ns, nm, '|'))
            { if (!nm.empty()) { names.push_back(nm); } }
            if (names.empty()) { h.full_enum_pins.erase(ord); }
        }
    }
    h.storage_hold_by_land = ParseStorageHoldSpec(storage_hold_spec);
    h.firebreathe_prompt   = firebreathe_prompt;
    h.storage_hold_prompt  = storage_hold_prompt;
    h.jitte_by_turn        = ParseFirebreatheSpec(jitte_spec);   // same "turn:count" format
    h.jitte_prompt         = jitte_prompt;
    h.attackers_by_turn    = ParseForceAttackersSpec(force_attackers_spec);
    h.tap_pref_by_phase    = ParseTapPrefSpec(tap_pref_spec);
    h.interactive          = interactive;
    h.then_auto            = then_auto;
    h.auto_depth           = auto_depth;
    h.auto_budget_ms       = auto_budget_ms;
    h.auto_second_main     = GoldFishRunner::DeckUsesSecondMain(deck);
    // --search-defaults (see ClaudePlayHarness::search_defaults): valued at the deck's SHIPPED play settings, never the
    // viewer's --depth (0), over this game's horizon. MTG_SEARCH_DEFAULT_SAMPLES / _THREADS tune the cost.
    if (search_defaults)
    {
        const PlaySettings ps = ResolvePlaySettings(profile, -1, -1, false);
        h.search_defaults = true;
        h.sd_defer        = search_defaults_defer;
        h.sd_depth        = ps.depth;
        h.sd_budget_ms    = ps.budget_ms;
        h.sd_max_turns    = max_turns;
        h.sd_samples      = std::max(1, EnvInt("MTG_SEARCH_DEFAULT_SAMPLES", 8));
        h.sd_threads      = concurrency_util::ResolveWorkerThreads(EnvInt("MTG_SEARCH_DEFAULT_THREADS", 0));   // 0 = every usable CPU
        g_human_draw_spell_snapshots = true;
    }
    // Belt-and-braces (see g_play_hooks_installed): this process drives human choosers, so it must
    // never take the pause fast path even if a future chooser is installed outside Install().
    g_play_hooks_installed = true;
    h.Install(ai);

    GameEngine engine(ai);
    if (log_then_auto) { engine.SetLogger(&then_auto_logger); }
    // MTG_CLAUDE_STOP_AFTER_TURN=<n> (diagnostic): stop the game after round n, so a hand-off's
    // whole-process counters ([sbsite], [rollout-stats]) describe only the decisions up to that turn.
    // The search's horizon is still --max-turns; only the game stops. Unset = 0 = off.
    if (const int st = EnvInt("MTG_CLAUDE_STOP_AFTER_TURN", 0); st > 0) { engine.SetStopAfterTurn(st); }
    int win_turn = engine.RunGame(state, max_turns);
    ClearClaudePlayChoosers(/*keep_sinks=*/false);
    g_human_draw_spell_snapshots = false;
    if (log_then_auto)
    {
        then_auto_logger.EndGame(win_turn);
        std::filesystem::create_directories(log_dir);
        then_auto_logger.WriteToFile(log_dir / ("then_auto_s" + std::to_string(seed) + "_gi"
                                                + std::to_string(game_index) + "_game.json"));
    }
    bool won = win_turn > 0 && win_turn <= max_turns;

    // Mulligan reproducibility: the actual (count, bottomed-card-numbers) this game used. Recorded
    // into the reference so a later replay (--force-mulligan) reconstructs the exact opening hand
    // regardless of how the keep/bottoming heuristics change. See docs/design/claude-play-mulligan-*.
    std::ostringstream mull_ss;
    mull_ss << "{ \"count\": " << ai.LastMulliganCount() << ", \"bottom\": [";
    for (size_t i = 0; i < ai.LastBottomedNumbers().size(); ++i)
    { mull_ss << (i ? ", " : "") << ai.LastBottomedNumbers()[i]; }
    mull_ss << "] }";
    const std::string mulligan_json = mull_ss.str();

    // Game completed (every decision was supplied). Write the per-game trace if asked.
    WriteClaudePlayTrace(log_dir, seed, game_index, won, win_turn, mulligan_json, h.trace,
                         h.draw_log, h.reveal_log, h.event_log, state.opponent_plays_lands,
                         state.opponent_plays_lands && !state.legacy_shared_shuffle_ordinal);

    WriteClaudePlayResult(state, h.draw_log, h.reveal_log, h.event_log, h.dropped_log,
                          won, win_turn, h.decisions_made,
                          mulligan_json, h.dropped_reason_log);
    return 0;
}

// Plays a (post-mulligan) state to a win turn at the given lookahead depth.
// Takes state by value so the caller's copy is preserved for reuse.
// trace: enable per-pass candidate trace output for the T1 decision.
static int PlayOutWinTurn(GameState state, const MulliganProfile& profile,
                          int depth, int timeout_ms, int max_turns,
                          bool trace = false)
{
    TurnSolver::SetTraceSolve(trace);
    AIEngine   ai(profile, depth, timeout_ms);
    GameEngine engine(ai);
    int win_turn = engine.PlayOut(state, max_turns);
    TurnSolver::SetTraceSolve(false);
    return win_turn > 0 ? win_turn : max_turns + 1;
}

// Replays a post-mulligan state with a GameLogger attached, writing the log to log_path.
// Used by the depth-divergence diagnostic to record the actual game when d3 and d4 diverge.
static void PlayOutLogged(GameState state, const MulliganProfile& profile,
                          int depth, int timeout_ms, int max_turns,
                          uint64_t game_seed,
                          const std::map<std::string, std::vector<int>>& numbering,
                          const std::filesystem::path& log_path)
{
    GoldFishRunner::AssignCardNumbers(state, numbering);

    GameLogger logger;
    logger.StartGame("diag_d" + std::to_string(depth), 0, "d1", game_seed, numbering);

    AIEngine   ai(profile, depth, timeout_ms);
    ai.SetLogger(&logger);
    GameEngine engine(ai);
    engine.SetLogger(&logger);

    int win_turn = engine.PlayOut(state, max_turns);
    logger.EndGame(win_turn);
    logger.WriteToFile(log_path);
}

// Diagnostic: attribute the depth-4-worse-than-depth-3 (bottoming auto-on at depth>0)
// regression to its locus. For each game, run bottoming at depth 3 and depth 4
// (the keep decision is depth-independent, so both reach the same pre-bottom hand
// and identical library order — they differ only in which card bottoming chose).
// Then play the resulting state out at each depth, forming a 2x2:
//   W33 = bottom@3, play@3   W34 = bottom@3, play@4 (isolates main-phase depth)
//   W43 = bottom@4, play@3   W44 = bottom@4, play@4 (W43 isolates bottoming choice)
//
// Games are distributed evenly across num_threads (0 = hardware_concurrency).
// The budget is virtual/deterministic, so results are thread-invariant.
// Logging and trace work is serialised in a post-pass (bounded by MAX_EXAMPLES).
static void RunDepthDivergenceDiagnostic(const Decklist& deck, const MulliganProfile& profile,
                                         int num_games, uint64_t base_seed,
                                         int max_turns, int timeout_ms,
                                         int num_threads = 0,
                                         const std::filesystem::path& log_dir = {},
                                         bool trace_divergence = false)
{
    const int MAX_EXAMPLES = 10;

    bool logging = !log_dir.empty();
    std::map<std::string, std::vector<int>> numbering;
    if (logging)
    {
        numbering = GoldFishRunner::BuildCardNumbering(deck);
        std::filesystem::create_directories(log_dir);
    }

    // Per-game result; pre-allocated so threads write to disjoint indices — no mutex needed.
    struct GameResult
    {
        int W33 = 0, W34 = 0, W43 = 0, W44 = 0;
        bool bottom_differs    = false;
        bool mainphase_differs = false;
        bool mulliganed        = false;
        std::vector<std::string> hand3;
        std::vector<std::string> hand4;
    };
    std::vector<GameResult> results(num_games);

    // Thread count setup (mirrors GoldFishRunner).
    num_threads = concurrency_util::ResolveWorkerThreads(num_threads);
    num_threads = std::min(num_threads, num_games);

    int base_count = num_games / num_threads;
    int extra      = num_games % num_threads;
    int start      = 0;

    std::vector<std::thread> threads;
    threads.reserve(num_threads);

    for (int t = 0; t < num_threads; ++t)
    {
        int count        = base_count + (t < extra ? 1 : 0);
        int thread_start = start;
        start           += count;

        threads.emplace_back([&, thread_start, count]()
        {
            for (int li = 0; li < count; ++li)
            {
                int i = thread_start + li;
                uint64_t seed = base_seed + static_cast<uint64_t>(i);
                GameResult& gr = results[i];

                GameState s3 = GoldFishRunner::SetupGame(deck, seed, i);
                GoldFishRunner::PopulateOpponentSpawns(s3, i);
                AIEngine bot3(profile, 3, timeout_ms);
                bot3.HandleMulligan(s3, max_turns);
                gr.hand3 = SortedHandNames(s3);

                GameState s4 = GoldFishRunner::SetupGame(deck, seed, i);
                GoldFishRunner::PopulateOpponentSpawns(s4, i);
                AIEngine bot4(profile, 4, timeout_ms);
                bot4.HandleMulligan(s4, max_turns);
                gr.hand4 = SortedHandNames(s4);

                gr.bottom_differs = (gr.hand3 != gr.hand4);
                gr.mulliganed     = (static_cast<int>(gr.hand3.size()) < 7);

                gr.W33 = PlayOutWinTurn(s3, profile, 3, timeout_ms, max_turns);
                gr.W34 = PlayOutWinTurn(s3, profile, 4, timeout_ms, max_turns);
                gr.W43 = PlayOutWinTurn(s4, profile, 3, timeout_ms, max_turns);
                gr.W44 = PlayOutWinTurn(s4, profile, 4, timeout_ms, max_turns);

                gr.mainphase_differs = (gr.W34 != gr.W33);
            }
        });
    }

    for (std::thread& th : threads) { th.join(); }

    // Serial post-pass: accumulate counters and print examples in seed order.
    // Logging and tracing re-run the deterministic mulligan for each diverging game
    // rather than carrying full GameState copies through the parallel phase.
    int    bottom_diff     = 0;
    int    mainphase_diff  = 0;
    int    mulliganed      = 0;
    double sum33 = 0.0, sum34 = 0.0, sum43 = 0.0, sum44 = 0.0;
    int    examples_shown  = 0;
    int    mainphase_shown = 0;

    for (int i = 0; i < num_games; ++i)
    {
        const GameResult& gr = results[i];
        uint64_t seed = base_seed + static_cast<uint64_t>(i);

        if (gr.bottom_differs)    { ++bottom_diff; }
        if (gr.mainphase_differs) { ++mainphase_diff; }
        if (gr.mulliganed)        { ++mulliganed; }
        sum33 += gr.W33; sum34 += gr.W34; sum43 += gr.W43; sum44 += gr.W44;

        if (gr.mainphase_differs && mainphase_shown < MAX_EXAMPLES)
        {
            ++mainphase_shown;
            std::cout << "[mainphase] seed " << seed << "  W33=" << gr.W33
                      << " W34=" << gr.W34 << " (spawn pattern " << (i % 10) << ")  hand: ";
            for (const std::string& n : gr.hand3) { std::cout << n << " | "; }
            std::cout << "\n";

            if (logging || trace_divergence)
            {
                // Reconstruct the post-mulligan state for this seed (cheap + deterministic).
                GameState s3 = GoldFishRunner::SetupGame(deck, seed, i);
                GoldFishRunner::PopulateOpponentSpawns(s3, i);
                AIEngine bot3(profile, 3, timeout_ms);
                bot3.HandleMulligan(s3, max_turns);

                if (logging)
                {
                    std::string prefix = std::to_string(seed);
                    PlayOutLogged(s3, profile, 3, timeout_ms, max_turns, seed, numbering,
                                  log_dir / (prefix + "_play3.json"));
                    PlayOutLogged(s3, profile, 4, timeout_ms, max_turns, seed, numbering,
                                  log_dir / (prefix + "_play4.json"));
                    std::cout << "  -> logs: " << prefix << "_play3.json / " << prefix << "_play4.json\n";
                }
                if (trace_divergence)
                {
                    std::cerr << "\n=== T1 TRACE depth=3 (seed " << seed << ") ===\n";
                    PlayOutWinTurn(s3, profile, 3, timeout_ms, max_turns, /*trace=*/true);
                    std::cerr << "\n=== T1 TRACE depth=4 (seed " << seed << ") ===\n";
                    PlayOutWinTurn(s3, profile, 4, timeout_ms, max_turns, /*trace=*/true);
                }
            }
        }

        if (gr.bottom_differs && examples_shown < MAX_EXAMPLES)
        {
            ++examples_shown;
            std::cout << "[bottoming] seed " << seed << " (W33=" << gr.W33
                      << " W34=" << gr.W34 << " W43=" << gr.W43 << " W44=" << gr.W44 << ")\n";
            std::cout << "  bottom@3 keeps: ";
            for (const std::string& n : gr.hand3) { std::cout << n << " | "; }
            std::cout << "\n  bottom@4 keeps: ";
            for (const std::string& n : gr.hand4) { std::cout << n << " | "; }
            std::cout << "\n";

            if (logging || trace_divergence)
            {
                // Reconstruct both post-mulligan states (cheap + deterministic).
                GameState s3b = GoldFishRunner::SetupGame(deck, seed, i);
                GoldFishRunner::PopulateOpponentSpawns(s3b, i);
                AIEngine bot3b(profile, 3, timeout_ms);
                if (trace_divergence)
                {
                    std::cerr << "\n=== BOTTOMING TRACE depth=3 (seed " << seed << ") ===\n";
                    TurnSolver::SetTraceSolve(true);
                }
                bot3b.HandleMulligan(s3b, max_turns);
                TurnSolver::SetTraceSolve(false);

                GameState s4b = GoldFishRunner::SetupGame(deck, seed, i);
                GoldFishRunner::PopulateOpponentSpawns(s4b, i);
                AIEngine bot4b(profile, 4, timeout_ms);
                if (trace_divergence)
                {
                    std::cerr << "\n=== BOTTOMING TRACE depth=4 (seed " << seed << ") ===\n";
                    TurnSolver::SetTraceSolve(true);
                }
                bot4b.HandleMulligan(s4b, max_turns);
                TurnSolver::SetTraceSolve(false);

                if (logging)
                {
                    std::string prefix = std::to_string(seed);
                    PlayOutLogged(s3b, profile, 3, timeout_ms, max_turns, seed, numbering,
                                  log_dir / (prefix + "_bottom3_play3.json"));
                    PlayOutLogged(s4b, profile, 3, timeout_ms, max_turns, seed, numbering,
                                  log_dir / (prefix + "_bottom4_play3.json"));
                    std::cout << "  -> logs: " << prefix << "_bottom3_play3.json / "
                              << prefix << "_bottom4_play3.json\n";
                }
            }
        }
    }

    double n = static_cast<double>(num_games);
    std::cout << "\n=== DEPTH DIVERGENCE (" << num_games << " games, " << num_threads
              << " threads, budget " << timeout_ms << "ms, bottoming on at depth>0) ===\n";
    std::cout << "bottoming differs (d3 vs d4 kept hand): " << bottom_diff
              << " (" << (100.0 * bottom_diff / n) << "%)\n";
    std::cout << "main-phase differs (W34 != W33):        " << mainphase_diff
              << " (" << (100.0 * mainphase_diff / n) << "%)\n";
    std::cout << "mulliganed (kept < 7):                  " << mulliganed
              << " (" << (100.0 * mulliganed / n) << "%)\n";
    std::cout << "mean W33 (bottom@3 play@3): " << (sum33 / n) << "\n";
    std::cout << "mean W34 (bottom@3 play@4): " << (sum34 / n)
              << "   [main-phase effect (W34-W33): " << ((sum34 - sum33) / n) << "]\n";
    std::cout << "mean W43 (bottom@4 play@3): " << (sum43 / n)
              << "   [bottoming effect  (W43-W33): " << ((sum43 - sum33) / n) << "]\n";
    std::cout << "mean W44 (bottom@4 play@4): " << (sum44 / n)
              << "   [total             (W44-W33): " << ((sum44 - sum33) / n) << "]\n";
}

// Per-game ground-truth log: one "<game_index> <win_turn> <play_digest_hex>" line per game
// (win_turn <= 0 means no win within max_turns; the digest is GameLogger::Digest, 16 hex chars,
// a fingerprint of that game's exact decision stream). Written to <dir>/<name>.wins. These are the
// committed regression ground truth at the per-game level, so a later run can diff new logs against
// them to see EXACTLY which games changed -- in win TURN and/or in PLAY at the same win turn --
// without rebuilding the old binary. Older 2-column logs (no digest) still parse: the digest column
// is optional to every reader (regression.sh awk on $1/$2, audit read_wins on $1/$2).
static void WriteGameLog(const std::filesystem::path& dir, const std::string& name,
                         const std::vector<int>& win_turns,
                         const std::vector<uint64_t>& digests,
                         const std::vector<int>& game_indices = {})
{
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    std::ofstream out(dir / (name + ".wins"));
    char buf[17];
    for (int gi = 0; gi < static_cast<int>(win_turns.size()); ++gi)
    {
        // The GLOBAL game index when the caller supplied one, else the position. They differ only
        // for a job that is a CHUNK of a longer run or that finished short (skipped/voided games are
        // dropped), so every existing caller writes exactly the same bytes as before -- the
        // regression suite's jobs are whole runs at game_index 0 with nothing skipped.
        out << (gi < static_cast<int>(game_indices.size()) ? game_indices[gi] : gi)
            << ' ' << win_turns[gi];
        if (gi < static_cast<int>(digests.size()))
        {
            std::snprintf(buf, sizeof(buf), "%016llx", static_cast<unsigned long long>(digests[gi]));
            out << ' ' << buf;
        }
        out << '\n';
    }
    outhealth::Check(out, (dir / (name + ".wins")).string());
}

// Scenario mode: run ONE constructed board through the real AI turn engine and report the outcome.
// Unlike seed-driven goldfish, this hand-builds the battlefield/hand so a specific interaction (e.g.
// "tap a land, not the dork you want to pump and swing") can be reproduced deterministically and
// used as a regression fixture. See docs/design/scenario-harness.md / test/scenarios/*.json.
//
//   mtg --scenario <scenario.json>
//
// The JSON:
//   { "deck": "decks/X.cod",          // provider selection + profile auto-detect only (NOT shuffled in)
//     "profile": "decks/X.profile.json",         // optional; auto-detected from deck if omitted
//     "turn": 4, "on_the_play": true,            // turn to run; state runs THROUGH this turn
//     "active_life": 20, "opponent_life": 5,
//     "battlefield": [ { "name": "Birds of Paradise", "controller": 0, "tapped": false, "sick": false }, ... ],
//                                    // also: "charge_counters" / "storage_counters" /
//                                    // "spore_counters" / "quest_counters", and
//                                    // "equips": "<host card name>" to stage an ATTACHED Equipment/Aura
//                                    // "depletion_counters": N  (Remote Farm / Peat Bog)
//                                    // A TOKEN (no cards.json entry) is staged with
//                                    // { "token": true, "power": 1, "toughness": 1,
//                                    //   "subtypes": ["Saproling"], "color": "G" } -- see the
//                                    // CreateTokenOnce mirror in the staging loop.
//     "hand": [ "Aria of Flame", "Invigorate" ],
//     "graveyard": [ "Scourge of Valkas" ],       // stage cards in the graveyard (gy-reading abilities)
//     "library_filler": "Forest", "library_size": 40,   // so draws / rollouts don't run dry
//     "energy_counters": 1,          // stage {E} (Aether Hub's any-colour tap is gated on it)
//     "emblem_spell_cast_exile": 1,  // stage Venser, the Sojourner -8 emblems (a mandatory exile cast trigger each)
//     "life_gained_this_turn": 6,    // with "resume_at": life gained earlier THIS turn (Accomplished
//                                    // Alchemist's X)
//     "opponent_list": "Angels",     // the opponent's pool list by name (default "White Knights",
//                                    // which has no ETB-lifegain land); "opponent_list2" = 2HG head 2
//     "opponent_library_size": 2,    // stage the OPPONENT'S library (forces opponent_library_dealt
//                                    // on); they draw one at the end of each of OUR turns, and
//                                    // drawing from empty is a deck-out win on THAT turn
//     "depth": 5, "budget_ms": 100, "max_turns": 4,
//     "expect_win_turn": 4,          // optional: nonzero exit if the actual win turn is later (a FAIL)
//     "expect_no_win": true,         // optional: nonzero exit if the engine DID win (negative guard)
//     "expect_opponent_life": 13,    // optional: pin the exact damage a non-lethal payoff dealt
//     "expect_attached": [{"aura": "Wild Growth", "host": "Azorius Chancery"}],  // optional: an Aura
//                                    // of that name ends attached to a permanent of that name
//                                    // ("attached": false asserts it is NOT)
//     "expect_exile_contains": ["X"],  // optional: X in the exile zone (and not on the battlefield)
//     "expect_graveyard_contains": ["X"], // optional: X in OUR graveyard at the end (e.g. a cycled card)
//     "expect_exile_counts": {"X": 2}, // optional: EXACTLY 2 copies of X in exile (copies may remain in play)
//     "expect_battlefield_counts": {"X": 2}, "expect_opponent_battlefield_counts": {"Y": 0},  // optional:
//                                    // EXACTLY that many permanents named X under our / the opponent's control
//     "expect_hand_size": 3,         // optional: OUR hand size at the end
//                                    // at the end -- removal a passive opponent never notices
//     "expect_active_life": 20,      // optional: pin OUR life (incidental lifegain / pain taps) --
//                                    // the only assertion that sees a rider-only illegal cast
//     "expect_active_energy": 1,     // optional: pin OUR {E} at the end (an Aether Hub any-colour tap
//                                    // spent where a free payment existed -- invisible to every other check)
//     "validate_line": "land=X;cast=A;cast=B",   // optional: run TurnSolver::CheckLine on this board
//     "expect_verdict": "accept",    // ... and fail unless the verdict matches (default "accept").
//     "expect_reason_contains": "...", // ... and (optional) unless its reason contains this.
//                                    // Guards a line the SEARCH would not pick on its own (a
//                                    // goldfish values a do-nothing permanent at 0), which a
//                                    // win-turn assertion structurally cannot see.
//     "expect_variants": 4,          // optional: pin how many sub-decision variants a `choose`
//                                    // offers -- "choose" alone cannot see variants silently
//                                    // DEDUPED away (two same-named hosts sharing a choice string)
//     "expect_variants_all_contain": "cast: Trace",     // optional: every surviving variant's label
//                                    // must contain this. The count cannot express WHICH variants
//                                    // survived, and the dropped-cast defect changed only that --
//                                    // three variants before the fix, three after, different three.
//     "expect_combo_off": true,      // optional: HUMAN-PLAY assertion. Enumerate this board's main
//                                    // menu through TurnSolver::EnumerateMainPlans (the viewer's own
//                                    // entry point) and require a plan flagged combo_off_verified --
//                                    // i.e. the "⚡ Combo Off" button. `false` requires its ABSENCE,
//                                    // which is how a board that CANNOT win is pinned as such.
//                                    // Needs "env": {"MTG_HUMAN_PLAY": "1"}; returns without running
//                                    // the turn engine (a statement about the position).
//     "combo_off_verify": true,      // optional (default true): re-apply the flagged plan through
//                                    // TurnSolver::ApplyPlan and require OpponentHasLost -- the
//                                    // verified-finish guarantee, re-derived independently of the
//                                    // gate's own trial.
//     "log_out": "logs/play/scenario.json" }            // optional: write the per-turn trace
static int RunScenario(const std::filesystem::path& scenario_path)
{
    using json = nlohmann::json;
    std::ifstream in(scenario_path);
    if (!in) { std::cerr << "scenario: cannot open " << scenario_path << "\n"; return 2; }
    json j;
    try { in >> j; }
    catch (const std::exception& e) { std::cerr << "scenario: bad JSON: " << e.what() << "\n"; return 2; }

    // Optional per-fixture env ("env": {"MTG_X": "1"}), applied FIRST -- before any EnvOn read
    // caches its static -- so a fixture can pin the lever it guards (each scenarios.sh fixture
    // runs in its own process, so this cannot leak across fixtures). A fixture whose lever ships
    // default-off stays runnable in the sanity gate without a wrapper script.
    if (j.contains("env"))
    {
        for (const auto& [k, v] : j.at("env").items())
        { EnvPut(k.c_str(), v.get<std::string>().c_str(), /*overwrite=*/true); }
    }

    // Optional: "expect_endstep_blink_searched_frame": N -- FAIL if the end-step blink census's searched-frame bucket
    // (an in-window end-step blink decision resolved at the provider's front) exceeds N after the run. Armed here,
    // since the fixture's env is applied after the census's static installer ran.
    if (j.contains("expect_endstep_blink_searched_frame")) { TurnSolver::ArmEndStepBlinkCensusForTest(); }
    const std::string cards_json = j.value("cards_json", std::string("src/cards/data/cards.json"));
    if (std::filesystem::exists(cards_json)) { CardDatabase::Instance().LoadFromJson(cards_json); }
    else { std::cerr << "scenario: cards.json not found at " << cards_json << "\n"; return 2; }

    if (!j.contains("deck")) { std::cerr << "scenario: missing \"deck\"\n"; return 2; }
    const std::filesystem::path deck_path = j.at("deck").get<std::string>();
    Decklist deck = DeckLoader::LoadFromFile(deck_path);

    std::filesystem::path profile_path = j.value("profile", std::string(""));
    if (profile_path.empty())
    { profile_path = deck_path.parent_path() / (deck_path.stem().string() + ".profile.json"); }
    MulliganProfile profile;
    if (std::filesystem::exists(profile_path)) { profile = LoadDeckProfile(profile_path); }
    // NOTE: a scenario is a FIXED mid-game board -- it never makes a mulligan/keep decision, so
    // the exhaustive KEEP sidecar (mulligan policy only) is never consulted. Parsing it is pure
    // waste: the 11 MB Anti-Lifegain sidecar took ~67 s (60% of it nlohmann json::parse) and
    // dominated every regression run's scenario-sanity gate; skipping it drops the scenario to
    // ~0.08 s with a byte-identical result. (Mirrors the claude-play sidecar skip.) The eval +
    // value sidecars ARE consulted at search leaves, are small, and stay.
    AttachEvalSidecar(profile, profile_path);        // learned mid-game eval sidecar (search leaves)
    AttachValueSidecar(profile, profile_path);       // learned leaf value sidecar (search leaves)

    const int depth     = j.value("depth", 5);
    const int budget_ms = j.value("budget_ms", 100);
    const int turn      = j.value("turn", 4);
    const int max_turns = j.value("max_turns", turn);

    // Resolve a full Card (P/T, cost, types, keywords) from its name -- the definition's own card, the
    // same object play/cast copies onto a Permanent. Placeholder-by-name would be 0/0 with no cost.
    // Card::m_number is the engine's per-INSTANCE identity: an Equip names its Equipment and host by
    // number, an Aura its target, the free-cast bank its slot. The definition's card carries 0, so
    // building every scenario card from it gave the whole board the SAME number -- and the Equip
    // enumeration's "never equip an Equipment to itself" guard (equipment number == host number)
    // then rejected every pair, so NO equip line existed in any fixture. Hand out distinct numbers
    // in construction order (battlefield, then hand, then library) so a fixture can express one.
    int next_num = 1;
    auto make_card = [&next_num](const std::string& name) -> Card {
        const CardDefinition* d = CardDatabase::Instance().Lookup(name);
        if (!d) { throw std::runtime_error("scenario: unknown card \"" + name + "\""); }
        Card c = d->card; c.m_number = next_num++; c.RehashName(); return c;
    };

    GameState state;
    state.game_seed            = j.value("seed", 1);
    state.m_provider            = &SelectDecisionProvider(deck);
    WarnRequiredHeuristics(deck, *state.m_provider, "scenario");   // ProviderHeuristicRequired.h
    // Deck traits + shuffle salts (uses_second_main, dependency pulls, ...). Without this every
    // deck-gated mechanism reads its default inside a fixture: the main-phase filter keys on
    // state.uses_second_main and so NEVER fired in a scenario, silently testing the unfiltered
    // engine no matter what MTG_AL_PHASE/MTG_PHASE_CLASSIFY said.
    GoldFishRunner::StampDeckTraits(state, deck);
    // OUTSIDE THE GAME, same reason and the same hole one field over: without this the sideboard
    // zone is empty in every fixture, so a staged Living Wish resolves and fetches NOTHING. A
    // hand-built gap-two fixture reported win_turn 7 and was read as "the wish chain is a further
    // hop" when the wish had simply whiffed. No-op for every non-wish deck.
    GoldFishRunner::DealWishPool(state, deck);
    state.players[0].life       = j.value("active_life", 20);
    // Stage RAD COUNTERS directly (Mariposa Military Base). Same reason storage_counters /
    // charge_counters are settable: the counters arrive only from an optional land-ETB mode the
    // search normally DECLINES, so the rad mill is otherwise unreachable from a fixture -- and
    // unreachable code is untested code.
    state.players[0].rad_counters = j.value("rad_counters", 0);
    // Stage ENERGY directly (Aether Hub). Same reason rad_counters is settable: energy arrives only
    // from a land's ETB, and a fixture STAGES its battlefield rather than playing lands out, so the
    // energy-gated colour mode would otherwise be unreachable from a fixture -- and unreachable
    // code is untested code.
    state.players[0].energy_counters = j.value("energy_counters", 0);
    state.players[0].ring_level = static_cast<std::uint8_t>(std::clamp(j.value("ring_level", 0), 0, 4));
    state.players[1].ring_level = static_cast<std::uint8_t>(std::clamp(j.value("opponent_ring_level", 0), 0, 4));
    state.players[0].pending_next_turn_draws = j.value("pending_next_turn_draws", 0);
    state.players[1].pending_next_turn_draws = j.value("opponent_pending_next_turn_draws", 0);
    // Stage Venser, the Sojourner's -8 emblems ("Whenever you cast a spell, exile target permanent."). A -8 needs a
    // Venser at 8 loyalty and lands as the trailing activation of a turn, so the cast trigger is otherwise reachable
    // from a fixture only a turn later through the whole loyalty walk.
    state.players[0].emblem_spell_cast_exile = static_cast<std::uint8_t>(j.value("emblem_spell_cast_exile", 0));
    // Oath of Liliana's "a planeswalker entered under your control this turn" bit, for a mid-turn fixture.
    state.players[0].walker_entered_this_turn = j.value("walker_entered_this_turn", false);
    // Stage the turn's LAND DROP as already made ("lands_played_this_turn": 1, with "resume_at"). A
    // mid-turn frame whose drop is spent is exactly the board on which a main with nothing to cast
    // enumerates ZERO plans (the drop-open path always offers its no-land pass), so the host-appended
    // idle pass -- and every pin it carries into combat -- was unreachable from a fixture.
    state.players[0].lands_played_this_turn = j.value("lands_played_this_turn", 0);
    // Stage LIFE ALREADY GAINED this turn ("life_gained_this_turn": 6, with "resume_at"): Accomplished
    // Alchemist's X. A mid-turn frame after a Nourish resolved (AccomplishedAlchemist chunk C2b).
    state.players[0].life_gained_this_turn = j.value("life_gained_this_turn", 0);
    // Stage a FLOATING POOL ("floating_mana": {"W": 1, "G": 2, "C": 1}). A reconstructed mid-turn
    // frame was otherwise always asked with an EMPTY pool (the combo-off sweep's first listed blind
    // spot), so a construct that hinges on WHICH floating colour pays a generic pip -- claude_s6_gi5
    // T4: cast the outlet out of {W}{G}{G}{C} and keep the {C} for the first blink -- had no fixture
    // form at all. Applies to the board as authored (the enumeration / combo-off probes); a
    // win-turn probe steps into the turn through an untap, where any pool empties as in the game.
    if (j.contains("floating_mana"))
    {
        for (auto it = j["floating_mana"].begin(); it != j["floating_mana"].end(); ++it)
        {
            const std::string k = it.key();
            const int         n = it.value().get<int>();
            Color c = Color::Colorless;
            if      (k == "W") { c = Color::White; }
            else if (k == "U") { c = Color::Blue; }
            else if (k == "B") { c = Color::Black; }
            else if (k == "R") { c = Color::Red; }
            else if (k == "G") { c = Color::Green; }
            else if (k != "C")
            { std::cerr << "scenario: floating_mana key must be one of W/U/B/R/G/C: " << k << "\n"; return 2; }
            state.floating_mana.Add(c, n);
        }
    }
    state.players[1].life       = j.value("opponent_life", 20);
    // Day / night designation (CR 726; Brutal Cathar): "day" / "night" stages it, so a fixture can
    // reach the night-entry and transform paths without playing the turns that set it.
    if (j.contains("day_night"))
    {
        const std::string dn = j.at("day_night").get<std::string>();
        state.day_night = dn == "day" ? 1 : dn == "night" ? 2 : 0;
    }
    // 2HG opponent heads (core/GameSetup.h): how many opposing players share players[1]'s pool.
    // A fixture field (default unset -> env -> 1) so the second-face targeting and "each opponent"
    // scaling are reachable from a scenario -- unreachable code is untested code.
    gamesetup::t_setup.opponent_heads = j.value("opponent_heads", -1);
    // Stage the OPPONENT'S library at an arbitrary size (core/OpponentDeck.h). Same reason
    // rad_counters is settable: reaching a deck-out through real play means milling 53 cards, which
    // no fixture can do in a handful of turns -- so without this the entire deck-out path, the win
    // check and its win-turn convention would be untestable, i.e. untested. Setting it also forces
    // opponent_library_dealt on, so a fixture can exercise the path on ANY deck -- including one
    // with no way to mill at all, which is what test/scenarios/opponent_deckout.json uses.
    if (j.contains("opponent_library_size"))
    {
        const int n = j.at("opponent_library_size").get<int>();
        state.opponent_library_dealt = true;
        std::vector<Card> empty;
        state.players[1].library.assign(empty.begin(), empty.end());
        int number = opponentdeck::kNumberBase;
        for (int i = 0; i < n; ++i)
        {
            Card c;
            c.m_name = "Forest";   // contents are irrelevant to a deck-out; only the COUNT is
            c.RehashName();
            c.m_number = number++;
            state.players[1].library.push_back(c);
        }
    }
    state.active_player_index   = 0;
    state.priority_player_index = 0;
    state.turn_number           = turn - 1;   // PlayOut steps INTO `turn`
    // MID-TURN FIXTURE ("resume_at": "main1" | "main2"): the board is a frame INSIDE `turn` -- lands
    // already tapped, a pool floating, the land drop possibly used -- so the playout must start at
    // that main phase of `turn` itself (GameEngine::PlayOutFrom) rather than step into `turn`
    // through an untap and a draw that would untap the lands, empty the pool and add a card. This
    // is what lets a reference's mid-go-off frame (claude_s6_gi5 T4, ninth pick) be a fixture at
    // all. Default (absent) is the historical new-turn entry, byte-identical.
    const std::string resume_at = j.value("resume_at", std::string(""));
    if (!resume_at.empty())
    {
        if (resume_at != "main1" && resume_at != "main2")
        { std::cerr << "scenario: resume_at must be \"main1\" or \"main2\"\n"; return 2; }
        state.turn_number = turn;   // the turn already in progress
    }
    state.on_the_play           = j.value("on_the_play", true);
    state.game_seed             = j.value("seed", 1);
    // EXTRA TURNS (Emrakul): a fixture can start owing extra turns, or inside one. TurnSeq() derives
    // from turn_number + extra_turns_taken, so nothing else needs setting. Absent -> 0 / false.
    state.pending_extra_turns   = static_cast<std::uint8_t>(j.value("pending_extra_turns", 0));
    state.extra_turns_taken     = static_cast<std::uint8_t>(j.value("extra_turns_taken", 0));
    state.in_extra_turn         = j.value("in_extra_turn", false);
    // FREE TURNS (MTG_FREE_TURNS): a fixture can start inside a free turn. Absent -> 0 / false.
    state.free_turns_taken      = static_cast<std::uint8_t>(j.value("free_turns_taken", 0));
    state.in_free_turn          = j.value("in_free_turn", false);

    // The opponent's real library + opening hand, exactly as SetupGame deals them, so a fixture on
    // a milling deck models the same opponent a real game does. Must come AFTER game_seed is set --
    // the deal is seeded off it. StampDeckTraits deliberately does NOT raise
    // opponent_library_dealt (only Deal may), so without this an EDF fixture would simply get the
    // old library-less opponent. An explicit `opponent_library_size` above has already dealt one,
    // and overriding it here would throw that away, so this stands down when it fired.
    if (!state.opponent_library_dealt)
    {
        // Every deck's passive opponent plays lands from a real pool list (SetupGame).
        // "legacy_passive_opponent_lands": true keeps a fixture on the pre-2026-11-17 opponent that
        // plays no lands (SetupGame's --legacy-passive-opponent-lands; the fixture's own battlefield
        // list is the opponent's whole board) -- for a fixture whose point is an EMPTY opposing board.
        const bool legacy = j.value("legacy_passive_opponent_lands", false);
        const bool touches = GoldFishRunner::DeckTouchesOpponentZones(deck);
        const bool diverse = GoldFishRunner::DeckUsesDiverseOpponentPool(deck);
        // THE FIXTURE'S OPPONENT LIST IS NAMED, NOT SEED-PICKED ("opponent_list", 2HG's second head
        // "opponent_list2"; DeckSpec names from core/OpponentDeckPool.h). A seed-picked list made the
        // fixture's `seed` silently choose its opponent: 594 of 596 fixtures use seed 1, i.e. Angels,
        // and once the opponent's land entry rules went in (Seraph Sanctuary's ETB gain 1) 92 fixtures
        // built on "the opponent's life only moves when we move it" were off by one life per Sanctuary.
        // The default is White Knights: the same 23-land shape as Angels (Plains + 4 Remote Farm) with
        // no ETB-lifegain land. A fixture that WANTS the opponent's lifegain names a list holding one
        // (Angels: Seraph Sanctuary; Landfall: Radiant Fountain). The seed still drives the shuffles.
        static const char* kScenarioOpponentList = "White Knights";
        const std::string list1 = j.value("opponent_list", std::string(kScenarioOpponentList));
        const std::string list2 = j.value("opponent_list2", std::string(""));
        const int slot1 = opponentdeck::SlotOfList(list1);
        const int slot2 = list2.empty() ? -1 : opponentdeck::SlotOfList(list2);
        if (slot1 < 0 || (!list2.empty() && slot2 < 0))
        {
            std::cerr << "scenario: unknown opponent_list \"" << (slot1 < 0 ? list1 : list2)
                      << "\" (names: core/OpponentDeckPool.h)\n";
            return 2;
        }
        opponentdeck::Deal(state, legacy ? touches : true, state.game_seed,
                           legacy ? diverse : true, legacy ? 1 : gamesetup::OpponentHeads(),
                           slot1, slot2);
        if (legacy) { state.opponent_plays_lands = false; }
        freeturn::ApplyOpeningHurdles(state);   // MTG_FREE_TURNS only (SetupGame's twin)
    }
    state.opponent_library_read = GoldFishRunner::DeckTouchesOpponentZones(deck)
        || GoldFishRunner::DeckUsesDiverseOpponentPool(deck);

    try
    {
        for (const auto& e : j.value("battlefield", json::array()))
        {
            Permanent p;
            // A TOKEN on the battlefield ("token": true). Tokens have no cards.json entry, so
            // make_card cannot build one -- which meant a token board was simply INEXPRESSIBLE as a
            // fixture. That is not a cosmetic gap: Fungus is a Saproling-token deck whose whole
            // engine (Utopia Mycon's "Sacrifice a Saproling: add one mana", Psychotrope's sac-draw,
            // Mycoloth's devour fodder) reads permanents that can only be tokens, so NO fixture
            // could state its real board. Fields mirror CreateTokenOnce exactly -- same generated
            // name, same is_token flag, same numbering space -- so a staged token and a created one
            // are indistinguishable to every predicate that reads them.
            if (e.value("token", false))
            {
                const int         tp   = e.value("power", 1);
                const int         tt   = e.value("toughness", 1);
                const auto        subs = e.value("subtypes", std::vector<std::string>{});
                const std::string col  = e.value("color", std::string());
                std::string tn = std::to_string(tp) + "/" + std::to_string(tt);
                if (!subs.empty()) { tn += " " + subs[0]; }
                tn += " Token";
                // A token the card NAMES (Koma's Coil): "token_name" stages it exactly as BuildTokenProto names it.
                const std::string named = e.value("token_name", std::string());
                if (!named.empty()) { tn = named; }
                p.card.m_name = tn;
                p.card.RehashName();
                p.card.AddType(CardType::Creature);
                p.card.m_subtypes  = subs;
                p.card.m_power     = tp;
                p.card.m_toughness = tt;
                p.card.m_number    = state.next_token_number++;
                if (!col.empty())
                {
                    const Color c = CharToColor(col);
                    p.card.AddColor(c);
                }
                p.is_token = true;
                // As CreateTokenOnce stamps a real token: a name the card DB does not know is def_absent (every Bird /
                // Beast / Saproling token). Without it a staged token passed predicates a real one fails (the Venser
                // +2 token-target fixture, Stage 5d sweep seed 99101).
                p.def_absent = CardDatabase::Instance().LookupCached(p.card) == nullptr;
            }
            else { p.card = make_card(e.at("name").get<std::string>()); }
            p.controller_index  = e.value("controller", 0);
            // "owner" (Donate cluster): a permanent one player owns and the other controls (a donated Illusions of
            // Grandeur, an exchanged spawn). Default = the controller, so every existing fixture is unchanged.
            p.owner_index       = e.value("owner", p.controller_index);
            p.age_counters      = e.value("age_counters", 0);   // cumulative upkeep (Illusions of Grandeur)
            p.tapped            = e.value("tapped", false);
            p.ring_bearer = e.value("ring_bearer", false);
            p.ring_bearer_controller = p.ring_bearer ? p.controller_index : -1;
            p.ring_blocker_sacrifice_pending = e.value("ring_blocker_sacrifice_pending", false);
            p.entered_this_turn = e.value("sick", false);   // false => can attack (not summoning sick)
            // Optional counters so a scenario can stage a CHARGED storage land (Mercadian Bazaar /
            // Dwarven Hold: storage_counters) or a primed Aether Vial (charge_counters).
            p.storage_counters  = e.value("storage_counters", 0);
            p.charge_counters   = e.value("charge_counters", 0);
            // Spore / quest counters. The --scenario builder constructs a PARTIAL GameState and has
            // silently dropped a field three times before, each time making a fixture that looked
            // valid but started from the wrong board -- so a new counter kind gets staged here at
            // the same time it is added to Permanent, not when someone first needs a fixture.
            p.spore_counters    = e.value("spore_counters", 0);
            // The --scenario loader has silently dropped a new Permanent field three times;
            // see the partial-GameState note. Added with the field, not after.
            p.fade_counters     = e.value("fade_counters", 0);
            p.time_counters     = e.value("time_counters", 0);   // vanishing (Keldon Marauders)
            p.created_by_number = e.value("created_by_number", 0);
            p.quest_counters    = e.value("quest_counters", 0);
            // +1/+1 counters (Walking Ballista's X / pinger fixtures) and Heliod's until-EOT lifelink grant,
            // staged with the features that read them (LifegainHeliodCombo, 2026-10-27).
            if (const int pc = e.value("plus_counters", 0); pc > 0) { p.counters.Add(Counter::Type::PlusOnePlusOne, pc); }
            if (const int lc = e.value("luck_counters", 0); lc > 0) { p.counters.Add(Counter::Type::Luck, lc); }
            if (const int dv = e.value("divinity_counters", 0); dv > 0) { p.counters.Add(Counter::Type::Divinity, dv); }   // Myojin
            p.temp_lifelink     = e.value("temp_lifelink", false);
            p.temp_vigilance    = e.value("temp_vigilance", false);   // End-Raze until-EOT grant (Boars I3a)
            p.temp_attack_despite_defender = e.value("temp_attack_despite_defender", false);   // Assault Formation
            p.temp_lost_defender = e.value("temp_lost_defender", false);   // Grozoth's {4} self-unlock
            p.temp_power_bonus  = e.value("temp_power", 0);   // an until-EOT pump already resolved (Westvale fixture, Clerics E)
            p.sac_at_end_step   = e.value("sac_at_end_step", false);   // a delayed "sacrifice it at end step" (Westvale fixture)
            p.hone_counters     = e.value("hone_counters", 0);
            p.oil_counters      = e.value("oil_counters", 0);   // Migloz (Beasts E)
            // A staged planeswalker's loyalty (Permanent::loyalty is the source of truth; the Loyalty counter
            // mirrors it for the viewer). Only when the fixture names it, so every existing fixture is unchanged.
            if (e.contains("loyalty"))
            {
                p.loyalty = e.at("loyalty").get<int>();
                p.counters.Add(Counter::Type::Loyalty, p.loyalty);
            }
            // Depletion counters (Remote Farm / Peat Bog), which the land drop stamps on entry and a
            // staged permanent never gets -- without them a depletion land reads as already spent.
            if (const int dc = e.value("depletion_counters", 0); dc > 0)
            {
                Counter dep;
                dep.type  = Counter::Type::Depletion;
                dep.count = dc;
                p.counters.Add(dep);
            }
            // "As this enters, choose a color" (Coldsteel Heart). A permanent STAGED directly onto
            // the battlefield never ran the as-enters replacement (FireOwnEtbTriggers fires only on
            // a real entry), so without this it would sit at chosen_color = -1 and silently fall
            // back to its full five-colour menu -- the exact over-permissive model the param
            // replaced, reappearing in every fixture. So: an explicit "color" pins it (which is what
            // lets a scenario TEST the lock), and otherwise the provider's heuristic supplies the
            // same pick a played Heart would have made.
            if (const CardDefinition* pd = CardDatabase::Instance().LookupCached(p.card))
            {
                // Rick's chosen keyword pair: an explicit "keywords" list pins it (e.g.
                // ["Vigilance","Lifelink"]); otherwise the provider's pick, as a played Rick makes.
                // Stuffy Doll's chosen player: an explicit "chosen_player" ("opponent" / "you") pins it;
                // otherwise the opponent -- the pick a played Doll makes under the design-4.6 fold.
                // Serra's Emissary's chosen card type (Wild Pair B4): an explicit "chosen_card_type" ("land",
                // "creature", ...) pins it; otherwise Land -- the provider's front for the list that holds it.
                if (pd->params.etb_choose_card_type_protection)
                {
                    const int ct = CardTypeFromName(e.value("chosen_card_type", std::string("land")));
                    p.SetChosenCardType(ct >= 0 ? ct : static_cast<int>(CardType::Land));
                }
                // "Enchant player" Curse: "enchanted_player" (0 = players[0], 1 = players[1] / 2HG head 1, 2 = 2HG
                // head 2) pins whom it enchants; absent = the controller's opponent (what a cast Curse defaults to).
                if (pd->params.enchant_player)
                {
                    const int ep = e.value("enchanted_player", 1 - p.controller_index);
                    if (ep < 0 || ep > 2) { throw std::runtime_error("scenario: enchanted_player must be 0, 1 or 2"); }
                    p.enchanted_player = static_cast<int8_t>(ep);
                }
                else if (e.contains("enchanted_player"))
                { throw std::runtime_error("scenario: \"enchanted_player\" on " + p.card.m_name.str()
                                           + ", which is not an enchant_player Curse"); }
                // Metallic Mimic / Adaptive Automaton: the creature type named as it entered ("chosen_type": "Kithkin").
                if (e.contains("chosen_type") && ChoosesCreatureTypeOnEnter(pd->params))
                {
                    const std::string ct = e.at("chosen_type").get<std::string>();
                    p.chosen_subtype_id = SubtypeRegistry::Instance().Id(ct);
                    if (pd->params.chosen_type_added_to_self && !CardHasSubtype(p.card, ct))
                    { p.card.m_subtypes.push_back(ct); }
                }
                // Figure of Destiny's level, which lasts: "figure_form" 2 or 4 stages what PermAbilityMode::FigureTwo /
                // FigureFour leave on the permanent.
                if (const int form = e.value("figure_form", 0);
                    (form == 2 || form == 4) && pd->params.figure_two_cost.has_value())
                {
                    p.card.m_power = form;
                    p.card.m_toughness = form;
                    p.card.m_subtypes.clear();
                    p.card.m_subtypes.push_back("Kithkin");
                    p.card.m_subtypes.push_back("Spirit");
                    if (form == 4) { p.card.m_subtypes.push_back("Warrior"); }
                }
                if (pd->params.etb_choose_player)
                {
                    const std::string cp = e.value("chosen_player", std::string("opponent"));
                    p.chosen_player = static_cast<int8_t>(cp == "you" ? p.controller_index
                                                                      : 1 - p.controller_index);
                }
                if (pd->params.etb_choose_keyword_count > 0)
                {
                    if (e.contains("keywords"))
                    {
                        std::uint8_t m = 0;
                        for (const auto& kw : e.at("keywords"))
                        { m = static_cast<std::uint8_t>(m | ChosenKeywordBit(kw.get<std::string>())); }
                        p.chosen_keyword_mask = m;
                    }
                    else
                    {
                        p.chosen_keyword_mask = ResolveProvider(state)
                                                    .EtbChosenKeywords(state, p.controller_index, *pd);
                    }
                }
                if (pd->params.etb_choose_color)
                {
                    if (e.contains("color"))
                    { p.chosen_color = static_cast<int8_t>(CharToColor(e.at("color").get<std::string>())); }
                    else
                    {
                        const int pick = ResolveProvider(state)
                                             .EtbChosenColor(state, p.controller_index, *pd);
                        if (pick >= 0) { p.chosen_color = static_cast<int8_t>(pick); }
                    }
                }
            }
            state.battlefield.push_back(p);
        }
        // Optional ATTACHMENT ("equips": "<host card name>" on an Equipment / Aura entry), resolved
        // after the whole battlefield exists so it can name a host listed later. Same reason
        // charge_counters is settable: an ATTACHED equipment is a state no self-driving sweep
        // reliably reaches, and abilities that read the host (Umezawa's Jitte's "equipped creature
        // gets +2/+2") are unreachable without it. First permanent of that name wins; an unmatched
        // name is a hard scenario error rather than a silently unattached fixture.
        {
            const auto& bf_spec = j.value("battlefield", json::array());
            for (std::size_t i = 0; i < bf_spec.size() && i < state.battlefield.size(); ++i)
            {
                const std::string host = bf_spec[i].value("equips", std::string());
                if (host.empty()) { continue; }
                int host_num = 0;
                for (const Permanent& h : state.battlefield)
                { if (h.card.m_name.str() == host) { host_num = h.card.m_number; break; } }
                if (host_num == 0)
                { std::cerr << "scenario: \"equips\" names no permanent: " << host << "\n"; return 2; }
                const CardDefinition* ed =
                    CardDatabase::Instance().Lookup(state.battlefield[i].card.m_name.str());
                if (ed && ed->params.is_aura) { state.battlefield[i].aura_attached_to = host_num; }
                else                          { state.battlefield[i].equipped_to      = host_num; }
            }
            // Optional SOULBOND pair ("paired_with": "<partner card name>" on the soulbond creature's entry --
            // Galvanic Alchemist, AccomplishedAlchemist 2026-10-20): stored on the holder exactly as the ETB
            // pairing stores it (Permanent::paired_with); an unmatched name is a hard scenario error.
            for (std::size_t i = 0; i < bf_spec.size() && i < state.battlefield.size(); ++i)
            {
                const std::string partner = bf_spec[i].value("paired_with", std::string());
                if (partner.empty()) { continue; }
                int pn = 0;
                for (const Permanent& h : state.battlefield)
                { if (h.card.m_name.str() == partner && &h != &state.battlefield[i]) { pn = h.card.m_number; break; } }
                if (pn == 0)
                { std::cerr << "scenario: \"paired_with\" names no permanent: " << partner << "\n"; return 2; }
                state.battlefield[i].paired_with = pn;
            }
            // The fixture wrote equipped_to directly (not through ApplyEquip), so derive a reconfigure
            // piece's creature-ness from it here (Lizard Blades -- CR 702.151b).
            RefreshReconfigureCreatures(state);
            // ...and a devotion-gated God's creature-ness (Heliod, Sun-Crowned, CR 700.5): staged boards
            // never pass a battlefield-membership chokepoint, so a "resume_at" fixture would otherwise
            // keep the printed Enchantment Creature a 5/5 attacker at devotion 1 (turn-start fixtures
            // were already refreshed by the untap resync). Param-gated inside: no other staged card moves.
            RefreshDevotionCreatures(state);
            // ...and the Enchanted Evening / Opalescence type statics, for the same reason (a staged board passes
            // no chokepoint). Retypes only; the first SBA checkpoint of the run kills any 0/0 it makes.
            RefreshTypeStatics(state);
        }
        for (const auto& hc : j.value("hand", json::array()))
        { state.players[0].hand.push_back(make_card(hc.get<std::string>())); }
        // A "resume_at" frame skips the untap step, which is what seeds the static extra land drops (Exploration,
        // Fastbond: StaticExtraLandDrops) -- so seed them here from the staged board, as the untap step would have.
        // Without resume_at the untap step does it. 0 for every fixture with no drop-maker on the battlefield.
        if (!resume_at.empty())
        { state.players[0].bonus_land_drops_this_turn = StaticExtraLandDrops(state, 0); }

        // Optional exact top-of-library ("library_top": ["A","B",...] -- index 0 drawn first), so a
        // fixture can pin the draw sequence the interaction under test depends on (a kill turn that
        // needs a land on exactly turn N). Filler follows below it.
        if (j.contains("library_top"))
        {
            for (const auto& tc : j["library_top"])
            { state.players[0].library.push_back(make_card(tc.get<std::string>())); }
        }
        // Filler library so the draw step and lookahead rollouts have cards to draw. Lands by default
        // => the drawn cards are inert and don't perturb the interaction under test.
        const std::string filler = j.value("library_filler", std::string("Forest"));
        const int lib = j.value("library_size", 40);
        for (int i = 0; i < lib; ++i) { state.players[0].library.push_back(make_card(filler)); }
        // Optional GRAVEYARD ("graveyard": [names...]). Needed to fixture any ability that READS the
        // graveyard (Haven of the Spirit Dragon's sac-to-rebuy, Deathrite's exile modes): in a
        // goldfish those zones fill only by cleanup discard, so a seed-driven run reaches the state
        // far too rarely to regression-guard it.
        for (const auto& gc : j.value("graveyard", json::array()))
        { state.players[0].graveyard.push_back(make_card(gc.get<std::string>())); }
        // Optional named library cards ("library": [names...]), appended AFTER the filler -- i.e.
        // at the BOTTOM, below any top-N look window -- so a fixture can stage a card that is
        // reachable by a full-library search (a tutor) but NOT by a top-of-library peek. (The
        // tutor-top reset fixture needs exactly that: Craterhoof findable by Worldly Tutor, absent
        // from Turntimber's blind top-7.)
        for (const auto& lc : j.value("library", json::array()))
        { state.players[0].library.push_back(make_card(lc.get<std::string>())); }
    }
    catch (const std::exception& e) { std::cerr << e.what() << "\n"; return 2; }

    GoldFishRunner::StampReachableOpponentRules(state, deck);

    // Optional LINE assertion: reconcile a hand-assembled main-phase line against the model on this
    // exact board (TurnSolver::CheckLine -- the same path the play viewer and --validate-line use).
    // This is the only way to regression-guard a line the SEARCH will not choose on its own: against
    // a passive goldfish an extra do-nothing permanent is worth nothing, so a fixture asserting only
    // a win turn cannot tell "the line is legal and offered" from "the line does not exist". Issue 6
    // (the hasted-dork mana unlock) is exactly that shape. Runs on the board as authored -- no untap
    // or draw step -- which is what makes it a deterministic statement about THIS position.
    // Optional MENU assertion ("expect_menu": [{"summary_contains": "...", "count": N}, ...]): the main-phase menu
    // the viewer / --claude-play would SHOW on this board (WriteDecisionJson, incl. its display folds), counted by
    // summary substring. Guards menu-display collapses, which no line verdict can see (a hidden twin row still
    // matches every line). Optional per entry: "fetch_target" (exact) narrows the rows counted. Runs on the board
    // as authored, like validate_line, and returns.
    // Test the same owned upkeep menu and JSON writer the interactive hook uses.
    if (j.contains("expect_attack_defender_menu"))
    {
        GameState view = state;
        view.phase = Phase::Combat; view.step = Step::DeclareAttackers;
        view.turn_number = turn; view.triad_rules_observable = true;
        view.opponent2_slot = 0;
        std::vector<int> attackers;
        for (std::size_t k = 0; k < view.battlefield.size(); ++k)
        {
            const auto& p = view.battlefield[k];
            if (p.controller_index == view.active_player_index && p.card.IsCreature())
            { attackers.push_back(static_cast<int>(k)); }
        }
        const auto declaration = DefaultAttackDefenderDeclaration(view,view.active_player_index,attackers);
        if (!declaration) { throw std::runtime_error("invalid scenario attacker declaration"); }
        json emitted = json::array();
        int ordinal = 0;
        for (const auto& attacker : *declaration)
        {
            std::ostringstream out;
            WriteAttackDefenderDecisionJson(out,view,attacker.attacker_number,{1,2},ordinal++);
            const auto text = out.str();
            emitted.push_back(json::parse(text.substr(text.find('{'),text.rfind('}')-text.find('{')+1)));
        }
        if (emitted.size() != j.at("expect_attack_defender_menu").get<std::size_t>())
        { std::cerr << "scenario: FAIL attack defender menu count\n"; return 1; }
        std::cout << emitted.dump() << "\nscenario: PASS (attack defender menu)\n";
        return 0;
    }
    if (j.contains("expect_upkeep_menu"))
    {
        GameState view = state;
        view.turn_number = turn;
        view.phase = Phase::Beginning; view.step = Step::Upkeep;
        if (j.value("upkeep_menu_window", std::string("upkeep")) == "cleanup")
        { view.phase = Phase::Ending; view.step = Step::Cleanup; view.triad_rules_observable = true; }
        if (j.contains("upkeep_menu_spell"))
        {
            const auto& pending = j.at("upkeep_menu_spell");
            const auto* def = CardDatabase::Instance().Lookup(pending.at("name").get<std::string>());
            if (!def) { throw std::runtime_error("unknown pending upkeep-menu spell"); }
            StackEntry entry; entry.source = def->card;
            entry.source.m_number = pending.at("number").get<int>();
            entry.controller_index = view.active_player_index;
            view.stack.push_back(std::move(entry));
            view.triad_rules_observable = true;
        }
        if (j.value("upkeep_menu_window", std::string("upkeep")) == "attack")
        {
            view.phase = Phase::Combat; view.step = Step::DeclareAttackers;
            view.triad_rules_observable = true;
            std::vector<int> attackers;
            for (std::size_t i = 0; i != view.battlefield.size(); ++i)
            { if (view.battlefield[i].controller_index == view.active_player_index
                    && view.battlefield[i].card.IsCreature()) { attackers.push_back(static_cast<int>(i)); } }
            const auto declaration = DefaultAttackDefenderDeclaration(view,view.active_player_index,attackers);
            const auto captured = declaration ? CaptureDeclaredAttackTriggers(view,view.active_player_index,attackers,*declaration)
                                              : std::nullopt;
            if (!captured || !OpenDeclaredAttackPriority(view,view.active_player_index,attackers,*captured))
            { throw std::runtime_error("invalid attack-menu declaration"); }
            if (j.value("attack_menu_resolved",false))
            { view.waiting_declared_attack_triggers.clear(); } // writer-only already-resolved open-window seam
        }
        auto choices = CollectUpkeepResponses(view);
        // The viewer's menu: under human play only the entries the real step can announce (HumanPriorityOffer).
        if (HumanPlayActive())
        { choices = HumanPriorityOffer(view, std::move(choices), UpkeepResponseScript::Control::Explicit); }
        std::ostringstream emitted;
        WriteUpkeepPriorityDecisionJson(emitted, view, choices, 0);
        const std::string text = emitted.str();
        const auto first = text.find('{'), last = text.rfind('}');
        const json decision = json::parse(text.substr(first, last - first + 1));
        const auto& options = decision.at("options");
        for (const auto& expected : j.at("expect_upkeep_menu"))
        {
            const std::string kind = expected.at("kind").get<std::string>();
            const auto count = std::count_if(options.begin(), options.end(), [&](const auto& option)
            { return option.at("kind") == kind; });
            if (count != expected.at("count").get<int>())
            { std::cerr << "scenario: FAIL upkeep menu count for " << kind << "\n"; return 1; }
        }
        std::cout << text << "\nscenario: PASS (upkeep menu)\n";
        return 0;
    }
    if (j.contains("expect_menu"))
    {
        GameState s = state;
        s.turn_number = turn;
        const std::vector<TurnSolver::Plan> menu = TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/true);
        std::ostringstream ms;
        WriteDecisionJson(ms, s, menu, /*is_pre_combat=*/true, 0, 0);
        const std::string txt = ms.str();
        const std::size_t a = txt.find('{'), b = txt.rfind('}');
        json dj;
        try { dj = json::parse(txt.substr(a, b - a + 1)); }
        catch (const std::exception& e) { std::cout << "scenario: FAIL menu JSON did not parse: " << e.what() << "\n"; return 1; }
        const json rows = dj.value("plans", json::array());
        std::cout << "scenario: menu rows=" << rows.size() << " plans=" << menu.size() << "\n";
        bool ok = true;
        for (const auto& want : j.at("expect_menu"))
        {
            const std::string sub = want.value("summary_contains", std::string());
            const bool has_ft = want.contains("fetch_target");
            const std::string ft = has_ft ? want.at("fetch_target").get<std::string>() : std::string();
            int n = 0;
            for (const auto& r : rows)
            {
                if (r.value("summary", std::string()).find(sub) == std::string::npos) { continue; }
                if (has_ft && (!r.contains("fetch_target") || !r.at("fetch_target").is_string()
                               || r.at("fetch_target").get<std::string>() != ft)) { continue; }
                ++n;
            }
            const int want_n = want.value("count", -1);
            std::cout << "scenario:   rows with \"" << sub << "\"" << (has_ft ? " fetch_target=" + ft : std::string())
                      << ": " << n << " (want " << want_n << ")\n";
            if (n != want_n) { ok = false; }
        }
        if (!ok)
        {
            for (const auto& r : rows)
            { std::cout << "scenario:   row " << r.value("index", -1) << " " << r.value("summary", std::string()) << "\n"; }
            std::cout << "scenario: FAIL menu counts\n";
            return 1;
        }
        std::cout << "scenario: PASS (menu)\n";
        return 0;
    }
    if (j.contains("validate_line"))
    {
        GameState s = state;
        s.turn_number = turn;                 // the main phase OF `turn`, not the step into it
        TurnSolver::LineSpec  spec = ParseLineSpec(j.at("validate_line").get<std::string>());
        // A `seq=` line is previewed against ONE enumerated menu (its plan indices must name the plans
        // the preview applies); every other line keeps CheckLine's own enumeration, as always.
        // Under human play EVERY line is previewed (ValidateHumanSequence: a one-step line too, Q37), against that
        // same menu -- CheckLine's own enumeration is this same EnumerateMainPlans call.
        const bool preview = !spec.sequence.empty() || HumanPlayActive();
        std::vector<TurnSolver::Plan> vmenu;
        if (preview) { vmenu = TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/true); }
        TurnSolver::LineCheck chk  = !preview
            ? TurnSolver::CheckLine(s, /*is_pre_combat=*/true, spec)
            : TurnSolver::CheckLine(s, /*is_pre_combat=*/true, spec, &vmenu);
        if (preview) { ValidateHumanSequence(s, /*is_pre=*/true, spec, vmenu, chk); }
        using Vd = TurnSolver::LineCheck::Verdict;
        const char* got =
            chk.verdict == Vd::Accept             ? "accept" :
            chk.verdict == Vd::Choose             ? "choose" :
            chk.verdict == Vd::LegalNotEnumerated ? "legal_not_enumerated" :
            chk.verdict == Vd::Unsupported        ? "unsupported" :
                                                    "illegal";
        const std::string want = j.value("expect_verdict", std::string("accept"));
        const std::string want_reason = j.value("expect_reason_contains", std::string());
        std::cout << "scenario: validate_line verdict=" << got
                  << " variants=" << chk.variants.size()
                  << (chk.reason.empty() ? "" : (" reason=\"" + chk.reason + "\"")) << "\n";
        for (const TurnSolver::LineVariant& lv : chk.variants)
        { std::cout << "scenario:   variant " << lv.plan_index << " " << lv.label << "\n"; }
        if (chk.verdict == Vd::Accept) { std::cout << "scenario:   matched_summary " << chk.matched_summary << "\n"; }
        if (want != got)
        {
            std::cout << "scenario: FAIL expected line verdict " << want << ", got " << got << "\n";
            return 1;
        }
        // Optional REASON assertion ("expect_reason_contains"): the verdict's reason names the cause.
        if (!want_reason.empty() && chk.reason.find(want_reason) == std::string::npos)
        {
            std::cout << "scenario: FAIL the verdict's reason does not contain \"" << want_reason << "\"\n";
            return 1;
        }
        // Optional COUNT assertion. `choose` alone cannot tell "every sub-decision variant survived"
        // from "some were silently deduped away" -- and a same-name collapse (two creatures with one
        // name sharing a sub-decision choice string) is exactly the second shape, so a fixture that
        // exists to pin it has to say how many it expects.
        if (j.contains("expect_variants"))
        {
            const int want_n = j.at("expect_variants").get<int>();
            if (want_n != static_cast<int>(chk.variants.size()))
            {
                std::cout << "scenario: FAIL expected " << want_n << " line variants, got "
                          << chk.variants.size() << "\n";
                return 1;
            }
        }
        // Optional CONTENT assertion: every surviving variant's label must contain this substring.
        // A count alone cannot express "the variants that survived are the RIGHT ones" -- and that
        // is exactly the shape of the dropped-cast defect, where the human's line matched three
        // variants both before and after the fix and only WHICH three changed. Asserting the count
        // there would have passed on the broken engine.
        if (j.contains("expect_variants_all_contain"))
        {
            const std::string need = j.at("expect_variants_all_contain").get<std::string>();
            for (const TurnSolver::LineVariant& lv : chk.variants)
            {
                if (lv.label.find(need) == std::string::npos)
                {
                    std::cout << "scenario: FAIL variant " << lv.plan_index
                              << " does not contain \"" << need << "\": " << lv.label << "\n";
                    return 1;
                }
            }
        }
        // Optional HISTORY assertion: an accepted line's matched_summary (the viewer's history entry) equals
        // this exactly -- the order the commit plays (Morph, USER 2026-11-13: "It worked, but the history still
        // shows the other order for some reason.").
        if (j.contains("expect_matched_summary"))
        {
            const std::string need = j.at("expect_matched_summary").get<std::string>();
            if (chk.matched_summary != need)
            {
                std::cout << "scenario: FAIL matched_summary \"" << chk.matched_summary << "\" != \"" << need << "\"\n";
                return 1;
            }
        }
        std::cout << "scenario: PASS (line " << got << ")\n";
    }

    // Optional COMBO OFF assertion -- does the viewer's gold "⚡ Combo Off" button appear on THIS
    // board, and does the plan behind it really win when applied?
    //
    // A win-turn fixture structurally cannot answer either question: the button is a HUMAN-PLAY menu
    // entry (EnumerateMainPlans' `HumanPlayActive() && MTG_COMBO_OFF` gate), and the autonomous
    // engine a scenario otherwise runs never sets that flag, so it enumerates a different menu and
    // reaches its kill by its own route. The fixture must therefore call the same entry point the
    // viewer calls, on the board as authored -- no untap, no draw step -- exactly as `validate_line`
    // does for CheckLine. Set `"env": {"MTG_HUMAN_PLAY": "1"}` in the fixture (applied above, before
    // any EnvOn static caches).
    //
    // THE SECOND HALF IS THE POINT. `expect_combo_off: true` alone would pass on a button that lies,
    // which is the exact regression this deck has already shipped once (seed 7: "COMBO OFF: wins this
    // turn", ten blinks, opponent still on 20). So the flagged plan is re-APPLIED here on a fresh
    // copy through the public `ApplyPlan` -- the canonical execution order the viewer's commit runs,
    // NOT the gate's own internal trial -- and the opponent must actually have lost. An independent
    // re-derivation of the promise, not a re-read of the flag that made it.
    if (j.contains("expect_combo_off"))
    {
        // This path evaluates expect_history_contains only (see below); a lacks key would be skipped.
        if (j.contains("expect_history_lacks"))
        {
            std::cerr << "scenario: \"expect_history_lacks\" is not evaluated on the expect_combo_off path\n";
            return 2;
        }
        const bool want = j.at("expect_combo_off").get<bool>();
        GameState s = state;
        s.turn_number = turn;
        std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/true);
        int found = -1;
        for (int i = 0; i < static_cast<int>(plans.size()); ++i)
        { if (plans[i].combo_off_offered || plans[i].combo_off_verified) { found = i; break; } }
        std::cout << "scenario: combo_off plans=" << plans.size()
                  << " offered=" << (found >= 0 ? 1 : 0)
                  << " verified=" << (found >= 0 && plans[found].combo_off_verified ? 1 : 0)
                  << (found >= 0 && !plans[found].combo_off_rule.empty()
                          ? (" rule=" + plans[found].combo_off_rule) : std::string())
                  << (found >= 0 ? (" summary=\"" + SummarizePlan(plans[found], s) + "\"")
                                 : std::string())
                  << "\n";
        // WAS THE RULE TABLE EVEN ASKED? -- a REPORT, never an assertion, and the one thing the
        // line above cannot say. `EnumerateMainPlans` consults `ComboOffPossible` only behind its
        // own precondition (`best_any >= 0`: some enumerated plan carries an `ActivateBlink` with
        // `chosen_x > 3`), so `offered=0` conflates two opposite findings -- the table looked at
        // this board and DECLINED, versus the table was never consulted because no candidate
        // carried a go-off at all. Those need opposite repairs: the first is a rule to widen, the
        // second is upstream of the rule entirely (the loop is not assembled on the battlefield
        // yet and the winning line has to CAST a piece first, which no single plan expresses).
        //
        // Session 27 measured that distinction on the sweep's autonomous population and it is the
        // whole of it: 11 of 12 "missed fires" are never-consulted, and on 10 of those 11 the rule
        // would have FIRED had it been asked. Printing it makes the sweep able to say so instead
        // of counting them all as rule defects.
        if (j.value("combo_off_rule_probe", false))
        {
            // The precondition, recomputed here exactly as EnumerateMainPlans computes it, so
            // "consulted" is the engine's own answer and not an inference from `offered`.
            int best_k = 0;
            for (const TurnSolver::Plan& p : plans)
            {
                for (const Action& a : p.actions)
                {
                    if (a.kind == Action::Kind::ActivateBlink && a.chosen_x > 3)
                    { best_k = std::max(best_k, a.chosen_x); }
                }
            }
            std::string probe_rule;
            const bool rule_says = ResolveProvider(s).ComboOffPossible(
                s, s.active_player_index, &probe_rule);
            std::cout << "scenario: combo_off_rule_probe says=" << (rule_says ? 1 : 0)
                      << " rule=" << (probe_rule.empty() ? "-" : probe_rule)
                      << " consulted=" << (best_k > 0 ? 1 : 0)
                      << " goff_k=" << best_k << "\n";
        }
        if (want != (found >= 0))
        {
            // The menu itself, because "offered=0" alone cannot tell the three ways to get there
            // apart -- no go-off COUNT was sized (no plan carries a big blink), a count was sized
            // but no STANDALONE plan carries it, or the trial apply ran and did not win. The first
            // two are visible in these summaries; the third is not, and is what
            // MTG_COMBO_OFF_PROJECT=0 plus a re-run distinguishes.
            for (int i = 0; i < static_cast<int>(plans.size()) && i < 40; ++i)
            { std::cout << "scenario:   plan " << i << " " << SummarizePlan(plans[i], s) << "\n"; }
            std::cout << "scenario: FAIL expected combo_off " << (want ? "OFFERED" : "ABSENT")
                      << ", got " << (found >= 0 ? "OFFERED" : "ABSENT") << "\n";
            return 1;
        }
        if (found >= 0 && j.value("combo_off_verify", true))
        {
            GameState c = s;
            // The button's own apply path: the finish gates open (ComboOffFinishScope) and the
            // choosers nulled (ComboOffApplyPause), exactly as AIEngine does on a click.
            //
            // ...AND THE EVENT SINK IS BOUND, because "did it win" is only half of what the user
            // asks of this button. USER, 2026-09-10: *"Combo Off needs to list exactly how we
            // reached the win. It should not list 'Combo Off' in the history except potentially to
            // show when the user clicked it."* The history the viewer renders IS this event list,
            // so a fixture that never binds the sink cannot tell a fully-narrated go-off from an
            // opaque one -- and the opaque one is what shipped.
            std::vector<PlayEvent>  co_events;
            std::vector<PlayReveal> co_reveals;
            ComboOffFinishScope co_finish;
            ComboOffApplyPause  co_quiet;
            std::vector<PlayEvent>*  sv_ev = g_play_event_sink;
            std::vector<PlayReveal>* sv_rv = g_play_reveal_sink;
            g_play_event_sink  = &co_events;
            g_play_reveal_sink = &co_reveals;
            TurnSolver::ApplyPlan(c, plans[found], /*is_pre_combat=*/true);
            g_play_event_sink  = sv_ev;
            g_play_reveal_sink = sv_rv;
            if (j.value("combo_off_show_history", false))
            {
                for (const PlayEvent& e : co_events)
                { std::cout << "scenario:   hist [" << e.kind << "] " << e.text << "\n"; }
            }
            std::cout << "scenario: combo_off history events=" << co_events.size()
                      << " reveals=" << co_reveals.size() << "\n";
            // EVERY ACTION NAMED. `expect_history_contains` is the list of substrings the narration
            // must carry -- the blink, the wish and what it fetched, the finisher's cast, the kill.
            for (const auto& need : j.value("expect_history_contains", json::array()))
            {
                const std::string want_txt = need.get<std::string>();
                bool hit = false;
                for (const PlayEvent& e : co_events)
                { if (e.text.find(want_txt) != std::string::npos) { hit = true; break; } }
                if (!hit)
                {
                    for (const PlayEvent& e : co_events)
                    { std::cout << "scenario:   hist [" << e.kind << "] " << e.text << "\n"; }
                    std::cout << "scenario: FAIL combo_off history has no entry containing \""
                              << want_txt << "\"\n";
                    return 1;
                }
            }
            // ...AND NO MACRO AMONG THEM. The single "Combo Off" marker is the VIEWER's record of
            // the click; the engine's own narration must be actions and nothing else, or the panel
            // is back to reading "Combo Off" twice and explaining nothing.
            if (j.value("expect_history_no_macro", true))
            {
                for (const PlayEvent& e : co_events)
                {
                    std::string low = e.text;
                    for (char& ch : low)
                    { ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch))); }
                    if (low.find("combo off") != std::string::npos)
                    {
                        std::cout << "scenario: FAIL combo_off history contains a MACRO entry: "
                                  << e.text << "\n";
                        return 1;
                    }
                }
            }
            if (j.contains("expect_history_min"))
            {
                const int want_n = j.at("expect_history_min").get<int>();
                if (static_cast<int>(co_events.size()) < want_n)
                {
                    for (const PlayEvent& e : co_events)
                    { std::cout << "scenario:   hist [" << e.kind << "] " << e.text << "\n"; }
                    std::cout << "scenario: FAIL combo_off history has " << co_events.size()
                              << " entries, expected at least " << want_n << "\n";
                    return 1;
                }
            }
            // A combat-lethal board counts for AccomplishedAlchemist's pump finishers (AlchemistComboOffWon;
            // == OpponentHasLost for every other deck).
            if (!AlchemistComboOffWon(c, c.active_player_index))
            {
                std::cout << "scenario: FAIL combo_off plan applied but did NOT win"
                          << " (opponent life " << c.players[1 - c.active_player_index].life
                          << ", library " << c.players[1 - c.active_player_index].library.size()
                          << ")\n";
                return 1;
            }
            std::cout << "scenario: combo_off verified finish ("
                      << (OpponentHasLost(c) ? "opponent lost" : "combat-lethal board") << ")\n";
        }
        std::cout << "scenario: PASS (combo_off " << (want ? "offered" : "absent") << ")\n";
        return 0;   // a COMBO OFF fixture is a statement about THIS position, not about a played turn
    }

    const std::map<std::string, std::vector<int>> numbering = GoldFishRunner::BuildCardNumbering(deck);
    GameLogger logger;
    logger.StartGame("scenario", 0, deck_path.stem().string(), state.game_seed, numbering);
    AIEngine   ai(profile, depth, budget_ms);
    // A scenario must model the SAME turn structure the real goldfish runner does, or a fixture
    // silently misrepresents any deck whose combat generates resources: without this the post-combat
    // main is never searched, so a Maelstrom Archangel free cast / Two-Headed Hellkite draw / a
    // vigilant Faeburrow Elder's "attack first, then tap for mana" line simply do not exist inside
    // the fixture and it reports a worse turn than the engine really plays. Mirrors
    // GoldFishRunner::RunGames and the analyzer, which have always set it.
    ai.SetSearchPostCombat(GoldFishRunner::DeckUsesSecondMain(deck));
    ai.SetLogger(&logger);
    GameEngine engine(ai);
    engine.SetLogger(&logger);

    // Optional HUMAN-PLAY LINES ("human_lines": ["auraswap=Colossification", ...]): drive the main
    // phases through AIEngine's EXTERNAL-CHOOSER path -- the one the play viewer and --claude-play
    // commit through -- instead of the search. Each main-phase frame takes the next line, resolved
    // against that frame's own menu by TurnSolver::CheckLine (as --validate-line does; a `choose`
    // takes its first variant); once the list is used up every frame passes. Combat, discard and
    // every other decision stay on the engine, as in the viewer. Needs "env": {"MTG_HUMAN_PLAY": "1"}.
    // The history the viewer would show is captured (g_play_event_sink) so a fixture can assert it:
    //   "expect_human_summary_contains": "...",   // the committed line's menu summary
    //   "expect_history_contains": ["...", ...]    // the play-event narration of the whole run
    //   "expect_history_once": ["...", ...]        // ... in exactly ONE entry (a replayed apply narrates once)
    //   "human_variants": ["...", ...]             // per line (optional): a `choose` takes the first
    //                                              // variant whose label contains this, as the human
    //                                              // picks a sub-decision (an Aura's host); "" = first
    //   "human_cast_orders": [[...], ...]          // per line (optional): the --cast-order list the
    //                                              // viewer would send with it ("**" / "*" / names /
    //                                              // `tap=`), as the commit's side channel
    //   "expect_line_order": ["cast Sol Ring", ...] // the realised sequence of every committed apply
    //                                              // (TurnSolver's line-order record), EXACTLY
    //   "expect_dropped": ["...", ...]             // the casts the committed lines dropped, EXACTLY
    //                                              // ([] = none)
    //   (a human_lines entry "pass" passes that frame -- ends the main phase, as the viewer's pass does)
    //   "human_dig_picks": ["Colossification", "decline", ...]  // the human's answers, in order, to the
    //                                              // card prompts (g_play_dig_chooser: the in-combat Aura
    //                                              // swap after attackers are declared, a dig, ...): the
    //                                              // first legal card of that name, "decline" = -1; once
    //                                              // used up, the engine's own pick. Absent = no chooser.
    //   "human_free_cast_picks": ["Memory Crystal", ...] // shared free-cast/imprint prompt;
    //                                              // "decline" selects no card
    //   "legacy_combat_swap_defer": true           // the REPLAY-ONLY 2026-10-06..22 swap deferral
    //                                              // (--legacy-combat-swap-defer; stamped references)
    const std::vector<std::string> human_lines = j.value("human_lines", std::vector<std::string>{});
    // A HISTORY assertion is evaluated ONLY on the human-lines path below (and expect_history_contains
    // on the combo_off path above): an autonomous fixture binds no event sink, so the keys used to be
    // silently SKIPPED -- four LifegainHeliodCombo fixtures asserted nothing beyond their win turn
    // (2026-10-27 review). A key the harness cannot evaluate is a harness error, never a pass.
    if (human_lines.empty() && (j.contains("expect_history_contains") || j.contains("expect_history_lacks")
                                || j.contains("expect_history_once")))
    {
        std::cerr << "scenario: \"expect_history_contains\" / \"_lacks\" / \"_once\" are evaluated only "
                     "with \"human_lines\" (or expect_history_contains with \"expect_combo_off\") -- "
                     "use a binding assertion (expect_active_life / expect_opponent_life / ...) instead\n";
        return 2;
    }
    if (j.value("legacy_combat_swap_defer", false)) { g_play_legacy_combat_swap_defer = true; }
    const std::vector<std::string> human_dig_picks = j.value("human_dig_picks", std::vector<std::string>{});
    std::size_t human_dig_next = 0;
    DigChooser human_dig_chooser =
        [&](const GameState& ds, int, const std::string& prompt, const std::vector<Card>& cards,
            const std::vector<int>& legal, int heuristic_pick) -> int
        {
            int pick = heuristic_pick;
            std::string said = "(engine pick)";
            if (human_dig_next < human_dig_picks.size())
            {
                said = human_dig_picks[human_dig_next++];
                pick = -1;
                if (said != "decline")
                {
                    for (int i : legal)
                    {
                        if (i >= 0 && i < static_cast<int>(cards.size())
                            && cards[static_cast<std::size_t>(i)].m_name.str() == said) { pick = i; break; }
                    }
                }
            }
            std::cout << "scenario: human T" << ds.turn_number << " prompt \"" << prompt << "\" -> " << said
                      << (pick >= 0 ? "" : " (none)") << "\n";
            return pick;
        };
    TapeReplies(human_dig_chooser, "dig", false);   // as ClaudePlayHarness::Install does
    if (j.contains("human_dig_picks")) { g_play_dig_chooser = &human_dig_chooser; }
    const std::vector<std::string> human_free_cast_picks =
        j.value("human_free_cast_picks", std::vector<std::string>{});
    std::size_t human_free_cast_next = 0;
    FreeCastChooser human_free_cast_chooser =
        [&](const GameState& fs, int, const std::string& source, const std::vector<Card>& cards,
            int heuristic_pick, const std::vector<std::string>&) -> int
        {
            if (human_free_cast_next >= human_free_cast_picks.size()) { return heuristic_pick; }
            const std::string said = human_free_cast_picks[human_free_cast_next++];
            int pick = -1;
            if (said != "decline")
            {
                for (int i = 0; i < static_cast<int>(cards.size()); ++i)
                {
                    if (cards[static_cast<std::size_t>(i)].m_name.str() == said)
                    { pick = i; break; }
                }
            }
            std::cout << "scenario: human T" << fs.turn_number << " prompt \"" << source
                      << "\" -> " << said << (pick >= 0 ? "" : " (none)") << "\n";
            return pick;
        };
    TapeReplies(human_free_cast_chooser, "free_cast", false);
    if (j.contains("human_free_cast_picks")) { g_play_free_cast_chooser = &human_free_cast_chooser; }
    const std::vector<std::string> human_variants = j.value("human_variants", std::vector<std::string>{});
    const std::vector<std::vector<std::string>> human_orders =
        j.value("human_cast_orders", std::vector<std::vector<std::string>>{});
    std::size_t human_next = 0;
    std::vector<std::string> human_summaries;
    // "expect_human_accept": true -- every committed human line must verdict ACCEPT (no variant dialog). The
    // harness otherwise takes variants[0] of a `choose` verdict silently, which hides the very dialog a
    // viewer fixture may exist to rule out (the Sprout Swarm buyback / convoke dialogs, USER 2026-12-15).
    const bool expect_human_accept = j.value("expect_human_accept", false);
    std::vector<std::string> human_not_accepted;
    std::vector<PlayEvent>   human_events;
    // The casts a committed human line DROPPED (apply_one's g_play_dropped_cast_sink -- the viewer's
    // `dropped_casts`), for the optional `"expect_dropped": [...]` assertion (exact, in order).
    std::vector<std::string> human_dropped;
    // The pin of the line the chooser committed last: AIEngine asks for it right after the chooser
    // returns (keyed by the frame's main ordinal, which a fixture has no reason to know).
    std::vector<std::string> human_cur_order;
    CastOrderChooser human_order_chooser = [&](int) { return human_cur_order; };
    std::vector<std::string> human_line_order;
    if (!human_lines.empty())
    {
        if (!HumanPlayActive())
        { std::cerr << "scenario: \"human_lines\" needs \"env\": {\"MTG_HUMAN_PLAY\": \"1\"}\n"; return 2; }
        g_play_hooks_installed = true;   // before any sink is bound (RevealLogPause's fast path)
        g_play_event_sink      = &human_events;
        g_play_dropped_cast_sink = &human_dropped;
        if (!human_orders.empty()) { g_play_cast_order_chooser = &human_order_chooser; }
        if (j.contains("expect_line_order")) { g_line_order_record = &human_line_order; }
        ai.SetExternalChooser(
            [&](const GameState& fs, std::vector<TurnSolver::Plan>& plans, bool is_pre) -> int
            {
                human_cur_order.clear();
                if (human_next < human_orders.size()) { human_cur_order = human_orders[human_next]; }
                if (human_next >= human_lines.size()) { return -1; }
                const std::string& want_variant =
                    human_next < human_variants.size() ? human_variants[human_next] : std::string();
                const std::string& line = human_lines[human_next++];
                if (line == "pass")   // the human passes this frame (the viewer's "pass" line)
                {
                    std::cout << "scenario: human T" << fs.turn_number << (is_pre ? " main1" : " main2") << " passes\n";
                    return -1;
                }
                const TurnSolver::LineSpec hspec = ParseLineSpec(line);
                TurnSolver::LineCheck chk = TurnSolver::CheckLine(fs, is_pre, hspec, &plans);
                ValidateHumanSequence(fs, is_pre, hspec, plans, chk);
                if (expect_human_accept && chk.verdict != TurnSolver::LineCheck::Verdict::Accept)
                {
                    human_not_accepted.push_back(line);
                    std::cout << "scenario: human line \"" << line << "\" did not ACCEPT (" << chk.variants.size()
                              << " variants)\n";
                    for (const TurnSolver::LineVariant& v : chk.variants)
                    { std::cout << "scenario:   variant " << v.plan_index << " " << v.label << "\n"; }
                }
                int idx = chk.plan_index;
                if (idx < 0 && !chk.variants.empty())
                {
                    idx = chk.variants[0].plan_index;
                    if (!want_variant.empty())
                    {
                        idx = -1;   // a named variant that is not offered is a FAIL, never a fallback
                        for (const TurnSolver::LineVariant& v : chk.variants)
                        { if (v.label.find(want_variant) != std::string::npos) { idx = v.plan_index; break; } }
                    }
                }
                if (idx < 0 || idx >= static_cast<int>(plans.size()))
                {
                    std::cout << "scenario: human line \"" << line << "\" NOT offered on T" << fs.turn_number
                              << (chk.reason.empty() ? "" : (" (" + chk.reason + ")")) << "\n";
                    return -1;
                }
                const std::string sum = SummarizePlan(plans[static_cast<std::size_t>(idx)], fs,
                    is_pre ? TurnSolver::HumanSwapDefersToCombat(fs, plans[static_cast<std::size_t>(idx)]) : -1);
                std::cout << "scenario: human T" << fs.turn_number << (is_pre ? " main1" : " main2")
                          << " plays [" << idx << "] " << sum << "\n";
                human_summaries.push_back(sum);
                return idx;
            });
    }

    // The REAL game's reveal / put-back record (GameEngine::RunGame binds the same; PlayOut does not), so the
    // scenario's log (log_out, expect_log_sequence) carries what a goldfish game's log does. Log only.
    GameLogger* const scen_saved_reveal = g_reveal_logger;
    g_reveal_logger = &logger;
    const int win_turn = resume_at.empty()
        ? engine.PlayOut(state, max_turns)
        : engine.PlayOutFrom(state, max_turns, resume_at == "main1" ? GameEngine::ResumeAt::Main1
                                                                     : GameEngine::ResumeAt::Main2);
    g_reveal_logger = scen_saved_reveal;
    logger.EndGame(win_turn);
    // "expect_line_pay_short": 0 -- how many REAL committed plans had a payment-short step (MTG_LINE_PAY_AUDIT's
    // short_plans counter; the fixture must set "env": {"MTG_LINE_PAY_AUDIT": "1"}). Pins that the line the search
    // committed to is the line the apply paid, whichever line it chose.
    if (j.contains("expect_line_pay_short"))
    {
        if (!LinePayAuditOn())
        {
            std::cerr << "scenario: \"expect_line_pay_short\" needs \"env\": {\"MTG_LINE_PAY_AUDIT\": \"1\"}\n";
            return 2;
        }
        const long got = g_lpa[0][LPA_SHORT_PLANS].load();
        const long want = j.at("expect_line_pay_short").get<long>();
        if (got != want)
        {
            for (const std::string& l : logger.ActionLines()) { std::cout << "scenario:   log " << l << "\n"; }
            std::cout << "scenario: FAIL " << got << " committed plan(s) payment-short, expected " << want << "\n";
            return 1;
        }
        std::cout << "scenario: PASS (line pay short = " << got << ")\n";
    }
    // "expect_log_sequence": ["T2 MAIN_1 CAST_SPELL Brainstorm", "REVEAL Brainstorm (put back): Toxic Deluge", ...]
    // -- an ORDERED subsequence of the game log's action lines (GameLogger::ActionLines), each entry a substring
    // of its line. Pins WHICH line the autonomous search chose at the fixture's budget, not just its win turn.
    if (j.contains("expect_log_sequence"))
    {
        const std::vector<std::string> lines = logger.ActionLines();
        const std::vector<std::string> want = j.at("expect_log_sequence").get<std::vector<std::string>>();
        std::size_t at = 0;
        std::size_t matched = 0;
        for (const std::string& w : want)
        {
            while (at < lines.size() && lines[at].find(w) == std::string::npos) { ++at; }
            if (at >= lines.size()) { break; }
            ++at;
            ++matched;
        }
        if (matched != want.size())
        {
            for (const std::string& l : lines) { std::cout << "scenario:   log " << l << "\n"; }
            std::cout << "scenario: FAIL log has no ordered match for \"" << want[matched] << "\" (matched "
                      << matched << " of " << want.size() << ")\n";
            return 1;
        }
        if (j.value("show_log", false)) { for (const std::string& l : lines) { std::cout << "scenario:   log " << l << "\n"; } }
        std::cout << "scenario: PASS (log sequence, " << want.size() << " entries)\n";
    }
    else if (j.value("show_log", false))
    {
        for (const std::string& l : logger.ActionLines()) { std::cout << "scenario:   log " << l << "\n"; }
    }
    // "expect_log_lacks": substrings NO action line of the game log may contain (a line the search must not play).
    if (j.contains("expect_log_lacks"))
    {
        const std::vector<std::string> lines = logger.ActionLines();
        for (const std::string& bad : j.at("expect_log_lacks").get<std::vector<std::string>>())
        {
            for (const std::string& l : lines)
            {
                if (l.find(bad) == std::string::npos) { continue; }
                for (const std::string& x : lines) { std::cout << "scenario:   log " << x << "\n"; }
                std::cout << "scenario: FAIL log line contains \"" << bad << "\": " << l << "\n";
                return 1;
            }
        }
        std::cout << "scenario: PASS (log lacks " << j.at("expect_log_lacks").size() << " entries)\n";
    }
    if (!human_lines.empty())
    {
        g_play_event_sink = nullptr;
        g_play_dropped_cast_sink = nullptr;
        g_play_cast_order_chooser = nullptr;
        g_line_order_record = nullptr;
        if (j.contains("human_dig_picks")) { g_play_dig_chooser = nullptr; }
        if (j.contains("human_free_cast_picks")) { g_play_free_cast_chooser = nullptr; }
        for (const std::string& d : human_dropped) { std::cout << "scenario: dropped cast " << d << "\n"; }
        if (expect_human_accept)
        {
            if (!human_not_accepted.empty())
            {
                std::cout << "scenario: FAIL " << human_not_accepted.size() << " human line(s) did not ACCEPT\n";
                return 1;
            }
            if (human_next < human_lines.size())
            {
                std::cout << "scenario: FAIL only " << human_next << " of " << human_lines.size()
                          << " human lines were reached\n";
                return 1;
            }
            std::cout << "scenario: PASS (every human line accepted)\n";
        }
        if (j.contains("expect_dropped"))
        {
            const std::vector<std::string> want = j.at("expect_dropped").get<std::vector<std::string>>();
            if (human_dropped != want)
            {
                std::cout << "scenario: FAIL dropped casts differ (" << human_dropped.size() << " dropped, expected "
                          << want.size() << ")\n";
                return 1;
            }
        }
        for (const PlayEvent& e : human_events)
        { std::cout << "scenario:   hist T" << e.turn << " [" << e.kind << "] " << e.text << "\n"; }
        if (j.contains("expect_line_order"))
        {
            const std::vector<std::string> want = j.at("expect_line_order").get<std::vector<std::string>>();
            std::string got_s;
            for (const std::string& g : human_line_order) { got_s += (got_s.empty() ? "" : " | ") + g; }
            std::cout << "scenario: line order [" << got_s << "]\n";
            if (human_line_order != want)
            {
                std::string want_s;
                for (const std::string& w : want) { want_s += (want_s.empty() ? "" : " | ") + w; }
                std::cout << "scenario: FAIL realised line order differs, expected [" << want_s << "]\n";
                return 1;
            }
            std::cout << "scenario: PASS (line order)\n";
        }
        if (j.contains("expect_human_summary_contains"))
        {
            const std::string need = j.at("expect_human_summary_contains").get<std::string>();
            bool hit = false;
            for (const std::string& h : human_summaries) { if (h.find(need) != std::string::npos) { hit = true; } }
            if (!hit)
            {
                std::cout << "scenario: FAIL no committed human line's summary contains \"" << need << "\"\n";
                return 1;
            }
            std::cout << "scenario: PASS (human summary contains \"" << need << "\")\n";
        }
        for (const auto& need : j.value("expect_history_contains", json::array()))
        {
            const std::string want_txt = need.get<std::string>();
            bool hit = false;
            for (const PlayEvent& e : human_events) { if (e.text.find(want_txt) != std::string::npos) { hit = true; } }
            if (!hit)
            {
                std::cout << "scenario: FAIL history has no entry containing \"" << want_txt << "\"\n";
                return 1;
            }
        }
        for (const auto& once : j.value("expect_history_once", json::array()))
        {
            const std::string once_txt = once.get<std::string>();
            int hits = 0;
            for (const PlayEvent& e : human_events) { if (e.text.find(once_txt) != std::string::npos) { ++hits; } }
            if (hits != 1)
            {
                std::cout << "scenario: FAIL history has " << hits << " entries containing \"" << once_txt
                          << "\", expected 1\n";
                return 1;
            }
        }
        for (const auto& bad : j.value("expect_history_lacks", json::array()))
        {
            const std::string bad_txt = bad.get<std::string>();
            for (const PlayEvent& e : human_events)
            {
                if (e.text.find(bad_txt) != std::string::npos)
                {
                    std::cout << "scenario: FAIL history contains \"" << bad_txt << "\": " << e.text << "\n";
                    return 1;
                }
            }
        }
    }

    const std::string log_out = j.value("log_out", std::string(""));
    if (!log_out.empty())
    {
        std::filesystem::create_directories(std::filesystem::path(log_out).parent_path());
        logger.WriteToFile(log_out);
    }

    const bool won = (win_turn > 0 && win_turn <= max_turns);
    std::cout << "scenario: win_turn=" << (won ? std::to_string(win_turn) : std::string("none"))
              << " opponent_life=" << state.players[1].life
              << " active_life="   << state.players[0].life
              << (log_out.empty() ? "" : (" log=" + log_out)) << "\n";

    // Optional DAMAGE assertion: fail (exit 1) unless the opponent is at exactly this life. A win-turn
    // assertion cannot see a payoff that does not finish the game -- an ETB ping that deals the wrong
    // X, or a haste grant that silently fails to let a fresh creature attack, both still produce
    // "no win" on a short fixture. This pins the actual number the board produced.
    if (j.contains("expect_opponent_life"))
    {
        const int exp = j.at("expect_opponent_life").get<int>();
        const int got = state.players[1].life;
        if (got != exp)
        {
            std::cout << "scenario: FAIL expected opponent_life " << exp << ", got " << got << "\n";
            return 1;
        }
        std::cout << "scenario: PASS (opponent_life " << exp << ")\n";
    }

    // Optional OWN-life assertion, the mirror of the above. Pins what the line did to US -- an
    // incidental lifegain (cast_lifegain), a Fastland/painland tap, a phyrexian pay. Some defects
    // are visible ONLY here: an ILLEGALLY-castable rider spell gains life without ever winning or
    // touching the opponent, so both expect_no_win and expect_opponent_life pass unchanged whether
    // the bug is present or not (Oracle's Restoration cast off an empty board -- see
    // scenarios/oracle_own_target_illegal.json). Deliberately placed BEFORE expect_no_win, which
    // returns early on success.
    if (j.contains("expect_active_life"))
    {
        const int exp = j.at("expect_active_life").get<int>();
        const int got = state.players[0].life;
        if (got != exp)
        {
            std::cout << "scenario: FAIL expected active_life " << exp << ", got " << got << "\n";
            return 1;
        }
        std::cout << "scenario: PASS (active_life " << exp << ")\n";
    }

    // Optional OWN-ENERGY assertion: what the line spent of our {E} (Aether Hub's "{T}, Pay {E}: Add one mana of any
    // color"). A payment that spends the energy where a free one exists changes neither life nor the win turn of a
    // short fixture -- the deck owner's EDF seed 3432 report (Wild Growth's {G} off the Hub's any-colour mode) is
    // visible only here.
    if (j.contains("expect_active_energy"))
    {
        const int exp = j.at("expect_active_energy").get<int>();
        const int got = state.players[0].energy_counters;
        if (got != exp)
        {
            std::cout << "scenario: FAIL expected active_energy " << exp << ", got " << got << "\n";
            return 1;
        }
        std::cout << "scenario: PASS (active_energy " << exp << ")\n";
    }

    // Optional ATTACHMENT assertion: {"<aura or equipment name>": "<host name>"}. Pins WHICH
    // permanent an Aura/Equipment ended up on, which no other assertion in this harness can see --
    // attaching to the wrong host changes neither life total nor win turn on a short fixture, so a
    // rules defect in target legality is invisible to every check above. That is not hypothetical:
    // the shroud fix (CR 303.4a targeting + CR 702.18a) was verified by exactly this observable, and
    // pre-fix the aura went to the ILLEGAL host while life and win turn were identical either way.
    //
    // Matches by NAME on both sides and requires exactly one host match, so a fixture cannot pass by
    // accident on a board with two same-named lands. An unattached aura reports "<none>".
    if (j.contains("expect_attachment"))
    {
        for (auto it = j.at("expect_attachment").begin(); it != j.at("expect_attachment").end(); ++it)
        {
            const std::string aura = it.key();
            const std::string want = it.value().get<std::string>();
            std::string got = "<none>";
            int host_num = 0;
            for (const Permanent& p : state.battlefield)
            { if (p.card.m_name.str() == aura) { host_num = p.aura_attached_to; break; } }
            if (host_num != 0)
            {
                for (const Permanent& h : state.battlefield)
                { if (h.card.m_number == host_num) { got = h.card.m_name.str(); break; } }
            }
            if (got != want)
            {
                std::cout << "scenario: FAIL expected " << aura << " attached to \"" << want
                          << "\", got \"" << got << "\"\n";
                return 1;
            }
            std::cout << "scenario: PASS (" << aura << " -> " << want << ")\n";
        }
    }

    // Optional EXILE assertion: every listed name must be in the shared exile zone at the end, and
    // none of them on the battlefield. Pins a removal effect against a goldfish opponent whose
    // creatures never act -- exiling one changes neither life total nor win turn, so no assertion
    // above can see whether Brutal Cathar's "exile target creature an opponent controls" fired.
    // "expect_graveyard_contains": ["X"] -- X in OUR graveyard at the end (QR1: a cycled card; the human DigDraw
    // pass skips a cycle it cannot pay without reporting a drop, so the graveyard is what proves it happened).
    if (j.contains("expect_graveyard_contains"))
    {
        for (const auto& v : j.at("expect_graveyard_contains"))
        {
            const std::string want = v.get<std::string>();
            bool in_gy = false;
            for (const Card& c : state.players[0].graveyard) { if (c.m_name.str() == want) { in_gy = true; break; } }
            if (!in_gy)
            {
                std::cout << "scenario: FAIL expected " << want << " in our graveyard\n";
                return 1;
            }
            std::cout << "scenario: PASS (" << want << " in the graveyard)\n";
        }
    }
    if (j.contains("expect_exile_contains"))
    {
        for (const auto& v : j.at("expect_exile_contains"))
        {
            const std::string want = v.get<std::string>();
            bool in_exile = false, on_bf = false;
            for (const Card& c : state.exile) { if (c.m_name.str() == want) { in_exile = true; break; } }
            for (const Permanent& p : state.battlefield) { if (p.card.m_name.str() == want) { on_bf = true; break; } }
            if (!in_exile || on_bf)
            {
                std::cout << "scenario: FAIL expected " << want << " in exile (in_exile=" << in_exile
                          << " on_battlefield=" << on_bf << ")\n";
                return 1;
            }
            std::cout << "scenario: PASS (" << want << " exiled)\n";
        }
    }
    // "expect_exile_counts": {"Island": 2} -- EXACTLY that many copies in exile at the end, whatever is
    // still on the battlefield (expect_exile_contains above also demands none remain there, which a
    // board of identical lands can never satisfy). Phase 2: Ulamog's forced own-permanent exile.
    if (j.contains("expect_exile_counts"))
    {
        for (const auto& [want, nv] : j.at("expect_exile_counts").items())
        {
            const int need = nv.get<int>();
            int got = 0;
            for (const Card& c : state.exile) { if (c.m_name.str() == want) { ++got; } }
            if (got != need)
            {
                std::cout << "scenario: FAIL expected " << need << "x " << want << " in exile, got " << got << "\n";
                return 1;
            }
            std::cout << "scenario: PASS (" << got << "x " << want << " exiled)\n";
        }
    }

    // "expect_battlefield_counts": {"Forest": 5} / "expect_opponent_battlefield_counts": {"Plains": 0} -- EXACTLY
    // that many permanents of that name under OUR (controller 0) / the opponent's (controller 1) control at the end;
    // "expect_hand_size": N -- OUR hand size at the end. Panharmonicon (Flicker, 2026-12-18): how many permanents
    // each side lost to a doubled Acidic Slime, or how many cards a doubled ETB drew, moves no life total and no
    // win turn.
    for (int side = 0; side < 2; ++side)
    {
        const char* key = side == 0 ? "expect_battlefield_counts" : "expect_opponent_battlefield_counts";
        if (!j.contains(key)) { continue; }
        for (const auto& [want, nv] : j.at(key).items())
        {
            const int need = nv.get<int>();
            int got = 0;
            for (const Permanent& p : state.battlefield)
            { if (p.controller_index == side && p.card.m_name.str() == want) { ++got; } }
            if (got != need)
            {
                std::cout << "scenario: FAIL expected " << need << "x " << want << " on "
                          << (side == 0 ? "our" : "the opponent's") << " battlefield, got " << got << "\n";
                return 1;
            }
            std::cout << "scenario: PASS (" << got << "x " << want << " on "
                      << (side == 0 ? "our" : "the opponent's") << " battlefield)\n";
        }
    }
    if (j.contains("expect_hand_size"))
    {
        const int need = j.at("expect_hand_size").get<int>();
        const int got = static_cast<int>(state.players[0].hand.size());
        if (got != need)
        {
            std::cout << "scenario: FAIL expected hand size " << need << ", got " << got << "\n";
            return 1;
        }
        std::cout << "scenario: PASS (hand size " << got << ")\n";
    }

    // Optional ATTACHMENT assertion (end of the run): [{"aura": "Wild Growth", "host": "Azorius
    // Chancery", "attached": true}, ...] -- is an Aura of that name on the battlefield attached to a
    // permanent of that name (`attached: false` asserts it is NOT). A land Aura changes no life total
    // or win turn on the turn it lands, so nothing above can see whether it resolved, or onto what.
    for (const auto& a : j.value("expect_attached", json::array()))
    {
        const std::string aura = a.value("aura", std::string());
        const std::string host = a.value("host", std::string());
        const bool        want = a.value("attached", true);
        bool hit = false;
        for (const Permanent& p : state.battlefield)
        {
            if (p.card.m_name.str() != aura || p.aura_attached_to == 0) { continue; }
            for (const Permanent& h : state.battlefield)
            {
                if (h.card.m_number == p.aura_attached_to && h.card.m_name.str() == host) { hit = true; break; }
            }
            if (hit) { break; }
        }
        if (hit != want)
        {
            std::cout << "scenario: FAIL expected " << aura << (want ? " attached to " : " NOT attached to ")
                      << host << "\n";
            return 1;
        }
        std::cout << "scenario: PASS (" << aura << (want ? " attached to " : " not attached to ") << host << ")\n";
    }

    if (j.contains("expect_endstep_blink_searched_frame"))
    {
        const long long lim = j.at("expect_endstep_blink_searched_frame").get<long long>();
        const long long got = TurnSolver::EndStepBlinkSearchedFrameForTest();
        if (got > lim)
        {
            std::cout << "scenario: FAIL end-step blink searched-frame decisions " << got << " > " << lim << "\n";
            return 1;
        }
        std::cout << "scenario: end-step blink searched-frame decisions " << got << " (<= " << lim << ")\n";
    }
    // Optional NEGATIVE assertion: fail (exit 1) if the engine DID win, when the fixture asserts it
    // must not (e.g. Invigorate must NOT auto-fire and gift life when it is not lethal, or when no
    // legal target exists). Guards a conditional fire against becoming too eager.
    if (j.value("expect_no_win", false))
    {
        if (won)
        {
            std::cout << "scenario: FAIL expected NO win, got win by turn " << win_turn << "\n";
            return 1;
        }
        std::cout << "scenario: PASS (no win, as expected)\n";
        return 0;
    }

    // Optional assertion: fail (exit 1) if the win came later than expected (or not at all).
    if (j.contains("expect_win_turn"))
    {
        const int exp = j.at("expect_win_turn").get<int>();
        if (!won || win_turn > exp)
        {
            std::cout << "scenario: FAIL expected win by turn " << exp
                      << ", got " << (won ? std::to_string(win_turn) : std::string("no win")) << "\n";
            return 1;
        }
        std::cout << "scenario: PASS (win by turn " << exp << ")\n";
    }
    return 0;
}

// ---- --cast-order-report ---------------------------------------------------------------------
// Print this deck's CAST ORDER as the engine ranks it, so the ranking can be reviewed per deck
// (USER 2026-08-17: "ideally we should create a ranking for each deck that I can check over").
// The ranks come from the deck's REAL provider via CastOrderRank, not a re-implementation, so the
// report cannot drift from play; MTG_IDEAL_ORDER=1 shows the ideal-order draw tier applied.
// See docs/design/cast-order-ideal-with-ranges.md.
static int RunCastOrderReport(const Decklist& deck, const std::string& deck_path)
{
    GameState state;
    state.m_provider = &SelectDecisionProvider(deck);
    const DecisionProvider& prov = *state.m_provider;
    // Stamp the DECK-LEVEL inputs the main-phase classifier reads, exactly as SetupGame does.
    // Without them the report answers a different question than play does: `deck_feeds_combat`
    // defaults TRUE (so a non-combat deck's draws would read "both" instead of "m2"), and the
    // dependency pulls default FALSE (so Anti-Lifegain's Tainted Remedy / Plague Drone enablers
    // and its Aria of Flame cast-payoff would NOT show the Main1 pull the real game gives them).
    // The per-STATE inputs -- haste from lords in play, hand haste access, a scaling attacker --
    // are board facts with no static answer; the column is the BASELINE, and the header says so.
    GoldFishRunner::StampDeckTraits(state, deck);

    struct Row { std::string name; int rank; int key; int ideal; int mv; int count;
                 std::string note; const char* mp; };
    std::vector<Row> rows;
    for (const Card& c : deck.mainboard)
    {
        const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
        if (!d || d->card.IsLand()) { continue; }
        bool seen = false;
        for (Row& r : rows) { if (r.name == c.m_name.str()) { ++r.count; seen = true; break; } }
        if (seen) { continue; }
        const int rank = prov.CastOrderRank(state, *d);
        // The RANGE's ideal end. A provider that adopted the reviewed full order
        // (OrderOpaqueCastsByRank) has NO draw promotion -- its ranks ARE the order, and the only
        // movement left is a FUNDING ladder (CastOrderFallbackRanks), whose earliest rung is shown
        // as the range's far end. Otherwise the legacy display: a draw's ideal position is the
        // information tier whether or not the discernment awarded it that RANK -- the ladder may
        // still walk a big draw early when the mana is genuinely there.
        const std::vector<int> fb = prov.CastOrderFallbackRanks(state, *d);
        const bool adopted_order = prov.OrderOpaqueCastsByRank();
        const int ideal = !fb.empty() ? *std::min_element(fb.begin(), fb.end())
                        : (adopted_order ? rank : (IsIdealOrderDraw(*d) ? 2 : rank));
        const int mp = TurnSolver::ClassifyCastMainPhase(state, *d);
        const char* mps = (mp == 0 ? "m1" : (mp == 1 ? "m2" : "both"));
        std::string note;
        if (!fb.empty())
        {
            note = "FUNDING ladder: tries the listed ranks in order while the line cannot pay (";
            for (std::size_t fi = 0; fi < fb.size(); ++fi)
            { note += (fi ? "->" : "") + std::to_string(fb[fi]); }
            note += ")";
        }
        else if (!adopted_order && IsIdealOrderDraw(*d))
        {
            note = IsIdealOrderCantrip(*d)
                 ? "cantrip"
                 : "draw, but its cost IS the turn -> cost-efficient end";
        }
        if (d->params.spectacle_cost)
        {
            note += note.empty() ? "" : "; ";
            note += "SPECTACLE: cheap only after damage -- conditional position, see doc";
        }
        // Sort by the REAL cast key, not the bare rank: with MTG_ORDER_M1_FIRST the natural
        // phase breaks a rank tie (USER: "m1 cards should be first in the order if there is no
        // reason to do it otherwise"), and a report that sorted by rank alone would show Birds of
        // Paradise ahead of Ignoble Hierarch while play did the opposite.
        rows.push_back(Row{ c.m_name.str(), rank, CastOrderKey(state, d, rank), ideal,
                            d->card.m_mana_cost.ManaValue(), 1, note, mps });
    }
    std::stable_sort(rows.begin(), rows.end(),
        [](const Row& a, const Row& b)
        { if (a.key != b.key) { return a.key < b.key; }
          if (a.mv  != b.mv)  { return a.mv  < b.mv;  }
          return a.name < b.name; });

    // Tier names mirror GenericProvider::CastOrderRank's documented tiers exactly; a provider
    // that defines its own tiers overrides per rank (CastOrderTierName).
    auto tier_name = [&prov](int r) -> const char*
    {
        if (const char* n = prov.CastOrderTierName(r)) { return n; }
        switch (r)
        {
            case 0:  return "ENABLER (lifegain->loss): first, so same-turn payloads see the flip";
            case 2:  return "DRAW: information before land drops and rituals (MTG_IDEAL_ORDER)";
            case 5:  return "MANA ROCK: online for the rest of the line";
            case 10: return "CREATURE: before noncreature spells (prowess catches later casts)";
            case 15: return "RITUAL: float online before the payoff";
            case 16: return "COST REDUCER: after the rituals that fund it, before a restrictor";
            case 18: return "CAST RESTRICTOR (Irencrag): last ritual, only the payoff may follow";
            case 19: return "CAST PAYOFF (verse): before the spells that feed it";
            case 20: return "other noncreature spell";
            case 21: return "POWER-PAYOFF (Swords): after the pumps that raise the power it pays";
            case 24: return "GIFT BODY: an alt-cost gift wearing a creature's clothes -- with the m2 group";
            case 25: return "AFFINITY: after every cast that adds a permanent it counts";
            case 22: return "SCALING AURA: later, so earlier fetches can still take one";
            case 23: return "AURA WITH ENCHANT REQUIREMENT: last (legality, not preference)";
            case 30: return "LAST: on-cast self-damage / destroy-all-enchantments";
            default: return "";
        }
    };

    // THE LAND DROP is part of the deck's order too (USER 2026-08-18: "land drops should be
    // ordered for decks. In this case, it should be put at the start, since there is no draw"),
    // but it is not a CAST and so has no CastOrderRank -- which is exactly why it was missing from
    // a report built out of ranks. Print where it actually happens so the position is reviewable:
    // at depth 0 it precedes every cast (one hand-written exception, the Treasure Hunt defer), and
    // at depth > 0 it is folded into the search rather than ranked at all.
    const bool deck_has_promoted_cantrip = [&]
    {
        for (const Card& c : deck.mainboard)
        {
            const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
            if (d && IsIdealOrderCantrip(*d)) { return true; }
        }
        return false;
    }();

    std::cout << "# Cast order -- " << deck_path << "\n";
    std::cout << "# provider: " << prov.Name()
              << "   ideal-order draw tier: " << (EnvOn("MTG_IDEAL_ORDER") ? "ON" : "off")
              << "   cantrip max mv: " << IdealOrderCantripMaxMv()
              << "\n# deck flags: feeds_combat=" << (state.deck_feeds_combat ? "yes" : "no")
              << " uses_second_main=" << (state.uses_second_main ? "yes" : "no")
              << " enabler_pull=" << (state.dep_enabler_main1 ? "yes" : "no")
              << " castpayoff_pull=" << (state.dep_castpayoff_main1 ? "yes" : "no")
              << "\n# main = BASELINE: board-dependent pulls (haste from a lord in play, hand haste"
                 " access, a scaling attacker) can move a creature m2 -> m1 in an actual game.\n"
              << "#\n# rank  range      main  n  mv  card\n";
    // A deck with the SPOTS rule (DecisionProvider::LandEntrySpotsRule, Landfall) places its land and
    // its activations by that rule, not by the cantrip question, so print the rule play follows.
    if (prov.LandEntrySpotsRule(state))
    {
        std::cout << "#\n# [LAND] LAND DROP: the deck's SPOTS rule -- searched in two spots, the one AFTER"
                     " the landfall sources preferred on a tie (USER)"
                     "\n  land    -   m1    -  -   (the turn's land drop)"
                     "   -- right after the last source the turn can pay for (preferred), and FIRST when"
                     " the sources need its mana; also after every cast; before every cast at depth 0\n"
                  << "#\n# [ACT] ACTIVATIONS (Khalni Heart Expedition, Myriad Landscape, the fetch lands):"
                     " at the END, after every cast and the land (USER)\n";
    }
    else
    {
        std::cout << "#\n# [LAND] LAND DROP: "
                  << (deck_has_promoted_cantrip
                        ? "this deck HAS a cantrip, so \"draw before the land\" is a live question"
                        : "no cantrip in the deck, so nothing wants to precede it -> FIRST")
                  << "\n  land    -   m1    -  -   (the turn's land drop)"
                     "   -- before every cast at depth 0; SEARCHED (folded into the plan) at depth > 0\n";
    }
    int last = -999;
    for (const Row& r : rows)
    {
        if (r.rank != last)
        {
            const char* t = tier_name(r.rank);
            std::cout << "#\n# [" << r.rank << "] " << (*t ? t : "(unclassified)") << "\n";
            last = r.rank;
        }
        std::string range = (r.ideal == r.rank)
                          ? std::string("-")
                          : ("[" + std::to_string(r.ideal) + ".." + std::to_string(r.rank) + "]");
        std::cout << "  " << r.rank << "     " << range << "   " << r.mp << "    " << r.count
                  << "  " << r.mv << "  " << r.name
                  << (r.note.empty() ? "" : "   -- " + r.note) << "\n";
    }
    // THE DIG IS PART OF THE ORDER TOO, and it is always LAST (USER 2026-10-14, Fluctuator: "cycling
    // always goes at the end. (that should also be placed)"). Like the land drop it is not a cast and
    // has no rank, so a report built out of ranks never showed it. Print where it happens: the dig
    // loop runs after every cast of its window, in the rollout, the executor's recorded replay and
    // the reactive depth-0 dig alike; a cast after N cycles is a re-solve -- a NEW window whose own
    // casts again precede the next cycle.
    {
        int cyclers = 0, sac_draw = 0;
        for (const Card& c : deck.mainboard)
        {
            const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
            if (!d) { continue; }
            if (d->params.cycling_cost.has_value())        { ++cyclers; }
            if (d->params.sacrifice_draw_cost.has_value()) { ++sac_draw; }
        }
        if (cyclers + sac_draw > 0)
        {
            std::cout << "#\n# [LAST] DIG (cycling " << cyclers << ", sacrifice-to-draw " << sac_draw
                      << "): after every cast of its window -- never ranked, structurally last\n"
                      << "  dig     -   "
                      << (state.uses_second_main ? "m1/m2" : "m1   ")
                      << " -  -   (cycle / sac-draw; a land it draws "
                      << (prov.DigUsesDrawnLandDrop(state) ? "CAN be the drop at a searched re-solve"
                                                           : "is not offered as the drop")
                      << ")\n";
        }
    }
    if (!state.uses_second_main)
    { std::cout << "#\n# (main column: inert -- this deck plays a single main phase)\n"; }
    return 0;
}

// A missing card database must FAIL, never run. Every card the deck names would load as an empty
// definition (no cost, no abilities), so the run plays nothing and reports "all games unwon,
// avg max_turns+1" as though that were a result. The default path is CWD-relative, so launching
// `mtg` from anywhere but the repo root without --cards-json hit exactly that silently (2026-10-18,
// AccomplishedAlchemist C1: a 12-game probe from another directory read "all unwon, avg 9.0" and
// was blamed on --game-log-dir). The scenario runner already refused; batch and single now match.
static bool LoadCardsJsonOrFail(const std::filesystem::path& cards_json)
{
    if (!std::filesystem::exists(cards_json))
    {
        std::cerr << "Error: card database not found at '" << cards_json.string()
                  << "' (resolved against the current directory). Run from the repo root or pass"
                     " --cards-json <path>.\n";
        return false;
    }
    CardDatabase::Instance().LoadFromJson(cards_json);
    return true;
}

int main(int argc, char* argv[])
{
    // Apply committed heuristic defaults BEFORE anything reads a toggle (env vars still override).
    ApplyHeuristicDefaults();
    // Warn on MTG_* env vars this binary does not read (typo / deleted flag = silent no-op).
    WarnUnknownMtgFlags();
    ValidateHeuristicArmNames();
    // Hard memory cap (MTG_RSS_CAP_GB, default 85% of RAM): abort THIS process before the host is
    // starved, naming the games in flight. See src/core/MemBudget.h.
    membudget::StartRssWatchdog("mtg");
    if (argc >= 2 && std::string(argv[1]) == "--list-flags") { PrintFlagRegistry(std::cout); return 0; }
    // The featurizer version this binary's label dumps write (KeepModel.h kFeaturizerCurrent). Read by
    // scripts/valueleaf.sh to refuse a queue whose banked rows were dumped under another version.
    if (argc >= 2 && std::string(argv[1]) == "--featurizer-version") { std::cout << kFeaturizerCurrent << "\n"; return 0; }
    // Which heuristic_defaults.env this binary reads and by which rule (src/core/HeuristicDefaults.h):
    // the resolution is otherwise invisible while the file has no KEY=VALUE lines.
    if (argc >= 2 && std::string(argv[1]) == "--print-heuristic-defaults-path") { PrintHeuristicDefaultsPath(std::cout); return 0; }
    // Arm the colored_creature_only legality audit's exit dump (MTG_CCO_AUDIT); no-op when unset.
    CcoAuditDumper();
    // ...and the backtracker's etb_choose_color legality audit (MTG_ETB_BT_AUDIT); no-op when unset.
    EtbBtAuditDumper();
    if (argc < 2)
    {
        PrintUsage(argv[0]);
        return 1;
    }

    // Scenario mode: one hand-built board through the AI turn engine (see RunScenario).
    //   mtg --scenario <scenario.json>
    if (std::string(argv[1]) == "--scenario")
    {
        if (argc < 3) { std::cerr << "usage: " << argv[0] << " --scenario <scenario.json>\n"; return 2; }
        try { return RunScenario(argv[2]); }
        catch (const std::exception& e) { std::cerr << "scenario error: " << e.what() << "\n"; return 2; }
    }

    // Batch mode: pool every game from every job in a manifest into one work queue.
    //   mtg.exe --batch <manifest.json> [--threads N] [--cards-json P]
    if (std::string(argv[1]) == "--batch")
    {
        std::filesystem::path manifest;
        std::filesystem::path cards_json  = "src/cards/data/cards.json";
        std::filesystem::path game_log_dir;
        std::filesystem::path game_trace_dir;
        bool                  gate_probe = false;
        bool                  resume     = false;
        int                   num_threads = 0;
        for (int i = 2; i < argc; ++i)
        {
            std::string flag = argv[i];
            if (flag == "--threads"    && i + 1 < argc) { num_threads = std::stoi(argv[++i]); }
            else if (flag == "--cards-json" && i + 1 < argc) { cards_json = argv[++i]; }
            else if (flag == "--game-log-dir" && i + 1 < argc) { game_log_dir = argv[++i]; }
            else if (flag == "--game-trace-dir" && i + 1 < argc) { game_trace_dir = argv[++i]; }
            else if (flag == "--gate-probe")            { gate_probe = true; }
            else if (flag == "--resume")                { resume = true; }
            else if (manifest.empty())                  { manifest = flag; }
        }
        if (gate_probe) { SetGateProbe(true); }
        if (manifest.empty())
        {
            std::cerr << "Usage: " << argv[0]
                      << " --batch <manifest.json> [--threads N] [--cards-json P]"
                         " [--game-log-dir D [--resume]] [--game-trace-dir D]\n";
            return 1;
        }
        // --resume makes the run RESUMABLE: it persists every finished game to
        // <game-log-dir>/<job>.partial and reuses the ones a killed run left there
        // (runner/BatchPartial.h). Pass it on the first run too; without it nothing is persisted.
        if (resume && game_log_dir.empty())
        {
            std::cerr << "--resume needs --game-log-dir (the partial results live there)\n";
            return 1;
        }
        try
        {
            if (!LoadCardsJsonOrFail(cards_json)) { return 1; }
            std::cout << "=== BATCH (streaming per-job results as each job finishes) ===\n"
                      << std::flush;
            // Stream each job's line the moment it completes (jobs arrive in completion
            // order, not manifest order). Flush so progress is visible live rather than
            // buffered until the whole batch ends.
            auto on_job_done = [&](const BatchJobResult& r)
            {
                // Goldfish metric = avg (mean turn-to-win; an unwon game is scored max_turns+1).
                // Win/loss is NOT reported: a goldfishing loss is an arbitrary "no lethal by
                // max_turns" threshold, and reporting it makes readers treat it as the priority
                // metric. avg (to 4 dp) + the play digest are the case fingerprint. (games_won lives
                // in the result for a future 1v1 mode.) See ComputeAvgTurns / docs metric-avg-loss-as-9.
                // FILES FIRST, THEN THE LINE. The result line is what a driver waits on, so it has
                // to be a PROMISE that this job's per-game files are already on disk. Announcing
                // first is a race the driver loses often enough to matter: it wakes from readline,
                // opens <name>.wins before this thread has written it, finds nothing, and falls
                // back to storing the chunk MEAN-ONLY. Measured 2026-08-15 on a 12-chunk burn
                // matrix: 9 of 12 chunks lost their per-game rows that way, and the loss is worse
                // than it looks -- a chunk SHORTENED by abandonment then records n survivors with
                // no offsets, so it is read as covering off..off+n (a contiguous range it does not
                // hold: one chunk stored "0..7" while actually holding {1,2,4,7,12,17,19,22}), and
                // the abandoned games never reach the skip list, so every resume re-runs and
                // re-abandons them at full cost. Ordering costs one small write before a print.
                if (!game_log_dir.empty())
                {
                    WriteGameLog(game_log_dir, r.name, r.win_turns, r.digests, r.game_indices);
                    // Per-game search work, under MTG_DUMP_UNITS. A SEPARATE file on purpose: the
                    // .wins format is consumed by the regression suite's committed ground truth, so
                    // adding a column there would churn every gt_log for a diagnostic.
                    if (!r.units.empty())
                    {
                        std::ofstream uo(game_log_dir / (r.name + ".units"));
                        for (std::size_t i = 0; i < r.units.size(); ++i)
                        {
                            uo << (i < r.game_indices.size() ? r.game_indices[i]
                                                             : static_cast<int>(i))
                               << ' ' << r.units[i] << '\n';
                        }
                        outhealth::Check(uo, (game_log_dir / (r.name + ".units")).string());
                    }
                    // ...and the per-game COST split (print-only, same flag): gi units bottom_units ms bottom_ms cpu_ms.
                    // Real-game cost = units - bottom_units (USER 2026-12-23: bottoming excluded from the bar).
                    if (!r.units.empty() && r.game_ms.size() == r.units.size())
                    {
                        std::ofstream co(game_log_dir / (r.name + ".gamecost"));
                        co << "# gi units bottom_units ms bottom_ms cpu_ms\n";
                        for (std::size_t i = 0; i < r.units.size(); ++i)
                        {
                            co << (i < r.game_indices.size() ? r.game_indices[i] : static_cast<int>(i))
                               << ' ' << r.units[i] << ' ' << r.game_bottom_units[i] << ' ' << r.game_ms[i]
                               << ' ' << r.game_bottom_ms[i] << ' ' << r.game_cpu_ms[i] << '\n';
                        }
                        outhealth::Check(co, (game_log_dir / (r.name + ".gamecost")).string());
                    }
                    // Games ABANDONED at the work ceiling, one global index per line. A driver
                    // cannot infer these from the hole in <name>.wins: a job also finishes short
                    // when its cell was condemned and its remaining games were skipped at dequeue,
                    // and those two holes call for opposite handling (BatchJobResult::abandoned).
                    // Written only when there are any, so the usual case adds no file.
                    if (!r.abandoned.empty())
                    {
                        std::ofstream ao(game_log_dir / (r.name + ".abandoned"));
                        for (int gi : r.abandoned) { ao << gi << '\n'; }
                        outhealth::Check(ao, (game_log_dir / (r.name + ".abandoned")).string());
                    }
                }
                // Goldfish metric = avg (mean turn-to-win; an unwon game is scored max_turns+1).
                // Win/loss is NOT reported: a goldfishing loss is an arbitrary "no lethal by
                // max_turns" threshold, and reporting it makes readers treat it as the priority
                // metric. avg (to 4 dp) + the play digest are the case fingerprint. (games_won lives
                // in the result for a future 1v1 mode.) See ComputeAvgTurns / docs metric-avg-loss-as-9.
                char dbuf[17];
                std::snprintf(dbuf, sizeof(dbuf), "%016llx",
                              static_cast<unsigned long long>(r.case_digest));
                char avgbuf[32];
                std::snprintf(avgbuf, sizeof(avgbuf), "%.4f", r.avg_turns);
                // UNITS, the budget's own currency, beside the core-ms. `ms` is the only figure a
                // charging convention cannot game, but it is also the only one the box's other
                // tenants can move; units are deterministic for a (seed, arm) pair, so a work A/B
                // is readable off ONE pooled batch instead of per-arm processes. The per-game
                // vector already existed (BatchJobResult::units, written for the slow-game and
                // ceiling reports) -- only the sum was missing from the line every sweep parses.
                // Appended LAST: every reader is an unanchored `played=... ms=(\d+)` match.
                std::cout << r.name << ": played=" << r.games_played
                          << " avg=" << avgbuf
                          << " digest=" << dbuf
                          << " ms=" << r.elapsed_ms
                          << " units=" << r.units_total
                          << " cpu=" << r.cpu_ms;
                // INFORMATIONAL (USER 2026-11-22: "include the average of the extra turns as a separate number, even
                // if we don't optimize for it. This is just informative for agents and users."): free turns
                // (MTG_FREE_TURNS) and extra turns taken per counted game. Appended after cpu= and only when one is
                // nonzero, so every other job's line is unchanged; no reader of avg / digest / units moves.
                if (r.free_turns_total != 0 || r.extra_turns_total != 0)
                {
                    char ftbuf[64];
                    const double n = r.games_played > 0 ? static_cast<double>(r.games_played) : 1.0;
                    std::snprintf(ftbuf, sizeof(ftbuf), " free_avg=%.4f extra_avg=%.4f",
                                  static_cast<double>(r.free_turns_total) / n,
                                  static_cast<double>(r.extra_turns_total) / n);
                    std::cout << ftbuf;
                }
                // MULLIGAN-BOTTOM COST (print-only; BatchJobResult::bottom_ms / bottom_units): the part of ms= and
                // units= spent inside AIEngine::BottomCards. scripts/suite_gate.py gates on ms minus this (USER
                // 2026-12-23: the bar is Hinata's cost "ignoring bottoming costs"). ALWAYS printed, so a reader can
                // tell "no bottoming cost" (0) from "a binary that predates the field" (absent). Appended LAST, and
                // deliberately NAMED so neither field contains the substring `ms=` or `units=`: greedy readers
                // (deck_compare.py's `.*ms=(\d+)`, label_cost_vs_value.py's `.*units=(\d+)`) would otherwise latch
                // onto the last match on the line instead of the job's real totals.
                std::cout << " bottom_msec=" << r.bottom_ms << " bottom_work=" << r.bottom_units;
                // ...and its THREAD CPU share (the part of cpu=), for the suite cost gate's time sanity check (USER
                // 2026-12-28: "we need an approach that can work under contention as well"). Appended after
                // bottom_work= so the gate's `bottom_msec=(\d+) bottom_work=(\d+)` match is unchanged; named without
                // the substrings `ms=` / `units=` for the same greedy-reader reason as above.
                std::cout << " bottom_cpu_msec=" << r.bottom_cpu_ms;
                std::cout << "\n" << std::flush;
            };
            // Per-game partial results go beside the .wins (BatchRunner::PersistOptions). The binary
            // and cards.json are part of every job's identity, so a rebuilt engine or an edited card
            // can never resume from games the old one played.
            BatchRunner::PersistOptions persist;
            persist.dir    = game_log_dir;
            persist.resume = resume;
            {
                const std::filesystem::path exe = ExecutablePath();
                // An unknown executable path is pushed as an unreadable one, which disables resume.
                persist.identity_files.push_back(exe.empty() ? std::filesystem::path("<unknown executable>") : exe);
                persist.identity_files.push_back(cards_json);
            }
            std::vector<BatchJobResult> results =
                BatchRunner::RunManifest(manifest, num_threads, on_job_done, game_trace_dir, persist);
            int total_games = 0;
            for (const BatchJobResult& r : results) { total_games += r.games_played; }
            std::cout << "=== BATCH done (" << results.size() << " jobs, "
                      << total_games << " games) ===\n" << std::flush;
            outhealth::Check(std::cout, "stdout (the per-job result lines)");
            if (gate_probe)
            {
                const UnprunedGateMask live = QueriedGatesMask();
                std::string live_s, dead_s;
                for (int i = 0; i < static_cast<int>(UnprunedGate::_Count); ++i)
                {
                    const char* nm = GateName(static_cast<UnprunedGate>(i));
                    (live.test(static_cast<std::size_t>(i)) ? live_s : dead_s).append(nm).append(" ");
                }
                std::cout << "=== GATE PROBE ===\n  live (sweep these): " << live_s
                          << "\n  dead (skip these):  " << dead_s << "\n" << std::flush;
            }
        }
        catch (const std::exception& e)
        {
            std::cerr << "Error: " << e.what() << "\n";
            return 1;
        }
        // Counters, same as the single-run path below. WITHOUT this an instrumented (-DMTG_PROFILE=ON)
        // batch run emits NO counters and still exits 0 -- a harness parsing them gets a clean, EMPTY
        // cost table, which reads exactly like "the two arms cost the same". That is the conclusion
        // such a measurement is usually run to test, and it cost a full cycle of the Goblins
        // value-leaf cost A/B before the empty table was traced to the mode rather than the build.
        // The trap was sharp because this repo MANDATES pooling long runs into ONE --batch, so the
        // sanctioned instrument was missing from exactly the mode required for the runs big enough to
        // need it -- pushing perf claims back onto wall clock, which is documented to lie here.
        // No-op (expands to nothing) unless MTG_PROFILE is defined, so Release codegen is unchanged.
        PROF_REPORT(std::cerr);
        // A failed output write (see OutputHealth.h) must reach the caller's exit-status gate.
        if (outhealth::Failures().load() > 0)
        {
            std::cerr << "[output] " << outhealth::Failures().load()
                      << " output write(s) FAILED during this batch -- exiting 5 (outputs incomplete)\n";
            return 5;
        }
        return 0;
    }

    std::filesystem::path deck_path    = argv[1];
    std::filesystem::path cards_json   = "src/cards/data/cards.json";
    std::filesystem::path profile_path;
    std::filesystem::path log_dir;
    int      num_games      = 10000;
    int      max_turns      = 8;   // goldfish horizon: wins on turn >8 are not useful data (a
                                   // real game is lost by then; goldfishing can't model control).
                                   // Bounding it also stops the search exploring deep no-early-win
                                   // lines -- override with --max-turns for a genuinely slow deck.
    int      base_game_index = 0;
    int      lookahead_depth = 0;
    int      timeout_ms     = 0;
    bool     depth_provided  = false;      // --depth explicitly given (vs the default 0); feeds ResolvePlaySettings
    bool     budget_provided = false;      // --budget-ms/--timeout-ms explicitly given
    bool     ignore_play_profile = false;  // --ignore-play-profile: bypass a derived value_play lock
    int      num_threads    = 0;
    uint64_t seed           = 0;
    bool     seed_provided  = false;
    bool     diag_depth     = false;
    bool     cast_order_report = false;   // --cast-order-report: print the deck's cast order, then exit
    bool     trace_t1       = false;
    bool        claude_play = false;
    bool        force_exhaustive_keep = false;  // --exhaustive-keep: load the exhaustive keep sidecar
                                                // even under claude-play (which skips it by default)
    std::string choices_str;          // comma-separated plan indices for --claude-play
    bool        play_interactive = false;   // --interactive: viewer persistent-child mode
    bool        choices_then_auto = false;  // --choices-then-auto: search plays on after the prefix
    bool        search_defaults   = false;  // --search-defaults: search-backed resolution defaults (the play viewer)
    bool        search_defaults_defer = false;  // --search-defaults-defer: the same, valued only on a -1 reply (the viewer)
    bool        legacy_passive_opponent_lands = false; // replay references recorded before opponent land play
    bool        legacy_shared_shuffle_ordinal = false; // replay references recorded before the opponent's own shuffle ordinal
    std::string firebreathe_str;      // #4: "turn:count,..." firebreathe-amount side-channel (turn-keyed)
    bool firebreathe_prompt = false;  // #4: --firebreathe-prompt -> exit-70 to ask when a turn is unanswered
    std::string jitte_str;            // Umezawa's Jitte: "turn:count,..." counter-spend side-channel
    bool jitte_prompt = false;        // --jitte-prompt -> exit-70 to ask when a turn is unanswered
    std::string cast_order_str;       // #10: "<ord>:A|B|C;..." cast-order side-channel (main-ordinal-keyed)
    std::string full_enum_str;        // FULL-ENUM: "<ord>:A|B" cards to PIN into the valve (USER 2026-10-03)
    std::string force_attackers_str;  // ref replay: "<turn>:A|B;..." forced-attackers side-channel (turn-keyed)
    std::string tap_pref_str;         // ref replay: "<turn>:<pre|post>:<idx>,..." payment-tap preference
    std::string storage_hold_str;     // #6: "turn:num:val,..." storage tap-vs-charge side-channel
    bool storage_hold_prompt = false; // #6: --storage-hold-prompt -> exit-70 to ask per charged storage land
    bool magus_upkeep_prompt = false; // viewer-only pre-draw Magus activation choice
    int         reveal_count = 0;     // --reveal N: expose top N upcoming draws (claude-play)
    std::string validate_line;        // --validate-line "<spec>": human-play line to reconcile
                                       // at the first un-chosen main phase (tools/play GUI)
    std::string force_mulligan;       // --force-mulligan "<count>:<n1,n2,...>": reconstruct a
                                       // reference's opening hand (claude-play replay), see below
    // Keep-decision probe (--eval-hand "n1;n2;..."): run the EXACT runtime keep predicate
    // (KeepHand, which consults the loaded profile's keep_model) on one constructed opening
    // hand and print keep/mull. Names are ';'-separated (MTG names contain spaces/commas) and
    // must appear in the deck. Used to A/B a keep-model vs static on specific marginal hands
    // (e.g. the 2-lands + 4-Vials hand) without playing a game. --eval-mull/--eval-draw vary
    // the mulligan count and play/draw the decision is asked under.
    std::string eval_hand;
    int         eval_mull    = 0;      // --eval-mull N (London mulligan count so far)
    bool        eval_on_play = true;   // --eval-draw flips to on-the-draw

    // An argument this parser does not consume is IGNORED -- say so. Silently dropping it made a
    // batch-only flag (`--game-log-dir`, which writes no logs here) look accepted, and a trailing
    // value flag with its value missing look applied. A warning, not an error: callers that pass a
    // retired flag keep running exactly as before.
    auto warn_ignored = [](const std::string& a)
    { std::cerr << "[cli] WARNING: argument '" << a << "' is not recognised here (or lacks its value)"
                   " and is IGNORED\n"; };
    for (int i = 2; i < argc; ++i)
    {
        std::string flag = argv[i];
        if (flag == "--cast-order-report")   { cast_order_report = true; continue; }
        if (flag == "--diag-depth")          { diag_depth = true; continue; }
        if (flag == "--trace")               { trace_t1 = true; continue; }
        if (flag == "--claude-play")         { claude_play = true; continue; }
        if (flag == "--interactive")         { play_interactive = true; continue; }   // viewer persistent-child mode (value-less; see ClaudePlayHarness::AwaitMoreChoices)
        if (flag == "--choices-then-auto")   { choices_then_auto = true; continue; } // reference prefix, then the shipped search (see ClaudePlayHarness::then_auto)
        if (flag == "--search-defaults")     { search_defaults = true; continue; }   // Ponder / Preordain / Brainstorm frames default to the search's answer (see ClaudePlayHarness::search_defaults)
        if (flag == "--search-defaults-defer") { search_defaults = true; search_defaults_defer = true; continue; }   // the same, but deferred: frames show the static default + search_deferred (see ClaudePlayHarness::sd_defer)
        if (flag == "--exhaustive-keep")     { force_exhaustive_keep = true; continue; }
        if (flag == "--ignore-play-profile") { ignore_play_profile = true; continue; }
        if (flag == "--eval-draw")           { eval_on_play = false; continue; }
        if (flag == "--storage-hold-prompt") { storage_hold_prompt = true; continue; }   // #6: value-less; parse regardless of position (the else-if chain below is gated on i+1<argc, so a trailing value-less flag would be dropped)
        if (flag == "--magus-upkeep-prompt") { magus_upkeep_prompt = true; continue; }
        if (flag == "--firebreathe-prompt")  { firebreathe_prompt = true; continue; }
        if (flag == "--legacy-combat-swap-defer") { g_play_legacy_combat_swap_defer = true; continue; }   // replay a reference recorded UNDER the 2026-10-06..22 human combat-swap deferral (stamp combat_swap_timing; value-less)
        if (flag == "--legacy-karoo-float")  { g_play_legacy_karoo_float = true; continue; } // replay a reference recorded before the human Karoo tap-in-response float (value-less; see HumanKarooFloatOn)
        if (flag == "--legacy-fetch-immediate") { g_play_legacy_fetch_immediate = true; continue; } // replay references recorded before fetchlands could be held and activated
        if (flag == "--legacy-passive-opponent-lands") { legacy_passive_opponent_lands = true; continue; }
        if (flag == "--legacy-shared-shuffle-ordinal") { legacy_shared_shuffle_ordinal = true; continue; } // replay a reference with no opponent_shuffle_ordinal stamp: the opponent shuffles on the shared search_count (value-less)
        if (flag == "--legacy-human-fetch-hold") { g_play_legacy_human_fetch_hold = true; continue; } // replay references recorded under the human-play fetch hold (no fetch_on_play stamp; see LegacyHumanFetchHoldOn)
        if (flag == "--legacy-pain-pay")     { g_play_legacy_pain_pay = true; continue; }    // replay a reference recorded before the Prevent Damage pain deferral (value-less; see GameLogger.h)
        if (flag == "--legacy-single-damage-step") { g_play_legacy_single_damage_step = true; continue; } // replay a reference recorded before the CR 510.4 two-step combat damage (value-less; see GameLogger.h)
        if (flag == "--legacy-reservoir-auto-fire") { g_play_legacy_reservoir_auto_fire = true; continue; }
        if (flag == "--legacy-orchard-turn-tap") { g_play_legacy_orchard_turn_tap = true; continue; } // replay a reference recorded before Forbidden Orchard's tap trigger (no orchard_tap_trigger stamp): tap each Orchard at main-1 start / on entry (value-less; see GameLogger.h)
        if (flag == "--legacy-cavern-type")  { g_play_legacy_cavern_type = true; continue; }  // replay a reference recorded before Cavern of Souls stored its chosen type (value-less; see GameLogger.h)
        if (flag == "--legacy-spell-copy")   { g_play_legacy_spell_copy = true; continue; }  // replay a reference recorded before the resolved-spell copy id (value-less; see GameLogger.h, Cyclone Q53)
        if (flag == "--legacy-opponent-land-entry") { g_play_legacy_opponent_land_entry = true; continue; } // replay a reference recorded before the opponent's land entry rules (no opponent_land_entry stamp; value-less; see GameLogger.h)
        if (flag == "--legacy-no-free-turns") { g_play_legacy_no_free_turns = true; continue; } // replay a reference recorded with MTG_FREE_TURNS off (no free_turns stamp; value-less; see GameLogger.h)
        if (flag == "--legacy-opponent-spawn-any") { g_play_legacy_opponent_spawn_any = true; continue; } // replay a reference recorded without the opponent-spawn land requirement (no opponent_spawn_land stamp; value-less; see GameLogger.h)
        if (flag == "--legacy-opponent-bounce-opening") { g_play_legacy_opponent_bounce_opening = true; continue; } // replay a reference recorded without the every-game bounceland opening rule (no opponent_bounce_opening stamp; value-less; see GameLogger.h)
        if (flag == "--legacy-gsz-shuffle")  { g_play_legacy_gsz_shuffle = true; continue; } // replay a reference recorded before the Green Sun's Zenith copy-id shuffle (value-less; see GameLogger.h)
        if (flag == "--jitte-prompt")        { jitte_prompt = true; continue; }          // Jitte spend: value-less, same trap as above
        try
        {
            if (i + 1 < argc)
            {
                if (flag == "--games")
                {
                    num_games = std::stoi(argv[++i]);
                }
                else if (flag == "--seed")
                {
                    seed          = std::stoull(argv[++i]);
                    seed_provided = true;
                }
                else if (flag == "--max-turns")
                {
                    max_turns = std::stoi(argv[++i]);
                }
                else if (flag == "--profile")
                {
                    profile_path = argv[++i];
                }
                else if (flag == "--log-dir")
                {
                    log_dir = argv[++i];
                }
                else if (flag == "--game-index")
                {
                    base_game_index = std::stoi(argv[++i]);
                }
                else if (flag == "--choices")
                {
                    choices_str = argv[++i];
                }
                else if (flag == "--firebreathe")
                {
                    // #4 firebreathe-amount side-channel: "turn:count,turn:count" (turn -> pump
                    // activations). Keyed by turn (firebreathing fires once per combat), so it never
                    // touches the positional --choices stream -> existing references replay unchanged.
                    firebreathe_str = argv[++i];
                }
                else if (flag == "--jitte")
                {
                    // Umezawa's Jitte counter-spend side-channel: "turn:count,..." (same format and
                    // turn-keyed discipline as --firebreathe; references without it replay greedy).
                    jitte_str = argv[++i];
                }
                else if (flag == "--tap-pref")
                {
                    // Reference-replay payment-tap preference: "<turn>:<pre|post>:<idx>,...;..."
                    // (the recording's tapped-delta for that main phase). Keyed, never positional.
                    tap_pref_str = argv[++i];
                }
                else if (flag == "--force-attackers")
                {
                    // Reference-replay attacker pin: "<turn>:A|B;<turn>:" (turn -> recorded attacker
                    // names; empty list = attack with nobody). Turn-keyed like --firebreathe, so it
                    // never touches the positional --choices stream; unlisted turns declare naturally.
                    force_attackers_str = argv[++i];
                }
                else if (flag == "--cast-order")
                {
                    // #10 cast-order side-channel: "<ord>:A|B|C;<ord>:X|Y" (main-phase decision ordinal ->
                    // pinned non-sac hand-cast order, pipe-separated names). Keyed by main-phase ordinal, so
                    // it never touches the positional --choices stream -> existing references replay unchanged.
                    cast_order_str = argv[++i];
                }
                else if (flag == "--full-enum")
                {
                    // FULL-ENUM side-channel: "<ord>:A|B;<ord>:X" -- main-phase ordinals whose menu
                    // must keep the named cards' groups, because the valve had dropped the group
                    // carrying the human's rules-legal line there (USER 2026-10-03). Keyed by
                    // ordinal exactly like --cast-order, so it never touches the positional
                    // --choices stream and every existing reference replays unchanged.
                    full_enum_str = argv[++i];
                }
                else if (flag == "--storage-hold")
                {
                    // #6 storage tap-vs-charge side-channel: "turn:idx:val,..." (val 1=hold/charge, 0=allow
                    // tap; idx = land battlefield index). Keyed by (turn, index), so it never touches the
                    // positional --choices stream -> existing references replay unchanged (burst heuristic).
                    storage_hold_str = argv[++i];
                }
                else if (flag == "--reveal")
                {
                    reveal_count = std::stoi(argv[++i]);
                }
                else if (flag == "--validate-line")
                {
                    validate_line = argv[++i];
                }
                else if (flag == "--force-mulligan")
                {
                    // Mulligan reproducibility (claude-play replay): "<count>:<n1,n2,...>" forces
                    // the engine to keep at <count> mulligans and bottom the listed card numbers,
                    // reconstructing a reference's exact opening hand independent of the heuristics.
                    force_mulligan = argv[++i];
                }
                else if (flag == "--eval-hand")
                {
                    eval_hand = argv[++i];
                }
                else if (flag == "--eval-mull")
                {
                    eval_mull = std::stoi(argv[++i]);
                }
                else if (flag == "--depth")
                {
                    lookahead_depth = std::stoi(argv[++i]);
                    depth_provided  = true;
                }
                else if (flag == "--timeout-ms" || flag == "--budget-ms")
                {
                    // Deterministic search budget in "virtual ms" (see SearchBudget).
                    // --timeout-ms kept as a back-compat alias for the same knob.
                    timeout_ms      = std::stoi(argv[++i]);
                    budget_provided = true;
                }
                else if (flag == "--threads")
                {
                    num_threads = std::stoi(argv[++i]);
                }
                else if (flag == "--cards-json")
                {
                    cards_json = argv[++i];
                }
                else { warn_ignored(flag); }
            }
            else { warn_ignored(flag); }
        }
        catch (...)
        {
            std::cerr << "Invalid value for " << flag << ": " << argv[i] << "\n";
            return 1;
        }
    }

    if (!seed_provided)
    {
        std::random_device rd;
        seed = (static_cast<uint64_t>(rd()) << 32) | rd();
    }

    try
    {
        if (!LoadCardsJsonOrFail(cards_json)) { return 1; }

        Decklist deck = DeckLoader::LoadFromFile(deck_path);
        if (cast_order_report) { return RunCastOrderReport(deck, deck_path.string()); }
        std::cout << "Loaded " << deck.mainboard.size() << " mainboard card(s)";
        if (!deck.sideboard.empty())
        {
            std::cout << " + " << deck.sideboard.size() << " sideboard card(s)";
        }
        std::cout << "\n";

        // Auto-detect deckname.profile.json if no explicit --profile was given.
        if (profile_path.empty())
        {
            profile_path = deck_path.parent_path()
                         / (deck_path.stem().string() + ".profile.json");
        }

        MulliganProfile profile;
        if (std::filesystem::exists(profile_path))
        {
            profile = LoadDeckProfile(profile_path);
            std::cerr << "Loaded profile from " << profile_path.string() << "\n";
        }
        // The exhaustive keep sidecar is a large JSON that costs ~68s to parse per launch and
        // dominates claude-play's stateless-replay cost. claude-play is a PLAY-verification tool
        // (can a human out-play the engine / are there play bugs?) where mulligan optimality is
        // irrelevant -- the base profile's static keep still tosses 0-land/flood hands, which is all
        // this needs ("if play is reliable, so is the mulligan table"). So skip the sidecar under
        // claude-play by default; --exhaustive-keep opts back in for the optimal keep hint. The
        // autonomous / batch / scenario paths always load it (unchanged, byte-identical).
        if (!claude_play || force_exhaustive_keep)
        {
            AttachExhaustiveSidecar(profile, profile_path);  // play uses the deck's exhaustive sidecar if present
        }
        AttachEvalSidecar(profile, profile_path);        // ... and its learned mid-game eval sidecar if present
        AttachValueSidecar(profile, profile_path);       // ... and its learned leaf value sidecar if present

        // --eval-hand: one keep/mull decision on a constructed hand via the runtime predicate.
        // Prints "KEEP"/"MULLIGAN" for the given (hand, mull, play/draw) so a keep-model can be
        // A/B'd against static on specific marginal hands. Names must be in the deck (we reuse the
        // real Card instances so all fields are populated exactly as in a real game).
        if (!eval_hand.empty())
        {
            std::vector<Card> hand;
            std::vector<std::string> missing;
            std::stringstream hs(eval_hand);
            std::string nm;
            while (std::getline(hs, nm, ';'))
            {
                size_t b = nm.find_first_not_of(" \t");
                size_t e = nm.find_last_not_of(" \t");
                if (b == std::string::npos) { continue; }
                nm = nm.substr(b, e - b + 1);
                const Card* found = nullptr;
                for (const Card& c : deck.mainboard) { if (c.m_name.str() == nm) { found = &c; break; } }
                if (found) { hand.push_back(*found); }
                else       { missing.push_back(nm); }
            }
            if (!missing.empty())
            {
                std::cerr << "Error: card(s) not in deck: ";
                for (size_t i = 0; i < missing.size(); ++i) { std::cerr << (i ? ", " : "") << missing[i]; }
                std::cerr << "\n";
                return 1;
            }
            AIEngine ai(profile, lookahead_depth, timeout_ms);
            bool keep = ai.ReferenceKeep(hand, eval_mull, eval_on_play);
            std::vector<std::string> names;
            for (const Card& c : hand) { names.push_back(c.m_name.str()); }
            std::sort(names.begin(), names.end());
            std::cout << (keep ? "KEEP" : "MULLIGAN")
                      << "  mull=" << eval_mull
                      << "  " << (eval_on_play ? "on-the-play" : "on-the-draw")
                      << "  hand=[";
            for (size_t i = 0; i < names.size(); ++i) { std::cout << (i ? ", " : "") << names[i]; }
            std::cout << "]\n";
            return 0;
        }

        if (diag_depth)
        {
            RunDepthDivergenceDiagnostic(deck, profile, num_games, seed, max_turns, timeout_ms,
                                         num_threads, log_dir, trace_t1);
            return 0;
        }

        if (claude_play)
        {
            // Human-play mode unrestricts the search's choice heuristics: the human should be
            // able to pick ANY legal tutor/fetch target, X value, Ponder keep/shuffle, dig, and
            // un-gated draw-engine/alt-payload cast -- not just the heuristic-narrowed one. These
            // standing A/B switches widen exactly those gates (see DecisionUnpruned / the order
            // and Ponder enumeration). setenv before any TurnSolver call so the cached getenv
            // reads pick them up. Anything still narrowed is fixed if it turns out to matter.
            //
            // DIAGNOSTIC HATCH (MTG_CLAUDE_PLAY_SHIPPED_PRUNING=1, default unset = unchanged):
            // keep the SHIPPED pruning instead. Needed to ask "what does the real engine actually
            // enumerate / would it pick here?" -- with the widening above, every emitted plan list
            // and `ai_choice` is the UNPRUNED engine's, so claude-play cannot answer a question
            // about a prune gate (e.g. a reference the shipped search loses to the human). Opt-in
            // only, so the play GUI and every reference replay stay byte-identical.
            if (!EnvOn("MTG_CLAUDE_PLAY_SHIPPED_PRUNING"))
            {
                EnvPut("MTG_UNPRUNED", "1", /*overwrite=*/true);
                EnvPut("MTG_PONDER_SEARCH", "1", /*overwrite=*/true);
            }
            // Human play executes EXACTLY the committed plan -- no auto re-solve after a draw, no
            // auto-dig, no auto Land's Edge. Instead the chooser re-fires after any draw so the
            // human re-decides with the revealed cards (a draw "breakpoint"). See ApplyPlanDirect
            // (gated on MTG_HUMAN_PLAY) and AIEngine's external-chooser segment loop.
            EnvPut("MTG_HUMAN_PLAY", "1", /*overwrite=*/true);

            std::vector<int> choices;
            std::stringstream ss(choices_str);
            std::string tok;
            while (std::getline(ss, tok, ','))
            {
                if (!tok.empty()) { choices.push_back(std::stoi(tok)); }
            }
            // --choices-then-auto: the search that takes over must run at the deck's SHIPPED play
            // settings (value_play, else the built-in d5/20), exactly as the goldfish path below
            // resolves them -- the plain claude-play path passes the raw CLI values because its
            // main phases never search.
            // The PREFIX keeps the raw CLI values (the viewer's: --depth 0 unless given): the engine
            // applies these settings only at the hand-back (ClaudePlayHarness::auto_depth).
            int auto_depth = -1, auto_budget_ms = -1;
            if (choices_then_auto)
            {
                try
                {
                    PlaySettings ps = ResolvePlaySettings(profile,
                        depth_provided  ? lookahead_depth : -1,
                        budget_provided ? timeout_ms      : -1,
                        ignore_play_profile);
                    auto_depth     = ps.depth;
                    auto_budget_ms = ps.budget_ms;
                    std::cerr << "[play] depth=" << ps.depth << " budget=" << ps.budget_ms
                              << "ms source=" << ps.source << " (then-auto, from the hand-back)\n";
                }
                catch (const std::exception& e) { std::cerr << "Error: " << e.what() << "\n"; return 1; }
            }
            return RunClaudePlay(deck, profile, seed, base_game_index, max_turns,
                                 lookahead_depth, timeout_ms, choices, reveal_count, log_dir,
                                 validate_line, force_mulligan, firebreathe_str, firebreathe_prompt,
                                 cast_order_str, storage_hold_str, storage_hold_prompt,
                                 magus_upkeep_prompt,
                                 jitte_str, jitte_prompt, force_attackers_str, tap_pref_str,
                                 play_interactive, choices_then_auto, full_enum_str,
                                 auto_depth, auto_budget_ms, legacy_passive_opponent_lands,
                                 legacy_shared_shuffle_ordinal, search_defaults, search_defaults_defer);
        }

        // Forced-mulligan replay (isolates play from mulligan/bottoming): reconstruct a recorded
        // opening hand on the autonomous search. Parse "<count>:<n1,n2,...>"; inert when unset.
        int              fm_count = -1;
        std::vector<int> fm_bottom;
        if (!force_mulligan.empty())
        { ParseForcedMulliganSpec(force_mulligan, fm_count, fm_bottom); }

        // Resolve the effective play settings from the CLI request + the deck's value_play (auto-attached
        // above). Byte-identical whenever --depth or --budget-ms is given (explicit mode reproduces the old
        // CLI defaults); the built-in d5/20 default applies only to a fully-bare run. Prints the resolved
        // (depth,budget,source) to stderr so the play policy is never hidden. See ResolvePlaySettings.
        try
        {
            PlaySettings ps = ResolvePlaySettings(profile,
                depth_provided  ? lookahead_depth : -1,
                budget_provided ? timeout_ms      : -1,
                ignore_play_profile);
            lookahead_depth = ps.depth;
            timeout_ms      = ps.budget_ms;
            std::cerr << "[play] depth=" << ps.depth << " budget=" << ps.budget_ms
                      << "ms source=" << ps.source << "\n";
        }
        catch (const std::exception& e) { std::cerr << "Error: " << e.what() << "\n"; return 1; }

        GoldFishRunner runner;
        // --trace on the NORMAL goldfish path: print the search's own per-candidate T1 win-turn
        // estimates. SetTraceSolve is a process-global and the trace interleaves, so it is only
        // meaningful single-threaded on one game -- which is exactly the repro shape for a
        // reference shortfall ("why did the search pick THAT plan?"). Previously the flag was
        // reachable only via --diag-depth, so the shipped runner could not be asked that question.
        const bool trace_goldfish = trace_t1 && num_games == 1 && num_threads == 1;
        if (trace_goldfish) { TurnSolver::SetTraceSolve(true); }
        RunResult result = runner.Run(deck, num_games, seed, max_turns, profile, log_dir,
                                       base_game_index, lookahead_depth, timeout_ms, num_threads,
                                       fm_count, std::move(fm_bottom));
        if (trace_goldfish) { TurnSolver::SetTraceSolve(false); }

        // Goldfish metric = avg (mean turn-to-win; an unwon game is scored max_turns+1). Win/loss is
        // not reported here: a goldfishing loss is an arbitrary "no lethal by max_turns" threshold,
        // and reporting it makes readers treat it as the priority metric. Lower avg is better.
        // Win/loss reporting belongs to a future 1v1 mode, where it is a real outcome. See ComputeAvgTurns.
        char avgline[32];
        std::snprintf(avgline, sizeof(avgline), "%.4f", result.avg_turns);
        std::cout << "Seed          : " << result.seed << "\n";
        std::cout << "Games played  : " << result.games_played << "\n";
        std::cout << "avg (turns)   : " << avgline
                  << "    [mean turn-to-win, unwon = max_turns+1; lower is better]\n";
        // INFORMATIONAL (USER 2026-11-22: "include the average of the extra turns as a separate number, even if we
        // don't optimize for it"): free turns (MTG_FREE_TURNS) and extra turns taken per game. Printed only when
        // nonzero, so every other run's output is unchanged; never read by the search or the GT.
        if (result.free_turns_total != 0 || result.extra_turns_total != 0)
        {
            const double n = result.games_played > 0 ? static_cast<double>(result.games_played) : 1.0;
            char ftline[96];
            std::snprintf(ftline, sizeof(ftline), "%.4f free + %.4f extra",
                          static_cast<double>(result.free_turns_total) / n,
                          static_cast<double>(result.extra_turns_total) / n);
            std::cout << "turns taken+  : " << ftline << " per game    [informational; avg above is credited]\n";
        }

        // "Infinite life" split (USER feature 2026-09-04, redesigned on review 2026-09-05): going
        // infinite is NOT a win -- the metric above counts actual kills only, and the game plays
        // on to that kill (usually the same turn or the next: the loop grows the outlet body into
        // the finisher). Reported separately as the user asked: how many games proved the loop,
        // and when -- plus the avg KILL turn of those same games so the two numbers can be
        // compared side by side. Printed only when the loop occurred, so every other deck's
        // output is byte-identical.
        if (result.games_inf_life > 0)
        {
            long long s_inf = 0, s_conv = 0; int n_conv = 0;
            for (int i = 0; i < static_cast<int>(result.win_turns.size()); ++i)
            {
                if (result.inf_life_turn[i] < 0) { continue; }
                s_inf += result.inf_life_turn[i];
                if (result.win_turns[i] > 0) { s_conv += result.win_turns[i]; ++n_conv; }
            }
            char b1[32], b2[32];
            std::snprintf(b1, sizeof(b1), "%.4f",
                          static_cast<double>(s_inf) / result.games_inf_life);
            std::snprintf(b2, sizeof(b2), "%.4f",
                          n_conv > 0 ? static_cast<double>(s_conv) / n_conv : 0.0);
            std::cout << "went infinite : " << result.games_inf_life << " of "
                      << result.games_played << " games, avg turn " << b1
                      << "   [not a win; of those, " << n_conv << " converted the kill"
                      << (n_conv > 0 ? std::string(", avg kill turn ") + b2 : std::string())
                      << "]\n";
        }

        // Unwon games (no lethal by max_turns) listed as a REPRO aid -- game index + seed to replay
        // and inspect the slow line -- not as a win/loss metric (which goldfishing does not report).
        int unwon = result.games_played - result.games_won;
        if (unwon > 0)
        {
            std::cout << "Unwon games (repro: --seed <s> --game-index <i> --games 1):\n";
            for (int i = 0; i < static_cast<int>(result.win_turns.size()); ++i)
            {
                if (result.win_turns[i] <= 0)
                {
                    // game = the GLOBAL index (base_game_index + i): it is what --game-index
                    // must carry for the replay to draw the same opponent spawn pattern.
                    std::cout << "  game " << (base_game_index + i)
                              << "  seed " << (result.seed + static_cast<uint64_t>(i)) << "\n";
                }
            }
        }

        if (!log_dir.empty())
        {
            std::cerr << "Game logs written to " << log_dir.string() << "\n";
        }

        PROF_REPORT(std::cerr);
    }
    catch (const std::exception& e)
    {
        std::cerr << "Error: " << e.what() << "\n";
        return 1;
    }

    return 0;
}
