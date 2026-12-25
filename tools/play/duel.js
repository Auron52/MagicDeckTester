// DUEL MODE helpers for the play viewer (docs/design/duel-viewer-protocol.md section 4; duel-references.md
// sections 2 and 5). Pure, DOM-free and filesystem-free, so ONE copy serves three callers:
//   * tools/play/server.js   (require()d: argv, save path layout, the undo gate, the save audit)
//   * tools/play/index.html  (<script src="/duel.js">, as window.DuelMode: the undo button, the panels)
//   * test/viewer_duel_check.js (unit tests of every predicate below)
//
// Duel mode is INERT unless chosen: nothing here runs for a goldfish game, and a goldfish frame (no `duel`
// key) is invisible to every function in this file.
(function (root) {
  'use strict';

  // Enchanted Evening is goldfish-disabled (its modes marker), so it never appears in the
  // goldfish deck list; duel mode addresses it directly alongside the other four small-set decks.
  const EE_DECK = 'Enchanted Evening';
  const SMALL_SET = [EE_DECK, 'Stompy Surprise', 'Merfolk', 'Unpredictable Cyclone', 'Midrange Burn'];
  // The legacy 1v1 gauntlet EE plays (USER: NOT Breaching Dragonstorm -- removed from 1v1).
  const GAUNTLET = ['Burn', 'Giants', 'Anti-Lifegain', 'Creature Giving', 'Critter Lifegain', 'Dragons',
                    'Landfall Elementals', 'Merfolk', 'Mill', 'Modern RW Burn', '1 Drop Burn', 'Prevent Damage',
                    'Spirits', 'Stompy Surprise', 'Unpredictable Cyclone'];
  // EE retains its original gauntlet; the other small-set decks play each of the other four.
  function opponentsFor(human) {
    if (human === EE_DECK) return GAUNTLET.concat(['Midrange Burn']);
    return SMALL_SET.includes(human) ? SMALL_SET.filter(name => name !== human) : [];
  }
  // The decision types the engine asks on the opponent's turn and in the duel's own windows (protocol 2.1).
  const DUEL_TYPES = ['duel_block', 'duel_wave', 'duel_fov', 'duel_fov_second', 'duel_fov_pitch', 'duel_devil',
                      'duel_fetch_crack', 'duel_sweep', 'duel_window', 'duel_answer', 'duel_owner_choice',
                      'duel_annihilator', 'fof_separate', 'opp_choice_pick',   // W3-MODAL (R8)
                      // W3-R9: the response exchange (duel-control-response-architecture.md section 10)
                      'duel_priority', 'duel_tax_pay', 'duel_follow_up', 'duel_res_choice',
                      'duel_attack'];   // duel sweep 2 (human attack declaration)
  const DUEL_MAX_TURNS = 15;   // rounds; the engine's own default for a duel (protocol section 1)

  const isDuelType = (t) => typeof t === 'string' && t.indexOf('duel_') === 0;
  // Folder name -> path segment: every non-alphanumeric RUN becomes one `_` ("1 Drop Burn" -> "1_Drop_Burn").
  function slug(s) { return String(s).replace(/[^A-Za-z0-9]+/g, '_'); }
  const intOr = (v, d) => { const n = parseInt(v, 10); return Number.isFinite(n) ? n : d; };
  // The opponent's shuffle seed: the user's pick, else EE's seed + 1 (the engine's own default).
  function oppSeedOf(p) {
    const seed = intOr(p && p.seed, 1);
    const o = p ? p.oppSeed : undefined;
    return (o === undefined || o === null || o === '') ? seed + 1 : intOr(o, seed + 1);
  }
  function fileName(eeSeed, oppSeed, gi) { return `duel_s${eeSeed}-${oppSeed}_gi${gi}.json`; }
  // references/duel/<EE slug>/[<variant>/]vs-<Opp slug>/ as path SEGMENTS (the caller joins them).
  function relDirSegments(eeDeck, oppDeck, variant) {
    return ['references', 'duel', slug(eeDeck)].concat(variant ? [variant] : []).concat(['vs-' + slug(oppDeck)]);
  }
  // Has the user already SAVED a game for this seed pair (any game index)? `names` = the folder listing.
  function seedSeenBefore(names, eeSeed, oppSeed) {
    const re = new RegExp(`^duel_s${eeSeed}-${oppSeed}_gi\\d+\\.json$`);
    return (names || []).some(n => re.test(n));
  }

  // ---- the undo constraint (duel-references.md 5.3, question 2's default; protocol section 4) ------------------
  // A ledger entry per frame the human was SHOWN: what it revealed of the opponent.
  function ledgerEntry(d) {
    const du = (d && d.duel) || {};
    return { di: d && typeof d.decision_index === 'number' ? d.decision_index : -1, type: d ? d.type : null,
             turn: d ? d.turn : null, opponent_turn: !!du.opponent_turn,
             logLen: Array.isArray(du.log) ? du.log.length : 0 };
  }
  // May the game be rewound to decision index `target` (the choice-stream length the client rewinds to)?
  // Free within EE's own half-turn until the opponent reveals anything: refused when ANY frame shown after
  // `target` was made on the opponent's turn, is a duel_* decision, or shows a longer public log than the
  // target frame did; and refused when the target frame is itself on the opponent's turn (that is not EE's
  // own half-turn). An unknown target frame counts as an empty log (conservative).
  function undoAllowed(ledger, target) {
    const L = Array.isArray(ledger) ? ledger : [];
    let base = null;
    for (const e of L) { if (e.di <= target && (!base || e.di >= base.di)) base = e; }
    const baseLen = base ? base.logLen : 0;
    if (base && base.di === target && base.opponent_turn) {
      return { ok: false, reason: `decision ${target} was made on the opponent's turn` };
    }
    for (const e of L) {
      if (e.di <= target) continue;
      if (e.opponent_turn) return { ok: false, reason: `decision ${e.di} (turn ${e.turn}) was on the opponent's turn` };
      if (isDuelType(e.type)) return { ok: false, reason: `decision ${e.di} (turn ${e.turn}) was a ${e.type} decision` };
      if (e.logLen > baseLen) return { ok: false, reason: `decision ${e.di} (turn ${e.turn}) revealed new opponent events` };
    }
    return { ok: true, reason: null };
  }

  // ---- the save audit (protocol section 4) ---------------------------------------------------------------------
  // The duel half of a frame's fingerprint: the opponent's PUBLIC state as the frame showed it. null for a
  // goldfish frame, so the goldfish audit is untouched.
  function frameFingerprint(d) {
    if (!d || !d.duel || typeof d.duel !== 'object') return null;
    const du = d.duel, o = du.opp || {};
    const len = (v) => (Array.isArray(v) ? v.length : -1);
    return [du.pregame ? 'pre' : 'live', du.opponent_turn ? 1 : 0, o.life, o.poison, o.hand_size, o.library_size,
            len(o.battlefield), len(o.graveyard), len(o.exile), len(du.log)].join('|');
  }
  // Compare the replay's duel record (the trace's `duel` = duel_result) with the LIVE game's duel_result:
  // the outcome and EVERY opponent_log entry's digests. Returns a list of problems (empty = reproduced).
  function compareDuelResults(replay, live) {
    const problems = [];
    if (!live || typeof live !== 'object') {
      return ['no live duel_result was recorded for this game, so the opponent digests cannot be checked'];
    }
    if (!replay || typeof replay !== 'object') return ['the replayed trace carries no duel record'];
    const ro = replay.outcome || {}, lo = live.outcome || {};
    for (const k of ['winner', 'round', 'ee_digest', 'opp_digest']) {
      if (ro[k] !== lo[k]) problems.push(`outcome.${k}: live ${JSON.stringify(lo[k])} != replay ${JSON.stringify(ro[k])}`);
    }
    const rl = Array.isArray(replay.opponent_log) ? replay.opponent_log : [];
    const ll = Array.isArray(live.opponent_log) ? live.opponent_log : [];
    if (rl.length !== ll.length) {
      problems.push(`opponent_log: live has ${ll.length} half-turns, the replay ${rl.length}`);
    }
    for (let i = 0; i < Math.min(rl.length, ll.length); i++) {
      const a = ll[i] || {}, b = rl[i] || {};
      for (const k of ['round', 'half', 'opp_digest', 'ee_digest']) {
        if (a[k] !== b[k]) {
          problems.push(`opponent_log[${i}] (round ${a.round} ${a.half}): ${k} live ${JSON.stringify(a[k])} `
                      + `!= replay ${JSON.stringify(b[k])}`);
        }
      }
    }
    const rs = replay.seeds || {}, ls = live.seeds || {};
    for (const k of ['ee_seed', 'opp_seed', 'game_index', 'ee_on_play']) {
      if (rs[k] !== ls[k]) problems.push(`seeds.${k}: live ${JSON.stringify(ls[k])} != replay ${JSON.stringify(rs[k])}`);
    }
    return problems;
  }

  // ---- client-side view helpers ---------------------------------------------------------------------------------
  // The opponent as the board renders it in a duel: its PUBLIC state from the frame's `duel.opp`, in the
  // shape the goldfish board code already reads (life, poison_counters, hand_size, library_size, battlefield,
  // graveyard, exile). null when the frame has no live duel block (goldfish, or a pregame duel frame).
  // `duel.opp` is THE opponent block to read: the engine keeps it current at every decision, on both halves (duel sweep
  // 8, src/duel/DuelView.h); `opponent` is the human state's projection, whose card numbers a board-click target on
  // your own turn uses.
  function oppView(duelBlock) {
    if (!duelBlock || !duelBlock.opp) return null;
    const o = duelBlock.opp;
    return { life: o.life, poison_counters: o.poison || 0, hand_size: o.hand_size, library_size: o.library_size,
             battlefield: Array.isArray(o.battlefield) ? o.battlefield : [],
             graveyard: Array.isArray(o.graveyard) ? o.graveyard : [], exile: Array.isArray(o.exile) ? o.exile : [],
             mulligans: o.mulligans || 0, _duel: true, deck: duelBlock.opponent_deck || '' };
  }
  function resultSummary(r) {
    const dr = r && r.duel_result;
    if (!dr) return null;
    const oc = dr.outcome || {};
    const who = oc.winner === 'ee' ? 'You WON' : oc.winner === 'opp' ? `${dr.opponent_deck} won`
              : oc.winner === 'draw' ? 'Draw' : 'No winner';
    const when = (oc.winner === 'none') ? `after ${oc.round} rounds (turn limit)` : `in round ${oc.round}`;
    return { won: oc.winner === 'ee', text: `${who} ${when} — you ${oc.ee_life}, ${dr.opponent_deck} ${oc.opp_life}`
             + (oc.abandoned ? ' (abandoned)' : ''), outcome: oc };
  }

  const api = { EE_DECK, SMALL_SET, GAUNTLET, opponentsFor, DUEL_TYPES, DUEL_MAX_TURNS, isDuelType, slug, oppSeedOf, fileName,
                relDirSegments, seedSeenBefore, ledgerEntry, undoAllowed, frameFingerprint, compareDuelResults,
                oppView, resultSummary };
  if (typeof module !== 'undefined' && module.exports) module.exports = api;
  else root.DuelMode = api;
})(typeof window !== 'undefined' ? window : this);
