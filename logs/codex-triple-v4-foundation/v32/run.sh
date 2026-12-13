#!/usr/bin/env bash
set -euo pipefail
out=/workspaces/MagicDeckTester/build/scratch/codex-triple-v4-triad-v32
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
 ./build.sh release -- --target mtg-regression-test mtg --parallel 2 > /workspaces/MagicDeckTester/build/scratch/codex-triple-v4-triad-v32/build.log 2>&1
 echo 0 > /workspaces/MagicDeckTester/build/scratch/codex-triple-v4-triad-v32/build.exit
 build/Release/mtg-regression-test --test-case="Triad permission: tutor resolution reselects*,Triad permission: ordered resolution owns*,Triad permission: explicit fail to find*,free cast source: actual Triple Triad*,free cast source: actual Multiverse*,Triple provider:*,literal land untappers: an untapped target*,Terastodon owner:*,Cyclone phase 2: cast target menus*,Cyclone phase 2: cast trigger resolution*,Cyclone phase 2: colored spell sweep*,Cyclone phase 2: Emrakul protection*,Cyclone phase 2: protection uses*,Cyclone phase 2: prevented spell*,free cast source: Emrakul forbids*,free cast source: a pending Aura*,free cast source: both cast hosts refuse a colored*,free cast source: Aura protection injection*" --count > /workspaces/MagicDeckTester/build/scratch/codex-triple-v4-triad-v32/registration.log 2>&1
 python3 /workspaces/MagicDeckTester/build/scratch/codex-triple-v4-triad-v32/check-registration.py
 MTG_RFX_VERIFY=1 MTG_FAST_SIG_VERIFY=1 MTG_PLAN_SIG_FAST_VERIFY=1 build/Release/mtg-regression-test --test-case="free cast source*,Triad land*,literal land untappers*,Triad permission*,Paid top source*,Jumbo Cactuar drains a hasted Arbor Elf*,Triple provider:*,ordered tutor:*,Congregation:*,Terastodon owner:*,Cyclone phase 2:*,Raggadragga*" > /workspaces/MagicDeckTester/build/scratch/codex-triple-v4-triad-v32/focused.log 2>&1
 echo 0 > /workspaces/MagicDeckTester/build/scratch/codex-triple-v4-triad-v32/focused.exit
 MTG_HUMAN_PLAY=1 MTG_UNPRUNED=1 MTG_RFX_VERIFY=1 MTG_FAST_SIG_VERIFY=1 MTG_PLAN_SIG_FAST_VERIFY=1 build/Release/mtg-regression-test --test-case="free cast source*,Triad land*,literal land untappers*,Triad permission*,Paid top source*,Jumbo Cactuar drains a hasted Arbor Elf*,Triple provider:*,ordered tutor:*,Congregation:*,Terastodon owner:*,Cyclone phase 2:*,Raggadragga*" --test-case-exclude="Paid top source: hand phase dominance*,Paid top source: a searched continuation*,Paid top source: Fireblast copy-pin dominance*" > /workspaces/MagicDeckTester/build/scratch/codex-triple-v4-triad-v32/human.log 2>&1
 echo 0 > /workspaces/MagicDeckTester/build/scratch/codex-triple-v4-triad-v32/human.exit
 MTG_EMIT_PRUNE=1 MTG_RFX_VERIFY=1 MTG_FAST_SIG_VERIFY=1 MTG_PLAN_SIG_FAST_VERIFY=1 build/Release/mtg-regression-test --test-case="free cast source: complete emitter*" > /workspaces/MagicDeckTester/build/scratch/codex-triple-v4-triad-v32/prune.log 2>&1
 echo 0 > /workspaces/MagicDeckTester/build/scratch/codex-triple-v4-triad-v32/prune.exit
 MTG_RFX_VERIFY=1 MTG_FAST_SIG_VERIFY=1 MTG_PLAN_SIG_FAST_VERIFY=1 build/Release/mtg-regression-test > /workspaces/MagicDeckTester/build/scratch/codex-triple-v4-triad-v32/routine.log 2>&1
 echo 0 > /workspaces/MagicDeckTester/build/scratch/codex-triple-v4-triad-v32/routine.exit
'
python3 test/upkeep_priority_protocol_check.py --root /workspaces/MagicDeckTester/.claude/worktrees/triple-triad-codex --bin /workspaces/MagicDeckTester/.claude/worktrees/triple-triad-codex/build/Release/mtg > /workspaces/MagicDeckTester/build/scratch/codex-triple-v4-triad-v32/protocol.log 2>&1
echo 0 > /workspaces/MagicDeckTester/build/scratch/codex-triple-v4-triad-v32/protocol.exit
NODE_PATH=/workspaces/MagicDeckTester/build/scratch/codex-triple-v4-viewer-jsdom-offline/node_modules node test/viewer_upkeep_priority_check.js > /workspaces/MagicDeckTester/build/scratch/codex-triple-v4-triad-v32/dom.log 2>&1
echo 0 > /workspaces/MagicDeckTester/build/scratch/codex-triple-v4-triad-v32/dom.exit
