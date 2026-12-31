// Pure line-building logic for the play GUI — the ONE source of truth shared by the browser
// (index.html loads it via <script src="/linebuild.js">) and the frontend regression check
// (test/viewer_linebuild_check.js require()s it). No DOM, no globals: every function takes the
// decision object and/or the current plan array explicitly, so the exact code the GUI ships can
// be driven headlessly against saved reference games.
//
// Why this exists: the engine↔protocol contract check (test/viewer_protocol_check.py) replays a
// reference's chosen plan INDICES straight into the engine and can't see whether the GUI can
// actually BUILD that line from clicks. A staged (exiled-but-playable) cast regression lived
// entirely here — queueCard silently refused to queue a card the engine happily enumerated — so
// the buildability of every recorded line is now guarded by exercising these functions directly.
//
// `plan` is the array of queued entries {name, kind}; kind ∈ land | nonpermanent | permanent |
// vial | retrace | le. `decision` is the main_phase decision JSON (needs .me.hand, .lands_edge,
// .opponent for Land's Edge math).
(function (root, factory) {
  if (typeof module === 'object' && module.exports) module.exports = factory();
  else root.LineBuild = factory();
})(typeof self !== 'undefined' ? self : this, function () {
  'use strict';

  function planLand(plan) { return plan.find(p => p.kind === 'land') || null; }
  // Every queued land, in queue order. A committed SEGMENT carries at most one (the engine's
  // Plan::land_to_play is a single land), so a multi-land plan commits as consecutive segments --
  // see encodeSegments.
  function planLands(plan) { return plan.filter(p => p.kind === 'land'); }
  // Land drops still available at this decision (engine truth: me.land_drops_left). Older decision
  // payloads predate the field -> assume the ordinary one.
  function landDropsLeft(decision) {
    const n = decision && decision.me && decision.me.land_drops_left;
    return (typeof n === 'number') ? n : 1;
  }
  // Extra land drops the QUEUED casts will grant this turn (USER 2026-11-19: "Another annoying thing is that
  // playing exploration + two lands is not allowed without multiple steps."). The engine stamps
  // `grants_land_drops` on a hand card that adds drops when it resolves (Exploration's static drop, Explore's
  // one-shot). Counted once per queued HAND entry of that card, capped by the hand copies queueCard already
  // enforces. The second land then commits as its own segment (segmentParts cuts at a second land), on the
  // frame where the granted drop exists.
  function queuedLandGrants(decision, plan) {
    const hand = (decision && decision.me && decision.me.hand) || [];
    let n = 0;
    (plan || []).forEach(p => {
      if (!isCastLike(p) || p.kind === 'activate' || p.fromTop) return;
      const c = hand.find(h => h.name === p.name);
      if (c && c.grants_land_drops > 0) n += c.grants_land_drops;
    });
    return n;
  }

  // Counts of REAL hand copies by name -- excludes staged (exiled-but-playable) cards, which are
  // shown and counted separately (else e.g. 1 hand Mountain + 2 staged Mountains mis-pip as x3).
  function handCounts(decision) {
    const m = {}; (decision.me.hand || []).forEach(c => { if (!c.is_staged) m[c.name] = (m[c.name] || 0) + 1; }); return m;
  }
  // Counts of STAGED copies by name@expiry -- so duplicate staged cards collapse to one x N thumb.
  function stagedCounts(decision) {
    const m = {}; (decision.me.hand || []).forEach(c => { if (c.is_staged) { const k = c.name + '@' + c.staged_until; m[k] = (m[k] || 0) + 1; } }); return m;
  }
  // Total castable copies of a name = REAL hand copies PLUS staged copies. This is the queue cap:
  // handCounts() alone excludes staged cards, so a staged-ONLY spell (Soulfire dig, a Light Up card
  // with no in-hand duplicate) had cap 0 and could never be queued -- double-click/drag silently
  // did nothing. Burn's 4-of redundancy masked it (a staged copy usually had a real duplicate).
  function castableCount(decision, name) {
    return (decision.me.hand || []).filter(c => c.name === name).length;
  }
  // 'le' entries are Land's Edge discards and 'pretap' entries are board mana taps, not casts --
  // exclude both from the cast count (a pre-tapped Forest must not eat a Forest's cast cap).
  function plannedCount(plan, name) {
    return plan.filter(p => p.name === name && p.kind !== 'land' && p.kind !== 'le'
                                            && p.kind !== 'pretap').length;
  }
  // One suspend badge represents every real hand copy of a name. Add copies until all are
  // allocated; the next click takes back the most recently queued suspend. Count ordinary casts
  // too, since a copy cannot be both cast and suspended, and exclude staged exile copies because
  // suspend is available only from hand.
  function toggleSuspend(decision, plan, name) {
    const realCopies = handCounts(decision)[name] || 0;
    const suspends = plan.filter(p => p.kind === 'suspend' && p.name === name).length;
    if (suspends < realCopies && plannedCount(plan, name) < castableCount(decision, name))
      return plan.concat({ name, kind: 'suspend' });
    const i = plan.map(p => p.kind === 'suspend' && p.name === name).lastIndexOf(true);
    if (i < 0) return plan;
    return plan.filter((_, j) => j !== i);
  }
  function leCount(plan) { return plan.filter(p => p.kind === 'le').length; }

  // How many lands may still be discarded to Land's Edge: lands in hand minus the one taken by a
  // queued land drop, minus those already queued, capped at lethal (mirrors the engine's enum cap).
  function leMax(decision, plan) {
    const le = decision && decision.lands_edge; if (!le) return 0;
    const avail = (le.lands_in_hand || 0) - planLands(plan).length;
    const lethal = le.rate > 0 ? Math.ceil((decision.opponent.life || 0) / le.rate) : 0;
    return Math.max(0, Math.min(avail, lethal));
  }

  // A queued SAC-OUTLET activation (Skirk Prospector / Siege-Gang / Pashalik). Tagged with a flag
  // rather than given its own `kind` so every existing renderer that special-cases kind==='activate'
  // (the planbar chip, the ⟳ badge, the "puts no card onto the battlefield" checks) keeps working
  // untouched; only the encoding differs. One entry == one creature sacrificed.
  function isSacOut(p) { return p.kind === 'activate' && !!p.sacout; }

  // The LineSpec verb a queued entry writes. Only an 'activate' entry can carry one other than
  // 'cast': the engine tags each activation with the verb CheckLine matches it by (see the
  // `verb` field in main.cpp's plan-action JSON). `sacout` predates the field, so an entry that
  // only carries the old flag still resolves to sacout=.
  //   act=        Krenko's tap, a loyalty ability, Call of the Wild            (orderNames match,
  //               and the plan must ACTIVATE it -- LineSpec::board_acts; a hand cast is cast=)
  //   sacout=     Skirk Prospector / Siege-Gang / Pashalik                     (LineSpec::sac_outlets)
  //   equip=      attach an Equipment to a creature, "<name>[#src][@host]"     (LineSpec::equips)
  //   attachall=  Balan's "attach all Equipment"                               (LineSpec::attach_all)
  //   sfput=      Stoneforge Mystic's put-from-hand (names the EQUIPMENT)      (LineSpec::sf_puts)
  //   auraswap=   Arcanum Wings' main-phase Aura swap (names the Aura IN)      (LineSpec::aura_swaps)
  //   jittemode=  Umezawa's Jitte counter-spend (names the MODE INT)           (LineSpec::jitte_modes)
  //   gyexile=    Deathrite Shaman's graveyard exile (names the MODE INT)      (LineSpec::gy_exiles)
  //   gyreturn=   Haven's sac-to-rebuy (names the RETURNED CARD, not the land)  (LineSpec::gy_returns)
  //   pod=        Birthing Pod's activation (names the FETCH; "(no fetch)" = sac only;
  //               the victim is picked via the choose-variant dialog)          (LineSpec::pods)
  //   ooze=       Scavenging Ooze's exile (names the EXILED graveyard card)    (LineSpec::ooze_exiles)
  //   channel=    Twinshot Sniper's from-HAND channel ability (names the card) (LineSpec::channels)
  //   suspend=    Lotus Bloom's from-HAND Suspend (names the card)             (LineSpec::suspends)
  //   eternalize= Timeless Witness's from-GRAVEYARD Eternalize (names the card) (LineSpec::eternalizes)
  //   unearth=    an Unearth activation from the GRAVEYARD (Hellspark Elemental; names the card;
  //               one entry per activation)                                 (LineSpec::unearths)
  //   adventure=  Brightcap Badger's adventure half (names the PARENT card)     (LineSpec::adventures)
  //   kicked=     Saproling Migration cast WITH its kicker paid (names the card)  (LineSpec::kickeds)
  //   facedown=   a morph card cast FACE DOWN for {3} (names the card)          (LineSpec::face_downs)
  //   facedownup= ...cast face down and turned face up at once (names the card) (LineSpec::face_down_ups)
  //   face_up=    turn a face-down permanent face up (names the REAL card)      (LineSpec::face_ups)
  //   blink=      Emiel / Eldrazi Displacer, "<outlet>[@<target m_number>]"    (LineSpec::blinks)
  //   taplife=    Wellwisher's "{T}: gain 1 life for each Elf" (names the SOURCE) (LineSpec::tap_lifes)
  //   landsearch= Evolving Wilds / Myriad Landscape / Khalni Heart Expedition crack (names the SOURCE;
  //               the lands are picked at resolution)                      (LineSpec::land_searches)
  //   untapact=   Crab Umbra / Galvanic Alchemist's grant / Staff of Domination / Seedcradle Witch,
  //               "<source>[#<source m_number>][@<target m_number>]"       (LineSpec::untap_acts)
  //   tapdraw=    Staff of Domination's "{5},{T}: draw" (names the SOURCE)  (LineSpec::tap_draws)
  //   selfping=   Stuffy Doll's "{T}: 1 damage to itself" (names the SOURCE)  (LineSpec::self_pings)
  //   tapping=    a tap pinger's manual "{T}: 1 damage" (Goblin Fireslinger / Cinder Pyromancer / Vulshok
  //               Sorcerer; names the SOURCE; a standalone segment, `alone`) (LineSpec::tap_pings)
  //   untaploop=  the closed-form untap LOOP on an untapper (same "#src@target" shape as untapact=;
  //               runs until the float funds the kill -- chunk C2b)        (LineSpec::untap_acts, loop)
  //   teampump=   a mana-costed team pump as a MAIN-PHASE activation (Assault Formation's "{2}{G}: +0/+1",
  //               Lathliss, Ezuri; human play only, ActivatePump mode 9; names the SOURCE; `repeatable`, so
  //               each extra click is its own segment)                     (LineSpec::team_pumps)
  // The verbs whose value is a MODE INT rather than a card name. Kept as a set so encodeLine has one
  // rule instead of a growing `v === 'jittemode' || v === 'gyexile' || ...` chain.
  const MODE_VERBS = { jittemode: true, gyexile: true, figure: true };
  // ...and the verbs whose value is a BOARD M_NUMBER rather than a card name or a mode int.
  //   equipallfree=  "attach every FREE loose Equipment to this creature", ONE engine action
  //                  covering N attaches                                  (LineSpec::equip_all_free)
  // It names the HOST's number because two Kor Duelists in play are genuinely different hosts --
  // the same reason `equip=` carries `@<host>` rather than trusting a by-name sub-decision.
  const NUM_VERBS = { equipallfree: true };
  function lineVerb(p) {
    if (p.fromExile) return p.kind === 'land' ? 'landexile' : 'castexile';
    if (p.fromTop && p.kind !== 'land') return 'casttop';
    // A CHANNEL entry is the one non-'activate' kind with its own verb: its source is a card in HAND
    // (so it is not a board activation) but it is not a cast either -- "{1}{R}, Discard this card"
    // plays the same card a different way, and `cast=` cannot say which.
    if (p.kind === 'channel') return 'channel';
    // ... and a CYCLE (cycle a card from HAND to draw, or into Unpredictable Cyclone's walk): the same
    // card played a different way, so `cast=` cannot say it. USER 2026-10-28: "Cycling should be a plan
    // item like any other." (LineSpec::cycles; a plan's cycle is matched only by this verb.)
    if (p.kind === 'cycle') return 'cycle';
    // ... and SUSPEND is the second: exiling the card from hand with time counters is an
    // alternative to casting it (CR 702.61a), and `cast=` cannot say which of the two was meant.
    if (p.kind === 'suspend') return 'suspend';
    // ... and ETERNALIZE (Timeless Witness) is activated from the GRAVEYARD -- neither a cast nor a
    // board activation, so it carries its own verb (names the graveyard card).
    if (p.kind === 'eternalize') return 'eternalize';
    // ... and UNEARTH (Hellspark Elemental), the same from-the-GRAVEYARD shape.
    if (p.kind === 'unearth') return 'unearth';
    if (p.kind !== 'activate') return 'cast';
    // A plain board activation (Frost Augur's look, Krenko's tap) writes `act=`, not `cast=`: the
    // engine keeps it in the same ordered multiset but requires the matched plan to ACTIVATE the
    // source, so a same-named copy in HAND cannot match instead. Snow seed 9 T3 (USER 2026-10-06):
    // `cast=Frost Augur` matched both, and the human got a "Frost Augur X?" dialog for nothing.
    const v = p.verb || (p.sacout ? 'sacout' : 'cast');
    // The closed-form untap LOOP (AccomplishedAlchemist chunk C2b) is an untapact= option flagged
    // untapLoop: it writes its own verb so a single activation and the loop never match each other.
    if (v === 'untapact' && p.untapLoop) return 'untaploop';
    return v === 'cast' ? 'act' : v;
  }

  // A multi-land plan (a Scale the Heights bonus drop) as the SEGMENTS the engine can accept: one
  // land-only segment per extra drop, then the final land WITH every cast. Lands go first so the
  // casts are paid off the full set of lands the human meant to play -- committing a cast segment
  // before its second land is what made "play two lands, then cast" unreachable. A single-land plan
  // returns exactly one segment == encodeLine(plan), so nothing else changes.
  // The plan split into the consecutive SEGMENTS the engine can accept, as plan-entry arrays.
  // Two independent reasons a line needs more than one:
  //   * two land drops (above), and
  //   * REPEATED activations of one repeatable ability. An engine Plan holds at most ONE activation
  //     of a given source, so "blink ten times" cannot be one plan -- but the main phase re-prompts
  //     after each commit, so ten consecutive one-activation segments IS the ten-activation turn.
  //     USER 2026-09-07: "if I click the ability 10 times I should get 10 activations (as part of
  //     the plan) rather than needing to commit line between each." The extra clicks split off here
  //     and advanceTo auto-commits them, so the human clicks ten times and commits ONCE.
  // Only repeats of the SAME source split: two DIFFERENT activations are what the engine's powerset
  // already enumerates together, so they stay in one segment exactly as they do today. A plan with
  // no repeat is partitioned identically to before -> every existing line and saved reference is
  // byte-identical.
  // ---- LINE MACROS (docs/design/viewer-line-macros.md) ---------------------------------------
  // A DEFERRED entry starts a new segment, and every entry after it goes in that segment (or a
  // later one). This is the ONE new primitive the two macro features need, and both need exactly
  // it -- for the same underlying reason:
  //
  //   * "Investigate & crack" -- the Clue does not EXIST while the Investigate is being committed,
  //     so the crack cannot be in the same line. It has to be validated against the decision the
  //     Investigate produces.
  //   * "repeat xN" -- an engine Plan holds at most ONE activation of a given source, and the
  //     `repeatable` split above only covers sources the engine tags repeatable (no {T}, no
  //     sacrifice: ActivateBlink and the Drain/ExileTop perm abilities -- src/main.cpp's
  //     `repeatable` emit). A {T} outlet like Mariposa's "{5},{T}: draw" is NOT tagged, because it
  //     genuinely cannot be activated twice -- until a blink untaps it. So the second iteration of
  //     a [draw, blink] block has to be its own segment, and nothing in the existing split says so.
  //
  // `defer` is therefore a statement about the QUEUE, not about the card, which is why it is a flag
  // on the entry rather than another engine-published predicate. No entry the viewer built before
  // this feature carries one, so every recorded line partitions exactly as it always did.
  function isDeferred(p) { return !!p.defer; }

  // IN QUEUE ORDER, ALWAYS (USER 2026-10-22: "The viewer should use exactly the order I give."). A new
  // segment starts exactly where an entry cannot join the one being built -- a DEFERRED entry, a repeat
  // of a repeatable source the segment already activates, a second land drop -- and every entry stays
  // where the human put it. This used to lift every extra land drop into a land-only segment AHEAD of
  // the line ("cast, land, bonus land" played both lands first) and to push every repeat of a source
  // behind the WHOLE segment ("blink, blink, cast X" ran X before the second blink).
  // A deferred entry at position 0 is the head of its own segment, so it starts nothing new (the old
  // recursion's "scan starts at 1"). Every returned entry is IDENTICAL (by object identity) to the one
  // in `plan` -- dropFirstSegment peels by identity. An empty plan is one empty segment ('pass').
  function segmentParts(plan) {
    const parts = [];
    let cur = [], seen = {}, hasLand = false;
    const flush = () => { if (cur.length) { parts.push(cur); } cur = []; seen = {}; hasLand = false; };
    (plan || []).forEach((p, i) => {
      const k = (p.kind === 'activate' && p.repeatable) ? (p.src || p.name) : null;
      // A CYCLE ends its segment: the engine's plan cycles AFTER its casts (the cycle seed's position), and
      // a plan holds one cycle, so "cast A, cycle B, cast C" commits as [A, cycle B] then [C] -- the queue
      // order, exactly. On a deck whose cycles are standalone plans (`alone`, stamped at queue time from
      // the decision's own plans) the cycle is a segment by itself.
      // A STANDALONE board activation (`alone`, published by the engine on the action: a tap pinger's manual
      // ping, `tapping=` -- the engine offers it only as a one-action plan) is a segment by itself the same way:
      // it starts one and ends one, so "tap Pyromancer, cast Bolt, tap it again" commits as three segments,
      // in the queued order.
      const aloneAct = q => q && q.kind === 'activate' && !!q.alone;
      const cut = (i > 0 && (isDeferred(p) || (p.kind === 'cycle' && p.alone) || aloneAct(p))) || (k && seen[k])
               || (p.kind === 'land' && hasLand)
               || (i > 0 && cur.length && (cur[cur.length - 1].kind === 'cycle' || aloneAct(cur[cur.length - 1])));
      if (cut) { flush(); }
      if (k) { seen[k] = true; }
      if (p.kind === 'land') { hasLand = true; }
      cur.push(p);
    });
    flush();
    return parts.length ? parts : [[]];
  }

  // A freshly played fetchland has no mana ability. Its activation becomes available only
  // after the land drop, and a fetched land can then pay the queued action. Split that
  // request into land, crack, continuation; the caller uses this only when validation found
  // the original line unpayable (or the known land+suspend enumeration gap). The offered
  // activation is the engine's evidence that the source really is crackable.
  function fetchManaRoute(decision, plan) {
    if (!Array.isArray(plan) || plan.length < 2 || plan[0].kind !== 'land') return null;
    const land = plan[0].name;
    const offered = ((decision && decision.plans) || []).some(p =>
      p.land === land && (p.actions || []).some(a =>
        a.card === land && a.verb === 'landsearch' && a.activate && a.fetch_mana));
    if (!offered) return null;
    // If the player already queued this crack, retain that action and its order. It must
    // run after the land drop, and any cast funded by it needs the following decision.
    if (plan[1].kind === 'activate' && plan[1].verb === 'landsearch'
        && (plan[1].src || plan[1].name) === land) {
      return [plan[0], Object.assign({}, plan[1], { defer: true }),
              ...(plan[2] ? [Object.assign({}, plan[2], { defer: true })] : []), ...plan.slice(3)];
    }
    if (plan.some(p => p.kind === 'activate' && p.verb === 'landsearch'
                    && (p.src || p.name) === land)) return null;
    return [plan[0], { name: land, src: land, kind: 'activate', verb: 'landsearch', defer: true },
            Object.assign({}, plan[1], { defer: true }), ...plan.slice(2)];
  }
  const fetchSuspendRoute = fetchManaRoute; // Keep the existing check's interface.
  function fetchAutoRoute(decision, plan, verdict, reason) {
    const needsFetch = (verdict === 'illegal' && /^can't pay\b/i.test(reason || ''))
      || (verdict === 'legal_not_enumerated' && plan && plan.length === 2
          && plan[1].kind === 'suspend');
    if (!needsFetch) return null;
    const played = fetchManaRoute(decision, plan);
    if (played) return played;
    // A fetch already on the battlefield can supply the queued spell, including
    // when another land is played after the fetch. The continuation is checked
    // on the post-fetch board, so a checkland can then enter untapped.
    // Take this route only with one distinct offered source; with several, the player may
    // need a particular search range and should choose the source explicitly.
    if (!plan || !plan.length) return null;
    const onBoard = new Set(((decision && decision.me && decision.me.battlefield) || []).map(p => p.name));
    const sources = new Set();
    for (const p of ((decision && decision.plans) || [])) {
      for (const a of (p.actions || [])) {
        if (a.fetch_mana && a.verb === 'landsearch' && a.activate && onBoard.has(a.card))
          sources.add(a.card);
      }
    }
    // A manually queued crack is the source itself. Split AFTER it; prepending another
    // activation would sacrifice the fetch once, then reject the stale duplicate.
    const first = plan[0];
    if (first.kind === 'activate' && first.verb === 'landsearch'
        && sources.has(first.src || first.name) && plan.length > 1)
      return [first, Object.assign({}, plan[1], { defer: true }), ...plan.slice(2)];
    if (plan.some(p => p.kind === 'activate' && p.verb === 'landsearch')) return null;
    if (sources.size !== 1) return null;
    const land = sources.values().next().value;
    return [{ name: land, src: land, kind: 'activate', verb: 'landsearch' },
            Object.assign({}, plan[0], { defer: true }), ...plan.slice(1)];
  }

  // A LAND QUEUED AFTER CASTS whose mana the line needs (USER 2026-11-19, Maze's End s7_gi6 T2: "Here is
  // another mana situation": Cliffgate, then Amulet of Vigor -> Simic Guildgate -> Burgeoning off the Gate's
  // {G}). The engine's validator pays a `landat=<k>` line on the LAND-FIRST board, so a land that only enters
  // untapped because of something cast before it (Amulet's untap, and in general any land whose entry depends
  // on the line so far) is priced tapped, and the legal line reads "can't pay". The engine itself reaches the
  // line in two steps: commit the casts before the land (a land=none plan), then the main phase re-prompts
  // with the land drop still available and the land enters on the real board. So split the line THERE: the
  // land and everything after it become the deferred continuation, and each half is validated on the board
  // it is really played on. Only when the failure is a payment AT OR AFTER the land (a cast before it that
  // cannot be paid fails identically in both readings -- CheckLine's "before the land" reject), and only on
  // the first segment's single land with a real action ahead of it. Returns the new plan, or null.
  function landAfterCastRoute(plan, verdict, reason, failedAction) {
    if (verdict !== 'illegal' || !/^can't pay\b/i.test(reason || '') || /before the land/i.test(reason || ''))
      return null;
    if (!Array.isArray(plan) || plan.length < 2) return null;
    const seg = segmentParts(plan)[0];
    const lands = seg.map((p, j) => (p.kind === 'land' ? j : -1)).filter(j => j >= 0);
    if (lands.length !== 1 || lands[0] === 0 || isDeferred(seg[lands[0]])) return null;
    const li = lands[0];
    if (!seg.slice(0, li).some(p => !isPreTap(p))) return null;
    const failed = String(failedAction || '').replace(/^[a-z_]+=/i, '');
    if (!failed || !seg.slice(li + 1).some(p => (p.src || p.name) === failed || p.name === failed)) return null;
    const land = seg[li];
    return plan.map(p => (p === land ? Object.assign({}, p, { defer: true }) : p));
  }

  // A drop-maker can make a land legal only AFTER its cast resolves. The current
  // main-phase menu cannot combine those two decisions when every old drop is
  // spent. Commit the prefix first, then validate the land on the new board.
  function grantedDropRoute(decision, plan, verdict, reason, failedAction) {
    if (verdict !== 'illegal' || landDropsLeft(decision) !== 0
        || !/land drop unavailable/i.test(reason || '')
        || !/^landafter=/.test(failedAction || '')) return null;
    const seg = segmentParts(plan || [])[0] || [];
    const li = seg.findIndex(p => p.kind === 'land');
    if (li <= 0 || isDeferred(seg[li])
        || failedAction !== 'landafter=' + seg[li].name
        || queuedLandGrants(decision, seg.slice(0, li)) <= 0) return null;
    const hand = (decision && decision.me && decision.me.hand) || [];
    if (!hand.some(h => h.name === seg[li].name && h.kind === 'land')) return null;
    return plan.map(p => p === seg[li] ? Object.assign({}, p, { defer: true }) : p);
  }

  // Repeat plan entries [from, to) `n` times in total (n=1 is a no-op), returning the new plan.
  // Each repetition after the first begins with a DEFERRED copy, so the repetitions commit as
  // consecutive segments -- exactly the sequence the human would have produced by clicking the
  // block out N times and committing between each, which is what keeps a macro'd game replayable
  // from its saved reference with no new protocol.
  //
  // Entries are COPIED (never shared), because `dropFirstSegment` peels by object IDENTITY: two
  // repetitions sharing one object would both vanish when the first segment committed.
  //
  // A REPETITION KEEPS THE BLOCK'S OWN INTERNAL BOUNDARIES. Only entry 0 of each repetition has its
  // `defer` FORCED on (it is the entry that starts the repetition's first line); every other entry
  // keeps whatever flag it already carried, because a boundary INSIDE the block is part of the
  // block's shape, not noise to normalise away.
  //
  // This used to write `{ defer: false }` on every non-first entry, and that was the EDF loop bug
  // (2026-09-11). The block the user repeats is the Kitchen loop, which is queued as a FUSED
  // "Investigate & crack" plus a blink -- and the crack is DEFERRED by construction, because the
  // Clue does not exist while the Investigate is being committed. Clearing that flag on the copies
  // collapsed every iteration after the first into ONE line:
  //
  //      want   cast=Kitchen                | cast=Clue Token;blink=Eldrazi Displacer@42*1
  //      got    cast=Kitchen;cast=Clue Token;blink=Eldrazi Displacer@42*1        <- illegal
  //
  // which is exactly the one-line form test/scenarios/edf_fused_clue_needs_two_lines.json pins as
  // ILLEGAL ("'Clue Token' is not in hand"). So iteration 1 committed, iteration 2 was rejected, the
  // chain stopped, and the game picked up a reject it can never be saved as a clean reference with.
  function repeatBlock(plan, from, to, n) {
    const block = plan.slice(from, to);
    if (!block.length || !(n > 1)) { return plan; }
    const out = plan.slice(0, to);
    for (let r = 1; r < n; ++r) {
      block.forEach((p, j) => {
        out.push(j === 0 ? Object.assign({}, p, { defer: true }) : Object.assign({}, p));
      });
    }
    return out.concat(plan.slice(to));
  }

  // ---- LOOP: repeat the last K COMMITTED segments (docs/design/viewer-line-macros.md) ----------
  // `repeatBlock` above repeats what is still QUEUED, so it has to be set up before the first
  // iteration is committed. The loop the EDF player actually grinds is discovered by playing it:
  // activate Kitchen, blink a Drake to untap, crack the Clue -- and only THEN "do that again, twenty
  // times". By that point the queue is empty and the block exists only as committed history.
  //
  // So this takes the SEGMENTS that were committed (each an array of the plan entries that made up
  // one line) and rebuilds them as a queue block. The head of every segment is deferred, which is
  // what makes the block commit back as the same K lines rather than one fused line -- the same
  // primitive, applied to a boundary that is already known rather than one being invented.
  //
  // A segment's entries are COPIED, and the copy drops `num` for the HAND kinds: that field is the
  // m_number of the specific hand copy the entry was stamped with (stampPlanNums), which belongs to
  // the frame it was queued on. A board id -- a `pretap`'s permanent, an activation's source, an
  // equip/enchant host -- is the human's declared choice and is kept verbatim, so a looped `tap=`
  // token names the same land it named the first time.
  const HAND_KINDS = { land: true, nonpermanent: true, permanent: true, vial: true,
                       retrace: true, channel: true, suspend: true, cycle: true };
  function loopBlock(segments, n) {
    const flat = [];
    (segments || []).forEach(seg => (seg || []).forEach((p, j) => {
      const c = Object.assign({}, p);
      if (HAND_KINDS[c.kind]) { delete c.num; }
      if (j === 0) { c.defer = true; }
      flat.push(c);
    }));
    if (!flat.length || !(n > 0)) { return []; }
    return n > 1 ? repeatBlock(flat, 0, flat.length, n) : flat;
  }

  // Is a committed segment one the loop may repeat? A LAND DROP and a LAND'S EDGE discard are
  // once-per-turn resources, so a second iteration is a line the engine simply rejects -- the
  // control is not offered rather than offered and then refused, exactly as for `repeatBlock`.
  //
  // A `pretap` is NOT refused here, and that is the one place this differs from the queue-time
  // Repeat. There the block has never been played, so a tap naming a specific untapped copy is a
  // guess about a board that does not exist yet. Here the segment ALREADY committed once, and the
  // loop being repeated is usually the very thing that untaps that land again -- so the honest
  // answer is to replay the human's declared tap and let the per-iteration validation say no if the
  // board really has moved, rather than to withhold the control from every hand-paid loop.
  function segmentLoopable(seg) {
    return !!(seg && seg.length) && !seg.some(p => p.kind === 'land' || p.kind === 'le');
  }

  // The `need=<COLOURS>` token for a committing segment: the non-generic pips every entry STILL
  // QUEUED behind it wants, deduped to a letter set. "" when the continuation is empty or wants
  // nothing specific, in which case the caller emits no token at all and the engine's untap pick is
  // byte-identical to before.
  //
  // `pipsOf` is supplied by the caller because the two entry classes read their pips from different
  // published fields: an ACTIVATION from its enumerated action's `cost_pips`, a hand CAST from the
  // hand card's `cost` display string. Keeping the lookup out here is what makes this testable.
  function untapNeed(remaining, pipsOf) {
    const seen = {};
    (remaining || []).forEach(p => {
      const s = pipsOf(p) || '';
      for (const ch of s) { if ('WUBRGC'.indexOf(ch) >= 0) { seen[ch] = true; } }
    });
    // A FIXED alphabet order, so the same continuation always produces the same token -- a saved
    // reference replays the string byte-for-byte, and two orderings of one queue cannot disagree.
    return 'WUBRGC'.split('').filter(c => seen[c]).join('');
  }
  function untapNeedToken(remaining, pipsOf) {
    const s = untapNeed(remaining, pipsOf);
    return s ? 'need=' + s : '';
  }

  // ---- THE STATED REST (docs/design/viewer-partial-line-payment-2026-12-25.md, step 2) -----------------------
  // What the human still plans behind the committing segment reaches the engine as `rest=` tokens in the commit's
  // "**" list (src/ai/HumanStatedRest.h): `rest=<kind>/<ref>/<cost>/<name>`, kind cast | land | act | cycle | atk |
  // tok, ref "" (by name) | "<num>" (that object) | "@<k>" (the object rest item k makes). The engine's line payer
  // keeps the rest payable when it pays the segment. It is a DEMAND only: nothing in it is ever performed, the human
  // still commits each segment, and a deviation forces nothing. USER 2026-12-25: "we should have defaults for this and
  // only use it when needed. If the user doesn't choose the engine can just do so." So every planned item is an
  // optional override, and an empty rest sends no token: the commit is byte-identical to before.
  //
  // Two sources, in this order: the LATER queued segments (they commit after this one by the chain) and the PLANNED
  // list (`planned`: entries that commit nothing -- an attack, a card a tutor will find, the permanent a queued cast
  // makes, a token, a graveyard card, a known top card, a hand card held for after a draw). A planned item is
  //   { kind: 'cast'|'land'|'act'|'cycle'|'atk'|'tok', name, num?, cost?, bindNum?, bindPlanned?, label? }
  // `num` names an existing object; `bindNum` the hand card a queued cast puts onto the battlefield (its permanent
  // keeps the card's number); `bindPlanned` (index into `planned`) the object an earlier planned item makes.
  // Library ORDER is hidden: a top-N look (Impulse, Ancient Stirrings) cannot be named ahead.
  const REST_KINDS = { cast: 1, land: 1, act: 1, cycle: 1, atk: 1, tok: 1 };
  function restToken(kind, ref, cost, name) {
    if (!REST_KINDS[kind] || !name) { return null; }
    return 'rest=' + kind + '/' + (ref == null ? '' : String(ref)) + '/' + (cost || '') + '/' + name;
  }
  // A real queue entry as a rest item, or null for a kind the rest does not price (a tap, a Vial put, a Land's Edge
  // discard...: they add no demand). `info.activationCost(p)` / `info.cyclingCost(name)` supply costs as text.
  function queueEntryRestItem(p, info) {
    if (!p || isPreTap(p) || p.sacMana) { return null; }
    const i = info || {};
    if (p.kind === 'land') { return p.fromTop || p.fromExile ? null : { kind: 'land', name: p.name, num: p.num || 0 }; }
    if (p.kind === 'cycle') { return { kind: 'cycle', name: p.name, num: p.num || 0, cost: i.cyclingCost ? i.cyclingCost(p.name) : '' }; }
    if (p.kind === 'activate') {
      const src = p.src || p.name;
      return { kind: 'act', name: src, num: p.srcNum || 0, cost: i.activationCost ? i.activationCost(p) : '' };
    }
    const v = lineVerb(p);
    if (v === 'cast' && (p.kind === 'permanent' || p.kind === 'nonpermanent')) {
      return { kind: 'cast', name: p.name, num: p.num || 0 };
    }
    return null;
  }
  // The `rest=` tokens of a commit: `later` = the queued entries behind the committing segment, `planned` = the
  // planned list. [] when there is nothing to state (the commit then carries no token at all).
  function restTokens(later, planned, info) {
    const items = [];
    (later || []).forEach(p => { const it = queueEntryRestItem(p, info); if (it) { items.push(it); } });
    const off = items.length;
    const out = items.map(it => restToken(it.kind, it.num > 0 ? it.num : '', it.cost, it.name));
    (planned || []).forEach(it => {
      let ref = '';
      if (it.bindPlanned != null && it.bindPlanned >= 0) { ref = '@' + (off + it.bindPlanned); }
      else if (it.bindNum > 0) { ref = it.bindNum; }
      else if (it.num > 0) { ref = it.num; }
      out.push(restToken(it.kind, ref, it.cost, it.name));
    });
    return out.filter(t => t != null);
  }
  // After a commit: the planned items the committed segment REALISED leave the list (the first planned item of the
  // same kind and name per committed entry); an `atk` item leaves once combat is over (`afterCombat`). A planned item
  // bound to one that left is unbound (`bindPlanned` re-based, or dropped to a by-name lookup).
  function pruneRest(planned, committed, afterCombat) {
    const list = (planned || []).map(it => Object.assign({}, it));
    const gone = new Set();
    (committed || []).forEach(p => {
      const it = queueEntryRestItem(p, {});
      if (!it) { return; }
      const k = list.findIndex((q, j) => !gone.has(j) && q.kind === it.kind && q.name === it.name);
      if (k >= 0) { gone.add(k); }
    });
    if (afterCombat) { list.forEach((q, j) => { if (q.kind === 'atk') { gone.add(j); } }); }
    const remap = []; let n = 0;
    list.forEach((q, j) => { remap[j] = gone.has(j) ? -1 : n++; });
    return list.filter((q, j) => !gone.has(j)).map(q => {
      if (q.bindPlanned != null && q.bindPlanned >= 0) {
        const r = remap[q.bindPlanned];
        if (r == null || r < 0) { delete q.bindPlanned; } else { q.bindPlanned = r; }
      }
      return q;
    });
  }
  // Removing planned item k also removes the items bound to it (transitively), as a queued host takes its dependents.
  function removePlannedAt(planned, k) {
    const list = planned || [];
    const drop = new Set([k]);
    let grew = true;
    while (grew) {
      grew = false;
      list.forEach((q, j) => { if (!drop.has(j) && q.bindPlanned != null && drop.has(q.bindPlanned)) { drop.add(j); grew = true; } });
    }
    const remap = []; let n = 0;
    list.forEach((q, j) => { remap[j] = drop.has(j) ? -1 : n++; });
    return list.filter((q, j) => !drop.has(j)).map(q => {
      const c = Object.assign({}, q);
      if (c.bindPlanned != null && c.bindPlanned >= 0) { c.bindPlanned = remap[c.bindPlanned]; }
      return c;
    });
  }
  // The activated abilities an oracle text prints, as { cost, taps, text }: every line "<cost>: <effect>" whose cost
  // holds a mana or tap symbol. `cost` keeps the mana symbols and {T}, in printed order ("{3}{T}"); the words of a cost
  // (sacrifice, discard, return) are kept in `text` only. Reminder text in parentheses and bracketed modelling notes
  // are ignored. A mana ability ("{T}: Add {G}.") is listed too; the caller decides whether to offer it.
  function oracleAbilities(oracle) {
    const out = [];
    String(oracle || '').split('\n').forEach(raw => {
      const line = raw.replace(/\[[^\]]*\]/g, '').replace(/\([^)]*\)/g, '').trim();
      const c = line.indexOf(':');
      if (c <= 0) { return; }
      const head = line.slice(0, c);
      const syms = head.match(/\{[^}]*\}/g) || [];
      if (!syms.length) { return; }
      // A cost is symbols, commas and cost words only: "Cycling {U}" or "Equip {2}" style keyword lines have no colon.
      if (/[.]/.test(head)) { return; }
      out.push({ cost: syms.join(''), taps: syms.indexOf('{T}') >= 0, text: line,
                 mana: /:\s*Add\b/.test(line) });
    });
    return out;
  }
  // The cycling cost an oracle text prints ("Cycling {U}" -> "{U}", "Cycling—Pay 2 life" -> ""), or null for none.
  function oracleCyclingCost(oracle) {
    const m = /(^|\n)\s*Cycling\s*(\{[^\n(]*?\})?(?=[\s(—-]|$)/.exec(String(oracle || ''));
    if (!m) { return null; }
    return ((m[2] || '').match(/\{[^}]*\}/g) || []).join('');
  }
  function plannedLabel(it, planned) {
    const v = { cast: 'cast', land: 'play', act: 'activate', cycle: 'cycle', atk: 'attack with', tok: 'make' }[it.kind] || it.kind;
    const from = it.from ? ' (' + it.from + ')' : '';
    const bound = it.bindPlanned != null && it.bindPlanned >= 0 && planned && planned[it.bindPlanned]
      ? ' of the ' + planned[it.bindPlanned].name + ' planned' : (it.bindNum > 0 ? ' (from the queued cast)' : '');
    return v + ' ' + it.name + (it.cost ? ' ' + it.cost : '') + from + bound;
  }

  // ---- FUSED "investigate & crack" ------------------------------------------------------------
  // The engine's CLUE-FUSION doctrine (fuse create+spend, payability-gated) is a SEARCH shortcut and
  // is explicitly excluded from human play -- "the viewer keeps per-action blinking and its explicit
  // FINISH plan" (DecisionProviders.cpp's EdfAutoGoOffAfterCasts note). This is the human-queue
  // analogue of the same idea: one gesture, two queued entries, no engine change at all.
  //
  // It has to be TWO entries rather than one fused line token because the Clue is not on the
  // battlefield while the Investigate is being committed -- there is no `cast=Clue Token` for the
  // engine to match yet. The crack is therefore DEFERRED: it validates against the decision the
  // Investigate produces, where the Clue is real, individually addressable and (having no {T} in its
  // sac cost) crackable the same turn. Both halves encode exactly as a hand-clicked pair would.
  //
  // `srcName` is the Investigate source (Conservatory / Kitchen); `verb`/`mode` come from the
  // enumerated action as for any other activation, so a future investigate source with its own verb
  // needs no change here.
  var CLUE_TOKEN = 'Clue Token';
  function fusedInvestigateEntries(srcName, opt) {
    const o = opt || {};
    return [
      { name: srcName, src: srcName, kind: 'activate', verb: o.verb || 'cast',
        mode: o.mode != null ? o.mode : null, fuse: 'clue' },
      // The crack. `defer` puts it in the NEXT segment; `fused` marks it as the tail of a fused
      // gesture so the plan bar can render the pair as one chip and remove them together.
      { name: CLUE_TOKEN, src: CLUE_TOKEN, kind: 'activate', verb: 'cast',
        defer: true, fused: 'clue' }
    ];
  }
  // Removing either half of a fused pair removes both: half a fused gesture is an Investigate whose
  // Clue is never cracked (or a crack with nothing to crack), and neither is what the human asked
  // for. Returns the new plan.
  //
  // DEPENDENTS GO WITH THEIR HOST (USER 2026-12-15): removing a queued PERMANENT also removes every
  // queued entry that points at it -- an Aura dropped on a land queued in the same line (Utopia
  // Sprawl on the Forest being played), an Equip onto a creature being cast, a spell or tap aimed at
  // it -- and, transitively, whatever points at those. Before, the dependent stayed queued aimed at a
  // card no longer in the line; the board draws an attachment inside its host's group, so with the
  // host gone it vanished from the board and could only be removed from the plan bar ("It probably
  // should remove automatically"). Only entries that PUT a permanent onto the battlefield (land,
  // permanent, vial) can be hosts: their `num` is the hand copy's m_number, which the permanent
  // keeps. Other entries' `num`s (a pretap's, an activation's) name permanents already on the board,
  // which no plan removal makes disappear, so they never cascade.
  const HOST_KINDS = { land: true, permanent: true, vial: true };
  const DEP_FIELDS = ['target', 'srcNum', 'hostNum', 'blinkTarget', 'untapTarget'];
  function fusedPartner(plan, i) {
    const p = plan[i];
    if (!p) { return -1; }
    if (p.fuse === 'clue') { return plan.findIndex((q, k) => k > i && q.fused === 'clue'); }
    if (p.fused === 'clue') {
      for (let k = i - 1; k >= 0; --k) { if (plan[k].fuse === 'clue') { return k; } }
    }
    return -1;
  }
  function removeFusedAt(plan, i) {
    if (!plan[i]) { return plan; }
    const drop = new Set();
    const add = k => {
      if (k < 0 || drop.has(k)) { return false; }
      drop.add(k);
      const j = fusedPartner(plan, k);
      if (j >= 0) { drop.add(j); }
      return true;
    };
    add(i);
    for (let changed = true; changed; ) {
      changed = false;
      const gone = new Set();
      drop.forEach(k => { const q = plan[k]; if (q && HOST_KINDS[q.kind] && q.num != null) { gone.add(q.num); } });
      if (!gone.size) { break; }
      plan.forEach((q, k) => {
        if (drop.has(k)) { return; }
        const dep = DEP_FIELDS.some(f => q[f] != null && gone.has(q[f]))
                 || (q.kind === 'pretap' && gone.has(q.num));
        if (dep && add(k)) { changed = true; }
      });
    }
    return plan.filter((q, k) => !drop.has(k));
  }
  function encodeSegments(plan) { return segmentParts(plan).map(encodeLine); }
  // The plan entries left after the FIRST segment commits -- what stays queued while the chain runs.
  // Idempotent by construction: re-partitioning the remainder peels exactly one more segment, so the
  // caller can just call it once per accepted segment.
  function dropFirstSegment(plan) {
    const first = segmentParts(plan)[0] || [];
    return plan.filter(p => first.indexOf(p) < 0);
  }

  // The "#<equipment m_number>@<host m_number>" suffix an `equip=` token carries. Both halves are
  // OPTIONAL and each is omitted when the viewer does not know it:
  //   * `srcNum` — which copy is being attached. Absent when the Equipment is not on the battlefield
  //     yet, i.e. a cast-and-equip queued by dragging the card straight from HAND: the permanent it
  //     becomes has no m_number to name until the cast resolves. The engine reads 0 as "any".
  //   * `target` — the host the human dropped it on. Always present for a drag.
  // Stamping them is what makes two same-named creatures (or two copies of one Equipment) separable:
  // the engine's `equip` sub-decision keys on the host NAME, so without these the variants share a
  // signature and all but one are silently dropped -- the second Kor Duelist could not be equipped
  // at all (user-reported, KittyEquipment seed 6). No MTG card name contains '#' or '@'.
  function equipIds(p) {
    return (p.srcNum ? '#' + p.srcNum : '') + (p.target ? '@' + p.target : '');
  }

  // The "@<blinked creature m_number>" suffix a `blink=` token carries. Same reason equipIds exists:
  // the outlet's NAME is not the decision -- blinking a Peregrine Drake (refill five lands) and
  // blinking anything else both read `blink=Emiel the Blessed`, so without the target the engine
  // matches whichever variant sorted first and the human's pick is silently discarded. Omitted (read
  // as "any") when the viewer somehow has no target, which keeps a legacy line parsing.
  // ...and a "*<count>" tail for the FINISH plan (the go-off: run the loop N times and cash the
  // sinks). No MTG card name contains '*'.
  //
  // THE COUNT IS EMITTED FOR *EVERY* BLINK, INCLUDING 1 -- it used to be written only for count > 1,
  // and that omission is what produced the phantom "pick one of 2" dialog on every single Emiel /
  // Displacer activation (USER, seed 11 T6: "spammed by dialogs that shouldn't exist ...
  // Emiel the Blessed X? / X=1 / X=6"). The chain: under human play the enumerator deliberately
  // offers TWO blink actions -- the single activation and one sized FINISH count (TurnSolver.cpp's
  // fold_fanout / MTG_PLAY_FINISH_PLAN) -- while CheckLine's BlinkAssign treats a count of 0 as a
  // WILDCARD. A countless `blink=Emiel the Blessed@42` therefore matched BOTH plans, CheckLine
  // returned `choose`, and the viewer rendered the pair as an X question. Emiel has no {X} in its
  // cost at all (`blink_cost: "{3}"`), so that dialog asked about an internal batching artifact --
  // exactly what the play-viewer decision principle says must never interrupt the player.
  //
  // Saying "*1" makes an ordinary click UNAMBIGUOUS, so it accepts straight through with no dialog,
  // and the bulk affordance stays exactly where the user wants it: the explicit COMBO OFF button,
  // which encodes its own "*N". Nothing is lost by being explicit -- multi-activation is expressed
  // by clicking K times (segmentParts splits those into K one-blink segments, each now writing
  // "*1"), not by this token. Engine-side back-compat is untouched: BlinkAssign's 0 == wildcard
  // still stands, so every saved reference's countless `blink=` string keeps matching what it
  // always matched. This file is loaded only by the play viewer, so no engine or search path can
  // reach it -- budgeted search play is byte-identical by construction.
  function blinkIds(p) {
    return (p.blinkTarget ? '@' + p.blinkTarget : '')
         + (p.blinkCount > 0 ? '*' + p.blinkCount : '');
  }

  // The "#<source m_number>@<target m_number>" suffix an `untapact=` token carries -- equipIds' shape.
  // The SOURCE number matters here where it does not for a blink: two Staffs of Domination, or two
  // Crab Umbras on two creatures, share a name, and a tapped Staff costs {1} more to reuse than an
  // untapped one. The TARGET is the decision (which creature to untap). Either omitted = any.
  function untapIds(p) {
    return (p.untapSrc ? '#' + p.untapSrc : '') + (p.untapTarget ? '@' + p.untapTarget : '');
  }

  // ---- MANUAL TAP/PAY (docs/design/viewer-manual-tap-pay.md) ---------------------------------
  // A 'pretap' entry is a board mana source the human tapped BY HAND for a specific face, so the
  // engine's payment spends that unit instead of allocating one itself. It is not a play: it never
  // enters the cast multiset, it takes no plan action, and a line with none of them encodes exactly
  // as it always did. `num` is the PERMANENT's m_number (which copy), `color` one of W U B R G C --
  // or, for a mana-CONVERSION source's fed output, several of them ("UR" for Izzet Signet, "UU" /
  // "UR" / "RR" for Cascade Bluffs; the engine publishes them as `tap_fed`), written verbatim the
  // same way: `tap=Izzet Signet#20:UR`. A one-letter face encodes exactly as it always did.
  //
  // The token text is produced HERE and nowhere else, because it is written into two different
  // arguments -- the `--validate-line` spec and the `--cast-order` full-order list -- and the
  // engine parses both with one reader (ParseHumanPreTapToken). Two producers is how the two
  // arguments would come to disagree about the same tap.
  //
  // `auraColors` is the human's colour for each ANY-COLOUR land Aura on the host (Fertile Ground,
  // Trace of Abundance -- "adds an additional one mana of any color"), appended as '+<C>' suffixes
  // in the engine's AnyColorLandAuras order: `tap=Brushland#7:W+U`. ABSENT WHEN EMPTY, which is what
  // keeps every line ever recorded encoding byte-for-byte as it did -- the engine reads a token with
  // no '+' exactly as before (the bonus credits as `wild`). The '+' is only ever written INSIDE the
  // colour field, past the final ':', so a card name containing one is unaffected.
  function isPreTap(p) { return p.kind === 'pretap'; }
  function preTapToken(p) {
    const ac = (p.auraColors || []).filter(c => c);
    return 'tap=' + p.name + '#' + (p.num || 0) + ':' + (p.color || '')
         + (ac.length ? '+' + ac.join('+') : '');
  }

  // LAND-DROP POSITION (engine Plan::land_slot, 2026-10-15). Does this decision offer ANY line that
  // plays its land AFTER a cast -- after all of them (`land_after_casts`) or right after a landfall
  // cast in the middle (`land_slot`)? Only a deck holding a landfall card ever does, and only on a
  // turn where a cast can put a landfall permanent onto the battlefield; everywhere else this is
  // false and a queued land encodes as `land=` exactly as it always did.
  function offersLandAfter(decision) {
    return !!(decision && Array.isArray(decision.plans)
              && decision.plans.some(pl => pl && (pl.land_after_casts || pl.land_slot)));
  }
  // An entry that encodes into the engine's LineSpec::casts (a `cast=` or `act=` token) -- what a
  // `landat=<k>` position counts. Mirrors encodeLine's cast filter exactly.
  function isSpecCast(p) {
    return p && p.kind !== 'land' && p.kind !== 'le' && p.kind !== 'vial' && p.kind !== 'retrace'
        && !isPreTap(p) && (lineVerb(p) === 'cast' || lineVerb(p) === 'casttop' || lineVerb(p) === 'castexile' || lineVerb(p) === 'act');
  }
  // The queued land's POSITION, from where it sits in the queue: '' = first (before every cast),
  // 'all' = after every cast, or the number of casts before it (`landat=<k>`). Only a land queued
  // AFTER a cast on a decision that offers positioned lines (`after`, stamped by queueCard) is
  // positioned at all; every other land is land-first, exactly as before.
  // A KAROO (bounce land) whose position the decision offers (engine Plan::land_slot <= -2, published
  // as `karoo_before`, 2026-10-22): the engine plays it AFTER the casts by default, and any earlier
  // point is a real line ("Selesnya Sanctuary, then Rest for the Weary for 8"). Its queue position IS
  // its timing: queued with casts still to come it encodes `landat=<k>` (k = the casts before it, 0 =
  // before every cast); queued after every cast it is the plain `land=` (the after-the-casts default).
  function karooPositionsOffered(decision, name) {
    return !!(decision && Array.isArray(decision.plans)
              && decision.plans.some(pl => pl && pl.land === name && pl.karoo_before));
  }
  // EVERY LAND's queue position is its timing (USER 2026-10-22: "The viewer should use exactly the order I
  // give. Same for everything else in the viewer."). It used to be read only on a decision that offered a
  // positioned line (`after`, stamped by queueCard on landfall turns) -- everywhere else "cast Sol Ring,
  // then play the Forest" encoded `land=` and the engine played the Forest first. The engine now matches
  // a legal position the menu does not enumerate against the land-first plan (TurnSolver::CheckLine) and
  // realises the queued position through the "**" side channel (sequenceTokens), so the line says where
  // the land goes on every deck. A land queued FIRST still encodes `land=`, exactly as it always did.
  function landPosition(plan, l) {
    if (l && l.karoo) {
      const i = plan.indexOf(l);
      const before = plan.slice(0, i).filter(isSpecCast).length;
      const later  = plan.slice(i + 1).filter(isSpecCast).length;
      return later === 0 ? '' : String(before);
    }
    if (!l) return '';
    const i = plan.indexOf(l);
    const before = plan.slice(0, i).filter(isSpecCast).length;
    const later  = plan.slice(i + 1).filter(isSpecCast).length;
    if (before === 0) return '';
    return later === 0 ? 'all' : String(before);
  }
  // A queued entry that is a cast/activation the land could come AFTER (not a land, pretap, LE discard).
  function isCastLike(p) { return p && p.kind !== 'land' && p.kind !== 'le' && p.kind !== 'pretap'; }

  // ---- THE HUMAN'S WHOLE SEQUENCE (the "**" --cast-order list, 2026-10-22) ---------------------
  // USER: "The viewer should use exactly the order I give. Same for everything else in the viewer." The
  // "*" list carried the queued casts and board activations, and only when the matched plan's actions
  // were exactly the queued names; the land, a Land's Edge discard, a sac-land cast, a retrace, Krenko's
  // tap, a declared sac-for-mana, a suspend, a convoke tap and a land-search crack all ran in canonical
  // passes of their own, and a plan holding one implicit action lost the activation order entirely.
  // This is the committing SEGMENT as the engine's TurnSolver::ApplyHumanSequencePin reads it: one token
  // per queued entry, IN QUEUE ORDER, `<verb>=<name>` with the LineSpec verb the entry writes (so the
  // engine can tell an `act=` of the Augur in play from a `cast=` of the copy in hand), `land=` /
  // `landtop=` for the drop and `le=` for one Land's Edge discard, and the manual taps' own `tap=` tokens
  // in place. The name is the plan ACTION's card -- the line value, except for the verbs whose value
  // names a TARGET (gyreturn / pod / ooze name the returned / fetched / exiled card; the action is the
  // source's).
  // ...and WHICH play the entry is, in every detail the viewer knows, so the engine never has to pick
  // between two same-named candidates (review 2026-10-22): `#<n>` the permanent the activation was
  // clicked on / the Equipment (srcNum), `@<n>` the equip host / the blinked creature / the
  // equip-all host, `*<n>` a blink's count, `+kicked` / `+adventure` a cast's mode. The engine
  // (TurnSolver::ApplyHumanSequencePin) matches on all of it, and REFUSES a step that still could mean
  // two different plays rather than guess. No MTG card name contains '#', '@' or '*'.
  // A MANA sac outlet's click (`sacMana`: Skirk Prospector, a Utopia Mycon's Saproling sac -- the engine's
  // `sac_mana`) is a PAYMENT, not a step (USER 2026-10-22): it writes no token (null, filtered out by
  // sequenceTokens) and counts as no step; its sacrifices pay for the casts that need them. The line
  // string keeps its `sacout=` (CheckLine matches the plan with the burst by it).
  function sequenceToken(p) {
    if (p && p.sacMana) return null;
    // A CYCLE is a step like any other (`cycle=<name>`); it always ENDS its segment (segmentParts), which is
    // where the engine runs a plan's cycle -- after the line's casts.
    if (p && p.kind === 'cycle') return 'cycle=' + p.name;
    if (isPreTap(p)) return preTapToken(p);
    if (p.kind === 'land') return (p.fromExile ? 'landexile=' : p.fromTop ? 'landtop=' : 'land=') + p.name + (p.fromExile ? '#' + p.num : '');
    if (p.kind === 'le') return 'le=' + p.name;
    if (p.kind === 'vial') return 'vial=' + p.name;
    // A Lurrus graveyard cast is queued as a retrace-kind entry flagged `gycast` (same graveyard
    // source, same canonical pass), and writes its own verb.
    if (p.kind === 'retrace') return (p.gycast ? 'gycast=' : 'retrace=') + p.name;
    const v = lineVerb(p);
    const card = (v === 'gyreturn' || v === 'pod' || v === 'ooze') ? (p.src || p.name) : p.name;
    // An activated untapper (untapact= / untaploop=) carries its source and target as untapSrc /
    // untapTarget -- the same `#src@target` its line token writes (untapIds).
    const target = p.target || p.blinkTarget || p.untapTarget || (v === 'equipallfree' ? p.hostNum : 0);
    const srcNum = (v === 'cast' || v === 'casttop' || v === 'castexile')
      ? (p.castCardNumber || 0) : (p.untapSrc || p.srcNum || 0);
    return v + '=' + card
         + (srcNum ? '#' + srcNum : '')
         + (target ? '@' + target : '')
         + (v === 'blink' && p.blinkCount > 0 ? '*' + p.blinkCount : '')
         + (p.kicked ? (p.kickCount > 0 ? '+kickedx' + p.kickCount : '+kicked') : '')
         + (p.adventure ? '+adventure' : '')
         // BUYBACK (CR 702.27): the bought-back cast of a hand card, the kicker shape (`+buyback`).
         + (p.buyback ? '+buyback' : '')
         + (p.freeManaSourceNumber != null ? '+owm' + p.freeManaSourceNumber : '')
         // MORPH: the face-down cast (1) / face-down then turned up at once (2) -- the engine's
         // HumanStepMatches compares Action::face_down exactly, so a hard cast says nothing.
         + (p.faceDown === 2 ? '+facedownup' : p.faceDown === 1 ? '+facedown' : '');
  }
  function sequenceTokens(seg) { return (seg || []).map(sequenceToken).filter(t => t != null); }

  // ONE-AT-A-TIME PICKS IN THE ORDER THEY WERE CLICKED (cleanup discard, London bottoming; USER
  // 2026-10-22: "The viewer should use exactly the order I give."). The engine asks one decision per
  // card and reads a HAND INDEX, against a hand the previous pick already shrank (the card is erased in
  // place, so the rest keep their relative order). `picks` are ORIGINAL hand indices in click order;
  // the result re-bases each onto the hand as it stands at its own decision: an earlier pick at a LOWER
  // index shifts it down by one. (The viewer used to sort the picks into descending index order, which
  // needs no re-basing but applies them in an order nobody chose.)
  function shrinkingIndices(picks) {
    const out = [];
    (picks || []).forEach((p, k) => {
      let shift = 0;
      for (let j = 0; j < k; ++j) { if (picks[j] < p) { ++shift; } }
      out.push(p - shift);
    });
    return out;
  }
  // How many STEPS a segment holds (every entry but a manual tap, which is a payment, not a step). The
  // viewer pins a segment of two or more: a single step has no order to keep.
  function sequenceSteps(seg) { return (seg || []).filter(p => !isPreTap(p) && !p.sacMana).length; }
  // Does a committing segment carry a "**" pin? Two or more steps (an order to keep), or a manual tap
  // (a payment with a position). index.html adds the continuation's `need=` on top.
  function sequencePinned(seg) { return sequenceSteps(seg) >= 2 || (seg || []).some(p => isPreTap(p) || p.freeManaSourceNumber != null || p.fromExile); }
  // The line a segment is VALIDATED with: encodeLine's line plus, when the segment is pinned, its "**"
  // sequence as `seq=<step>|<step>|...` -- so the engine previews the commit in exactly the order it will
  // apply (src/main.cpp ValidateHumanSequence) and rejects a step that cannot be done where it was
  // queued, with its reason, instead of the commit dropping it. Tokens never contain ';' or '|'.
  // `need` (optional): the continuation's `need=<COLOURS>` token the commit's pin carries -- passed here
  // too, so the sequence the validation previews is the pin the commit sends, token for token.
  // `rest` (optional): the commit's `rest=` tokens (restTokens) -- they ride the pin too, so the preview pays the
  // segment as the commit will.
  function validationLine(seg, need, rest) {
    const line = encodeLine(seg || []);
    const r = rest || [];
    if (!(sequencePinned(seg) || need || r.length)) { return line; }
    const toks = sequenceTokens(seg);
    return line + ';seq=' + (need ? toks.concat([need]) : toks).concat(r).join('|');
  }

  // THE LIBRARY TOP AS A LAND SOURCE (engine Plan::land_from_top, Courser of Kruphix, 2026-10-15).
  // The engine publishes me.library_top ONLY while a revealer is ours; `playable_land` says the top may
  // be played as the land drop (a land under a play-from-top permanent). The cap on queueing it is 1 --
  // it is one card -- and it is NEVER counted among the hand copies (castableCount reads the hand).
  function topLandOffered(decision, name) {
    const t = decision && decision.me && decision.me.library_top;
    return !!(t && t.playable_land && (name == null || t.name === name));
  }

  function encodeLine(plan) {
    // A land queued AFTER every cast encodes as `landafter=` -- "cast Rampaging Baloths, then play the
    // Forest" -- on every deck now (landPosition: the queue position is the timing, 2026-10-22).
    // A land queued from the library TOP (`fromTop`, Courser) encodes as `landtop=` -- `land=` keeps
    // meaning a HAND copy, so every saved reference replays unchanged -- and its timing rides the
    // `landat=all` modifier (`landafter=` names a hand copy only).
    // A land queued BETWEEN two casts (`after`, with a cast still to come) encodes its position as
    // `landat=<k>` -- k = the casts before it, in click order (CheckLine maps k onto the engine's
    // Plan::land_slot, which counts landfall casts) -- "cast Khalni, play the Forest, cast Rampant
    // Growth with its mana". After every cast it stays `landafter=` (hand) / `landat=all` (top).
    const parts = []; const l = planLand(plan); const pos = landPosition(plan, l);
    if (l && l.fromExile) { parts.push('landexile=' + l.name + '#' + l.num); if (pos) parts.push('landat=' + pos); }
    else if (l && l.fromTop) { parts.push('landtop=' + l.name); if (pos) parts.push('landat=' + pos); }
    else if (l && pos === 'all') parts.push('landafter=' + l.name);
    else if (l) { parts.push('land=' + l.name); if (pos) parts.push('landat=' + pos); }
    // Taps first: they are what the rest of the line is paid from.
    for (const p of plan) if (isPreTap(p)) parts.push(preTapToken(p));
    for (const p of plan) if (p.kind !== 'land' && p.kind !== 'le' && p.kind !== 'vial' && p.kind !== 'retrace' && !isPreTap(p) && (lineVerb(p) === 'cast' || lineVerb(p) === 'casttop' || lineVerb(p) === 'castexile' || lineVerb(p) === 'act')) parts.push(lineVerb(p) + '=' + p.name);
    for (const p of plan) if (p.kind === 'vial') parts.push('vial=' + p.name);
    for (const p of plan) if (p.kind === 'retrace') parts.push((p.gycast ? 'gycast=' : 'retrace=') + p.name);
    // ADVENTURE (CR 715) rides ALONGSIDE its own `cast=`, not instead of it -- the adventure half is
    // genuinely a cast of that hand card, so the entry keeps its ordinary kind and the cast loop
    // above has already emitted `cast=<parent>`. This token only says WHICH MODE, which is why it is
    // a flag on a normal cast entry rather than a kind of its own like channel/suspend (those are
    // not casts at all). The engine compares the adventure set unconditionally, so omitting the
    // token means "cast the creature".
    for (const p of plan) if (p.adventure) parts.push('adventure=' + p.name);
    // KICKER (CR 702.33) rides alongside its own `cast=` for exactly the adventure reason above:
    // kicking IS a cast of that hand card, just a dearer one, so the cast loop has already emitted
    // `cast=<name>` and this token only says WHICH MODE. Compared unconditionally by the engine, so
    // omitting it means "do not kick".
    for (const p of plan) if (p.kicked) parts.push('kicked=' + p.name + (p.kickCount > 0 ? ' x' + p.kickCount : ''));
    // MORPH (CR 702.37a) -- the kicked= shape again: a face-down cast IS a cast of that hand card
    // (the cast loop already wrote `cast=<name>`), so this only names the MODE. Compared
    // unconditionally by the engine; omitting it means the HARD (face-up) cast.
    // BUYBACK (CR 702.27 -- Sprout Swarm, Capsize, Whispers of the Muse, Spell Burst): the kicker shape
    // once more. Paying buyback IS a cast of that hand card at a dearer cost, so `cast=<name>` is already
    // written and this token only names the MODE. Compared unconditionally by the engine (LineSpec::
    // buybacks): omitting it means "do not pay buyback", so a plain click never raises a buyback dialog.
    for (const p of plan) if (p.buyback) parts.push('buyback=' + p.name);
    for (const p of plan) if (p.faceDown === 1) parts.push('facedown=' + p.name);
    for (const p of plan) if (p.faceDown === 2) parts.push('facedownup=' + p.name);
    // Board activations that are neither a hand cast nor a pass need their own verb -- a line made
    // up ONLY of them used to encode as 'pass' (CheckLine stage 0). MODE_VERBS name the MODE INT,
    // every other verb names a card.
    for (const p of plan) {
      if (isPreTap(p)) continue;               // already emitted above, and it has no verb
      const v = lineVerb(p);
      if (v === 'cast' || v === 'casttop' || v === 'castexile' || v === 'act') continue;   // emitted in clicked order with the casts
      parts.push(v + '=' + (MODE_VERBS[v] ? String(p.mode)
                            : NUM_VERBS[v] ? String(p.hostNum || 0)
                            : p.name)
                 + (v === 'figure' && p.srcNum ? '#'+p.srcNum : '')
                 + (v === 'equip' ? equipIds(p) : v === 'blink' ? blinkIds(p)
                    : (v === 'untapact' || v === 'untaploop') ? untapIds(p) : ''));
    }
    const n = leCount(plan); if (n > 0) parts.push('landsedge=' + n);
    return parts.length ? parts.join(';') : 'pass';
  }

  // KICKER (CR 702.33 -- Saproling Migration): the pure state transition behind index.html's
  // "⊕ kicked" badge. Same split queueCard uses below -- the GUI keeps the guards and the hint text,
  // the plan edit lives HERE so a headless check can drive it (test/viewer_linebuild_check.js).
  // That split is the point: the kicker shipped unusable on 2026-10-16 because its only missing
  // piece was a GUI branch, and nothing in this repo's gates drives index.html.
  //
  // Kicking is NOT a second way to play the card, the way channel / suspend / adventure are: it is
  // the SAME spell at a dearer cost (an ADDITIONAL cost, CR 601.2b -- it adds to the total, it does
  // not replace it). So the badge toggles the kicker onto a cast rather than appending one:
  //   * nothing of this name queued -> append a kicked cast, so one click works from an empty plan
  //   * an UNKICKED queued cast     -> promote the LAST one IN PLACE ("kick the one I just queued")
  //   * every queued cast kicked    -> WRAP to none
  // Appending ONLY when nothing of this name is queued is what makes the gesture safe. The two modes
  // share a hand slot, so with one copy in hand `cast=X;cast=X;kicked=X` matches no enumerated plan
  // and the commit dead-ends with nothing for the human to act on; this cannot build that line.
  //
  // The last branch WRAPS rather than demoting one, which is not a detail: demoting the last kicked
  // copy would leave the NEXT click re-promoting that very entry, so with two copies queued the plan
  // oscillated between 2 and 1 kicked and an all-kicked line could never get back to unkicked. The
  // count is therefore the gesture -- 0 -> 1 -> 2 -> 0 over n queued casts -- which is this GUI's
  // standing idiom for a repeated click on one affordance, and reads off the badge's "xN".
  // Returns { plan, action }, action being 'kicked' | 'unkicked' | 'queued' for the GUI's hint.
  // MULTIKICKER / SQUAD (Joraga Warcaller, Galadhrim Brigade; kmax > 0): this branch CYCLES the kick count of
  // the last queued cast, 0 -> 1 -> ... -> kmax -> 0 (kickCount; encodeLine writes `kicked=<name> xK` and
  // `+kickedx<K>`). The GUI no longer uses it for a multikick card -- the badge opens a "how many times?"
  // dialog that calls setKickCount below (USER 2026-11-27: the cycling "works, but I would consider it
  // non-intuitive ... It's probably better just to pop up a dialog"). Kept for the single-kicker path and
  // for any caller that still wants the cycle.
  function toggleKicker(plan, name, kind, kmax) {
    const idxs = plan.map((p, i) => ({ p, i }))
                     .filter(x => x.p.name === name && isSpecCast(x.p) && lineVerb(x.p) === 'cast')
                     .map(x => x.i);
    if (kmax > 0) {
      if (!idxs.length) { plan.push({ name, kind, kicked: true, kickCount: 1 }); return { plan, action: 'queued' }; }
      const last = plan[idxs[idxs.length - 1]];
      const k = last.kicked ? (last.kickCount || 1) : 0;
      if (k < kmax) { last.kicked = true; last.kickCount = k + 1; return { plan, action: 'kicked' }; }
      delete last.kicked; delete last.kickCount;
      return { plan, action: 'unkicked' };
    }
    if (!idxs.length) { plan.push({ name, kind, kicked: true }); return { plan, action: 'queued' }; }
    const un = idxs.filter(i => !plan[i].kicked);
    if (un.length) { plan[un[un.length - 1]].kicked = true; return { plan, action: 'kicked' }; }
    idxs.forEach(i => { delete plan[i].kicked; });
    return { plan, action: 'unkicked' };
  }

  // BUYBACK (CR 702.27): the plan edit behind index.html's "⟲ buyback" badge. toggleKicker's first two
  // branches, for its reason (paying buyback is the SAME spell at a dearer cost, so the badge sets the
  // MODE of a queued cast rather than adding a second way to play the card):
  //   * nothing of this name queued -> append a bought-back cast
  //   * an UNBOUGHT queued cast     -> buy back the LAST one IN PLACE
  // and one that is buyback's own: when every queued cast of the name is already bought back, the card
  // is coming BACK TO HAND, so the next click buys it back AGAIN -- a new bought-back cast DEFERRED to
  // its own segment (it can only be cast once the previous copy has resolved and returned). That is the
  // repeat gesture (USER 2026-12-15: "We probably should have a way to loop it as well"); `⟲ Repeat ×N`
  // on the queued cast does the same N times. A queued cast is taken back with its chip's ✕.
  // Returns { plan, action }, action being 'bought' | 'again' | 'queued' for the GUI's hint.
  function toggleBuyback(plan, name, kind) {
    const idxs = queuedCastIdxs(plan, name);
    if (!idxs.length) { plan.push({ name, kind, buyback: true }); return { plan, action: 'queued' }; }
    const un = idxs.filter(i => !plan[i].buyback);
    if (un.length) { plan[un[un.length - 1]].buyback = true; return { plan, action: 'bought' }; }
    plan.push({ name, kind, buyback: true, defer: true });
    return { plan, action: 'again' };
  }

  // MULTIKICKER / SQUAD DIALOG (Joraga Warcaller, Galadhrim Brigade): the plan edit behind index.html's
  // "how many times to kick?" dialog. Sets the kick count of ONE queued cast of `name` to exactly k
  // (k = 0 = the unkicked cast) -- the same no-duplicate contract as toggleKicker, for its reason (both
  // modes share a hand slot, so a second entry would build `cast=X;cast=X;kicked=X xK`):
  //   * nothing of this name queued -> append a cast kicked k times (k = 0: a plain cast)
  //   * otherwise                   -> set the count on the queued cast at position `which` among this
  //                                    name's queued casts (default: the LAST one, toggleKicker's target),
  //                                    so with two copies queued each can carry its own K.
  // A board activation or a land of the same name is never a cast and is never edited (isSpecCast).
  // Returns { plan, action }, action being 'queued' | 'kicked' | 'unkicked' for the GUI's hint.
  // The plan indices of the queued CASTS of `name` (not a same-named activation or land), in queue order:
  // the entries setKickCount's `which` counts over, and the ones the dialog shows a row for.
  function queuedCastIdxs(plan, name) {
    return plan.map((p, i) => ({ p, i }))
               .filter(x => x.p.name === name && isSpecCast(x.p) && lineVerb(x.p) === 'cast')
               .map(x => x.i);
  }
  function setKickCount(plan, name, kind, k, which) {
    const n = Math.max(0, Math.floor(+k || 0));
    const idxs = queuedCastIdxs(plan, name);
    if (!idxs.length) {
      plan.push(n > 0 ? { name, kind, kicked: true, kickCount: n } : { name, kind });
      return { plan, action: 'queued' };
    }
    const w = (which != null && which >= 0 && which < idxs.length) ? which : idxs.length - 1;
    const e = plan[idxs[w]];
    if (n > 0) { e.kicked = true; e.kickCount = n; return { plan, action: 'kicked' }; }
    delete e.kicked; delete e.kickCount;
    return { plan, action: 'unkicked' };
  }

  // MORPH (CR 702.37a -- Den Protector, Hystrodon, Blistering Firecat): the pure state transition behind
  // index.html's "▽ face down" / "▽↑ down+up" badges. toggleKicker's contract exactly, for its reason: the
  // hard cast, the face-down cast ({3}, mode 1) and the face-down cast turned face up at once (mode 2) are
  // all casts of the SAME hand card under one name, so the badge sets the MODE of a queued cast rather than
  // appending a second one (with one copy in hand `cast=X;cast=X;facedown=X` matches nothing).
  //   * nothing of this name queued          -> append a cast in `mode`
  //   * a queued cast NOT in `mode`          -> switch the LAST one to `mode`
  //   * every queued cast already in `mode`  -> WRAP: all back to the hard cast
  // Returns { plan, action }, action being 'set' | 'cleared' | 'queued' for the GUI's hint.
  function toggleFaceDown(plan, name, kind, mode) {
    const m = mode === 2 ? 2 : 1;
    const idxs = plan.map((p, i) => ({ p, i }))
                     .filter(x => x.p.name === name && isSpecCast(x.p) && lineVerb(x.p) === 'cast')
                     .map(x => x.i);
    if (!idxs.length) { plan.push({ name, kind, faceDown: m }); return { plan, action: 'queued' }; }
    const other = idxs.filter(i => plan[i].faceDown !== m);
    if (other.length) { plan[other[other.length - 1]].faceDown = m; return { plan, action: 'set' }; }
    idxs.forEach(i => { delete plan[i].faceDown; });
    return { plan, action: 'cleared' };
  }

  // Queue (or, for a land, toggle) one card into the plan. Returns the resulting plan array (the
  // land branch reassigns it, so callers must use the return value). The GUI's own main-phase /
  // busy guard stays in index.html's wrapper; this is the pure state transition.
  // `fromTop` (Courser of Kruphix): the land clicked is the revealed library TOP, not a hand copy. A
  // top Forest and a hand Forest are DIFFERENT entries (the engine branches them: different library,
  // different hand), so the toggle below matches on (name, source), and the top's cap is the single
  // card itself (topLandOffered), never the hand count.
  function queueCard(decision, plan, name, kind, fromTop, exileNumber) {
    if (exileNumber > 0 && kind !== 'land') {
      const grants = (((decision || {}).me || {}).exile_cards) || [];
      const card = grants.find(c => c.number === exileNumber && c.name === name && c.playable);
      if (!card) return plan;
      const index = plan.findIndex(p => p.fromExile && p.num === exileNumber);
      if (index >= 0) { plan.splice(index, 1); return plan; }
      plan.push({name, kind, fromExile: true, num: exileNumber, castCardNumber: exileNumber});
      return plan;
    }
    if (fromTop && kind !== 'land') {
      const t = decision && decision.me && decision.me.library_top;
      if (!t || !t.playable_spell || t.name !== name) return plan;
      const i = plan.findIndex(p => p.fromTop && p.kind !== 'land' && p.name === name);
      if (i >= 0) { plan.splice(i, 1); return plan; }
      plan.push({ name, kind, fromTop: true });
      return plan;
    }
    if (kind === 'land') {
      const lands = planLands(plan);
      const top = !!fromTop;
      const exile = exileNumber > 0;
      const exiledCard = exile && decision && decision.me && (decision.me.exile_cards || []).find(c => c.number === exileNumber && c.name === name && c.playable && c.kind === 'land');
      if (exile && !exiledCard) return plan;
      const same = lands.filter(p => p.name === name && !!p.fromTop === top && !!p.fromExile === exile && (!exile || p.num === exileNumber));
      const cap = exile ? 1 : top ? (topLandOffered(decision, name) ? 1 : 0) : castableCount(decision, name);
      // A top that is not a playable land right now (no play-from-top permanent, a spell on top, or
      // a stale click after the top changed) queues NOTHING -- not even as a "this land instead".
      if (top && cap === 0) return plan;
      // With a SPARE land drop (a Scale the Heights bonus) and a spare copy in hand, another land is
      // an ADDITION, not a correction -- replacing the queued one silently ate the extra drop (viewer
      // issue #7). At the ordinary one drop the old rules stand: the same land toggles off, a
      // different one means "actually, this land instead". Removing one of two queued lands is the
      // plan chip's ✕ / drag-back, as for any other queued entry.
      // The land's TIMING follows the click order: queued after a cast, on a decision that offers
      // land-after lines (offersLandAfter), it is played AFTER the casts (`landafter=`). A deck that
      // never offers one pushes exactly the {name, kind} entry it always did.
      const landEntry = () => {
        const e = (offersLandAfter(decision) && plan.some(isCastLike))
          ? { name, kind, after: true } : { name, kind };
        if (exile) { e.fromExile = true; e.num = exileNumber; }
        if (top) e.fromTop = true;   // absent for a hand land: the entry is exactly what it always was
        if (karooPositionsOffered(decision, name)) e.karoo = true;   // its queue position is its timing
        return e;
      };
      if (lands.length < landDropsLeft(decision) + queuedLandGrants(decision, plan) && same.length < cap) {
        plan.push(landEntry());
      } else if (same.length) {
        const cur = same[same.length - 1];
        plan = plan.filter(p => p !== cur);                                    // toggle that land off
      } else { plan = plan.filter(p => p.kind !== 'land'); plan.push(landEntry()); }
      // A queued land drop consumes a land that can no longer feed Land's Edge -> trim excess.
      while (leCount(plan) > leMax(decision, plan)) { const i = plan.map(p => p.kind).lastIndexOf('le'); if (i < 0) break; plan.splice(i, 1); }
    } else {
      // A SUSPEND-ONLY card (Lotus Bloom: no mana cost; the engine stamps `suspend_only` on the hand
      // card) cannot be cast, only suspended (USER 2026-10-22), so every play of its thumb -- click,
      // double-click, drag -- queues the SUSPEND, exactly as its badge does. It used to queue a plain
      // `cast=`, which the "**" sequence could not match to the card's only action.
      const hc = ((decision && decision.me && decision.me.hand) || []).find(c => c.name === name);
      if (hc && hc.suspend_only) {
        const n = plan.filter(p => p.kind === 'suspend' && p.name === name).length;
        if (n < castableCount(decision, name)) plan.push({ name, kind: 'suspend' });
        return plan;
      }
      if (plannedCount(plan, name) - plan.filter(p => p.fromTop && p.name === name).length
          < castableCount(decision, name)) plan.push({ name, kind });
      // BUYBACK: every copy is queued, but a BOUGHT-BACK cast returns its card to hand, so the card can
      // be cast again once that cast has resolved -- in a later segment (deferred). Queued casts that
      // were NOT bought back stay spent. Nothing changes for a plan without a bought-back cast.
      else if (plan.some(p => p.buyback && p.name === name && isSpecCast(p))
               && plan.filter(p => p.name === name && isSpecCast(p) && !p.buyback && !p.fromTop).length
                  < castableCount(decision, name)) plan.push({ name, kind, defer: true });
    }
    return plan;
  }

  // Give every queued entry the m_number of the hand copy it will become, so a card queued THIS
  // turn is itself a drop target for a same-turn attachment: drag Rancor onto the Bogle you are
  // casting, or Wild Growth onto the land you are PLAYING. Mutates `plan` in place.
  //
  // Two things here are the fix rather than tidying, and both are why it lives in this file:
  //   * it walks the WHOLE plan, not just the entry queueCard appended. Queueing a land can REPLACE
  //     a previously queued one, which leaves the plan the same LENGTH -- and the caller's old
  //     "only if the plan grew" guard therefore never stamped that land.
  //   * it includes LANDS. They were excluded outright, so a land drop could never host an Aura
  //     queued in the same line: the only way to enchant a land you were playing was to commit the
  //     line and enchant it in the NEXT one (USER, 2026-09-04: "Technically I can commit line and
  //     then add it, but it would be easier if I could do it in one step").
  // The engine always offered the line -- `land=Aether Hub;cast=Wild Growth` enumerates with
  // enchant_target = the land's own m_number, which is exactly the number its hand copy carries --
  // so this was a missing affordance in the GUI, never a missing plan.
  function stampPlanNums(decision, plan) {
    const hand = (((decision || {}).me || {}).hand) || [];
    const used = new Set(plan.filter(p => p.num != null).map(p => p.num));
    plan.forEach(p => {
      // 'pretap' names a permanent ALREADY on the battlefield, so its `num` is a board id, not a
      // hand card's -- it is never stamped and never consumes one (it also always arrives stamped).
      if (p.num != null || p.kind === 'le' || p.kind === 'pretap') return;
      // A library-TOP land (Courser) is the revealed top card, never a hand copy: its number is the
      // engine's me.library_top.number, so a land Aura can still be dropped on it in the same line.
      if (p.fromExile) {
        const c = ((((decision || {}).me || {}).exile_cards) || []).find(c => c.number === p.castCardNumber);
        if (c) { p.num = c.number; used.add(c.number); }
        return;
      }
      if (p.fromTop) {
        const t = (((decision || {}).me || {}).library_top) || null;
        if (t && t.name === p.name && !used.has(t.number)) { p.num = t.number; used.add(t.number); }
        return;
      }
      const hc = hand.find(c => c.name === p.name && !used.has(c.num));
      if (hc) { p.num = hc.num; used.add(hc.num); }
    });
    return plan;
  }

  // ---- Choose-variant dimension walk (the multi-sub-decision picker) -------------------------
  // Lives here, not inline in index.html, for the same reason queueCard does: it decides how many
  // dialogs a committed line produces, and that was un-testable while it sat in the page. Viewer
  // issue #13 was reported as "Crop Rotation + Sylvan Scrying only let me choose ONE land" -- the
  // engine offers both dimensions (verified: 144 variants, 12 lands each), so any regression here
  // silently eats a human decision while every engine-side check stays green.
  // `free` (Maelstrom Archangel pay-vs-bank) is asked FIRST among the per-spell dimensions: it
  // decides how much mana the rest of the line has, so every later sub-decision reads in that
  // context. `modal` (Unite the Coalition's mode split) sits where the old generic `x` sub used to.
  // `sacrifice` (Natural Order's additional cost) is NO LONGER EMITTED as a sub (2026-09-17) — the
  // victim is a RESOLUTION-time board click now, like a loyalty ability's target below. It used to
  // sit at 0.75, ahead of `tutor`, on the theory that the victim gates the fetch ("a sacrificed
  // Worldspine Wurm shuffles itself back into the library and only then is a legal target"). That
  // coupling was never real: CollectActions builds the tutor candidate list ONCE and crosses it with
  // the victim list, so every victim sees the same fetch options. Asking at resolution instead is
  // what lets you sacrifice a creature THE SAME LINE CAST — the queue-time set was a snapshot of the
  // pre-plan board. The key stays in the table below only so a stale saved line does not reorder.
  // `activations` (Call of the Wild / a Minotaur pump's repeat count) sits where the old generic `x`
  // sub did; it is that action's own count, coupled to nothing.
  // `equip` (which creature an Equipment attaches to) and `jitte` (which counter mode) sit with the
  // other per-action target picks.
  // `bestow` sits just ahead of `enchant`: the mode decides whether an enchant target is asked at
  // all (the creature mode has none), so asking the host first would offer a dimension that the
  // other mode does not have (the gating reason `sacrifice` USED to be asked before `tutor`).
  // `replicate` (how many extra token copies a Sliver spell pays for) is asked LAST among the
  // per-spell dimensions for the same reason `free` is asked first: it is the one that consumes
  // whatever mana the rest of the line left, so every earlier pick reads in a fixed context and the
  // count is chosen against what is actually spare.
  // `loyalty` (WHICH loyalty ability of a planeswalker) sits just ahead of the attachment picks for
  // the same gating reason `bestow` does: it decides what the rest of the line even means, and its
  // TARGET is not asked here at all (a loyalty ability that targets is board-clicked at resolution).
  // It used to be unlisted, i.e. priority 9 -- behind `enchant` at 1.5 -- and Oko's +1 target rode
  // the `enchant` key, so the dialog asked "Oko, Thief of Crowns ->? / leave it unattached /
  // Faeburrow Elder / Deathrite Shaman": an attach question standing in for the ability choice
  // (2026-09-02 item 2). The engine no longer emits that sub, and the ability is asked first.
  // `devour` (how many creatures a Mycoloth-class cast eats as it enters) sits with the other
  // per-spell counts, just ahead of `replicate`: it consumes BODIES rather than mana, so unlike
  // replicate it does not want to be read against what the rest of the line left spare -- and it
  // decides how many victims the resolution-time board click will then ask for.
  // `color` (which colour a sac-for-mana outlet floats) is asked LAST of all, behind every count.
  // It is the only dimension that is purely a MEANS: the colour matters solely because some cast in
  // the line consumes it, so every other dimension -- what is cast, what X is, how many bodies are
  // eaten -- determines what the colour needs to be, and asking it first would be asking the human
  // to fix a variable whose constraint has not been stated yet. Asked last, it is usually already
  // collapsed to a single choice by the picks above and never surfaces at all, which is the point:
  // at candidate-B Fungus seed 12 T4 this axis alone was 76% of the emitted plan menu (151 of 200
  // slots, one play appearing 18 times) purely because it had no dimension to live in.
  // `pumptarget` (WHICH creature Kessig Wolf Run's "+X/+0" lands on) is a per-action target pick like
  // `equip`, so it is asked before that pump's `x`.
  const SUBKIND_PRI = { borosmode: -2, face: -1, fetch: 0, free: 0.5, sacrifice: 0.75, exprovote: 0.8, exprotake: 0.9, tutor: 1, loyalty: 1.3,
                        bestow: 1.4, enchant: 1.5, equip: 1.5, pumptarget: 1.5, untapland: 1.5, borostarget: 1.5, jitte: 1.6, x: 2, activations: 2,
                        modal: 2.5, soulfire: 3, crackle: 4, splice: 5, devour: 5.5, replicate: 6,
                        color: 7, pitch: 9.5 };   // pitch: Fury's evoke-exile card, after its `evoke` mode (9)
  function subKindPri(k) { return SUBKIND_PRI[k] === undefined ? 9 : SUBKIND_PRI[k]; }
  // REPEATED KEYS (USER 2026-11-19, Maze's End reference 4: "I cannot choose the second search target
  // if I activate 2 maze's end"). Every dimension key is "<card name> <relation>", so a line that
  // activates or casts the SAME card twice -- two Maze's End, two Rancors, two copies of one tutor --
  // carries TWO subs under ONE key, one per action. The walk used to read only the FIRST sub of a key
  // (subOf = filter()[0]), so the second action's choice was never asked: after the first pick every
  // remaining variant agreed on that first sub, nextDimension returned null, and stepChoose's
  // defensive branch committed remaining[0] -- whatever target the engine happened to list second.
  // It also could not reach every pair: CheckLine's dedup signature SORTS the tokens, so plans that
  // differ only in which copy gets which target collapse to ONE variant whose sub order is the
  // representative's, and "first sub = Heap Gate" filtered out every {Heap Gate, X} variant that
  // happened to list X first.
  // So a key's subs within one variant are a MULTISET, and the walk CONSUMES them: a pick of `c` for
  // key K keeps the variants with an unconsumed K-sub equal to `c` and marks that one sub used (on a
  // shallow COPY -- the caller's full variant list stays pristine for Back/replay). The next question
  // on K then offers whatever the remaining variants still hold, so {A, B} is reachable as A-then-B
  // and as B-then-A. For a key that occurs ONCE per variant this is exactly the old behaviour.
  // A key is asked only while it DISCRIMINATES (some offered choice is missing from some remaining
  // variant): a single variant holding {Heap Gate, Simic Guildgate} offers two values but has
  // nothing left to decide, and Maze's End's redundant "searches" sub (same value as its "→" sub)
  // must not be re-asked once "→" has settled it.
  function usedOf(v) { return v._usedSubs || []; }
  function liveSubs(v, key) {
    const used = usedOf(v);
    return (v.subs || []).map((s, i) => ({ s, i })).filter(z => z.s.key === key && used.indexOf(z.i) < 0);
  }
  function subOf(v, key) { const z = liveSubs(v, key)[0]; return z ? z.s : undefined; }
  function choiceOf(v, key) { const s = subOf(v, key); return s ? s.choice : '—'; }
  // Every choice this variant can still answer for `key` ('—' when it has no unconsumed sub there).
  function choicesOf(v, key) { const z = liveSubs(v, key); return z.length ? z.map(y => y.s.choice) : ['—']; }

  // The next dimension to ask about, given the variants still in play: the highest-priority one
  // that still has MORE THAN ONE distinct choice and whose answer narrows the set. null => nothing
  // left to disambiguate. `dim.nth` / `dim.of` say which occurrence of a repeated key this is
  // ("Maze's End → (2 of 2)"); `of` is 1 for an ordinary single-occurrence dimension.
  function nextDimension(remaining) {
    const keys = [];
    remaining.forEach(x => (x.subs || []).forEach(s => {
      if (!keys.some(k => k.key === s.key)) keys.push({ key: s.key, kind: s.kind });
    }));
    keys.sort((a, b) => subKindPri(a.kind) - subKindPri(b.kind));
    for (const k of keys) {
      const seen = [];
      remaining.forEach(x => {
        const live = liveSubs(x, k.key);
        // `num` (the m_number the choice names, 0 when it names no board object) rides along so the
        // caller can auto-resolve a dragged attach target by IDENTITY -- two same-named creatures
        // produce two choices whose display strings differ only by the engine's " #k" suffix.
        if (!live.length) { if (!seen.some(z => z.choice === '—')) seen.push({ choice: '—', card: '', num: 0 }); return; }
        live.forEach(({ s }) => {
          if (!seen.some(z => z.choice === s.choice)) seen.push({ choice: s.choice, card: s.card || '', num: s.num || 0 });
          // `suggested` (enchant only): the engine's Aura host ranking picks this host for at least one
          // remaining variant's plan class (MarkSuggestedAuraHosts). A MARK, never an order: the
          // choices keep their first-seen order, which reference replays depend on.
          if (s.suggested) { const z = seen.find(z => z.choice === s.choice); if (z) z.suggested = true; }
        });
      });
      if (seen.length < 2) continue;
      const narrows = seen.some(c => remaining.some(x => choicesOf(x, k.key).indexOf(c.choice) < 0));
      if (!narrows) continue;
      let nth = 1, of = 1;
      remaining.forEach(x => {
        const all = (x.subs || []).filter(s => s.key === k.key).length;
        const used = all - liveSubs(x, k.key).length;
        if (all > of) of = all;
        if (used + 1 > nth) nth = used + 1;
      });
      return { dim: { key: k.key, kind: k.kind, nth, of }, choices: seen };
    }
    return null;
  }
  // Keep the variants that can answer `choice` for `key`, CONSUMING the matched sub (see the
  // repeated-key note above). Returns shallow copies; never mutates the input variants.
  function filterByChoice(remaining, key, choice) {
    const out = [];
    remaining.forEach(x => {
      const live = liveSubs(x, key);
      if (choice === '—') { if (!live.length) out.push(x); return; }
      const hit = live.find(z => z.s.choice === choice);
      if (hit) out.push(Object.assign({}, x, { _usedSubs: usedOf(x).concat([hit.i]) }));
    });
    return out;
  }

  // How many dimensions REMAIN to be asked (including the current one) -- drives the "step N of M"
  // counter, which is what makes two identical-looking 12-land grids tellable apart.
  function dimensionsRemaining(remaining) {
    let n = 0, cur = remaining;
    while (n < 16) {
      const d = nextDimension(cur);
      if (!d) break;
      n++;
      cur = filterByChoice(cur, d.dim.key, d.choices[0].choice);
    }
    return n;
  }

  // ---- `dig` frames that are NOT digs -------------------------------------------------------------
  // The engine's dig chooser (examined cards + legal indices, -1 declines) is reused by ~30 questions that
  // have nothing to do with looking at the top of the library: Manabond's end-step yes/no, the off-main
  // Maze's End activation, Burgeoning's put, Emperor Mihail's {1}, Herald's Horn's reveal, ... (USER
  // 2026-11-19: "Message for Manabond makes no sense: Dig — Manabond (end step): put 3 land(s), discard 4
  // card(s) / Look at the top 1 cards — put one highlighted card into your hand ..."). The question is read
  // off the frame's `source` tag, or its `role` for the sites whose source is a bare card name (the source
  // is the frame's replay identity, so those carry the role beside it -- core/GameLogger.h DigRoleScope).
  // Returns null for a frame this table does not cover (index.html keeps its own special cases and the
  // genuine dig wording), else { shape: 'yesno' | 'pick', title, body, yes, no } -- for 'yesno' the reply
  // is 0 = yes / -1 = no; for 'pick' the tiles are the legal examined cards and `no` labels the -1 button
  // (a MANDATORY pick's -1 takes the AI's pick, so it is labelled that way, never "take nothing").
  function digPrompt(d) {
    const src = String((d && d.source) || '');
    const role = String((d && d.role) || '');
    const ex = (d && d.examined) || [];
    const first = ex[0] ? String(ex[0].name || '') : '';
    const pl = (n, w) => `${n} ${w}${n === 1 ? '' : 's'}`;
    const strip = re => src.replace(re, '').trim();
    let m;
    if ((m = src.match(/^Manabond \(end step\): put (\d+) land\(s\), discard (\d+) card\(s\)$/))) {
      const L = +m[1], D = +m[2];
      return { shape: 'yesno', title: 'Manabond — your end step',
               body: `Reveal your hand and put all ${pl(L, 'land card')} from it onto the battlefield, then discard ` +
                     (D ? `the remaining ${pl(D, 'card')}?` : 'your hand (nothing else is in it)?'),
               yes: `Yes — put ${pl(L, 'land')} onto the battlefield` + (D ? `, discard ${D}` : ''),
               no: 'No — keep my hand' };
    }
    if ((m = src.match(/^Maze's End: activate (.*) \(search for a Gate\)\?$/))) {
      const why = m[1];
      const cost = "{3}, {T}, return Maze's End to your hand: put a Gate from your library onto the battlefield";
      let title, body;
      if ((m = why.match(/^in response to (.+)$/))) {
        title = `Activate Maze's End in response to ${m[1]}?`;
        body = `${cost}. ${m[1]}'s trigger then puts Maze's End back onto the battlefield. Choose the Gate to fetch, or decline.`;
      } else if (/WINS the game/.test(why)) {
        title = "Activate Maze's End now? It can win the game";
        body = `${cost}, off the main phase. With the preselected Gate you control ten Gates with different names and win. ` +
               'Choose the Gate to fetch, or decline.';
      } else if ((m = why.match(/^with no redeploy, (.+)$/))) {
        title = `Activate Maze's End now (${m[1]})?`;
        body = `${cost}. Nothing puts Maze's End back this turn: it stays in your hand. Choose the Gate to fetch, or decline.`;
      } else {
        title = `Activate Maze's End ${why}?`;
        body = `${cost}. Choose the Gate to fetch, or decline.`;
      }
      return { shape: 'pick', title, body, no: "Don't activate" };
    }
    if ((m = src.match(/^Sanctum of Calm Waters \(draw (\d+) cards\?\)$/)))
      return { shape: 'yesno', title: 'Sanctum of Calm Waters — your first main phase',
               body: `Draw ${pl(+m[1], 'card')}, then discard a card? You choose the discard after seeing the new cards.`,
               yes: `Yes — draw ${m[1]}`, no: 'No — draw nothing' };
    if (src === 'Burgeoning (opponent played a land)')
      return { shape: 'pick', title: 'Burgeoning — the opponent played a land',
               body: 'You may put a land card from your hand onto the battlefield.', no: 'Put nothing' };
    if (/\(Merfolk cast pay \{1\}\)$/.test(src)) {
      const card = strip(/\s*\(Merfolk cast pay \{1\}\)$/);
      return { shape: 'yesno', title: `${card} — pay {1}?`,
               body: `You cast a Merfolk spell${first ? ` (${first})` : ''}. Pay {1} to create a 1/1 blue Merfolk creature token?`,
               yes: 'Pay {1} — create the token', no: "Don't pay" };
    }
    // Leaf-Crowned Visionary: "Whenever you cast an Elf spell, you may pay {G}. If you do, draw a card." The
    // examined card is the spell that was CAST, not a card to take (core/SpellEffects.h FireOnCastTriggers).
    if ((m = src.match(/^(.*) \((\S+) cast: pay (.+) to draw a card\)$/)))
      return { shape: 'yesno', title: `${m[1]} — pay ${m[3]}?`,
               body: `You cast ${/^[AEIOU]/i.test(m[2]) ? 'an' : 'a'} ${m[2]} spell${first ? ` (${first})` : ''}. ` +
                     `Pay ${m[3]} to draw a card?`,
               yes: `Pay ${m[3]} — draw a card`, no: "Don't pay" };
    // Extort (Crypt Ghast): "Whenever you cast a spell, you may pay {W/B}. If you do, each opponent loses 1 life and you
    // gain that much life." One prompt per extort trigger; the examined card is the spell that was CAST
    // (core/SpellEffects.h ResolveExtortTrigger).
    if ((m = src.match(/^(.*) \(extort: pay (.+) to drain 1\)$/)))
      return { shape: 'yesno', title: `${m[1]} — extort: pay ${m[2]}?`,
               body: `You cast a spell${first ? ` (${first})` : ''}. Pay ${m[2]} to have each opponent lose 1 life ` +
                     'and gain that much life?',
               yes: `Pay ${m[2]} — drain 1`, no: "Don't pay" };
    if ((m = src.match(/^(.*) \(pay (.+) or sacrifice it\)$/)))
      return { shape: 'yesno', title: `${m[1]} — pay ${m[2]} or sacrifice it`,
               body: `Pay ${m[2]} to keep ${m[1]}, or sacrifice it.`, yes: `Pay ${m[2]}`, no: `Sacrifice ${m[1]}` };
    if (/\(upkeep reveal\)$/.test(src)) {
      const card = strip(/\s*\(upkeep reveal\)$/);
      return { shape: 'yesno', title: `${card} — your upkeep`,
               body: `The top card of your library${first ? `, ${first},` : ''} is a creature card of the chosen type. ` +
                     'Reveal it and put it into your hand? No leaves it on top.',
               yes: 'Reveal it — put it into my hand', no: 'Leave it on top' };
    }
    if (/\(return from graveyard\)$/.test(src)) {
      const card = strip(/\s*\(return from graveyard\)$/);
      return { shape: 'pick', title: `${card} — return a card from your graveyard`,
               body: 'Return target card from your graveyard to your hand. The return is mandatory.',
               no: "Use the AI's pick" };
    }
    if ((m = src.match(/^(.*?) — aura swap (\S+) in combat \(on (.*)\): bring in which Aura\?/)))
      return { shape: 'pick', title: `${m[1]} — aura swap ${m[2]}`,
               body: `Exchange ${m[1]} with an Aura card in your hand: the chosen Aura enters attached to ${m[3]} ` +
                     `and ${m[1]} returns to your hand. Highlighted cards are the Auras that can enchant it.`,
               no: 'No swap' };
    if (role === 'outlet_haste' || role === 'outlet_shrink')
      return { shape: 'pick', title: `${src} — choose a creature`,
               body: role === 'outlet_haste'
                 ? 'The sacrifice is paid. The creature you choose gains haste until end of turn.'
                 : `The sacrifice is paid. The creature you choose gets ${src}'s -X/-X until end of turn.`,
               no: "Use the AI's pick" };
    if (role === 'ice_counter')
      return { shape: 'pick', title: `${src} — put an ice counter`,
               body: 'Choose the permanent to put an ice counter on. Permanents with ice counters on them are snow.',
               no: "Use the AI's pick" };
    if (role === 'impulse_keep')
      return { shape: 'pick', title: `${src} — choose the card you may play`,
               body: 'These were exiled from the top of your library. Choose one: until the end of your next turn, ' +
                     'you may play it. The other stays exiled.',
               no: "Use the AI's pick" };
    if (role === 'reveal_top')
      return { shape: 'yesno', title: `${src} — reveal the top card?`,
               body: `The top card of your library${first ? `, ${first},` : ''} qualifies. Reveal it and put it into ` +
                     'your hand? No leaves it on top.',
               yes: 'Reveal it — put it into my hand', no: 'Leave it on top' };
    return null;
  }

  return { planLand, planLands, landDropsLeft, queuedLandGrants, handCounts, stagedCounts, castableCount, plannedCount,
           toggleSuspend,
           leCount, leMax, encodeLine, encodeSegments, dropFirstSegment, queueCard, isSacOut, lineVerb,
           toggleKicker, setKickCount, queuedCastIdxs, toggleFaceDown, toggleBuyback,
           offersLandAfter, topLandOffered, landPosition, karooPositionsOffered,
           sequenceToken, sequenceTokens, sequenceSteps, sequencePinned, validationLine, shrinkingIndices,
           stampPlanNums, isPreTap, preTapToken,
           // segmentParts is exported (not just encodeSegments) because applyAccepted needs the
           // committing segment's ENTRIES, not its encoded string, to scope the full-order pin.
           segmentParts, isDeferred, fetchSuspendRoute, fetchAutoRoute, landAfterCastRoute, grantedDropRoute,
           repeatBlock, loopBlock,
           segmentLoopable,
           untapNeed, untapNeedToken,
           restToken, queueEntryRestItem, restTokens, pruneRest, removePlannedAt, oracleAbilities, oracleCyclingCost,
           plannedLabel,
           fusedInvestigateEntries, removeFusedAt, CLUE_TOKEN,
           nextDimension, filterByChoice, dimensionsRemaining, choiceOf, choicesOf, subOf, digPrompt };
});
