#!/usr/bin/env bash
set -euo pipefail
out=/workspaces/MagicDeckTester/build/scratch/codex-triple-v4-triad-v18
finish() {
 result=$?
 trap - EXIT
 set +e
 python3 "$out/verify.py" > "$out/after.json"
 proof=$?
 echo "$proof" > "$out/after.exit"
 echo "$result" > "$out/body.exit"
 if [ "$result" -eq 0 ]; then result=$proof; fi
 echo "$result" > "$out/exit"
 exit "$result"
}
trap finish EXIT
echo $$ > "$out/pid"
python3 "$out/verify.py" > "$out/before.json"
cd /workspaces/MagicDeckTester/.claude/worktrees/triple-triad-codex
bash scripts/box_lane.sh --slots 2 --cap-gb 4 -- bash -ec '
 ./build.sh release -- --target mtg-regression-test mtg --parallel 2 > /workspaces/MagicDeckTester/build/scratch/codex-triple-v4-triad-v18/build.log 2>&1
 echo 0 > /workspaces/MagicDeckTester/build/scratch/codex-triple-v4-triad-v18/build.exit
 build/Release/mtg-regression-test --test-case="Triad permission: owned repeated script*,Triad permission: response announcement*,Triad permission: miracle announcement*" --count > /workspaces/MagicDeckTester/build/scratch/codex-triple-v4-triad-v18/registration.log 2>&1
 python3 /workspaces/MagicDeckTester/build/scratch/codex-triple-v4-triad-v18/check-registration.py
 MTG_RFX_VERIFY=1 MTG_FAST_SIG_VERIFY=1 MTG_PLAN_SIG_FAST_VERIFY=1 build/Release/mtg-regression-test --test-case="free cast source*,Triad land*,literal land untappers*,Triad permission*,Paid top source*,Jumbo Cactuar drains a hasted Arbor Elf*" > /workspaces/MagicDeckTester/build/scratch/codex-triple-v4-triad-v18/focused.log 2>&1
 echo 0 > /workspaces/MagicDeckTester/build/scratch/codex-triple-v4-triad-v18/focused.exit
 MTG_HUMAN_PLAY=1 MTG_UNPRUNED=1 MTG_RFX_VERIFY=1 MTG_FAST_SIG_VERIFY=1 MTG_PLAN_SIG_FAST_VERIFY=1 build/Release/mtg-regression-test --test-case="free cast source*,Triad land*,literal land untappers*,Triad permission*,Paid top source*,Jumbo Cactuar drains a hasted Arbor Elf*" --test-case-exclude="Paid top source: hand phase dominance*,Paid top source: a searched continuation*,Paid top source: Fireblast copy-pin dominance*" > /workspaces/MagicDeckTester/build/scratch/codex-triple-v4-triad-v18/human.log 2>&1
 echo 0 > /workspaces/MagicDeckTester/build/scratch/codex-triple-v4-triad-v18/human.exit
 MTG_EMIT_PRUNE=1 MTG_RFX_VERIFY=1 MTG_FAST_SIG_VERIFY=1 MTG_PLAN_SIG_FAST_VERIFY=1 build/Release/mtg-regression-test --test-case="free cast source: complete emitter*" > /workspaces/MagicDeckTester/build/scratch/codex-triple-v4-triad-v18/prune.log 2>&1
 echo 0 > /workspaces/MagicDeckTester/build/scratch/codex-triple-v4-triad-v18/prune.exit
 MTG_RFX_VERIFY=1 MTG_FAST_SIG_VERIFY=1 MTG_PLAN_SIG_FAST_VERIFY=1 build/Release/mtg-regression-test > /workspaces/MagicDeckTester/build/scratch/codex-triple-v4-triad-v18/routine.log 2>&1
 echo 0 > /workspaces/MagicDeckTester/build/scratch/codex-triple-v4-triad-v18/routine.exit
'
