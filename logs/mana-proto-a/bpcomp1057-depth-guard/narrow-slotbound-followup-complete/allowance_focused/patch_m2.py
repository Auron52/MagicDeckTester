p='/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-allowance/src/ai/TurnSolver.cpp'
s=open(p).read()
def once(old,new):
    global s
    assert s.count(old)==1, (s.count(old), old[:100])
    s=s.replace(old,new,1)
once("""        std::unordered_set<TranspositionTable::Key, TranspositionTable::KeyHash> m2_seen_states;
        LandTwinSet m2_twins;   // P5b-3: the land-order twins beside it (see LandTwinSet)
""","""        std::unordered_set<TranspositionTable::Key, TranspositionTable::KeyHash> m2_seen_states;
        LandTwinSet m2_twins;   // P5b-3: the land-order twins beside it (see LandTwinSet)
        // MTG_AUG_ALLOWANCE (see AugAllowanceScope): an allowance-billed A plan READS this loop's dedup records
        // and WRITES only these private ones. Never touched with the switch off.
        std::unordered_set<TranspositionTable::Key, TranspositionTable::KeyHash> m2_aug_seen, m2_aug_prefix, m2_aug_child;
        LandTwinSet m2_aug_twins;
""")
once("""            ++m2_scanned;
            ConsumeAt(budget, unitsite::kFsMain2);   // one interior node (plan applied)
            pbsite::Note(pbsite::kFsM2, q, budget);""",
"""            ++m2_scanned;
            // MTG_AUG_ALLOWANCE: an A-added plan opens an allowance scope (or is not scored once it is spent).
            const bool aug_outer = augallow::Outer(budget, q);
            if (aug_outer && augallow::Refuses(budget, q)) { if (beam_here) { --_beam_i; } continue; }
            const AugAllowanceScope _aas(budget, aug_outer);
            ConsumeAt(budget, unitsite::kFsMain2);   // one interior node (plan applied)
            pbsite::Note(pbsite::kFsM2, q, budget);""")
once("""                if (!node_prefix_seen.insert(pend_key).second)
                {
                    if (s_rollout_stats) { bpnode::g_prefix_dupes.fetch_add(1, std::memory_order_relaxed); }""",
"""                if (aug_outer ? (node_prefix_seen.count(pend_key) != 0 || !m2_aug_prefix.insert(pend_key).second)   // MTG_AUG_ALLOWANCE
                              : !node_prefix_seen.insert(pend_key).second)
                {
                    if (s_rollout_stats) { bpnode::g_prefix_dupes.fetch_add(1, std::memory_order_relaxed); }""")
once("""                    const TranspositionTable::Key child_key = BuildDedupKey(s3);
                    if (!node_child_seen.insert(child_key).second)
                    {""","""                    const TranspositionTable::Key child_key = BuildDedupKey(s3);
                    if (aug_outer ? (node_child_seen.count(child_key) != 0 || !m2_aug_child.insert(child_key).second)   // MTG_AUG_ALLOWANCE
                                  : !node_child_seen.insert(child_key).second)
                    {""")
once("""                const TranspositionTable::Key plan_key = BuildDedupKey(s2);
                node_child_seen.insert(plan_key);""","""                const TranspositionTable::Key plan_key = BuildDedupKey(s2);
                (aug_outer ? m2_aug_child : node_child_seen).insert(plan_key);   // MTG_AUG_ALLOWANCE: private record""")
once("""                const bool fresh = !LandTwinDup(m2_seen_states, m2_twins, s2);   // P5b-3: exact, or an uncut twin""",
"""                bool fresh;
                if (!aug_outer) { fresh = !LandTwinDup(m2_seen_states, m2_twins, s2); }   // P5b-3: exact, or an uncut twin
                else
                {   // MTG_AUG_ALLOWANCE: read the base records, record privately
                    m2_aug_twins.Drop();
                    const TranspositionTable::Key ak = BuildDedupKey(s2);
                    fresh = m2_seen_states.count(ak) == 0
                         && !LandTwinDup(m2_aug_seen, m2_aug_twins, s2, ak, ak, [](const TranspositionTable::Key& x) { return x; });
                }""")
once("""            m2_twins.Close(m2_lt_ok);   // P5b-3: this main-2 plan's evaluation (every crossing) ends here""",
"""            (aug_outer ? m2_aug_twins : m2_twins).Close(m2_lt_ok);   // P5b-3: this main-2 plan's evaluation (every crossing) ends here""")
# m2 waves
once("""                    devseqstats::HandoutScope _dhs(1, walker.LastIsCompound(), g_devseq_two_pass);   // MTG_DEV_SEQ_STATS (diagnostic)
                    ConsumeAt(budget, unitsite::kFsM2Wave);   // one interior node (plan applied)""",
"""                    devseqstats::HandoutScope _dhs(1, walker.LastIsCompound(), g_devseq_two_pass);   // MTG_DEV_SEQ_STATS (diagnostic)
                    // MTG_AUG_ALLOWANCE (see the m1 wave loop): billed to the allowance, or retired unscored once spent.
                    const bool aug_outer_w = augallow::Outer(budget, v);
                    if (aug_outer_w && augallow::Refuses(budget, v)) { (void)walker.Report(post, 0, 0, 0); continue; }
                    const AugAllowanceScope _aas_w(budget, aug_outer_w);
                    ConsumeAt(budget, unitsite::kFsM2Wave);   // one interior node (plan applied)""")
once("""                    auto hit = s_m2w_prefix_cache ? prefix_cache.find(ck) : prefix_cache.end();""",
"""                    const bool use_m2w_prefix = s_m2w_prefix_cache && !aug_outer_w;   // MTG_AUG_ALLOWANCE: no shared cache
                    auto hit = use_m2w_prefix ? prefix_cache.find(ck) : prefix_cache.end();""")
once("""                    else if (s_m2w_prefix_cache && prefix_cache.size() < BpPrefixCacheEntryCap(state))
                    {
                        BpPrefixSnap snap;
                        ApplyPlanDirect(s, v, false, &bp, &snap, nullptr);""","""                    else if (use_m2w_prefix && prefix_cache.size() < BpPrefixCacheEntryCap(state))
                    {
                        BpPrefixSnap snap;
                        ApplyPlanDirect(s, v, false, &bp, &snap, nullptr);""")
once("""                    const bool fresh_wk = node_child_seen.insert(wk).second;
                    if (devseqstats::On())
                    {
                        if (fresh_wk) { dvs_origin.emplace(wk, dvs_slot); }""","""                    const bool fresh_wk = aug_outer_w   // MTG_AUG_ALLOWANCE: read the base records, record privately
                        ? (node_child_seen.count(wk) == 0 && m2_aug_child.insert(wk).second)
                        : node_child_seen.insert(wk).second;
                    if (devseqstats::On())
                    {
                        if (fresh_wk) { dvs_origin.emplace(wk, dvs_slot); }""")
once("""                for (const TurnSolver::Plan& q : tranche)
                {
                    ConsumeAt(budget, unitsite::kFsTranche);""","""                for (const TurnSolver::Plan& q : tranche)
                {
                    const bool aug_outer_t = augallow::Outer(budget, q);   // MTG_AUG_ALLOWANCE (see the m2 loop)
                    if (aug_outer_t && augallow::Refuses(budget, q)) { continue; }
                    const AugAllowanceScope _aas_t(budget, aug_outer_t);
                    ConsumeAt(budget, unitsite::kFsTranche);""")
open(p,'w').write(s)
print('m2 patched')
