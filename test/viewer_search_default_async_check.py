#!/usr/bin/env python3
"""ASYNC SEARCH-BACKED CANTRIP DEFAULT -- a Brainstorm put-back frame never waits on the search.

USER 2026-12-15, hand-playing Buyback: "Why is casting Brainstorm so insanely slow in the viewer?"

The search-backed default of a Brainstorm put-back frame (and of a Ponder / Preordain own look) values every answer on
8 blind samples, each a rest-of-game playout at the deck's shipped play settings -- hundreds of searches per frame. It
used to run inside the step that emitted the frame and inside the save replay. The contract now (tools/play/DECISIONS.md,
"Search-backed cantrip defaults are asynchronous"):

  ENGINE (--search-defaults-defer, what server.js passes on every step / validate / fallback / save):
    E1  the put-back frame carries the STATIC default, `default_source: "static"`, `search_deferred: true` and no
        `search_values` -- the valuation did not run (its heuristic_default equals the eager static_default, S2);
    E3  a -1 reply still means "the search's pick": the frame after prefix+[-1] under the deferred flag is byte-identical
        to the frame after prefix+[the eager frame's heuristic_default];
    E4  the SAVE replay (full recorded stream, --log-dir) reproduces the reference's result, and every put-back / own-look
        frame in its trace is the deferred frame (no `search_values` anywhere: no valuation ran).
  SERVER (tools/play/server.js, driven through its real helpers by a node script):
    S1  runStepCached (the /api/step path) returns the put-back frame with `search_deferred` and the static default;
    S2  runSearchDefault (/api/search-default -- an eager --search-defaults spawn on the same prefix) returns
        `applies: true` with the search's default and one value per examined card, and a second ask is a cache hit;
    S3  a step to any other frame cancels an in-flight valuation (the promise resolves `search-default-cancelled`);
    S4  saveTrace of the whole game writes a trace whose put-back frames are deferred, and the audit passes.

The game is a committed reference with a Brainstorm (put back: top) frame early in the game. Its recorded picks are
walked with viewer_protocol_check's replay (the stream it resolves for the current engine).

Usage: MTG_BIN=./build/Release/mtg python3 test/viewer_search_default_async_check.py
Cost: ~3 min at MTG_SEARCH_DEFAULT_THREADS=6 (default here): the one eager top-slot valuation (S2) is most of it.

Exit 0 = pass, 1 = a property broke, 2 = setup error (the reference does not replay / the frame was not reached).
"""
import json
import os
import shutil
import subprocess
import sys
import tempfile
import time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "test"))
os.environ.setdefault("MTG_BIN", os.path.join(ROOT, "build", "Release", "mtg"))
MTG = os.path.abspath(os.path.join(ROOT, os.environ["MTG_BIN"]))
os.environ["MTG_BIN"] = MTG
import viewer_protocol_check as vpc          # noqa: E402
import combo_off_replay_hunt as hunt         # noqa: E402

vpc.MTG = MTG
REF = os.environ.get("SDA_REF", "references/Donate/claude_s10_gi9.json")
THREADS = os.environ.get("MTG_SEARCH_DEFAULT_THREADS", "6")


def is_putback(d, slot):
    return isinstance(d, dict) and d.get("type") == "dig" and ("(put back: %s)" % slot) in (d.get("source") or "")


def run(c, picks, flag, log_dir=None):
    argv = [MTG, c["deck"], "--claude-play", "--seed", str(c["seed"]), "--game-index", str(c["gi"]),
            "--max-turns", str(c["mt"]), "--depth", "0", "--profile", c["prof"],
            "--choices", ",".join(str(p) for p in picks)]
    if c["force"] is not None:
        argv += ["--force-mulligan", c["force"]]
    argv += list(c["side"] or [])
    argv += [flag]
    if log_dir:
        argv += ["--log-dir", log_dir]
    env = dict(os.environ)
    env.update(hunt.REPLAY_ENV)
    env["MTG_SEARCH_DEFAULT_THREADS"] = THREADS
    t0 = time.time()
    out = subprocess.run(argv, capture_output=True, text=True, cwd=ROOT, env=env).stdout
    dt = time.time() - t0
    r = hunt.result_of(out)
    if isinstance(r, dict):
        return "result", r, dt
    return "decision", hunt.decision_of(out), dt


def prefix_to(c, pred):
    """The recorded pick prefix that reaches the first frame satisfying `pred` (one persistent unflagged child)."""
    hunt.DECK, hunt.PROF = c["deck"], c["prof"]
    s = hunt.Session(c["seed"], c["gi"], c["force"], list(c["side"] or []), c["mt"])
    res = c["resolved"]
    try:
        for i in range(len(res) + 1):
            kind, obj = s.read()
            if kind != "decision":
                return None
            if pred(obj):
                return list(s.picks)
            if i >= len(res):
                return None
            s.send(res[i])
    finally:
        s.close()
    return None


def strip_volatile(d):
    """A frame minus nothing volatile -- frames are deterministic; kept as a hook for clarity."""
    return json.dumps(d, sort_keys=True)


def side_to_payload(side, force):
    """viewer_protocol_check's side argv -> (the server's request payload, the argv it cannot express).

    --cast-order and --magus-upkeep-prompt have payload fields. The rest (a recorded --tap-pref, legacy recording
    rules, a forced opening hand) are things the live viewer carried by other means when the reference was recorded;
    the node driver appends them to every engine spawn server.js makes (it wraps child_process before requiring
    server.js), so the server's own routing, keys and replays are what is exercised, on the recorded game."""
    p, extra = {}, []
    i = 0
    while i < len(side):
        f = side[i]
        takes = i + 1 < len(side) and not side[i + 1].startswith("--")
        v = side[i + 1] if takes else None
        if f == "--cast-order":
            m = {}
            for entry in v.split(";"):
                if ":" in entry:
                    k, names = entry.split(":", 1)
                    m[k] = names.split("|")
            p["castOrder"] = m
        elif f == "--magus-upkeep-prompt":
            pass                                   # the payload's magusUpkeepPrompt (always true in the viewer)
        else:
            extra += [f] + ([v] if takes else [])
        i += 2 if takes else 1
    if force is not None:
        extra += ["--force-mulligan", force]
    return p, extra


NODE_DRIVER = r"""
const path = require('path'), fs = require('fs'), os = require('os');
const spec = JSON.parse(fs.readFileSync(process.argv[1], 'utf8'));
process.env.MTG_SEARCH_DEFAULT_THREADS = spec.threads;
// The reference's side channels the payload cannot express ride every engine spawn (see side_to_payload).
const cp = require('child_process');
const addExtra = (bin, args) => (bin === spec.bin && Array.isArray(args) ? args.concat(spec.extra) : args);
const realSpawn = cp.spawn, realSpawnSync = cp.spawnSync;
cp.spawn = (bin, args, opts) => realSpawn(bin, addExtra(bin, args), opts);
cp.spawnSync = (bin, args, opts) => realSpawnSync(bin, addExtra(bin, args), opts);
const srv = require(path.join(spec.root, 'tools', 'play', 'server.js'));
const out = {};
(async () => {
  const base = spec.payload;
  const pTop = Object.assign({}, base, { choices: spec.top });
  // S1: the step returns the put-back frame at once, deferred.
  let t0 = Date.now();
  const st = await srv.runStepCached(pTop, null);
  out.s1 = { ms: Date.now() - t0, kind: st.kind, d: st.decision || null };
  if (st.decision) srv.recordFrame(pTop, st.decision);
  // S3 first (cheap): start a valuation, then step past the frame; it must be cancelled.
  const pending = srv.runSearchDefault(pTop);
  out.s3_inflight = srv.searchDefaultInFlight() !== null;
  srv.cancelSearchDefaultUnless(Object.assign({}, base, { choices: spec.top.concat([spec.explicit]) }));
  const c = await pending;
  out.s3 = { kind: c.kind, inflight_after: srv.searchDefaultInFlight() !== null };
  // S2: the async route returns the recommendation; a second ask is a cache hit.
  t0 = Date.now();
  const r = await srv.runSearchDefault(pTop);
  out.s2 = { ms: Date.now() - t0, r };
  t0 = Date.now();
  const r2 = await srv.runSearchDefault(pTop);
  out.s2_cached = { ms: Date.now() - t0, same: JSON.stringify(r) === JSON.stringify(r2) };
  // S4: save the whole game (the live ledger holds the put-back frame recorded above).
  const pAll = Object.assign({}, base, { choices: spec.all });
  const dest = fs.mkdtempSync(path.join(spec.scratch, 'save-'));
  t0 = Date.now();
  const sv = srv.saveTrace(pAll, dest);
  out.s4 = { ms: Date.now() - t0, kind: sv.kind, savedAs: sv.savedAs || null, error: sv.error || null,
             verified: sv.verified, dest };
  if (sv.savedAs) {
    const tr = JSON.parse(fs.readFileSync(path.join(spec.root, sv.savedAs), 'utf8'));
    const decs = (tr.decisions || []).map(e => e.decision || {});
    const pb = decs.filter(d => d.type === 'dig' && /\(put back: (top|second)\)/.test(d.source || ''));
    out.s4.putbacks = pb.length;
    out.s4.putbacks_deferred = pb.filter(d => d.search_deferred === true && d.default_source === 'static'
                                              && !('search_values' in d)).length;
    out.s4.with_values = decs.filter(d => 'search_values' in d).length;
    out.s4.win_turn = tr.win_turn;
  }
  fs.writeFileSync(spec.out, JSON.stringify(out));   // a file, not stdout: process.exit can cut a pipe short
  process.exit(0);
})().catch(e => { fs.writeFileSync(spec.out, JSON.stringify({ fatal: String(e && e.stack || e) })); process.exit(0); });
"""


CLIENT_DRIVER = r"""
const path = require('path'), fs = require('fs');
const { JSDOM } = require('jsdom');
const spec = JSON.parse(fs.readFileSync(process.argv[1], 'utf8'));
const PLAY = path.join(spec.root, 'tools', 'play');
let html = fs.readFileSync(path.join(PLAY, 'index.html'), 'utf8');
html = html.replace('<script src="/linebuild.js"></script>',
                    '<script>\n' + fs.readFileSync(path.join(PLAY, 'linebuild.js'), 'utf8') + '\n</script>');
const reply = spec.reply;
const posted = [];
const dom = new JSDOM(html, { runScripts: 'dangerously', url: 'http://localhost/', beforeParse(w) {
  w.fetch = (u, o) => { posted.push(String(u)); const out = String(u).endsWith('/api/search-default') ? reply
                         : String(u).endsWith('/api/decks') ? { decks: [], serverApi: 6 } : { kind: 'error' };
                        return Promise.resolve({ ok: true, json: () => Promise.resolve(out) }); };
} });
const w = dom.window;
const out = {};
const btnOpt = (h) => { const m = /<button[^>]*data-opt="(-?\d+)"[^>]*>Take the AI/.exec(h); return m ? +m[1] : null; };
(async () => {
  const d = JSON.parse(JSON.stringify(spec.deferred));
  const h0 = w.digPanelHtml(d);
  out.c1 = { computing: /Search recommendation: computing/.test(h0), btn: btnOpt(h0) };
  w.fetchSearchDefault(d);                       // S.decision !== d: patches the frame without a repaint
  out.c2_pending = d._sdPending === true;
  await new Promise(r => setTimeout(r, 50));
  const h1 = w.digPanelHtml(d);
  out.c2 = { posted: posted.filter(u => u.endsWith('/api/search-default')).length, hd: d.heuristic_default,
             searchSub: /AI pick = the search's best answer/.test(h1), computing: /computing/.test(h1),
             btn: btnOpt(h1), values: (h1.match(/≈T/g) || []).length };
  fs.writeFileSync(spec.out, JSON.stringify(out));
  process.exit(0);
})().catch(e => { fs.writeFileSync(spec.out, JSON.stringify({ fatal: String(e && e.stack || e) })); process.exit(0); });
"""


def deferred_ok(d):
    return d.get("search_deferred") is True and d.get("default_source") == "static" and "search_values" not in d


def main():
    fails = []

    def check(cond, msg):
        print(("  ok   " if cond else "  FAIL ") + msg)
        if not cond:
            fails.append(msg)

    if not os.path.isfile(MTG):
        print("setup: no engine binary at %s" % MTG)
        return 2
    c = {}
    ok, kind, detail = vpc.check_reference(os.path.join(ROOT, REF), collect=c)
    if not ok:
        print("setup: %s does not replay (%s: %s)" % (REF, kind, detail))
        return 2
    top = prefix_to(c, lambda d: is_putback(d, "top"))
    if top is None:
        print("setup: no Brainstorm (put back: top) frame reached in %s" % REF)
        return 2
    print("%s: put back (top) at pick %d of %d" % (REF, len(top), len(c["resolved"])))

    # ---- ENGINE ----
    print("ENGINE (--search-defaults-defer vs --search-defaults)")
    k1, d1, t1 = run(c, top, "--search-defaults-defer")
    if k1 != "decision" or not is_putback(d1, "top"):
        print("setup: the put-back frame was not re-emitted (%s)" % k1)
        return 2
    check(deferred_ok(d1), "E1 deferred frame: static default + search_deferred, no search_values (%.1f s)" % t1)
    # E3 at the SECOND slot (cheaper: only the completions of the top pick are valued).
    ti = c["resolved"][len(top)]
    sec = top + [ti]
    k3, d3, _ = run(c, sec, "--search-defaults")
    if k3 != "decision" or not is_putback(d3, "second"):
        print("setup: no (put back: second) frame after the recorded top pick")
        return 2
    ka, da, ta = run(c, sec + [-1], "--search-defaults-defer")
    kb, db, _ = run(c, sec + [d3.get("heuristic_default")], "--search-defaults-defer")
    check(ka == kb and strip_volatile(da) == strip_volatile(db),
          "E3 a -1 reply under the deferred flag takes the search's pick %s (%.1f s, computed on demand)"
          % (d3.get("heuristic_default"), ta))
    # E4 the save replay.
    scratch = tempfile.mkdtemp(prefix="mtg-sdasync-")
    try:
        ld = os.path.join(scratch, "eng")
        os.makedirs(ld)
        k4, r4, t4 = run(c, c["resolved"], "--search-defaults-defer", log_dir=ld)
        rec = json.load(open(os.path.join(ROOT, REF)))
        check(k4 == "result" and r4.get("win_turn") == rec.get("win_turn") and bool(r4.get("won")) == bool(rec.get("won")),
              "E4 the deferred save replay reproduces the result (win_turn %s, %.1f s)"
              % (r4.get("win_turn") if isinstance(r4, dict) else None, t4))
        traces = [f for f in os.listdir(ld) if f.endswith(".json")]
        tr = json.load(open(os.path.join(ld, traces[0]))) if traces else {"decisions": []}
        pbs = [e["decision"] for e in tr.get("decisions", []) if is_putback(e.get("decision"), "top")
               or is_putback(e.get("decision"), "second")]
        vals = [e["decision"] for e in tr.get("decisions", []) if "search_values" in (e.get("decision") or {})]
        check(len(pbs) >= 2 and all(deferred_ok(d) for d in pbs),
              "E4 every put-back frame in the trace is deferred (%d frames)" % len(pbs))
        check(not vals, "E4 no frame in the trace carries search_values (no valuation ran in the save)")

        # ---- SERVER ----
        print("SERVER (tools/play/server.js helpers)")
        payload, extra = side_to_payload(list(c["side"] or []), c["force"])
        # deck = the decklist FILE name, as listDecks sends it
        payload.update({"deck": os.path.basename(c["deck"]), "seed": c["seed"], "gameIndex": c["gi"],
                        "maxTurns": c["mt"], "depth": 0, "magusUpkeepPrompt": True})
        spec = {"root": ROOT, "threads": THREADS, "payload": payload, "extra": extra, "bin": MTG, "top": top,
                "all": c["resolved"], "explicit": d1.get("heuristic_default"), "scratch": scratch,
                "out": os.path.join(scratch, "server_out.json")}
        sp = os.path.join(scratch, "spec.json")
        json.dump(spec, open(sp, "w"))
        env = dict(os.environ, MTG_BIN=MTG, PLAY_PIN_BIN="0", MTG_SEARCH_DEFAULT_THREADS=THREADS)
        env.update(hunt.REPLAY_ENV)          # the plan-space valve the resolved stream was walked at
        p = subprocess.run(["node", "-e", NODE_DRIVER, sp], capture_output=True, text=True, cwd=ROOT, env=env)
        try:
            o = json.load(open(spec["out"]))
        except (OSError, ValueError):
            print("setup: node driver wrote no result (rc %s): %s" % (p.returncode, p.stderr[-800:]))
            return 2
        if "fatal" in o:
            print("setup: node driver failed: %s" % o["fatal"])
            return 2
        # S2's reply IS the eager engine's frame for this prefix (runSearchDefault spawns --search-defaults on it), so
        # it is the reference the deferred frame and the client are checked against.
        d2 = o["s2"]["r"]
        n_ex = len(d1.get("examined") or [])
        sv = d2.get("search_values") or []
        check(d2.get("kind") == "search-default" and d2.get("applies") is True
              and d2.get("default_source") == "search" and len(sv) == n_ex
              and d2.get("decision_index") == d1.get("decision_index")
              and isinstance(d2.get("heuristic_default"), int) and 0 <= d2["heuristic_default"] < n_ex,
              "S2 /api/search-default returns the search's recommendation (%d ms; default %s, static %s, %d values)"
              % (o["s2"]["ms"], d2.get("heuristic_default"), d2.get("static_default"), len(sv)))
        check(d1.get("heuristic_default") == d2.get("static_default"),
              "E1 the deferred frame's default %s is the eager frame's static_default %s"
              % (d1.get("heuristic_default"), d2.get("static_default")))
        s1 = o["s1"]["d"] or {}
        check(o["s1"]["kind"] == "decision" and is_putback(s1, "top") and deferred_ok(s1)
              and s1.get("heuristic_default") == d2.get("static_default"),
              "S1 /api/step returns the put-back frame deferred, static default (%d ms)" % o["s1"]["ms"])
        check(o["s3_inflight"] and o["s3"]["kind"] == "search-default-cancelled" and not o["s3"]["inflight_after"],
              "S3 a step past the frame cancels the in-flight valuation (%s)" % o["s3"]["kind"])
        check(o["s2_cached"]["same"] and o["s2_cached"]["ms"] < 1000,
              "S2 a repeat ask is served from the cache (%d ms)" % o["s2_cached"]["ms"])
        s4 = o["s4"]
        check(s4["kind"] == "result" and s4["savedAs"] and (s4.get("verified") or 0) >= 1
              and s4.get("win_turn") == rec.get("win_turn"),
              "S4 the save succeeds, is audited and is the recorded game (%s verified, win_turn %s, %d ms) %s"
              % (s4.get("verified"), s4.get("win_turn"), s4["ms"], (s4.get("error") or "")[:400]))
        check((s4.get("putbacks") or 0) >= 2 and s4.get("putbacks_deferred") == s4.get("putbacks")
              and s4.get("with_values") == 0,
              "S4 the saved trace's %s put-back frames are deferred; no frame carries search_values (no search ran)"
              % s4.get("putbacks"))

        # ---- CLIENT (index.html's real script in jsdom) ----
        print("CLIENT (index.html put-back modal)")
        # The real reply, except that its pick is moved OFF the static default when the two coincide, so the patch
        # is seen to move the AI-pick tag and the button (the modal must show what the reply says, whichever it is).
        n_ex = len(d1.get("examined") or [])
        want = d2.get("heuristic_default")
        if want == d1.get("heuristic_default") and n_ex > 1:
            want = (want + 1) % n_ex
        reply = {"kind": "search-default", "decision_index": d1.get("decision_index"), "type": "dig",
                 "applies": True, "heuristic_default": want, "default_source": "search"}
        for k in ("static_default", "search_depth", "search_budget_ms", "search_samples", "search_values"):
            reply[k] = d2.get(k)
        cs = os.path.join(scratch, "client.json")
        cout = os.path.join(scratch, "client_out.json")
        json.dump({"root": ROOT, "deferred": d1, "reply": reply, "out": cout}, open(cs, "w"))
        p = subprocess.run(["node", "-e", CLIENT_DRIVER, cs], capture_output=True, text=True, cwd=ROOT)
        try:
            o = json.load(open(cout))
        except (OSError, ValueError):
            print("setup: client driver wrote no result (rc %s): %s" % (p.returncode, p.stderr[-800:]))
            return 2
        if "fatal" in o:
            print("setup: client driver failed: %s" % o["fatal"])
            return 2
        check(o["c1"]["computing"] and o["c1"]["btn"] == d1.get("heuristic_default"),
              "C1 the deferred modal says 'computing' and 'Take the AI's pick' sends the explicit index %s (not -1)"
              % o["c1"]["btn"])
        check(o["c2_pending"] and o["c2"]["posted"] == 1 and o["c2"]["hd"] == want
              and o["c2"]["searchSub"] and not o["c2"]["computing"] and o["c2"]["btn"] == want
              and o["c2"]["values"] >= min(2, n_ex),
              "C2 the async reply patches the modal: search sub-line, %d value tags, button -> %s"
              % (o["c2"]["values"], o["c2"]["btn"]))
    finally:
        shutil.rmtree(scratch, ignore_errors=True)

    print("viewer_search_default_async_check: %s" % ("PASS" if not fails else "%d FAIL" % len(fails)))
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
