"""Prepare an UNAPPLIED exact-base count-only draft; never edit source or build."""
import datetime, difflib, hashlib, json, pathlib, re, subprocess

ROOT = pathlib.Path('/workspaces/MagicDeckTester')
BASE = ROOT / '.claude/worktrees/cantrips-convergence-20261222-codex'
OUT = pathlib.Path(__file__).resolve().parent
sha = lambda data: hashlib.sha256(data).hexdigest()
git = lambda *args: subprocess.check_output(['git', '-C', str(BASE), *args], text=True).strip()
assert git('rev-parse', 'HEAD:src') == '4dd8bf680fc7fc145c44fbc91a11b02444cf7944'
assert git('rev-parse', 'HEAD:test') == 'e7b70effe5e71d21a5e631d2f7bded71c1d54d34'
assert not git('status', '--porcelain', '--untracked-files=no')
paths = ['src/core/SpellEffects.h', 'src/core/UpkeepPriority.h', 'test/unit/test_cantrips.cpp']
old = {p: (BASE / p).read_text() for p in paths}
new = dict(old)
anchor = '// The heuristic pick first, then every OTHER legal disposition in EnumerateTopDispositions order.\n'
predicate = '''// One shared dispatch for payload construction and width-only owned menus.
// The count path need not rank/pay a retained package when this existing
// provider policy already guarantees one disposition. The payload is still
// constructed normally when the resolution consumes its selected pin.
inline bool TopDispositionProviderSingleton(const GameState& state,
    const DecisionProvider& provider, LookKind kind)
{
    if (kind == LookKind::Scry || kind == LookKind::Surveil)
    {
        return !HumanPlayActive() && !DecisionUnpruned()
            && provider.ScrySingleCandidate(state);
    }
    return kind == LookKind::Reorder && state.stack_rules_observable
        && !HumanPlayActive() && !DecisionUnpruned()
        && provider.ReorderSingleCandidate(state);
}

'''
assert new[paths[0]].count(anchor) == 1
new[paths[0]] = new[paths[0]].replace(anchor, predicate + anchor)
guards = '''    if ((kind == LookKind::Scry || kind == LookKind::Surveil)
        && !HumanPlayActive() && !DecisionUnpruned()
        && provider.ScrySingleCandidate(state))
    {
        return {provider.TopDispositionPick(state,looked,kind,keep_decision)};
    }
    if (kind == LookKind::Reorder && state.stack_rules_observable
        && !HumanPlayActive() && !DecisionUnpruned()
        && provider.ReorderSingleCandidate(state))
    {
        return {provider.TopDispositionPick(state,looked,kind,keep_decision)};
    }
'''
assert new[paths[0]].count(guards) == 1
new[paths[0]] = new[paths[0]].replace(guards, '''    if (TopDispositionProviderSingleton(state, provider, kind))
    {
        return {provider.TopDispositionPick(state,looked,kind,keep_decision)};
    }
''')
end = '// Searched Ponder-style REORDER disposition: an index into TopDispositionCandidates(Reorder), pinned by the\n'
counter = '''inline std::size_t TopDispositionCandidateCount(const GameState& state,
    const std::vector<Card>& looked, LookKind kind, int keep_decision)
{
    const DecisionProvider& provider = ResolveProvider(state);
    if (TopDispositionProviderSingleton(state, provider, kind)) { return 1; }
    return TopDispositionCandidates(state, looked, kind, keep_decision).size();
}

'''
assert new[paths[0]].count(end) == 1
new[paths[0]] = new[paths[0]].replace(end, counter + end)
new[paths[1]], n = re.subn(r'TopDispositionCandidates\(([\s\S]*?)\)\.size\(\)',
    lambda m: 'TopDispositionCandidateCount(' + m[1] + ')', new[paths[1]])
assert n == 2
test = r'''

TEST_CASE("Cantrips human priority: count-only dispositions preserve full widths and avoid singleton payloads")
{
    struct CountingProvider : CantripsProvider
    {
        mutable int picks = 0;
        TopDisposition TopDispositionPick(const GameState& state, const std::vector<Card>& looked,
            LookKind kind, int keep) const override
        {
            ++picks;
            return CantripsProvider::TopDispositionPick(state, looked, kind, keep);
        }
    } provider;
    const std::vector<Card> all{CC("Island",901),CC("Ponder",902),CC("Opt",903)};
    for (int bits : {0,1,3,7,15})
    for (bool owned : {false,true})
    for (bool other : {false,true})
    for (int keep : {-1,0,1})
    for (LookKind kind : {LookKind::Scry,LookKind::Surveil,LookKind::Reorder,
                          LookKind::ReorderNoShuffle,LookKind::ExileThenReorder,LookKind::BottomPick})
    for (int look : {0,1,3})
    {
        CAPTURE(bits,owned,other,keep,kind,look);
        CBArm arm((bits&1)!=0,(bits&2)!=0,(bits&4)!=0,(bits&8)!=0);
        auto state = CBOnline(); state.m_provider = &provider; state.stack_rules_observable = owned;
        const ScopedLookOwner owner(other);
        const std::vector<Card> looked(all.begin(),all.begin()+look);
        const bool singleton = TopDispositionProviderSingleton(state,provider,kind);
        provider.picks = 0;
        const auto full = TopDispositionCandidates(state,looked,kind,keep);
        const int full_picks = provider.picks;
        provider.picks = 0;
        const auto count = TopDispositionCandidateCount(state,looked,kind,keep);
        CHECK(count == full.size());
        if (singleton)
        {
            CHECK(count == 1); CHECK(full_picks == 1); CHECK(provider.picks == 0);
        }
    }
    // A provider without this policy always gets its original complete fan.
    auto generic = CBOnline(); static const GenericProvider neutral; generic.m_provider = &neutral;
    for (LookKind kind : {LookKind::Scry,LookKind::Reorder,LookKind::ExileThenReorder})
    {
        CHECK_FALSE(TopDispositionProviderSingleton(generic,neutral,kind));
        CHECK(TopDispositionCandidateCount(generic,all,kind,-1)
            == TopDispositionCandidates(generic,all,kind,-1).size());
    }
}
'''
new[paths[2]] += test
patch = ''.join(''.join(difflib.unified_diff(old[p].splitlines(True), new[p].splitlines(True),
    fromfile='a/' + p, tofile='b/' + p)) for p in paths)
target = OUT / 'menu-count.UNAPPLIED.patch'
assert not target.exists(); target.write_text(patch)
result = subprocess.run(['git','-C',str(BASE),'apply','--check',str(target)], capture_output=True, text=True)
receipt = {'status':'UNAPPLIED_COUNT_ONLY_DRAFT_STATIC_APPLY_CHECK_ONLY',
    'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(), 'base_head':git('rev-parse','HEAD'),
    'source_tree':git('rev-parse','HEAD:src'),'test_tree':git('rev-parse','HEAD:test'),
    'input_pins':{p:sha(old[p].encode()) for p in paths},'patch_sha256':sha(patch.encode()),
    'apply_check':{'exit_code':result.returncode,'stdout':result.stdout,'stderr':result.stderr},
    'source_files':2,'appended_test_cases':1,'cross_context_configs':5*2*2*3*6*3,
    'private_tracked_clean_after':not git('status','--porcelain','--untracked-files=no'),
    'runtime':{name:'UNRUN'for name in ['apply','compile','functional','quality','PGO','cost','profile']},
    'scope':'No provider rule, flag, choice, payload, menu order, source/test worktree or running cost input changed. This draft avoids payload creation only in a count path with the shared existing singleton dispatch. Profile current1111 after completed actual cost before any integration/saving claim.'}
(OUT/'menu-count.draft-receipt.json').write_text(json.dumps(receipt,indent=2)+'\n')
print(json.dumps(receipt,indent=2)); assert result.returncode == 0
