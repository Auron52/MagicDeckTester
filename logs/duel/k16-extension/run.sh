#!/usr/bin/env bash
set -u
R=/workspaces/MagicDeckTester
O=$R/build/scratch/duel/k16_extension
P=$R/build/scratch/duel/k16_independent
BIN=$P/mtg.run
CARDS=$R/build/scratch/duel/tpland2/cards_wt.json
fail() { printf '%s\n' "$1" > "$O/STOPPED"; exit 1; }
check() {
    [ "$(sha256sum "$BIN" | cut -d' ' -f1)" = 77c10bf090e31cae0c150cb8ec50d9117b621f450f36def21a98265498c21399 ] &&
    [ "$(sha256sum "$CARDS" | cut -d' ' -f1)" = 32973138d1b73adbf30791a7cd31668659d21f411bc9125c6f4189797c5e6ea5 ] &&
    [ "$(sha256sum "$O/manifest.json" | cut -d' ' -f1)" = 153909f723725faaab898ea152a6745e0f0d82d247a67a4df6649c99704e6c3d ] &&
    [ "$(sha256sum "$O/report.py" | cut -d' ' -f1)" = bb7d68bff9b966adf1fe37f35c788967a9ad34ef8a47cb7b87cdace48350638e ] &&
    [ "$(sha256sum "$P/report.py" | cut -d' ' -f1)" = 15e36d68ff891cc4cc75df1892610f48aad593955c56a843e8e7a037dd36cf5a ] &&
    [ "$(cat "$P/ALL.DONE" 2>/dev/null)" = rc=0 ]
}
check || fail 'frozen input changed'
[ ! -e "$O/batch.DONE" ] || fail 'batch already has a terminal marker'
mkdir -p "$O/logs"
printf '%s\n' "$(nproc)" > "$O/workers.txt"
flock "$R/build/scratch/control-mode/BOX.lock" bash "$O/under_lock.sh"
rc=$?; [ "$rc" -eq 0 ] || fail 'batch or report failed'
check || fail 'frozen input changed after batch'
cp -p "$O/report.txt" "$R/logs/duel/k16-extension/report.txt" || fail 'durable report copy failed'
printf 'rc=0\n' > "$O/ALL.DONE"
