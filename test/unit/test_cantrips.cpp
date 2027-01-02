#include <doctest/doctest.h>
#include "ai/AIEngine.h"
#include "ai/BoardIdentity.h"
#include "ai/BottomKeepTarget.h"
#include "ai/Combat.h"
#include "ai/DecisionProviders.h"
#include "ai/ManaPayment.h"
#include "ai/LandPlay.h"
#include "ai/ManaOracle.h"
#include "ai/HeuristicArm.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/EffectHandler.h"
#include "core/GameEngine.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "core/UpkeepPriority.h"
#include "core/WorkCounters.h"
#include "deck/DeckLoader.h"
#include "runner/GoldFishRunner.h"
#include "mtg_test_seam.h"
#include <array>
#include <set>
#include <map>

extern thread_local int g_tapdbg_oracle_apply;

namespace {
const CardDefinition& CD(const char* name)
{
    static const bool loaded = [] {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
    const auto* d = CardDatabase::Instance().Lookup(name);
    REQUIRE(d != nullptr);
    return *d;
}
Card CC(const char* name, int number)
{ Card c = CD(name).card; c.m_number = number; return c; }
void CL(Library& lib, std::initializer_list<Card> cards)
{ lib.assign(cards.begin(),cards.end()); }
GameState CS()
{
    static const CantripsProvider provider;
    GameState s; s.m_provider = &provider; s.turn_number = 3;
    s.phase = Phase::PreCombatMain; s.active_player_index = 0;
    s.players[0].life = s.players[1].life = 20; s.own_death_live = true;
    return s;
}
void CP(GameState& s, const char* name, int number, int who = 0)
{
    Permanent p; p.card = CC(name,number); p.controller_index = p.owner_index = who;
    s.battlefield.push_back(p);
}
void ResolveC(GameState& s, const char* name, int number = 50, int scry = -1, int target = 0)
{
    StackEntry e; e.source = CC(name,number); e.controller_index = 0;
    e.type = StackEntry::EntryType::Spell; e.scry_pin = static_cast<std::int8_t>(scry);
    e.player_target = target;
    CHECK(EffectHandler::Resolve(s,e,CD(name)));
}
struct CBArm
{
    heurarm::Arm old = heurarm::t_arm;
    explicit CBArm(bool buckets = true, bool prune = true, bool scry = false, bool reorder = false)
    {
        heurarm::t_arm[heurarm::CANTRIPS_BUCKETS] = buckets;
        heurarm::t_arm[heurarm::CANTRIPS_CANTRIP_PRUNE] = prune;
        heurarm::t_arm[heurarm::CANTRIPS_SCRY_PRUNE] = scry;
        heurarm::t_arm[heurarm::CANTRIPS_REORDER_PRUNE] = reorder;
    }
    ~CBArm() { heurarm::t_arm = old; }
};
// The two Cantrips response prunes ship DEFAULT ON (USER 2026-12-24: "We don't need to respond in this deck unless we
// were playing 1v1 against an opponent."). Tests of the owned priority host's own capability (upkeep / in-response /
// native-window instant casts) pin both off, as MTG_UNPRUNED or a control mode would: the host must still find those
// lines when a mode asks for them.
struct NoResponsePrune
{
    heurarm::Arm old = heurarm::t_arm;
    NoResponsePrune()
    {
        heurarm::t_arm[heurarm::CANTRIPS_RESPONSE_PRUNE] = 0;
        heurarm::t_arm[heurarm::CANTRIPS_PREP_CAST_PRUNE] = 0;
    }
    ~NoResponsePrune() { heurarm::t_arm = old; }
};
// The shipped CantripsProvider never aims Portent at the opponent's library (USER 2026-12-23). The vector/lazy
// sequence-binding tests still need a provider that offers that target, as MTG_UNPRUNED does.
struct OpponentPortentProvider : CantripsProvider
{ bool OffersOpponentLookTarget(const GameState&, const CardDefinition&) const override { return true; } };
template<class T> struct Hook
{
    T*& slot; T* old;
    Hook(T*& p,T& f):slot(p),old(p){slot=&f;}
    ~Hook(){slot=old;}
};
}

TEST_CASE("Cantrips: live costs, route redundancy, and neutral certificate")
{
    for (const auto& [name,mv] : std::vector<std::pair<const char*,int>>{
        {"Opt",1},{"Sleight of Hand",1},{"Portent",1},{"Talrand, Sky Summoner",4},
        {"Manamorphose",2},{"Fiery Inscription",3},{"Guttersnipe",3}})
    { CAPTURE(name); CHECK(CD(name).card.m_mana_cost.ManaValue() == mv); }
    for (const char* name : {"Fiery Inscription","Guttersnipe","Talrand, Sky Summoner"})
    { Decklist d; d.mainboard={CC("Island",1),CC(name,2)};
      CHECK(std::string(DetectDecisionProvider(d).Name()) == "Cantrips"); }
    Decklist neutral;int number=100;
    for(const char* name : {"Brainstorm","Gitaxian Probe","Ponder","Preordain","Lightning Bolt",
                            "Cascade Bluffs","Island","Izzet Boilerworks","Steam Vents","Sulfur Falls"})
    { neutral.mainboard.push_back(CC(name,number++)); }
    CHECK(std::string(DetectDecisionProvider(neutral).Name()) == "Generic");
    CHECK(CantripsProvider{}.Certificate().state == CertState::NotAssessed);
}

// Run separately with MTG_HUMAN_PLAY=1 and --test-case="Cantrips human priority:*".
// HumanPlayActive is process-static; the ordinary autonomous suite stays unchanged.
TEST_CASE("Cantrips human priority: unpaid proposal returns control; paid spell owns real priority")
{
    if (!HumanPlayActive()) { return; }
    for (bool payable : {false,true})
    {
        CAPTURE(payable);
        auto s=CS();s.stack_rules_observable=true;s.players[0].lands_played_this_turn=1;
        CP(s,payable?"Mountain":"Cascade Bluffs",1);CP(s,"Guttersnipe",2);
        s.players[0].hand={CC("Lightning Bolt",11)};
        if(!payable){s.players[0].hand.push_back(CC("Manamorphose",12));}
        CL(s.players[0].library,{CC("Island",21)});
        int menus=0,targets=0,responses=0;
        AIEngine ai;
        ai.SetExternalChooser([&](const GameState& now,std::vector<TurnSolver::Plan>& plans,bool pre)
        {
            CHECK(pre);CHECK(now.phase==Phase::PreCombatMain);CHECK(now.stack.empty());
            ++menus;
            const auto bolt=std::find_if(plans.begin(),plans.end(),[](const auto& p)
            {return !p.actions.empty() && p.actions[0].card_name=="Lightning Bolt";});
            if(menus==1){REQUIRE(bolt!=plans.end());return static_cast<int>(bolt-plans.begin());}
            if(!payable){CHECK(bolt!=plans.end());}
            return -1;
        });
        TargetChooser target=[&](const GameState& now,const CardDefinition&,int,int,int,const std::vector<ChosenTarget>&)
        {++targets;CHECK(now.spells_cast_this_turn==0);return std::vector<ChosenTarget>{{0,0,0}};};
        UpkeepResponseChooser priority=[&](const GameState& now,const std::vector<UpkeepResponseChoice>& menu)
        {
            CHECK(payable);++responses;CHECK(now.spells_cast_this_turn==1);
            if(responses==1){REQUIRE(now.stack.size()==2);CHECK(now.players[0].life==20);CHECK(now.players[1].life==20);}
            const auto pass=std::find_if(menu.begin(),menu.end(),[](const auto& c)
            {return c.kind==UpkeepResponseChoice::Kind::Pass;});
            REQUIRE(pass!=menu.end());return static_cast<int>(pass-menu.begin());
        };
        std::vector<std::string> drops,reasons;
        g_play_hooks_installed=true; // Mirror the CLI installer's sticky preview-pause latch.
        {Hook h1(g_play_target_chooser,target);Hook h2(g_play_upkeep_response_chooser,priority);
         PlayDropSinkScope sink(&drops,&reasons);
         CHECK_NOTHROW(ai.TakeTurn(s,true));}
        CHECK(menus==2);CHECK(targets==1);CHECK(s.stack.empty());CHECK(s.floating_mana.Total()==0);
        CHECK(s.phase==Phase::PreCombatMain);CHECK(s.players[0].life==(payable?17:20));
        CHECK(s.players[1].life==(payable?18:20));CHECK(s.spells_cast_this_turn==(payable?1:0));
        CHECK(s.battlefield[0].tapped==payable);CHECK(s.players[0].hand.size()==(payable?0:2));
        if(payable){CHECK(responses>0);CHECK(drops.empty());CHECK(s.players[0].graveyard.size()==1);}
        else{CHECK(responses==0);REQUIRE(s.players[0].hand.size()==2);CHECK(s.players[0].hand[0].m_number==11);
             CHECK(s.players[0].hand[1].m_number==12);
             CHECK(s.players[0].graveyard.empty());CHECK(drops==std::vector<std::string>{"Lightning Bolt"});
             REQUIRE(reasons.size()==1);CHECK_FALSE(reasons[0].empty());}
    }
}

TEST_CASE("Cantrips human priority: proposals commit prefixes; rejected sequences preserve the open land drop")
{
    if (!HumanPlayActive()) { return; }
    for (bool authored : {false,true})
    {
        CAPTURE(authored);
        auto s=CS();s.stack_rules_observable=true;
        CP(s,"Mountain",1);CP(s,"Mountain",2);CP(s,"Mountain",3);
        s.players[0].hand={CC("Island",10),CC("Izzet Boilerworks",11),
                           CC("Fiery Inscription",12),CC("Lightning Bolt",13)};
        CL(s.players[0].library,{CC("Island",21)});
        int menus=0,responses=0;
        AIEngine ai;
        const std::vector<std::string> sequence={"**","land=Island",
            "cast=Fiery Inscription#12","cast=Lightning Bolt#13"};
        ai.SetExternalChooser([&](const GameState& now,std::vector<TurnSolver::Plan>& plans,bool pre)
        {
            CHECK(pre);CHECK(now.stack.empty());
            if (++menus>1) { return -1; }
            const auto found=std::find_if(plans.begin(),plans.end(),[](const auto& p)
            { return p.land_to_play=="Island" && p.actions.size()==2
                && p.actions[0].card_name=="Fiery Inscription"
                && p.actions[1].card_name=="Lightning Bolt"; });
            REQUIRE(found!=plans.end());
            const auto preview=PrepareHumanCommit(now,*found,authored?sequence:std::vector<std::string>{},pre,true);
            CHECK(preview.priority_pending);CHECK(preview.unpayable==authored);
            CHECK(preview.errors.empty()!=authored);CHECK(preview.dropped.empty());
            return static_cast<int>(found-plans.begin());
        });
        CastOrderChooser order=[&](int){return authored?sequence:std::vector<std::string>{};};
        UpkeepResponseChooser priority=[&](const GameState& now,const std::vector<UpkeepResponseChoice>& menu)
        {
            CHECK_FALSE(authored);++responses;CHECK(now.spells_cast_this_turn==1);
            const auto pass=std::find_if(menu.begin(),menu.end(),[](const auto& c)
            {return c.kind==UpkeepResponseChoice::Kind::Pass;});
            if(pass!=menu.end()) { return static_cast<int>(pass-menu.begin()); }
            const auto ring=std::find_if(menu.begin(),menu.end(),[](const auto& c)
            {return c.kind==UpkeepResponseChoice::Kind::RingResolve;});
            REQUIRE(ring!=menu.end());return static_cast<int>(ring-menu.begin());
        };
        g_play_hooks_installed=true;
        {Hook h1(g_play_cast_order_chooser,order);Hook h2(g_play_upkeep_response_chooser,priority);
         CHECK_NOTHROW(ai.TakeTurn(s,true));}
        CHECK(menus==2);CHECK(s.stack.empty());CHECK(s.phase==Phase::PreCombatMain);
        CHECK(s.players[0].life==20);CHECK(s.players[1].life==20);
        CHECK(s.players[0].lands_played_this_turn==(authored?0:1));
        CHECK(s.spells_cast_this_turn==(authored?0:1));
        CHECK(s.players[0].hand.size()==(authored?4:2));
        CHECK(s.battlefield.size()==(authored?3:5));
        CHECK(s.players[0].graveyard.empty());
        if(authored)
        { CHECK(responses==0);CHECK(s.floating_mana.Total()==0);
          for(const auto& p:s.battlefield){CHECK_FALSE(p.tapped);} }
        else
        { CHECK(responses>0);
          const int untapped=std::count_if(s.battlefield.begin(),s.battlefield.end(),
              [](const Permanent& p){return p.card.IsLand() && !p.tapped;});
          CHECK(untapped+s.floating_mana.Total()==1);
          CHECK(s.players[0].hand[0].m_name=="Izzet Boilerworks");
          CHECK(s.players[0].hand[1].m_name=="Lightning Bolt"); }
    }
}

TEST_CASE("Cantrips human priority: validation is partial and restores diagnostic state at a real boundary")
{
    if (!HumanPlayActive()) { return; }
    auto s=CS();s.stack_rules_observable=true;
    CP(s,"Mountain",1);CP(s,"Guttersnipe",2);
    s.players[0].hand={CC("Island",10),CC("Lightning Bolt",11),CC("Sleight of Hand",12)};
    CL(s.players[0].library,{CC("Island",21),CC("Mountain",22)});
    const auto plans=TurnSolver::EnumerateMainPlans(s,true);
    const auto plan=std::find_if(plans.begin(),plans.end(),[](const auto& p)
    { return p.land_to_play=="Island" && p.actions.size()==2
        && p.actions[0].card_name=="Lightning Bolt" && p.actions[1].card_name=="Sleight of Hand"; });
    REQUIRE(plan!=plans.end());
    int prompts=0;
    UpkeepResponseChooser priority=[&](const GameState&,const auto&){++prompts;return 0;};
    TargetChooser target=[&](const GameState&,const CardDefinition&,int,int,int,const auto&)
    {++prompts;return std::vector<ChosenTarget>{{0,0,1}};};
    std::vector<std::string> casts={"outer cast"},acts={"outer activation"};
    std::vector<int> sweep={42};
    manaoracle::RouteTape tape;
    const GameState* sweep_target=&s;
    g_play_hooks_installed=true;
    Hook h1(g_play_upkeep_response_chooser,priority);Hook h2(g_play_target_chooser,target);
    Hook h3(g_play_dropped_cast_sink,casts);Hook h4(g_act_drop_sink,acts);
    Hook h5(g_endm1_sweep_tap_sink,sweep);Hook h6(g_endm1_sweep_tap_target,*sweep_target);
    Hook h7(manaoracle::t_route_tape,tape);
    const int debug_count=g_tapdbg_oracle_apply;
    for(bool deep:{false,true})
    {
        CAPTURE(deep);
        const auto audit=manaoracle::AuditLine(s,true,*plan,&plans,400,deep);
        CHECK(audit.partial=="requires actual priority decisions");
        CHECK_FALSE(audit.audited);CHECK_FALSE(audit.engine_full);CHECK_FALSE(audit.payable);
        CHECK(audit.sibling==-1);CHECK(audit.pays.empty());CHECK(audit.rollback.empty());
        CHECK(audit.dropped.empty());CHECK(audit.other_order.empty());
        CHECK(g_play_dropped_cast_sink==&casts);CHECK(g_act_drop_sink==&acts);
        CHECK(g_endm1_sweep_tap_sink==&sweep);CHECK(g_endm1_sweep_tap_target==&s);
        CHECK(manaoracle::t_route_tape==&tape);
        CHECK(g_tapdbg_oracle_apply==debug_count);
        CHECK(g_play_upkeep_response_chooser==&priority);CHECK(g_play_target_chooser==&target);
        CHECK(casts==std::vector<std::string>{"outer cast"});
        CHECK(acts==std::vector<std::string>{"outer activation"});CHECK(sweep==std::vector<int>{42});
        CHECK(tape.links.empty());CHECK(prompts==0);
        CHECK(s.players[0].hand.size()==3);CHECK(s.players[0].lands_played_this_turn==0);
        CHECK(s.players[0].graveyard.empty());CHECK(s.stack.empty());CHECK_FALSE(s.battlefield[0].tapped);
        CHECK(s.players[1].life==20);CHECK(s.spells_cast_this_turn==0);
    }
}

TEST_CASE("Opt: searched scry pin changes the draw and is scoped to this resolution")
{
    // This case verifies the complete baseline menu; prune-specific cases opt in separately.
    CBArm baseline(false,false,false,false);
    auto base=CS();base.stack_rules_observable=true; CL(base.players[0].library,{CC("Island",11),CC("Lightning Bolt",12),CC("Mountain",13)});
    auto top=base, bottom=base;
    ResolveC(top,"Opt",50,0); ResolveC(bottom,"Opt",50,1);
    CHECK(top.players[0].hand.front().m_name.str() != bottom.players[0].hand.front().m_name.str());
    CHECK(g_scripted_top_choice == -1);
    CP(base,"Island",1); base.players[0].hand.push_back(CC("Opt",2));
    std::set<int> pins;
    for (const auto& a:TurnSolver::CollectActionsForTest(base,true))
    { if(a.card_name=="Opt") {pins.insert(a.scry_pin);} }
    CHECK(pins.size() >= 2);
    CHECK(HasPreDrawLibraryInstant(base));
    base.phase=Phase::Beginning; base.step=Step::Upkeep;
    CHECK_FALSE(GameEngine::UpkeepSpellOptions(base).empty());
}

TEST_CASE("Sleight: mandatory take, no draw event, other card bottomed")
{
    auto s=CS(); CL(s.players[0].library,{CC("Island",11),CC("Lightning Bolt",12),CC("Mountain",13)});
    int calls=0;
    DigChooser take=[&](const GameState&,int,const std::string& source,const std::vector<Card>&,
                       const std::vector<int>& legal,int){++calls; CHECK(source.find("(take ")!=std::string::npos);return legal.back();};
    Hook hook(g_play_dig_chooser,take);
    ResolveC(s,"Sleight of Hand");
    CHECK(calls==1); REQUIRE(s.players[0].hand.size()==1);
    CHECK(s.players[0].hand[0].m_name=="Lightning Bolt");
    CHECK(s.players[0].library[0].m_name=="Mountain");
    CHECK(s.players[0].library[1].m_name=="Island");
    CHECK(s.players[0].cards_drawn_this_turn==0);
}

TEST_CASE("Portent: target library only, no immediate draw, one next-upkeep receipt")
{
    auto s=CS(); s.opponent_library_dealt=true;
    CL(s.players[0].library,{CC("Mountain",11),CC("Opt",12)});
    CL(s.players[1].library,{CC("Island",21),CC("Lightning Bolt",22),CC("Forest",23)});
    TopChooser reverse=[](const GameState&,const std::string& source,const std::vector<Card>&,LookKind kind){
        CHECK(source.find("opponent")!=std::string::npos); CHECK(kind==LookKind::Reorder);
        return TopDisposition{{2,1,0},false};};
    { Hook hook(g_play_top_chooser,reverse); ResolveC(s,"Portent",50,-1,1); }
    CHECK(s.players[0].hand.empty()); CHECK(s.players[0].pending_next_turn_draws==1);
    CHECK(s.players[1].library[0].m_name=="Forest"); CHECK(s.players[0].library[0].m_name=="Mountain");
    ResolveNextTurnUpkeepDraws(s);
    REQUIRE(s.players[0].hand.size()==1); CHECK(s.players[0].hand[0].m_name=="Mountain");
    ResolveNextTurnUpkeepDraws(s); CHECK(s.players[0].hand.size()==1);
    Decklist d;d.mainboard={CC("Portent",1)}; CHECK(GoldFishRunner::DeckTouchesOpponentZones(d));
}

TEST_CASE("Portent: goldfish play never offers the opponent's library (USER 2026-12-23)")
{
    auto s=CS(); s.opponent_library_dealt=true;
    CHECK_FALSE(s.m_provider->OffersOpponentLookTarget(s,CD("Portent")));
    CHECK(s.m_provider->OffersOpponentLookTarget(s,CD("Ponder")));
}

TEST_CASE("Cantrips response prune: instants only in an empty-stack main phase, default on")
{
    auto s=CS(); Action a;
    for (int on : {-1,0,1})
    {
        heurarm::Arm saved=heurarm::t_arm;
        heurarm::t_arm[heurarm::CANTRIPS_RESPONSE_PRUNE]=static_cast<std::int8_t>(on);
        heurarm::t_arm[heurarm::CANTRIPS_PREP_CAST_PRUNE]=0;   // isolate this arm
        const bool pruned = on!=0;   // -1 = the env default, ON (USER 2026-12-24)
        s.phase=Phase::PreCombatMain; s.stack.clear();
        CHECK(s.m_provider->OffersPriorityInstantCast(s,a));
        StackEntry e; e.source=CC("Brainstorm",50); e.controller_index=0; s.stack.push_back(e);
        CHECK(s.m_provider->OffersPriorityInstantCast(s,a)==!pruned);
        s.stack.clear(); s.phase=Phase::Beginning;
        CHECK(s.m_provider->OffersPriorityInstantCast(s,a)==!pruned);
        heurarm::t_arm=saved;
    }
}

TEST_CASE("Cantrips prep-cast prune: no instant casts in any owned priority window, default on")
{
    auto s=CS(); Action a;
    for (int on : {-1,0,1})
    {
        heurarm::Arm saved=heurarm::t_arm;
        heurarm::t_arm[heurarm::CANTRIPS_PREP_CAST_PRUNE]=static_cast<std::int8_t>(on);
        heurarm::t_arm[heurarm::CANTRIPS_RESPONSE_PRUNE]=0;   // isolate this arm
        const bool pruned = on!=0;   // -1 = the env default, ON (USER 2026-12-24)
        s.phase=Phase::PreCombatMain; s.stack.clear();
        CHECK(s.m_provider->OffersPriorityInstantCast(s,a)==!pruned);
        StackEntry e; e.source=CC("Brainstorm",50); e.controller_index=0; s.stack.push_back(e);
        CHECK(s.m_provider->OffersPriorityInstantCast(s,a)==!pruned);
        s.stack.clear(); s.phase=Phase::Beginning;
        CHECK(s.m_provider->OffersPriorityInstantCast(s,a)==!pruned);
        heurarm::t_arm=saved;
    }
}

TEST_CASE("Portent: opponent and self deckout stop later delayed receipts")
{
    auto s=CS(); s.players[1].pending_next_turn_draws=2;
    ResolveNextTurnUpkeepDraws(s);
    CHECK(s.opponent_decked); CHECK_FALSE(s.player_lost_on_draw);
    auto t=CS(); t.compressed_opponent_upkeep=true; t.players[0].pending_next_turn_draws=2; t.players[1].pending_next_turn_draws=1;
    CL(t.players[1].library,{CC("Island",20)});
    ResolveNextTurnUpkeepDraws(t);
    CHECK(t.player_lost_on_draw); CHECK(t.players[1].hand.empty());
}

TEST_CASE("Manamorphose: two independent concrete choices happen before its draw")
{
    auto s=CS(); CL(s.players[0].library,{CC("Opt",11),CC("Island",12)});
    int calls=0;
    EtbColorChooser choose=[&](const GameState& now,int,const std::string& source,const std::vector<int>& menu,int){
        CHECK(source=="Manamorphose"); CHECK(menu==std::vector<int>{0,1,2,3,4});
        CHECK(now.players[0].library.size()==2); CHECK(now.players[0].hand.empty());
        return calls++==0 ? static_cast<int>(Color::Blue) : static_cast<int>(Color::Red);};
    {Hook hook(g_play_etb_color_chooser,choose); ResolveC(s,"Manamorphose");}
    CHECK(calls==2); CHECK(s.floating_mana.blue==1); CHECK(s.floating_mana.red==1);
    CHECK(s.floating_mana.wild==0); CHECK(s.floating_mana.colorless==0);
    REQUIRE(s.players[0].hand.size()==1); CHECK(s.players[0].hand[0].m_name=="Opt");
}

TEST_CASE("Manamorphose: payer assigns split units for the held continuation")
{
    auto s=CS(); const ManaCost saved=g_line_unpaid_cost;
    g_line_unpaid_cost={};g_line_unpaid_cost.white=1;g_line_unpaid_cost.black=1;
    AddAnyCombinationRitualMana(s,CD("Manamorphose"),2);g_line_unpaid_cost=saved;
    CHECK(s.floating_mana.white==1); CHECK(s.floating_mana.black==1);CHECK(s.battlefield.empty());
}

TEST_CASE("Talrand: own casts only; named blue flying Drake survives source removal")
{
    auto s=CS(); CP(s,"Talrand, Sky Summoner",1);CP(s,"Talrand, Sky Summoner",2,1);
    FireOnCastTriggers(s,CD("Opt"),1,nullptr,true);
    REQUIRE(s.stack.size()==1);CHECK(s.battlefield.size()==2);
    const auto trigger=s.stack.back();s.stack.pop_back();s.battlefield.clear();
    CHECK(EffectHandler::Resolve(s,trigger,CD("Talrand, Sky Summoner")));
    REQUIRE(s.battlefield.size()==1);const auto& token=s.battlefield[0];
    CHECK(token.controller_index==0);CHECK(token.card.m_name=="Drake Token");
    CHECK(token.card.m_power==2);CHECK(token.card.m_toughness==2);CHECK(token.HasKeyword(Keyword::Flying));
}

TEST_CASE("Fiery and Guttersnipe: distinct own cast triggers win before an empty-library draw")
{
    auto s=CS();s.players[1].life=4;
    CP(s,"Fiery Inscription",1);CP(s,"Guttersnipe",2);CP(s,"Guttersnipe",3,1);
    StackEntry spell;spell.source=CC("Opt",50);spell.controller_index=0;s.stack.push_back(spell);
    FireOnCastTriggers(s,CD("Opt"),1,nullptr,true);
    REQUIRE(s.stack.size()==3);CHECK(s.players[1].life==4);
    AIEngine ai;GameEngine game(ai);MtgTestSeam::GeResolveStack(game,s);
    CHECK(s.players[1].life==0);CHECK_FALSE(s.player_lost_on_draw);CHECK(s.stack.size()==1);
}

TEST_CASE("Ring: all four levels persist; bearer choice and control changes are object-local")
{
    auto s=CS();CP(s,"Guttersnipe",1);CP(s,"Young Pyromancer",2);
    for(int n=0;n<5;++n){s.pending_ring_temptations.push_back({0,CC("Fiery Inscription",50),InternedName("@R2")});DrainPendingRingTemptations(s);}
    CHECK(static_cast<int>(s.players[0].ring_level)==4);CHECK_FALSE(IsRingBearer(s.battlefield[0]));
    CHECK(IsRingBearer(s.battlefield[1]));CHECK(PermanentIsLegendary(s.battlefield[1]));
    CreateTokenCopyOfCard(s,0,s.battlefield[1].card);
    CHECK_FALSE(IsRingBearer(s.battlefield.back()));CHECK_FALSE(PermanentIsLegendary(s.battlefield.back()));
    GainControlOfPermanent(s,1,0,false,"test");CHECK(IsRingBearer(s.battlefield[1]));
    ChangeControlOfPermanent(s,1,1,"test");ChangeControlOfPermanent(s,1,0,"test");
    CHECK_FALSE(IsRingBearer(s.battlefield[1]));CHECK(static_cast<int>(s.players[0].ring_level)==4);
    auto empty=CS();empty.pending_ring_temptations.push_back({0,CC("Fiery Inscription",50),{}});
    DrainPendingRingTemptations(empty);CHECK(static_cast<int>(empty.players[0].ring_level)==1);
}

TEST_CASE("Ring: live bearer menu, mandatory attack loot, end-combat blocker sacrifice, combat life loss")
{
    auto s=CS();CP(s,"Guttersnipe",1);CP(s,"Talrand, Sky Summoner",2);CP(s,"Monastery Swiftspear",3,1);
    BounceChooser bearer=[](const GameState&,int,const std::string& source,const std::vector<int>& legal,int){
        CHECK(source.find("Ring bearer:")==0);CHECK(legal.size()==2);return 1;};
    {Hook hook(g_play_sacrifice_chooser,bearer);s.pending_ring_temptations.push_back({0,CC("Fiery Inscription",50),{}});DrainPendingRingTemptations(s);}
    CHECK(IsRingBearer(s.battlefield[1]));s.players[0].ring_level=4;
    s.players[0].hand={CC("Opt",11)};CL(s.players[0].library,{CC("Mountain",12)});
    DiscardChooser discard=[](const GameState&,int,const std::vector<int>& legal,int){CHECK(legal.size()==2);return legal.front();};
    {Hook hook(g_play_discard_chooser,discard);ApplyRingAttackLoot(s,0,{1},1);}
    REQUIRE(s.players[0].hand.size()==1);CHECK(s.players[0].hand[0].m_name=="Mountain");
    CHECK(s.players[0].graveyard[0].m_name=="Opt");
    CHECK(RingCanBeBlockedBy(s,s.battlefield[1],s.battlefield[2]));
    s.battlefield[2].card.m_power=3;CHECK_FALSE(RingCanBeBlockedBy(s,s.battlefield[1],s.battlefield[2]));
    FireRingCombatDamage(s,0,{1},{2});CHECK(s.players[1].life==17);CHECK(s.player_dealt_damage_this_turn[1]==0);
    RingBecameBlocked(s,2,{3});ChangeControlOfPermanent(s,1,1,"bearer removed");
    ResolveRingEndCombatSacrifices(s);CHECK(BattlefieldIndexOfNumber(s,3)==-1);
}

TEST_CASE("Ring and Portent: future-relevant state distinguishes exact search keys")
{
    auto s=CS();CP(s,"Guttersnipe",1);const auto key=TurnSolver::SimKeyDigestForTest(s);
    auto other=s;other.players[0].ring_level=1;CHECK(TurnSolver::SimKeyDigestForTest(other)!=key);
    other=s;other.battlefield[0].ring_bearer=true;other.battlefield[0].ring_bearer_controller=0;
    CHECK(TurnSolver::SimKeyDigestForTest(other)!=key);
    other=s;other.players[0].pending_next_turn_draws=1;CHECK(TurnSolver::SimKeyDigestForTest(other)!=key);
    other=s;other.battlefield[0].ring_blocker_sacrifice_pending=true;CHECK(TurnSolver::SimKeyDigestForTest(other)!=key);
}

TEST_CASE("2HG Cantrips: one total Tamanoa gain and per-head damage/loss events")
{
    const auto saved=gamesetup::t_setup;gamesetup::t_setup.opponent_heads=2;
    auto s=CS();s.dmg_events_armed=true;s.deck_tracks_noncombat_damage=true;
    s.deck_has_opp_loss_lifegain=true;s.noncombat_trigger_depth=1;
    CP(s,"Tamanoa",1);CP(s,"Voice of the Blessed",2);CP(s,"Exquisite Blood",3);CP(s,"Chandra's Incinerator",4);
    DealEachOpponentAbilityDamage(s,0,CD("Fiery Inscription"),2);
    CHECK(s.players[1].life==16);CHECK(s.players[0].life==28);
    CHECK(PlusCountersOn(s.battlefield[1])==3); // one Tamanoa gain + two Blood gains
    REQUIRE(s.pending_incinerator_damage.size()==2);
    CHECK(s.pending_incinerator_damage[0].amount==2);CHECK(s.pending_incinerator_damage[1].amount==2);
    CHECK(s.noncombat_damage_received_this_turn[1]==4);
    auto r=CS();CP(r,"Guttersnipe",1);r.battlefield[0].ring_bearer=true;r.battlefield[0].ring_bearer_controller=0;
    r.players[0].ring_level=4;FireRingCombatDamage(r,0,{0},{2});
    CHECK(r.players[1].life==14);CHECK(r.player_dealt_damage_this_turn[1]==0);
    gamesetup::t_setup=saved;
}

TEST_CASE("Portent: draw-trigger lethal ends the game before a second delayed draw")
{
    auto s=CS();s.players[1].life=1;s.deck_has_draw_ping=true;
    CP(s,"Niv-Mizzet, the Firemind",1);CL(s.players[0].library,{CC("Island",11)});
    s.players[0].pending_next_turn_draws=2;ResolveNextTurnUpkeepDraws(s);
    CHECK(OpponentHasLost(s));CHECK_FALSE(s.player_lost_on_draw);CHECK(s.players[0].hand.size()==1);
}

TEST_CASE("Ring: every repeated temptation asks its fresh live bearer menu")
{
    auto s=CS();CP(s,"Guttersnipe",1);CP(s,"Young Pyromancer",2);int calls=0;
    BounceChooser choose=[&](const GameState& now,int,const std::string&,const std::vector<int>& legal,int){
        CHECK(legal.size()==2);CHECK(static_cast<int>(now.players[0].ring_level)==calls+1);return calls++%2;};
    {Hook hook(g_play_sacrifice_chooser,choose);
     s.pending_ring_temptations.push_back({0,CC("Fiery Inscription",50),{}});
     s.pending_ring_temptations.push_back({0,CC("Fiery Inscription",51),{}});
     DrainPendingRingTemptations(s);}
    CHECK(calls==2);CHECK(IsRingBearer(s.battlefield[1]));CHECK_FALSE(IsRingBearer(s.battlefield[0]));
}

TEST_CASE("Ring: Galadriel's already-triggered scry survives the source's legend-rule death")
{
    auto s=CS();CP(s,"Galadriel of Lothlórien",1);CP(s,"Galadriel of Lothlórien",2);
    s.battlefield[1].card.m_supertype_mask &= ~Card::Bit(Supertype::Legendary);
    CL(s.players[0].library,{CC("Opt",11),CC("Lightning Bolt",12),CC("Ponder",13)});
    int scries=0;
    BounceChooser choose=[](const GameState&,int,const std::string&,const std::vector<int>&,int){return 1;};
    TopChooser scry=[&](const GameState&,const std::string&,const std::vector<Card>& looked,LookKind kind){
        CHECK(kind==LookKind::Scry);CHECK(looked.size()==3);++scries;return TopDisposition{{0,1,2},false};};
    {Hook bearer(g_play_sacrifice_chooser,choose);Hook top(g_play_top_chooser,scry);
     s.pending_ring_temptations.push_back({0,CC("Fiery Inscription",50),InternedName("@R2")});DrainPendingRingTemptations(s);}
    CHECK(BattlefieldIndexOfNumber(s,1)==-1);CHECK(scries==1);
}

TEST_CASE("Repeated cantrips: actual solves search fresh resolution receipts and continuations")
{
    for (const char* name : {"Opt","Ponder","Preordain","Brainstorm","Sleight of Hand"})
    {
        INFO("cantrip: " << std::string(name));TurnSolver::ClearPerGameCaches();TurnSolver::SetSearchedPlay(true);
        auto s=CS();s.stack_rules_observable=true;s.players[1].life=15;s.players[0].lands_played_this_turn=1;
        CP(s,"Guttersnipe",1);s.battlefield[0].entered_this_turn=true;
        for(int i=0;i<5;++i){CP(s,"Island",100+i);}CP(s,"Mountain",106);
        s.players[0].hand={CC(name,11),CC("Lightning Bolt",14)};
        for(int i=0;i<18;++i){s.players[0].library.push_back(CC(name,200+i));}
        TurnSolver::Plan root;root.land_decided=true;root.searched_order=true;root.dig_choice=0;root.looktake_choice=0;root.putback_choice=0;
        Action a;a.kind=Action::Kind::CastFromHand;a.def=&CD(name);a.card_name=a.def->card.m_name;
        a.cost=a.def->card.m_mana_cost;a.hand_index=0;a.scry_pin=0;root.actions.push_back(a);
        const auto records=TurnSolver::ApplyPlanInSearchWithPassiveRecordsForTest(s,root,true,1);
        std::set<std::size_t> fresh_entries;
        std::set<int> fresh_receipts;
        for(const auto& event:records.events)
        {
            if(!event.selected_plan){continue;}
            if(event.entry && event.entry->players[0].library.size()<18)
            {fresh_entries.insert(event.entry->players[0].library.size());}
            if(event.selected_plan->main_preparation)
            {for(const auto& choice:event.selected_plan->main_preparation->choices)
             {if(choice.kind==UpkeepResponseChoice::Kind::SpellResolve&&choice.card_number>=200)
              {fresh_receipts.insert(choice.card_number);}}}
        }
        INFO("fresh standalone continuations="<<fresh_entries.size()<<", fresh owned receipts="<<fresh_receipts.size());
        CHECK(s.spells_cast_this_turn>=6);CHECK(OpponentHasLost(s));
        // Fifteen life requires all five cantrips plus Bolt. Even Brainstorm
        // must resolve newly drawn copies; the final pending cantrip may legally
        // stay on the stack while a Bolt response ends the game.
        // Instants can remain inside one owned priority DFS; sorceries re-enter
        // the normal main host. Both must search their newly revealed choices.
        CHECK((fresh_entries.size()>=2 || fresh_receipts.size()>=2));
        TurnSolver::SetSearchedPlay(false);
    }
}

TEST_CASE("Cantrips upkeep: lethal instants precede natural and delayed draws in both hosts")
{
    const NoResponsePrune unpruned_host;   // exercises the owned host's response windows
    for (const char* spell : {"Lightning Bolt","Manamorphose"})
    for (bool delayed : {false,true})
    for (bool rollout : {false,true})
    {
        INFO(spell << " delayed=" << delayed << " rollout=" << rollout);
        auto s=CS();s.stack_rules_observable=true;s.phase=Phase::Beginning;s.step=Step::Upkeep;s.players[1].life=2;
        CP(s,"Guttersnipe",1);CP(s,"Mountain",2);CP(s,"Mountain",3);
        s.players[0].hand={CC(spell,10)};
        if(delayed){s.players[0].pending_next_turn_draws=1;}
        CHECK(HasPreDrawLibraryInstant(s));
        UpkeepResponseChooser choose=[&](const GameState&,const std::vector<UpkeepResponseChoice>& menu){
            for(int i=0;i<static_cast<int>(menu.size());++i)
            {if(menu[i].kind==UpkeepResponseChoice::Kind::Spell && menu[i].action.card_name==spell){return i;}}
            return 0;};
        Hook hook(g_play_upkeep_response_chooser,choose);
        TurnSolver::SetSearchedPlay(false);
        if(rollout){TurnSolver::SimulateEndAndStartNextTurnForTest(s);}
        else{AIEngine ai;GameEngine game(ai);MtgTestSeam::GeUpkeepStep(game,s);}
        CHECK(OpponentHasLost(s));CHECK_FALSE(s.player_lost_on_draw);
        if(delayed){CHECK_FALSE(s.stack.empty());}
    }
}

TEST_CASE("Portent: APNAP stack order and extra turn host consume the receipt exactly once")
{
    auto s=CS();s.players[0].pending_next_turn_draws=1;s.players[1].pending_next_turn_draws=1;
    REQUIRE(QueueNextTurnUpkeepDraws(s));REQUIRE(s.stack.size()==2);
    CHECK(s.stack.back().controller_index==1);
    s=CS();s.pending_extra_turns=1;s.players[0].pending_next_turn_draws=1;
    CL(s.players[0].library,{CC("Island",11),CC("Mountain",12),CC("Island",13)});
    CL(s.players[1].library,{CC("Island",21)});s.opponent_library_dealt=true;
    REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(s));
    CHECK(s.players[0].hand.size()==2);CHECK(s.players[0].pending_next_turn_draws==0);
    CHECK(s.players[1].library.size()==1);
}

TEST_CASE("Ring: real shared combat covers normal and double-strike damage shapes")
{
    for(bool twice : {false,true})
    {
        auto s=CS();CP(s,"Guttersnipe",1);auto& p=s.battlefield[0];
        p.ring_bearer=true;p.ring_bearer_controller=0;s.players[0].ring_level=4;
        if(twice){p.card.AddKeyword(Keyword::DoubleStrike);}
        ResolveCombatDamage(s,{0},0,false);
        CHECK(s.players[1].life==(twice ? 10 : 15));
        CHECK(s.player_dealt_damage_this_turn[1]==1);
    }
}

TEST_CASE("Cast damage: animated source classification and LKI do not gain Tamanoa life")
{
    auto s=CS();s.dmg_events_armed=true;CP(s,"Tamanoa",1);CP(s,"Fiery Inscription",2);
    s.battlefield[1].is_animated=true;
    FireOnCastTriggers(s,CD("Opt"),1,nullptr,true);REQUIRE(s.stack.size()==1);
    const auto entry=s.stack.back();s.stack.clear();s.battlefield.pop_back();
    REQUIRE(EffectHandler::Resolve(s,entry,CD("Fiery Inscription")));
    CHECK(s.players[0].life==20);CHECK(s.players[1].life==18);
}

TEST_CASE("Ring priority: Opt creates a fresh legal bearer before the ETB resolves")
{
    const NoResponsePrune unpruned_host;   // exercises the owned host's response windows
    auto s=CS();s.stack_rules_observable=true;CP(s,"Talrand, Sky Summoner",1);
    CP(s,"Island",2);CP(s,"Cascade Bluffs",3);CP(s,"Mountain",4);
    s.players[0].hand={CC("Opt",11)};CL(s.players[0].library,{CC("Island",21),CC("Mountain",22)});
    ResolveC(s,"Fiery Inscription",10);
    REQUIRE(s.stack.size()==1);CHECK(s.stack.back().trigger_kind==StackEntry::TriggerKind::RingTemptation);
    CHECK(static_cast<int>(s.players[0].ring_level)==0);
    const auto original=s;
    AIEngine ai;GameEngine game(ai);UpkeepResponseScript script;
    script.control=UpkeepResponseScript::Control::PaymentOwned;
    auto step=[&](const std::function<bool(const UpkeepResponseChoice&)>& want){
        const auto menu=CollectUpkeepResponses(s,script.control);
        for(const auto& c:menu){CHECK(c.kind!=UpkeepResponseChoice::Kind::Mana);}
        const auto found=std::find_if(menu.begin(),menu.end(),want);REQUIRE(found!=menu.end());
        script.choices.push_back(*found);
        REQUIRE(ApplyUpkeepResponseStep(s,game,*found,true,script.control)!=UpkeepResponseResult::Invalid);
    };
    step([](const auto& c){return c.kind==UpkeepResponseChoice::Kind::Spell&&c.action.card_name=="Opt";});
    while (!s.stack.empty() && s.stack.back().trigger_kind!=StackEntry::TriggerKind::RingTemptation)
    { step([](const auto& c){return c.kind==UpkeepResponseChoice::Kind::Pass||c.kind==UpkeepResponseChoice::Kind::SpellResolve;}); }
    const auto drake=std::find_if(s.battlefield.begin(),s.battlefield.end(),[](const Permanent& p){return p.card.m_name=="Drake Token";});
    REQUIRE(drake!=s.battlefield.end());const int number=drake->card.m_number;
    step([&](const auto& c){return c.kind==UpkeepResponseChoice::Kind::RingResolve&&c.card_number==number;});
    const int index=BattlefieldIndexOfNumber(s,number);REQUIRE(index>=0);CHECK(IsRingBearer(s.battlefield[index]));
    CHECK(static_cast<int>(s.players[0].ring_level)==1);
    step([](const auto& c){return c.kind==UpkeepResponseChoice::Kind::Pass;});
    auto rollout=original;TurnSolver::Plan p;p.main_preparation=std::make_shared<const UpkeepResponseScript>(script);
    REQUIRE(TurnSolver::ApplyMainPreparation(rollout,p,true));
    CHECK(TurnSolver::SimKeyDigestForTest(rollout)==TurnSolver::SimKeyDigestForTest(s));
}

TEST_CASE("Manamorphose: its output cannot pay its own cost and expires at a boundary")
{
    auto s=CS();s.players[0].hand={CC("Manamorphose",11)};
    Action a;a.kind=Action::Kind::CastFromHand;a.card_name="Manamorphose";a.def=&CD("Manamorphose");
    a.hand_index=0;a.cast_card_number=11;a.cost=a.def->card.m_mana_cost;
    AIEngine ai;CHECK_FALSE(ai.CastMainSpell(s,a,true));CHECK(s.floating_mana.Total()==0);
    CHECK(s.players[0].hand.size()==1);CHECK(s.stack.empty());
    s.floating_mana.blue=2;CrossManaBoundary(s,0);CHECK(s.floating_mana.Total()==0);
}

TEST_CASE("Ring priority: Galadriel scry is independently respondable after its source dies")
{
    auto s=CS();s.stack_rules_observable=true;
    CP(s,"Galadriel of Lothlórien",1);CP(s,"Galadriel of Lothlórien",2);
    s.battlefield[1].card.m_supertype_mask &= ~Card::Bit(Supertype::Legendary);
    CL(s.players[0].library,{CC("Opt",11),CC("Lightning Bolt",12),CC("Ponder",13)});
    s.pending_ring_temptations.push_back({0,CC("Fiery Inscription",50),{}});DrainPendingRingTemptations(s);
    const auto menu=CollectUpkeepResponses(s,UpkeepResponseScript::Control::PaymentOwned);
    const auto choice=std::find_if(menu.begin(),menu.end(),[](const auto& c){
        return c.kind==UpkeepResponseChoice::Kind::RingResolve&&c.card_number==2&&c.entry_pin==2;});
    REQUIRE(choice!=menu.end());AIEngine ai;GameEngine game(ai);
    REQUIRE(ApplyUpkeepResponseStep(s,game,*choice,true,UpkeepResponseScript::Control::PaymentOwned)!=UpkeepResponseResult::Invalid);
    CHECK(BattlefieldIndexOfNumber(s,1)==-1);REQUIRE(s.stack.size()==1);
    CHECK(s.stack.back().trigger_kind==StackEntry::TriggerKind::RingScry);CHECK(s.stack.back().source.m_number==1);
    int calls=0;TopChooser top=[&](const GameState&,const std::string&,const std::vector<Card>& cards,LookKind){
        ++calls;CHECK(cards.size()==3);return TopDisposition{{0,1,2},false};};
    {Hook hook(g_play_top_chooser,top);REQUIRE(game.PassUpkeepPriority(s));}
    CHECK(calls==1);CHECK(s.stack.empty());
}

TEST_CASE("Cantrip priority: resolution menus use the current hand and library at full width")
{
    CBArm baseline(false,false); // Explicit full-menu legality arm, independent of the prototype default.
    for (const char* name : {"Opt","Preordain","Ponder","Brainstorm","Sleight of Hand"})
    {
        CAPTURE(name);auto s=CS();s.stack_rules_observable=true;
        s.players[0].hand={CC("Lightning Bolt",10)};
        CL(s.players[0].library,{CC("Island",20),CC("Opt",21),CC("Mountain",22),CC("Ponder",23)});
        StackEntry e;e.source=CC(name,50);e.controller_index=0;e.type=StackEntry::EntryType::Spell;
        s.stack.push_back(e);
        auto width=[&](const GameState& state){const auto menu=CollectUpkeepResponses(state,UpkeepResponseScript::Control::PaymentOwned);
            return std::count_if(menu.begin(),menu.end(),[](const auto& c){return c.kind==UpkeepResponseChoice::Kind::SpellResolve;});};
        const auto& pp=CD(name).params;
        int expected=0;
        if(pp.put_back_from_hand>0)
        {auto hand=s.players[0].hand;for(int i=0;i<pp.draw;++i){hand.push_back(s.players[0].library.RawAt(i));}
         expected=PutBackCandidateCount(s,hand,pp.put_back_from_hand);}
        else if(pp.dig_take>0){expected=LookTakeCandidateCount(s,0,pp);}
        else
        {const int look=pp.cast_scry>0?pp.cast_scry:pp.cast_reorder;
         expected=static_cast<int>(TopDispositionCandidates(s,std::vector<Card>(s.players[0].library.begin(),s.players[0].library.begin()+look),
             pp.cast_scry>0?LookKind::Scry:LookKind::Reorder,-1).size());}
        CHECK(width(s)==expected);CHECK(expected>1);
        // A response has exposed new cards before this lower spell resolves.
        s.players[0].hand.push_back(s.players[0].library.DrawTop());
        const auto menu=CollectUpkeepResponses(s,UpkeepResponseScript::Control::PaymentOwned);
        const auto selected=std::find_if(menu.rbegin(),menu.rend(),[](const auto& c){return c.kind==UpkeepResponseChoice::Kind::SpellResolve;});
        REQUIRE(selected!=menu.rend());auto expected_state=s;expected_state.stack.clear();
        {ScriptedTopChoice top(selected->search_pin);ScriptedReorder order(selected->search_pin);
         ScriptedPutBack put(selected->search_pin);ScriptedLookTake take(selected->search_pin);
         REQUIRE(EffectHandler::Resolve(expected_state,e,CD(name)));}
        AIEngine ai;GameEngine game(ai);
        REQUIRE(ApplyUpkeepResponseStep(s,game,*selected,true,UpkeepResponseScript::Control::PaymentOwned)!=UpkeepResponseResult::Invalid);
        CHECK(TurnSolver::SimKeyDigestForTest(s)==TurnSolver::SimKeyDigestForTest(expected_state));
    }
}

TEST_CASE("Ring loot: each declaration searches every fresh hand card after responses")
{
    auto s=CS();s.stack_rules_observable=true;s.phase=Phase::Combat;s.step=Step::DeclareAttackers;
    CreateToken(s,0,2,2,{"Drake"},"U",{"Flying"});
    const int token_number=s.battlefield[0].card.m_number;
    REQUIRE(CardDatabase::Instance().LookupCached(s.battlefield[0].card)==nullptr);
    s.battlefield[0].entered_this_turn=false;
    s.battlefield[0].ring_bearer=true;s.battlefield[0].ring_bearer_controller=0;s.players[0].ring_level=2;
    s.players[0].hand={CC("Island",11),CC("Lightning Bolt",12)};
    CL(s.players[0].library,{CC("Opt",21),CC("Ponder",22),CC("Mountain",23)});
    AIEngine ai;GameEngine game(ai);
    for(int round=0;round<2;++round)
    {
        s.battlefield[0].tapped=false;
        const auto captured=CaptureDeclaredAttackTriggers(s,0,{0},{{token_number,1}});REQUIRE(captured);
        REQUIRE(OpenDeclaredAttackPriority(s,0,{0},*captured));
        const auto pending=CollectUpkeepResponses(s,UpkeepResponseScript::Control::PaymentOwned);
        REQUIRE(pending.size()==1);CHECK(pending[0].attack_trigger.trigger_kind==StackEntry::TriggerKind::RingAttackLoot);
        REQUIRE(ApplyUpkeepResponseStep(s,game,pending[0],true,UpkeepResponseScript::Control::PaymentOwned)!=UpkeepResponseResult::Invalid);
        const int drawn=s.players[0].library.front().m_number;
        const auto menu=CollectUpkeepResponses(s,UpkeepResponseScript::Control::PaymentOwned);
        CHECK(std::count_if(menu.begin(),menu.end(),[](const auto& c){return c.kind==UpkeepResponseChoice::Kind::RingResolve;})==3);
        const auto pick=std::find_if(menu.begin(),menu.end(),[&](const auto& c){return c.kind==UpkeepResponseChoice::Kind::RingResolve&&c.card_number==drawn;});
        REQUIRE(pick!=menu.end());
        // The captured ability survives loss of its designation, and token names
        // do not require a printed definition to resolve the granted ability.
        s.battlefield[0].ring_bearer=false;
        REQUIRE(ApplyUpkeepResponseStep(s,game,*pick,true,UpkeepResponseScript::Control::PaymentOwned)!=UpkeepResponseResult::Invalid);
        CHECK(s.players[0].hand.size()==2);REQUIRE(!s.players[0].graveyard.empty());
        CHECK(s.players[0].graveyard.back().m_number==drawn);
        CloseDeclaredAttackPriority(s,0);ClearDeclaredAttackMembership(s);
        s.phase=Phase::Combat;s.step=Step::DeclareAttackers;s.battlefield[0].ring_bearer=true;
    }
}

TEST_CASE("Portent priority: the target is announced once before responses")
{
    for(bool dealt : {false,true})
    {
    CAPTURE(dealt);
    auto s=CS();s.stack_rules_observable=true;s.opponent_library_dealt=dealt;CP(s,"Island",1);
    s.players[0].hand={CC("Portent",11)};
    CL(s.players[0].library,{CC("Island",21)});
    if(dealt){CL(s.players[1].library,{CC("Mountain",31),CC("Opt",32)});}
    int calls=0;TargetChooser target=[&](const GameState& now,const CardDefinition&,int,int,int,const std::vector<ChosenTarget>&){
        ++calls;CHECK(now.stack.empty());return std::vector<ChosenTarget>{{0,1,0}};};
    AIEngine ai;Action a;a.kind=Action::Kind::CastFromHand;a.card_name="Portent";a.def=&CD("Portent");
    a.cost=a.def->card.m_mana_cost;a.hand_index=0;
    {Hook hook(g_play_target_chooser,target);REQUIRE(ai.CastMainSpell(s,a,true));
     REQUIRE(s.stack.size()==1);CHECK(s.stack.back().player_target_announced);CHECK(s.stack.back().targets[0].player_index==1);
     GameEngine game(ai);REQUIRE(game.PassUpkeepPriority(s));}
    CHECK(calls==1);CHECK(s.players[0].pending_next_turn_draws==1);
    }
}

TEST_CASE("Ring: opponent receipts use their library, land controller, and deckout flag")
{
    auto s=CS();s.stack_rules_observable=true;s.deck_has_scry_watcher=true;s.opponent_library_dealt=true;
    CP(s,"Galadriel of Lothlórien",1,1);CP(s,"Guttersnipe",2,1);
    CL(s.players[0].library,{CC("Island",11)});
    CL(s.players[1].library,{CC("Opt",21),CC("Ponder",22),CC("Forest",23)});
    ResolveRingTemptation(s,{1,CC("Fiery Inscription",50),InternedName("@R2"),-1});
    CHECK(static_cast<int>(s.players[0].ring_level)==0);CHECK(static_cast<int>(s.players[1].ring_level)==1);
    REQUIRE(s.stack.size()==1);CHECK(s.stack.back().controller_index==1);
    TopChooser reverse=[](const GameState&,const std::string&,const std::vector<Card>&,LookKind){return TopDisposition{{2,1,0},false};};
    AIEngine ai;GameEngine game(ai);{Hook hook(g_play_top_chooser,reverse);REQUIRE(game.PassUpkeepPriority(s));}
    REQUIRE(s.players[0].library.size()==1);CHECK(s.players[0].library[0].m_number==11);
    REQUIRE(s.players[1].library.size()==2);CHECK(s.players[1].library[0].m_number==22);
    const int land=BattlefieldIndexOfNumber(s,23);REQUIRE(land>=0);
    CHECK(s.battlefield[land].controller_index==1);CHECK(s.battlefield[land].tapped);
    s.players[1].library=Library{};ResolveRingAttackLoot(s,1,0);
    CHECK(s.opponent_decked);CHECK_FALSE(s.player_lost_on_draw);
}

TEST_CASE("Ring loot: replacement draws and caps produce the actual legal discard menu")
{
    for(bool capped : {false,true})
    {
        auto s=CS();s.stack_rules_observable=true;
        CL(s.players[0].library,{CC("Opt",21),CC("Ponder",22),CC("Island",23)});
        if(capped)
        {s.deck_has_draw_cap=true;CP(s,"Spirit of the Labyrinth",1);
         s.players[0].cards_drawn_this_turn=1;s.players[0].hand={CC("Mountain",11)};}
        else
        {s.deck_has_empty_hand_draw_replacement=true;CP(s,"Blood Scrivener",1);}
        StackEntry e;e.type=StackEntry::EntryType::Triggered;e.trigger_kind=StackEntry::TriggerKind::RingAttackLoot;
        e.source=CC("Guttersnipe",50);e.controller_index=0;s.stack.push_back(e);
        const auto menu=CollectUpkeepResponses(s,UpkeepResponseScript::Control::PaymentOwned);
        const auto count=std::count_if(menu.begin(),menu.end(),[](const auto& c){return c.kind==UpkeepResponseChoice::Kind::RingResolve;});
        CHECK(count==(capped?1:2));
        CHECK(s.players[0].library.size()==3);CHECK(s.players[0].hand.size()==(capped?1:0));
        const auto pick=std::find_if(menu.begin(),menu.end(),[&](const auto& c){return c.kind==UpkeepResponseChoice::Kind::RingResolve&&c.card_number==(capped?11:22);});
        REQUIRE(pick!=menu.end());AIEngine ai;GameEngine game(ai);
        REQUIRE(ApplyUpkeepResponseStep(s,game,*pick,true,UpkeepResponseScript::Control::PaymentOwned)!=UpkeepResponseResult::Invalid);
        CHECK(s.players[0].hand.size()==(capped?0:1));CHECK(s.players[0].library.size()==(capped?3:1));
        REQUIRE(!s.players[0].graveyard.empty());CHECK(s.players[0].graveyard.back().m_number==(capped?11:22));
    }
}

TEST_CASE("Manamorphose: owned stack preserves the selected remaining bill across responses")
{
    auto s=CS();s.stack_rules_observable=true;CP(s,"Island",1);CP(s,"Mountain",2);
    s.players[0].hand={CC("Manamorphose",11),CC("Lightning Bolt",12),CC("Lightning Bolt",13)};
    CL(s.players[0].library,{CC("Island",21)});
    AIEngine ai;Action a;a.kind=Action::Kind::CastFromHand;a.def=&CD("Manamorphose");
    a.card_name="Manamorphose";a.hand_index=0;a.cast_card_number=11;a.cost=a.def->card.m_mana_cost;
    ManaCost line;AddManaCost(line,a.cost);line.red+=2;
    {LineUnpaidCostScope selected(line);REQUIRE(ai.CastMainSpell(s,a,true));}
    REQUIRE(s.stack.size()==1);REQUIRE(s.stack.back().ritual_line_rest);
    CHECK(s.stack.back().ritual_line_rest->ManaValue()==2);CHECK(s.stack.back().ritual_line_rest->red==2);
    auto alternate=s;alternate.stack.back().ritual_line_rest->red=1;alternate.stack.back().ritual_line_rest->blue=1;
    CHECK(TurnSolver::SimKeyDigestForTest(s)!=TurnSolver::SimKeyDigestForTest(alternate));
    GameEngine game(ai);
    {LineUnpaidCostScope fresh(ManaCost{});REQUIRE(game.PassUpkeepPriority(s));CHECK(g_line_unpaid_cost.ManaValue()==0);}
    CHECK(s.floating_mana.red==2);CHECK(s.floating_mana.blue==0);
    CHECK(s.floating_mana.wild==0);CHECK(s.players[0].hand.size()==3);
    ManaCost both;both.red=2;CHECK(AvailableManaPool(s).CanPay(both));
}

TEST_CASE("Ring combat: the fresh loot hand replans an admitted second-main tail in both hosts")
{
    TurnSolver::ClearPerGameCaches();TurnSolver::SetSearchedPlay(true);
    auto base=CS();base.turn_number=1;base.stack_rules_observable=true;base.uses_second_main=true;base.on_the_play=true;
    base.players[0].hand={CC("Steam Vents",3),CC("Island",2),CC("Sulfur Falls",4),
        CC("Fiery Inscription",10),CC("Fiery Inscription",11),CC("Guttersnipe",1),CC("Lightning Bolt",13)};
    CL(base.players[0].library,{CC("Island",12),CC("Island",15),CC("Island",31),CC("Island",32),
        CC("Island",33),CC("Island",34),CC("Sleight of Hand",21),CC("Lightning Bolt",22),CC("Island",23),CC("Island",24)});
    // Fill the rest of the actual native sixty-card list. The opening seven,
    // natural draws, every payment and both temptations have a legal history.
    std::map<std::string,int> remaining={{"Brainstorm",4},{"Gitaxian Probe",4},{"Portent",2},
        {"Ponder",4},{"Opt",4},{"Manamorphose",4},{"Sleight of Hand",3},{"Preordain",4},
        {"Lightning Bolt",4},{"Fiery Inscription",4},{"Talrand, Sky Summoner",1},{"Guttersnipe",4},
        {"Cascade Bluffs",1},{"Island",9},{"Izzet Boilerworks",2},{"Steam Vents",2},{"Sulfur Falls",4}};
    for(const auto& c:base.players[0].hand){REQUIRE(--remaining[c.m_name.str()]>=0);}
    for(const auto& c:base.players[0].library){REQUIRE(--remaining[c.m_name.str()]>=0);}
    int number=100;
    for(const auto& [name,count]:remaining)
    {for(int i=0;i<count;++i){base.players[0].library.push_back(CC(name.c_str(),number++));}}
    CHECK(base.players[0].hand.size()==7);CHECK(base.players[0].library.size()==53);
    AIEngine setup_ai;GameEngine setup_game(setup_ai);
    auto play_land=[&](int id)
    {
        const auto& hand=base.players[0].hand;
        auto it=std::find_if(hand.begin(),hand.end(),[&](const auto& c){return c.m_number==id;});
        REQUIRE(it!=hand.end());const auto* d=CardDatabase::Instance().LookupCached(*it);
        REQUIRE(d);REQUIRE(d->card.IsLand());
        LandPlayOptions opts;opts.allow_shock_pay=false;
        REQUIRE(PlayLandFromHand(base,static_cast<std::size_t>(it-hand.begin()),*d,opts));
    };
    auto cast_paid=[&](int id)
    {
        const auto& hand=base.players[0].hand;
        auto it=std::find_if(hand.begin(),hand.end(),[&](const auto& c){return c.m_number==id;});
        REQUIRE(it!=hand.end());const auto* d=CardDatabase::Instance().LookupCached(*it);REQUIRE(d);
        Action a;a.kind=Action::Kind::CastFromHand;a.def=d;a.card_name=it->m_name;
        a.hand_index=static_cast<int>(it-hand.begin());a.cast_card_number=id;a.cost=d->card.m_mana_cost;
        CAPTURE(id);CAPTURE(base.turn_number);
        REQUIRE(base.phase==Phase::PreCombatMain);
        REQUIRE(LineBillPayableFor(base,EffectiveSpellCost(*d,base),d->card.IsCreature()));
        REQUIRE(setup_ai.CastMainSpell(base,a,true));
        for(int receipt=0;!base.stack.empty() && receipt<12;++receipt)
        {
            const auto menu=CollectUpkeepResponses(base,UpkeepResponseScript::Control::Explicit);
            auto pick=std::find_if(menu.begin(),menu.end(),[](const auto& c)
            {return c.kind==UpkeepResponseChoice::Kind::RingResolve;});
            if(pick==menu.end())
            {pick=std::find_if(menu.begin(),menu.end(),[](const auto& c){return c.kind==UpkeepResponseChoice::Kind::Pass;});}
            REQUIRE(pick!=menu.end());
            REQUIRE(ApplyUpkeepResponseStep(base,setup_game,*pick,true,UpkeepResponseScript::Control::Explicit)
                !=UpkeepResponseResult::Invalid);
        }
        REQUIRE(base.stack.empty());CHECK_FALSE(OpponentHasLost(base));CHECK_FALSE(SelfHasLostUnderModel(base));
    };
    auto next_turn=[&](int turn)
    {
        // Earlier attacks are deliberately declined; this helper crosses the
        // real end/untap/upkeep/draw boundary without inventing untapped mana.
        REQUIRE(setup_game.AdvanceToFirstMainForTest(base));CHECK(base.turn_number==turn);
        CHECK(base.players[0].lands_played_this_turn==0);
    };
    play_land(3);next_turn(2);play_land(2);next_turn(3);play_land(4);
    cast_paid(10);CHECK(static_cast<int>(base.players[0].ring_level)==1);
    CHECK(std::count_if(base.battlefield.begin(),base.battlefield.end(),[](const auto& p)
    {return p.card.IsLand() && p.tapped;})==3);
    next_turn(4);cast_paid(13);CHECK(base.players[1].life==15);
    next_turn(5);cast_paid(1);CHECK(BattlefieldIndexOfNumber(base,1)>=0);
    next_turn(6);cast_paid(11);CHECK(static_cast<int>(base.players[0].ring_level)==2);
    next_turn(7);play_land(34);
    const int bearer=BattlefieldIndexOfNumber(base,1);REQUIRE(bearer>=0);
    CHECK(IsRingBearer(base.battlefield[bearer]));CHECK(base.players[0].life==20);
    CHECK(base.players[1].life==15);CHECK(base.players[0].lands_played_this_turn==1);
    CHECK(std::count_if(base.battlefield.begin(),base.battlefield.end(),[](const auto& p)
    {return p.card.IsLand() && !p.tapped;})==4);
    CHECK(base.spells_cast_this_turn==0);
    REQUIRE(!base.players[0].library.empty());CHECK(base.players[0].library[0].m_number==21);
    TurnSolver::AttachPostCombatTail(base,TurnSolver::Plan{});
    auto native=base,rollout=base;
    AIEngine ai(MulliganProfile::DefaultProfile(),1,0);ai.SetMaxTurns(base.turn_number);ai.SetSearchPostCombat(true);
    GameEngine game(ai);
    MtgTestSeam::GeCombatPhase(game,native);
    native.phase=Phase::PostCombatMain;native.step=Step::MainPhase;
    for(int pass=0;pass<4 && !OpponentHasLost(native);++pass)
    {if(!ai.TakeTurn(native,false,[&](GameState& g){MtgTestSeam::GeResolveStack(game,g);})) {break;}}
    {
        greedywindow::Frame window(1);
        TurnSolver::MainContinuationScope context(base.turn_number,true,nullptr);
        RolloutSimulateCombat(rollout);
    }
    CHECK(OpponentHasLost(native));CHECK(OpponentHasLost(rollout));
    CHECK(native.players[1].life==rollout.players[1].life);
    CHECK(native.spells_cast_this_turn==2);CHECK(rollout.spells_cast_this_turn==2);
    CHECK_FALSE(native.m2_tail);CHECK_FALSE(rollout.m2_tail);
    TurnSolver::SetSearchedPlay(false);
}

TEST_CASE("Cantrips upkeep: inactive non-owned libraries do not admit a new numeric response menu")
{
    for(const char* spell : {"Opt","Lightning Bolt"})
    {
        auto s=CS();s.phase=Phase::Beginning;s.step=Step::Upkeep;CP(s,"Island",1);
        s.players[0].hand={CC(spell,11)};
        CHECK_FALSE(s.HasOwnedStackRules());CHECK_FALSE(HasPreDrawLibraryInstant(s));
        CHECK_FALSE(HasTriadPriorityWindow(s));
    }
}

TEST_CASE("Cantrips upkeep: actual searched ownership resolves lethal before drawing in both hosts")
{
    const NoResponsePrune unpruned_host;   // exercises the owned host's response windows
    for(const char* spell : {"Opt","Lightning Bolt","Manamorphose"})
    for(bool delayed : {false,true})
    for(bool native_trial : {false,true})
    for(bool payoff : {true,false})
    {
        if(!payoff && std::string(spell)!="Lightning Bolt"){continue;}
        CAPTURE(spell);CAPTURE(delayed);CAPTURE(native_trial);CAPTURE(payoff);
        auto s=CS();s.stack_rules_observable=true;s.phase=Phase::Beginning;s.step=Step::Upkeep;
        s.players[1].life=payoff?2:3;if(payoff){CP(s,"Guttersnipe",1);}CP(s,"Mountain",2);CP(s,"Mountain",3);CP(s,"Island",4);
        s.players[0].hand={CC(spell,11)};
        if(delayed){s.players[0].pending_next_turn_draws=1;}
        auto forecast=s;if(delayed){REQUIRE(QueueNextTurnUpkeepDraws(forecast));}
        const auto menu=CollectUpkeepResponses(forecast,UpkeepResponseScript::Control::PaymentOwned);
        for(const auto& choice:menu){CHECK(choice.kind!=UpkeepResponseChoice::Kind::Mana);}
        TurnSolver::SetSearchedPlay(true);
        const auto selected=TurnSolver::ChooseRealUpkeepResponses(forecast,1,s.turn_number,nullptr,false);
        REQUIRE(selected);REQUIRE(!selected->choices.empty());
        for(const auto& choice:selected->choices){CHECK(choice.kind!=UpkeepResponseChoice::Kind::Mana);}
        auto rollout=forecast;AIEngine replay_ai;GameEngine replay(replay_ai);
        REQUIRE(ApplyUpkeepResponsePrefix(rollout,replay,*selected)==UpkeepResponseResult::Complete);
        AIEngine ai(MulliganProfile::DefaultProfile(),1,0);ai.SetMaxTurns(s.turn_number);GameEngine game(ai);
        if(native_trial){MtgTestSeam::GeUpkeepStepInTrial(game,ai,s);}
        else{MtgTestSeam::GeUpkeepStep(game,s);}
        CHECK(OpponentHasLost(s));CHECK(OpponentHasLost(rollout));
        CHECK_FALSE(s.player_lost_on_draw);CHECK_FALSE(rollout.player_lost_on_draw);
        CHECK(s.players[1].life==rollout.players[1].life);
        TurnSolver::SetSearchedPlay(false);
    }
}

TEST_CASE("Ring loot: unpinned depth-zero resolution follows provider rank with a full human menu")
{
    struct Ranked : CantripsProvider
    {
        std::vector<int> CleanupDiscardCandidates(const GameState&,const std::vector<std::string>*) const override
        { return {1,2,0}; }
    } provider;
    for(int mode : {0,1,2,3})
    {
        auto s=CS();s.m_provider=&provider;
        auto staged=CC("Manamorphose",12);staged.m_is_staged=true;
        s.players[0].hand={CC("Opt",11),staged};CL(s.players[0].library,{CC("Island",13)});
        StackEntry entry;entry.type=StackEntry::EntryType::Triggered;entry.source=CC("Guttersnipe",1);
        entry.controller_index=0;entry.trigger_kind=StackEntry::TriggerKind::RingAttackLoot;
        if(mode==1){s.scripted_discard_choice=0;}
        if(mode==2){s.scripted_discard_choice=0;entry.tutor_target="13";}
        s.stack.push_back(entry);
        const bool worst=heurarm::Flag(heurarm::NONCLEANUP_SHED_WORST,EnvOn("MTG_NONCLEANUP_SHED_WORST"));
        DiscardChooser choose=[&](const GameState&,int,const std::vector<int>& legal,int hint){
            CHECK(legal==std::vector<int>{0,2});CHECK(hint==(worst?0:2));return 0;};
        AIEngine ai(MulliganProfile::DefaultProfile(),0,0);GameEngine game(ai);
        if(mode==3){Hook hook(g_play_discard_chooser,choose);MtgTestSeam::GeResolveStack(game,s);}
        else{MtgTestSeam::GeResolveStack(game,s);}
        REQUIRE(s.players[0].graveyard.size()==1);
        CHECK(s.players[0].graveyard.front().m_number==((mode==1||mode==3||(mode==0&&worst))?11:13));
        CHECK(s.players[0].hand.size()==2);
    }
}

TEST_CASE("Opt capability: standalone stamped deck owns searched pre-draw scry with Generic provider")
{
    static const GenericProvider provider;
    auto base=CS();base.m_provider=&provider;base.phase=Phase::Beginning;base.step=Step::Upkeep;
    Decklist deck;deck.mainboard={CC("Opt",11),CC("Island",1)};
    GoldFishRunner::StampDeckTraits(base,deck);
    REQUIRE(base.HasOwnedStackRules());CHECK_FALSE(base.triad_rules_observable);
    base.players[1].life=6;CP(base,"Island",1);CP(base,"Mountain",2);CP(base,"Mountain",3);
    base.players[0].hand={CC("Opt",11)};
    CL(base.players[0].library,{CC("Island",21),CC("Lightning Bolt",22),CC("Lightning Bolt",23),CC("Island",24)});
    REQUIRE(HasPreDrawLibraryInstant(base));REQUIRE(HasTriadPriorityWindow(base));
    const auto menu=CollectUpkeepResponses(base,UpkeepResponseScript::Control::PaymentOwned);
    REQUIRE(std::any_of(menu.begin(),menu.end(),[](const auto& c){
        return c.kind==UpkeepResponseChoice::Kind::Spell&&c.action.card_name=="Opt";}));
    for(const auto& choice:menu){CHECK(choice.kind!=UpkeepResponseChoice::Kind::Mana);}
    TurnSolver::SetSearchedPlay(true);
    const auto script=TurnSolver::ChooseRealUpkeepResponses(base,1,base.turn_number,nullptr,false);
    REQUIRE(script);REQUIRE(!script->choices.empty());
    for(const auto& choice:script->choices){CHECK(choice.kind!=UpkeepResponseChoice::Kind::Mana);}
    auto rollout=base;AIEngine replay_ai;GameEngine replay(replay_ai);
    REQUIRE(ApplyUpkeepResponsePrefix(rollout,replay,*script)==UpkeepResponseResult::Complete);
    REQUIRE(rollout.players[0].library.size()==3);CHECK(rollout.players[0].library[2].m_number==21);
    const int upkeep_life=rollout.players[1].life;
    MtgTestSeam::GeDrawStep(replay,rollout);MtgTestSeam::GeMainPhase(replay,rollout,true);
    CHECK(OpponentHasLost(rollout));
    for(bool trial : {false,true})
    {
        auto native=base;AIEngine ai(MulliganProfile::DefaultProfile(),1,0);ai.SetMaxTurns(base.turn_number);
        GameEngine game(ai);
        if(trial){MtgTestSeam::GeUpkeepStepInTrial(game,ai,native);}
        else{MtgTestSeam::GeUpkeepStep(game,native);}
        CHECK_FALSE(native.player_lost_on_draw);CHECK(native.players[1].life==upkeep_life);
        REQUIRE(native.players[0].library.size()==3);CHECK(native.players[0].library[2].m_number==21);
        MtgTestSeam::GeDrawStep(game,native);MtgTestSeam::GeMainPhase(game,native,true);
        CHECK(OpponentHasLost(native));CHECK(native.players[1].life==rollout.players[1].life);
    }
    TurnSolver::SetSearchedPlay(false);
}

namespace
{
// Frozen pre-refactor implementation: an independent oracle for payload order, menu indices and labels.
std::vector<TopOption> LegacyTopOptions(LookKind kind, const std::vector<Card>& looked)
{
    const int m = static_cast<int>(looked.size());
    std::vector<TopOption> opts;
    auto name = [&](int i) { return looked[i].m_name.str(); };
    const char* away = (kind == LookKind::Surveil) ? "graveyard"
                     : (kind == LookKind::Scry)     ? "bottom"
                     : (kind == LookKind::ExileThenReorder) ? "exile" : "below";
    if (kind == LookKind::BottomPick)
    {
        for (int i = 0; i < m; ++i)
        {
            TopOption o; o.disp.top_order = {i};
            o.label = "Put next on bottom: " + name(i);
            opts.push_back(std::move(o));
        }
        return opts;
    }
    if (kind == LookKind::Reorder || kind == LookKind::ReorderNoShuffle)
    {
        std::vector<int> perm(m);
        for (int i = 0; i < m; ++i) { perm[i] = i; }
        do {
            TopOption o; o.disp.top_order = perm;
            std::string lbl = "Top: ";
            for (int i = 0; i < m; ++i) { lbl += (i ? ", " : ""); lbl += name(perm[i]); }
            o.label = lbl;
            opts.push_back(std::move(o));
        } while (std::next_permutation(perm.begin(), perm.end()));
        // "You may shuffle" exists only for the Ponder family; Mirri's Guile cannot shuffle.
        if (kind == LookKind::Reorder)
        {
            TopOption sh; sh.disp.shuffle = true; sh.label = "Shuffle them away";
            opts.push_back(std::move(sh));
        }
        return opts;
    }
    // Scry / Surveil / ExileThenReorder (Dimir Machinations): ordered subsets kept on top, the rest away --
    // sum_k C(m,k) k! of them (16 for three cards).
    for (int mask = 0; mask < (1 << m); ++mask)
    {
        std::vector<int> sub;
        for (int i = 0; i < m; ++i) { if (mask & (1 << i)) { sub.push_back(i); } }
        std::sort(sub.begin(), sub.end());
        do {
            TopOption o; o.disp.top_order = sub;
            std::string lbl;
            if (sub.empty()) { lbl = std::string("All to ") + away; }
            else
            {
                lbl = "Top: ";
                for (size_t i = 0; i < sub.size(); ++i) { lbl += (i ? ", " : ""); lbl += name(sub[i]); }
                if (static_cast<int>(sub.size()) < m) { lbl += std::string("  (rest to ") + away + ")"; }
            }
            o.label = lbl;
            opts.push_back(std::move(o));
        } while (std::next_permutation(sub.begin(), sub.end()));
    }
    return opts;
}

void CheckDispositionMenus(LookKind kind, const std::vector<Card>& looked)
{
    const auto legacy = LegacyTopOptions(kind, looked);
    const auto ui = EnumerateTopDispositions(kind, looked);
    std::vector<TopDisposition> search;
    ForEachTopDisposition(kind, static_cast<int>(looked.size()),
        [&](const TopDisposition& d) { search.push_back(d); });
    REQUIRE(search.size() == legacy.size());
    REQUIRE(ui.size() == legacy.size());
    for (std::size_t i = 0; i < legacy.size(); ++i)
    {
        CAPTURE(i);
        CHECK(search[i].top_order == legacy[i].disp.top_order);
        CHECK(search[i].shuffle == legacy[i].disp.shuffle);
        CHECK(ui[i].disp.top_order == legacy[i].disp.top_order);
        CHECK(ui[i].disp.shuffle == legacy[i].disp.shuffle);
        CHECK(ui[i].label == legacy[i].label);
    }
}
}

TEST_CASE("Top dispositions: label-free search and UI preserve every legacy payload, index and label")
{
    for (const LookKind kind : {LookKind::Scry, LookKind::Reorder, LookKind::Surveil,
             LookKind::ReorderNoShuffle, LookKind::ExileThenReorder, LookKind::BottomPick})
    {
        CAPTURE(static_cast<int>(kind));
        for (int count = 0; count <= 6; ++count)
        {
            CAPTURE(count);
            for (const bool repeated : {false, true})
            {
                CAPTURE(repeated);
                std::vector<Card> looked;
                for (int i = 0; i < count; ++i)
                {
                    Card card;
                    card.m_name = repeated ? "Repeated card, with a long name" : "Card " + std::to_string(i);
                    card.RehashName(); card.m_number = i + 1;
                    looked.push_back(card);
                }
                CheckDispositionMenus(kind, looked);
            }
        }
    }
    // Kaboom's BottomPick can expose the whole remaining library, rather than only a small scry look.
    std::vector<Card> library(60);
    for (int i = 0; i < 60; ++i)
    { library[i].m_name = "Library card " + std::to_string(i); library[i].RehashName(); }
    CheckDispositionMenus(LookKind::BottomPick, library);
}

namespace
{
// Freeze the consuming filter loop too: changing a loop to a callback must retain nested-loop continues.
std::vector<TopDisposition> LegacyTopDispositionCandidates(const GameState& state,
                                                            const std::vector<Card>& looked,
                                                            LookKind kind, int keep_decision)
{
    std::vector<TopDisposition> out;
    // THE SCORED ORDER (see ScoredReorderCandidates): the same set, provider-sorted.
    if (kind == LookKind::Reorder && ScoredReorderCandidates(state, looked, keep_decision, out)) { return out; }
    out.push_back(HeuristicTopDisposition(state, looked, kind, keep_decision));
    // COPY, not a reference: the loop below push_backs into `out`, which reallocates and would
    // leave a reference to out.front() dangling -- and the dedup then compares against freed
    // memory. When the stale read happens to differ, the `continue` misfires and the heuristic
    // candidate is emitted a SECOND time, so the search explores a candidate list it should not
    // have (a silent, allocator-dependent change to the plan set, not just a cosmetic one).
    // Caught by ASAN 2026-08-25 (heap-use-after-free, READ of size 1 = h.shuffle). A TopDisposition
    // is a bool + a small vector<int>; copying it once per call is negligible next to the
    // permutation enumeration it guards.
    const TopDisposition h = out.front();
    // FIRM provider verdicts prune the alternatives (DecisionProvider::ScryVerdict): an alternative
    // that keeps a card the provider always sends away, or sends away one it always keeps, is not
    // offered. Scry / surveil only. Every provider without verdicts returns -1 -> nothing pruned.
    std::vector<int> verdict;
    if (kind == LookKind::Scry || kind == LookKind::Surveil)
    {
        const DecisionProvider& prov = ResolveProvider(state);
        bool any = false;
        for (const Card& c : looked) { verdict.push_back(prov.ScryVerdict(state, c)); any |= verdict.back() >= 0; }
        if (!any) { verdict.clear(); }
    }
    // THE IDENTITY FOLD (sound; every provider; scry / surveil only). Two dispositions that put the same NAMES on top
    // in the same order and send the same names away in the same order leave an identical library and graveyard -- two
    // Mountains in a scry 2 make "keep the first, bottom the second" and "keep the second, bottom the first" one line,
    // and "both on top" in either order one more. EnumerateTopDispositions works on look INDICES, so those duplicates
    // were separate candidates; with the fan open (no width cap, USER 2026-11-22) each would be its own searched twin.
    // Only the alternatives fold (candidate 0 is untouched; the first index-order representative of a name pattern
    // stays). Not for a reorder (the Ponder axes index that list; it is out of this change's scope).
    const bool fold_names = (kind == LookKind::Scry || kind == LookKind::Surveil);
    std::vector<std::vector<const void*>> seen_names;
    auto name_key = [&](const TopDisposition& d) -> std::vector<const void*>
    {
        const int m = static_cast<int>(looked.size());
        std::vector<const void*> key;
        std::vector<char> top(static_cast<std::size_t>(m), 0);
        for (int idx : d.top_order)
        {
            if (idx < 0 || idx >= m || top[static_cast<std::size_t>(idx)]) { continue; }
            top[static_cast<std::size_t>(idx)] = 1;
            key.push_back(&looked[static_cast<std::size_t>(idx)].m_name.str());
        }
        key.push_back(nullptr);   // separator: top sequence | away sequence (look order, as ApplyTopDisposition places it)
        for (int i = 0; i < m; ++i)
        { if (!top[static_cast<std::size_t>(i)]) { key.push_back(&looked[static_cast<std::size_t>(i)].m_name.str()); } }
        return key;
    };
    if (fold_names) { seen_names.push_back(name_key(h)); }
    // THE ORDER PRUNE (DecisionProvider::ScryKeptOrder; scry / surveil only): of the alternatives keeping one SET of
    // two or more cards, only the provider's order of that set is offered. Default: no order is firm.
    const DecisionProvider* order_prov = fold_names ? &ResolveProvider(state) : nullptr;
    for (const TopOption& o : LegacyTopOptions(kind, looked))
    {
        if (o.disp.shuffle == h.shuffle && o.disp.top_order == h.top_order) { continue; }
        if (order_prov != nullptr && o.disp.top_order.size() >= 2)
        {
            std::vector<int> set = o.disp.top_order;
            std::sort(set.begin(), set.end());
            if (order_prov->ScryKeptOrder(state, looked, set) && set != o.disp.top_order) { continue; }
        }
        if (!verdict.empty())
        {
            bool violates = false;
            for (std::size_t i = 0; i < verdict.size() && !violates; ++i)
            {
                if (verdict[i] < 0) { continue; }
                const bool kept = std::find(o.disp.top_order.begin(), o.disp.top_order.end(),
                                            static_cast<int>(i)) != o.disp.top_order.end();
                violates = (verdict[i] == 1) != kept;
            }
            if (violates) { continue; }
        }
        if (fold_names)
        {
            std::vector<const void*> key = name_key(o.disp);
            if (std::find(seen_names.begin(), seen_names.end(), key) != seen_names.end()) { continue; }
            seen_names.push_back(std::move(key));
        }
        out.push_back(o.disp);
    }
    // FOLD M1 (Dimir Machinations, design §9.2), SOUND: copies are interchangeable, so two dispositions that put
    // the same NAME sequence on top (and so exile the same multiset of names) are one outcome -- the
    // real-information identity of same-name copies. The first (the heuristic's, at index 0) is kept.
    if (kind == LookKind::ExileThenReorder && out.size() > 1)
    {
        std::vector<std::string> seen;
        std::vector<TopDisposition> folded;
        folded.reserve(out.size());
        for (TopDisposition& d : out)
        {
            std::string key;
            for (int idx : d.top_order)
            {
                if (idx >= 0 && idx < static_cast<int>(looked.size()))
                { key += looked[static_cast<std::size_t>(idx)].m_name.str(); key += '\x1f'; }
            }
            if (std::find(seen.begin(), seen.end(), key) != seen.end()) { continue; }
            seen.push_back(std::move(key));
            folded.push_back(std::move(d));
        }
        out.swap(folded);
    }
    return out;
}

struct PartialScryVerdictProvider : GenericProvider
{
    int ScryVerdict(const GameState&, const Card& card) const override
    { return card.m_number == 2 ? 1 : -1; }
    TopDisposition TopDispositionPick(const GameState&, const std::vector<Card>& looked,
                                      LookKind, int) const override
    { return looked.size() > 1 ? TopDisposition{{1},false} : TopDisposition{}; }
    bool ScryKeptOrder(const GameState&, const std::vector<Card>&, std::vector<int>& kept) const override
    { std::reverse(kept.begin(),kept.end()); return true; }
};
}

TEST_CASE("Top dispositions: callback preserves provider verdicts, ranking and identity folds")
{
    // This case verifies the complete baseline menu; prune-specific cases opt in separately.
    CBArm baseline(false,false,false,false);
    static const GenericProvider generic;
    static const CantripsProvider cantrips;
    static const PartialScryVerdictProvider partial;
    for (const DecisionProvider* provider : std::vector<const DecisionProvider*>{&generic,&cantrips,&partial})
    {
        auto s=CS(); s.m_provider=provider;
        CAPTURE(provider->Name());
        for (const LookKind kind : {LookKind::Scry,LookKind::Surveil,LookKind::Reorder,
                 LookKind::ReorderNoShuffle,LookKind::ExileThenReorder,LookKind::BottomPick})
        {
            CAPTURE(static_cast<int>(kind));
            for (int count=0;count<=3;++count)
            {
                CAPTURE(count);
                for (const bool repeated : {false,true})
                {
                    CAPTURE(repeated);
                    std::vector<Card> looked;
                    const char* names[]={"Island","Lightning Bolt","Opt"};
                    for(int i=0;i<count;++i){looked.push_back(CC(names[repeated?0:i],i+1));}
                    for(const int keep : {-1,0,1})
                    {
                        CAPTURE(keep);
                        const auto reference=LegacyTopDispositionCandidates(s,looked,kind,keep);
                        const auto actual=TopDispositionCandidates(s,looked,kind,keep);
                        REQUIRE(actual.size()==reference.size());
                        for(std::size_t i=0;i<actual.size();++i)
                        {CAPTURE(i);CHECK(actual[i].top_order==reference[i].top_order);
                         CHECK(actual[i].shuffle==reference[i].shuffle);}
                    }
                }
            }
        }
    }
}

TEST_CASE("Preparation census: every owned response kind has isolated counters and its exact name")
{
    std::vector<std::string> names;
    CHECK(TurnSolver::MainPreparationCensusKindsForTest(names));
    CHECK(names.size() == static_cast<std::size_t>(UpkeepResponseChoice::Kind::Count));
    CHECK(names == std::vector<std::string>{"Pass","Spell","Activation","Mana","MiracleAccept",
        "MiracleDecline","LandSearch","TutorResolve","AttackTrigger","Firebreath","RingResolve","SpellResolve"});
}

// Constructed refinement input, NOT a demonstrated default-payer game regression.
TEST_CASE("Cantrips: constructed life-only refinement preserves a lethal Probe after Wall draws it")
{
    struct RestoreArm
    {
        heurarm::Arm saved = heurarm::t_arm;
        ~RestoreArm() { heurarm::t_arm = saved; manaoracle::ClearRefineMemoPerGame(); }
    } restore;
    heurarm::t_arm[heurarm::PAY_REFINE_MEMO] = 1;
    auto pre = CS();
    pre.phase = Phase::PostCombatMain;
    pre.stack_rules_observable = true;
    pre.deck_has_mana_untapper = true;
    pre.deck_has_land_aura = true;
    pre.players[0].life = 3;
    pre.players[1].life = 2;
    pre.players[0].lands_played_this_turn = 1;
    CP(pre, "Brushland", 1);
    CP(pre, "Wild Growth", 2);
    CP(pre, "Guttersnipe", 3);
    pre.battlefield[1].aura_attached_to = 1;
    pre.battlefield[2].tapped = true; // Combat is over; no remaining attack hides the consequence.
    pre.players[0].hand = {CC("Wall of Blossoms", 20)};
    CL(pre.players[0].library, {CC("Gitaxian Probe",21),CC("Island",22),CC("Voyaging Satyr",23)});
    const ManaCost bill = CD("Wall of Blossoms").card.m_mana_cost;
    TurnSolver::PreTap painful;
    painful.name = "Brushland"; painful.num = 1; painful.color = static_cast<int>(Color::Green);
    GameState post = pre;
    REQUIRE(ApplyEnginePreTap(post, painful).empty());
    REQUIRE(PayCostFromFloat(post, bill));
    REQUIRE(post.players[0].life == 2);
    REQUIRE(post.floating_mana.Total() == 0);
    REQUIRE(post.battlefield[0].tapped);
    REQUIRE(pre.players[0].hand.size() == 1);
    REQUIRE(pre.players[0].hand[0].m_name == "Wall of Blossoms");
    // This is a legal paid board in PayRefineAfter's life-spent calling domain.
    // Default PAINLESS_AURA_PIP already avoids the exact painful allocator choice.
    // Do not claim this fixture proves a current normal-payer slower game.
    struct Mode { int bound, guard, diagnostic; bool refines; };
    const std::array<Mode,7> modes{{{0,0,0,true},{1,0,0,false},{1,1,0,true},
        {0,0,1,true},{1,0,1,true},{0,1,1,true},{1,1,0,true}}};
    manaoracle::ClearRefineMemoPerGame();
    for (const Mode& mode : modes)
    {
        CAPTURE(mode.bound); CAPTURE(mode.guard); CAPTURE(mode.diagnostic);
        heurarm::t_arm[heurarm::PAY_REFINE_NOTRADE_BOUND] = static_cast<std::int8_t>(mode.bound);
        heurarm::t_arm[heurarm::PAY_REFINE_NOTRADE_LIFE_GUARD] = static_cast<std::int8_t>(mode.guard);
        heurarm::t_arm[heurarm::PAY_REFINE_NOTRADE_BOUND_DIAG] = static_cast<std::int8_t>(mode.diagnostic);
        manaoracle::PayOption option;
        const bool refined = manaoracle::RefinePayment(pre, post, bill, true, false, option);
        REQUIRE(refined == mode.refines); // Deliberately no memo clear between policy changes.
        GameState played = pre;
        if (refined)
        {
            REQUIRE(option.taps.size() == 1);
            CHECK(option.taps[0].num == 1);
            CHECK(option.taps[0].color == static_cast<int>(Color::Colorless));
            REQUIRE(manaoracle::PerformPayTaps(played, option));
        }
        else { REQUIRE(ApplyEnginePreTap(played, painful).empty()); }
        // Leave the replayed bill floating: cast the REAL Wall and pay its REAL cost once.
        Action wall; wall.kind = Action::Kind::CastFromHand; wall.card_name = "Wall of Blossoms";
        wall.def = &CD("Wall of Blossoms"); wall.hand_index = 0; wall.cast_card_number = 20;
        wall.cost = bill;
        AIEngine ai;
        GameEngine game(ai);
        REQUIRE(ai.CastMainSpell(played, wall, false));
        REQUIRE(played.stack.size() == 1);
        CHECK(played.players[1].life == 2); // Creature cast never fires Guttersnipe.
        MtgTestSeam::GeResolveStack(game, played);
        CHECK(played.stack.empty());
        CHECK(played.floating_mana.Total() == 0);
        CHECK(played.battlefield[0].tapped);
        CHECK(played.battlefield[2].tapped);
        REQUIRE(BattlefieldIndexOfNumber(played,20) >= 0);
        REQUIRE(played.players[0].hand.size() == 1);
        REQUIRE(played.players[0].hand[0].m_name == "Gitaxian Probe");
        CHECK(played.players[0].life == (refined ? 3 : 2));
        Action probe; probe.kind = Action::Kind::CastFromHand; probe.card_name = "Gitaxian Probe";
        probe.def = &CD("Gitaxian Probe"); probe.hand_index = 0; probe.cast_card_number = 21;
        probe.cost = probe.def->card.m_mana_cost; probe.phyrexian_life = 2;
        const bool cast = ai.CastMainSpell(played, probe, false);
        REQUIRE(cast == refined);
        if (cast)
        {
            CHECK(played.players[0].life == 1);
            CHECK(played.players[0].hand.empty());
            REQUIRE(played.stack.size() == 2);
            CHECK(played.stack.front().type == StackEntry::EntryType::Spell);
            CHECK(played.stack.front().source.m_name == "Gitaxian Probe");
            CHECK(played.stack.back().trigger_kind == StackEntry::TriggerKind::InstantSorceryDamageEachOpponent);
            const auto remaining = played.players[0].library.size();
            MtgTestSeam::GeResolveStack(game, played);
            CHECK(OpponentHasLost(played));
            CHECK(played.players[1].life == 0);
            CHECK_FALSE(SelfHasLostUnderModel(played));
            CHECK(played.players[0].library.size() == remaining);
            REQUIRE(played.stack.size() == 1); // Lethal trigger stops before Probe's draw.
            CHECK(played.stack.front().source.m_name == "Gitaxian Probe");
        }
        else
        {
            // Engine survivable-action admission; paying exactly2 is legal MTG but loses at SBA.
            CHECK(played.players[0].life == 2);
            CHECK(played.players[0].hand.size() == 1);
            CHECK(played.stack.empty());
            CHECK(played.players[1].life == 2);
            CHECK_FALSE(OpponentHasLost(played));
        }
    }
}

namespace {
void CBHand(GameState& s, std::initializer_list<const char*> names)
{
    int id = 500;
    for (const char* name : names) { s.players[0].hand.push_back(CC(name,id++)); }
}
int CBCount(const GameState& s, const char* name)
{
    return static_cast<int>(std::count_if(s.players[0].hand.begin(),s.players[0].hand.end(),
        [&](const Card& c) { return c.m_name == name; }));
}
int CBLands(const GameState& s)
{
    return static_cast<int>(std::count_if(s.players[0].hand.begin(),s.players[0].hand.end(),
        [](const Card& c) { return c.IsLand(); }));
}
void CBPut(GameState& s)
{ ScriptedPutBack pin(0); ResolvePutBackFromHand(s,0,2,"Brainstorm"); }
GameState CBOnline(bool drop_spent = true)
{
    auto s = CS(); CP(s,"Guttersnipe",1);
    CP(s,"Island",2); CP(s,"Island",3); CP(s,"Mountain",4);
    s.players[0].lands_played_this_turn = drop_spent;
    return s;
}
std::vector<UpkeepResponseChoice> CBResolutions(const GameState& s)
{
    std::vector<UpkeepResponseChoice> out;
    for (const auto& c : CollectUpkeepResponses(s,UpkeepResponseScript::Control::PaymentOwned))
    { if (c.kind == UpkeepResponseChoice::Kind::SpellResolve) { out.push_back(c); } }
    return out;
}
// Copy only real executor-generated passive spawns into a constructed resource
// checkpoint. This is not an opening-hand or native-land-play history fixture.
void CBGeneratedPassiveSpawns(GameState& checkpoint, int pattern)
{
    auto generated=CS(); generated.active_player_index=checkpoint.active_player_index;
    GoldFishRunner::PopulateOpponentSpawns(generated,pattern);
    AIEngine ai; GameEngine game(ai);
    for (int round=1;round<=checkpoint.RawRound();++round)
    {
        generated.turn_number=round;
        MtgTestSeam::GeUntapStep(game,generated);
    }
    checkpoint.opponent_spawns=generated.opponent_spawns;
    checkpoint.next_opp_spawn_number=generated.next_opp_spawn_number;
    checkpoint.battlefield.insert(checkpoint.battlefield.end(),generated.battlefield.begin(),generated.battlefield.end());
}
void CBStack(GameState& s, const char* name, int target = 0)
{
    s.stack_rules_observable = true;
    StackEntry e; e.type = StackEntry::EntryType::Spell;
    e.source = CC(name,900); e.controller_index = 0; e.player_target = target;
    s.stack.push_back(e);
}
}

TEST_CASE("Cantrips buckets: Brainstorm allocates the three-mana floor once at every board/drop state")
{
    CBArm arm;
    for (int board = 0; board <= 4; ++board)
    for (bool spent : {false,true})
    for (bool threat_out : {false,true})
    {
        CAPTURE(board); CAPTURE(spent); CAPTURE(threat_out);
        auto s = CS(); s.players[0].lands_played_this_turn = spent;
        for (int i = 0; i < board; ++i) { CP(s,"Island",100+i); }
        if (threat_out) { CP(s,"Guttersnipe",200); }
        CBHand(s,{"Island","Island","Island","Island","Guttersnipe","Ponder","Preordain"});
        CBPut(s); // actual seven-card post-draw pool -> five retained cards
        CHECK(s.players[0].hand.size() == 5);
        // MTG_CANTRIPS_BUCKET_BC (default ON): with nothing in play the third land waits for the threat and two
        // cantrips, so a held Guttersnipe pushes it out of five slots; every other cell keeps the flat floor.
        const int floor = (board == 0 && !threat_out) ? 2 : std::max(3-board,spent ? 0 : 1);
        // Two chain choices cannot fill all five slots in some online states;
        // the second-payoff fallback then precedes optional surplus lands.
        CHECK(CBLands(s) >= floor);
        CHECK(CBLands(s) <= std::max(floor,threat_out ? 2 : 2));
        CHECK(CBCount(s,"Guttersnipe") == (threat_out && floor >= 3 ? 0 : 1));
        CHECK(CBCount(s,"Ponder") == 1);
        if (floor <= 2 || threat_out) { CHECK(CBCount(s,"Preordain") == 1); }
        else { CHECK(CBCount(s,"Preordain") == 0); }
    }
}

TEST_CASE("Cantrips buckets: small retained hands shed surplus permanent copies and preserve the missing primary")
{
    CBArm arm;
    for (bool spent : {false,true})
    {
        auto s = CBOnline(spent);
        CBHand(s,{"Island","Guttersnipe","Ponder","Preordain","Opt"});
        CBPut(s); // only THREE retained slots, not a seven-card allocation
        CHECK(s.players[0].hand.size() == 3);
        CHECK(CBCount(s,"Guttersnipe") == 0);
        CHECK(CBLands(s) == (spent ? 0 : 1));
        CHECK(CBCount(s,"Ponder") == 1);
        CHECK(CBCount(s,"Preordain") == 1);
    }
    auto absent = CS(); CP(absent,"Island",1); CP(absent,"Island",2); CP(absent,"Mountain",3);
    absent.players[0].lands_played_this_turn = 1;
    CBHand(absent,{"Guttersnipe","Guttersnipe","Fiery Inscription","Ponder","Preordain"});
    CBPut(absent);
    CHECK(CBCount(absent,"Guttersnipe") == 1);
    CHECK(CBCount(absent,"Fiery Inscription") == 0);
    CHECK(CBCount(absent,"Ponder") == 1); CHECK(CBCount(absent,"Preordain") == 1);
    auto backup = absent; backup.players[0].hand.clear();
    CBHand(backup,{"Talrand, Sky Summoner","Fiery Inscription","Island","Ponder","Opt"});
    CBPut(backup); CHECK(CBCount(backup,"Fiery Inscription") == 1); CHECK(CBCount(backup,"Talrand, Sky Summoner") == 0);
    backup.players[0].hand.clear(); CBHand(backup,{"Talrand, Sky Summoner","Island","Island","Ponder","Opt"});
    CBPut(backup); CHECK(CBCount(backup,"Talrand, Sky Summoner") == 1);
    auto talrand = CBOnline(); talrand.battlefield[0].card = CC("Talrand, Sky Summoner",1);
    CBHand(talrand,{"Guttersnipe","Fiery Inscription","Ponder","Preordain","Opt"});
    CBPut(talrand); CHECK(CBCount(talrand,"Guttersnipe") == 0); CHECK(CBCount(talrand,"Fiery Inscription") == 0);
}

TEST_CASE("Cantrips buckets: colour coverage, checkland tempo and Boilerworks support determine the retained drop")
{
    CBArm arm;
    auto s = CS(); CP(s,"Guttersnipe",1); CP(s,"Island",2); CP(s,"Island",3);
    CBHand(s,{"Island","Steam Vents","Izzet Boilerworks","Ponder","Preordain"});
    CBPut(s); CHECK(CBCount(s,"Steam Vents") == 1); CHECK(CBLands(s) == 1);
    auto check = CS(); CP(check,"Guttersnipe",1); CP(check,"Cascade Bluffs",2); CP(check,"Cascade Bluffs",3);
    CBHand(check,{"Sulfur Falls","Steam Vents","Izzet Boilerworks","Ponder","Preordain"});
    CBPut(check); CHECK(CBCount(check,"Steam Vents") == 1); CHECK(CBLands(check) == 1);
    auto zero = CS(); zero.players[0].lands_played_this_turn = 1;
    CBHand(zero,{"Izzet Boilerworks","Island","Island","Guttersnipe","Ponder","Opt"});
    CBPut(zero); CHECK(CBCount(zero,"Island") >= 1); CHECK(CBCount(zero,"Guttersnipe") == 1);
    CHECK(CBCount(zero,"Izzet Boilerworks") == 1); CHECK(CBLands(zero) == 2);
}

TEST_CASE("Cantrips buckets: free cantrips require upfront payment and Probe life above two")
{
    CBArm arm;
    const CantripsProvider p;
    for (bool red : {false,true})
    {
        auto s = CBOnline();
        if (!red) { s.battlefield[3].card = CC("Island",4); }
        CBHand(s,{"Manamorphose","Brainstorm","Ponder","Preordain"});
        CBPut(s);
        CHECK(CBCount(s,"Manamorphose") == (red ? 1 : 0));
        CHECK(CBCount(s,"Brainstorm") == 1);
    }
    for (int life : {2,3})
    {
        auto s = CBOnline(); s.players[0].life = life;
        for (auto& q : s.battlefield) { q.tapped = true; }
        CBHand(s,{"Gitaxian Probe","Brainstorm","Ponder","Preordain"});
        CBPut(s);
        CHECK(CBCount(s,"Gitaxian Probe") == (life > 2 ? 1 : 0));
    }
    auto s = CBOnline(); for (auto& q : s.battlefield) { q.tapped = true; }
    CBHand(s,{"Manamorphose","Brainstorm","Ponder","Preordain"});
    // It cannot fund itself now, but exhausted native lands fund it after
    // untap. Retaining that next-turn fuel does not grant an upfront rebate.
    CHECK_FALSE(LineBillPayableFor(s,EffectiveSpellCost(CD("Manamorphose"),s),false));
    CBPut(s);
    CHECK(CBCount(s,"Manamorphose") == 1);
    CHECK(CBCount(s,"Brainstorm") == 1);
    for (int life : {3,5})
    {
        auto probes = CBOnline(); probes.players[0].life = life;
        for (auto& q : probes.battlefield) { q.tapped = true; }
        CBHand(probes,{"Gitaxian Probe","Gitaxian Probe","Brainstorm","Ponder"});
        CBPut(probes);
        CHECK(CBCount(probes,"Gitaxian Probe") == (life == 3 ? 1 : 2));
        CHECK(CBCount(probes,"Brainstorm") == (life == 3 ? 1 : 0));
    }
    CHECK(heurarm::SlotOf("MTG_CANTRIPS_BUCKETS") == heurarm::CANTRIPS_BUCKETS);
    CHECK(heurarm::SlotOf("MTG_CANTRIPS_CANTRIP_PRUNE") == heurarm::CANTRIPS_CANTRIP_PRUNE);
}

TEST_CASE("Cantrips buckets: lethal singleton Bolt survives and the live owned host wins this turn")
{
    const NoResponsePrune unpruned_host;   // exercises the owned host's response windows
    CBArm arm;
    auto s = CBOnline(); s.stack_rules_observable = true; s.players[1].life = 5;
    CBHand(s,{"Lightning Bolt","Ponder","Island","Guttersnipe"});
    CBPut(s); REQUIRE(CBCount(s,"Lightning Bolt") == 1); CHECK(CBLands(s) == 0);
    AIEngine ai; GameEngine game(ai);
    const auto options = CollectUpkeepResponses(s,UpkeepResponseScript::Control::PaymentOwned);
    const auto bolt = std::find_if(options.begin(),options.end(),[](const auto& c)
    { return c.kind == UpkeepResponseChoice::Kind::Spell && c.action.card_name == "Lightning Bolt"; });
    REQUIRE(bolt != options.end());
    REQUIRE(ApplyUpkeepResponseStep(s,game,*bolt,true,UpkeepResponseScript::Control::PaymentOwned) != UpkeepResponseResult::Invalid);
    while (!s.stack.empty() && !OpponentHasLost(s)) { MtgTestSeam::GeResolveStack(game,s); }
    CHECK(OpponentHasLost(s));
    // Pair value is a preference inside the chain bucket; it does not remove
    // a singleton. With two retained slots and two red sources, the payable
    // pair outranks weak Opt. The separate paid Brainstorm witness checks the
    // one-red-source counterexample against the full legal put-back menu.
    auto pair = CBOnline(); pair.battlefield[2].card=CC("Mountain",3);
    const auto cost=EffectiveSpellCost(CD("Lightning Bolt"),pair);
    REQUIRE(LineBillPayableFor(pair,AddManaCosts(cost,cost),false));
    CBHand(pair,{"Lightning Bolt","Lightning Bolt","Opt","Opt"}); CBPut(pair);
    CHECK(CBCount(pair,"Lightning Bolt") == 2);
    CHECK(CBCount(pair,"Opt") == 0);
}

TEST_CASE("Cantrips buckets: scarce chain options keep the second payoff before extra mana")
{
    CBArm arm;
    auto s = CBOnline();
    CBHand(s,{"Guttersnipe","Fiery Inscription","Island","Island","Ponder"});
    CBPut(s); CHECK(CBCount(s,"Ponder") == 1); CHECK(CBCount(s,"Guttersnipe") == 1);
    CHECK(CBCount(s,"Fiery Inscription") == 0); CHECK(CBLands(s) == 1);
    auto online = CBOnline();
    CBHand(online,{"Island","Guttersnipe","Ponder","Preordain","Opt","Brainstorm","Gitaxian Probe"});
    CBPut(online); CHECK(CBLands(online) == 0); CHECK(CBCount(online,"Guttersnipe") == 0);
}

TEST_CASE("Cantrips buckets: duplicate-needed copies and put-back redraw order agree in both consumers")
{
    CBArm arm;
    auto s = CBOnline();
    CBHand(s,{"Ponder","Preordain","Opt","Island"});
    const auto before = s.players[0].hand;
    const auto list = PutBackCandidates(s,0,2);
    const auto fast = PutBackPickAt(s,0,2,0);
    REQUIRE(!list.empty()); REQUIRE(fast.take == 2);
    CHECK(list.front() == std::vector<int>{fast.idx[0],fast.idx[1]});
    CBPut(s);
    CHECK(s.players[0].library[0].m_name == "Opt");
    CHECK(s.players[0].library[1].m_name == "Island");
    CHECK(CBCount(s,"Ponder") == 1); CHECK(CBCount(s,"Preordain") == 1);
    auto duplicate = CS(); CP(duplicate,"Guttersnipe",1); CP(duplicate,"Island",2); CP(duplicate,"Mountain",3);
    CBHand(duplicate,{"Island","Island","Ponder","Preordain","Opt"});
    CBPut(duplicate); CHECK(CBLands(duplicate) == 1);
    CHECK(CBCount(duplicate,"Ponder") == 1); CHECK(CBCount(duplicate,"Preordain") == 1);
}

TEST_CASE("Cantrips buckets: cleanup enforces protection and Ring keeps its complete owned fan")
{
    CBArm arm;
    auto s = CBOnline(); CBHand(s,{"Island","Guttersnipe","Ponder","Preordain","Opt","Brainstorm","Gitaxian Probe","Manamorphose"});
    const CantripsProvider p;
    const auto full = p.CleanupDiscardShedOrder(s,nullptr);
    CHECK(full.size() == s.players[0].hand.size());
    const auto candidates = p.CleanupDiscardCandidates(s,nullptr);
    CHECK(candidates.size() == (HumanPlayActive() || DecisionUnpruned() ? 8 : 1));
    CHECK(candidates.front() == 0);
    s.players[0].hand[0].m_is_staged = true;
    std::vector<std::string> required{"Guttersnipe"};
    const auto protected_order = p.CleanupDiscardShedOrder(s,&required);
    CHECK(protected_order.front() != 0); CHECK(protected_order.front() != 1);
    CHECK(protected_order.back() == 0);
    s.stack_rules_observable = true;
    CL(s.players[0].library,{CC("Island",600)});
    StackEntry ring; ring.type = StackEntry::EntryType::Triggered;
    ring.trigger_kind = StackEntry::TriggerKind::RingAttackLoot; ring.controller_index = 0;
    s.stack.push_back(ring);
    std::set<int> actual;
    for (const auto& c : CollectUpkeepResponses(s,UpkeepResponseScript::Control::PaymentOwned))
    { if (c.kind == UpkeepResponseChoice::Kind::RingResolve) { actual.insert(c.card_number); } }
    CHECK(actual.size() == 8); CHECK(actual.count(600) == 1); CHECK(actual.count(500) == 0);
    // Independently turn ranking off without changing the prune arm.
    { CBArm baseline(false,false); CHECK(p.CleanupDiscardCandidates(s,nullptr).size() == s.players[0].hand.size()); }
}

TEST_CASE("Cantrips buckets menus: owned count and actual pick agree; full human and unpruned menus stay reachable")
{
    CBArm arm;
    const bool bypass = HumanPlayActive() || DecisionUnpruned();
    for (const char* name : {"Brainstorm","Sleight of Hand","Ponder"})
    {
        CAPTURE(name);
        auto s = CBOnline(); CBHand(s,{"Island","Guttersnipe","Preordain"});
        CL(s.players[0].library,{CC("Ponder",601),CC("Opt",602),CC("Lightning Bolt",603),CC("Island",604)});
        CBStack(s,name);
        const auto resolutions = CBResolutions(s);
        if (bypass) { CHECK(resolutions.size() == (std::string(name) == "Brainstorm" ? 30 : std::string(name) == "Ponder" ? 7 : 2)); }
        else { CHECK(resolutions.size() == (std::string(name) == "Ponder" ? 2 : 1)); }
        REQUIRE(!resolutions.empty());
        AIEngine ai; GameEngine game(ai);
        const auto chosen = resolutions.front();
        REQUIRE(ApplyUpkeepResponseStep(s,game,chosen,true,UpkeepResponseScript::Control::PaymentOwned) != UpkeepResponseResult::Invalid);
        CHECK(s.stack.empty());
        if (std::string(name) == "Sleight of Hand") { CHECK(CBCount(s,"Ponder") == 1); }
    }
    auto cleanup = CBOnline();
    CBHand(cleanup,{"Island","Guttersnipe","Ponder","Preordain","Opt","Brainstorm","Gitaxian Probe","Manamorphose"});
    const auto cleanup_menu = CantripsProvider{}.CleanupDiscardCandidates(cleanup,nullptr);
    CHECK(cleanup_menu.size() == (bypass ? 8 : 1));
    CHECK(std::set<int>(cleanup_menu.begin(),cleanup_menu.end()).size() == cleanup_menu.size());
    // No firm per-card verdict: duplicate revealed lands retain all distinct
    // keep/bottom SETS; only ordering inside each set may collapse.
    auto s = CBOnline(); const std::vector<Card> look{CC("Island",11),CC("Ponder",12),CC("Opt",13)};
    std::set<std::set<int>> sets;
    const auto scry_menu = TopDispositionCandidates(s,look,LookKind::Scry,-1);
    CHECK(scry_menu.size() == (bypass ? 16 : 8));
    for (const auto& d : scry_menu)
    { sets.insert(std::set<int>(d.top_order.begin(),d.top_order.end())); }
    CHECK(sets.size() == 8);
    CHECK(CantripsProvider{}.ScryVerdict(s,look[0]) == -1);
    const std::vector<Card> duplicate_look{CC("Island",31),CC("Island",32),CC("Ponder",33)};
    std::set<std::pair<int,bool>> duplicate_sets;
    for (const auto& d : TopDispositionCandidates(s,duplicate_look,LookKind::Scry,-1))
    {
        int lands = 0; bool ponder = false;
        for (int i : d.top_order) { lands += i < 2; ponder |= i == 2; }
        duplicate_sets.insert({lands,ponder});
    }
    CHECK(duplicate_sets.size() == 6); // 0/1/2 identical lands, independently keep/bottom Ponder
    { CBArm baseline(true,false);
      CHECK(CBResolutions([&]{auto q = CBOnline(); CBHand(q,{"Island","Ponder"});
          CL(q.players[0].library,{CC("Opt",20),CC("Preordain",21),CC("Lightning Bolt",22)}); CBStack(q,"Brainstorm");return q;}()).size() > 1); }
}

TEST_CASE("Cantrips buckets menus: opponent Portent remains full width and own quotas cannot reorder its library")
{
    CBArm arm;
    auto s = CBOnline(); s.opponent_library_dealt = true;
    CL(s.players[1].library,{CC("Island",701),CC("Guttersnipe",702),CC("Ponder",703),CC("Opt",704)});
    CBStack(s,"Portent",1);
    const auto choices = CBResolutions(s);
    CHECK(choices.size() == 7);
    const bool saved = g_look_target_opponent; g_look_target_opponent = true;
    const std::vector<Card> look{s.players[1].library[0],s.players[1].library[1],s.players[1].library[2]};
    const auto actual = CantripsProvider{}.TopDispositionPick(s,look,LookKind::Reorder,1);
    const GenericProvider neutral;
    const auto expected = neutral.TopDispositionPick(s,look,LookKind::Reorder,1);
    CHECK(actual.top_order == expected.top_order);
    CHECK_FALSE(CantripsProvider{}.ReorderKeepShuffleOnly(s));
    g_look_target_opponent = saved;
}

TEST_CASE("Discard order pooled lever: baseline and legacy CSV arms restore independently in one thread")
{
    // Dedicated process invocation pins this pre-existing value-carrying CSV.
    // The ordinary focused suite still exercises the unset legacy path.
    const char* csv = std::getenv("MTG_DISCARD_ORDER");
    if (!csv || std::string(csv) != "Island;Lightning Bolt") { return; }
    const auto saved = heurarm::t_arm;
    struct Restore { heurarm::Arm saved; ~Restore() { heurarm::t_arm = saved; } } restore{saved};
    auto s = CS(); static const GenericProvider generic; s.m_provider = &generic;
    s.players[0].hand = {CC("Guttersnipe",500),CC("Lightning Bolt",501),CC("Island",502)};
    for (int active : {0,1,0,1,0})
    {
        heurarm::t_arm[heurarm::DISCARD_ORDER_ACTIVE] = active;
        const auto order = CleanupDiscardRankingWithOrder(s,nullptr,{});
        REQUIRE(order.size() == 3); CHECK(order.front() == (active ? 2 : 0));
        CHECK((DiscardOrderTestLever() != nullptr) == (active != 0));
    }
    heurarm::t_arm[heurarm::DISCARD_ORDER_ACTIVE] = 1;
    s.players[0].hand[2].m_is_staged = true;
    std::vector<std::string> required{"Lightning Bolt"};
    CHECK(CleanupDiscardRankingWithOrder(s,&required,{}).front() == 0);
    CHECK(heurarm::SlotOf("MTG_DISCARD_ORDER_ACTIVE") == heurarm::DISCARD_ORDER_ACTIVE);
}

TEST_CASE("Cantrips buckets: singleton Bolt recognises lethal each-opponent triggers in 2HG")
{
    const NoResponsePrune unpruned_host;   // exercises the owned host's response windows
    CBArm arm;
    struct RestoreSetup { gamesetup::Setup old = gamesetup::t_setup; ~RestoreSetup() { gamesetup::t_setup = old; } } restore;
    gamesetup::t_setup.opponent_heads = 2;
    auto s = CBOnline(); s.stack_rules_observable = true; s.players[1].life = 7;
    CBHand(s,{"Lightning Bolt","Ponder","Island"}); CBPut(s);
    REQUIRE(CBCount(s,"Lightning Bolt") == 1); CHECK(s.players[0].hand.size() == 1);
    AIEngine ai; GameEngine game(ai);
    const auto options = CollectUpkeepResponses(s,UpkeepResponseScript::Control::PaymentOwned);
    const auto bolt = std::find_if(options.begin(),options.end(),[](const auto& c)
    { return c.kind == UpkeepResponseChoice::Kind::Spell && c.action.card_name == "Lightning Bolt"; });
    REQUIRE(bolt != options.end());
    REQUIRE(ApplyUpkeepResponseStep(s,game,*bolt,true,UpkeepResponseScript::Control::PaymentOwned) != UpkeepResponseResult::Invalid);
    MtgTestSeam::GeResolveStack(game,s); CHECK(OpponentHasLost(s));
}

TEST_CASE("Cantrips buckets: Sleight upgrades held Talrand backup but a deployed threat frees the look slot")
{
    CBArm arm;
    for (const char* offered : {"Guttersnipe","Fiery Inscription"})
    for (bool deployed : {false,true})
    {
        CAPTURE(offered); CAPTURE(deployed);
        auto s = CS(); s.players[0].lands_played_this_turn = 1;
        CP(s,"Island",1); CP(s,"Island",2); CP(s,"Mountain",3);
        if (deployed) { CP(s,"Talrand, Sky Summoner",4); }
        else { CBHand(s,{"Talrand, Sky Summoner"}); }
        CL(s.players[0].library,{CC(offered,601),CC("Brainstorm",602),CC("Island",603)});
        const auto before = s.players[0].hand.size();
        ResolveC(s,"Sleight of Hand");
        CHECK(s.players[0].hand.size() == before+1);
        CHECK(CBCount(s,offered) == (deployed ? 0 : 1));
        CHECK(CBCount(s,"Brainstorm") == (deployed ? 1 : 0));
    }
    auto primary = CBOnline(); CBHand(primary,{"Fiery Inscription"});
    primary.battlefield.erase(primary.battlefield.begin()); // primary held, not deployed
    CL(primary.players[0].library,{CC("Guttersnipe",601),CC("Brainstorm",602)});
    ResolveC(primary,"Sleight of Hand"); CHECK(CBCount(primary,"Brainstorm") == 1);
    CHECK(CBCount(primary,"Guttersnipe") == 0);
}

TEST_CASE("Cantrips buckets: ranking and consumer narrowing restore independently per pooled job")
{
    auto s = CS(); const CantripsProvider p; const GenericProvider generic;
    const std::vector<Card> look{CC("Island",11),CC("Opt",12),CC("Guttersnipe",13)};
    const bool bypass = HumanPlayActive() || DecisionUnpruned();
    for (bool rank : {false,true,false,true})
    for (bool prune : {false,true,false})
    {
        CBArm arm(rank,prune);
        const auto actual = p.LookTakeRanking(s,look);
        if (rank) { REQUIRE(!actual.empty()); CHECK(actual.front() == 2); }
        else { CHECK(actual == generic.LookTakeRanking(s,look)); }
        CHECK(p.LookTakeSearchCap(s) == (prune && !bypass ? 1 : -1));
        CHECK(p.PutBackSingleCandidate(s) == (prune && !bypass));
        CHECK(p.PutBackRankingPerCard(s) == rank);
        std::vector<int> kept{0,1,2};
        const bool ordered = p.ScryKeptOrder(s,look,kept);
        CHECK(ordered == (prune && !bypass));
        if (!rank && ordered) { CHECK(kept == std::vector<int>{0,1,2}); } // all wanted below two board lands
    }
}

TEST_CASE("Cantrips buckets: a held primary retains an offered red fixer beyond three blue mana")
{
    CBArm arm;
    auto blue_board = []
    {
        auto s = CS();
        for (int i = 0; i < 3; ++i) { CP(s,"Island",10+i); }
        s.players[0].lands_played_this_turn = 1;
        return s;
    };
    // Only two retained Brainstorm slots: the missing primary and its fixer.
    auto small = blue_board();
    CBHand(small,{"Guttersnipe","Steam Vents","Brainstorm","Ponder"});
    CBPut(small);
    CHECK(small.players[0].hand.size() == 2);
    CHECK(CBCount(small,"Guttersnipe") == 1); CHECK(CBCount(small,"Steam Vents") == 1);
    auto duplicate = blue_board();
    CBHand(duplicate,{"Guttersnipe","Steam Vents","Steam Vents","Brainstorm","Ponder"});
    CBPut(duplicate);
    CHECK(CBCount(duplicate,"Guttersnipe") == 1); CHECK(CBCount(duplicate,"Steam Vents") == 1);
    CHECK(CBCount(duplicate,"Brainstorm") == 1); CHECK(duplicate.players[0].hand.size() == 3);
    auto cleanup = blue_board();
    CBHand(cleanup,{"Guttersnipe","Steam Vents","Ponder","Preordain","Opt","Brainstorm","Sleight of Hand","Island"});
    const auto shed = CantripsProvider{}.CleanupDiscardCandidates(cleanup,nullptr);
    REQUIRE(shed.size() == 1); CHECK(cleanup.players[0].hand[shed[0]].m_name == "Island");
    auto feeder = CS(); CP(feeder,"Cascade Bluffs",10); feeder.players[0].lands_played_this_turn = 1;
    CBHand(feeder,{"Guttersnipe","Island","Island","Steam Vents","Ponder","Opt"});
    CBPut(feeder);
    // MTG_CANTRIPS_BUCKET_BC (default ON): the Bluffs is land 1, so a second held Island is the THIRD land and waits for
    // the threat and two cantrips; under the flat quota (=0) the board's one mana asked for two more.
    {
        const bool bc = heurarm::Flag(heurarm::CANTRIPS_BUCKET_BC, EnvOn("MTG_CANTRIPS_BUCKET_BC", true));
        CHECK(CBCount(feeder,"Island") == (bc ? 1 : 2)); CHECK(CBCount(feeder,"Opt") == (bc ? 1 : 0));
    }
    CHECK(CBCount(feeder,"Steam Vents") == 0);
    CHECK(CBCount(feeder,"Guttersnipe") == 1); CHECK(CBCount(feeder,"Ponder") == 1);
    auto fixed_feeder = CS(); CP(fixed_feeder,"Cascade Bluffs",10); fixed_feeder.players[0].lands_played_this_turn = 1;
    CBHand(fixed_feeder,{"Guttersnipe","Island","Island"});
    CL(fixed_feeder.players[0].library,{CC("Steam Vents",601),CC("Ponder",602),CC("Opt",603)});
    CBStack(fixed_feeder,"Sleight of Hand");
    const auto fixed_choices = CBResolutions(fixed_feeder); REQUIRE(fixed_choices.size() == 1);
    AIEngine fixed_ai; GameEngine fixed_game(fixed_ai);
    REQUIRE(ApplyUpkeepResponseStep(fixed_feeder,fixed_game,fixed_choices.front(),true,UpkeepResponseScript::Control::PaymentOwned) != UpkeepResponseResult::Invalid);
    CHECK(CBCount(fixed_feeder,"Ponder") == 1); CHECK(CBCount(fixed_feeder,"Steam Vents") == 0);
    for (const char* primary : {"Guttersnipe","Fiery Inscription"})
    for (bool deployed : {false,true})
    for (const char* offered : {"Steam Vents","Izzet Boilerworks","Cascade Bluffs","Island"})
    {
        CAPTURE(primary); CAPTURE(deployed); CAPTURE(offered);
        auto s = blue_board();
        if (deployed) { CP(s,primary,20); } else { CBHand(s,{primary}); }
        CL(s.players[0].library,{CC(offered,601),CC("Ponder",602),CC("Opt",603)});
        CBStack(s,"Sleight of Hand");
        const auto choices = CBResolutions(s); REQUIRE(choices.size() == 1);
        AIEngine ai; GameEngine game(ai);
        REQUIRE(ApplyUpkeepResponseStep(s,game,choices.front(),true,UpkeepResponseScript::Control::PaymentOwned) != UpkeepResponseResult::Invalid);
        const bool fix = !deployed && std::string(offered) != "Island";
        CHECK(CBCount(s,offered) == (fix ? 1 : 0)); CHECK(CBCount(s,"Ponder") == (fix ? 0 : 1));
    }
}

TEST_CASE("Cantrips buckets OPEN: strict three-mana floor excludes an immediate lethal at two board mana")
{
    const NoResponsePrune unpruned_host;   // exercises the owned host's response windows
    // Structural reproducer of the unchanged failing Ring-combat regression.
    // No lethal exception is authorized yet: this deliberately certifies the
    // unadopted arm's loss and the baseline's reachable kill, not policy quality.
    for (bool narrowed : {false,true})
    {
        CAPTURE(narrowed); CBArm arm(narrowed,narrowed);
        auto s = CS(); CP(s,"Guttersnipe",1); CP(s,"Island",2); CP(s,"Mountain",3);
        s.battlefield[1].tapped = true; // Sleight's U was already paid.
        s.players[0].lands_played_this_turn = 1; s.players[1].life = 5;
        CL(s.players[0].library,{CC("Lightning Bolt",601),CC("Island",602),CC("Opt",603)});
        CBStack(s,"Sleight of Hand");
        const auto choices = CBResolutions(s); REQUIRE(choices.size() == (narrowed ? 1 : 2));
        bool lethal = false;
        for (const auto& choice : choices)
        {
            auto q = s; AIEngine ai; GameEngine game(ai);
            REQUIRE(ApplyUpkeepResponseStep(q,game,choice,true,UpkeepResponseScript::Control::PaymentOwned) != UpkeepResponseResult::Invalid);
            if (narrowed) { CHECK(CBCount(q,"Island") == 1); CHECK(CBCount(q,"Lightning Bolt") == 0); }
            const auto actions = CollectUpkeepResponses(q,UpkeepResponseScript::Control::PaymentOwned);
            const auto bolt = std::find_if(actions.begin(),actions.end(),[](const auto& c)
            { return c.kind == UpkeepResponseChoice::Kind::Spell && c.action.card_name == "Lightning Bolt"; });
            if (bolt == actions.end()) { continue; }
            REQUIRE(ApplyUpkeepResponseStep(q,game,*bolt,true,UpkeepResponseScript::Control::PaymentOwned) != UpkeepResponseResult::Invalid);
            MtgTestSeam::GeResolveStack(game,q); lethal |= OpponentHasLost(q);
        }
        CHECK(lethal == !narrowed);
    }
}

TEST_CASE("Cantrips buckets menus: every owned Ponder receipt matches its counted keep or shuffle disposition")
{
    const bool bypass = HumanPlayActive() || DecisionUnpruned();
    for (bool narrowed : {false,true})
    {
        CAPTURE(narrowed); CBArm arm(narrowed,narrowed);
        auto s = CBOnline();
        CL(s.players[0].library,{CC("Island",601),CC("Ponder",602),CC("Opt",603),CC("Lightning Bolt",604)});
        CBStack(s,"Ponder");
        const std::vector<Card> looked{s.players[0].library[0],s.players[0].library[1],s.players[0].library[2]};
        const int saved_draw = g_reorder_draw_after; g_reorder_draw_after = 1;
        const auto dispositions = TopDispositionCandidates(s,looked,LookKind::Reorder,-1);
        g_reorder_draw_after = saved_draw;
        const auto choices = CBResolutions(s);
        REQUIRE(choices.size() == (narrowed && !bypass ? 2 : 7));
        REQUIRE(dispositions.size() == choices.size());
        int shuffles = 0;
        for (std::size_t i = 0; i < choices.size(); ++i)
        {
            CAPTURE(i); CHECK(choices[i].search_pin == static_cast<int>(i));
            auto q = s; AIEngine ai; GameEngine game(ai);
            REQUIRE(ApplyUpkeepResponseStep(q,game,choices[i],true,UpkeepResponseScript::Control::PaymentOwned) != UpkeepResponseResult::Invalid);
            CHECK(q.stack.empty()); REQUIRE(q.players[0].hand.size() == 1); REQUIRE(q.players[0].library.size() == 3);
            const auto& d = dispositions[i]; shuffles += d.shuffle;
            CHECK(q.search_count == s.search_count + (d.shuffle ? 1 : 0));
            std::set<int> cards{q.players[0].hand[0].m_number};
            for (const Card& c : q.players[0].library) { cards.insert(c.m_number); }
            CHECK(cards == std::set<int>{601,602,603,604});
            if (d.shuffle) { continue; }
            REQUIRE(d.top_order.size() == 3);
            CHECK(q.players[0].hand[0].m_number == looked[d.top_order[0]].m_number);
            CHECK(q.players[0].library[0].m_number == looked[d.top_order[1]].m_number);
            CHECK(q.players[0].library[1].m_number == looked[d.top_order[2]].m_number);
            CHECK(q.players[0].library[2].m_number == 604);
            if (narrowed && !bypass) { CHECK(q.players[0].hand[0].m_number == 602); }
        }
        CHECK(shuffles == 1);
    }
}

TEST_CASE("Cantrips repair: one physical discard ignores staged slots and retains large loot hands")
{
    CBArm arm;
    const CantripsProvider p;
    for (bool staged : {false,true})
    for (bool large : {false,true})
    {
        CAPTURE(staged); CAPTURE(large);
        auto s = CS(); s.players[0].lands_played_this_turn = 1;
        CBHand(s,{"Guttersnipe","Guttersnipe","Guttersnipe","Island","Island","Island","Island","Ponder"});
        if (large) { s.players[0].hand.push_back(CC("Island",700)); s.players[0].hand.push_back(CC("Island",701)); }
        const int physical = static_cast<int>(s.players[0].hand.size());
        if (staged)
        {
            for (int number : {800,801})
            { auto c = CC("Opt",number); c.m_is_staged = true; s.players[0].hand.push_back(c); }
        }
        const auto order = p.CleanupDiscardShedOrder(s,nullptr);
        REQUIRE(order.size() == s.players[0].hand.size());
        CHECK(std::set<int>(order.begin(),order.end()).size() == order.size());
        for (int i : order) { CHECK(i >= 0); CHECK(i < static_cast<int>(s.players[0].hand.size())); }
        REQUIRE(order.front() < physical);
        CHECK(s.players[0].hand[order.front()].m_name == "Guttersnipe");
        CHECK(ChooseNonCleanupDiscardIndex(s,0,"Ring loot") == order.front());
        if (staged) { CHECK(order[order.size()-1] >= physical); CHECK(order[order.size()-2] >= physical); }
        const auto candidates = p.CleanupDiscardCandidates(s,nullptr);
        CHECK(candidates.size() == (HumanPlayActive() || DecisionUnpruned() ? order.size() : 1));
        CHECK(candidates.front() == order.front());
        CHECK_FALSE(p.CleanupDiscardShedStable());
        // The next shed must use the newly reduced physical hand's capacity.
        s.players[0].hand.erase(s.players[0].hand.begin()+order.front());
        const auto next = p.CleanupDiscardShedOrder(s,nullptr);
        REQUIRE(!next.empty()); CHECK(s.players[0].hand[next.front()].m_name == "Island");
    }
}

TEST_CASE("Cantrips repair: legacy self and opponent Portent preserve vector sequence bindings")
{
    if (HumanPlayActive()) { return; } // Human resolution uses the complete interactive reorder menu.
    for (bool prune : {false,true})
    {
        CBArm arm(true,prune); CAPTURE(prune);
        auto s = CS(); s.stack_rules_observable = false; s.opponent_library_dealt = true;
        s.players[0].lands_played_this_turn = 1;
        CP(s,"Island",1); CP(s,"Island",2); CP(s,"Island",3); CBHand(s,{"Portent"});
        CL(s.players[0].library,{CC("Ponder",601),CC("Island",602),CC("Guttersnipe",603)});
        CL(s.players[1].library,{CC("Forest",701),CC("Lightning Bolt",702),CC("Mountain",703)});
        if (!DecisionUnpruned())
        {
            // The shipped provider: no opponent-target Portent plan at all.
            for (const auto& p : TurnSolver::EnumerateMainPlans(s,true))
            { for (const auto& a : p.actions) { CHECK_FALSE((a.card_name == "Portent" && a.player_target != 0)); } }
        }
        static const OpponentPortentProvider opp_portent; s.m_provider = &opp_portent;
        const auto plans = TurnSolver::EnumerateMainPlans(s,true);
        const auto seq = TurnSolver::EnumerateMainPlansSeq(s,true);
        REQUIRE(seq.size() == plans.size());
        std::set<std::vector<int>> opponent_orders; int opponent_shuffles = 0, self = 0;
        for (std::size_t i = 0; i < plans.size(); ++i)
        {
            TurnSolver::Plan storage; const auto& lazy = seq.At(i,storage); const auto& p = plans[i];
            CHECK(lazy.ponder_choice == p.ponder_choice); REQUIRE(lazy.actions.size() == p.actions.size());
            for (std::size_t j = 0; j < p.actions.size(); ++j)
            { CHECK(lazy.actions[j].card_name == p.actions[j].card_name); CHECK(lazy.actions[j].player_target == p.actions[j].player_target);
              CHECK(lazy.actions[j].ponder_keep == p.actions[j].ponder_keep); }
            if (p.actions.size() != 1 || p.actions[0].card_name != "Portent") { continue; }
            auto q = s, qseq = s; TurnSolver::ApplyPlan(q,p,true); TurnSolver::ApplyPlan(qseq,lazy,true);
            for (int who : {0,1})
            { REQUIRE(q.players[who].library.size() == qseq.players[who].library.size());
              for (std::size_t j = 0; j < q.players[who].library.size(); ++j)
              { CHECK(q.players[who].library[j].m_number == qseq.players[who].library[j].m_number); } }
            CHECK(q.search_count == qseq.search_count);
            if (p.actions[0].player_target == 0) { ++self; continue; }
            if (q.search_count > s.search_count) { ++opponent_shuffles; }
            else { opponent_orders.insert({q.players[1].library[0].m_number,q.players[1].library[1].m_number,q.players[1].library[2].m_number}); }
            CHECK(q.players[0].library[0].m_number == 601);
        }
        CHECK(self >= 2); CHECK(opponent_orders.size() == 6); CHECK(opponent_shuffles >= 1);
        CHECK_FALSE(g_look_target_opponent);
    }
}

TEST_CASE("Cantrips repair: blind Portent counts and trials the actual target library")
{
    struct RecordingProvider : CantripsProvider
    {
        struct Look { int first; bool opponent; int draw; };
        mutable std::vector<Look> looks;
        TopDisposition TopDispositionPick(const GameState& s,const std::vector<Card>& cards,LookKind kind,int keep) const override
        {
            looks.push_back({cards.empty() ? -1 : cards.front().m_number,g_look_target_opponent,g_reorder_draw_after});
            return CantripsProvider::TopDispositionPick(s,cards,kind,keep);
        }
    };
    CBArm arm;
    for (int controller : {0,1})
    for (bool explicit_target : {false,true})
    {
        CAPTURE(controller); CAPTURE(explicit_target);
        RecordingProvider provider; auto s = CS(); s.m_provider = &provider; s.stack_rules_observable = true;
        s.opponent_decked = true; // Trial valuation terminates after real resolution, avoiding unrelated search.
        CL(s.players[0].library,{CC("Ponder",601),CC("Island",602)});
        CL(s.players[1].library,{CC("Forest",701),CC("Lightning Bolt",702),CC("Mountain",703)});
        StackEntry e; e.type = StackEntry::EntryType::Spell; e.source = CC("Portent",900);
        e.controller_index = controller;
        e.player_target = explicit_target ? (controller == 0 ? 0 : 1) : (controller == 0 ? 1 : 0);
        e.player_target_announced = true;
        if (explicit_target) { Target t; t.type = Target::Type::Player; t.player_index = 1; e.targets.push_back(t); }
        AIEngine ai; ai.SetSearchSettings(1,0);
        const bool old_owner = g_look_target_opponent; const int old_draw = g_reorder_draw_after;
        g_look_target_opponent = false; g_reorder_draw_after = 42;
        const int pick = MtgTestSeam::BlindChooseDrawSpell(ai,s,e,CD("Portent"));
        CHECK(pick >= 0); CHECK(pick < 7); REQUIRE(!provider.looks.empty());
        CHECK(provider.looks.front().first == 701); CHECK(provider.looks.front().opponent);
        CHECK(provider.looks.front().draw == 0);
        // One count query, followed by each of the seven actually resolved candidates.
        CHECK(provider.looks.size() == 8);
        for (const auto& look : provider.looks) { CHECK(look.first == 701); CHECK(look.opponent); CHECK(look.draw == 0); }
        CHECK_FALSE(g_look_target_opponent); CHECK(g_reorder_draw_after == 42);
        g_look_target_opponent = old_owner; g_reorder_draw_after = old_draw;
    }
}


TEST_CASE("Cantrips scry experiment: whole-look quotas net primary and conditional fallback")
{
    CBArm arm(true,true,true);
    const bool bypass = HumanPlayActive() || DecisionUnpruned();
    const std::vector<Card> threat_look{CC("Guttersnipe",101),CC("Fiery Inscription",102),CC("Ponder",103)};
    for (const char* fixed : {"", "Guttersnipe", "Talrand, Sky Summoner"})
    {
        auto s = CS(); CP(s,"Island",1); CP(s,"Island",2); CP(s,"Mountain",3);
        s.players[0].lands_played_this_turn = 1;
        if (*fixed) { CBHand(s,{fixed}); }
        const auto menu = TopDispositionCandidates(s,threat_look,LookKind::Scry,-1);
        CHECK(menu.size() == (bypass ? 16 : 1));
        REQUIRE(!menu.empty());
        const std::vector<int> wanted = std::string(fixed) == "Guttersnipe"
            ? (bypass ? std::vector<int>{2} : std::vector<int>{2,0})
            : std::string(fixed) == "Talrand, Sky Summoner" || bypass
                ? std::vector<int>{0,2} : std::vector<int>{0,2,1};
        CHECK(menu.front().top_order == wanted);
    }
    for (bool spent : {false,true})
    {
        auto s = CBOnline(spent);
        const std::vector<Card> look{CC("Island",101),CC("Ponder",102)};
        const auto menu = TopDispositionCandidates(s,look,LookKind::Scry,-1);
        CHECK(menu.size() == (bypass ? 5 : 1));
        REQUIRE(!menu.empty());
        CHECK(menu.front().top_order == (spent ? std::vector<int>{1} : std::vector<int>{0,1}));
    }
    auto missing = CBOnline(); missing.battlefield.pop_back(); // two mana, deployed payoff
    const std::vector<Card> duplicates{CC("Island",101),CC("Island",102),CC("Ponder",103)};
    const auto menu = TopDispositionCandidates(missing,duplicates,LookKind::Scry,-1);
    CHECK((menu.size() == 1 || bypass)); REQUIRE(!menu.empty());
    CHECK(menu.front().top_order == std::vector<int>{0,2});
    CBHand(missing,{"Island"}); // fixed hand now supplies the third mana
    const auto supplied = TopDispositionCandidates(missing,duplicates,LookKind::Scry,-1);
    REQUIRE(!supplied.empty()); CHECK(supplied.front().top_order == std::vector<int>{2});
}

TEST_CASE("Cantrips scry experiment: owned Opt and Preordain count the menu that actually resolves")
{
    CBArm arm(true,true,true);
    const bool bypass = HumanPlayActive() || DecisionUnpruned();
    for (const char* name : {"Opt", "Preordain"})
    for (bool mana_missing : {false,true})
    {
        CAPTURE(name); CAPTURE(mana_missing);
        auto s = CBOnline(); if (mana_missing) { s.battlefield.pop_back(); }
        // No spare hand slots are assumed. One land is needed at two board
        // mana; at three, bottom it and draw the live chain card instead.
        CL(s.players[0].library,{CC("Island",601),CC("Ponder",602),CC("Opt",603),CC("Island",604)});
        CBStack(s,name);
        const auto options = CBResolutions(s);
        REQUIRE(!options.empty()); CHECK((options.size() == 1 || bypass));
        AIEngine ai; GameEngine game(ai);
        REQUIRE(ApplyUpkeepResponseStep(s,game,options.front(),true,
            UpkeepResponseScript::Control::PaymentOwned) != UpkeepResponseResult::Invalid);
        CHECK(s.stack.empty()); REQUIRE(s.players[0].hand.size() == 1);
        CHECK(s.players[0].hand.front().m_name == (mana_missing ? "Island" : "Ponder"));
        CHECK(s.players[0].hand.front().m_number == (mana_missing ? 601 : 602));
        REQUIRE(!s.players[0].library.empty());
        CHECK(s.players[0].library.front().m_number == (mana_missing ? 602 : 603));
    }
}

TEST_CASE("Cantrips scry experiment: pooled flags restore complete sets and respect provider and target scope")
{
    const bool bypass = HumanPlayActive() || DecisionUnpruned();
    auto s = CBOnline();
    const std::vector<Card> looked{CC("Island",101),CC("Ponder",102),CC("Opt",103)};
    const auto before = heurarm::t_arm;
    for (bool on : {false,true,false,true,false})
    {
        CBArm arm(true,true,on);
        CHECK(CantripsProvider{}.ScrySingleCandidate(s) == (on && !bypass));
        for (LookKind kind : {LookKind::Scry,LookKind::Surveil})
        {
            const auto actual = TopDispositionCandidates(s,looked,kind,-1);
            CHECK(actual.size() == (bypass ? 16 : on ? 1 : 8));
            REQUIRE(!actual.empty()); CHECK(actual.front().top_order == std::vector<int>{1,2});
        }
        auto generic = s; static const GenericProvider neutral; generic.m_provider = &neutral;
        CHECK(TopDispositionCandidates(generic,looked,LookKind::Scry,-1).size() == 16);
        const bool old = g_look_target_opponent;
        struct RestoreTarget { bool old; ~RestoreTarget() { g_look_target_opponent = old; } } restore{old};
        g_look_target_opponent = true;
        CHECK_FALSE(CantripsProvider{}.ScrySingleCandidate(s));
        CHECK(TopDispositionCandidates(s,looked,LookKind::Scry,-1).size() == 16);
    }
    CHECK(heurarm::t_arm == before);
    CHECK(heurarm::SlotOf("MTG_CANTRIPS_SCRY_PRUNE") == heurarm::CANTRIPS_SCRY_PRUNE);
    { CBArm no_pruning(true,false,true); CHECK_FALSE(CantripsProvider{}.ScrySingleCandidate(s)); }
}


TEST_CASE("Cantrips scry experiment: real Ring caller scopes each controller and restores nested owner")
{
    CBArm arm(true,true,true);
    const bool bypass = HumanPlayActive() || DecisionUnpruned();
    const bool initial = g_look_target_opponent;
    struct RestoreOwner { bool old; ~RestoreOwner() { g_look_target_opponent = old; } } restore{initial};
    auto numbers = [](const Library& lib)
    { std::vector<int> out; for (const Card& c : lib) { out.push_back(c.m_number); } return out; };
    for (int controller : {0,1})
    for (bool outer : {false,true})
    {
        CAPTURE(controller); CAPTURE(outer);
        auto s = CBOnline(); s.stack_rules_observable = true;
        CL(s.players[0].library,{CC("Island",601),CC("Ponder",602),CC("Opt",603),CC("Lightning Bolt",604)});
        CL(s.players[1].library,{CC("Mountain",701),CC("Brainstorm",702),CC("Preordain",703),CC("Lightning Bolt",704)});
        StackEntry entry; entry.type = StackEntry::EntryType::Triggered;
        entry.trigger_kind = StackEntry::TriggerKind::RingScry;
        entry.source = CC("Galadriel of Lothlórien",900); // source LKI, no live watcher
        entry.controller_index = controller; entry.chosen_x = 3; s.stack.push_back(entry);
        const auto& lib = s.players[controller].library;
        const std::vector<Card> looked(lib.begin(),lib.begin()+3);
        g_look_target_opponent = controller != s.active_player_index;
        const auto expected_choices = TopDispositionCandidates(s,looked,LookKind::Scry,-1);
        CHECK(expected_choices.size() == (controller == 1 || bypass ? 16 : 1));
        g_look_target_opponent = outer;
        std::vector<UpkeepResponseChoice> choices;
        for (const auto& c : CollectUpkeepResponses(s,UpkeepResponseScript::Control::PaymentOwned))
        { if (c.kind == UpkeepResponseChoice::Kind::RingResolve) { choices.push_back(c); } }
        CHECK(g_look_target_opponent == outer); REQUIRE(choices.size() == expected_choices.size());
        for (std::size_t i = 0; i < choices.size(); ++i)
        {
            CAPTURE(i); CHECK(choices[i].search_pin == static_cast<int>(i));
            auto expected = s; expected.stack.clear();
            auto prefix = looked;
            for (int n = 0; n < 3; ++n) { expected.players[controller].library.erase(expected.players[controller].library.begin()); }
            ApplyTopDisposition(expected,prefix,expected_choices[i],LookKind::Scry,controller);
            auto actual = s; AIEngine ai; GameEngine game(ai);
            REQUIRE(ApplyUpkeepResponseStep(actual,game,choices[i],true,
                UpkeepResponseScript::Control::PaymentOwned) != UpkeepResponseResult::Invalid);
            CHECK(actual.stack.empty()); CHECK(g_look_target_opponent == outer);
            CHECK(numbers(actual.players[controller].library) == numbers(expected.players[controller].library));
            CHECK(numbers(actual.players[1-controller].library) == numbers(s.players[1-controller].library));
        }
    }
}


TEST_CASE("Cantrips scry experiment: second payoff fallback preserves a current kill with all mana already out")
{
    if (HumanPlayActive()) { return; } // actual autonomous casts; separate cases verify human full menus
    const bool bypass = DecisionUnpruned();
    for (bool prune : {false,true})
    {
        CBArm arm(true,true,prune);
        auto s = CBOnline(); CP(s,"Island",5);
        s.phase = Phase::PostCombatMain;
        s.battlefield[0].tapped = true; // its attack is over
        s.battlefield[1].tapped = true; // Opt's one mana, three untapped mana remain
        s.players[1].life = 4; // AFTER Opt's already-resolved cast trigger
        CBHand(s,{"Gitaxian Probe"});
        CL(s.players[0].library,{CC("Guttersnipe",601),CC("Island",602),CC("Island",603),CC("Island",604)});
        CBStack(s,"Opt");
        const auto choices = CBResolutions(s);
        REQUIRE(choices.size() == (prune && !bypass ? 1 : 2));
        int wins = 0;
        for (const auto& choice : choices)
        {
            auto actual = s; AIEngine ai; GameEngine game(ai);
            REQUIRE(ApplyUpkeepResponseStep(actual,game,choice,true,
                UpkeepResponseScript::Control::PaymentOwned) != UpkeepResponseResult::Invalid);
            REQUIRE(actual.stack.empty());
            const bool kept_payoff = CBCount(actual,"Guttersnipe") == 1;
            if (kept_payoff)
            {
                const auto it = std::find_if(actual.players[0].hand.begin(),actual.players[0].hand.end(),
                    [](const Card& c) { return c.m_number == 601; });
                REQUIRE(it != actual.players[0].hand.end());
                Action payoff; payoff.kind = Action::Kind::CastFromHand; payoff.card_name = "Guttersnipe";
                payoff.def = &CD("Guttersnipe"); payoff.cost = payoff.def->card.m_mana_cost;
                payoff.hand_index = static_cast<int>(it-actual.players[0].hand.begin()); payoff.cast_card_number = 601;
                REQUIRE(ai.CastMainSpell(actual,payoff,false));
                MtgTestSeam::GeResolveStack(game,actual); CHECK(actual.stack.empty());
                REQUIRE(BattlefieldIndexOfNumber(actual,601) >= 0);
                CHECK(actual.players[1].life == 4); // creature casts do not trigger Guttersnipe
            }
            const auto probe_it = std::find_if(actual.players[0].hand.begin(),actual.players[0].hand.end(),
                [](const Card& c) { return c.m_number == 500; });
            REQUIRE(probe_it != actual.players[0].hand.end());
            Action probe; probe.kind = Action::Kind::CastFromHand; probe.card_name = "Gitaxian Probe";
            probe.def = &CD("Gitaxian Probe"); probe.cost = probe.def->card.m_mana_cost; probe.phyrexian_life = 2;
            probe.hand_index = static_cast<int>(probe_it-actual.players[0].hand.begin()); probe.cast_card_number = 500;
            REQUIRE(ai.CastMainSpell(actual,probe,false));
            MtgTestSeam::GeResolveStack(game,actual);
            CHECK(OpponentHasLost(actual) == kept_payoff);
            CHECK(actual.players[1].life == (kept_payoff ? 0 : 2));
            CHECK_FALSE(SelfHasLostUnderModel(actual));
            wins += OpponentHasLost(actual);
        }
        CHECK(wins == 1); // full menu has the win; firm rule must retain that actual line
    }
}


TEST_CASE("Cantrips reorder experiment: one joint pick restores the prior pair per job")
{
    const bool bypass = HumanPlayActive() || DecisionUnpruned();
    const CantripsProvider provider;
    const std::vector<Card> fuel{CC("Island",601),CC("Ponder",602),CC("Opt",603)};
    std::vector<TopDisposition> original;
    for (bool single : {false,true,false})
    {
        CBArm arm(true,true,false,single); auto s = CBOnline(); s.stack_rules_observable = true;
        ScopedLookOwner owner(false);
        const auto choices = TopDispositionCandidates(s,fuel,LookKind::Reorder,-1);
        CHECK(choices.size() == (bypass ? 7 : single ? 1 : 2));
        if (!bypass && single)
        { REQUIRE(choices.size() == 1); CHECK_FALSE(choices[0].shuffle); CHECK(choices[0].top_order == std::vector<int>{1,2,0}); }
        if (!single && original.empty()) { original = choices; }
        else if (!single)
        {
            REQUIRE(choices.size() == original.size());
            for (std::size_t i = 0; i < choices.size(); ++i)
            { CHECK(choices[i].shuffle == original[i].shuffle); CHECK(choices[i].top_order == original[i].top_order); }
        }
    }
    for (bool buckets : {false,true})
    for (bool prune : {false,true})
    {
        CBArm arm(buckets,prune,false,true); auto s = CBOnline(); s.stack_rules_observable = true;
        ScopedLookOwner owner(false);
        CHECK(provider.ReorderSingleCandidate(s) == (buckets && prune && !bypass));
        const auto choices = TopDispositionCandidates(s,fuel,LookKind::Reorder,-1);
        CHECK(choices.size() == (bypass || !prune ? 7 : buckets ? 1 : 2));
    }
    for (bool single : {false,true})
    {
        CBArm arm(true,true,false,single); auto s = CBOnline();
        ScopedLookOwner owner(false);
        const std::vector<Card> spare{CC("Guttersnipe",601),CC("Island",602),CC("Island",603)};
        CBHand(s,{"Gitaxian Probe"});
        const auto fallback = provider.TopDispositionPick(s,spare,LookKind::Reorder,-1);
        CHECK(fallback.shuffle == (!single || bypass));
        if (!fallback.shuffle) { CHECK(fallback.top_order == std::vector<int>{0,1,2}); }
        const std::vector<Card> lands{CC("Island",601),CC("Island",602),CC("Island",603)};
        CHECK(provider.TopDispositionPick(s,lands,LookKind::Reorder,-1).shuffle);
        const auto forced_keep = provider.TopDispositionPick(s,lands,LookKind::Reorder,1);
        CHECK_FALSE(forced_keep.shuffle); CHECK(forced_keep.top_order.size() == 3);
        CHECK(provider.TopDispositionPick(s,fuel,LookKind::Reorder,0).shuffle);
    }
}

TEST_CASE("Cantrips reorder experiment: owned Ponder and Portent consume the counted physical menu")
{
    CBArm arm(true,true,false,true);
    const bool bypass = HumanPlayActive() || DecisionUnpruned();
    for (const char* name : {"Ponder","Portent"})
    for (int controller : {0,1})
    for (bool opponent : {false,true})
    for (bool explicit_target : {false,true})
    for (bool outer_owner : {false,true})
    {
        CAPTURE(name); CAPTURE(controller); CAPTURE(opponent); CAPTURE(explicit_target); CAPTURE(outer_owner);
        if (std::string(name) == "Ponder" && opponent) { continue; }
        auto s = CBOnline();
        if (controller == 1)
        {
            std::swap(s.players[0],s.players[1]); s.active_player_index = 1;
            for (auto& p : s.battlefield) { p.controller_index = p.owner_index = 1; }
        }
        const int who = opponent ? 1-controller : controller;
        CL(s.players[who].library,{CC("Island",601),CC("Ponder",602),CC("Guttersnipe",603),CC("Opt",604)});
        CL(s.players[1-who].library,{CC("Forest",701),CC("Mountain",702),CC("Lightning Bolt",703)});
        CBStack(s,name,opponent ? 1 : 0); auto& entry = s.stack.back(); entry.controller_index = controller;
        if (explicit_target)
        { entry.player_target = opponent ? 0 : 1; Target t; t.type = Target::Type::Player; t.player_index = who; entry.targets.push_back(t); }
        // Ponder has no targeted-library parameter; its controller always looks at its own library.
        if (std::string(name) == "Ponder") { entry.targets.clear(); }
        ScopedLookOwner owner(outer_owner);
        const int saved_draw = g_reorder_draw_after; g_reorder_draw_after = 42;
        const auto choices = CBResolutions(s);
        CHECK(g_look_target_opponent == outer_owner); CHECK(g_reorder_draw_after == 42);
        REQUIRE(choices.size() == (opponent || bypass ? 7 : 1));
        for (std::size_t i = 0; i < choices.size(); ++i)
        {
            auto q = s; AIEngine ai; GameEngine game(ai);
            REQUIRE(ApplyUpkeepResponseStep(q,game,choices[i],true,UpkeepResponseScript::Control::PaymentOwned) != UpkeepResponseResult::Invalid);
            CHECK(g_look_target_opponent == outer_owner); CHECK(g_reorder_draw_after == 42);
            CHECK(q.stack.empty());
            const bool immediate = std::string(name) == "Ponder";
            CHECK(q.players[controller].hand.size() == (immediate ? 1 : 0));
            CHECK(q.players[controller].pending_next_turn_draws == (immediate ? 0 : 1));
            std::set<int> physical;
            for (const Card& c : q.players[who].library) { physical.insert(c.m_number); }
            if (immediate) { physical.insert(q.players[controller].hand[0].m_number); }
            CHECK(physical == std::set<int>{601,602,603,604});
            REQUIRE(q.players[1-who].library.size() == 3);
            for (int j = 0; j < 3; ++j) { CHECK(q.players[1-who].library[j].m_number == 701+j); }
            if (!opponent && !bypass)
            {
                CHECK(q.search_count == s.search_count);
                if (immediate) { CHECK(q.players[controller].hand[0].m_number == 602); }
                else
                {
                    CHECK(q.players[controller].library[0].m_number == 602);
                    ++q.turn_number; ResolveNextTurnUpkeepDraws(q);
                    CHECK(q.players[controller].pending_next_turn_draws == 0);
                    REQUIRE(q.players[controller].hand.size() == 1); CHECK(q.players[controller].hand[0].m_number == 602);
                }
            }
        }
        g_reorder_draw_after = saved_draw;
    }
}

TEST_CASE("Cantrips reorder experiment: legacy single is scoped to the first reorder owner")
{
    if (HumanPlayActive()) { return; }
    const bool bypass = DecisionUnpruned();
    for (bool single : {false,true})
    {
        CBArm arm(true,true,false,single); auto s = CS(); s.stack_rules_observable = false;
        static const OpponentPortentProvider opp_portent; s.m_provider = &opp_portent;
        s.opponent_library_dealt = true; s.players[0].lands_played_this_turn = 1;
        CP(s,"Island",1); CP(s,"Island",2); CP(s,"Island",3); CBHand(s,{"Portent"});
        CL(s.players[0].library,{CC("Ponder",601),CC("Island",602),CC("Guttersnipe",603)});
        CL(s.players[1].library,{CC("Forest",701),CC("Lightning Bolt",702),CC("Mountain",703)});
        const auto plans = TurnSolver::EnumerateMainPlans(s,true);
        const auto seq = TurnSolver::EnumerateMainPlansSeq(s,true); REQUIRE(seq.size() == plans.size());
        std::set<std::vector<int>> opponent_orders; int opponent_shuffles = 0, self = 0;
        for (std::size_t i = 0; i < plans.size(); ++i)
        {
            TurnSolver::Plan storage; const auto& lazy = seq.At(i,storage); const auto& p = plans[i];
            CHECK(lazy.ponder_choice == p.ponder_choice); REQUIRE(lazy.actions.size() == p.actions.size());
            if (p.actions.size() != 1 || p.actions[0].card_name != "Portent") { continue; }
            CHECK(lazy.actions[0].player_target == p.actions[0].player_target);
            CHECK(lazy.actions[0].ponder_keep == p.actions[0].ponder_keep);
            auto q = s, r = s; TurnSolver::ApplyPlan(q,p,true); TurnSolver::ApplyPlan(r,lazy,true);
            for (int who : {0,1})
            { REQUIRE(q.players[who].library.size() == r.players[who].library.size());
              for (std::size_t j = 0; j < q.players[who].library.size(); ++j)
              { CHECK(q.players[who].library[j].m_number == r.players[who].library[j].m_number); } }
            if (p.actions[0].player_target == 0) { ++self; continue; }
            if (q.search_count > s.search_count) { ++opponent_shuffles; }
            else { opponent_orders.insert({q.players[1].library[0].m_number,q.players[1].library[1].m_number,q.players[1].library[2].m_number}); }
            CHECK(q.players[0].library[0].m_number == 601);
        }
        if (single && !bypass) { CHECK(self == 1); } else { CHECK(self >= 2); }
        CHECK(opponent_orders.size() == 6); CHECK(opponent_shuffles >= 1);
        CHECK_FALSE(g_look_target_opponent);
    }
}

TEST_CASE("Cantrips reorder experiment: shared owned hook preserves other kinds and human menus")
{
    CBArm saved;
    heurarm::t_arm[heurarm::WORLDFIRE_PONDER_RULE] = 1;
    heurarm::t_arm[heurarm::WORLDFIRE_PONDER_SINGLE] = 1;
    heurarm::t_arm[heurarm::NIV_CANTRIP_RULES] = 1;
    heurarm::t_arm[heurarm::NIV_PONDER_SINGLE] = 1;
    heurarm::t_arm[heurarm::DONATE_KEEP_BUCKETS] = 1;
    heurarm::t_arm[heurarm::DONATE_BUCKET_RESTRICT] = 1;
    WorldfireProvider wf; NivMizzetComboProvider niv; DonateProvider donate;
    const std::vector<Card> looked{CC("Island",601),CC("Ponder",602),CC("Lightning Bolt",603)};
    for (const DecisionProvider* provider : std::array<const DecisionProvider*,3>{&wf,&niv,&donate})
    {
        CAPTURE(provider->Name()); auto s = CBOnline(); s.m_provider = provider; s.stack_rules_observable = true;
        const auto choices = TopDispositionCandidates(s,looked,LookKind::Reorder,-1);
        CHECK(choices.size() == (HumanPlayActive() || DecisionUnpruned() ? 7 : 1));
        CHECK(TopDispositionCandidates(s,looked,LookKind::ReorderNoShuffle,-1).size() == 6);
        CHECK(TopDispositionCandidates(s,looked,LookKind::ExileThenReorder,-1).size() == 16);
    }
}


TEST_CASE("Cantrips reorder experiment: legacy Machinations is independent of the Ponder single rule")
{
    if (HumanPlayActive()) { return; }
    CBArm arm(true,true,false,true);
    auto s = CS(); s.stack_rules_observable = false; s.opponent_library_dealt = true;
    s.players[0].lands_played_this_turn = 1;
    for (int i = 0; i < 3; ++i) { CP(s,"Swamp",i+1); }
    CBHand(s,{"Dimir Machinations"});
    CL(s.players[0].library,{CC("Island",601),CC("Ponder",602),CC("Lightning Bolt",603)});
    CL(s.players[1].library,{CC("Forest",701),CC("Mountain",702),CC("Opt",703)});
    const auto plans = TurnSolver::EnumerateMainPlans(s,true);
    std::array<std::set<std::vector<int>>,2> remaining;
    for (const auto& p : plans)
    {
        if (p.actions.size() != 1 || p.actions[0].kind != Action::Kind::CastFromHand
            || p.actions[0].card_name != "Dimir Machinations") { continue; }
        auto q = s; TurnSolver::ApplyPlan(q,p,true);
        const int who = p.actions[0].player_target != 0 ? 1 : 0;
        std::vector<int> ids;
        for (const Card& c : q.players[who].library) { ids.push_back(c.m_number); }
        remaining[who].insert(ids);
    }
    CHECK(remaining[0].size() == 16); CHECK(remaining[1].size() == 16);
}



TEST_CASE("Cantrips reorder followup: blind Portent single uses the actual owner and restores context")
{
    struct RecordingProvider : CantripsProvider
    {
        mutable std::vector<std::array<int,3>> looks;
        TopDisposition TopDispositionPick(const GameState& s,const std::vector<Card>& cards,LookKind kind,int keep) const override
        {
            looks.push_back({cards.empty() ? -1 : cards.front().m_number,
                g_look_target_opponent ? 1 : 0,g_reorder_draw_after});
            return CantripsProvider::TopDispositionPick(s,cards,kind,keep);
        }
    };
    CBArm arm(true,true,false,true);
    const bool bypass = HumanPlayActive() || DecisionUnpruned();
    for (int controller : {0,1})
    for (bool opponent : {false,true})
    for (bool explicit_target : {false,true})
    for (bool outer_owner : {false,true})
    {
        RecordingProvider provider; auto s = CS(); s.active_player_index = controller;
        s.m_provider = &provider; s.stack_rules_observable = true; s.opponent_decked = true;
        const int who = opponent ? 1-controller : controller;
        CL(s.players[who].library,{CC("Island",601),CC("Ponder",602),CC("Guttersnipe",603)});
        CL(s.players[1-who].library,{CC("Forest",701),CC("Mountain",702),CC("Lightning Bolt",703)});
        StackEntry entry; entry.type = StackEntry::EntryType::Spell; entry.source = CC("Portent",900);
        entry.controller_index = controller; entry.player_target = opponent ? 1 : 0;
        if (explicit_target)
        { entry.player_target = opponent ? 0 : 1; Target t; t.type = Target::Type::Player; t.player_index = who; entry.targets.push_back(t); }
        ScopedLookOwner owner(outer_owner);
        const int saved_draw = g_reorder_draw_after; g_reorder_draw_after = 42;
        AIEngine ai; ai.SetSearchSettings(1,0);
        const int pick = MtgTestSeam::BlindChooseDrawSpell(ai,s,entry,CD("Portent"));
        CHECK(g_look_target_opponent == outer_owner); CHECK(g_reorder_draw_after == 42);
        if (!opponent && !bypass) { CHECK(pick == -1); CHECK(provider.looks.empty()); }
        else
        {
            CHECK(pick >= 0); CHECK(pick < 7); REQUIRE(!provider.looks.empty());
            CHECK(provider.looks[0][0] == 601); CHECK(provider.looks[0][1] == (opponent ? 1 : 0));
            CHECK(provider.looks[0][2] == 0);
        }
        CHECK(s.players[who].library[0].m_number == 601);
        CHECK(s.players[1-who].library[0].m_number == 701);
        g_reorder_draw_after = saved_draw;
    }
}

TEST_CASE("Cantrips reorder followup: retained second Guttersnipe enables the actual Probe kill")
{
    if (HumanPlayActive() || DecisionUnpruned()) { return; }
    CBArm arm(true,true,false,true); auto s = CBOnline();
    s.phase = Phase::PostCombatMain;
    CP(s,"Island",5); s.battlefield.back().tapped = true; // Ponder was already paid.
    s.players[0].life = 3; s.players[1].life = 4; // After the original Guttersnipe's Ponder trigger.
    CBHand(s,{"Gitaxian Probe"});
    CL(s.players[0].library,{CC("Guttersnipe",601),CC("Island",602),CC("Island",603),CC("Island",604)});
    CBStack(s,"Ponder"); const auto choices = CBResolutions(s); REQUIRE(choices.size() == 1);
    AIEngine ai; GameEngine game(ai);
    REQUIRE(ApplyUpkeepResponseStep(s,game,choices[0],false,UpkeepResponseScript::Control::PaymentOwned) != UpkeepResponseResult::Invalid);
    REQUIRE(s.players[0].hand.size() == 2); REQUIRE(s.players[0].hand[1].m_number == 601);
    CHECK(s.search_count == 0); CHECK(s.players[0].library.size() == 3);
    Action gutter; gutter.kind = Action::Kind::CastFromHand; gutter.card_name = "Guttersnipe";
    gutter.def = &CD("Guttersnipe"); gutter.hand_index = 1; gutter.cast_card_number = 601;
    gutter.cost = gutter.def->card.m_mana_cost;
    REQUIRE(ai.CastMainSpell(s,gutter,false)); MtgTestSeam::GeResolveStack(game,s);
    CHECK(s.players[1].life == 4); // Creature cast does not trigger the first Guttersnipe.
    Action probe; probe.kind = Action::Kind::CastFromHand; probe.card_name = "Gitaxian Probe";
    probe.def = &CD("Gitaxian Probe"); probe.hand_index = 0; probe.cast_card_number = 500;
    probe.cost = probe.def->card.m_mana_cost; probe.phyrexian_life = 2;
    REQUIRE(ai.CastMainSpell(s,probe,false)); CHECK(s.players[0].life == 1);
    MtgTestSeam::GeResolveStack(game,s); CHECK(OpponentHasLost(s)); CHECK_FALSE(SelfHasLostUnderModel(s));
    REQUIRE(s.stack.size() == 1); CHECK(s.stack.front().source.m_name == "Gitaxian Probe");
}

TEST_CASE("Cantrips reorder followup: legacy unpruned overrides an enabled Niv single or pair")
{
    if (HumanPlayActive()) { return; }
    CBArm saved; NivMizzetComboProvider provider;
    heurarm::t_arm[heurarm::NIV_CANTRIP_RULES] = 1;
    heurarm::t_arm[heurarm::NIV_PONDER_KEEP_SHUFFLE] = 1;
    for (bool single : {false,true})
    {
        heurarm::t_arm[heurarm::NIV_PONDER_SINGLE] = single;
        auto s = CS(); s.m_provider = &provider; s.stack_rules_observable = false;
        s.players[0].lands_played_this_turn = 1;
        for (int i = 0; i < 3; ++i) { CP(s,"Island",i+1); }
        // Leave only Ponder's U available. ApplyPlan may otherwise continue
        // casting a newly drawn cantrip, which is a different observation.
        s.battlefield[0].tapped = s.battlefield[1].tapped = true;
        CBHand(s,{"Ponder"});
        CL(s.players[0].library,{CC("Island",601),CC("Ponder",602),CC("Lightning Bolt",603),CC("Opt",604)});
        std::set<std::vector<int>> results;
        for (const auto& p : TurnSolver::EnumerateMainPlans(s,true))
        {
            if (p.actions.size() != 1 || p.actions[0].kind != Action::Kind::CastFromHand || p.actions[0].card_name != "Ponder") { continue; }
            auto q = s; TurnSolver::ApplyPlan(q,p,true);
            CHECK(q.spells_cast_this_turn == 1);
            REQUIRE(q.players[0].hand.size() == 1); REQUIRE(q.players[0].library.size() == 3);
            std::vector<int> ids{q.players[0].hand[0].m_number};
            for (const Card& c : q.players[0].library) { ids.push_back(c.m_number); }
            // Include shuffle identity even if its physical permutation happens to duplicate a keep.
            ids.push_back(q.search_count > s.search_count ? 1 : 0); results.insert(ids);
        }
        CHECK(results.size() == (DecisionUnpruned() ? 7 : single ? 1 : 2));
    }
}


TEST_CASE("Cantrips response safety: Opt above paid Brainstorm reaches a Bolt that resolving first cannot")
{
    const NoResponsePrune unpruned_host;   // exercises the owned host's response windows
    if (HumanPlayActive()) { return; } // This fixture executes autonomous paid announcements.
    using Kind = UpkeepResponseChoice::Kind;
    const auto control = UpkeepResponseScript::Control::PaymentOwned;
    struct Line { GameState state; UpkeepResponseScript script; };
    auto step = [&](Line line,const UpkeepResponseChoice& choice)
    {
        AIEngine ai; GameEngine game(ai);
        line.script.control = control; line.script.choices.push_back(choice);
        REQUIRE(ApplyUpkeepResponseStep(line.state,game,choice,true,control) != UpkeepResponseResult::Invalid);
        return line;
    };
    auto announce = [&](const Line& line,const char* name)
    {
        const auto menu = CollectUpkeepResponses(line.state,control);
        const auto it = std::find_if(menu.begin(),menu.end(),[&](const auto& c)
        { return c.kind == Kind::Spell && c.action.card_name == name; });
        REQUIRE(it != menu.end()); return step(line,*it);
    };
    std::function<std::vector<Line>(const Line&)> resolve_all;
    resolve_all = [&](const Line& line)
    {
        if (line.state.stack.empty()) { return std::vector<Line>{line}; }
        REQUIRE(line.state.stack.size() <= 2);
        std::vector<Line> out;
        for (const auto& choice : CollectUpkeepResponses(line.state,control))
        {
            if (choice.kind != Kind::SpellResolve && choice.kind != Kind::Pass) { continue; }
            const auto resolved = resolve_all(step(line,choice));
            out.insert(out.end(),resolved.begin(),resolved.end());
        }
        REQUIRE(!out.empty()); return out;
    };
    auto has_bolt = [](const GameState& s)
    { const auto& h=s.players[s.active_player_index].hand;
      return std::any_of(h.begin(),h.end(),[](const Card& c) { return c.m_number == 604; }); };
    for (int controller : {0,1})
    for (bool prune : {false,true})
    {
        CAPTURE(controller); CAPTURE(prune); CBArm arm(prune,prune,prune,prune);
        auto initial = CS(); initial.active_player_index = controller;
        initial.stack_rules_observable = true; initial.players[controller].lands_played_this_turn = 1;
        initial.players[1-controller].life = 3;
        CP(initial,"Island",1,controller); CP(initial,"Island",2,controller); CP(initial,"Mountain",3,controller);
        initial.players[controller].hand={CC("Brainstorm",50),CC("Opt",51)};
        auto& lib=initial.players[controller].library;
        CL(lib,{CC("Island",601),CC("Island",602),CC("Island",603),CC("Lightning Bolt",604),CC("Island",605)});
        for (int i=0;i<15;++i) { lib.push_back(CC("Island",700+i)); }
        Line start; start.state=initial; start.script.control=control;
        auto pending=announce(start,"Brainstorm");
        REQUIRE(pending.state.stack.size()==1); CHECK(pending.state.stack.back().source.m_name=="Brainstorm");
        REQUIRE(pending.state.players[controller].hand.size()==1);
        CHECK(pending.state.players[controller].hand[0].m_number==51);
        CHECK(std::count_if(pending.state.battlefield.begin(),pending.state.battlefield.end(),
            [](const Permanent& p) { return p.tapped; })==1);
        CHECK_FALSE(pending.state.battlefield[2].tapped);
        const auto committed=pending.state; pending.script.choices.clear();
        int wins=0;
        for (auto line : resolve_all(announce(pending,"Opt")))
        {
            CHECK_FALSE(SelfHasLostUnderModel(line.state));
            if (!has_bolt(line.state)) { continue; }
            CHECK(line.state.players[controller].library.size()==18);
            line=announce(line,"Lightning Bolt");
            for (auto won : resolve_all(line))
            {
                CHECK(OpponentHasLost(won.state)); CHECK_FALSE(SelfHasLostUnderModel(won.state)); ++wins;
                // The searched-plan apply host must replay the same committed prefix.
                TurnSolver::Plan plan; plan.main_preparation=std::make_shared<const UpkeepResponseScript>(won.script);
                auto replay=committed; REQUIRE(TurnSolver::ApplyMainPreparation(replay,plan,true));
                CHECK(TurnSolver::SimKeyDigestForTest(replay)==TurnSolver::SimKeyDigestForTest(won.state));
            }
        }
        CHECK(wins>0);
        int delayed_opt=0;
        for (const auto& after_brainstorm : resolve_all(pending))
        {
            CHECK_FALSE(has_bolt(after_brainstorm.state));
            const auto menu=CollectUpkeepResponses(after_brainstorm.state,control);
            const auto opt=std::find_if(menu.begin(),menu.end(),[](const auto& c)
            { return c.kind==Kind::Spell && c.action.card_name=="Opt"; });
            if (opt==menu.end()) { continue; }
            for (const auto& after_opt : resolve_all(step(after_brainstorm,*opt)))
            {
                ++delayed_opt; CHECK_FALSE(has_bolt(after_opt.state));
                CHECK_FALSE(OpponentHasLost(after_opt.state)); CHECK_FALSE(SelfHasLostUnderModel(after_opt.state));
                CHECK(std::any_of(after_opt.state.players[controller].library.begin(),after_opt.state.players[controller].library.end(),
                    [](const Card& c) { return c.m_number==604; }));
            }
        }
        CHECK(delayed_opt>0);
    }
}

// PREPARED ONLY: append to test/unit/test_cantrips.cpp after frozen93 validation.
// No execution or claim of an observed engine failure until compiled/qualified.
TEST_CASE("Cantrips buckets: a Bolt pair must fit the actual one-card Brainstorm retention")
{
    const NoResponsePrune unpruned_host;   // exercises the owned host's response windows
    if (HumanPlayActive() || DecisionUnpruned()) { return; }
    using Kind = UpkeepResponseChoice::Kind;
    const auto control = UpkeepResponseScript::Control::PaymentOwned;
    struct Line { GameState state; UpkeepResponseScript script; };
    auto step = [&](Line line,const UpkeepResponseChoice& choice)
    {
        AIEngine ai; GameEngine game(ai);
        line.script.control = control; line.script.choices.push_back(choice);
        REQUIRE(ApplyUpkeepResponseStep(line.state,game,choice,true,control) != UpkeepResponseResult::Invalid);
        return line;
    };
    auto announce = [&](const Line& line,const char* name)
    {
        const auto menu=CollectUpkeepResponses(line.state,control);
        const auto it=std::find_if(menu.begin(),menu.end(),[&](const auto& c)
        { return c.kind==Kind::Spell && c.action.card_name==name; });
        REQUIRE(it!=menu.end()); return step(line,*it);
    };
    std::function<std::vector<Line>(const Line&)> resolutions;
    resolutions = [&](const Line& line)
    {
        if (line.state.stack.empty() || OpponentHasLost(line.state)) { return std::vector<Line>{line}; }
        REQUIRE(line.script.choices.size()<16);
        std::vector<Line> out;
        for (const auto& c : CollectUpkeepResponses(line.state,control))
        {
            if (c.kind!=Kind::Pass && c.kind!=Kind::SpellResolve) { continue; }
            auto children=resolutions(step(line,c));
            out.insert(out.end(),children.begin(),children.end());
        }
        REQUIRE(!out.empty()); return out;
    };
    for (int controller : {0,1})
    for (bool prune : {false,true})
    {
        CAPTURE(controller); CAPTURE(prune); CBArm arm(true,prune,false,false);
        auto initial=CS(); initial.active_player_index=controller; initial.phase=Phase::PostCombatMain;
        initial.stack_rules_observable=true;
        initial.players[controller].lands_played_this_turn=1;
        initial.players[1-controller].life=8;
        CP(initial,"Guttersnipe",1,controller); initial.battlefield.back().tapped=true;
        CP(initial,"Island",2,controller); CP(initial,"Island",3,controller); CP(initial,"Mountain",4,controller);
        initial.players[controller].hand={CC("Brainstorm",50)};
        auto& lib=initial.players[controller].library;
        CL(lib,{CC("Lightning Bolt",601),CC("Lightning Bolt",602),CC("Opt",603)});
        for (int i=0;i<20;++i) { lib.push_back(CC("Island",700+i)); }
        Line start; start.state=initial; start.script.control=control;
        auto announced=announce(start,"Brainstorm");
        REQUIRE(announced.state.players[controller].hand.empty());
        CHECK(std::count_if(announced.state.battlefield.begin(),announced.state.battlefield.end(),
            [](const Permanent& p) { return p.card.IsLand() && p.tapped; })==1);
        CHECK_FALSE(announced.state.battlefield.back().tapped);
        CHECK(initial.battlefield.front().tapped); // Already attacked: no combat rescue in main2.
        REQUIRE(announced.state.stack.size()==2);
        CHECK(announced.state.stack.front().source.m_name=="Brainstorm");
        CHECK(announced.state.stack.back().trigger_kind==StackEntry::TriggerKind::InstantSorceryDamageEachOpponent);
        const auto trigger_menu=CollectUpkeepResponses(announced.state,control);
        const auto trigger_pass=std::find_if(trigger_menu.begin(),trigger_menu.end(),[](const auto& c)
        { return c.kind==Kind::Pass; });
        REQUIRE(trigger_pass!=trigger_menu.end()); announced=step(announced,*trigger_pass);
        REQUIRE(announced.state.stack.size()==1);
        CHECK(announced.state.stack.back().source.m_name=="Brainstorm");
        CHECK(announced.state.players[1-controller].life==6);
        const auto putbacks=CBResolutions(announced.state);
        CHECK(putbacks.size()==(prune ? 1 : 3));
        int bolt_retained=0,opt_retained=0,wins=0;
        for (const auto& after : resolutions(announced))
        {
            CHECK(after.state.players[1-controller].life==6);
            REQUIRE(after.state.players[controller].hand.size()==1);
            CHECK_FALSE(SelfHasLostUnderModel(after.state));
            const auto name=after.state.players[controller].hand.front().m_name;
            if (name=="Lightning Bolt")
            {
                ++bolt_retained;
                for (const auto& paid_bolt : resolutions(announce(after,"Lightning Bolt")))
                {
                    CHECK(paid_bolt.state.players[1-controller].life==1);
                    CHECK_FALSE(OpponentHasLost(paid_bolt.state));
                    CHECK(paid_bolt.state.players[controller].hand.empty());
                }
            }
            else
            {
                REQUIRE(name=="Opt"); ++opt_retained;
                for (const auto& after_opt : resolutions(announce(after,"Opt")))
                {
                    CHECK(after_opt.state.players[1-controller].life==4);
                    REQUIRE(after_opt.state.players[controller].hand.size()==1);
                    CHECK(after_opt.state.players[controller].hand.front().m_name=="Lightning Bolt");
                    for (const auto& won : resolutions(announce(after_opt,"Lightning Bolt")))
                    {
                        CHECK(OpponentHasLost(won.state)); CHECK_FALSE(SelfHasLostUnderModel(won.state)); ++wins;
                        auto replay=initial; TurnSolver::Plan p;
                        p.main_preparation=std::make_shared<const UpkeepResponseScript>(won.script);
                        REQUIRE(TurnSolver::ApplyMainPreparation(replay,p,false));
                        CHECK(TurnSolver::SimKeyDigestForTest(replay)==TurnSolver::SimKeyDigestForTest(won.state));
                    }
                }
            }
        }
        CHECK(wins>0); // Expected to expose the unexecuted current prune hypothesis.
        CHECK(opt_retained>0);
        if (!prune) { CHECK(bolt_retained>0); }
    }
}

TEST_CASE("Cantrips buckets: a retained Bolt package also needs current red mana")
{
    const NoResponsePrune unpruned_host;   // exercises the owned host's response windows
    if (HumanPlayActive() || DecisionUnpruned()) { return; }
    using Kind = UpkeepResponseChoice::Kind;
    const auto control = UpkeepResponseScript::Control::PaymentOwned;
    struct Line { GameState state; UpkeepResponseScript script; };
    auto step = [&](Line line,const UpkeepResponseChoice& choice)
    {
        AIEngine ai; GameEngine game(ai);
        line.script.control = control; line.script.choices.push_back(choice);
        REQUIRE(ApplyUpkeepResponseStep(line.state,game,choice,true,control) != UpkeepResponseResult::Invalid);
        return line;
    };
    auto announce = [&](const Line& line,const char* name)
    {
        const auto menu=CollectUpkeepResponses(line.state,control);
        const auto it=std::find_if(menu.begin(),menu.end(),[&](const auto& c)
        { return c.kind==Kind::Spell && c.action.card_name==name; });
        REQUIRE(it!=menu.end()); return step(line,*it);
    };
    std::function<std::vector<Line>(const Line&)> resolutions;
    resolutions = [&](const Line& line)
    {
        if (line.state.stack.empty() || OpponentHasLost(line.state)) { return std::vector<Line>{line}; }
        REQUIRE(line.script.choices.size()<16);
        std::vector<Line> out;
        for (const auto& c : CollectUpkeepResponses(line.state,control))
        {
            if (c.kind!=Kind::Pass && c.kind!=Kind::SpellResolve) { continue; }
            auto children=resolutions(step(line,c));
            out.insert(out.end(),children.begin(),children.end());
        }
        REQUIRE(!out.empty()); return out;
    };
    for (int controller : {0,1})
    for (bool prune : {false,true})
    for (int retained_capacity : {1,2})
    {
        CAPTURE(controller); CAPTURE(prune); CAPTURE(retained_capacity); CBArm arm(true,prune,false,false);
        auto initial=CS(); initial.active_player_index=controller; initial.phase=Phase::PostCombatMain;
        initial.stack_rules_observable=true;
        initial.players[controller].lands_played_this_turn=1;
        initial.players[1-controller].life=8;
        CP(initial,"Guttersnipe",1,controller); initial.battlefield.back().tapped=true;
        CP(initial,"Island",2,controller); CP(initial,"Island",3,controller); CP(initial,"Mountain",4,controller);
        initial.players[controller].hand={CC("Brainstorm",50)};
        if (retained_capacity==2) { initial.players[controller].hand.push_back(CC("Guttersnipe",51)); }
        auto& lib=initial.players[controller].library;
        CL(lib,{CC("Lightning Bolt",601),CC("Lightning Bolt",602),CC("Opt",603)});
        for (int i=0;i<20;++i) { lib.push_back(CC("Island",700+i)); }
        Line start; start.state=initial; start.script.control=control;
        auto announced=announce(start,"Brainstorm");
        REQUIRE(announced.state.players[controller].hand.size()==static_cast<std::size_t>(retained_capacity-1));
        CHECK(std::count_if(announced.state.battlefield.begin(),announced.state.battlefield.end(),
            [](const Permanent& p) { return p.card.IsLand() && p.tapped; })==1);
        CHECK_FALSE(announced.state.battlefield.back().tapped);
        CHECK(initial.battlefield.front().tapped); // Already attacked: no combat rescue in main2.
        REQUIRE(announced.state.stack.size()==2);
        CHECK(announced.state.stack.front().source.m_name=="Brainstorm");
        CHECK(announced.state.stack.back().trigger_kind==StackEntry::TriggerKind::InstantSorceryDamageEachOpponent);
        const auto trigger_menu=CollectUpkeepResponses(announced.state,control);
        const auto trigger_pass=std::find_if(trigger_menu.begin(),trigger_menu.end(),[](const auto& c)
        { return c.kind==Kind::Pass; });
        REQUIRE(trigger_pass!=trigger_menu.end()); announced=step(announced,*trigger_pass);
        REQUIRE(announced.state.stack.size()==1);
        CHECK(announced.state.stack.back().source.m_name=="Brainstorm");
        CHECK(announced.state.players[1-controller].life==6);
        const auto putbacks=CBResolutions(announced.state);
        CHECK(putbacks.size()==static_cast<std::size_t>(prune ? 1 : retained_capacity==1 ? 3 : 7));
        int bolt_retained=0,opt_retained=0,wins=0;
        for (const auto& after : resolutions(announced))
        {
            CHECK(after.state.players[1-controller].life==6);
            REQUIRE(after.state.players[controller].hand.size()==static_cast<std::size_t>(retained_capacity));
            CHECK_FALSE(SelfHasLostUnderModel(after.state));
            const auto& kept=after.state.players[controller].hand;
            const bool kept_opt=std::any_of(kept.begin(),kept.end(),[](const Card& c) { return c.m_name=="Opt"; });
            if (!kept_opt)
            {
                ++bolt_retained;
                for (const auto& paid_bolt : resolutions(announce(after,"Lightning Bolt")))
                {
                    CHECK(paid_bolt.state.players[1-controller].life==1);
                    CHECK_FALSE(OpponentHasLost(paid_bolt.state));
                    CHECK_FALSE(std::any_of(paid_bolt.state.players[controller].hand.begin(),paid_bolt.state.players[controller].hand.end(),
                        [](const Card& c) { return c.m_name=="Opt"; }));
                    const auto no_red=CollectUpkeepResponses(paid_bolt.state,control);
                    // Collection can offer an unpaid announcement; the live
                    // payer rejects it. Check payment, not menu omission.
                    CHECK_FALSE(LineBillPayableFor(paid_bolt.state,
                        EffectiveSpellCost(CD("Lightning Bolt"),paid_bolt.state),false));
                    for (const auto& candidate : no_red)
                    {
                        if (candidate.kind!=Kind::Spell || candidate.action.card_name!="Lightning Bolt") { continue; }
                        auto unpaid=paid_bolt.state; AIEngine ai; GameEngine game(ai);
                        CHECK(ApplyUpkeepResponseStep(unpaid,game,candidate,true,control)==UpkeepResponseResult::Invalid);
                    }
                }
            }
            else
            {
                ++opt_retained;
                for (const auto& after_opt : resolutions(announce(after,"Opt")))
                {
                    CHECK(after_opt.state.players[1-controller].life==4);
                    REQUIRE(after_opt.state.players[controller].hand.size()==static_cast<std::size_t>(retained_capacity));
                    CHECK(std::any_of(after_opt.state.players[controller].hand.begin(),after_opt.state.players[controller].hand.end(),
                        [](const Card& c) { return c.m_name=="Lightning Bolt"; }));
                    for (const auto& won : resolutions(announce(after_opt,"Lightning Bolt")))
                    {
                        CHECK(OpponentHasLost(won.state)); CHECK_FALSE(SelfHasLostUnderModel(won.state)); ++wins;
                        auto replay=initial; TurnSolver::Plan p;
                        p.main_preparation=std::make_shared<const UpkeepResponseScript>(won.script);
                        REQUIRE(TurnSolver::ApplyMainPreparation(replay,p,false));
                        CHECK(TurnSolver::SimKeyDigestForTest(replay)==TurnSolver::SimKeyDigestForTest(won.state));
                    }
                }
            }
        }
        CHECK(wins>0); // Expected to expose the unexecuted current prune hypothesis.
        CHECK(opt_retained>0);
        if (!prune) { CHECK(bolt_retained>0); }
    }
}

TEST_CASE("Cantrips buckets: two retained and jointly payable Bolts execute the same-turn kill")
{
    const NoResponsePrune unpruned_host;   // exercises the owned host's response windows
    if (HumanPlayActive() || DecisionUnpruned()) { return; }
    using Kind=UpkeepResponseChoice::Kind;
    const auto control=UpkeepResponseScript::Control::PaymentOwned;
    for (int controller : {0,1})
    {
        CAPTURE(controller); CBArm arm(true,true,false,false);
        auto initial=CS(); initial.active_player_index=controller;
        initial.phase=Phase::PostCombatMain; initial.stack_rules_observable=true;
        initial.players[controller].lands_played_this_turn=1;
        initial.players[1-controller].life=8;
        CP(initial,"Guttersnipe",1,controller); initial.battlefield.back().tapped=true;
        CP(initial,"Island",2,controller); CP(initial,"Island",3,controller);
        CP(initial,"Mountain",4,controller); CP(initial,"Mountain",5,controller);
        initial.players[controller].hand={CC("Brainstorm",50),CC("Guttersnipe",51)};
        CL(initial.players[controller].library,
            {CC("Lightning Bolt",601),CC("Lightning Bolt",602),CC("Opt",603),CC("Island",604)});
        auto state=initial; UpkeepResponseScript script; script.control=control;
        auto apply=[&](const UpkeepResponseChoice& choice)
        {
            script.choices.push_back(choice); AIEngine ai; GameEngine game(ai);
            REQUIRE(ApplyUpkeepResponseStep(state,game,choice,true,control)!=UpkeepResponseResult::Invalid);
        };
        auto announce=[&](const char* name)
        {
            const auto menu=CollectUpkeepResponses(state,control);
            const auto it=std::find_if(menu.begin(),menu.end(),[&](const auto& c)
            { return c.kind==Kind::Spell && c.action.card_name==name; });
            REQUIRE(it!=menu.end()); apply(*it);
        };
        auto resolve=[&]()
        {
            while (!state.stack.empty() && !OpponentHasLost(state))
            {
                REQUIRE(script.choices.size()<16);
                const auto menu=CollectUpkeepResponses(state,control);
                const auto it=std::find_if(menu.begin(),menu.end(),[](const auto& c)
                { return c.kind==Kind::Pass || c.kind==Kind::SpellResolve; });
                REQUIRE(it!=menu.end()); apply(*it);
            }
        };
        announce("Brainstorm"); resolve();
        CHECK(state.players[1-controller].life==6);
        REQUIRE(state.players[controller].hand.size()==2);
        CHECK(std::all_of(state.players[controller].hand.begin(),state.players[controller].hand.end(),
            [](const Card& c) { return c.m_name=="Lightning Bolt"; }));
        const auto one=EffectiveSpellCost(CD("Lightning Bolt"),state);
        CHECK(LineBillPayableFor(state,AddManaCosts(one,one),false));
        announce("Lightning Bolt"); resolve();
        CHECK(state.players[1-controller].life==1);
        CHECK_FALSE(OpponentHasLost(state));
        CHECK(state.players[controller].hand.size()==1);
        CHECK(LineBillPayableFor(state,EffectiveSpellCost(CD("Lightning Bolt"),state),false));
        announce("Lightning Bolt"); resolve();
        CHECK(OpponentHasLost(state)); CHECK_FALSE(SelfHasLostUnderModel(state));
        auto replay=initial; TurnSolver::Plan plan;
        plan.main_preparation=std::make_shared<const UpkeepResponseScript>(script);
        REQUIRE(TurnSolver::ApplyMainPreparation(replay,plan,false));
        CHECK(TurnSolver::SimKeyDigestForTest(replay)==TurnSolver::SimKeyDigestForTest(state));
    }
}

TEST_CASE("Cantrips buckets: Sleight values fixed Bolt companions against their whole current bill")
{
    const NoResponsePrune unpruned_host;   // exercises the owned host's response windows
    if (HumanPlayActive() || DecisionUnpruned()) { return; }
    using Kind=UpkeepResponseChoice::Kind;
    const auto control=UpkeepResponseScript::Control::PaymentOwned;
    struct Line { GameState state; UpkeepResponseScript script; };
    auto step=[&](Line line,const UpkeepResponseChoice& choice)
    {
        line.script.control=control; line.script.choices.push_back(choice);
        AIEngine ai; GameEngine game(ai);
        REQUIRE(ApplyUpkeepResponseStep(line.state,game,choice,true,control)!=UpkeepResponseResult::Invalid);
        return line;
    };
    auto announce=[&](const Line& line,const char* name)
    {
        const auto menu=CollectUpkeepResponses(line.state,control);
        const auto it=std::find_if(menu.begin(),menu.end(),[&](const auto& c)
        { return c.kind==Kind::Spell && c.action.card_name==name; });
        REQUIRE(it!=menu.end()); return step(line,*it);
    };
    std::function<std::vector<Line>(const Line&)> resolutions;
    resolutions=[&](const Line& line)
    {
        if (line.state.stack.empty() || OpponentHasLost(line.state)) { return std::vector<Line>{line}; }
        REQUIRE(line.script.choices.size()<32);
        std::vector<Line> out;
        for (const auto& choice : CollectUpkeepResponses(line.state,control))
        {
            if (choice.kind!=Kind::Pass && choice.kind!=Kind::SpellResolve) { continue; }
            auto children=resolutions(step(line,choice));
            out.insert(out.end(),children.begin(),children.end());
        }
        REQUIRE(!out.empty()); return out;
    };
    for (int controller : {0,1})
    for (bool prune : {false,true})
    for (int fixed : {1,3})
    for (bool whole_bill_funded : {false,true})
    {
        CAPTURE(controller); CAPTURE(prune); CAPTURE(fixed); CAPTURE(whole_bill_funded);
        CBArm arm(true,prune,false,false);
        auto initial=CS(); initial.active_player_index=controller;
        initial.phase=Phase::PostCombatMain; initial.stack_rules_observable=true;
        initial.players[controller].lands_played_this_turn=1;
        initial.players[1-controller].life=5*fixed+3;
        CP(initial,"Guttersnipe",1,controller); initial.battlefield.back().tapped=true;
        CP(initial,"Island",2,controller); CP(initial,"Island",3,controller);
        for (int i=0;i<fixed+static_cast<int>(whole_bill_funded);++i) { CP(initial,"Mountain",10+i,controller); }
        auto& hand=initial.players[controller].hand; hand={CC("Sleight of Hand",50)};
        for (int i=0;i<fixed;++i) { hand.push_back(CC("Lightning Bolt",100+i)); }
        auto& lib=initial.players[controller].library;
        CL(lib,{CC("Lightning Bolt",601),CC("Opt",602)});
        for (int i=0;i<20;++i) { lib.push_back(CC("Island",700+i)); }
        // Sleight is a sorcery: announce through the ordinary main host,
        // then use the owned priority script for its actual live resolution.
        Action sleight; sleight.kind=Action::Kind::CastFromHand;
        sleight.card_name="Sleight of Hand"; sleight.def=&CD("Sleight of Hand");
        sleight.cost=sleight.def->card.m_mana_cost; sleight.hand_index=0; sleight.cast_card_number=50;
        Line announced; announced.state=initial; announced.script.control=control;
        AIEngine main_caster; REQUIRE(main_caster.CastMainSpell(announced.state,sleight,false));
        REQUIRE(announced.state.stack.size()==2);
        CHECK(announced.state.stack.front().source.m_name=="Sleight of Hand");
        CHECK(std::count_if(announced.state.battlefield.begin(),announced.state.battlefield.end(),
            [](const Permanent& p) { return p.card.IsLand() && p.tapped; })==1);
        REQUIRE(announced.state.players[controller].hand.size()==static_cast<std::size_t>(fixed));
        const auto menu=CollectUpkeepResponses(announced.state,control);
        const auto pass=std::find_if(menu.begin(),menu.end(),[](const auto& c) { return c.kind==Kind::Pass; });
        REQUIRE(pass!=menu.end()); announced=step(announced,*pass);
        CHECK(announced.state.players[1-controller].life==5*fixed+1);
        CHECK(CBResolutions(announced.state).size()==static_cast<std::size_t>(prune ? 1 : 2));
        int wins=0,kept_opt=0,kept_new_bolt=0;
        for (auto line : resolutions(announced))
        {
            REQUIRE(line.state.players[controller].hand.size()==static_cast<std::size_t>(fixed+1));
            const bool opt=std::any_of(line.state.players[controller].hand.begin(),line.state.players[controller].hand.end(),
                [](const Card& c) { return c.m_name=="Opt"; });
            kept_opt+=opt; kept_new_bolt+=!opt;
            auto live=opt ? resolutions(announce(line,"Opt")) : std::vector<Line>{line};
            for (auto branch : live)
            {
                const int bolts=fixed+(!opt ? 1 : 0);
                for (int n=0;n<bolts && !OpponentHasLost(branch.state);++n)
                {
                    const auto bill=EffectiveSpellCost(CD("Lightning Bolt"),branch.state);
                    if (!LineBillPayableFor(branch.state,bill,false)) { break; }
                    auto paid=resolutions(announce(branch,"Lightning Bolt"));
                    REQUIRE(paid.size()==1); branch=paid.front();
                }
                if (OpponentHasLost(branch.state))
                {
                    ++wins; CHECK_FALSE(SelfHasLostUnderModel(branch.state));
                    auto replay=initial; AIEngine replay_caster;
                    REQUIRE(replay_caster.CastMainSpell(replay,sleight,false));
                    TurnSolver::Plan plan;
                    plan.main_preparation=std::make_shared<const UpkeepResponseScript>(branch.script);
                    REQUIRE(TurnSolver::ApplyMainPreparation(replay,plan,false));
                    CHECK(TurnSolver::SimKeyDigestForTest(replay)==TurnSolver::SimKeyDigestForTest(branch.state));
                }
                else
                {
                    CHECK_FALSE(opt); CHECK_FALSE(whole_bill_funded);
                    CHECK(branch.state.players[1-controller].life==1);
                }
            }
        }
        CHECK(wins>0);
        if (prune)
        {
            CHECK(kept_opt==static_cast<int>(!whole_bill_funded));
            CHECK(kept_new_bolt==static_cast<int>(whole_bill_funded));
        }
        else { CHECK(kept_opt>0); CHECK(kept_new_bolt>0); }
    }
}

TEST_CASE("Cantrips buckets: paid Sleight retains next-turn Manamorphose only after current mana is exhausted")
{
    const NoResponsePrune unpruned_host;   // exercises the owned host's response windows
    if (HumanPlayActive() || DecisionUnpruned()) { return; }
    using Kind=UpkeepResponseChoice::Kind;
    const auto control=UpkeepResponseScript::Control::PaymentOwned;
    struct Line { GameState state; UpkeepResponseScript script; };
    auto step=[&](Line line,const UpkeepResponseChoice& choice)
    {
        line.script.control=control; line.script.choices.push_back(choice);
        AIEngine ai; GameEngine game(ai);
        REQUIRE(ApplyUpkeepResponseStep(line.state,game,choice,true,control)!=UpkeepResponseResult::Invalid);
        return line;
    };
    std::function<std::vector<Line>(const Line&)> resolutions;
    resolutions=[&](const Line& line)
    {
        if (line.state.stack.empty() || OpponentHasLost(line.state)) { return std::vector<Line>{line}; }
        REQUIRE(line.script.choices.size()<24);
        std::vector<Line> out;
        for (const auto& choice : CollectUpkeepResponses(line.state,control))
        {
            if (choice.kind!=Kind::Pass && choice.kind!=Kind::SpellResolve) { continue; }
            auto children=resolutions(step(line,choice)); out.insert(out.end(),children.begin(),children.end());
        }
        REQUIRE(!out.empty()); return out;
    };
    struct RestoreSetup { gamesetup::Setup old=gamesetup::t_setup; ~RestoreSetup() { gamesetup::t_setup=old; } } restore;
    for (int heads : {1,2})
    for (int pattern : {0,5})
    for (const char* third : {"Steam Vents","Cascade Bluffs","Izzet Boilerworks"})
    for (int controller : {0,1})
    for (bool prune : {false,true})
    for (bool last_blue : {false,true})
    {
        CAPTURE(heads); CAPTURE(pattern); CAPTURE(third);
        CAPTURE(controller); CAPTURE(prune); CAPTURE(last_blue);
        gamesetup::t_setup.opponent_heads=heads; gamesetup::t_setup.starting_life=heads==2 ? 30 : 20;
        CBArm arm(true,prune,false,false);
        auto initial=CS(); initial.turn_number=5; initial.active_player_index=controller;
        initial.phase=Phase::PostCombatMain; initial.stack_rules_observable=true;
        initial.players[controller].lands_played_this_turn=1;
        initial.players[controller].life=gamesetup::StartingLife();
        initial.players[1-controller].life=last_blue ? 4*heads : 10;
        CP(initial,"Fiery Inscription",1,controller);
        CP(initial,"Island",2,controller); initial.battlefield.back().tapped=!last_blue;
        CP(initial,"Island",3,controller);
        CP(initial,third,4,controller); initial.battlefield.back().tapped=true;
        CBGeneratedPassiveSpawns(initial,pattern);
        initial.players[controller].hand={CC("Sleight of Hand",50)};
        auto& lib=initial.players[controller].library;
        CL(lib,{CC("Manamorphose",601),CC("Opt",602),CC("Opt",603),CC("Opt",604),CC("Opt",605),
            CC("Fiery Inscription",606),CC("Fiery Inscription",607),CC("Fiery Inscription",608),
            CC("Talrand, Sky Summoner",609)});
        for (int i=0;i<20;++i) { lib.push_back(CC("Island",700+i)); }
        Action sleight; sleight.kind=Action::Kind::CastFromHand;
        sleight.card_name="Sleight of Hand"; sleight.def=&CD("Sleight of Hand");
        sleight.cost=sleight.def->card.m_mana_cost; sleight.hand_index=0; sleight.cast_card_number=50;
        Line pending; pending.state=initial; pending.script.control=control;
        AIEngine caster; REQUIRE(caster.CastMainSpell(pending.state,sleight,false));
        REQUIRE(pending.state.stack.size()==2);
        ManaCost one; one.generic=1;
        CHECK(LineBillPayableFor(pending.state,one,false)==last_blue);
        CHECK_FALSE(LineBillPayableFor(pending.state,EffectiveSpellCost(CD("Manamorphose"),pending.state),false));
        int kept_mm=0,kept_opt=0,wins=0;
        for (auto line : resolutions(pending))
        {
            REQUIRE(line.state.players[controller].hand.size()==1);
            const bool mm=line.state.players[controller].hand.front().m_name=="Manamorphose";
            kept_mm+=mm; kept_opt+=!mm;
            auto replay=initial; AIEngine replay_caster;
            REQUIRE(replay_caster.CastMainSpell(replay,sleight,false));
            auto closed_script=line.script;
            const auto close_menu=CollectUpkeepResponses(line.state,control);
            const auto close=std::find_if(close_menu.begin(),close_menu.end(),[](const auto& c) { return c.kind==Kind::Pass; });
            REQUIRE(close!=close_menu.end()); closed_script.choices.push_back(*close);
            TurnSolver::Plan plan; plan.main_preparation=std::make_shared<const UpkeepResponseScript>(closed_script);
            REQUIRE(TurnSolver::ApplyMainPreparation(replay,plan,false));
            CHECK(TurnSolver::SimKeyDigestForTest(replay)==TurnSolver::SimKeyDigestForTest(line.state));
            if (last_blue && !mm)
            {
                const auto menu=CollectUpkeepResponses(line.state,control);
                const auto opt=std::find_if(menu.begin(),menu.end(),[](const auto& c)
                    { return c.kind==Kind::Spell && c.action.card_name=="Opt"; });
                REQUIRE(opt!=menu.end());
                for (const auto& terminal : resolutions(step(line,*opt)))
                {
                    CHECK(OpponentHasLost(terminal.state)); ++wins;
                    auto terminal_replay=initial; AIEngine terminal_caster;
                    REQUIRE(terminal_caster.CastMainSpell(terminal_replay,sleight,false));
                    TurnSolver::Plan terminal_plan;
                    terminal_plan.main_preparation=std::make_shared<const UpkeepResponseScript>(terminal.script);
                    REQUIRE(TurnSolver::ApplyMainPreparation(terminal_replay,terminal_plan,false));
                    CHECK(TurnSolver::SimKeyDigestForTest(terminal_replay)==TurnSolver::SimKeyDigestForTest(terminal.state));
                }
            }
            if (!last_blue && mm)
            {
                // Use the actual end/untap/upkeep/draw/main boundary, rather
                // than manually making the promised next-turn mana available.
                AIEngine ai; GameEngine game(ai);
                REQUIRE(game.AdvanceToFirstMainForTest(line.state));
                CHECK(line.state.turn_number==6);
                CHECK(LineBillPayableFor(line.state,EffectiveSpellCost(CD("Manamorphose"),line.state),false));
                REQUIRE(line.state.players[controller].hand.size()==2);
                const auto mm_card=std::find_if(line.state.players[controller].hand.begin(),
                    line.state.players[controller].hand.end(),[](const Card& c) { return c.m_name=="Manamorphose"; });
                REQUIRE(mm_card!=line.state.players[controller].hand.end());
                Action cast_mm; cast_mm.kind=Action::Kind::CastFromHand;
                cast_mm.card_name="Manamorphose"; cast_mm.def=&CD("Manamorphose");
                cast_mm.cost=cast_mm.def->card.m_mana_cost;
                cast_mm.hand_index=static_cast<int>(mm_card-line.state.players[controller].hand.begin());
                cast_mm.cast_card_number=mm_card->m_number;
                const auto library_before_mm=line.state.players[controller].library.size();
                REQUIRE(line.state.phase==Phase::PreCombatMain);
                REQUIRE(ai.CastMainSpell(line.state,cast_mm,true));
                const int float_before_mm=line.state.floating_mana.Total();
                CHECK(std::none_of(line.state.players[controller].hand.begin(),line.state.players[controller].hand.end(),
                    [](const Card& c) { return c.m_name=="Manamorphose"; }));
                // Execute the paid sixth-turn spell and its real rebate/draw.
                MtgTestSeam::GeResolveStack(game,line.state);
                CHECK(line.state.floating_mana.Total()==float_before_mm+2);
                CHECK(line.state.players[controller].library.size()+1==library_before_mm);
                CHECK(line.state.players[controller].hand.size()==2);
                CHECK(std::any_of(line.state.players[controller].graveyard.begin(),line.state.players[controller].graveyard.end(),
                    [](const Card& c) { return c.m_name=="Manamorphose"; }));
            }
        }
        if (prune) { CHECK(kept_mm==static_cast<int>(!last_blue)); CHECK(kept_opt==static_cast<int>(last_blue)); }
        else { CHECK(kept_mm>0); CHECK(kept_opt>0); }
        if (last_blue) { CHECK(wins>0); }
    }
}

TEST_CASE("Cantrips response safety: firm Sleight selection can require the held Bolt response")
{
    const NoResponsePrune unpruned_host;   // exercises the owned host's response windows
    if (HumanPlayActive() || DecisionUnpruned()) { return; }
    using Kind=UpkeepResponseChoice::Kind;
    const auto control=UpkeepResponseScript::Control::PaymentOwned;
    struct Line { GameState state; UpkeepResponseScript script; };
    auto step=[&](Line line,const UpkeepResponseChoice& choice)
    {
        line.script.control=control; line.script.choices.push_back(choice);
        AIEngine ai; GameEngine game(ai);
        REQUIRE(ApplyUpkeepResponseStep(line.state,game,choice,true,control)!=UpkeepResponseResult::Invalid);
        return line;
    };
    auto announce=[&](const Line& line,const char* name)
    {
        const auto menu=CollectUpkeepResponses(line.state,control);
        const auto it=std::find_if(menu.begin(),menu.end(),[&](const auto& c)
        { return c.kind==Kind::Spell && c.action.card_name==name; });
        REQUIRE(it!=menu.end()); return step(line,*it);
    };
    std::function<std::vector<Line>(const Line&)> resolutions;
    resolutions=[&](const Line& line)
    {
        if (line.state.stack.empty() || OpponentHasLost(line.state)) { return std::vector<Line>{line}; }
        REQUIRE(line.script.choices.size()<32);
        std::vector<Line> out;
        for (const auto& choice : CollectUpkeepResponses(line.state,control))
        {
            if (choice.kind!=Kind::Pass && choice.kind!=Kind::SpellResolve) { continue; }
            auto children=resolutions(step(line,choice));
            out.insert(out.end(),children.begin(),children.end());
        }
        REQUIRE(!out.empty()); return out;
    };
    for (int controller : {0,1})
    for (bool prune : {false,true})
    for (bool respond_first : {false,true})
    {
        CAPTURE(controller); CAPTURE(prune); CAPTURE(respond_first);
        CBArm arm(true,prune,false,false);
        auto initial=CS(); initial.active_player_index=controller;
        initial.phase=Phase::PostCombatMain; initial.stack_rules_observable=true;
        initial.players[controller].lands_played_this_turn=1;
        // Legal prefix: an earlier Bolt dealt five with Guttersnipe, then its
        // attack dealt two. One red source and the older Guttersnipe are tapped.
        initial.players[1-controller].life=13;
        initial.players[controller].graveyard.push_back(CC("Lightning Bolt",900));
        CP(initial,"Guttersnipe",1,controller); initial.battlefield.back().tapped=true;
        CP(initial,"Island",2,controller); CP(initial,"Island",3,controller);
        CP(initial,"Mountain",4,controller); CP(initial,"Mountain",5,controller);
        CP(initial,"Mountain",6,controller); initial.battlefield.back().tapped=true;
        initial.players[controller].hand={CC("Sleight of Hand",50),CC("Lightning Bolt",51)};
        auto& lib=initial.players[controller].library;
        CL(lib,{CC("Lightning Bolt",601),CC("Opt",602),CC("Lightning Bolt",603)});
        for (int i=0;i<20;++i) { lib.push_back(CC("Island",700+i)); }
        Action sleight; sleight.kind=Action::Kind::CastFromHand;
        sleight.card_name="Sleight of Hand"; sleight.def=&CD("Sleight of Hand");
        sleight.cost=sleight.def->card.m_mana_cost; sleight.hand_index=0; sleight.cast_card_number=50;
        Line pending; pending.state=initial; pending.script.control=control;
        AIEngine caster; REQUIRE(caster.CastMainSpell(pending.state,sleight,false));
        REQUIRE(pending.state.stack.size()==2);
        const auto menu=CollectUpkeepResponses(pending.state,control);
        const auto pass=std::find_if(menu.begin(),menu.end(),[](const auto& c) { return c.kind==Kind::Pass; });
        REQUIRE(pass!=menu.end()); pending=step(pending,*pass);
        REQUIRE(pending.state.stack.size()==1);
        CHECK(pending.state.stack.back().source.m_name=="Sleight of Hand");
        CHECK(pending.state.players[1-controller].life==11);
        REQUIRE(pending.state.players[controller].hand.size()==1);
        CHECK(pending.state.players[controller].hand.front().m_number==51);
        CHECK(pending.state.battlefield.front().tapped);
        CHECK(std::count_if(pending.state.battlefield.begin(),pending.state.battlefield.end(),
            [](const Permanent& p) { return p.card.IsLand() && p.tapped; })==2);
        auto bill=AddManaCosts(EffectiveSpellCost(CD("Opt"),pending.state),
            AddManaCosts(EffectiveSpellCost(CD("Lightning Bolt"),pending.state),
                         EffectiveSpellCost(CD("Lightning Bolt"),pending.state)));
        CHECK(LineBillPayableFor(pending.state,bill,false));
        CHECK(CBResolutions(pending.state).size()==static_cast<std::size_t>(prune ? 1 : 2));
        if (respond_first) { pending=announce(pending,"Lightning Bolt"); }
        int wins=0,kept_opt=0,kept_bolt=0;
        for (const auto& after : resolutions(pending))
        {
            CHECK(after.state.players[1-controller].life==(respond_first ? 6 : 11));
            const bool opt=std::any_of(after.state.players[controller].hand.begin(),after.state.players[controller].hand.end(),
                [](const Card& c) { return c.m_name=="Opt"; });
            kept_opt+=opt; kept_bolt+=!opt;
            auto live=opt ? resolutions(announce(after,"Opt")) : std::vector<Line>{after};
            for (auto line : live)
            {
                while (!OpponentHasLost(line.state) &&
                    std::any_of(line.state.players[controller].hand.begin(),line.state.players[controller].hand.end(),
                        [](const Card& c) { return c.m_name=="Lightning Bolt"; }))
                {
                    REQUIRE(LineBillPayableFor(line.state,EffectiveSpellCost(CD("Lightning Bolt"),line.state),false));
                    auto paid=resolutions(announce(line,"Lightning Bolt"));
                    REQUIRE(paid.size()==1); line=paid.front();
                }
                if (OpponentHasLost(line.state))
                {
                    ++wins; CHECK_FALSE(SelfHasLostUnderModel(line.state));
                    auto replay=initial; AIEngine replay_caster;
                    REQUIRE(replay_caster.CastMainSpell(replay,sleight,false));
                    TurnSolver::Plan plan;
                    plan.main_preparation=std::make_shared<const UpkeepResponseScript>(line.script);
                    REQUIRE(TurnSolver::ApplyMainPreparation(replay,plan,false));
                    CHECK(TurnSolver::SimKeyDigestForTest(replay)==TurnSolver::SimKeyDigestForTest(line.state));
                }
                else
                {
                    // Full Opt scry still includes bottoming the reachable Bolt:
                    // only existence of a winning retained-Opt line is required.
                    CHECK(line.state.players[1-controller].life==(opt ? 4 : 1));
                }
            }
        }
        CHECK((wins>0)==(!prune || respond_first));
        if (prune)
        {
            CHECK(kept_opt==static_cast<int>(respond_first));
            CHECK(kept_bolt==static_cast<int>(!respond_first));
        }
        else { CHECK(kept_opt>0); CHECK(kept_bolt>0); }
    }
}

TEST_CASE("Cantrips buckets: future Manamorphose respects native hybrid funding and current fuel")
{
    struct RestoreSetup { gamesetup::Setup old=gamesetup::t_setup; ~RestoreSetup() { gamesetup::t_setup=old; } } restore;
    for (int heads : {1,2})
    for (int pattern=0;pattern<10;++pattern)
    for (int controller : {0,1})
    for (int variant=0;variant<12;++variant)
    {
        CAPTURE(heads); CAPTURE(pattern); CAPTURE(controller); CAPTURE(variant);
        gamesetup::t_setup.opponent_heads=heads; gamesetup::t_setup.starting_life=heads==2 ? 30 : 20;
        CBArm arm(true,true,false,false);
        auto s=CS(); s.active_player_index=controller;
        s.players[controller].lands_played_this_turn=1;
        CP(s,"Fiery Inscription",1,controller);
        CP(s,"Island",2,controller); CP(s,"Island",3,controller);
        const char* third=(variant==1 || variant>=10) ? "Island" : variant==2 ? "Cascade Bluffs" :
            variant==3 ? "Izzet Boilerworks" : "Steam Vents";
        CP(s,third,4,controller);
        for (auto& p : s.battlefield) { p.tapped=true; }
        if (variant==4) { s.battlefield.back().skip_next_untap=true; }
        if (variant==5) { s.battlefield[1].tapped=false; }
        if (variant==6) { s.floating_mana.Add(Color::Blue,1); }
        if (variant==7) { s.battlefield.back().def_absent=true; }
        if (variant==8) { s.battlefield.back().is_animated=true; }
        if (variant>=9)
        { CP(s,variant==9 ? "Plains" : "Mountain",20,1-controller); s.battlefield.back().tapped=variant!=10; }
        const std::vector<Card> looked={CC("Manamorphose",601),CC("Opt",602)};
        const auto no_spawns_rank=CantripsProvider{}.LookTakeRanking(s,looked);
        CBGeneratedPassiveSpawns(s,pattern);
        const auto rank=CantripsProvider{}.LookTakeRanking(s,looked);
        REQUIRE(rank.size()==2); CHECK(rank==no_spawns_rank);
        const bool funded=variant==0 || variant==2 || variant==3 || variant==9;
        CHECK(looked[rank.front()].m_name==(funded ? "Manamorphose" : "Opt"));
        if (funded)
        {
            const std::vector<Card> free={CC("Manamorphose",601),CC("Gitaxian Probe",603)};
            const auto free_rank=CantripsProvider{}.LookTakeRanking(s,free);
            REQUIRE(free_rank.size()==2);
            CHECK(free[free_rank.front()].m_name=="Gitaxian Probe");
        }
        if (variant>=9)
        {
            const auto land=std::find_if(s.battlefield.begin(),s.battlefield.end(),
                [](const Permanent& p) { return p.card.m_number==20; });
            REQUIRE(land!=s.battlefield.end()); CHECK(land->tapped==(variant!=10));
        }
    }
}

TEST_CASE("Cantrips buckets: passive spawn allowance rejects changed objects and survives definition cache warming")
{
    if (HumanPlayActive() || DecisionUnpruned()) { return; }
    struct RestoreSetup { gamesetup::Setup old=gamesetup::t_setup; ~RestoreSetup() { gamesetup::t_setup=old; } } restore;
    for (int heads : {1,2})
    for (int controller : {0,1})
    for (bool cache_absent : {false,true})
    for (int mutation=0;mutation<18;++mutation)
    {
        CAPTURE(heads); CAPTURE(controller); CAPTURE(cache_absent); CAPTURE(mutation);
        gamesetup::t_setup.opponent_heads=heads; gamesetup::t_setup.starting_life=heads==2 ? 30 : 20;
        CBArm arm(true,true,false,false);
        auto s=CS(); s.active_player_index=controller; s.players[controller].lands_played_this_turn=1;
        CP(s,"Fiery Inscription",1,controller); CP(s,"Island",2,controller);
        CP(s,"Island",3,controller); CP(s,"Steam Vents",4,controller);
        for (auto& p : s.battlefield) { p.tapped=true; }
        CBGeneratedPassiveSpawns(s,5);
        REQUIRE(s.battlefield.size()==5);
        auto& body=s.battlefield.back();
        CHECK(body.card.m_number==GameState::kFirstOppSpawnNumber);
        REQUIRE(CardDatabase::Instance().LookupCached(body.card)==nullptr);
        body.def_absent=cache_absent;
        if (!cache_absent) { body.card.m_def=nullptr; } // genuine cold-cache constructor state
        if (mutation==1) { body.is_animated=true; }
        if (mutation==2) { body.controller_index=controller; }
        if (mutation==3) { body.owner_index=controller; }
        if (mutation==4) { body.card.m_power=3; }
        if (mutation==5) { body.temp_power_bonus=1; }
        if (mutation==6) { body.card.AddType(CardType::Land); }
        if (mutation==7) { body.card.AddKeyword(Keyword::Flying); }
        if (mutation==8) { body.card.Rename("Unknown Foreign Creature"); }
        if (mutation==9) { body.card.m_number=GameState::kFirstOppSpawnNumber+1; }
        if (mutation==10) { s.opponent_spawns=nullptr; }
        if (mutation==11) { ++s.next_opp_spawn_number; }
        if (mutation==12) { body.tapped=true; }
        if (mutation==13) { body.skip_next_untap=true; }
        if (mutation==14) { body.aura_attached_to=2; }
        if (mutation==15) { body.card=CC("Thalia, Guardian of Thraben",GameState::kFirstOppSpawnNumber); }
        if (mutation==16) { body.card.m_number=499999; } // unknown foreign body, no scheduled id
        if (mutation==17) { body.card=CC("Guttersnipe",499999); } // real foreign permanent
        const std::vector<Card> looked={CC("Manamorphose",601),CC("Opt",602)};
        const auto rank=CantripsProvider{}.LookTakeRanking(s,looked);
        REQUIRE(rank.size()==2);
        CHECK(looked[rank.front()].m_name==(mutation==0 ? "Manamorphose" : "Opt"));
        // Actual put-back menu at a constructed post-draw checkpoint: three
        // physical cards, two returned, so it must retain the same ONE fuel.
        s.players[controller].hand={looked[0],looked[1],CC("Island",603)};
        const auto menu=PutBackCandidates(s,controller,2);
        // This raw shared enumerator stays full; provider narrowing belongs to
        // the owned resolution host. Rank zero is the provider default.
        REQUIRE(menu.size()==6);
        const auto default_pick=PutBackPickAt(s,controller,2,0);
        REQUIRE(default_pick.count==6);
        CHECK(menu.front()==std::vector<int>{default_pick.idx[0],default_pick.idx[1]});
        auto replay=s;
        ScriptedPutBack pin(0); ResolvePutBackFromHand(replay,controller,2,"Brainstorm");
        REQUIRE(replay.players[controller].hand.size()==1);
        CHECK(replay.players[controller].hand.front().m_name==(mutation==0 ? "Manamorphose" : "Opt"));
    }
}

void SetMainPreparationPassCopyForTest(int value);
std::uint64_t MainPreparationPassBorrowsForTest();
std::uint64_t BeginMainPreparationDecisionForTest();

TEST_CASE("Cantrips preparation copies: empty-pass storage preserves ordered plans, endpoints and accounting")
{
    HumanPlaySuppress autonomous;
    CBArm arm(true,true,true,true);
    struct Restore { ~Restore() { SetMainPreparationPassCopyForTest(-1); } } restore;
    struct Result
    {
        GameState input;
        std::vector<TurnSolver::Plan> plans;
        std::array<long long,workctr::kKinds> work{};
        long long priced = 0, units = 0, tutor_reads = 0;
        unsigned long long combat_reads = 0, budget_reads = 0, binds = 0;
        std::uint64_t borrows = 0;
        bool searched = false;
        int mode = 0;
    };
    bool saw_borrow = false, saw_terminal = false;
    for (bool pre : {false,true})
    for (int variant : {0,1,2,3})
    for (long long limit : {0LL,1LL,200LL})
    {
        CAPTURE(pre); CAPTURE(variant); CAPTURE(limit);
        auto initial = CBOnline(); initial.stack_rules_observable = true;
        initial.phase = pre ? Phase::PreCombatMain : Phase::PostCombatMain;
        initial.players[0].hand = {CC("Opt",501)};
        if (variant == 1) { initial.players[0].hand.push_back(CC("Lightning Bolt",502)); }
        if (variant == 2) { initial.players[1].life = 2; }
        if (variant != 3)
        { CL(initial.players[0].library,{CC("Island",601),CC("Island",602),CC("Mountain",603)}); }
        // Pay the actual instant and retain its pending cast trigger. These are
        // resource checkpoints for storage equivalence, not quality samples.
        AIEngine setup_ai;
        Action cast; cast.kind=Action::Kind::CastFromHand; cast.def=&CD("Opt");
        cast.card_name="Opt"; cast.cast_card_number=501; cast.hand_index=0;
        cast.cost=cast.def->card.m_mana_cost;
        REQUIRE(setup_ai.CastMainSpell(initial,cast,pre));
        REQUIRE_FALSE(initial.stack.empty());
        // A held instant can open a native same-main continuation during both
        // enumeration and replay. Give the fixture a real searched horizon.
        const greedywindow::Frame search_window(1);
        const TurnSolver::MainContinuationScope continuation(initial.turn_number,true,nullptr);
        const auto run = [&](int mode)
        {
            TurnSolver::ClearPerGameCaches();
            TurnSolver::SetSearchedPlay(false);
            SetMainPreparationPassCopyForTest(mode);
            // ClearPerGameCaches does not advance per-decision prep memos.
            // Keep normal observer depth/caps and start a real fresh epoch.
            const auto previous_epoch=TurnSolver::DecisionEpoch();
            const auto epoch=BeginMainPreparationDecisionForTest();
            REQUIRE(epoch>previous_epoch);
            CHECK(TurnSolver::DecisionEpoch()==epoch);
            Result result; result.input=initial; result.mode=mode;
            SearchBudget budget(limit);
            const auto combat0=combatpin::t_reads, reads0=budgetbind::t_reads, binds0=budgetbind::t_binds;
            tutorpin::Witness witness;
            result.plans=TurnSolver::EnumerateMainPreparationForTest(result.input,pre,limit ? &budget : nullptr);
            result.tutor_reads=witness.Close();
            result.combat_reads=combatpin::t_reads-combat0;
            result.budget_reads=budgetbind::t_reads-reads0; result.binds=budgetbind::t_binds-binds0;
            std::copy(std::begin(workctr::t_n),std::end(workctr::t_n),result.work.begin());
            result.priced=workctr::t_priced; result.units=budget.Used();
            result.searched=g_searched_play; result.borrows=MainPreparationPassBorrowsForTest();
            return result;
        };
        const auto a0=run(0), a1=run(0), b0=run(1), b1=run(1), a2=run(0);
        CHECK(a0.borrows==0); CHECK(a1.borrows==0); CHECK(a2.borrows==0);
        saw_borrow |= b0.borrows>0 || b1.borrows>0;
        const auto check_same = [&](const Result& copied,const Result& borrowed)
        {
            CAPTURE(copied.mode); CAPTURE(borrowed.mode);
            CHECK(copied.work==borrowed.work); CHECK(copied.priced==borrowed.priced);
            CHECK(copied.units==borrowed.units); CHECK(copied.tutor_reads==borrowed.tutor_reads);
            CHECK(copied.combat_reads==borrowed.combat_reads);
            CHECK(copied.budget_reads==borrowed.budget_reads); CHECK(copied.binds==borrowed.binds);
            CHECK(copied.searched==borrowed.searched);
            CHECK(boardid::BoardsEqual(copied.input,borrowed.input));
            REQUIRE(copied.plans.size()==borrowed.plans.size());
            REQUIRE_FALSE(copied.plans.empty());
            for (std::size_t i=0;i<copied.plans.size();++i)
            {
                auto a=copied.plans[i], b=borrowed.plans[i];
                REQUIRE(static_cast<bool>(a.main_preparation)==static_cast<bool>(b.main_preparation));
                if (a.main_preparation)
                {
                    CHECK(a.main_preparation->choices==b.main_preparation->choices);
                    CHECK(a.main_preparation->root_h1==b.main_preparation->root_h1);
                    CHECK(a.main_preparation->root_h2==b.main_preparation->root_h2);
                    CHECK(a.main_preparation->control==b.main_preparation->control);
                }
                // The script-reference wrapper compares its complete owned value,
                // so the full Plan equality also checks independently allocated scripts.
                CHECK(a==b);
                auto old_endpoint=initial, new_endpoint=initial;
                TurnSolver::ClearPerGameCaches(); BeginMainPreparationDecisionForTest();
                SetMainPreparationPassCopyForTest(copied.mode);
                REQUIRE(TurnSolver::ApplyMainPreparation(old_endpoint,copied.plans[i],pre));
                TurnSolver::ClearPerGameCaches(); BeginMainPreparationDecisionForTest();
                SetMainPreparationPassCopyForTest(borrowed.mode);
                REQUIRE(TurnSolver::ApplyMainPreparation(new_endpoint,borrowed.plans[i],pre));
                CHECK(boardid::BoardsEqual(old_endpoint,new_endpoint));
                saw_terminal |= OpponentHasLost(old_endpoint) || SelfHasLost(old_endpoint);
            }
        };
        check_same(a0,a1); // independent original-copy control
        check_same(a1,b0);
        check_same(b0,b1); // independent borrowed-storage control
        check_same(b1,a2); // reverse mode order
    }
    CHECK(saw_borrow); CHECK(saw_terminal);
}


namespace {
GameState CMSPaidSpell(bool pre, int gutters = 1, const char* spell = "Opt")
{
    auto s=CBOnline();s.stack_rules_observable=true;
    s.phase=pre?Phase::PreCombatMain:Phase::PostCombatMain;s.step=Step::MainPhase;
    if(gutters==0)
    { s.battlefield.erase(s.battlefield.begin()); }
    if(gutters==2){CP(s,"Guttersnipe",5);}
    s.players[0].hand={CC(spell,501)};
    CL(s.players[0].library,{CC("Island",601),CC("Island",602),CC("Mountain",603)});
    AIEngine setup;
    Action cast;cast.kind=Action::Kind::CastFromHand;cast.def=&CD(spell);
    cast.card_name=spell;cast.cast_card_number=501;cast.hand_index=0;cast.cost=cast.def->card.m_mana_cost;
    REQUIRE(setup.CastMainSpell(s,cast,pre));REQUIRE_FALSE(s.stack.empty());
    return s;
}
}

TEST_CASE("Cantrips main singleton draft: exact current receipt and drawn transition match normal validation")
{
    HumanPlaySuppress autonomous;CBArm arm(true,true,true,true);
    for(bool pre:{false,true})
    {
        auto s=CMSPaidSpell(pre);AIEngine ai(MulliganProfile::DefaultProfile(),1,0);ai.SetSearchPostCombat(true);
        const auto full=CollectUpkeepResponses(s,UpkeepResponseScript::Control::PaymentOwned,false);
        REQUIRE(full.size()==1);const auto before=s;
        const auto current=MtgTestSeam::CurrentMainSingleton(ai,s,pre);
        if(DecisionUnpruned()){CHECK_FALSE(current);continue;}
        REQUIRE(current);CHECK(current->choices==full);
        CHECK(current->control==UpkeepResponseScript::Control::PaymentOwned);
        const auto root=TurnSolver::MainPreparationStateKey(s,pre);
        CHECK(current->root_h1==root.first);CHECK(current->root_h2==root.second);
        CHECK(boardid::BoardsEqual(s,before));
        auto validated=s,drawn=s;AIEngine va,da;GameEngine vg(va),dg(da);
        const auto a=ApplyUpkeepResponsePrefix(validated,vg,*current);
        const auto b=ApplyDrawnUpkeepResponse(drawn,dg,current->choices[0],current->control);
        CHECK(a==b);CHECK(boardid::BoardsEqual(validated,drawn));
        CHECK(validated.upkeep_response_cursor==s.upkeep_response_cursor);
    }
}

TEST_CASE("Cantrips main singleton draft: a forced revealing resolution opens the actual wider menu")
{
    const NoResponsePrune unpruned_host;   // exercises the owned host's response windows
    HumanPlaySuppress autonomous;CBArm arm(true,true,true,true);
    auto s=CMSPaidSpell(false,0,"Gitaxian Probe");
    CL(s.players[0].library,{CC("Lightning Bolt",601)});
    AIEngine ai(MulliganProfile::DefaultProfile(),1,0);ai.SetSearchPostCombat(true);GameEngine game(ai);
    const auto current=MtgTestSeam::CurrentMainSingleton(ai,s,false);
    if(DecisionUnpruned()){CHECK_FALSE(current);return;}
    REQUIRE(current);REQUIRE(current->choices.size()==1);
    CHECK(current->choices[0].kind==UpkeepResponseChoice::Kind::Pass);
    REQUIRE(ApplyUpkeepResponsePrefix(s,game,*current)==UpkeepResponseResult::NeedChoice);
    REQUIRE(s.players[0].hand.size()==1);CHECK(s.players[0].hand[0].m_number==601);
    const auto next=CollectUpkeepResponses(s,UpkeepResponseScript::Control::PaymentOwned,false);
    REQUIRE(next.size()>1);CHECK(std::any_of(next.begin(),next.end(),[](const auto& c){
        return c.kind==UpkeepResponseChoice::Kind::Spell&&c.action.card_name=="Lightning Bolt";}));
    CHECK_FALSE(MtgTestSeam::CurrentMainSingleton(ai,s,false));
}

TEST_CASE("Cantrips main singleton draft: empty-stack pass does not suppress ordinary main search")
{
    HumanPlaySuppress autonomous;CBArm arm(true,true,true,true);
    auto s=CBOnline();s.stack_rules_observable=true;s.phase=Phase::PostCombatMain;s.step=Step::MainPhase;
    AIEngine ai(MulliganProfile::DefaultProfile(),1,0);ai.SetSearchPostCombat(true);ai.SetMaxTurns(s.turn_number);
    const auto full=CollectUpkeepResponses(s,UpkeepResponseScript::Control::PaymentOwned,false);
    REQUIRE(full.size()==1);CHECK(full[0].kind==UpkeepResponseChoice::Kind::Pass);
    CHECK_FALSE(MtgTestSeam::CurrentMainSingleton(ai,s,false));
    CHECK_NOTHROW(ai.TakeTurn(s,false));
    s.players[0].hand={CC("Lightning Bolt",501)};
    CHECK_FALSE(MtgTestSeam::CurrentMainSingleton(ai,s,false));
    CHECK_NOTHROW(ai.TakeTurn(s,false));
    CHECK(std::any_of(s.players[0].graveyard.begin(),s.players[0].graveyard.end(),[](const Card& c){
        return c.m_number==501&&c.m_name=="Lightning Bolt";}));
    CHECK(s.players[1].life==15);
}

TEST_CASE("Cantrips main singleton draft: full cardinality, script owners and live surfaces retain their host")
{
    const NoResponsePrune unpruned_host;   // exercises the owned host's response windows
    HumanPlaySuppress autonomous;CBArm arm(true,true,true,true);
    auto s=CMSPaidSpell(false);s.players[0].hand={CC("Lightning Bolt",502)};
    AIEngine ai(MulliganProfile::DefaultProfile(),1,0);ai.SetSearchPostCombat(true);
    const auto first=CollectUpkeepResponses(s,UpkeepResponseScript::Control::PaymentOwned,true);
    const auto full=CollectUpkeepResponses(s,UpkeepResponseScript::Control::PaymentOwned,false);
    REQUIRE(first.size()==1);REQUIRE(full.size()>1);CHECK(first[0]==full[0]);
    CHECK_FALSE(MtgTestSeam::CurrentMainSingleton(ai,s,false));s.players[0].hand.clear();
    const auto one=CollectUpkeepResponses(s,UpkeepResponseScript::Control::PaymentOwned,false);REQUIRE(one.size()==1);
    for(auto control:{UpkeepResponseScript::Control::Explicit,UpkeepResponseScript::Control::PaymentOwned})
    for(std::size_t cursor:{std::size_t{0},std::size_t{1},std::size_t{2}})
    {
        auto script=std::make_shared<UpkeepResponseScript>();script->choices=one;script->control=control;
        s.scripted_upkeep_responses=UpkeepResponseScriptRef{script};s.upkeep_response_cursor=cursor;
        CHECK_FALSE(MtgTestSeam::CurrentMainSingleton(ai,s,false));
        CHECK(s.scripted_upkeep_responses==UpkeepResponseScriptRef{script});CHECK(s.upkeep_response_cursor==cursor);
    }
    s.scripted_upkeep_responses={};s.upkeep_response_cursor=0;
    UpkeepResponseChooser chooser=[](const GameState&,const auto&){return 0;};
    {Hook hook(g_play_upkeep_response_chooser,chooser);CHECK_FALSE(MtgTestSeam::CurrentMainSingleton(ai,s,false));}
    const auto saved=g_upkeep_response_probe;
    struct Restore{UpkeepResponseProbe old;~Restore(){g_upkeep_response_probe=old;}}restore{saved};
    g_upkeep_response_probe.target=&s;CHECK_FALSE(MtgTestSeam::CurrentMainSingleton(ai,s,false));
    g_upkeep_response_probe=saved;
    TurnSolver::Plan idle;idle.land_decided=true;MtgTestSeam::CommitPhasePlan(ai,idle,false);
    CHECK_FALSE(MtgTestSeam::CurrentMainSingleton(ai,s,false));
}

TEST_CASE("Cantrips main singleton draft: one-step real re-entry matches an independent forced prefix")
{
    HumanPlaySuppress autonomous;CBArm arm(true,true,true,true);
    for(bool pre:{false,true})for(int variant:{0,1,2})for(int budget:{0,10})
    {
        CAPTURE(pre);CAPTURE(variant);CAPTURE(budget);
        auto initial=CMSPaidSpell(pre);
        if(variant==1){initial.players[1].life=2;}
        if(variant==2){CL(initial.players[0].library,{});}
        const auto run=[&](bool manual)
        {
            TurnSolver::ClearPerGameCaches();BeginMainPreparationDecisionForTest();
            AIEngine ai(MulliganProfile::DefaultProfile(),1,budget);
            ai.SetMaxTurns(initial.turn_number);ai.SetSearchPostCombat(true);GameEngine game(ai);auto s=initial;
            if(manual)
            {
                // Independent normal validating host; never follows a forecast suffix.
                while(!s.stack.empty()&&!SelfHasLost(s)&&!OpponentHasLost(s))
                {
                    const auto menu=CollectUpkeepResponses(s,UpkeepResponseScript::Control::PaymentOwned,false);
                    if(menu.size()!=1){break;}
                    UpkeepResponseScript one{{menu[0]}};one.control=UpkeepResponseScript::Control::PaymentOwned;
                    REQUIRE(ApplyUpkeepResponsePrefix(s,game,one)!=UpkeepResponseResult::Invalid);
                }
            }
            if(!SelfHasLost(s)&&!OpponentHasLost(s))
            {ai.TakeTurn(s,pre,[&](GameState& x){MtgTestSeam::GeResolveStack(game,x);});}
            return s;
        };
        const auto expected=run(true),actual=run(false);
        CHECK(boardid::BoardsEqual(expected,actual));
        if(variant==1){CHECK(OpponentHasLost(actual));CHECK(actual.players[0].hand.empty());}
        if(variant==2){CHECK(SelfHasLost(actual));CHECK(actual.player_lost_on_draw);}
    }
}

TEST_CASE("Cantrips main singleton draft: simultaneous placement cardinality keeps each exact receipt")
{
    HumanPlaySuppress autonomous;CBArm arm(true,true,true,true);
    auto s=CMSPaidSpell(false,2);REQUIRE(s.stack.size()==3);
    // Construct a placement-host checkpoint from TWO actual generated trigger
    // receipts. This tests host cardinality/identity, not an attack history.
    s.waiting_declared_attack_triggers={s.stack[1],s.stack[2]};s.stack.resize(1);
    AIEngine ai(MulliganProfile::DefaultProfile(),1,0);ai.SetSearchPostCombat(true);GameEngine game(ai);
    const auto full=CollectUpkeepResponses(s,UpkeepResponseScript::Control::PaymentOwned,false);
    REQUIRE(full.size()==2);CHECK_FALSE(MtgTestSeam::CurrentMainSingleton(ai,s,false));
    REQUIRE(ApplyDrawnUpkeepResponse(s,game,full[1],UpkeepResponseScript::Control::PaymentOwned)==UpkeepResponseResult::NeedChoice);
    const auto next=CollectUpkeepResponses(s,UpkeepResponseScript::Control::PaymentOwned,false);REQUIRE(next.size()==1);
    const auto current=MtgTestSeam::CurrentMainSingleton(ai,s,false);
    if(DecisionUnpruned()){CHECK_FALSE(current);return;}
    REQUIRE(current);CHECK(current->choices==next);CHECK(current->choices[0].waiting_trigger_index==0);
    CHECK(current->choices[0].attack_trigger==s.waiting_declared_attack_triggers[0]);
}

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
    if(variant==4){CL(s.players[0].library,{});} // terminal failed draw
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
    const NoResponsePrune unpruned_host;   // the oracle compares the owned host's response windows
    for(bool pre:{false,true})for(int variant:{0,1,2,3,4,5,6,7,8,9})
    {
        CAPTURE(pre);CAPTURE(variant);const auto initial=OFFixture(pre,variant);
        const auto a0=OFRun(initial,pre,0),a1=OFRun(initial,pre,0);
        const auto b0=OFRun(initial,pre,1),b1=OFRun(initial,pre,1),a2=OFRun(initial,pre,0);
        const auto b2=OFRun(initial,pre,1),a3=OFRun(initial,pre,0); // reverse B/A
        OFSameArm(a0,a1);OFSameArm(a0,a2);OFSameArm(a0,a3);
        OFSameArm(b0,b1);OFSameArm(b0,b2);
        OFSameActual(a0,b0);OFSameActual(a2,b2);OFSameActual(a3,b1);
        for(const auto* run:{&a0,&a1,&a2,&a3,&b0,&b1,&b2})
        {OFRequireFixtureCompletion(*run,initial,variant);}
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
            OFRequireFixtureCompletion(c0,initial,variant);OFRequireFixtureCompletion(c1,initial,variant);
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
    const NoResponsePrune unpruned_host;   // exercises the owned host's response windows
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
        for(const auto* run:{&a0,&a1,&a2,&c0,&c1})
        {OFRequireCompletion(*run,initial,OFCompletion::NextMain);}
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
        for(const auto* run:{&warm_a0,&warm_a1,&warm_c0,&warm_c1})
        {OFRequireCompletion(*run,initial,OFCompletion::NextMain);}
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
        for(const auto* run:{&a0,&a1,&a2,&b0})
        {OFRequireCompletion(*run,initial,OFCompletion::NextMain);}
        const auto no_observer=OFRun(initial,pre,0,false,true);
        REQUIRE(no_observer.exception.empty());
        OFSameEnd(a0,no_observer); // OFF has no trace; ON above must prove Applied + next main.
        CHECK(OFDelta(a0.after,a0.before)==OFDelta(no_observer.after,no_observer.before));
        // Strict comparisons also apply in terminal fixtures above. A residual
        // terminal-only prediction is reported, not dropped to green this test.
    }
}

TEST_CASE("Cantrips OLD forecast oracle: owner/cursor acceptance negatives never qualify continuation")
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
        initial.scripted_upkeep_responses=UpkeepResponseScriptRef{owned};initial.upkeep_response_cursor=cursor;
        AIEngine guard(MulliganProfile::DefaultProfile(),1,0);guard.SetSearchPostCombat(true);
        const auto before=initial;CHECK_FALSE(MtgTestSeam::CurrentMainSingleton(guard,initial,pre));
        CHECK(boardid::BoardsEqual(initial,before));
        const auto a0=OFRun(initial,pre,0),a1=OFRun(initial,pre,0),b0=OFRun(initial,pre,1);
        // Negative admission control only. Exact baseline type/message stays
        // compared; an equal rejection earns NO completed-continuation credit.
        OFSameArm(a0,a1);OFSameActual(a0,b0);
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

// ---------------------------------------------------------------------------------------------------------------
// MTG_CANTRIPS_BUCKET_BC (USER 2026-12-27, amendments B + C and the 3-card keep; docs/design/bucket-bottoming-test-lever.md)
// and MTG_CANTRIPS_KAROO_MULL. Amendment A (keep Bolt over the lowest cantrip when no threat is kept) was REJECTED
// by the USER: Bolt stays the shed, and a case below pins that.
namespace {
struct BCArm
{
    heurarm::Arm old = heurarm::t_arm;
    explicit BCArm(bool bc)
    {
        heurarm::t_arm[heurarm::CANTRIPS_BUCKETS] = 1;
        heurarm::t_arm[heurarm::CANTRIPS_BUCKET_BC] = bc;
    }
    ~BCArm() { heurarm::t_arm = old; }
};
// The London-bottom state (AIEngine::BottomPreGameState's shape): turn 1, cleanup, nothing in play, no land played.
GameState BCPre(std::initializer_list<const char*> hand)
{
    auto s = CS(); s.turn_number = 1; s.phase = Phase::Ending; s.step = Step::Cleanup;
    s.players[0].lands_played_this_turn = 0;
    CBHand(s,hand);
    return s;
}
// Bucket bottoms one at a time down to `keep`, the keep target visible as BottomCards makes it (or not).
void BCBottom(GameState& s, int keep, bool target = true)
{
    const CantripsProvider p;
    const ScopedBottomKeepTarget t(target ? keep : -1);
    while (static_cast<int>(s.players[0].hand.size()) > keep)
    {
        const auto cand = p.CleanupDiscardCandidates(s,nullptr);
        REQUIRE_FALSE(cand.empty());
        s.players[0].hand.erase(s.players[0].hand.begin() + cand.front());
    }
}
}

TEST_CASE("Cantrips buckets BC: a pre-game five-card keep holds two lands, the threat and two cantrips, not a third land")
{
    for (bool bc : {false,true})
    for (bool target : {false,true})
    {
        CAPTURE(bc); CAPTURE(target);
        BCArm arm(bc);
        // gi 17 of the smoke (probe: keeping two lands was 0.17 +- 0.08 turns faster than three).
        auto s = BCPre({"Island","Island","Fiery Inscription","Brainstorm","Opt","Steam Vents","Steam Vents"});
        BCBottom(s,5,target);
        CHECK(CBCount(s,"Fiery Inscription") == 1);
        CHECK(CBCount(s,"Brainstorm") == 1);
        CHECK(CBLands(s) == (bc ? 2 : 3));
        CHECK(CBCount(s,"Opt") == (bc ? 1 : 0));
        if (bc) { CHECK(CBCount(s,"Steam Vents") == 1); CHECK(CBCount(s,"Island") == 1); }   // blue + red
    }
}

TEST_CASE("Cantrips buckets BC: in game, the next drop is kept while the board is short; a third held land is not")
{
    for (bool bc : {false,true})
    {
        CAPTURE(bc);
        BCArm arm(bc);
        // Board two lands, no land held but this one: it is the drop a threat needs. Both rules keep it.
        auto s = CS(); CP(s,"Island",1); CP(s,"Island",2); s.players[0].lands_played_this_turn = 1;
        CBHand(s,{"Island","Guttersnipe","Ponder","Preordain","Opt"});
        CBPut(s);
        CHECK(CBLands(s) == 1); CHECK(CBCount(s,"Guttersnipe") == 1); CHECK(CBCount(s,"Ponder") == 1);
        // The cleanup shed with the same short board keeps the land and sheds the unpayable Bolt.
        auto c = CS(); CP(c,"Island",1); CP(c,"Island",2); c.players[0].lands_played_this_turn = 1;
        c.phase = Phase::Ending; c.step = Step::Cleanup;
        CBHand(c,{"Island","Guttersnipe","Brainstorm","Ponder","Preordain","Opt","Sleight of Hand","Lightning Bolt"});
        const auto order = CantripsProvider{}.CleanupDiscardShedOrder(c,nullptr);
        REQUIRE_FALSE(order.empty());
        CHECK(c.players[0].hand[order.front()].m_name == std::string("Lightning Bolt"));
        CHECK(c.players[0].hand[order.back()].m_name != std::string("Island"));
        // One land in play and two held: the third land overall waits for the threat and two cantrips.
        auto t = CS(); CP(t,"Island",1); t.players[0].lands_played_this_turn = 1;
        CBHand(t,{"Island","Island","Guttersnipe","Brainstorm","Ponder","Preordain"});
        CBPut(t);   // four retained
        CHECK(CBCount(t,"Guttersnipe") == 1); CHECK(CBCount(t,"Brainstorm") == 1);
        CHECK(CBLands(t) == (bc ? 1 : 2));
        CHECK(CBCount(t,"Ponder") == (bc ? 1 : 0));
    }
}

TEST_CASE("Cantrips buckets BC: in game, surplus lands in hand are shed for cantrips")
{
    for (bool bc : {false,true})
    {
        CAPTURE(bc);
        BCArm arm(bc);
        auto s = CS(); CP(s,"Island",1); CP(s,"Island",2); s.players[0].lands_played_this_turn = 1;
        CBHand(s,{"Island","Island","Island","Brainstorm","Ponder","Preordain","Opt"});
        CBPut(s);   // five retained: the next drop, then cantrips; the 4th/5th lands are surplus
        CHECK(CBLands(s) == 1);
        CHECK(CBCount(s,"Brainstorm") + CBCount(s,"Ponder") + CBCount(s,"Preordain") + CBCount(s,"Opt") == 4);
        auto one = CS(); CP(one,"Island",1); one.players[0].lands_played_this_turn = 1;
        CBHand(one,{"Island","Island","Island","Brainstorm","Ponder","Preordain","Opt"});
        CBPut(one);   // land 2 high, land 3 after two cantrips, land 4 surplus
        CHECK(CBLands(one) == 2);
    }
}

TEST_CASE("Cantrips buckets BC: Bolt is still shed before a cantrip in a no-threat hand (amendment A rejected)")
{
    for (bool bc : {false,true})
    {
        CAPTURE(bc);
        BCArm arm(bc);
        // gi 15 of the smoke: no threat, Bolt the only damage. The USER: "realistically I would probably lean toward
        // pitching bolt for a cantrip more than keeping it".
        auto s = BCPre({"Lightning Bolt","Sleight of Hand","Brainstorm","Sulfur Falls","Island","Island","Preordain"});
        BCBottom(s,6);
        CHECK(CBCount(s,"Lightning Bolt") == 0);
        CHECK(CBCount(s,"Brainstorm") == 1); CHECK(CBCount(s,"Preordain") == 1); CHECK(CBCount(s,"Sleight of Hand") == 1);
    }
}

TEST_CASE("Cantrips buckets BC: affordability counts the kept hand's lands (amendment B)")
{
    for (bool bc : {false,true})
    {
        CAPTURE(bc);
        BCArm arm(bc);
        // Pre-game nothing is in play. Against board alone Manamorphose is unpayable (30) and is the shed; against
        // board + the kept Steam Vents and Island it is payable and keeps its free-cantrip rank (105), so Opt goes.
        auto s = BCPre({"Island","Steam Vents","Manamorphose","Opt","Ponder","Preordain","Brainstorm"});
        BCBottom(s,6);
        CHECK(CBCount(s,"Manamorphose") == (bc ? 1 : 0));
        CHECK(CBCount(s,"Opt") == (bc ? 0 : 1));
        // Without a red source among board + kept lands it stays unpayable either way.
        auto blue = BCPre({"Island","Island","Manamorphose","Opt","Ponder","Preordain","Brainstorm"});
        BCBottom(blue,6);
        CHECK(CBCount(blue,"Manamorphose") == 0);
    }
}

TEST_CASE("Cantrips buckets BC: the 3-card keep holds a cantrip and a blue land by tier")
{
    for (bool bc : {false,true})
    {
        CAPTURE(bc);
        BCArm arm(bc);
        // Default shape (MTG_CANTRIPS_BUCKET_3CARD unset = "lands"): two lands and the best cantrip, never 2 lands +
        // a threat while a cantrip is available.
        auto s = BCPre({"Island","Sulfur Falls","Guttersnipe","Brainstorm","Ponder","Lightning Bolt","Izzet Boilerworks"});
        BCBottom(s,3);
        if (bc)
        {
            CHECK(CBLands(s) == 2); CHECK(CBCount(s,"Brainstorm") == 1); CHECK(CBCount(s,"Guttersnipe") == 0);
            CHECK(CBCount(s,"Island") == 1);   // tier 1 first; the Karoo never beats a self-sufficient land
            CHECK(CBCount(s,"Izzet Boilerworks") == 0);
        }
        else { CHECK(CBCount(s,"Brainstorm") == 0); CHECK(CBCount(s,"Guttersnipe") == 1); }
        // One land in the seven: "lands" cannot be made, so 1 land + 2 cantrips.
        auto one = BCPre({"Island","Guttersnipe","Brainstorm","Ponder","Lightning Bolt","Opt","Preordain"});
        BCBottom(one,3);
        if (bc)
        { CHECK(CBLands(one) == 1); CHECK(CBCount(one,"Brainstorm") == 1); CHECK(CBCount(one,"Ponder") == 1); }
        // A lone tier-2 land (Sulfur Falls, tapped as a first land) still makes a one-land shape.
        auto falls = BCPre({"Sulfur Falls","Guttersnipe","Brainstorm","Ponder","Lightning Bolt","Opt","Preordain"});
        BCBottom(falls,3);
        if (bc) { CHECK(CBCount(falls,"Sulfur Falls") == 1); CHECK(CBCount(falls,"Brainstorm") == 1); CHECK(CBCount(falls,"Ponder") == 1); }
        // Only partner lands: "say cascade bluffs + bounceland ... keep 2 land and a cantrip".
        auto pair = BCPre({"Cascade Bluffs","Izzet Boilerworks","Guttersnipe","Brainstorm","Ponder","Opt","Lightning Bolt"});
        BCBottom(pair,3);
        if (bc)
        { CHECK(CBCount(pair,"Cascade Bluffs") == 1); CHECK(CBCount(pair,"Izzet Boilerworks") == 1); CHECK(CBCount(pair,"Brainstorm") == 1); }
        // A lone Karoo makes no shape; the general rule still keeps a cantrip (it holds fewer than two lands).
        auto karoo = BCPre({"Izzet Boilerworks","Guttersnipe","Brainstorm","Ponder","Opt","Lightning Bolt","Preordain"});
        BCBottom(karoo,3);
        if (bc) { CHECK(CBCount(karoo,"Brainstorm") == 1); }
    }
}

TEST_CASE("Cantrips buckets BC: a pre-game first land prefers tier 1, then tier 2, never a lone Karoo")
{
    BCArm arm(true);
    // Four-card keep (C rule: the threat, two lands, a cantrip). Lands offered: Falls, Island, Boilerworks.
    auto s = BCPre({"Sulfur Falls","Izzet Boilerworks","Island","Guttersnipe","Brainstorm","Ponder","Opt"});
    BCBottom(s,4);
    CHECK(CBCount(s,"Guttersnipe") == 1); CHECK(CBCount(s,"Brainstorm") == 1);
    CHECK(CBLands(s) == 2); CHECK(CBCount(s,"Island") == 1); CHECK(CBCount(s,"Sulfur Falls") == 1);
}

TEST_CASE("Cantrips MTG_CANTRIPS_KAROO_MULL: a hand whose only lands are bouncelands is a mulligan at sizes >= 3")
{
    const CantripsProvider p;
    std::vector<Card> karoos, mixed;
    int id = 700;
    for (const char* n : {"Izzet Boilerworks","Izzet Boilerworks","Guttersnipe","Brainstorm","Ponder","Opt","Preordain"})
    { karoos.push_back(CC(n,id++)); }
    for (const char* n : {"Izzet Boilerworks","Island","Guttersnipe","Brainstorm","Ponder","Opt","Preordain"})
    { mixed.push_back(CC(n,id++)); }
    {
        heurarm::Arm old = heurarm::t_arm;
        heurarm::t_arm[heurarm::CANTRIPS_KAROO_MULL] = 1;
        for (int m = 0; m <= 4; ++m) { CAPTURE(m); CHECK(p.KeepFloor(karoos,m,true) == KeepGuard::ForceMulligan); }
        CHECK(p.KeepFloor(karoos,5,true) == KeepGuard::Undecided);
        for (int m = 0; m <= 5; ++m) { CHECK(p.KeepFloor(mixed,m,true) == KeepGuard::Undecided); }
        heurarm::t_arm[heurarm::CANTRIPS_KAROO_MULL] = 0;
        for (int m = 0; m <= 5; ++m) { CHECK(p.KeepFloor(karoos,m,true) == KeepGuard::Undecided); }
        heurarm::t_arm = old;
    }
    CHECK(heurarm::SlotOf("MTG_CANTRIPS_KAROO_MULL") == heurarm::CANTRIPS_KAROO_MULL);
    CHECK(heurarm::SlotOf("MTG_CANTRIPS_BUCKET_BC") == heurarm::CANTRIPS_BUCKET_BC);
}

// MTG_PREP_TRUNC_EXACT: a completed preparation walk of a lone native window reports no truncation and no budget bind
// once the budget is spent, and its list is the same list either way. The old report refused every rollout-memo store.
TEST_CASE("Cantrips window walk: a completed lone window reports no cut on a spent budget")
{
    HumanPlaySuppress autonomous;
    CBArm arm(true,true,true,true);
    for (bool pre : {false,true})
    {
        CAPTURE(pre);
        const auto state = CMSPaidSpell(pre);
        const greedywindow::Frame search_window(1);
        const TurnSolver::MainContinuationScope continuation(state.turn_number,true,nullptr);
        const auto run = [&](int exact, long long limit, unsigned long long& binds)
        {
            heurarm::t_arm[heurarm::PREP_TRUNC_EXACT] = static_cast<std::int8_t>(exact);
            TurnSolver::ClearPerGameCaches(); BeginMainPreparationDecisionForTest();
            SearchBudget budget(limit);
            const auto b0 = budgetbind::t_binds;
            auto plans = TurnSolver::EnumerateMainPreparationForTest(state,pre,limit ? &budget : nullptr);
            binds = budgetbind::t_binds - b0;
            heurarm::t_arm[heurarm::PREP_TRUNC_EXACT] = -1;
            return plans;
        };
        unsigned long long b_free = 0, b_old = 0, b_new = 0;
        const auto unlimited = run(1,0,b_free), old = run(0,1,b_old), now = run(1,1,b_new);
        REQUIRE(unlimited.size() == 1);
        REQUIRE(now.size() == 1); REQUIRE(old.size() == 1);
        CHECK(now[0] == unlimited[0]); CHECK(now[0] == old[0]);
        CHECK(b_old > 0);
        CHECK(b_new == 0);
    }
}

// MTG_NATIVE_WINDOW_TWIN_FOLD: candidates announcing the same board are scored once; the pick is the unfolded loop's.
TEST_CASE("Cantrips native-window twins: the fold keeps the pick and the win turn and spends less")
{
    HumanPlaySuppress autonomous;
    CBArm arm(true,true,true,true);
    bool saved = false;
    for (int variant : {0,1,2})
    for (int depth : {1,2})
    {
        CAPTURE(variant); CAPTURE(depth);
        auto s = CBOnline(); s.stack_rules_observable = true;
        s.phase = Phase::PreCombatMain; s.step = Step::MainPhase;
        s.players[0].hand = {CC("Opt",501),CC("Ponder",502),CC("Lightning Bolt",503)};
        if (variant == 1) { s.players[0].hand.push_back(CC("Brainstorm",504)); }
        if (variant == 2) { s.players[1].life = 9; }
        CL(s.players[0].library,{CC("Island",601),CC("Lightning Bolt",602),CC("Mountain",603),CC("Opt",604),
                                 CC("Island",605),CC("Lightning Bolt",606),CC("Island",607),CC("Mountain",608)});
        const auto run = [&](int fold, int& win, long long& used)
        {
            heurarm::t_arm[heurarm::NATIVE_WINDOW_TWIN_FOLD] = static_cast<std::int8_t>(fold);
            TurnSolver::ClearPerGameCaches(); BeginMainPreparationDecisionForTest();
            SearchBudget budget(0);
            const long long w0 = gamework::t_used;
            auto plan = TurnSolver::SolveWithLookahead(s,true,depth,s.turn_number + 3,&budget,true,false,nullptr,&win);
            used = gamework::t_used - w0;
            heurarm::t_arm[heurarm::NATIVE_WINDOW_TWIN_FOLD] = -1;
            return plan;
        };
        int w0 = 0, w1 = 0; long long u0 = 0, u1 = 0;
        const auto off = run(0,w0,u0), on = run(1,w1,u1);
        CHECK(w0 == w1);
        CHECK(off == on);
        CAPTURE(u0); CAPTURE(u1);
        CHECK(u0 > 0);
        CHECK(u1 <= u0);
        saved |= u1 < u0;
    }
    CHECK(saved);
}

// MTG_SIMKEY_SHUFFLE_IDS: two boards equal by name that hold different COPIES shuffle into different draws, so a deck that
// can shuffle keys them apart; a deck that cannot keeps one key.
TEST_CASE("Simulation key: card numbers count exactly where a later shuffle can read them")
{
    auto a = CBOnline();
    a.players[0].hand = {CC("Opt",501)};
    CL(a.players[0].library,{CC("Island",601),CC("Opt",502),CC("Mountain",603)});
    auto b = a;   // the other Opt was drawn
    b.players[0].hand = {CC("Opt",502)};
    CL(b.players[0].library,{CC("Island",601),CC("Opt",501),CC("Mountain",603)});
    auto h = a;   // same library, another copy in hand: matters only where a hand card can go back
    h.players[0].hand = {CC("Opt",503)};
    const auto same = [&](const GameState& x, const GameState& y, int bits)
    {
        GameState p = x, q = y;
        p.deck_library_ids = q.deck_library_ids = static_cast<std::uint8_t>(bits);
        return TurnSolver::SimKeyDigestForTest(p) == TurnSolver::SimKeyDigestForTest(q);
    };
    const bool was_on = SearchShuffleEnabled();
    REQUIRE(was_on);
    heurarm::t_arm[heurarm::SIMKEY_SHUFFLE_IDS] = 1;
    CHECK(same(a,b,0));
    CHECK_FALSE(same(a,b,CardDefinition::kShuffles));
    CHECK(same(a,h,CardDefinition::kShuffles));
    CHECK_FALSE(same(a,h,CardDefinition::kShuffles | CardDefinition::kHandReturns));
    heurarm::t_arm[heurarm::SIMKEY_SHUFFLE_IDS] = 0;
    CHECK(same(a,b,CardDefinition::kShuffles));
    heurarm::t_arm[heurarm::SIMKEY_SHUFFLE_IDS] = -1;
    CHECK_FALSE(same(a,b,CardDefinition::kShuffles));   // the shipped default
    const auto bits = [](const char* name)
    { const auto* d = CardDatabase::Instance().Lookup(name); REQUIRE(d); return static_cast<int>(d->library_id_bits); };
    CHECK(bits("Ponder") == CardDefinition::kShuffles);
    CHECK((bits("Brainstorm") & CardDefinition::kHandReturns) != 0);
    CHECK(bits("Lightning Bolt") == 0);
}

// MTG_WINDOW_MEMO: a repeated native window takes its recorded end board and charges what running it again would have.
TEST_CASE("Cantrips native-window memo: same pick, same win turn, same units")
{
    HumanPlaySuppress autonomous;
    CBArm arm(true,true,true,true);
    for (int variant : {0,1,2,3})
    for (int depth : {1,2})
    {
        CAPTURE(variant); CAPTURE(depth);
        auto s = CBOnline(); s.stack_rules_observable = true;
        s.phase = Phase::PreCombatMain; s.step = Step::MainPhase;
        s.players[0].hand = {CC("Opt",501),CC("Ponder",502),CC("Lightning Bolt",503)};
        if (variant == 1) { s.players[0].hand.push_back(CC("Brainstorm",504)); }
        if (variant == 2) { s.players[1].life = 9; }
        // A bounceland in hand with the drop open: a plan that holds it back for after its casts reaches the same announced
        // board as one that does not, and only the second's continuation may play a land (winmemo::Frame, "reserve").
        if (variant == 3) { s.players[0].hand.push_back(CC("Izzet Boilerworks",505)); s.players[0].lands_played_this_turn = 0; }
        CL(s.players[0].library,{CC("Island",601),CC("Lightning Bolt",602),CC("Mountain",603),CC("Opt",604),
                                 CC("Island",605),CC("Lightning Bolt",606),CC("Island",607),CC("Mountain",608)});
        const auto run = [&](int memo, int& win, long long& used)
        {
            heurarm::t_arm[heurarm::WINDOW_MEMO] = static_cast<std::int8_t>(memo);
            TurnSolver::ClearPerGameCaches(); BeginMainPreparationDecisionForTest();
            SearchBudget budget(0);
            const long long w0 = gamework::t_used;
            auto plan = TurnSolver::SolveWithLookahead(s,true,depth,s.turn_number + 3,&budget,true,false,nullptr,&win);
            used = gamework::t_used - w0;
            heurarm::t_arm[heurarm::WINDOW_MEMO] = -1;
            return plan;
        };
        int w0 = 0, w1 = 0; long long u0 = 0, u1 = 0;
        const auto off = run(0,w0,u0), on = run(1,w1,u1);
        CHECK(w0 == w1);
        CHECK(off == on);
        CHECK(u0 > 0);
        CHECK(u1 == u0);
    }
}
