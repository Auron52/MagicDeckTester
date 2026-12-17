# mana-proto-a CPU cut handoff (2026-12-17)

Branch wip/mana-proto-a-cpu-cut-20261217 (pushed), worktree .claude/worktrees/mana-proto-a-cpu-cut, base be7f67573 (src 5d68a43dfaac).

## Commits
- d5b2bbb81 (src 92be4e96af6f) VERIFIED: KeyHash maps, cut 1(a) pointer, cut 1(c) frag pointer, BoardPart fingerprint buffer, cut 2 ask clocks.
- c5c499e24 (src 8a17ffec359a) WIP, UNBUILT/UNVERIFIED: KeyW batched key writes (BoardFingerprintInto, StepKey, BuildBoardPart key, KeyLanes(KeyW&)).

## Cuts (src/ai/manasolve/ResourceSolver.cpp unless noted; lines at c5c499e24)
- KeyHash / KeyMap (1591-1630): t_memo, t_board_parts, t_aug_parts, AugPartCache::cands use a wyhash-style hasher; non-noexcept keeps hash caching, and a user hasher disables libstdc++'s <=20-entry linear key scan. Lookups still compare whole keys; none of these maps is iterated order-sensitively.
- BoardModel::aug_pc/aug_gen (1647) + AugBuild (4796-4831): cut 1(a), part entry via generation-checked pointer, no hash of the long part key.
- AugCand::frag_key + AugFragAppend (4655) + AugFragsMaterialize (5464, called before every candidate-table/parts clear: 4718, 4912, release cases 2/3): cut 1(c), a cache hit no longer copies its fragment.
- BoardFingerprintInto + BoardPart thread-local buffer (1802, 1897): no allocation per fingerprint.
- Play.cpp:178 cut 2: AskImpl clock reads only under MTG_MANA_ASK_TIMING=1 or MTG_MANA_SOLVER_PLAY_STATS=1; [mana-play] ns columns read 0 otherwise.
- KeyW (1657) WIP: batched KeyInt/KeyStr.

## Results (subA = 15 jobs x 10 games; subB is a subset of subA)
- Identity d5b2bbb81 vs base re-run: sidecar 30/30 .wins+.units identical, original 30/30. vs published archives: 30/30 and 30/30. Base re-run vs published: 30/30 both. No identity failure.
- perf stat instructions:u (2 threads): base A 1,351,647,976,173 / base orig 1,239,645,836,547 -> premium +9.04% (112.00G).
  cut1 A 1,344,861,177,269 / cut1 orig 1,239,667,348,463 -> premium +8.49% (105.19G). A arm -6.79G (-0.50%), ~6% of the premium.
- Base per-symbol excess (A-orig, instructions): _Hash_bytes 6.39G, string::append 6.23G, BoardFingerprint 4.41G, StepKey 2.73G, MakeStep 2.66G, MayPay 2.36G, BuildLineCore 2.02G, KeyStr 1.47G.

## Running / outputs
- FINISHED: perf record (flat instructions:u profile of cut1 A arm; its wins are 30/30 identical to base). sym.txt is in percent format (Event count 1,342.72G). Whole-symbol A-arm instructions base -> cut1: std::_Hash_bytes 10.05G -> 3.63G plus the new KeyHash 1.61G (~4.8G saved, most of the gain); memcmp 5.15 -> 4.83; malloc 6.36 -> 6.04; AugBuild 0.96 -> 0.27; AugBuildCand 1.38 -> 4.70 (callees inlined into it after the change, so compare inclusive cost, not self); BoardFingerprint now appears as BoardFingerprintInto/inlined: /workspaces/MagicDeckTester/build/scratch/mana-proto-a/cpu-cut/rec-cut1-sidecar/{perf.data,sym.txt,DONE}. Base flat profiles: cpu-premium-profile/hw-subA-{sidecar,original}/sym-instructions.txt.
- Scratch: build/scratch/mana-proto-a/cpu-cut/{base,cut1}-subA-{sidecar,original}/{stat.txt,wins}, pub/ (published files), tools/{run_stat.sh,cut_arms.sh,cmp_wins.py,rec_arm.sh}.

## Remaining, in order
1. (Optional) further diff of rec-cut1-sidecar/sym.txt against base hw-subA-sidecar/sym-instructions.txt to see what the cuts moved.
2. Build c5c499e24 (box_lane --slots 2 -- ./build.sh), run `bash tools/cut_arms.sh cut2` under box_lane --slots 2, compare with tools/cmp_wins.py against base-subA-*/wins and the stat.txt instructions.
3. Not done, by design: an exact cross-enumeration memo of WalkExtra results (1(b)). The per-candidate fragment reads hand/graveyard state that the board fingerprint does not cover, so any key cheaper than the fragments themselves is not exact by construction. 1(d) and cut 3 were not started; no counters added.

## Parent follow-up (2026-12-17 15:57 UTC)
c5c499e24 (src 8a17ffec359a) built and run (`tools/cut_arms.sh cut2`): identity vs base-subA 30/30 .wins+.units in both arms.
instructions:u A 1,341,853,878,430 / original 1,239,656,372,283 -> premium **+8.24%** (base +9.04%, d5b2bbb81 +8.49%).
