# payer-strands handoff (2026-12-27 ~15:00 UTC; the first agent stopped at its context limit)

## Done
* Worktree `.claude/worktrees/payer-strands`, branch `wip/payer-strands-20261227` (from origin/phase-1-2-deck-analyzer
  2c4e0f781, HEAD:src 66510f31).
* Commit **e10702830**: three payer fixes (activation records MTG_LINE_PAYER_ACTS; ArrivalColours filters; shrinking scaled
  producer not dominated). Interim report with the full mechanism classification: `logs/payer-strands/report.md`.
* Single-game repros (census binary `build/scratch/payer-strands/mtg.base` vs new): bruna 7310002, cyclone 7310008/28/30,
  maze 7310009, stompy 7310031 all 0 APPLY-DROP with the flagged plans still evaluated. Repro tools:
  `build/scratch/payer-strands/rep.sh <bin> <outdir> <list.tsv>` (ORL=3 oracle level), case list `list1.tsv`.
* Clean binary of e10702830: `build/scratch/payer-strands/mtg.v3` (Release, no diag). `mtg.base` = the census binary
  (same source minus the fixes).

## Running (launched by this agent; yours to watch/stop)
* `build/scratch/payer-strands/chain1.sh`, nohup PID **1938813** (log chain1.log, status `chain1.status`, final line DONE).
  1. `ab.sh screen.json screen mtg.base mtg.v3`: 51 census decks x 40 games, seed 8600001, play settings, one pooled
     `--batch` per arm with `nproc` threads under `flock build/scratch/line-payer/bigrun.lock` (it was WAITING on the lock
     behind another agent's full-core build at 14:57). Outputs `screen.{base,new}.{out,err}`, markers `screen.base.DONE`,
     `screen.new.DONE`, `screen.DONE`.
  2. census on mtg.v3 (same corpus/args as census1227: light 40 games, heavy 20, seed 7310001, --no-identity), names
     `ps-light` / `ps-heavy` (mana_oracle.py output under the worktree's logs/; logs census-light.log / census-heavy.log).
* Wait with a background waiter on the PID (`while kill -0 1938813; do sleep 30; done`) or on `chain1.status` DONE.

## Remaining, in order
1. `python3 build/scratch/payer-strands/cmp.py screen` -> per-deck faster/slower/net/CPU% (non-win scored 9). Writes
   `screen.slower.tsv`. Decks with any moved game = "moved decks".
2. Paired A/B on the moved decks at play settings: new manifest (copy screen.json rows, games 300, HELD-OUT seed e.g.
   8700001), `bash ab.sh <manifest> ab1 mtg.base mtg.v3` (MTG_PGO=0 both arms is set in ab.sh), then `cmp.py ab1`.
3. Every slower game: replay both arms at `--depth 8 --budget-ms 0` (single games through
   `scripts/box_lane.sh --slots 2`); the bar: every slower game recovers at d8 b0, every deck net <= 0 ("+1 is not
   neutral. 0 is neutral."). CPU per deck from the cmp table (USER keeps +15% CPU for the line payer; cut any cost).
4. Census compare: ps-light/ps-heavy class counts vs census1227 (light: beasts AD6/ADO2, bruna AD8, elves ADO17, selesnya
   ADO3, stompy AD9, cyclone AD6/ADO15; heavy: buyback ADO2, five_colour AD7, maze AD4, niv AD7, shades ADO18, walls
   ADO14) -- gaps closed AND any new flag (regressions).
5. If a fix fails the bar, root-cause the slower games; a sound fix that meets the bar stays default ON.
6. Mechanism E (five_colour 7310018) is OPEN -- see report section 1 (OnceImpl refuses Faeburrow only with Jared in the
   line; next: print g_line_unpaid_cost / PlanTraits holds at OnceImpl entry, via a temporary diag build).
7. Finish `logs/payer-strands/report.md` (git add -f), commit on the wip branch, push the WIP branch only.

## Rules from the brief (verbatim)
* "Your scope is APPLY-DROP and APPLY-DROP-ORDER only (payer strands). Another agent is replacing the enumerator's payability walks (ENUM-GAP; `wip/step2-walks-20261227`), and another is deleting the retired native rungs (`wip/native-delete-20261227`) — do not touch walk sites or the retired rung code."
* "ONE applier + ONE payer: the line payer (`src/ai/LinePayProbe.{h,cpp}`) pays everywhere (search, rollouts, real game, NC). The mana oracle (`src/ai/ManaOracle.*`, `scripts/mana_oracle.py`, `MTG_MANA_ORACLE=2`) is an INDEPENDENT backstop: it must never reuse payer code, and the payer must never call oracle code."
* "The mana system NEVER adds branches" — the payer never adds search branches; the search informs the payer via demands.
* "No cast-order enumeration: the engine's ideal order plus USER-agreed fallbacks only (Wild Growth before Utopia Sprawl with a usable-host fallback; land Auras -> untapper -> rest; the untapped host's Aura first; Auras -> lifegain -> Alchemist tap). Any new order need is a PROPOSAL in your report, not code. NC: no re-choice after hidden information. Engine heuristic-free inside the search window."
* For each fix: census on affected decks (`scripts/mana_oracle.py <decks> --games 40 --seed 7310001 --no-identity --bin <bin>`) — gaps closed AND regressions; paired play A/B at play settings (`MTG_PGO=0` both arms, one pooled `mtg --batch` per arm, held-out seeds, ~200-400 games per moved deck), faster/slower/net/CPU per deck; every slower game checked at `--depth 8 --budget-ms 0`. Sound fixes default ON when meeting the bar.
* Commit on the wip branch (`Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`), push the wip branch; NEVER push `phase-1-2-deck-analyzer`. Report `logs/payer-strands/report.md` (`git add -f`).
* "One big process at a time: big A/Bs take `flock /workspaces/MagicDeckTester/build/scratch/line-payer/bigrun.lock <cmd>` with `nproc` threads (check `free -g`); builds, small censuses and single games go through `bash /workspaces/MagicDeckTester/scripts/box_lane.sh --slots 2 -- <cmd>` (threads <= 2)."
* "Never `timeout`; never `pkill -f`/`pgrep -f`; wait with a background waiter on a PID (`kill -0`) or DONE marker. Wait ~200 s after edits before building (9p lag). Build only with `./build.sh`. Scratch on `/workspaces/MagicDeckTester/build/scratch/payer-strands/`. `test/regression.sh` must run with `bash`."
* "Never touch `references/`."
* "Context: past ~250K tokens, finish the current step, commit WIP, write `logs/payer-strands/handoff.md` (done with hashes; what remains in order; these rules verbatim; running jobs with PIDs, output paths, DONE markers; measurements so far) and stop. Never exceed 400K."
* Final message: mechanism classification with counts, regressions vs moved games, fixes with census + play + CPU results, commits, anything needing the USER.

## Measurements so far
Single-game repros only (above). No play A/B or census on the fixes yet.
