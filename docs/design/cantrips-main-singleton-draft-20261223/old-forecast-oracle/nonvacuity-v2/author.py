from pathlib import Path
import ast, datetime, hashlib, json

out = Path(__file__).resolve().parent
oracle = out.parent
parent = oracle.parent
def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

# Run ONLY the previous author's pure text construction, never its writers.
old_author = (oracle / 'author.py').read_text()
ast.parse(old_author)
ns = {'__file__': str(oracle / 'author.py')}
exec(compile(old_author.split("(out/'oracle-supplement.AUTHORED.patch').write_text", 1)[0],
             str(oracle / 'author.py') + ' [memory only]', 'exec'), ns)
original, before = ns['original'], ns['final']
after = before.copy()
replace, diff, apply_text = ns['replace'], ns['diff'], ns['apply_text']
name = 'test/unit/test_cantrips.cpp'
s = after[name]
helper = r'''
// Success evidence is separate from equality: equal failures/empty traces do
// not qualify an actual-step positive. These checks never normalize receipts.
enum class OFCompletion { NextMain, TriggerWin, FailedDraw, BoundaryWin };
void OFRequireCompletion(const OFResult& r,const GameState& initial,
                         OFCompletion expected,bool require_applied=true)
{
    INFO(r.exception);REQUIRE(r.exception.empty());
    const auto applied=OFAt(r,OFPoint::Applied);
    if(require_applied)
    {
        REQUIRE_FALSE(applied.empty());
        for(const auto* event:applied)
        {REQUIRE(event->receipt);REQUIRE(event->receipt->choices.size()==1);}
    }
    if(expected==OFCompletion::NextMain)
    {
        // PlayOutFrom(N+1) finishes the resumed turn, then RunTurn advances
        // the round BEFORE upkeep/draw/main1. Outcome -1 alone proves none
        // of that: observe the exact native AI entering next main1 alive.
        REQUIRE(r.outcome==-1);
        REQUIRE_FALSE(r.board.player_lost_on_draw);
        REQUIRE_FALSE(SelfHasLost(r.board));REQUIRE_FALSE(OpponentHasLost(r.board));
        REQUIRE(r.board.turn_number==initial.turn_number+1);
        const auto entries=OFAt(r,OFPoint::Entry);
        REQUIRE(std::any_of(entries.begin(),entries.end(),[&](const OFEvent* e)
        {return e->board.turn_number==initial.turn_number+1
             && e->board.phase==Phase::PreCombatMain && e->board.step==Step::MainPhase
             && !SelfHasLost(e->board) && !OpponentHasLost(e->board);}));
        return;
    }
    // These fixtures genuinely end in the resumed round, so demanding a
    // next-turn entry would be incorrect. Raw terminal pins still compare.
    REQUIRE(r.board.turn_number==initial.turn_number);
    if(expected==OFCompletion::FailedDraw)
    {
        REQUIRE(r.outcome==-1);REQUIRE(r.board.player_lost_on_draw);
        REQUIRE_FALSE(OpponentHasLost(r.board));
        REQUIRE(std::any_of(applied.begin(),applied.end(),[](const OFEvent* e)
        {return e->board.player_lost_on_draw;}));
        return;
    }
    REQUIRE(r.outcome==initial.turn_number);REQUIRE(OpponentHasLost(r.board));
    REQUIRE_FALSE(r.board.player_lost_on_draw);
    const auto terminal=expected==OFCompletion::BoundaryWin
        ? OFAt(r,OFPoint::Invalidated) : applied;
    REQUIRE(std::any_of(terminal.begin(),terminal.end(),[](const OFEvent* e)
    {return OpponentHasLost(e->board);}));
    if(expected==OFCompletion::BoundaryWin)
    {
        // The old exit drain can kill BEFORE catch applies anything. This
        // is an invalidation/terminal control, never Applied-positive credit.
        const auto unwound=OFAt(r,OFPoint::Unwound);
        REQUIRE(std::any_of(unwound.begin(),unwound.end(),[](const OFEvent* e)
        {return OpponentHasLost(e->board);}));
    }
}
void OFRequireFixtureCompletion(const OFResult& r,const GameState& initial,int variant)
{
    const auto expected=variant==2 ? OFCompletion::TriggerWin
        : variant==4 ? OFCompletion::FailedDraw
        : variant==6 ? OFCompletion::BoundaryWin : OFCompletion::NextMain;
    // Empty-stack refusal controls also have no forced actual step to credit.
    OFRequireCompletion(r,initial,expected,variant!=6 && variant!=7 && variant!=9);
}
'''
s = replace(s, 'void OFSameActual(const OFResult& original,const OFResult& candidate)\n',
            helper + '\nvoid OFSameActual(const OFResult& original,const OFResult& candidate)\n')
s = replace(s, '        OFSameActual(a0,b0);OFSameActual(a2,b2);OFSameActual(a3,b1);\n',
'''        OFSameActual(a0,b0);OFSameActual(a2,b2);OFSameActual(a3,b1);
        for(const auto* run:{&a0,&a1,&a2,&a3,&b0,&b1,&b2})
        {OFRequireFixtureCompletion(*run,initial,variant);}
''')
s = replace(s, '            OFSameArm(c0,c1);OFSameActual(a0,c0);OFSameActual(c0,b0);\n',
'''            OFSameArm(c0,c1);OFSameActual(a0,c0);OFSameActual(c0,b0);
            OFRequireFixtureCompletion(c0,initial,variant);OFRequireFixtureCompletion(c1,initial,variant);
''')
s = replace(s, '        OFSameArm(a0,a1);OFSameArm(a0,a2);OFSameArm(c0,c1);OFSameActual(a0,c0);\n',
'''        OFSameArm(a0,a1);OFSameArm(a0,a2);OFSameArm(c0,c1);OFSameActual(a0,c0);
        for(const auto* run:{&a0,&a1,&a2,&c0,&c1})
        {OFRequireCompletion(*run,initial,OFCompletion::NextMain);}
''')
s = replace(s, '        OFSameArm(warm_a0,warm_a1);OFSameArm(warm_c0,warm_c1);OFSameActual(warm_a0,warm_c0);\n',
'''        OFSameArm(warm_a0,warm_a1);OFSameArm(warm_c0,warm_c1);OFSameActual(warm_a0,warm_c0);
        for(const auto* run:{&warm_a0,&warm_a1,&warm_c0,&warm_c1})
        {OFRequireCompletion(*run,initial,OFCompletion::NextMain);}
''')
s = replace(s, '        OFSameArm(a0,a1);OFSameArm(a0,a2);OFSameActual(a0,b0);\n',
'''        OFSameArm(a0,a1);OFSameArm(a0,a2);OFSameActual(a0,b0);
        for(const auto* run:{&a0,&a1,&a2,&b0})
        {OFRequireCompletion(*run,initial,OFCompletion::NextMain);}
''')
s = replace(s, '        OFSameEnd(a0,no_observer);\n',
'''        REQUIRE(no_observer.exception.empty());
        OFSameEnd(a0,no_observer); // OFF has no trace; ON above must prove Applied + next main.
''')
s = replace(s, 'TEST_CASE("Cantrips OLD forecast oracle: installed script owners and cursors preserve baseline acceptance")',
'''TEST_CASE("Cantrips OLD forecast oracle: owner/cursor acceptance negatives never qualify continuation")''')
s = replace(s, '        OFSameArm(a0,a1);OFSameActual(a0,b0); // includes identical exceptions, if any\n',
'''        // Negative admission control only. Exact baseline type/message stays
        // compared; an equal rejection earns NO completed-continuation credit.
        OFSameArm(a0,a1);OFSameActual(a0,b0);
''')
after[name] = s
supplement = diff(before, after)
combined = diff(original, after)

# All writers are below this marker; the checker executes only the prefix.
(out / 'nonvacuity-supplement.AUTHORED.patch').write_text(supplement)
(out / 'nonvacuity-combined.CHECK-ONLY.patch').write_text(combined)
protected = {}
for directory in (parent, oracle):
    for p in sorted(directory.iterdir()):
        if p.is_file():
            protected[str(p.relative_to(parent))] = sha(p)
meta = json.loads((oracle / 'provenance.json').read_text())
receipt = dict(created_utc=datetime.datetime.now(datetime.timezone.utc).isoformat(),
    base=meta['base'], head=meta['head'], source_tree=meta['source_tree'], test_tree=meta['test_tree'],
    protected_existing_artifacts=protected, original_file_hashes=meta['original_file_hashes'],
    supplement_sha256=sha(out / 'nonvacuity-supplement.AUTHORED.patch'),
    combined_sha256=sha(out / 'nonvacuity-combined.CHECK-ONLY.patch'),
    virtual_preimage='PRIVATE + parent source/tests + original oracle supplement, in memory only',
    changed_files=[n for n in before if before[n] != after[n]],
    status='UNAPPLIED_UNCOMPILED_RUNTIME_UNRUN',
    timer=dict(cell='105',verified_running=True,armed_utc='2026-12-23T09:42:05Z',
        next_utc='2026-12-23T10:07:05Z',interval_minutes=25,durability='active-turn only'),
    owner='/root/cantrips_forced_singleton_draft',backup_and_sole_runtime_owner='/root')
(out / 'provenance.json').write_text(json.dumps(receipt, indent=2)+'\n')
print(json.dumps(dict(status=receipt['status'], supplement_sha256=receipt['supplement_sha256'],
                     combined_sha256=receipt['combined_sha256'],changed_files=receipt['changed_files'])))
