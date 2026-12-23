from pathlib import Path
import difflib,json,re,hashlib,datetime
out=Path(__file__).resolve().parent
parent=out.parent
meta=json.loads((parent/'provenance.json').read_text());base=Path(meta['base'])
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def apply_text(files,patch):
    lines=patch.splitlines(keepends=True);i=0
    while i<len(lines):
        if not lines[i].startswith('--- a/'):
            i+=1;continue
        name=lines[i][6:].rstrip('\n');i+=1
        assert lines[i].rstrip('\n')=='+++ b/'+name;i+=1
        old=files[name].splitlines(keepends=True);new=[];cursor=0
        while i<len(lines) and not lines[i].startswith('--- a/'):
            if not lines[i].startswith('@@ '):i+=1;continue
            match=re.match(r'@@ -(\d+)(?:,(\d+))? \+(\d+)(?:,(\d+))? @@',lines[i]);assert match
            start=int(match[1])-1;new.extend(old[cursor:start]);cursor=start;i+=1
            while i<len(lines) and not lines[i].startswith(('@@ ','--- a/')):
                line=lines[i];i+=1
                if line.startswith('\\ No newline'):continue
                if line[0] in ' -':assert old[cursor]==line[1:],(name,cursor,old[cursor],line);cursor+=1
                if line[0] in ' +':new.append(line[1:])
        new.extend(old[cursor:]);files[name]=''.join(new)
    return files
def replace(s,old,new):
    assert s.count(old)==1,(old,s.count(old));return s.replace(old,new)
names=['src/ai/AIEngine.h','src/ai/AIEngine.cpp','src/ai/TurnSolver.h','test/unit/mtg_test_seam.h','test/unit/test_cantrips.cpp']
original={n:(base/n).read_text() for n in names};candidate=original.copy()
for name in ['main-singleton.AUTHORED.patch','main-singleton-tests.AUTHORED.patch']:
    apply_text(candidate,(parent/name).read_text())
final=candidate.copy()
s=final['src/ai/AIEngine.h']
s=replace(s,'    // One actual known-view main response; never a forecast endpoint or suffix.\n', '''    // Test-only same-binary oracle: -1/1 = candidate, 0 = original forecast,
    // 2 = full preflight followed by original forecast. No environment reader.
    int m_main_singleton_test_mode = -1;
    enum class MainOraclePoint { Entry, Ready, Preflight, Selected, Unwound, Applied, Invalidated, Reentry };
    using MainOracleObserver = std::function<void(const AIEngine&, const GameState&, MainOraclePoint,
        const TurnSolver::Plan*, const UpkeepResponseScript*)>;
    MainOracleObserver m_main_oracle_observer;
    void ObserveMainOracle(const GameState& state, MainOraclePoint point,
        const TurnSolver::Plan* plan = nullptr, const UpkeepResponseScript* script = nullptr) const
    {
        // Ordinary whole-game trials share this AI. Keep their instrumentation
        // out of the actual-root trace; this never controls gameplay.
        if (m_main_oracle_observer && !m_in_rollout && m_shared_tt == nullptr)
        { m_main_oracle_observer(*this, state, point, plan, script); }
    }

    // One actual known-view main response; never a forecast endpoint or suffix.
''');final['src/ai/AIEngine.h']=s
s=final['src/ai/AIEngine.cpp']
s=replace(s,'    auto observed_native = std::move(m_observed_native_phase);\n','    ObserveMainOracle(state, MainOraclePoint::Entry);\n    auto observed_native = std::move(m_observed_native_phase);\n')
s=replace(s,'        if (!selected.main_preparation) { return; }\n        const auto before', '        ObserveMainOracle(state, MainOraclePoint::Selected, &selected,\n                          selected.main_preparation ? selected.main_preparation.operator->() : nullptr);\n        if (!selected.main_preparation) { return; }\n        const auto before')
s=replace(s,'        throw MainPreparationRestart{selected.main_preparation, changed};','        if (changed) { ObserveMainOracle(state, MainOraclePoint::Invalidated, &selected, selected.main_preparation.operator->()); }\n        throw MainPreparationRestart{selected.main_preparation, changed};')
s=replace(s,'''            if (!observed_native)
            {
                if (auto current = CurrentMainSingleton(state, is_pre_combat_main))
                {
                    TurnSolver::Plan forced;
                    forced.main_preparation = std::move(current);
                    restart_main_preparation(forced);
                }
            }
''','''            ObserveMainOracle(state, MainOraclePoint::Ready);
            if (!observed_native && m_main_singleton_test_mode != 0)
            {
                auto current = CurrentMainSingleton(state, is_pre_combat_main);
                ObserveMainOracle(state, MainOraclePoint::Preflight, nullptr,
                                  current ? current.operator->() : nullptr);
                if (current && m_main_singleton_test_mode != 2)
                {
                    TurnSolver::Plan forced;
                    forced.main_preparation = std::move(current);
                    restart_main_preparation(forced);
                }
            }
''')
s=replace(s,'''    m_committed_line.clear();
    if (SelfHasLost(state) || OpponentHasLost(state)) { return false; }
    if (!restart.menu_changed)''','''    m_committed_line.clear();
    ObserveMainOracle(state, MainOraclePoint::Unwound, nullptr,
                      restart.script ? restart.script.operator->() : nullptr);
    if (SelfHasLost(state) || OpponentHasLost(state)) { return false; }
    if (!restart.menu_changed)''')
s=replace(s,'''        { throw std::logic_error("invalid current main preparation choice"); }
        if (SelfHasLost(state) || OpponentHasLost(state)) { return false; }
    }
    return TakeTurn(state, is_pre_combat_main, resolve_stack);''','''        { throw std::logic_error("invalid current main preparation choice"); }
        ObserveMainOracle(state, MainOraclePoint::Applied, nullptr, &one);
        if (SelfHasLost(state) || OpponentHasLost(state)) { return false; }
    }
    ObserveMainOracle(state, MainOraclePoint::Reentry);
    return TakeTurn(state, is_pre_combat_main, resolve_stack);''');final['src/ai/AIEngine.cpp']=s
# Exact value equality for captured owner containers. Pointer members stay
# compared as stored; no receipt/board is erased to force equality.
s=final['src/ai/TurnSolver.h']
s=replace(s,'    static CastRiders Of(const Action& a)\n','    bool operator==(const CastRiders&) const = default; // oracle test snapshot, every rider\n\n    static CastRiders Of(const Action& a)\n')
s=replace(s,'        bool verified = false;\n    };\n\n    // A conditional suffix', '        bool verified = false;\n        bool operator==(const PhasePlan&) const = default;\n    };\n\n    // A conditional suffix')
s=replace(s,'        std::optional<std::vector<std::int64_t>> native_context;\n    };','        std::optional<std::vector<std::int64_t>> native_context;\n        bool operator==(const PassiveBreakpointEvent&) const = default;\n    };')
s=replace(s,'        std::vector<std::int64_t> exit_resolution_context;\n    };','        std::vector<std::int64_t> exit_resolution_context;\n        bool operator==(const ObservedPhase&) const = default;\n    };')
s=replace(s,'        bool Complete() const\n        { return provenance == Provenance::SimulatedSuffix && terminal && !phases.empty(); }','        bool Complete() const\n        { return provenance == Provenance::SimulatedSuffix && terminal && !phases.empty(); }\n        bool operator==(const ObservedContinuation&) const = default;');final['src/ai/TurnSolver.h']=s
s=final['test/unit/mtg_test_seam.h'];s=replace(s,'#include <string>\n','#include <string>\n#include <tuple>\n#include <utility>\n')
s=replace(s,'    static UpkeepResponseScriptRef CurrentMainSingleton(','''    using MainOraclePoint = AIEngine::MainOraclePoint;
    using MainOracleObserver = AIEngine::MainOracleObserver;
    static void SetMainOracle(AIEngine& e, int mode, MainOracleObserver observer = {})
    { e.m_main_singleton_test_mode=mode; e.m_main_oracle_observer=std::move(observer); }
    static auto MainOracleOwners(const AIEngine& e)
    {
        // Full pending cast riders, all future scalar/vector pins, complete
        // committed/observed containers and owner/cursor fields. No keys/menu.
        return std::tuple{e.m_discard_choice_pin,e.m_vial_choice_pin,e.m_atk_release_pin,
            e.m_le_fire_pin,e.m_script_atk_pin,e.m_cast_riders,e.m_last_cast_remanded,
            e.m_exec_post_combat,e.m_tutor_deferred_drop,e.m_draw_deferred_drop,
            e.m_real_drop_this_pass,e.m_committed_line,e.m_pending_observed,
            e.m_pending_observed_next,e.m_observed_native_phase,e.m_observed_awaiting_completion,
            e.m_observed_completion_owner,e.m_observed_terminal_equal};
    }
    static void SeedMainOraclePins(AIEngine& e)
    { e.m_discard_choice_pin=2;e.m_vial_choice_pin=1;e.m_atk_release_pin=0; }
    static UpkeepResponseScriptRef CurrentMainSingleton(''');final['test/unit/mtg_test_seam.h']=s
final['test/unit/test_cantrips.cpp']+='\n'+(out/'tests.append.cpp').read_text()
def diff(a,b):
    return ''.join(''.join(difflib.unified_diff(a[n].splitlines(keepends=True),b[n].splitlines(keepends=True),fromfile='a/'+n,tofile='b/'+n)) for n in names if a[n]!=b[n])
(out/'oracle-supplement.AUTHORED.patch').write_text(diff(candidate,final))
(out/'oracle-combined.CHECK-ONLY.patch').write_text(diff(original,final))
receipt=dict(created_utc=datetime.datetime.now(datetime.timezone.utc).isoformat(),base=meta['base'],head=meta['head'],source_tree=meta['src_tree'],test_tree=meta['test_tree'],original_parent_patch_hashes={n:sha(parent/n)for n in ['main-singleton.AUTHORED.patch','main-singleton-tests.AUTHORED.patch']},original_file_hashes={n:sha(base/n)for n in names},supplement_sha256=sha(out/'oracle-supplement.AUTHORED.patch'),combined_sha256=sha(out/'oracle-combined.CHECK-ONLY.patch'),new_test_cases=(out/'tests.append.cpp').read_text().count('TEST_CASE('),status='UNAPPLIED_UNCOMPILED_RUNTIME_UNRUN',timer=dict(cell='80',verified_running=True,armed_utc='2026-12-23T09:16:52Z',next_utc='2026-12-23T09:41:52Z',interval_minutes=25,durability='active-turn only'),owner='/root/cantrips_forced_singleton_draft',backup_and_sole_repository_runtime_owner='/root')
(out/'provenance.json').write_text(json.dumps(receipt,indent=2)+'\n')
print(json.dumps(receipt,indent=2))
