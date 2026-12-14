# Coin Flip and Triple Triad generation readiness

Checked 2026-12-14 against `wip/triple-triad-codex`; primary viewer setup uses
landed source `72836bf1c09f0b20e7d9afe36ee272c97478c1a9`.

| Deck | Current prerequisites | Remaining work before artifact generation |
|---|---|---|
| Coin Flip | Baseline profile, suite membership, accepted smoke/regression, recorded Codex-play, static card/viewer checks pass | Run and inspect the missing overnight tier; accept its ground truth only after the required quality checks. Freeze validated play source. |
| Triple Triad | Current isolated engine passes 5,195 unit cases; native priority engine protocol and browser handler checks pass | Finish current-source cost comparison (<=3x Hinata in one pooled run), baseline profile, full analysis/verification and all-tier suite admission. Integrated source has not been validated or landed. |
| CMC Burn | Baseline profile; all three accepted tiers; recorded Codex-play; current static verifier passes | Preferred fallback. Freeze its validated source and obtain exclusive generation time. |
| Donate | Baseline profile; all three accepted tiers; recorded Codex-play; current static verifier passes | Alternative fallback. Freeze its validated source and obtain exclusive generation time. |

The fresh verifier checks used `--no-sweep --no-network`: their runtime and network
checks were deliberately skipped. They supplement the existing analysis ledgers;
they do not constitute fresh full runtime verification. Results are retained under
`build/scratch/claude-triple-fold/rb/ready-decks-summary.json`.

Generation order is baseline profile, exhaustive mulligan profile, then value leaf.
Use the supported workflows on one frozen source revision:

```bash
bash scripts/mullgen.sh run 'decks/CMC Burn' fast
bash scripts/mullgen.sh status 'decks/CMC Burn'
# After successful generation and validation of the mulligan profile:
bash scripts/valueleaf.sh run 'decks/CMC Burn'
```

Use the chosen deck's directory for Coin Flip or Donate after its prerequisites
pass. Do not bypass the Triple suite gate. The drivers ensure PGO+LTO; do not pin
generation to Release or hand-write placeholder artifacts. A generation run or its
timing scout must have the box to itself. Protected old d8 work and current queued
validation are still running, so these commands have **not** been launched.

Human reference capture does not require a generated keep table or value leaf.
**Coin Flip's server is now running at http://localhost:8081** (verified11:39 UTC,
PID14086, PRIMARY, `PLAY_HOST=0.0.0.0` for container forwarding). Its profile/selectability, matching optimized engine and persistent
reference-backup status passed actual HTTP and independent process checks.
Triple is correctly marked unplayable pending its remaining implementation/profile
and landing gates. Do not start a second server while this instance is live.
VS Code refused to add8080 even though other ports worked; the viewer was safely
moved to8081 after clean-reference/no-active-game checks. Forward8081 and use the
local address VS Code assigns. HTTP200 is verified through loopback and the
container network address; host-side forwarding confirmation is still pending.

The viewer must run only in `/workspaces/MagicDeckTester`, with a matching engine
built from landed source and persistent backups:

```bash
cd /workspaces/MagicDeckTester
MDT_REFERENCE_BACKUP_DIR=/home/vscode/.claude/mdt-reference-backups PLAY_AUTO_BENCH=0 ./play.sh --no-open
```

The server uses the successfully rebuilt primary engine. Triple still needs its
implementation landed before its primary viewer can be presented as ready. Its
preserved untracked deck file alone does not supply that implementation.
Automatic background reference benchmarking is held while current validation owns
the compute lanes; reference capture, session pinning and backups remain enabled.

Primary is now on `primary/viewer-landed-20261214`; its old branch and all 100 local
commits remain intact. The previous dirty benchmark is preserved as stash
`a92aaba45700c0f2020a52851b586c8adc9b64f8` and in the persistent safety copy at
`/home/vscode/.claude/mdt-primary-preserve-20261214-0921/`. Do not apply the old
benchmark stash onto the newer benchmark. All 1,074 existing references and the
user's untracked Triple deck, `build.lock` and `run4.pid` were verified byte-exact
after switching. Future primary updates should fast-forward the new branch.

Orchard recovery is a separate unfinished performance task. CG's current source
still fails the known branch-count target; waiting for its validation cannot fix
that. The obsolete historical Triple/Hinata cost batch was intentionally retired
with all 77 completed receipts preserved, not accepted as a passing cost result.
See `triple-orchard-codex-handoff.md` for exact process and evidence records.
