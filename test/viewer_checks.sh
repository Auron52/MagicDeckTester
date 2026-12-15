#!/bin/bash
# Viewer sanity checks for the play GUI (tools/play) -- split OUT of the regression suite.
#
# These guard the engine<->GUI contract and the frontend line-rebuild logic. They are
# deck-agnostic and change INFREQUENTLY (only when tools/play/, the decision-JSON emitter,
# or the saved reference set changes), and the protocol layer is MULTI-MINUTE (~35 min full)
# because it re-invokes the binary once per replayed step. That cost + rarity makes them a
# poor fit for the per-commit smoke/regression flow (they dominated its budget and, worse,
# their binary-driven protocol replay could HANG the whole suite before the deck batch ran).
# So they live here and run ON DEMAND -- after touching the viewer, the emitter, or a
# reference -- not on every regression.
#
# Two layers (either can fail the run; a CONTRACT break exits non-zero so this can gate CI):
#   * decision-type coverage (frontend) -- viewer_decision_types_check.js pins the viewer's
#     SUBDECISIONS whitelist against every decision type src/main.cpp can emit. A type missing
#     there hides the panel outright, so the decision is unanswerable and the game stalls on a
#     dead board -- how lackey_put/echo/land_entry each shipped inert. Static, milliseconds.
#   * deck maturity (frontend) -- viewer_deck_beta_check.js pins the alpha/beta/stable grading: a deck
#     missing a piece of its apparatus, or not yet green on 30+ references, must say so in the picker.
#     Silent when it rots (an unfinished deck simply reads "stable"), hence a gate.
#     Static, milliseconds, no binary.
#   * line-build (frontend) -- viewer_linebuild_check.js drives the REAL browser queue logic
#     (tools/play/linebuild.js): can the GUI still rebuild every line the user actually played?
#     Sub-second, needs node, no binary.
#   * client (frontend, in a DOM) -- viewer_client_check.js loads index.html's own script in jsdom
#     and plays games through the GUI's entry points. The only layer that RENDERS the decision
#     panels, so it is the only one that can see a panel that throws (a dead modal = a frozen
#     game). Needs node + jsdom + the binary; ~2 min.
#   * human line order (engine) -- human_line_order_check.py commits one line under several
#     --cast-order pins and asserts the engine applied the human's DECLARED sequence, casts and
#     board activations interleaved. Needs python3 + the binary; seconds. The only layer that can
#     see the realised order at all (see its header).
#   * manual tap/pay (engine) -- manual_tap_check.py commits one line with and without hand-forced
#     `tap=` tokens and asserts the human's allocation is performed exactly as declared, that no
#     pre-tap means the ENGINE still allocates, and that an impossible tap is rejected with a
#     reason. Needs python3 + the binary; seconds. Nothing else can see it: the fallback is
#     human-play-only and default-inert, and the float it makes is spent by the next payment (see
#     its header). SKIPS itself when the board it drives is not reachable.
#   * REFERENCE SAFETY (server<->git) -- viewer_reference_backup_check.js: backup copy outside the
#     repo, references-autosave commit + push, push-failure reporting, startup scan, linked-worktree
#     refusal. Scratch repos only; ~10 s.
#   * SAVE parity (server<->engine) -- viewer_save_parity_check.js drives real games through
#     server.js's own step entry point and then SAVES them, asserting the save's fresh full-stream
#     replay reproduces the live session decision-for-decision. The only layer that runs /api/save
#     at all: a save re-runs the whole choice stream in a NEW process, so a mid-session rebuild (or
#     a side channel that stops threading through) publishes a game nobody played, under the right
#     name, with no error -- which is exactly what happened on 2026-09-10. Needs node + the binary;
#     ~15 s.
#   * line macros (engine) -- viewer_line_macros_check.py asserts that a `need=<COLOURS>` declaration
#     (the colours the human's still-queued continuation wants) diverts exactly ONE ETB-untap pick,
#     does nothing when the demand is already served, and is a real off switch; plus that a fused
#     "Investigate & crack" really makes a Clue and that the deferred crack is reachable on the frame
#     the investigate produces. Needs python3 + the binary; seconds. Nothing else can see it: the
#     declaration is human-play-only and default-inert, and yield order and demand order usually
#     agree, so the end-of-turn board cannot tell a steered untap from a lucky one (see its header).
#     SKIPS itself when the board shape it drives is not reachable.
#   * pay line colour (engine) -- pay_line_color_check.py commits the user's seed-6 turn-4 line and
#     asserts its last segment's generic pips respect the LINE's remaining coloured demand: the
#     choice source taps the colour a later cast still owes, and the generic pip eats the surplus
#     colour. Both halves are human-play-only, so nothing else in the suite can witness them, and no
#     SAVED reference plays this line. Pins both `=0` hatches -- either defect alone reproduces the
#     bug. Needs python3 + the binary; ~3 s. SKIPS itself when the board is not reachable.
#   * cast-order truth (engine) -- cast_order_truth_check.py asserts a plan's advertised cast order
#     IS the order it applies, and that the display cap keeps the canonical ordering as a cast set's
#     representative. Human-play-only on both counts (the ordering search is unpruned-gated; the
#     protocol sweep runs uncapped), so no other layer can witness either. Needs python3 + the
#     binary; ~5 s. SKIPS itself when the frame is not reachable.
#   * protocol (engine<->GUI) -- viewer_protocol_check.py replays each reference's chosen plan
#     indices through the binary and asserts the decision-JSON contract holds (well-formed,
#     valid index, clean terminal). Needs python3 + the binary. FULL sweep ~35 min; --sample
#     runs one reference per deck (fast contract sanity across every archetype).
#     Runs --strict (2026-09-11): a reference that replays to a DIFFERENT outcome (play-drift) or
#     whose recorded plan the engine stopped offering on an identical hand (ENUM-GAP) FAILS this
#     script, exactly as test/regression.sh already runs it. A saved reference is the user's own
#     hand-played game and its win turn is invariant: the same clicks replaying to a different turn
#     means the ENGINE changed under them, never that the file needs re-saving. It was informational
#     before, and EDF claude_s9_gi8 sat at T4->T8 through several green runs of this script until
#     two agents found it by hand (BankableMana ignoring the floating pool, Session 15e).
#
# Usage (from repo root, after building Release):
#   bash test/viewer_checks.sh               # full: line-build + protocol (all refs, ~35 min)
#   bash test/viewer_checks.sh --sample      # line-build + protocol SAMPLE (one ref/deck, fast)
#   bash test/viewer_checks.sh --line-only   # frontend line-build only (sub-second, no binary)
#   MTG_BIN=<path> bash test/viewer_checks.sh   # override the binary the protocol check drives
set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BIN="${MTG_BIN:-}"
if [ -z "$BIN" ]; then BIN=./build/Release/mtg.exe; [ -f "$BIN" ] || BIN=./build/Release/mtg; fi

MODE=full
for a in "$@"; do
  case "$a" in
    --sample)    MODE=sample ;;
    --line-only) MODE=line ;;
    -h|--help)   sed -n '2,26p' "$0"; exit 0 ;;
    *) echo "unknown arg: $a (see --help)" >&2; exit 2 ;;
  esac
done

rc=0

# 0) Decision-type coverage (node). Static, milliseconds, no binary -- run first so a
#    whole decision type being unanswerable is reported before the slower layers.
if command -v node >/dev/null 2>&1 && [ -f "$HERE/viewer_decision_types_check.js" ]; then
  echo "--- viewer decision-type coverage (frontend) ---"
  if node "$HERE/viewer_decision_types_check.js"; then :; else
    echo "FAIL: an engine decision type is missing from the viewer's SUBDECISIONS whitelist."
    rc=1
  fi
fi

# 0b) Reveal/log parity (node). Static, milliseconds -- pins "what the viewer history shows, the
#     log records". Broken once in each direction (see the check's header), hence a gate.
if command -v node >/dev/null 2>&1 && [ -f "$HERE/reveal_log_parity_check.js" ]; then
  echo "--- reveal/log parity (engine) ---"
  if node "$HERE/reveal_log_parity_check.js"; then :; else
    echo "FAIL: a reveal can reach the viewer without reaching the saved game log."
    rc=1
  fi
fi

# 0c) Deck maturity / alpha-beta-stable grading (node). Static, milliseconds, no binary. Every
#     failure mode here reads as GOOD news -- a rule that stops firing silently promotes an
#     unfinished deck to the top tier -- so it is a gate rather than an informational print. Also
#     prints the current split, which is the fastest way to see where each deck stands.
if command -v node >/dev/null 2>&1 && [ -f "$HERE/viewer_deck_beta_check.js" ]; then
  echo "--- viewer deck maturity (alpha / beta / stable) ---"
  if node "$HERE/viewer_deck_beta_check.js"; then :; else
    echo "FAIL: the viewer's alpha/beta/stable grading disagrees with the decks' actual artifacts."
    rc=1
  fi
fi

# 0c2) Reference REVIEW viewer (node + jsdom, no binary, ~1 s). tools/replay/review.html over the real
#      review_server.js routes on a synthetic fixture: verdicts are stamped with the search line they
#      judged and go stale when it changes, identical turns fold, /review/ cannot escape its directory.
if command -v node >/dev/null 2>&1 && [ -f "$HERE/review_viewer_check.js" ]; then
  echo "--- reference review viewer ---"
  if node "$HERE/review_viewer_check.js"; then :; else
    echo "FAIL: the reference review viewer (tools/replay/review.html / review_server.js) is broken."
    rc=1
  fi
fi

# 0d) REFERENCE SAFETY (node + git; the route layer also uses the binary and SKIPS without it).
#     ~10 s. Pins tools/play/refsafe.js: every saved reference is copied OUT of the repo, committed to
#     the references-autosave branch with plumbing (working tree / index / HEAD untouched) and pushed;
#     a push failure surfaces in the save response; the startup scan protects stray references; and
#     the server refuses to LISTEN from a linked worktree. Exists because a week of the user's
#     hand-played references was lost with a scratch checkout on 2026-10-05 -- all against scratch
#     repos, never the real one. Runs in every mode, --line-only included: it is cheap.
if command -v node >/dev/null 2>&1 && [ -f "$HERE/viewer_reference_backup_check.js" ]; then
  echo "--- viewer reference safety (backup + autosave branch + push + worktree refusal) ---"
  if MTG_BIN="$BIN" node "$HERE/viewer_reference_backup_check.js"; then :; else
    echo "FAIL: a saved reference game is no longer protected outside the working tree."
    rc=1
  fi
fi

# 0b) DECK SELECTION check (node + jsdom). Sub-second, no binary. The deck list is two controls --
#     Deck holds one row per deck, archived lists live in their own Version select -- and the pair
#     they resolve to travels on EVERY request. Getting the pair wrong does not throw: it plays the
#     shipping list while the UI says otherwise. Deck-agnostic; skips when no deck has a variant.
if command -v node >/dev/null 2>&1 && [ -f "$HERE/viewer_deck_select_check.js" ]; then
  echo "--- viewer deck select (one row per deck; archived lists resolve) ---"
  if node "$HERE/viewer_deck_select_check.js"; then :; else
    echo "FAIL: the viewer's deck/version selection does not resolve to the right decklist."
    rc=1
  fi
fi

if command -v node >/dev/null 2>&1 && [ -f "$HERE/viewer_equip_target_check.js" ]; then
  echo "--- equip-all-free board targeting (no dialog, and escapable) ---"
  if node "$HERE/viewer_equip_target_check.js"; then :; else
    echo "FAIL: 'equip all free' no longer targets on the board, or its armed mode has no exit."
    rc=1
  fi
fi

# 1) Frontend line-build check (node). Sub-second, no binary.
if command -v node >/dev/null 2>&1 && [ -f "$HERE/viewer_linebuild_check.js" ]; then
  echo "--- viewer line-build check (frontend) ---"
  if node "$HERE/viewer_linebuild_check.js"; then :; else
    echo "FAIL: viewer line-build check (the GUI cannot rebuild a played reference line)."
    rc=1
  fi
elif ! command -v node >/dev/null 2>&1; then
  echo "SKIP: viewer line-build check (node not found)."
fi

# 1a) A closed interactive child must not take down the viewer on the next
#     choice. Seed 12 reaches a City type prompt immediately before this edge.
if [ "$MODE" != line ] && command -v node >/dev/null 2>&1 \
    && [ -f "$HERE/viewer_server_epipe_check.js" ]; then
  echo "--- viewer interactive child recovery ---"
  if MTG_BIN="$BIN" node "$HERE/viewer_server_epipe_check.js"; then :; else
    echo "FAIL: viewer interactive child recovery."
    rc=1
  fi
fi

# 1b) Headless CLIENT check (node + jsdom + binary): loads index.html's REAL script in a DOM and
#     plays games through the GUI's own entry points, so it is the ONLY layer that executes the
#     decision-PANEL renderers and the undo/history bookkeeping. Skipped in --line-only (it drives
#     the binary) and SKIPPED-not-failed when jsdom is absent (exit 2 = setup, 1 = a real break).
#     WIRED IN 2026-08-23. It was written months earlier and never run from here, and meanwhile
#     ce487708 removed index.html's #maxturns input while the check still wrote to it -- so it died
#     at setup on every invocation. Net effect: a `ReferenceError: aiPick is not defined` shipped in
#     lackeyPanelHtml (92c7ce07) and froze the viewer the moment Goblin Lackey connected, with every
#     other check green, because no other check renders a panel. Same lesson as layer 3 below: an
#     unrun check is not a check.
if [ "$MODE" != line ]; then
  if command -v node >/dev/null 2>&1 && [ -f "$HERE/viewer_client_check.js" ]; then
    if [ ! -f "$BIN" ]; then
      echo "FAIL: viewer client check needs the binary but '$BIN' is missing."
      rc=1
    else
      echo "--- viewer client check (index.html in jsdom: panels + undo bookkeeping) ---"
      MTG_BIN="$BIN" node "$HERE/viewer_client_check.js"
      crc=$?
      if   [ $crc -eq 0 ]; then :
      elif [ $crc -eq 2 ]; then echo "SKIP: viewer client check (jsdom not installed -- 'npm i' in test/)."
      else
        echo "FAIL: viewer client check (a decision panel cannot render, or undo corrupts history)."
        rc=1
      fi
    fi
  fi
fi

# 1c) HUMAN LINE ORDER (python + binary). ~10 short claude-play invocations, a few seconds.
#     The realised order of a committed line is invisible to every other layer here -- the protocol
#     check replays plan INDICES and compares win turns, the client check sees the GUI's
#     bookkeeping but never the apply, and the regression suite covers autonomous play, which this
#     feature is gated out of by construction. So the pin losing its marker, a kind falling out of
#     TurnSolver::IsTrailingActivation, or the trailing pass running twice would be silent
#     everywhere while the player's declared order quietly reverted to enumerator order.
#     SKIPS itself (exit 0) when the board shape it drives is not reachable.
if [ "$MODE" != line ]; then
  if command -v python3 >/dev/null 2>&1 && [ -f "$HERE/human_line_order_check.py" ]; then
    if [ ! -f "$BIN" ]; then
      echo "FAIL: human line order check needs the binary but '$BIN' is missing."
      rc=1
    else
      echo "--- human line order (the queued sequence is applied as-is) ---"
      if MTG_BIN="$BIN" python3 "$HERE/human_line_order_check.py"; then :; else
        echo "FAIL: a committed line no longer applies in the order the human declared."
        rc=1
      fi
    fi
  fi
fi

# 1d) MANUAL TAP/PAY (python + binary). ~15 short claude-play invocations, a few seconds.
#     The viewer's hand-tap fallback (docs/design/viewer-manual-tap-pay.md) is human-play-only and
#     inert unless a line carries `tap=` tokens, so GT, the scenarios and the reference sweep all
#     stay green whatever it does -- and the float a forced tap makes is spent by the very next
#     payment, so the end-of-turn board cannot tell a human's tap from the allocator's. The failure
#     that matters is SILENT REPAIR (the engine quietly re-allocating around an awkward forced tap),
#     which is invisible to every outcome-based test there is.
#     SKIPS itself (exit 0) when the board shape it drives is not reachable.
if [ "$MODE" != line ] && [ -f "$BIN" ]; then
  echo "--- Donate upkeep payment (same-turn Donate remains payable) ---"
  if MTG_BIN="$BIN" python3 "$HERE/donate_upkeep_payment_check.py"; then :; else
    echo "FAIL: Donate upkeep payment spent an extra land or missed its turn-five kill."
    rc=1
  fi
fi
if [ "$MODE" != line ]; then
  if command -v python3 >/dev/null 2>&1 && [ -f "$HERE/manual_tap_check.py" ]; then
    if [ ! -f "$BIN" ]; then
      echo "FAIL: manual tap/pay check needs the binary but '$BIN' is missing."
      rc=1
    else
      echo "--- manual tap/pay (the human's taps are honoured, and only the human's) ---"
      if MTG_BIN="$BIN" python3 "$HERE/manual_tap_check.py"; then :; else
        echo "FAIL: a hand-forced mana tap is no longer performed as declared (or is no longer rejected with a reason)."
        rc=1
      fi
    fi
  fi
fi

# 1e) SAVE PARITY (node + binary). ~15 s. The save path is the one seam nothing else here touches:
#     every other layer either steps the game or reads a file that already exists, while /api/save
#     RE-RUNS the entire accumulated choice stream in a fresh process and publishes the result as the
#     game the human played. On 2026-09-10 that re-run picked up a binary rebuilt two minutes earlier,
#     veered at decision 27 of a turn-4 go-off, and wrote a won-on-turn-7 log for a game still in
#     turn 4 -- no error, right filename. This check drives real sessions and saves them, and would
#     have caught it twice over (out-of-range pick at 27, board mismatch at 28). Since 2026-09-11
#     it also asks every main-phase frame for an /api/validate verdict BOTH ways -- live child vs
#     stateless spawn -- and requires byte-identical bodies AND that the child actually answered
#     (0 engine spawns), so the routing cannot quietly go dead. ~25 s.
if [ "$MODE" != line ]; then
  if command -v node >/dev/null 2>&1 && [ -f "$HERE/viewer_save_parity_check.js" ]; then
    if [ ! -f "$BIN" ]; then
      echo "FAIL: save parity check needs the binary but '$BIN' is missing."
      rc=1
    else
      echo "--- viewer save parity (a saved log IS the game that was played) ---"
      if MTG_BIN="$BIN" node "$HERE/viewer_save_parity_check.js"; then :; else
        echo "FAIL: a saved game log does not reproduce the session it was saved from."
        rc=1
      fi
    fi
  fi
fi

# 1e1) ASYNC SEARCH-BACKED CANTRIP DEFAULT (python + node + jsdom + binary). ~3 min (the one eager Brainstorm valuation
#      the async route runs is most of it). USER 2026-12-15, Buyback: "Why is casting Brainstorm so insanely slow in the
#      viewer?" A Brainstorm put-back frame must come back with the static default and `search_deferred` (no valuation),
#      /api/search-default must return the eager recommendation, a step past the frame must cancel it, a -1 reply must
#      still mean the search's pick, and a save must not run the search. tools/play/DECISIONS.md, "Search-backed cantrip
#      defaults are asynchronous".
if [ "$MODE" != line ]; then
  if command -v python3 >/dev/null 2>&1 && command -v node >/dev/null 2>&1 && [ -f "$HERE/viewer_search_default_async_check.py" ]; then
    if [ ! -f "$BIN" ]; then
      echo "FAIL: async search-default check needs the binary but '$BIN' is missing."
      rc=1
    else
      echo "--- viewer async search-backed cantrip default (a Brainstorm frame never waits on the search) ---"
      if MTG_BIN="$BIN" python3 "$HERE/viewer_search_default_async_check.py"; then :; else
        echo "FAIL: a search-backed cantrip default blocks a frame or a save, or its async route broke."
        rc=1
      fi
    fi
  fi
fi

# 1e2) BUYBACK LOOP (python + node + binary). Two scenario runs, a few seconds. The USER's Sprout Swarm loop
#      (2026-12-15: "it pops up a lot of dialogs"): the client's buyback badge + LOOP expansion
#      (tools/play/linebuild.js) is driven through the engine one line per frame, and every line must ACCEPT
#      (no "pay buyback" / convoke-count variant dialog) with zero per-creature tap prompts, each iteration
#      convoking the Saproling the one before it made. Human-play-only, so no tier or reference sees it.
if [ "$MODE" != line ]; then
  if command -v python3 >/dev/null 2>&1 && command -v node >/dev/null 2>&1 && [ -f "$HERE/viewer_buyback_loop_check.py" ]; then
    if [ ! -f "$BIN" ]; then
      echo "FAIL: buyback loop check needs the binary but '$BIN' is missing."
      rc=1
    else
      echo "--- buyback loop (a looped bought-back Sprout Swarm raises no dialog) ---"
      if MTG_BIN="$BIN" python3 "$HERE/viewer_buyback_loop_check.py"; then :; else
        echo "FAIL: a looped bought-back cast raised a dialog, or the loop stopped early."
        rc=1
      fi
    fi
  fi
fi

# 1f) LINE MACROS (python + binary). ~15 short claude-play invocations, a few seconds.
#     The "repeat xN" macro and the fused "Investigate & crack" are deliberately pure QUEUE edits --
#     they expand into ordinary segments and commit through the existing chain -- so the frontend
#     half is covered by viewer_linebuild_check.js above. What lives HERE is the one piece that had
#     to be new engine behaviour: `need=<COLOURS>` steering an ETB-untap pick toward the colours the
#     human's REMAINING queue wants. That is human-play-only and default-inert, so GT, the scenarios
#     and the reference sweep all stay green whatever it does -- and the yield order and the demand
#     order agree most of the time, so the board alone cannot tell a diverted pick from a lucky one.
#     The failure that matters is SILENT REVERSION (the promotion quietly not firing), which no
#     outcome-based test can see. SKIPS itself (exit 0) when the board it drives is not reachable.
if [ "$MODE" != line ]; then
  if command -v python3 >/dev/null 2>&1 && [ -f "$HERE/viewer_line_macros_check.py" ]; then
    if [ ! -f "$BIN" ]; then
      echo "FAIL: line macros check needs the binary but '$BIN' is missing."
      rc=1
    else
      echo "--- line macros (a queued continuation steers the untap; a fused gesture's halves land) ---"
      if MTG_BIN="$BIN" python3 "$HERE/viewer_line_macros_check.py"; then :; else
        echo "FAIL: a declared queued continuation no longer steers the untap pick (or a fused half no longer lands)."
        rc=1
      fi
    fi
  fi
fi

#   * pay line colour (engine) -- pay_line_color_check.py commits the user's seed-6 turn-4 line and
#     asserts that the last segment's generic pips respect the LINE's own remaining coloured demand:
#     a choice source taps for the colour a later cast still owes, and a generic pip eats the colour
#     most in surplus. Both halves are HumanPlayActive-gated and default-inert to every other layer,
#     so GT, the scenarios and the autonomous reference digests stay green whatever they do -- and no
#     SAVED reference plays this line (the user hand-repaired it with `tap=` tokens, which is exactly
#     what a reference would then not contain). The witnesses are a life total, a tapped bit and
#     which colour survived, so those are asserted, not the outcome. Both `=0` hatches are pinned
#     because EITHER defect alone reproduces the bug. Needs python3 + the binary; ~3 s.
#     SKIPS itself (exit 0) when the board it drives is not reachable.
if [ "$MODE" != line ]; then
  if command -v python3 >/dev/null 2>&1 && [ -f "$HERE/pay_line_color_check.py" ]; then
    if [ ! -f "$BIN" ]; then
      echo "FAIL: pay line colour check needs the binary but '$BIN' is missing."
      rc=1
    else
      echo "--- pay line colour (a line's later cast keeps the colour it still owes) ---"
      if MTG_BIN="$BIN" python3 "$HERE/pay_line_color_check.py"; then :; else
        echo "FAIL: a committed line's generic pips again spent the mana a later cast in that same line needed."
        rc=1
      fi
    fi
  fi
fi

#   * plan-pin override (engine) -- viewer_plan_pin_check.py drives the user's own s15/gi14 frames
#     and asserts the "play it anyway" override BOTH works and stays BOUNDED. The first cut of the
#     override SUSPENDED the plan-space valve (enumerated the frame in full), and the user's very
#     next frame was priced at 768,000,000 positions: the engine reached 17.78 GB and the RSS cap
#     killed it mid-click. The replacement PINS the player's own cards into the valve's keep set, so
#     the menu stays inside the ordinary bound. Nothing else can witness either half -- the valve
#     arms only under HumanPlayActive(), and the failure was a MEMORY bound that no verdict or digest
#     records. Carries its own NEGATIVE CONTROL (the same frame with the valve off must still die
#     under a small cap), without which "the pinned run fits" would say nothing. Needs python3 + the
#     binary; ~15 s. SKIPS itself (exit 0) when those frames are not reachable.
if [ "$MODE" != line ]; then
  if command -v python3 >/dev/null 2>&1 && [ -f "$HERE/viewer_plan_pin_check.py" ]; then
    if [ ! -f "$BIN" ]; then
      echo "FAIL: plan-pin override check needs the binary but '$BIN' is missing."
      rc=1
    else
      echo "--- plan-pin override (the player's line is playable AND the menu stays bounded) ---"
      if MTG_BIN="$BIN" python3 "$HERE/viewer_plan_pin_check.py"; then :; else
        echo "FAIL: the 'play it anyway' override either stopped working or can again un-bound the enumeration."
        rc=1
      fi
    fi
  fi
fi

#   * cast-order truth (engine) -- cast_order_truth_check.py drives the user's seed-8 turn-3 frame,
#     where two enumerated orderings of {Sol Ring, Shroofus Sproutsire} differ by a SACRIFICED Peat
#     Bog, and asserts (a) they advertise different cast_order_canonical values, (b) each label
#     predicts the board its apply produces, and (c) the ordering the capped menu shows is the
#     canonical one. Nothing else can see either half: the cast-ORDERING search that creates the
#     siblings is gated on DecisionUnpruned(SearchOrder), i.e. human play only, and
#     viewer_protocol_check.py runs UNCAPPED so the display cap is invisible to it by construction.
#     Needs python3 + the binary; ~5 s. SKIPS itself when the frame is not reachable.
#     See docs/design/searched-cast-order-not-reported.md.
if [ "$MODE" != line ]; then
  if command -v python3 >/dev/null 2>&1 && [ -f "$HERE/cast_order_truth_check.py" ]; then
    if [ ! -f "$BIN" ]; then
      echo "FAIL: cast-order truth check needs the binary but '$BIN' is missing."
      rc=1
    else
      echo "--- cast-order truth (the advertised order is the one that executes) ---"
      if MTG_BIN="$BIN" python3 "$HERE/cast_order_truth_check.py"; then :; else
        echo "FAIL: a plan's advertised cast order again disagrees with the order it applies, or the menu hides the canonical ordering."
        rc=1
      fi
    fi
  fi
fi

#   * human plan realised (engine) -- human_plan_realised_check.py walks Spirits seeds 1-12 through the
#     --claude-play protocol and COMMITS EVERY OFFERED main-phase plan, asserting the commit's
#     dropped_casts equals the plan's own `drops` label: a plan without the label casts everything it
#     lists. Spirits integrator E3 (2026-11-13): an offered Souls + flashback line paid differently in
#     the human commit than in autonomous play and dropped the flashback, and ~200 one-ordering plans
#     (the colored_creature_only noncreature-pool optimism) read `not_verified` and dropped a cast.
#     Needs python3 + the binary; ~2 min.
if [ "$MODE" != line ]; then
  if command -v python3 >/dev/null 2>&1 && [ -f "$HERE/human_plan_realised_check.py" ]; then
    if [ ! -f "$BIN" ]; then
      echo "FAIL: human plan realised check needs the binary but '$BIN' is missing."
      rc=1
    else
      echo "--- human plan realised (every offered plan casts what it lists, or says it drops) ---"
      if MTG_BIN="$BIN" python3 "$HERE/human_plan_realised_check.py"; then :; else
        echo "FAIL: an offered main-phase plan's human commit dropped a cast its menu entry did not disclose."
        rc=1
      fi
    fi
  fi
fi

# 1g) INTERACTIVE PARITY (python + binary). ~1 min. The persistent --interactive child is what
#     every ordinary viewer click now runs on (tools/play/server.js runStepCached), and its whole
#     claim is that it emits the frames a stateless respawn would. Nothing else here can check
#     that: every other layer -- the protocol sweep, the client check, the save audit -- drives the
#     STATELESS path, so the child could drift arbitrarily and they would all stay green.
#     Two claims, both gated:
#       * a child fed its picks one line at a time == a fresh --choices invocation per prefix;
#       * a CAST-ORDER PIN delivered late, on stdin (`@cast-order`, 2026-09-11), == the same pin
#         baked into argv. That one is the newer risk: a pin applied one frame off reorders a line
#         the human already committed, and the end-of-turn board usually cannot tell. It caught
#         exactly that off-by-one on its first run.
#     WIRED IN 2026-09-11; the file existed since --interactive shipped and ran from nowhere.
if [ "$MODE" != line ]; then
  if command -v python3 >/dev/null 2>&1 && [ -f "$HERE/interactive_parity_check.py" ]; then
    if [ ! -f "$BIN" ]; then
      echo "FAIL: interactive parity check needs the binary but '$BIN' is missing."
      rc=1
    else
      echo "--- interactive parity (the persistent child == a stateless respawn, pins and all) ---"
      if MTG_BIN="$BIN" python3 "$HERE/interactive_parity_check.py"; then :; else
        echo "FAIL: the --interactive child no longer reproduces the stateless frames."
        rc=1
      fi
    fi
  fi
fi

# 2) Engine<->GUI protocol contract (python + binary). Skipped in --line-only.
if [ "$MODE" != line ]; then
  if command -v python3 >/dev/null 2>&1 && [ -f "$HERE/viewer_protocol_check.py" ]; then
    if [ ! -f "$BIN" ]; then
      echo "FAIL: protocol check needs the binary but '$BIN' is missing (build Release first, or set MTG_BIN)."
      rc=1
    else
      PROTO_ARGS="--strict"; [ "$MODE" = sample ] && PROTO_ARGS="--strict --sample"
      echo "--- viewer protocol check (engine<->GUI contract, $PROTO_ARGS) ---"
      if MTG_BIN="$BIN" python3 "$HERE/viewer_protocol_check.py" $PROTO_ARGS; then :; else
        echo "FAIL: viewer protocol check reported a CONTRACT failure (malformed/invalid decision)"
        echo "      or, under --strict, a PLAY-DRIFT / ENUM-GAP on a saved reference (the engine"
        echo "      replays a user's recorded clicks to a different outcome -- an engine defect)."
        rc=1
      fi
    fi
  elif ! command -v python3 >/dev/null 2>&1; then
    echo "SKIP: viewer protocol check (python3 not found)."
  fi
fi

# 3) CheckLine / --validate-line (node + python + binary). Skipped in --line-only and --sample:
#    it validates EVERY main-phase line of EVERY reference, so it is the slowest layer (~5 min).
#    WIRED IN 2026-08-08 -- it existed for weeks outside this script and nobody ran it, so it
#    quietly accumulated 141 stale failures (docs/design/viewer-validate-stream-alignment.md).
#    An unrun check is not a check; keep it in the suite.
if [ "$MODE" = full ]; then
  if command -v node >/dev/null 2>&1 && command -v python3 >/dev/null 2>&1 \
     && [ -f "$HERE/viewer_validate_check.js" ]; then
    if [ ! -f "$BIN" ]; then
      echo "FAIL: validate-line check needs the binary but '$BIN' is missing."
      rc=1
    else
      echo "--- viewer validate-line check (engine CheckLine) ---"
      if MTG_BIN="$BIN" node "$HERE/viewer_validate_check.js"; then :; else
        echo "FAIL: a line a human actually played no longer validates (CheckLine regression), or a"
        echo "      verdict no longer carries matched_plans for a plan it can commit (the viewer then"
        echo "      cannot pin the human's declared order past the display cap)."
        rc=1
      fi
    fi
  fi
fi

if [ $rc -eq 0 ]; then echo "viewer checks: PASS"; else echo "viewer checks: FAIL"; fi
exit $rc
