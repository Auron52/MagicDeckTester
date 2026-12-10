#pragma once
// THE TWO-PROCESS DUEL's building blocks (stage 1b of docs/design/duel-references.md; the wire is
// docs/design/duel-protocol-v1.md):
//   * ImportScratch -- rebuild a scratch GameState of the OTHER side from its public-state export (spec 3.4), on which
//     the owner's process runs its own decision code (blocks, responses, forecasts) instead of reading the other
//     side's live state (design 3.2 items 3 and 4a);
//   * FrameChannel -- newline-delimited JSON frames over a pair of file descriptors, demultiplexed by session id, so one
//     opponent server hosts many concurrent duels (spec 2);
//   * WireSession -- synchronous request / reply with NESTED callbacks (spec 2: while one side waits for `turn`, the
//     other asks it for its blocks);
//   * SpawnOpponentServer -- the driver's child `mtg --duel-opponent-server` over pipes (POSIX; Windows reports it
//     unsupported for now).
#include "DuelWire.h"

#include <condition_variable>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

struct Decklist;

namespace duel::proc
{
// A scratch state of the exporting side, from its export: SetupGame of its open list (same seed and game index, so
// the card numbers match), then the export's battlefield, graveyards, exile, life, poison and turn fields; the hidden
// zones are the list's cards in no public zone, `hand_n` of them in hand and the rest (trimmed to `library_n`) in the
// library, determinised with `det_seed` (never the exporter's real order: the export does not carry it).
// `other_mainboard` = the IMPORTING side's own open list: the scratch is armed for it exactly as the exporter's real
// state was at the duel's start (ArmCrossSide: the other side's punishers / statics / enter watchers).
// `fidelity` (optional) collects what the rebuild could not reproduce (a size mismatch of the hidden zones).
GameState ImportScratch(const wire::PublicExport& e, const Decklist& deck, std::uint64_t seed, int game_index,
                        std::uint64_t det_seed, const std::vector<Card>& other_mainboard,
                        std::vector<std::string>* fidelity = nullptr);

// Newline-delimited JSON over (in_fd, out_fd). Send is thread-safe. A reader thread (Start) parses every incoming line
// and queues it under its "duel" session id ("" for frames without one); Recv blocks on that queue. A closed or broken
// input ends every Recv with a frame {"t":"eof"}.
class FrameChannel
{
public:
    FrameChannel(int in_fd, int out_fd);
    ~FrameChannel();
    FrameChannel(const FrameChannel&) = delete;
    FrameChannel& operator=(const FrameChannel&) = delete;
    void Start();
    void Send(const wire::json& frame);
    wire::json Recv(const std::string& session);
    // Blocks until a frame arrives for a session not yet seen (server side: a new duel opened); returns its id.
    std::string AcceptNewSession();
    void CloseOutput();

private:
    void ReadLoop();
    int in_fd_ = -1, out_fd_ = -1;
    std::mutex send_mx_;
    std::mutex mx_;
    std::condition_variable cv_;
    std::map<std::string, std::deque<wire::json>> inbox_;
    std::deque<std::string> fresh_;          // sessions seen for the first time, not yet accepted
    std::map<std::string, bool> known_;
    bool eof_ = false;
    std::thread reader_;
};

// One duel's end of the conversation. `Call` sends a request and waits for its reply; any REQUEST that arrives
// meanwhile (a nested callback) is answered by the handler first. `Serve` (server side) waits for the next request
// and answers it; it returns false on `close` / `bye` / end of input.
class WireSession
{
public:
    using Handler = std::function<wire::json(const std::string& type, const wire::json& request)>;
    WireSession(FrameChannel& ch, std::string id) : ch_(ch), id_(std::move(id)) {}
    void SetHandler(Handler h) { handler_ = std::move(h); }
    wire::json Call(const std::string& type, wire::json payload);
    bool Serve();
    const std::string& Id() const { return id_; }

private:
    void Answer(const wire::json& req);
    FrameChannel& ch_;
    std::string id_;
    int next_id_ = 1;
    Handler handler_;
};

// The driver's opponent server child: `exec_path --duel-opponent-server` with its stdin / stdout on pipes. Throws
// std::runtime_error where unsupported (Windows, for now) or when the spawn fails.
struct ServerChild
{
    int pid = -1;
    std::unique_ptr<FrameChannel> ch;
};
ServerChild SpawnOpponentServer(const std::string& exec_path, const std::vector<std::string>& extra_args = {});
}  // namespace duel::proc
