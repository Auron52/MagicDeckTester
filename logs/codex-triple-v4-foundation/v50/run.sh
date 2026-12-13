#!/usr/bin/env bash
set -euo pipefail
out=/workspaces/MagicDeckTester/build/scratch/codex-triple-v4-triad-v50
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
 ./build.sh release -- --target mtg-regression-test mtg --parallel 2 > /workspaces/MagicDeckTester/build/scratch/codex-triple-v4-triad-v50/build.log 2>&1
 echo 0 > /workspaces/MagicDeckTester/build/scratch/codex-triple-v4-triad-v50/build.exit
 build/Release/mtg-regression-test --test-case="native main preparation:*,native held fetch:*,native priority admission:*,native main continuation:*,native pending priority:*,priority viewer hook:*,native combat declaration:*,native combat defenders:*,native rollout horizon:*,native tutor resolution:*,native graveyard*,native owned main cast:*,native human priority:*,native opponent decking:*,free cast source: native paid hand copies*,free cast source: a Human live sacrifice*" --count > /workspaces/MagicDeckTester/build/scratch/codex-triple-v4-triad-v50/registration.log 2>&1
 python3 /workspaces/MagicDeckTester/build/scratch/codex-triple-v4-triad-v50/check-registration.py
 MTG_PAUSE_HOOK_AUDIT=1 build/Release/mtg-regression-test --test-case="priority viewer hook:*,native combat declaration: live*" > /workspaces/MagicDeckTester/build/scratch/codex-triple-v4-triad-v50/hook-audit.log 2>&1
 echo 0 > /workspaces/MagicDeckTester/build/scratch/codex-triple-v4-triad-v50/hook-audit.exit
 MTG_PREPLAN_SHARE_VERIFY=1 MTG_RFX_VERIFY=1 MTG_FAST_SIG_VERIFY=1 MTG_PLAN_SIG_FAST_VERIFY=1 build/Release/mtg-regression-test --test-case="native combat declaration:*,native combat defenders:*,native rollout horizon:*,native tutor resolution:*,native graveyard*,native owned main cast:*,native human priority:*,native opponent decking:*,free cast source: native paid hand copies*,free cast source: a Human live sacrifice*" > /workspaces/MagicDeckTester/build/scratch/codex-triple-v4-triad-v50/new.log 2>&1
 echo 0 > /workspaces/MagicDeckTester/build/scratch/codex-triple-v4-triad-v50/new.exit
 MTG_HUMAN_PLAY=1 MTG_UNPRUNED=1 MTG_PREPLAN_SHARE_VERIFY=1 MTG_RFX_VERIFY=1 MTG_FAST_SIG_VERIFY=1 MTG_PLAN_SIG_FAST_VERIFY=1 build/Release/mtg-regression-test --test-case="native combat declaration:*,native combat defenders:*,native rollout horizon:*,native tutor resolution:*,native graveyard*,native owned main cast:*,native human priority:*,native opponent decking:*,free cast source: native paid hand copies*,free cast source: a Human live sacrifice*" > /workspaces/MagicDeckTester/build/scratch/codex-triple-v4-triad-v50/new-human.log 2>&1
 echo 0 > /workspaces/MagicDeckTester/build/scratch/codex-triple-v4-triad-v50/new-human.exit
 MTG_PREPLAN_SHARE_VERIFY=1 MTG_RFX_VERIFY=1 MTG_FAST_SIG_VERIFY=1 MTG_PLAN_SIG_FAST_VERIFY=1 build/Release/mtg-regression-test --test-case="native main continuation:*" > /workspaces/MagicDeckTester/build/scratch/codex-triple-v4-triad-v50/continuation.log 2>&1
 echo 0 > /workspaces/MagicDeckTester/build/scratch/codex-triple-v4-triad-v50/continuation.exit
 MTG_PREPLAN_SHARE_VERIFY=1 MTG_RFX_VERIFY=1 MTG_FAST_SIG_VERIFY=1 MTG_PLAN_SIG_FAST_VERIFY=1 build/Release/mtg-regression-test --test-case="free cast source*,Triad land*,literal land untappers*,Triad permission*,Paid top source*,Jumbo Cactuar drains a hasted Arbor Elf*,Triple provider:*,ordered tutor:*,Congregation:*,Terastodon owner:*,Cyclone phase 2:*,Raggadragga*,untapper preparation modes:*,main priority preparation:*,native main preparation:*,native held fetch:*,native priority admission:*,native main continuation:*,native pending priority:*,priority viewer hook:*,native combat declaration:*,native combat defenders:*,native rollout horizon:*,native tutor resolution:*,native graveyard*,native owned main cast:*,native human priority:*,native opponent decking:*,free cast source: native paid hand copies*,free cast source: a Human live sacrifice*,Extra Turns Ulamog*" > /workspaces/MagicDeckTester/build/scratch/codex-triple-v4-triad-v50/focused.log 2>&1
 echo 0 > /workspaces/MagicDeckTester/build/scratch/codex-triple-v4-triad-v50/focused.exit
 MTG_HUMAN_PLAY=1 MTG_UNPRUNED=1 MTG_PREPLAN_SHARE_VERIFY=1 MTG_RFX_VERIFY=1 MTG_FAST_SIG_VERIFY=1 MTG_PLAN_SIG_FAST_VERIFY=1 build/Release/mtg-regression-test --test-case="free cast source*,Triad land*,literal land untappers*,Triad permission*,Paid top source*,Jumbo Cactuar drains a hasted Arbor Elf*,Triple provider:*,ordered tutor:*,Congregation:*,Terastodon owner:*,Cyclone phase 2:*,Raggadragga*,untapper preparation modes:*,main priority preparation:*,native main preparation:*,native held fetch:*,native priority admission:*,native main continuation:*,native pending priority:*,priority viewer hook:*,native combat declaration:*,native combat defenders:*,native rollout horizon:*,native tutor resolution:*,native graveyard*,native owned main cast:*,native human priority:*,native opponent decking:*,free cast source: native paid hand copies*,free cast source: a Human live sacrifice*" --test-case-exclude="Paid top source: hand phase dominance*,Paid top source: a searched continuation*,Paid top source: Fireblast copy-pin dominance*" > /workspaces/MagicDeckTester/build/scratch/codex-triple-v4-triad-v50/human.log 2>&1
 echo 0 > /workspaces/MagicDeckTester/build/scratch/codex-triple-v4-triad-v50/human.exit
 MTG_EMIT_PRUNE=1 MTG_PREPLAN_SHARE_VERIFY=1 MTG_RFX_VERIFY=1 MTG_FAST_SIG_VERIFY=1 MTG_PLAN_SIG_FAST_VERIFY=1 build/Release/mtg-regression-test --test-case="free cast source: complete emitter*" > /workspaces/MagicDeckTester/build/scratch/codex-triple-v4-triad-v50/prune.log 2>&1
 echo 0 > /workspaces/MagicDeckTester/build/scratch/codex-triple-v4-triad-v50/prune.exit
 MTG_PREPLAN_SHARE_VERIFY=1 MTG_RFX_VERIFY=1 MTG_FAST_SIG_VERIFY=1 MTG_PLAN_SIG_FAST_VERIFY=1 build/Release/mtg-regression-test > /workspaces/MagicDeckTester/build/scratch/codex-triple-v4-triad-v50/routine.log 2>&1
 echo 0 > /workspaces/MagicDeckTester/build/scratch/codex-triple-v4-triad-v50/routine.exit
'
python3 test/upkeep_priority_protocol_check.py --root /workspaces/MagicDeckTester/.claude/worktrees/triple-triad-codex --bin /workspaces/MagicDeckTester/.claude/worktrees/triple-triad-codex/build/Release/mtg > /workspaces/MagicDeckTester/build/scratch/codex-triple-v4-triad-v50/protocol.log 2>&1
echo 0 > /workspaces/MagicDeckTester/build/scratch/codex-triple-v4-triad-v50/protocol.exit
NODE_PATH=/workspaces/MagicDeckTester/build/scratch/codex-triple-v4-viewer-jsdom-offline/node_modules node test/viewer_upkeep_priority_check.js > /workspaces/MagicDeckTester/build/scratch/codex-triple-v4-triad-v50/dom.log 2>&1
echo 0 > /workspaces/MagicDeckTester/build/scratch/codex-triple-v4-triad-v50/dom.exit
