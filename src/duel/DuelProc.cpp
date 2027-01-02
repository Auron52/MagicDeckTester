// The two-process duel's building blocks (DuelProc.h).
#include "NcKeepCond.h"
#include "DuelProc.h"

#include "../core/GameState.h"
#include "../core/SpellEffects.h"   // RefreshTypeStatics
#include "DuelChannel.h"            // SampleFaceDownHiddenCards
#include "../deck/DeckLoader.h"
#include "../runner/GoldFishRunner.h"

#include <algorithm>
#include <cerrno>
#include <cstring>
#include <set>
#include <stdexcept>

#ifndef _WIN32
#include <signal.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace duel::proc
{
GameState ImportScratch(const wire::PublicExport& e, const Decklist& deck, std::uint64_t seed, int game_index,
                        std::uint64_t det_seed, const std::vector<Card>& other_mainboard,
                        std::vector<std::string>* fidelity)
{
    GameState s = GoldFishRunner::SetupGame(deck, seed, game_index);
    GoldFishRunner::PopulateOpponentSpawns(s, game_index);
    PrepareDuelState(s);
    ArmCrossSide(s, other_mainboard);   // as the exporter's real state was armed (RunDuel's side setup)
    // The hidden pool: every card of the list (as SetupGame numbered it) in no public zone of the export.
    std::vector<Card> all;
    for (Card& c : s.players[0].hand) { all.push_back(std::move(c)); }
    for (const Card& c : s.players[0].library) { all.push_back(c); }
    {
        // The sideboard as the export holds it; a card a wish took into the game joins the pool (it is in no public
        // zone only while it sits in the hand or the library).
        const std::multiset<int> keep(e.sideboard.begin(), e.sideboard.end());
        std::multiset<int> seen;
        std::vector<Card> sb;
        for (Card& c : s.players[0].sideboard)
        {
            if (seen.count(c.m_number) < keep.count(c.m_number)) { seen.insert(c.m_number); sb.push_back(std::move(c)); }
            else { all.push_back(std::move(c)); }
        }
        s.players[0].sideboard = std::move(sb);
    }
    std::set<int> face_numbers;
    for (const Permanent& p : e.perms)
    {
        if (p.owner_index == 0 && p.card.m_name.str() == "Face-down creature")
        { face_numbers.insert(p.card.m_number); }
    }
    for (const wire::json& se : e.stack)
    {
        if (se.value("controller", -1) == 0 && se.at("source").value("name", std::string()) == "Face-down creature")
        { face_numbers.insert(se.at("source").at("n").get<int>()); }
    }
    std::vector<Card> face_reals;
    if (!face_numbers.empty())
    {
        for (const Card& c : all)
        { if (face_numbers.erase(c.m_number) != 0) { face_reals.push_back(c); } }
    }
    std::set<int> pub;
    for (const Permanent& p : e.perms) { if (p.owner_index == 0 && !p.is_token) { pub.insert(p.card.m_number); } }
    for (const Card& c : e.seat[0].graveyard) { pub.insert(c.m_number); }
    for (const Card& c : e.exile) { pub.insert(c.m_number); }
    for (const StagedCard& c : e.seat[0].staged) { pub.insert(c.card.m_number); }
    for (const SuspendedCard& c : e.seat[0].suspended) { pub.insert(c.card.m_number); }
    for (int n : e.limbo) { pub.insert(n); }   // in no zone (the spell being cast, an expired staged card): not hidden
    std::vector<Card> hidden;
    for (Card& c : all) { if (pub.count(c.m_number) == 0) { hidden.push_back(std::move(c)); } }
    Player& me = s.players[0];
    me.hand.clear();
    me.library = Library{};
    const std::size_t want = static_cast<std::size_t>(std::max(0, e.seat[0].hand_n) + std::max(0, e.seat[0].library_n));
    if (fidelity != nullptr && hidden.size() != want)
    {
        fidelity->push_back("hidden pool " + std::to_string(hidden.size()) + " cards, export holds "
                            + std::to_string(want));
    }
    // NC PUBLIC CARD KNOWLEDGE (t_nc_known; docs/design/duel-nc.md 7.5): the hand cards and the revealed top the importer
    // knows go back where they are, flagged as in the exporter's state, so Determinise keeps them as it keeps them on a
    // copy of the real state in-process (the split == in-process bar). Each takes its number's card out of the pool.
    // Without t_nc_known the import is unchanged (the nc_known=off arm and the clairvoyant arm).
    bool top_known = false;
    if (t_nc_known)
    {
        auto take = [&](const Card& kc) -> bool
        {
            for (std::size_t i = 0; i < hidden.size(); ++i)
            {
                if (hidden[i].m_number != kc.m_number) { continue; }
                hidden.erase(hidden.begin() + static_cast<std::ptrdiff_t>(i));
                return true;
            }
            if (fidelity != nullptr) { fidelity->push_back("known card " + std::to_string(kc.m_number) + " not in the hidden pool"); }
            return false;
        };
        for (const Card& kc : e.seat[0].known_hand)
        {
            if (static_cast<int>(me.hand.size()) < e.seat[0].hand_n && take(kc)) { me.hand.push_back(kc); }
        }
        if (!e.seat[0].known_top.empty() && e.seat[0].library_n > 0 && take(e.seat[0].known_top.front()))
        {
            me.library.push_back(e.seat[0].known_top.front());
            top_known = true;
        }
    }
    std::size_t k = 0;
    for (; k < hidden.size() && static_cast<int>(me.hand.size()) < e.seat[0].hand_n; ++k) { me.hand.push_back(hidden[k]); }
    for (; k < hidden.size() && static_cast<int>(me.library.size()) < e.seat[0].library_n; ++k)
    { me.library.push_back(hidden[k]); }
    if (top_known) { me.library.NoteKnownAt(0); }
    // The battlefield first: Determinise reads it for HandRevealed (Telepathy, duel-nc.md 7.8: a revealed hand is kept
    // whole, as on the real state in-process); nothing else in it reads the battlefield.
    s.battlefield = e.perms;
    // A public face-down object is a generic 2/2, but its card is still in the unknown multiset. The setup deck's
    // number map is used only to restore that multiset before a fresh face identity is sampled; its true assignment
    // must not decide which Morph names remain in the scratch hand/library.
    SampleFaceDownHiddenCards(s, 0, det_seed, face_reals);
    if (nckeep::t_keepcond || nckeep::t_landmiss)
    {
        // nckeep (duel-nc.md 7.9): what the in-process model reads off the real state, before the determinisation -- the
        // keep evidence, the public zones' hand marks (graveyard, exile; the stack follows below, and PlayForecast
        // re-samples on the complete import), and the hidden hand's private-entry stamp (the rebuilt hidden cards are
        // fresh deck cards; every hidden hand card of the exporter entered privately, or it would be in known_hand).
        me.nc_keep_info = static_cast<std::uint8_t>(e.seat[0].nc_keep_info);
        me.nc_priv_draws = static_cast<std::uint8_t>(e.seat[0].nc_priv_draws);
        me.nc_landmiss = static_cast<std::uint8_t>(e.seat[0].nc_landmiss);
        me.nc_unspent = static_cast<std::uint8_t>(e.seat[0].nc_unspent);   // idea-worlds A
        if ((me.nc_keep_info & 0x80u) != 0)
        { for (Card& c : me.hand) { if (!(c.m_public_known || c.m_is_staged)) { c.m_priv_hand = true; } } }
        me.graveyard = e.seat[0].graveyard;
        s.exile = e.exile;
    }
    if (t_nc_known && e.seat[0].hand_revealed && !HandRevealed(s, 0) && static_cast<int>(me.hand.size()) == e.seat[0].hand_n)
    {
        // The hand is revealed to the importer by a revealer the exported battlefield does not show yet (ExportOf's
        // `reveal_hand`: the forecaster's own Telepathy before the exporter's first turn). Determinise keeps it whole, as
        // it does when HandRevealed holds: the hand stays out of the pool and only the library is shuffled.
        std::vector<Card> hand = std::move(me.hand);
        me.hand.clear();
        Determinise(s, 0, det_seed);
        me.hand = std::move(hand);
    }
    else { Determinise(s, 0, det_seed); }
    s.exile = e.exile;
    s.stack.clear();
    for (const wire::json& se : e.stack) { s.stack.push_back(wire::StackEntryFromJson(s, se)); }
    for (int i = 0; i < 2; ++i)
    {
        Player& pl = s.players[static_cast<std::size_t>(i)];
        const wire::ExportSeat& st = e.seat[i];
        pl.life = st.life;
        pl.poison_counters = st.poison;
        pl.graveyard = st.graveyard;
        pl.lands_played_this_turn = st.lands_played;
        pl.cards_drawn_this_turn = st.cards_drawn;
        pl.life_gained_this_turn = st.life_gained;
        pl.energy_counters = st.energy;
        pl.named_recast_casts = st.named_recast_casts;   // W1-3
        if (i == 0)   // nckeep (duel-nc.md 7.9): 0 unless the exporter's side tracks the keep evidence
        {
            pl.nc_keep_info = static_cast<std::uint8_t>(st.nc_keep_info);
            pl.nc_priv_draws = static_cast<std::uint8_t>(st.nc_priv_draws);
            pl.nc_landmiss = static_cast<std::uint8_t>(st.nc_landmiss);
            pl.nc_unspent = static_cast<std::uint8_t>(st.nc_unspent);   // idea-worlds A
        }
        pl.staged_cards = st.staged;
        pl.suspended_cards = st.suspended;
        if (i == 1) { pl.library.assign(st.library.begin(), st.library.end()); }   // the projected library (ExportSeat)
        if (i == 1 && st.zone_hand_on)   // W3-LDF: the zone-view hand (ExportSeat::zone_hand)
        {
            pl.hand = st.zone_hand;
            s.duel_send_zones = static_cast<std::uint8_t>(s.duel_send_zones | kZoneRecvHand);
        }
    }
    s.next_token_number = e.next_token_number;
    s.boundary_dredge_active = e.boundary_dredge_active;
    s.opponent_library_dealt = e.opponent_library_dealt;
    s.duel_opp_searched = e.duel_opp_searched;
    s.duel_lent = e.lent;   // W3-MODAL review (C8): the exporter's lent permanents (ReturnLentCard reads them)
    s.pending_extra_turns = static_cast<decltype(s.pending_extra_turns)>(e.pending_extra_turns);
    s.extra_turns_taken = static_cast<decltype(s.extra_turns_taken)>(e.extra_turns_taken);
    s.in_extra_turn = e.in_extra_turn;
    s.deck_has_islandize = s.deck_has_islandize || e.islandize_seen;   // a stamp: true is always sound
    s.turn_number = e.turn;
    s.active_player_index = e.active;
    s.on_the_play = e.on_the_play;
    s.phase = static_cast<decltype(s.phase)>(e.phase);
    s.step = static_cast<decltype(s.step)>(e.step);
    s.spells_cast_this_turn = e.spells_cast;
    s.duel_exch_casts_this_turn = static_cast<std::int16_t>(e.exch_casts);   // S1: the storm count's exchange part
    s.lib_searches[0] = static_cast<std::uint8_t>(e.lib_search);   // XDECK-2: the exporter's true search mark (Mill M-C2)
    s.search_count = e.search_count;
    if (s.deck_has_type_statics) { RefreshTypeStatics(s); }
    return s;
}

// ---- FrameChannel ---------------------------------------------------------------------------------------------------
FrameChannel::FrameChannel(int in_fd, int out_fd) : in_fd_(in_fd), out_fd_(out_fd) {}

FrameChannel::~FrameChannel()
{
    CloseOutput();
    if (reader_.joinable()) { reader_.join(); }
#ifndef _WIN32
    if (in_fd_ >= 0) { ::close(in_fd_); }
#endif
}

void FrameChannel::Start() { reader_ = std::thread([this] { ReadLoop(); }); }

void FrameChannel::CloseOutput()
{
    std::lock_guard<std::mutex> lk(send_mx_);
#ifndef _WIN32
    if (out_fd_ >= 0) { ::close(out_fd_); out_fd_ = -1; }
#endif
}

void FrameChannel::Send(const wire::json& frame)
{
    std::string line = frame.dump();
    line.push_back('\n');
    std::lock_guard<std::mutex> lk(send_mx_);
#ifndef _WIN32
    const char* p = line.data();
    std::size_t left = line.size();
    while (left > 0)
    {
        const ssize_t w = ::write(out_fd_, p, left);
        if (w < 0 && errno == EINTR) { continue; }
        if (w <= 0) { throw std::runtime_error(std::string("duel wire: write failed: ") + std::strerror(errno)); }
        p += w;
        left -= static_cast<std::size_t>(w);
    }
#else
    (void)line;
    throw std::runtime_error("duel wire: not supported on Windows yet");
#endif
}

void FrameChannel::ReadLoop()
{
    std::string buf;
    char tmp[65536];
    for (;;)
    {
#ifndef _WIN32
        const ssize_t r = ::read(in_fd_, tmp, sizeof tmp);
        if (r < 0 && errno == EINTR) { continue; }
        if (r <= 0) { break; }
        buf.append(tmp, static_cast<std::size_t>(r));
#else
        break;
#endif
        std::size_t nl;
        while ((nl = buf.find('\n')) != std::string::npos)
        {
            const std::string line = buf.substr(0, nl);
            buf.erase(0, nl + 1);
            if (line.empty()) { continue; }
            wire::json f = wire::json::parse(line, nullptr, /*allow_exceptions=*/false);
            if (f.is_discarded()) { f = wire::json{ { "t", "error" }, { "msg", "unparseable frame" } }; }
            const std::string sid = f.value("duel", std::string());
            std::lock_guard<std::mutex> lk(mx_);
            if (!known_.count(sid)) { known_[sid] = true; if (!sid.empty()) { fresh_.push_back(sid); } }
            inbox_[sid].push_back(std::move(f));
            cv_.notify_all();
        }
    }
    std::lock_guard<std::mutex> lk(mx_);
    eof_ = true;
    cv_.notify_all();
}

wire::json FrameChannel::Recv(const std::string& session)
{
    std::unique_lock<std::mutex> lk(mx_);
    cv_.wait(lk, [&] { return eof_ || !inbox_[session].empty(); });
    if (inbox_[session].empty()) { return wire::json{ { "t", "eof" } }; }
    wire::json f = std::move(inbox_[session].front());
    inbox_[session].pop_front();
    return f;
}

std::string FrameChannel::AcceptNewSession()
{
    std::unique_lock<std::mutex> lk(mx_);
    cv_.wait(lk, [&] { return eof_ || !fresh_.empty(); });
    if (fresh_.empty()) { return std::string(); }
    std::string s = fresh_.front();
    fresh_.pop_front();
    return s;
}

// ---- WireSession ----------------------------------------------------------------------------------------------------
void WireSession::Answer(const wire::json& req)
{
    const std::string t = req.value("t", std::string());
    wire::json reply;
    try
    {
        if (!handler_) { throw wire::ProtocolGap("no handler for '" + t + "'"); }
        reply = handler_(t, req);
        if (!reply.is_object()) { reply = wire::json::object(); }
        if (!reply.contains("t")) { reply["t"] = t + ".ok"; }
    }
    catch (const wire::ProtocolGap& g)
    {
        reply = { { "t", "error" }, { "code", "protocol-gap" }, { "msg", g.what() } };
    }
    catch (const std::exception& ex)
    {
        reply = { { "t", "error" }, { "code", "exception" }, { "msg", ex.what() } };
    }
    reply["v"] = wire::kVersion;
    reply["duel"] = id_;
    reply["re"] = req.at("id");
    ch_.Send(reply);
}

wire::json WireSession::Call(const std::string& type, wire::json payload)
{
    if (!payload.is_object()) { payload = wire::json::object(); }
    const int my = next_id_++;
    payload["v"] = wire::kVersion;
    payload["t"] = type;
    payload["id"] = my;
    if (!id_.empty()) { payload["duel"] = id_; }
    ch_.Send(payload);
    for (;;)
    {
        wire::json f = ch_.Recv(id_);
        const std::string t = f.value("t", std::string());
        if (t == "eof") { throw std::runtime_error("duel wire: the peer closed during '" + type + "'"); }
        if (f.contains("re"))
        {
            if (f["re"].get<int>() != my)
            { throw std::runtime_error("duel wire: reply " + f["re"].dump() + " while waiting for " + std::to_string(my)); }
            if (t == "error")
            {
                const std::string code = f.value("code", std::string());
                const std::string msg = "duel wire: '" + type + "' failed: " + f.value("msg", std::string());
                if (code == "protocol-gap") { throw wire::ProtocolGap(msg); }
                throw std::runtime_error(msg);
            }
            return f;
        }
        Answer(f);   // a nested callback
    }
}

bool WireSession::Serve()
{
    wire::json f = ch_.Recv(id_);
    const std::string t = f.value("t", std::string());
    if (t == "eof" || t == "bye") { return false; }
    if (!f.contains("id")) { return true; }   // a stray reply: nothing waits for it
    Answer(f);
    return t != "close";
}

// ---- the server child -------------------------------------------------------------------------------------------------
ServerChild SpawnOpponentServer(const std::string& exec_path, const std::vector<std::string>& extra_args)
{
#ifdef _WIN32
    (void)exec_path;
    (void)extra_args;
    throw std::runtime_error("the two-process duel is not supported on Windows yet");
#else
    int to_child[2], from_child[2];
    if (::pipe(to_child) != 0 || ::pipe(from_child) != 0)
    { throw std::runtime_error(std::string("pipe: ") + std::strerror(errno)); }
    const pid_t pid = ::fork();
    if (pid < 0) { throw std::runtime_error(std::string("fork: ") + std::strerror(errno)); }
    if (pid == 0)
    {
        ::dup2(to_child[0], 0);
        ::dup2(from_child[1], 1);
        ::close(to_child[0]); ::close(to_child[1]);
        ::close(from_child[0]); ::close(from_child[1]);
        std::vector<const char*> argv{ exec_path.c_str(), "--duel-opponent-server" };
        for (const std::string& a : extra_args) { argv.push_back(a.c_str()); }
        argv.push_back(nullptr);
        ::execv(exec_path.c_str(), const_cast<char* const*>(argv.data()));
        ::_exit(127);
    }
    ::close(to_child[0]);
    ::close(from_child[1]);
    ::signal(SIGPIPE, SIG_IGN);   // a dead child shows as a write error, not a killed driver
    ServerChild c;
    c.pid = pid;
    c.ch = std::make_unique<FrameChannel>(from_child[0], to_child[1]);
    c.ch->Start();
    return c;
#endif
}
}  // namespace duel::proc
