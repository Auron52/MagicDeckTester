#include <typeinfo>

// UNAPPLIED supplemental oracle. Uses the ORIGINAL complete TakeTurn path in
// the same binary, never a manually applied prefix or separately chosen Plan.
namespace {
using OFPoint=MtgTestSeam::MainOraclePoint;
using OFOwners=decltype(MtgTestSeam::MainOracleOwners(std::declval<const AIEngine&>()));
struct OFWork
{
    std::array<long long,workctr::kKinds> kinds{},replayed{};
    long long priced=0,units=0,tutor_reads=0;
    unsigned long long combat_reads=0,budget_reads=0,binds=0;
    std::uint64_t epoch=0;
    bool operator==(const OFWork&) const = default;
};
OFWork OFReadWork()
{
    OFWork w;
    std::copy(std::begin(workctr::t_n),std::end(workctr::t_n),w.kinds.begin());
    std::copy(std::begin(workctr::t_replayed),std::end(workctr::t_replayed),w.replayed.begin());
    w.priced=workctr::t_priced;w.units=gamework::t_used;w.tutor_reads=tutorpin::t_reads;
    w.combat_reads=combatpin::t_reads;w.budget_reads=budgetbind::t_reads;
    w.binds=budgetbind::t_binds;w.epoch=TurnSolver::DecisionEpoch();return w;
}
OFWork OFDelta(OFWork after,const OFWork& before)
{
    for(int k=0;k<workctr::kKinds;++k)
    {after.kinds[k]-=before.kinds[k];after.replayed[k]-=before.replayed[k];}
    after.priced-=before.priced;after.units-=before.units;after.tutor_reads-=before.tutor_reads;
    after.combat_reads-=before.combat_reads;after.budget_reads-=before.budget_reads;
    after.binds-=before.binds;after.epoch-=before.epoch;return after;
}
struct OFEvent
{
    OFPoint point;
    GameState board;
    OFOwners owners;
    std::optional<TurnSolver::Plan> selected;
    UpkeepResponseScriptRef receipt;
    OFWork raw_work;
    int draw_after=0,tutor_depth=0,tutor_watch=0;
    bool look_opponent=false,reveal_bound=false;
};
struct OFResult
{
    GameState board;
    OFOwners owners;
    OFWork before,after;
    std::vector<OFEvent> events;
    std::vector<std::string> actions;
    std::uint64_t digest=0;
    int outcome=-1;
    std::string exception;
};
// Normal game cache reset and one independent epoch BEFORE entering each arm.
// Production TakeTurn/solver drivers then advance their own epochs normally.
// No observer-depth/cap overrides, no counter reset between preflight/fallback.
OFResult OFRun(const GameState& initial,bool pre,int mode,bool observe=true,bool seed_pins=false,
               const std::function<void(AIEngine&)>& install_owner={},bool warm_menu=false)
{
    TurnSolver::ClearPerGameCaches();
    const auto previous_epoch=TurnSolver::DecisionEpoch();
    REQUIRE(BeginMainPreparationDecisionForTest()>previous_epoch);
    gamework::Begin(0);
    struct EndMeter{~EndMeter(){gamework::End();}}end_meter;
    AIEngine ai(MulliganProfile::DefaultProfile(),1,0);ai.SetSearchPostCombat(true);
    GameEngine game(ai);GameLogger logger;
    logger.StartGame("old-forecast-oracle",0,"Cantrips",initial.game_seed,{});game.SetLogger(&logger);
    struct RevealBinding
    {
        GameLogger* old=g_reveal_logger;
        explicit RevealBinding(GameLogger* current){g_reveal_logger=current;}
        ~RevealBinding(){g_reveal_logger=old;}
    }reveal(&logger);
    if(seed_pins){MtgTestSeam::SeedMainOraclePins(ai);}
    if(install_owner){install_owner(ai);}
    OFResult result;result.board=initial;
    MtgTestSeam::MainOracleObserver observer;
    if(observe)
    {
        observer=[&](const AIEngine& current,const GameState& board,OFPoint point,
                     const TurnSolver::Plan* selected,const UpkeepResponseScript* receipt)
        {
            // A copied trial AI may retain this callback. Bind this trace to
            // the exact native root engine; trial scopes are filtered above.
            if(&current!=&ai){return;}
            // Copy owned values only: no menus, keys, provider calls or Witness.
            OFEvent event{point,board,MtgTestSeam::MainOracleOwners(current)};
            if(selected){event.selected=*selected;}
            if(receipt){event.receipt=std::make_shared<const UpkeepResponseScript>(*receipt);}
            event.raw_work=OFReadWork();event.draw_after=g_reorder_draw_after;
            event.look_opponent=g_look_target_opponent;event.reveal_bound=g_reveal_logger==&logger;
            event.tutor_depth=tutorpin::t_depth;event.tutor_watch=tutorpin::t_watch;
            result.events.push_back(std::move(event));
        };
    }
    MtgTestSeam::SetMainOracle(ai,mode,std::move(observer));result.before=OFReadWork();
    // Deliberate matched warm-history control. Count this work; no reset follows.
    if(warm_menu){(void)CollectUpkeepResponses(result.board,UpkeepResponseScript::Control::PaymentOwned,false);}
    try
    {
        // Drives BOTH actual main execution and the native continuation through
        // combat/cleanup/next upkeep/draw/next main; no forecast suffix apply.
        result.outcome=game.PlayOutFrom(result.board,initial.turn_number+1,
            pre?GameEngine::ResumeAt::Main1:GameEngine::ResumeAt::Main2);
    }
    catch(const std::exception& e){result.exception=std::string(typeid(e).name())+":"+e.what();}
    result.owners=MtgTestSeam::MainOracleOwners(ai);result.after=OFReadWork();
    logger.EndGame(result.outcome);result.digest=logger.Digest();result.actions=logger.ActionLines();
    MtgTestSeam::SetMainOracle(ai,-1);return result;
}
void OFSameEnd(const OFResult& a,const OFResult& b)
{
    CHECK(a.exception==b.exception);CHECK(a.outcome==b.outcome);
    // Complete GameState, including script roots/control/cursors and memo
    // pointers. Keep raw terminal fields too; never normalize predicted pins.
    CHECK(boardid::BoardsEqual(a.board,b.board));CHECK(a.owners==b.owners);
    CHECK(a.digest==b.digest);CHECK(a.actions==b.actions);
}
void OFSameArm(const OFResult& a,const OFResult& b)
{
    OFSameEnd(a,b);CHECK(OFDelta(a.after,a.before)==OFDelta(b.after,b.before));
    REQUIRE(a.events.size()==b.events.size());
    for(std::size_t i=0;i<a.events.size();++i)
    {
        CAPTURE(i);const auto& x=a.events[i];const auto& y=b.events[i];
        CHECK(x.point==y.point);CHECK(boardid::BoardsEqual(x.board,y.board));
        CHECK(x.owners==y.owners);CHECK(x.selected==y.selected);CHECK(x.receipt==y.receipt);
        CHECK(x.draw_after==y.draw_after);CHECK(x.look_opponent==y.look_opponent);
        CHECK(x.tutor_depth==y.tutor_depth);CHECK(x.tutor_watch==y.tutor_watch);
        CHECK(x.reveal_bound==y.reveal_bound);
        CHECK(OFDelta(x.raw_work,a.before)==OFDelta(y.raw_work,b.before));
    }
}
std::vector<const OFEvent*> OFAt(const OFResult& r,OFPoint point)
{
    std::vector<const OFEvent*> out;
    for(const auto& event:r.events){if(event.point==point){out.push_back(&event);}}return out;
}
void OFSameActual(const OFResult& original,const OFResult& candidate)
{
    OFSameEnd(original,candidate);
    const auto a=OFAt(original,OFPoint::Applied),b=OFAt(candidate,OFPoint::Applied);
    REQUIRE(a.size()==b.size());
    for(std::size_t i=0;i<a.size();++i)
    {
        CAPTURE(i);
        // These are the exact freshly rebound one-choice scripts actually
        // applied by the existing catch, NOT the original forecast suffixes.
        REQUIRE(a[i]->receipt);REQUIRE(b[i]->receipt);
        CHECK(a[i]->receipt==b[i]->receipt);
        CHECK(boardid::BoardsEqual(a[i]->board,b[i]->board));
        CHECK(a[i]->owners==b[i]->owners);
    }
    const auto ready_a=OFAt(original,OFPoint::Ready),ready_b=OFAt(candidate,OFPoint::Ready);
    if(!ready_a.empty() && !ready_b.empty())
    {CHECK(boardid::BoardsEqual(ready_a[0]->board,ready_b[0]->board));CHECK(ready_a[0]->owners==ready_b[0]->owners);}
    const auto preflight=OFAt(candidate,OFPoint::Preflight),selected=OFAt(original,OFPoint::Selected);
    if(!preflight.empty() && preflight[0]->receipt && !selected.empty())
    {
        REQUIRE(selected[0]->receipt);
        const auto& old=*selected[0]->receipt;const auto& current=*preflight[0]->receipt;
        REQUIRE_FALSE(old.choices.empty());REQUIRE(current.choices.size()==1);
        CHECK(old.root_h1==current.root_h1);CHECK(old.root_h2==current.root_h2);
        CHECK(old.control==current.control);CHECK(old.choices.front()==current.choices.front());
    }
    // Do not assert equal full Selected scripts: A forecasts a whole suffix;
    // B may carry exactly one current receipt. Both complete originals remain
    // captured in events for reviewing any differing live future pins.
}
GameState OFFixture(bool pre,int variant)
{
    auto s=CMSPaidSpell(pre,variant==3?0:1,variant==3?"Gitaxian Probe":"Opt");
    s.game_seed=0x4f464f5241434c45ull;
    if(variant==1){s.players[0].hand={CC("Lightning Bolt",502)};} // negative preflight
    if(variant==2){s.players[1].life=2;} // terminal trigger before the spell draws
    if(variant==3){CL(s.players[0].library,{CC("Lightning Bolt",601),CC("Island",602)});}
    if(variant==4){s.players[0].library.clear();} // terminal failed draw
    if(variant==5 || variant==6)
    {
        // Constructed boundary-host checkpoints, explicitly NOT native Cantrips
        // history: old normal drain must invalidate the transported current key.
        s.deck_has_turn_gods=true;
        if(variant==5){s.keranos_pending_land_draws=1;}
        else{s.keranos_pending_nonland_hits=1;s.players[1].life=2;}
    }
    if(variant==7 || variant==9)
    {
        s=CBOnline();s.stack_rules_observable=true;s.game_seed=0x4f464f5241434c45ull;
        s.phase=pre?Phase::PreCombatMain:Phase::PostCombatMain;s.step=Step::MainPhase;
        if(variant==7){s.players[0].hand={CC("Lightning Bolt",502)};}
        else{s.players[0].hand.clear();}
        CL(s.players[0].library,{CC("Island",601),CC("Mountain",602)});
    }
    if(variant==8)
    {
        s=CMSPaidSpell(pre,2);s.game_seed=0x4f464f5241434c45ull;
        REQUIRE(s.stack.size()==3);
        // Constructed placement host from two ACTUALLY generated cast-trigger
        // receipts; this does not assert native declared-attack history.
        s.waiting_declared_attack_triggers={s.stack[1],s.stack[2]};s.stack.resize(1);
    }
    return s;
}
}

TEST_CASE("Cantrips OLD forecast oracle: original full TakeTurn versus shortcut through native continuation")
{
    if(HumanPlayActive()||DecisionUnpruned()){return;}
    HumanPlaySuppress autonomous;CBArm arm(true,true,true,true);
    for(bool pre:{false,true})for(int variant:{0,1,2,3,4,5,6,7,8,9})
    {
        CAPTURE(pre);CAPTURE(variant);const auto initial=OFFixture(pre,variant);
        const auto a0=OFRun(initial,pre,0),a1=OFRun(initial,pre,0);
        const auto b0=OFRun(initial,pre,1),b1=OFRun(initial,pre,1),a2=OFRun(initial,pre,0);
        const auto b2=OFRun(initial,pre,1),a3=OFRun(initial,pre,0); // reverse B/A
        OFSameArm(a0,a1);OFSameArm(a0,a2);OFSameArm(a0,a3);
        OFSameArm(b0,b1);OFSameArm(b0,b2);
        OFSameActual(a0,b0);OFSameActual(a2,b2);OFSameActual(a3,b1);
        CHECK(OFAt(a0,OFPoint::Preflight).empty()); // ORIGINAL does not preflight
        if(variant==0 || variant==2 || variant==3 || variant==4 || variant==5 || variant==6)
        {
            const auto initial_preflight=OFAt(b0,OFPoint::Preflight);
            REQUIRE_FALSE(initial_preflight.empty());REQUIRE(initial_preflight[0]->receipt);
        }
        if(variant==9)
        {
            const auto empty=CollectUpkeepResponses(initial,UpkeepResponseScript::Control::PaymentOwned,false);
            REQUIRE(empty.size()==1);CHECK(empty[0].kind==UpkeepResponseChoice::Kind::Pass);
            AIEngine check(MulliganProfile::DefaultProfile(),1,0);check.SetSearchPostCombat(true);
            CHECK_FALSE(MtgTestSeam::CurrentMainSingleton(check,initial,pre));
        }

        if(variant!=7 && variant!=9)
        {
            const auto chosen=OFAt(a0,OFPoint::Selected);REQUIRE_FALSE(chosen.empty());
            REQUIRE(chosen[0]->selected);REQUIRE(chosen[0]->selected->main_preparation);
            // Root/control/ENTIRE forecast retained, not manufactured from B.
            CHECK(chosen[0]->receipt==chosen[0]->selected->main_preparation);
        }
        if(variant==0)
        {
            const auto c0=OFRun(initial,pre,2),c1=OFRun(initial,pre,2);
            OFSameArm(c0,c1);OFSameActual(a0,c0);OFSameActual(c0,b0);
        }
        if(variant==3)
        {
            bool saw_bolt=false;
            for(const auto* actual:OFAt(b0,OFPoint::Applied))
            {
                const auto found=std::find_if(actual->board.players[0].hand.begin(),actual->board.players[0].hand.end(),
                    [](const Card& c){return c.m_number==601&&c.m_name=="Lightning Bolt";});
                if(found==actual->board.players[0].hand.end()){continue;}
                auto copy=actual->board;
                const auto next=CollectUpkeepResponses(copy,UpkeepResponseScript::Control::PaymentOwned,false);
                CHECK(next.size()>1);CHECK(LineBillPayableFor(copy,EffectiveSpellCost(CD("Lightning Bolt"),copy),false));
                saw_bolt=true;break;
            }
            CHECK(saw_bolt);
        }
        if(variant==5 || variant==6){CHECK_FALSE(OFAt(b0,OFPoint::Invalidated).empty());}
        if(variant==7)
        {
            AIEngine check(MulliganProfile::DefaultProfile(),1,0);check.SetSearchPostCombat(true);
            CHECK_FALSE(MtgTestSeam::CurrentMainSingleton(check,initial,pre));
            CHECK(std::any_of(b0.board.players[0].graveyard.begin(),b0.board.players[0].graveyard.end(),
                [](const Card& c){return c.m_number==502&&c.m_name=="Lightning Bolt";}));
        }
    }
}

TEST_CASE("Cantrips OLD forecast oracle: negative full preflight has its own deterministic accounting control")
{
    if(HumanPlayActive()||DecisionUnpruned()){return;}
    HumanPlaySuppress autonomous;CBArm arm(true,true,true,true);
    for(bool pre:{false,true})
    {
        const auto initial=OFFixture(pre,1);
        const auto full=CollectUpkeepResponses(initial,UpkeepResponseScript::Control::PaymentOwned,false);
        const auto first=CollectUpkeepResponses(initial,UpkeepResponseScript::Control::PaymentOwned,true);
        REQUIRE(full.size()>1);REQUIRE(first.size()==1);
        // Those fixture preconditions precede each arm's normal fresh reset.
        const auto a0=OFRun(initial,pre,0),a1=OFRun(initial,pre,0);
        const auto c0=OFRun(initial,pre,2),c1=OFRun(initial,pre,2),a2=OFRun(initial,pre,0);
        OFSameArm(a0,a1);OFSameArm(a0,a2);OFSameArm(c0,c1);OFSameActual(a0,c0);
        const auto preflights=OFAt(c0,OFPoint::Preflight);REQUIRE_FALSE(preflights.empty());
        CHECK_FALSE(preflights[0]->receipt);
        // C intentionally collects and then uses the complete ORIGINAL path.
        // A/C work need not be equal: record both, never erase the added work.
        INFO("A units="<<OFDelta(a0.after,a0.before).units<<" C units="<<OFDelta(c0.after,c0.before).units);
        INFO("A priced="<<OFDelta(a0.after,a0.before).priced<<" C priced="<<OFDelta(c0.after,c0.before).priced);
        const auto warm_a0=OFRun(initial,pre,0,true,false,{},true);
        const auto warm_c0=OFRun(initial,pre,2,true,false,{},true);
        const auto warm_a1=OFRun(initial,pre,0,true,false,{},true);
        const auto warm_c1=OFRun(initial,pre,2,true,false,{},true);
        OFSameArm(warm_a0,warm_a1);OFSameArm(warm_c0,warm_c1);OFSameActual(warm_a0,warm_c0);
        // Cold-versus-warm and A-versus-C work deltas remain recorded, not
        // asserted equal or removed as an unproved cache-noise exemption.

    }
}

TEST_CASE("Cantrips OLD forecast oracle: observer and live future pin controls retain complete values")
{
    if(HumanPlayActive()||DecisionUnpruned()){return;}
    HumanPlaySuppress autonomous;CBArm arm(true,true,true,true);
    for(bool pre:{false,true})
    {
        auto initial=OFFixture(pre,0);
        // Nonterminal future receipts intentionally stay live until their
        // normal consumer/overwrite. Full GameState comparison retains these.
        initial.scripted_saga_target=2;initial.scripted_upkeep_land_search=1;
        // Constructed foreign-consumer checkpoint: native cleanup has excess
        // lands to shed, and next upkeep reaches a real Vial charge consumer.
        // This is explicitly outside native Cantrips deck-history coverage.
        CP(initial,"Aether Vial",701);
        for(int i=0;i<8;++i){initial.players[0].hand.push_back(CC("Island",710+i));}

        const auto a0=OFRun(initial,pre,0,true,true),a1=OFRun(initial,pre,0,true,true);
        const auto b0=OFRun(initial,pre,1,true,true),a2=OFRun(initial,pre,0,true,true);
        OFSameArm(a0,a1);OFSameArm(a0,a2);OFSameActual(a0,b0);
        const auto no_observer=OFRun(initial,pre,0,false,true);
        OFSameEnd(a0,no_observer);
        CHECK(OFDelta(a0.after,a0.before)==OFDelta(no_observer.after,no_observer.before));
        // Strict comparisons also apply in terminal fixtures above. A residual
        // terminal-only prediction is reported, not dropped to green this test.
    }
}

TEST_CASE("Cantrips OLD forecast oracle: installed script owners and cursors preserve baseline acceptance")
{
    if(HumanPlayActive()||DecisionUnpruned()){return;}
    HumanPlaySuppress autonomous;CBArm arm(true,true,true,true);
    for(bool pre:{false,true})
    for(auto control:{UpkeepResponseScript::Control::Explicit,UpkeepResponseScript::Control::PaymentOwned})
    for(std::size_t cursor:{std::size_t{0},std::size_t{1},std::size_t{2}})
    {
        auto initial=OFFixture(pre,0);
        auto owned=std::make_shared<UpkeepResponseScript>();owned->control=control;
        owned->choices=CollectUpkeepResponses(initial,control,false);
        const auto root=TurnSolver::MainPreparationStateKey(initial,pre);
        owned->root_h1=root.first;owned->root_h2=root.second;
        initial.scripted_upkeep_responses=owned;initial.upkeep_response_cursor=cursor;
        AIEngine guard(MulliganProfile::DefaultProfile(),1,0);guard.SetSearchPostCombat(true);
        const auto before=initial;CHECK_FALSE(MtgTestSeam::CurrentMainSingleton(guard,initial,pre));
        CHECK(boardid::BoardsEqual(initial,before));
        const auto a0=OFRun(initial,pre,0),a1=OFRun(initial,pre,0),b0=OFRun(initial,pre,1);
        OFSameArm(a0,a1);OFSameActual(a0,b0); // includes identical exceptions, if any
    }
    // An already committed owner bypasses the fast step without losing its
    // plan. Compare the actual host rather than interpreting this as a suffix.
    const auto install=[](AIEngine& ai)
    {TurnSolver::Plan idle;idle.land_decided=true;MtgTestSeam::CommitPhasePlan(ai,idle,false);};
    const auto initial=OFFixture(false,0);
    const auto a=OFRun(initial,false,0,true,false,install),b=OFRun(initial,false,1,true,false,install);
    OFSameActual(a,b);
    // Constructed owner receipts share their EXACT immutable objects across
    // arms. Unsupported Cantrips observed routes may clear them only through
    // the unchanged production admission logic; no test pretends native capture.
    TurnSolver::ObservedPhase phase;phase.phase.is_pre_combat=false;
    phase.phase.plan.land_decided=true;phase.original_plan=std::make_shared<const TurnSolver::Plan>(phase.phase.plan);
    phase.entry=std::make_shared<const GameState>(initial);phase.exit=phase.entry;
    TurnSolver::ObservedContinuation observed;observed.provenance=TurnSolver::ObservedContinuation::Provenance::SimulatedSuffix;
    observed.phases={phase};observed.terminal=phase.exit;
    const auto observed_owner=[&](AIEngine& ai){MtgTestSeam::SetPendingObserved(ai,observed);};
    const auto native_owner=[&](AIEngine& ai){MtgTestSeam::CommitObservedNativePhase(ai,phase);};
    for(const std::function<void(AIEngine&)>& owner:{std::function<void(AIEngine&)>(observed_owner),
                                                  std::function<void(AIEngine&)>(native_owner)})
    {
        AIEngine guarded(MulliganProfile::DefaultProfile(),1,0);guarded.SetSearchPostCombat(true);owner(guarded);
        const auto old_owners=MtgTestSeam::MainOracleOwners(guarded);
        CHECK_FALSE(MtgTestSeam::CurrentMainSingleton(guarded,initial,false));
        CHECK(old_owners==MtgTestSeam::MainOracleOwners(guarded));
        const auto old0=OFRun(initial,false,0,true,false,owner),old1=OFRun(initial,false,0,true,false,owner);
        const auto new0=OFRun(initial,false,1,true,false,owner);
        OFSameArm(old0,old1);OFSameActual(old0,new0);
    }
}
