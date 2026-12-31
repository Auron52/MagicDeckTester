#!/usr/bin/env node
// Headless jsdom CLIENT check for the play viewer (tools/play/index.html).
// =====================================================================================
// The other two viewer checks exercise the ENGINE↔protocol seam and the pure line-builder:
//   - test/viewer_protocol_check.py   feeds plan INDICES straight into the engine (play-drift)
//   - test/viewer_linebuild_check.js  drives linebuild.js line reconstruction
//   - test/viewer_validate_check.js   drives CheckLine (--validate-line) verdicts
// NONE of them run index.html's own client bookkeeping — the S.history / S.checkpoints / S.steps
// state machine behind undo, commit-turn auto-pass, and the history panel. This check closes that
// gap: it loads index.html's REAL <script> in a jsdom DOM and drives it exactly like a browser,
// with the network seam (fetch) pointed at the SAME server.js route logic (runStep/runValidate)
// the live bridge uses — so the engine truth is real, only the transport is in-process.
//
// It DOES render the decision panels: renderBoard() draws the modal for each sub-decision on the live
// path, and stepForward additionally calls it explicitly (PANEL_ERRORS) because a throw on the live
// path arrives as a rejected promise inside an un-awaited handler — i.e. silently. That is the only
// layer that can see a *PanelHtml function that throws; the ReferenceError shipped in lackeyPanelHtml
// (92c7ce07) froze the viewer the moment Goblin Lackey connected while every other check stayed green.
//
// BLIND SPOT: it only renders the types the chosen decks/seeds actually PLAY INTO (the tally is
// printed at the end). A type nobody plays into is unguarded here — test/viewer_decision_types_check.js
// covers the complementary static question ("is the type in the SUBDECISIONS whitelist at all?").
// Keep both. Runtime ~2m: the undo property is quadratic in a game's rest points.
//
// It is a PROPERTY test, deck-agnostic: because the whole protocol is a STATELESS replay from
// (deck, seed, game-index, choices), the client state after undo-then-nothing MUST equal the
// client state you'd get by never having played the undone step. Any divergence in the rendered
// #hist panel is the viewer's own bookkeeping corruption (issue #2), not an engine difference.
//
// Run:  node test/viewer_client_check.js            (needs a built build/Release/mtg + jsdom)
//       node test/viewer_client_check.js --deck='Treasure Hunt' --seed=4 --turns=8 --verbose
//       node test/viewer_client_check.js --only-scenarios --deck=Goblins --seed=1 --main=ai
//
// Exit 0 = all invariants held; 1 = a divergence (printed); 2 = harness/setup error.

const fs = require('fs');
const path = require('path');
let JSDOM;
try { ({ JSDOM } = require('jsdom')); }
catch (e) { console.error('jsdom not installed — add it to the container (npm i -D jsdom in test/).'); process.exit(2); }

const PLAY = path.resolve(__dirname, '..', 'tools', 'play');
const server = require(path.join(PLAY, 'server.js'));   // runStep / runValidate / listDecks / BIN

// ---- arg parsing -----------------------------------------------------------------
function argVal(name, dflt) {
  const hit = process.argv.find(a => a.startsWith('--' + name + '='));
  return hit ? hit.slice(name.length + 3) : dflt;
}
const VERBOSE = process.argv.includes('--verbose');
// `main` = how a scenario answers a main-phase decision, which decides WHICH decision types the
// scenario can ever reach:
//   'pass' — empty "Commit turn" (the #2 auto-advance path). Develops NO board, so it never reaches
//            a decision that needs permanents in play (combat triggers, upkeep costs).
//   'ai'   — submit plan index 0 (the model's own line) via applyAccepted, the same client entry
//            point the "click an enumerated plan" button uses. The board actually develops, which is
//            the only way in-game decisions like lackey_put (a combat-damage trigger) are reached.
// Both are real GUI paths and both are worth guarding, so scenarios carry the mode per-entry.
const SCENARIOS = argVal('deck', null)
  ? [{ deck: argVal('deck', ''), seed: parseInt(argVal('seed', '4'), 10),
       turns: parseInt(argVal('turns', '8'), 10), main: argVal('main', 'pass') }]
  : [
      { deck: 'Treasure Hunt', seed: 4, turns: 8, main: 'pass' },
      { deck: 'Dragonstorm',   seed: 1, turns: 8, main: 'pass' },
      { deck: 'burn',          seed: 2, turns: 8, main: 'pass' },
      // Goblins on the model's own line: develops a board and connects with Goblin Lackey, so this is
      // the scenario that drives a lackey_put modal through the client's history/undo bookkeeping.
      { deck: 'Goblins',       seed: 1, turns: 8, main: 'ai' },
      // NOT here: KittyEquipment. Its turns are almost entirely board ACTIVATIONS, each committed as
      // its own segment, so one game reaches ~80 rest points -- and the undo property is quadratic in
      // rests (each one replays the game from scratch), i.e. ~6400 binary spawns for one deck. The
      // undo/history bookkeeping being tested is deck-AGNOSTIC, so the four above cover it; the
      // equipment-specific path has its own linear walk in testEquip().
    ];

// ---- fetch stub: dispatch the viewer's XHRs to the real server.js route logic ----
// Mirrors tools/play/server.js's http routes, but in-process (no port bind). spawnSync inside
// runStep/runValidate is synchronous, so each fetch resolves after the engine actually replayed.
function makeFetch() {
  return function fetch(pathUrl, opts) {
    const body = opts && opts.body ? JSON.parse(opts.body) : {};
    const u = new URL(pathUrl, 'http://localhost');
    let out;
    if (u.pathname === '/api/decks') {
      // serverApi from the REAL server module, so the client's stale-server handshake
      // (checkServerFresh) is exercised on the same value a live server would send -- and so a
      // bump to one side without the other shows up here rather than as a banner in the user's face.
      out = { decks: server.listDecks(), binExists: fs.existsSync(server.BIN),
              serverApi: server.SERVER_API };
    } else if (u.pathname === '/api/reference-exists') {
      out = { exists: false, path: null, suboptimal: false, suboptimalPath: null };
    } else if (u.pathname === '/api/plan-cards') {
      out = server.planCards(u.searchParams.get('deck'), u.searchParams.get('version'), u.searchParams.get('names'));
    } else if (u.pathname === '/api/step') {
      out = server.runStep(body, null);
    } else if (u.pathname === '/api/validate') {
      out = server.runValidate(body, String(body.line == null ? '' : body.line));
    } else if (u.pathname === '/api/ai-hint' || u.pathname === '/api/keep-hint') {
      out = { kind: u.pathname.slice(5), hasSidecar: false };   // benign; browser treats as fire-and-forget
    } else if (u.pathname === '/api/search-default') {
      // Benign: the deferred cantrip recommendation is a fire-and-forget fill-in (its own check is
      // test/viewer_search_default_async_check.py); running the real valuation here would cost minutes.
      out = { kind: 'search-default', applies: false };
    } else {
      out = { kind: 'error', error: 'unrouted ' + u.pathname };
    }
    return Promise.resolve({ ok: true, json: () => Promise.resolve(out) });
  };
}

// ---- build a jsdom window running index.html's real script -----------------------
function buildDom(pendingReferenceSnapshot) {
  let html = fs.readFileSync(path.join(PLAY, 'index.html'), 'utf8');
  const lb = fs.readFileSync(path.join(PLAY, 'linebuild.js'), 'utf8');
  // Inline linebuild.js (browser loads it via <script src="/linebuild.js">); jsdom won't fetch it.
  html = html.replace('<script src="/linebuild.js"></script>', '<script>\n' + lb + '\n</script>');
  const dom = new JSDOM(html, {
    runScripts: 'dangerously',
    url: 'http://localhost/',
    beforeParse(window) {
      window.fetch = makeFetch();
      if (pendingReferenceSnapshot) window.localStorage.setItem('mdt_pending_references_v1', pendingReferenceSnapshot);
      // scryfall image loads / localStorage are already inert-safe under jsdom; nothing else to stub.
    },
  });
  const win = dom.window;
  // index.html declares `let S = {...}` at script top level — a lexical binding, NOT a window
  // property, so it's invisible from outside. Inject a classic script into the SAME realm to capture
  // it (function declarations like newGame/commitTurn/undo already ARE window properties). This is the
  // only seam we need: the client's own bookkeeping state, read exactly as the code mutates it.
  const acc = win.document.createElement('script');
  acc.textContent = 'window.__getS = function(){ return S; };'
    // CLIENT_API is a top-level `const` (lexical, not a window property) -- the stale-server
    // handshake check needs the client's own number, not a copy of it that could drift.
    + 'window.__clientApi = CLIENT_API;'
    + 'window.__fb = { panel: firebreathePanelHtml, commit: commitFirebreathe, rollback: rollbackStep };'
    + 'window.__fcPanel = freeCastPanelHtml;'
    + 'window.__sh = { panel: storageHoldPanelHtml, commit: commitStorageHold, rollback: rollbackStep };'
    + 'window.__co = { apply: applyAccepted, rollback: rollbackStep };'
    // Top-level `const`s are lexical bindings, not window properties — expose the two the harness
    // reads. __subdecisions/__panel are what let stepForward render each frame's panel explicitly
    // (see PANEL_ERRORS): renderBoard already does it in the live flow, but a throw there surfaces
    // as a rejected promise inside an un-awaited handler, i.e. silently.
    + 'window.__MAX_TURNS = MAX_TURNS;'
    + 'window.__subdecisions = SUBDECISIONS;'
    + 'window.__panel = function(d, dec){ return renderDecisionPanel(d, dec); };'
    + 'window.__actpick = activationPickerHtml;'
    // Multi-victim sacrifice ("pick 2"). No deck in SCENARIOS plays a sac outlet twice in one line,
    // so the burst path is unreachable by walking a game -- it is driven directly, like firebreathe.
    // NB `promptPanelHtml`, not renderDecisionPanel: the latter WRITES panel.innerHTML and returns
    // nothing, so asserting on its return value silently tests the string "undefined".
    + 'window.__sacb = { panel: promptPanelHtml, init: initBoardSel, commit: commitBoardSel,'
    + '                  auto: sacBurstAuto, need: sacBurstNeed, forced: sacBurstForced,'
    + '                  wire: wireDecisionBoard, rollback: rollbackStep };'
    + 'window.__blink = { arm: toggleActivate, at: blinkAtTarget };';
  // NB renderBoard/renderHand are function declarations, so they already are window properties --
  // the MDFC test below drives them directly against a synthetic decision.
  win.document.body.appendChild(acc);
  return win;
}

async function testReferenceSaveRecovery() {
  const fails = [], check = (ok, message) => { if (!ok) fails.push(message); };
  const key = 'mdt_pending_references_v1';
  const first = buildDom(); await settle(first);
  const state = S(first);
  first.document.getElementById('seed').value = '9';
  state.choices = [0, 0, 1, -1, 2];
  const originalFetch = first.fetch;
  first.fetch = (url, opts) => url === '/api/save-reference'
    ? Promise.reject(new Error('viewer stopped')) : originalFetch(url, opts);
  await first.saveRef(false);
  const snapshot = first.localStorage.getItem(key);
  const pending = JSON.parse(snapshot || '[]');
  check(pending.length === 1, 'failed save keeps one pending reference');
  check(pending[0]?.payload?.seed === 9 &&
        JSON.stringify(pending[0]?.payload?.choices) === JSON.stringify(state.choices),
        'pending reference preserves the submitted seed and choices');
  check(!!first.document.querySelector('#pendingrefs [data-pending-ref]'),
        'failed save offers a visible retry button');
  first.close();

  const second = buildDom(snapshot); await settle(second);
  const retry = second.document.querySelector('#pendingrefs [data-pending-ref]');
  check(!!retry, 'retry button survives a page reload');
  let submitted;
  const secondFetch = second.fetch;
  second.fetch = (url, opts) => {
    if (url === '/api/save-reference') {
      submitted = JSON.parse(opts.body);
      return Promise.resolve({ok:true,json:()=>Promise.resolve({savedAs:'references/Firebreathing/recovered.json'})});
    }
    return secondFetch(url, opts);
  };
  if (retry) await retry.onclick();
  check(JSON.stringify(submitted) === JSON.stringify(pending[0]?.payload),
        'retry posts the original payload, even after a reload');
  check(JSON.parse(second.localStorage.getItem(key) || '[]').length === 0 &&
        !second.document.querySelector('#pendingrefs [data-pending-ref]'),
        'successful retry clears the pending reference');
  second.close();
  return fails;
}

// Graveyard cards share one line verb, but only Retrace pays the additional land discard.
async function testGraveyardCastAndHistoryText() {
  const win = buildDom(), S = win.__getS(), fails = [];
  const check = (ok, message) => { if (!ok) fails.push(message); };
  S.over = false;
  S.decision = { type: 'main_phase', turn: 7,
    me: { hand: [], flashback_gy: ['Mystic Retrieval'], retrace_gy: ['Mystic Retrieval', 'Throes of Chaos'] } };
  S.plan = [];
  win.retraceCard('Mystic Retrieval');
  check(S.plan.length === 1 && S.plan[0].name === 'Mystic Retrieval',
    'Flashback can be queued with no land in hand');
  check(win.document.querySelector('#verdict').textContent.includes('Flashback'),
    'Flashback click names the correct ability');
  win.retraceCard('Throes of Chaos');
  check(S.plan.length === 1, 'Retrace still requires a land in hand');
  S.history = [{ turn: 0, label: 'Keep (4-card hand)' },
               { turn: 7, label: 'Dredge Stinkweed Imp' }];
  win.renderHistory();
  const entries = [...win.document.querySelectorAll('#hist li')];
  check(entries[0]?.textContent === 'T0 Keep (4-card hand)',
    'Turn 0 history copies with a space after the marker');
  check(entries[1]?.textContent === 'T7 Dredge Stinkweed Imp',
    'Turn 7 history copies with a space after the marker');
  // Let index.html's async init (loadDecks) finish before closing: closing under it
  // throws in loadDecks and kills node, skipping every later test.
  await settle(win);
  win.close();
  return fails;
}

async function testLoamTargetPicker() {
  const win = buildDom(), S = win.__getS(), fails = [];
  const check = (ok, message) => { if (!ok) fails.push(message); };
  S.decision = { type: 'main_phase', turn: 4, plans: [],
    loam_lands: [{ number: 101, name: 'City of Brass' },
                 { number: 102, name: 'City of Brass' },
                 { number: 103, name: 'Gemstone Mine' }] };
  const variants = ['L', 'L101', 'L102', 'L101,102', 'L101,103'].map((pin, index) => ({
    plan_index: index, label: 'Life from the Loam',
    subs: [{ key: 'Life from the Loam →', choice: pin, card: pin, kind: 'tutor' }]
  }));
  win.renderChooseDialog({ variants }, 'cast=Life from the Loam');
  const panel = win.document.querySelector('#decpanel');
  check(panel.textContent.includes('Choose up to three land cards from your graveyard'),
    'Loam picker explains the real graveyard target choice');
  check(panel.querySelectorAll('[data-loam]').length === 3,
    'Loam picker shows physical land cards, including same-named copies');
  check(!panel.textContent.includes('L101'), 'Loam internal target pins are hidden');
  panel.querySelector('[data-loam="102"]').click();
  check(panel.querySelector('#loamconfirm')?.disabled === false,
    'second same-named land is a legal individual target');
  panel.querySelector('[data-loam="103"]').click();
  check(panel.querySelector('#loamconfirm')?.disabled === true,
    'only offered land subsets can be confirmed');
  // Let index.html's async init (loadDecks) finish before closing: closing under it
  // throws in loadDecks and kills node, skipping every later test.
  await settle(win);
  win.close();
  return fails;
}

async function testCoinFlipVariantPickers() {
  const win=buildDom(), S=win.__getS(), fails=[];
  const check=(ok,msg)=>{if(!ok) fails.push(msg);};
  await settle(win);
  const variants=[1,2,128,512].map((n,i)=>({plan_index:i,label:'Frenetic Efreet',
    subs:[{key:'Frenetic Efreet stacked activations',choice:String(n),card:'Frenetic Efreet',kind:'count'}]}));
  S.decision={type:'main_phase',turn:5,plans:[],me:{hand:[],battlefield:[]},opponent:{battlefield:[]}};
  win.renderChooseDialog({variants},'activate=Frenetic Efreet');
  let panel=win.document.querySelector('#decpanel'), input=panel.querySelector('#activationcount');
  check(input?.value==='512','Efreet defaults to512 queued activations');
  if(input){input.value='129'; input.dispatchEvent(new win.Event('input'));}
  check(panel.querySelector('#countconfirm')?.disabled,'unrepresented count cannot select a different plan');
  if(input){input.value='128'; input.dispatchEvent(new win.Event('input'));}
  check(panel.querySelector('#countconfirm')?.disabled===false,'an existing128 count remains selectable');
  panel.querySelector('#choosecancel')?.click();
  const bf=[{num:41,name:'Tavern Scoundrel',is_creature:true,power:1,toughness:3},
            {num:42,name:'Mountain',is_land:true},{num:43,name:'Mountain',is_land:true}];
  S.decision={type:'main_phase',turn:5,phase:'pre_main',plans:[],
    me:{life:20,hand:[],battlefield:bf},opponent:{life:20,battlefield:[]}};
  const sac=[42,43].map((num,i)=>({plan_index:i,label:'Tavern Scoundrel',
    subs:[{key:'Tavern Scoundrel sacrifice',choice:'Mountain #'+(i+1),card:'Tavern Scoundrel',kind:'sacrifice',num}]}));
  win.renderChooseDialog({variants:sac},'activate=Tavern Scoundrel');
  panel=win.document.querySelector('#decpanel');
  check(panel.classList.contains('prompt') && !panel.classList.contains('modal'),
        'Tavern sacrifice uses a board prompt');
  check(panel.textContent.includes('choose a permanent to sacrifice on the board'),
        'Tavern sacrifice explains the cost');
  check(win.document.querySelector('.thumb[data-num="42"]')?.classList.contains('selectable'),
        'first physical Mountain is selectable');
  check(win.document.querySelector('.thumb[data-num="43"]')?.classList.contains('selectable'),
        'second same-named Mountain is selectable');
  check(!win.document.querySelector('.thumb[data-num="41"]')?.classList.contains('selectable'),
        'Tavern cannot sacrifice itself');
  panel.querySelector('#choosecancel')?.click();
  check(!S.variantTargetPick,'cancel clears the exact-victim board selection');
  let accepted=null;
  win.applyAccepted=async index=>{accepted=index;};
  win.renderChooseDialog({variants:sac},'activate=Tavern Scoundrel');
  win.document.querySelector('.thumb[data-num="43"]')?.click();
  check(accepted===1,'clicking the second Mountain commits its exact sacrifice plan');
  check(!S.variantTargetPick,'committing clears the sacrifice picker');
  S.decision.me.battlefield=[{num:44,name:'Chance Encounter',is_land:false,
    counters:[{kind:'luck',label:'luck',count:102}]}];
  win.renderBoard();
  const luck=win.document.querySelector('.thumb[data-num="44"] .cnt.luck');
  check(luck?.textContent==='102','Chance Encounter displays its actual luck count');
  check(luck?.title==='102 luck counters','Chance Encounter badge identifies luck counters');
  check(luck && win.getComputedStyle(luck).backgroundColor==='rgb(242, 214, 96)',
        'luck badge has a visible dedicated background');
  win.step=async()=>{};
  S.choices=[]; S.steps=[]; S.history=[]; S.checkpoints=[]; S.busy=false;
  const flip={type:'dig',role:'coin_flip_keep',source:'Frenetic Efreet',turn:4,
    decision_index:20,me:S.decision.me,opponent:S.decision.opponent,
    examined:[{index:0,name:'Keep winning flip',legal:true},{index:1,name:'Keep losing flip',legal:true}]};
  S.decision=flip; win.__panel(flip,'dig');
  check(!!win.document.querySelector('[data-coin-batch="loss"]'),'Thumb offers a losses batch as well as wins');
  win.document.querySelector('[data-coin-batch="win"]')?.click();
  check(S.choices.length===1 && S.choices[0]===0,'wins batch answers its first legal choice');
  const next={...flip,decision_index:21,
    examined:[{index:3,name:'Keep losing flip',legal:true},{index:7,name:'Keep winning flip',legal:true}]};
  win.advanceTo(next);
  check(S.choices.length===2 && S.choices[1]===7,'batch follows the offered winning result, not a hard-coded index');
  check(S.steps[1]?.auto===true,'subsequent batch choices group with the initiating click for Undo');
  win.document.querySelector('#coinbatchstop')?.click();
  check(!S.coinFlipBatch,'Stop batch clears the preference');
  win.rollbackStep();
  check(S.choices.length===0,'Undo removes the complete two-choice batch');
  S.busy=false; S.decision=next;
  win.beginCoinFlipBatch(next,'loss');
  check(S.choices[0]===3,'losses batch selects its offered losing result');
  const before=S.choices.length;
  check(!win.coinFlipBatchAuto({...next,role:'tutor'}),'a different dig role ends the flip sequence');
  check(!S.coinFlipBatch && S.choices.length===before,'batch does not answer an unrelated decision');
  S.decision=flip; win.beginCoinFlipBatch(flip,'win');
  check(!win.coinFlipBatchAuto({...flip,source:'Another source'}),'a different source ends the batch');
  check(!S.coinFlipBatch,'a batch preference cannot leak into the next source');
  S.decision=flip; win.beginCoinFlipBatch(flip,'win');
  check(!win.coinFlipBatchAuto({...flip,turn:5}),'a new turn ends the batch');
  S.decision=flip; win.beginCoinFlipBatch(flip,'win');
  check(!win.coinFlipBatchAuto({...flip,examined:[{index:1,name:'Keep losing flip',legal:true}]}),
        'batch cannot choose an unavailable result');
  S.decision=flip; win.beginCoinFlipBatch(flip,'win');
  win.showError('test request failure');
  check(!S.coinFlipBatch && !win.document.querySelector('#coinbatchstop'),
        'request failure clears the batch and its progress panel');
  win.close(); return fails;
}

async function testMagusUpkeepPanel() {
  const win = buildDom(), fails = [];
  const d = { type: 'tutor_etb', source: 'Magus of the Bazaar (upkeep ability)',
    upkeep_ability: true, candidates: [{ index: 0, name: 'Activate' }], heuristic_default: -1 };
  const html = win.tutorPanelHtml(d);
  if (!html.includes('activate in upkeep?') || !html.includes('before your draw step'))
    fails.push('Magus dialog explains pre-draw timing');
  if (!html.includes('data-opt="0"') || !html.includes('data-opt="-1"'))
    fails.push('Magus dialog offers activate and leave untapped');
  if (html.includes('search your library')) fails.push('Magus dialog does not claim to search');
  // Let index.html's async init (loadDecks) finish before closing: closing under it
  // throws in loadDecks and kills node, skipping every later test.
  await settle(win);
  win.close();
  return fails;
}

async function testTutorSearchedMarks() {
  // USER 2026-11-11: show which tutor options the search plays out ("searched") and its pick ("recommended").
  const win = buildDom(), fails = [];
  const failedSearch = { type: 'tutor_etb', source: 'Curse of Misfortunes (upkeep)', heuristic_default: -1,
    candidates: [{ index: 0, name: '(search: find nothing, then shuffle)', search_fail: true }] };
  const failHtml = win.tutorPanelHtml(failedSearch);
  if (!(failHtml.includes('Search, find nothing, then shuffle'))) fails.push('fail-to-find must be explicit');
  if (!(failHtml.includes('data-opt="0"'))) fails.push('fail-to-find retains its reply index');
  if (!(failHtml.includes('data-opt="-1"') && failHtml.includes('Decline — do not search'))) fails.push('decline remains distinct');
  if (failHtml.includes('<img')) fails.push('search failure is an outcome, not a nonexistent card image');
  const legacyFail = { ...failedSearch, candidates: [{ index: 0, name: '(search: find nothing, then shuffle)' }] };
  if (win.tutorPanelHtml(legacyFail).includes('<img')) fails.push('legacy explicit sentinel must render as an outcome');
  const savedPushChoice = win.pushChoice, committed = [];
  win.pushChoice = (d, index, label) => committed.push({ index, label });
  win.commitTutor(failedSearch, 0); win.commitTutor(failedSearch, -1);
  win.pushChoice = savedPushChoice;
  if (committed[0].index !== 0 || committed[0].label.includes('searched up') || !committed[0].label.includes('shuffled'))
    fails.push('failed search history keeps index and describes no card fetch');
  if (committed[1].index !== -1 || !committed[1].label.includes('declined the search'))
    fails.push('decline history keeps -1 and remains distinct');
  const marked = { type: 'tutor_etb', source: 'Living Wish', heuristic_default: 1,
    candidates: [{ index: 0, name: 'Arbor Elf', suggested: true }, { index: 1, name: 'Accomplished Alchemist', suggested: true },
                 { index: 2, name: 'Eternal Witness' }] };
  const h = win.tutorPanelHtml(marked);
  if ((h.match(/class="suggbadge"[^>]*>searched</g) || []).length !== 2) fails.push('both searched cards carry a searched badge');
  if (!h.includes('>recommended<')) fails.push('the AI pick reads recommended when a searched set is marked');
  if (!h.includes('plays out')) fails.push('the panel explains the searched marks');
  const plain = { type: 'tutor_etb', source: 'Goblin Matron', heuristic_default: 0,
    candidates: [{ index: 0, name: 'Goblin Chieftain' }, { index: 1, name: 'Mogg War Marshal' }] };
  const p = win.tutorPanelHtml(plain);
  if (!p.includes('>AI pick<') || p.includes('>searched<') || p.includes('plays out'))
    fails.push('an unmarked tutor keeps the plain AI pick');
  await settle(win);
  win.close();
  return fails;
}

async function testMysticRetrievalPanel() {
  const win = buildDom(), fails = [];
  const d = { type: 'tutor_etb', source: 'Mystic Retrieval', from_graveyard: true,
    candidates: [{ index: 0, name: 'Faithless Looting' }, { index: 1, name: 'Replenish' }],
    heuristic_default: 1 };
  const html = win.tutorPanelHtml(d);
  if (!html.includes('choose a graveyard card') || !html.includes('return to your hand'))
    fails.push('Mystic Retrieval dialog describes a graveyard return');
  if (html.includes('search your library') || html.includes('Decline'))
    fails.push('Mystic Retrieval dialog does not offer a library search or decline');
  if (!html.includes('Use AI target') || !html.includes('Replenish'))
    fails.push('Mystic Retrieval dialog offers the AI target');
  // Let index.html's async init (loadDecks) finish before closing: closing under it
  // throws in loadDecks and kills node, skipping every later test.
  await settle(win);
  win.close();
  return fails;
}

function testGodsSeed5NoPreviewDredge() {
  const fails = [];
  // Keep; T1 Looting discards two Gods; T2 plays Coliseum and Magus;
  // T3 activates Magus and discards three Gods. No dredger entered the
  // graveyard, so the next real decision must be the T3 main phase.
  // Re-recorded 2026-11-11 against the current engine: the T1/T2 lines are the viewer's
  // line-built ("**") casts, so they ride the --cast-order side channel exactly as the viewer
  // sends them, and each pinned line is plan index 0 (this is references/Gods/claude_s5_gi4.json's
  // first 13 decisions, content-resolved by viewer_protocol_check.py --emit-resolved).
  const choices = [1, 0, 5, 0, -1, -1, 0, -1, -1, 0, 5, 4, 2];
  const castOrder = { 0: ['**', 'land=City of Brass', 'cast=Faithless Looting'],
                      1: ['**', 'land=Cephalid Coliseum', 'cast=Magus of the Bazaar'] };
  const r = server.runStep({ deck:'Gods.cod', seed:5, gameIndex:4, maxTurns:8,
    depth:0, choices, castOrder, magusUpkeepPrompt:true }, null);
  const d = r.decision || {};
  if (r.kind !== 'decision' || d.type !== 'main_phase' || d.turn !== 3)
    fails.push(`after upkeep discard expected T3 main phase, got ${r.kind} ${d.type} T${d.turn}`);
  const zones = [...(d.me?.hand || []).map(c => c.name), ...(d.me?.graveyard || [])];
  if (zones.some(n => n === 'Golgari Grave-Troll' || n === 'Stinkweed Imp'))
    fails.push('a dredger appeared in hand or graveyard without being drawn or milled');
  if (d.me?.library_size !== 46)
    fails.push(`expected three ordinary T3 draws, library has ${d.me?.library_size} cards`);
  return fails;
}

// #4 firebreathe GUI bookkeeping (isolated — a real firebreathing combat is hard to drive via the
// line-building viewer). Verifies the modal renders and, crucially, that committing an amount rides the
// TURN-keyed side-channel (S.firebreathe) WITHOUT consuming a --choices slot, and that undo drops it —
// i.e. the new decision type does not perturb the positional stream (the whole point of #4's design).
function testFirebreatheBookkeeping(win) {
  const S = win.__getS(), fb = win.__fb, fails = [];
  const chk = (c, m) => { if (!c) fails.push(m); };
  const d = { type: 'firebreathe', turn: 5, decision_index: 9, max_count: 5, heuristic_default: 5,
              attackers: [{ name: 'Scourge of Valkas' }] };
  const html = fb.panel(d);
  chk((html.match(/data-opt="\d+"/g) || []).length === 6, 'panel renders max+1=6 amount buttons (0..5)');
  // Seed a plausible mid-game state, then commit a held-back amount.
  S.choices = [1, 0, 0]; S.steps = [{ n: 1 }, { n: 1 }, { n: 1 }];
  S.checkpoints = [{ histLen: 0 }, { histLen: 0 }, { histLen: 0 }, { histLen: 0 }];
  S.history = []; S.firebreathe = {}; S.decision = d; S.busy = false;
  const choicesBefore = S.choices.length;
  fb.commit(d, 2);
  chk(S.firebreathe[5] === 2, 'commit records side-channel firebreathe[5]=2');
  chk(S.choices.length === choicesBefore, 'commit consumes NO --choices slot');
  const last = S.steps[S.steps.length - 1];
  chk(last && last.n === 0 && last.fb === 5, 'commit pushes a zero-int step keyed by turn (fb=5)');
  S.busy = false;
  fb.rollback();
  chk(!(5 in S.firebreathe), 'undo drops the side-channel entry');
  return fails;
}

// MULTI-VICTIM SACRIFICE ("pick 2") — isolated, because no deck in SCENARIOS activates a sac outlet
// twice in one line, so no game walk reaches the burst frames at all.
//
// The bug this guards (USER, 2026-09-25, candidate-B Fungus seed 11 gi 10 T4): Utopia Mycon eating
// two bodies asked about ONE of them and silently took the other — "I chose the saproling, but the
// Shroofus was also drawn in". The engine's ChooseSacOutletVictimIndex skips the prompt once a single
// candidate remains, so a 2-of-2 burst emits exactly ONE frame for two deaths. The three properties
// that make the dialog honest, and each of which is silently losable:
//   1. `need` is read off pick_total/pick_index, not assumed to be 1.
//   2. When need === the candidate count, the panel is READ-ONLY and says so — an "every one of
//      these dies" cost must never be drawn as a picker.
//   3. The 2nd..Nth pick replays onto the follow-up frames by NAME against a predicted option list,
//      and a board that does not match DROPS the queue rather than answering the wrong frame.
// (3) is the one worth a test: the fallback is invisible when it works and answers the wrong
// permanent when it silently doesn't.
function testSacBurstMultiSelect(win) {
  const S = win.__getS(), sb = win.__sacb, fails = [];
  const chk = (c, m) => { if (!c) fails.push(m); };
  const opt = (i, pi, name) => ({ index: i, perm_index: pi, tapped: false, name, label: name });
  // The panel's NOUN is derived from the real board by perm_index (a creature list must not say
  // "land"), so a frame with no `me.battlefield` renders "permanent" and every wording assertion
  // below would be testing the fallback instead of what the player sees.
  const bf = (idxs, isLand) => ({ battlefield: idxs.map(i => ({ idx: i, is_land: isLand })) });
  const reset = () => {
    S.choices = []; S.steps = []; S.checkpoints = [{ histLen: 0 }]; S.history = [];
    S.sacBurst = null; S.busy = false; S.boardSel = null; S._selFor = null;
  };

  // --- 2 of 3: a genuine multi-select, and the frame that follows is auto-answered --------------
  const d1 = { type: 'sacrifice', source: 'Utopia Mycon', turn: 4, decision_index: 11,
               heuristic_default: 0, pick_index: 0, pick_total: 2, me: bf([5, 6, 7], false),
               options: [opt(0, 5, 'Shroofus Sproutsire'), opt(1, 6, '1/1 Saproling Token'),
                         opt(2, 7, 'Tukatongue Thallid')] };
  chk(sb.need(d1) === 2, '2-of-3: need is read from pick_total - pick_index');
  chk(sb.forced(d1) === false, '2-of-3: not forced (more candidates than victims)');
  reset(); sb.init(d1);
  chk(S.boardSel && S.boardSel.size === 2, '2-of-3: the seed preselects the WHOLE cost, not one body');
  const h1 = sb.panel(d1, 'sacrifice');
  chk(/Sacrifice 2 creatures/.test(h1), '2-of-3: the heading states the full cost');
  chk(/activated <b>2<\/b> times/.test(h1), '2-of-3: the panel says how many activations are being paid for');
  chk(/2 \/ 2/.test(h1), '2-of-3: the counter shows picks against the requirement');
  // Pick the Saproling + the Thallid (i.e. deliberately spare Shroofus) and commit.
  S.boardSel = new Set(['m:6', 'm:7']); S.decision = d1;
  sb.commit(d1, 'sacrifice');
  chk(S.choices.length === 1 && S.choices[0] === 1,
      '2-of-3: THIS frame is answered with the first pick only (one int per frame)');
  chk(S.sacBurst && S.sacBurst.want.length === 1 && S.sacBurst.want[0].name === 'Tukatongue Thallid',
      '2-of-3: the remaining pick is queued for the next frame');
  chk(S.sacBurst && S.sacBurst.expect.join('|') === 'Shroofus Sproutsire|Tukatongue Thallid',
      '2-of-3: the queue predicts the next option list (previous list minus the victim taken)');
  // The follow-up frame arrives exactly as predicted -> auto-answered, no user rest.
  const d2 = { type: 'sacrifice', source: 'Utopia Mycon', turn: 4, decision_index: 12,
               heuristic_default: 0, pick_index: 1, pick_total: 2, me: bf([5, 6], false),
               options: [opt(0, 5, 'Shroofus Sproutsire'), opt(1, 6, 'Tukatongue Thallid')] };
  const took = sb.auto(d2);
  chk(took === true, '2-of-3: the predicted follow-up frame is auto-answered');
  chk(S.choices.length === 2 && S.choices[1] === 1,
      '2-of-3: the follow-up answers the QUEUED name at ITS re-enumerated index (1, not 2)');
  chk(d2._autoStep === true, '2-of-3: the auto answer is an auto step (undo pops it with the click above)');
  chk(S.sacBurst === null, '2-of-3: the queue is emptied once every pick is spent');

  // --- same-name bodies are NOT fungible: the queued pick is the exact body (num), never the first name ---
  // Shadowborn s4 gi3 T4 (USER 2026-11-04): six of 17 Apostles chosen, the name-only replay ate the attack-ready ones.
  reset();
  const ap = (i, pi, num, sick) => ({ index: i, perm_index: pi, tapped: false, name: 'Shadowborn Apostle',
                                      label: 'Shadowborn Apostle', num, sick });
  const a1 = { type: 'sacrifice', source: 'Shadowborn Apostle', turn: 4, decision_index: 47, heuristic_default: 2,
               pick_index: 0, pick_total: 2, me: bf([8, 9, 10, 11], false),
               options: [ap(0, 8, 26, false), ap(1, 9, 30, false), ap(2, 10, 40, true), ap(3, 11, 41, true)] };
  S.boardSel = new Set(['m:10', 'm:11']); S.decision = a1;
  sb.commit(a1, 'sacrifice');
  chk(S.choices.length === 1 && S.choices[0] === 2, 'apostles: the first pick is the clicked sick body');
  const a2 = { type: 'sacrifice', source: 'Shadowborn Apostle', turn: 4, decision_index: 48, heuristic_default: 0,
               pick_index: 1, pick_total: 2, me: bf([8, 9, 10], false),
               options: [ap(0, 8, 26, false), ap(1, 9, 30, false), ap(2, 10, 41, true)] };
  chk(sb.auto(a2) === true, 'apostles: the follow-up frame is auto-answered');
  chk(S.choices.length === 2 && S.choices[1] === 2,
      'apostles: the queued pick is the clicked body #41 (index 2), not the first-listed attack-ready Apostle');

  // --- the AI's suggestion seeds the engine's WHOLE default (burst_default), not heuristic pick + board order ---
  // USER 2026-11-04: the six-Apostle suggestion kept offering the attack-ready (lowest-index) bodies.
  reset();
  const a0 = { type: 'sacrifice', source: 'Shadowborn Apostle', turn: 4, decision_index: 46, heuristic_default: 2,
               pick_index: 0, pick_total: 2, burst_default: [2, 3], me: bf([8, 9, 10, 11], false),
               options: [ap(0, 8, 26, false), ap(1, 9, 30, false), ap(2, 10, 40, true), ap(3, 11, 41, true)] };
  sb.init(a0);
  chk(S.boardSel.size === 2 && S.boardSel.has('m:10') && S.boardSel.has('m:11'),
      'apostles: the suggestion is the two sick bodies the engine chose, not the first-listed attack-ready one');
  const a0b = Object.assign({}, a0, { burst_default: undefined });
  sb.init(a0b);
  chk(S.boardSel.size === 2 && S.boardSel.has('m:10') && S.boardSel.has('m:8'),
      'no burst_default (outlet bursts): heuristic pick first, then board order -- unchanged');

  // --- the board moved: DROP the queue and surface the frame rather than answer the wrong one ---
  reset();
  S.boardSel = new Set(['m:6', 'm:7']); S.decision = d1;
  sb.commit(d1, 'sacrifice');
  const dMoved = { type: 'sacrifice', source: 'Utopia Mycon', turn: 4, decision_index: 12,
                   heuristic_default: 0, pick_index: 1, pick_total: 2, me: bf([5, 7, 9], false),
                   // a death trigger made a token: NOT "the previous list minus the victim"
                   options: [opt(0, 5, 'Shroofus Sproutsire'), opt(1, 7, 'Tukatongue Thallid'),
                             opt(2, 9, '1/1 Saproling Token')] };
  const before = S.choices.length;
  chk(sb.auto(dMoved) === false, 'board moved: the queue does NOT answer an unpredicted frame');
  chk(S.choices.length === before, 'board moved: nothing is appended — the frame surfaces to the human');
  chk(S.sacBurst === null, 'board moved: the stale queue is dropped');

  // --- a non-sacrifice frame clears a queue the engine never came back for ----------------------
  // The 2-of-2 case below never gets a second frame at all (the engine forces the last victim
  // silently), so the queue MUST be cleared by whatever frame arrives next or it would fire into an
  // unrelated later sacrifice.
  reset();
  S.boardSel = new Set(['m:6', 'm:7']); S.decision = d1;
  sb.commit(d1, 'sacrifice');
  chk(S.sacBurst !== null, 'stale queue: it is set before the next frame arrives');
  chk(sb.auto({ type: 'main_phase', turn: 4 }) === false, 'stale queue: a main_phase frame is not answered');
  chk(S.sacBurst === null, 'stale queue: a main_phase frame clears it');

  // --- 2 of 2: every candidate dies. READ-ONLY -- this is the exact reported frame --------------
  const dF = { type: 'sacrifice', source: 'Utopia Mycon', turn: 4, decision_index: 11,
               heuristic_default: 0, pick_index: 0, pick_total: 2, me: bf([5, 6], false),
               options: [opt(0, 5, 'Shroofus Sproutsire'), opt(1, 6, '1/1 Saproling Token')] };
  chk(sb.forced(dF) === true, '2-of-2: forced — need equals the candidate count');
  reset(); sb.init(dF);
  chk(S.boardSel && S.boardSel.size === 2, '2-of-2: both victims are preselected');
  const hF = sb.panel(dF, 'sacrifice');
  chk(/all of them are sacrificed/.test(hF), '2-of-2: the panel says every candidate dies');
  chk(/nothing to choose/.test(hF), '2-of-2: the panel says it is not a choice');
  chk(!/disabled/.test(hF.slice(hF.indexOf('decconfirm'))), '2-of-2: Confirm is enabled (the seed IS the answer)');
  S.decision = dF;
  sb.commit(dF, 'sacrifice');
  chk(S.choices.length === 1, '2-of-2: still exactly one int for this frame');
  chk(/forced/.test((S.history[S.history.length - 1] || {}).label || ''),
      '2-of-2: the history line records that it was forced, not chosen');

  // --- undo drops a queued burst -----------------------------------------------------------------
  reset();
  S.boardSel = new Set(['m:6', 'm:7']); S.decision = d1;
  sb.commit(d1, 'sacrifice');
  chk(S.sacBurst !== null, 'undo: a queue exists to drop');
  S.busy = false; sb.rollback();
  chk(S.sacBurst === null, 'undo: rolling the step back drops the queued picks');

  // --- an ORDINARY single sacrifice is untouched (no pick_total) ---------------------------------
  const dS = { type: 'sacrifice', source: 'Shard Volley', turn: 3, decision_index: 4,
               heuristic_default: 0, me: bf([2, 3], true),
               options: [opt(0, 2, 'Mountain'), opt(1, 3, 'Mountain')] };
  chk(sb.need(dS) === 1, 'single: a frame with no pick_total needs exactly one victim');
  chk(sb.forced(dS) === false, 'single: never treated as forced');
  reset(); sb.init(dS);
  chk(S.boardSel.size === 1, 'single: the seed is one victim, as before');
  chk(/Sacrifice a land/.test(sb.panel(dS, 'sacrifice')), 'single: the original panel is unchanged');
  reset();
  return fails;
}

// #6 storage tap-vs-charge GUI bookkeeping (isolated — reaching a charged storage land at a live decision
// is hard to drive here). Mirrors the firebreathe test: the answer rides the (turn,land#)-keyed side-channel
// (S.storageHold) WITHOUT consuming a --choices slot, and undo drops it, so the new decision type never
// perturbs the positional stream.
function testStorageHoldBookkeeping(win) {
  const S = win.__getS(), sh = win.__sh, fails = [];
  const chk = (c, m) => { if (!c) fails.push(m); };
  const d = { type: 'storage_hold', turn: 6, land: 'Dwarven Hold', land_idx: 5, counters: 3,
              heuristic_default: 0, pre_draw: true };
  const html = sh.panel(d);
  chk((html.match(/data-opt="[01]"/g) || []).length === 2, 'panel renders the two hold/allow buttons');
  chk(/UPKEEP/.test(html), 'pre_draw panel notes the pre-draw (UPKEEP) commitment');
  S.choices = [1, 0, 0]; S.steps = [{ n: 1 }, { n: 1 }, { n: 1 }];
  S.checkpoints = [{ histLen: 0 }, { histLen: 0 }, { histLen: 0 }, { histLen: 0 }];
  S.history = []; S.storageHold = {}; S.decision = d; S.busy = false;
  const choicesBefore = S.choices.length;
  sh.commit(d, 1);
  chk(S.storageHold['6:5'] === 1, "commit records side-channel storageHold['6:5'] (turn:land_idx)=1");
  chk(S.choices.length === choicesBefore, 'commit consumes NO --choices slot');
  const last = S.steps[S.steps.length - 1];
  chk(last && last.n === 0 && last.sh === '6:5', 'commit pushes a zero-int step keyed by (turn,land_idx) (sh=6:5)');
  S.busy = false;
  sh.rollback();
  chk(!('6:5' in S.storageHold), 'undo drops the side-channel entry');
  return fails;
}

// #10 cast-order GUI bookkeeping: committing a main plan whose non-sac casts were QUEUED in a non-canonical
// order pins that order in the main-ordinal-keyed side-channel (S.castOrder) WITHOUT an extra --choices slot
// (the plan int is the only positional entry), and undo drops it.
// The pin is UNCONDITIONAL for a multi-cast commit (USER 2026-08-21: "the user's order in the viewer
// should be respected regardless of the deck order") — a queue that happens to MATCH canonical is still
// pinned, because under MTG_UNPRUNED the matched plan's execution order is its vector order, not
// canonical, so "human == canonical" could still execute a different order (see applyAccepted). This
// check used to assert the older send-only-if-it-differs contract and had been red ever since.
function testCastOrderBookkeeping(win) {
  const S = win.__getS(), co = win.__co, fails = [];
  const chk = (c, m) => { if (!c) fails.push(m); };
  // A main_phase decision whose accepted plan (index 0) canonically casts [A, B]; the human queued [B, A].
  // Carries empty board context so the async render (computeDiff over S.prev after applyAccepted's step())
  // can't throw on the seeded state — we assert the synchronous bookkeeping, not the round-trip.
  const dec = { type: 'main_phase', turn: 4, main_ordinal: 3,
                me: { life: 20, battlefield: [] }, opponent: { life: 20, battlefield: [] },
                plans: [{ index: 0, casts: ['Spell A', 'Spell B'], cast_order_canonical: ['Spell A', 'Spell B'] }] };
  function seed(planOrder) {
    S.choices = [1, 1]; S.steps = [{ n: 1 }, { n: 1 }];
    S.checkpoints = [{ histLen: 0 }, { histLen: 0 }, { histLen: 0 }];
    S.history = []; S.castOrder = {}; S.decision = dec; S.prev = null; S.busy = false;
    S.plan = planOrder.map(n => ({ name: n, kind: 'spell' }));
  }
  // Reordered queue [B, A] vs canonical [A, B] -> pins main_ordinal 3.
  seed(['Spell B', 'Spell A']);
  co.apply(0, 'reordered');
  chk(JSON.stringify(S.castOrder['3']) === JSON.stringify(['**', 'cast=Spell B', 'cast=Spell A']),
      `reordered queue pins castOrder[3]=[**,B,A] (got ${JSON.stringify(S.castOrder['3'])})`);
  chk(S.choices[S.choices.length - 1] === 0, 'commit pushes exactly the plan int (0) to --choices');
  const last = S.steps[S.steps.length - 1];
  chk(last && last.n === 1 && last.co === '3', 'step marks n=1 + co=3 (cast-order key)');
  S.busy = false; co.rollback();
  chk(!('3' in S.castOrder), 'undo drops the cast-order side-channel entry');
  // Canonical queue [A, B] -> pinned TOO (the queued order is authoritative, see above).
  seed(['Spell A', 'Spell B']);
  co.apply(0, 'canonical');
  chk(JSON.stringify(S.castOrder['3']) === JSON.stringify(['**', 'cast=Spell A', 'cast=Spell B']),
      'canonical queue is pinned as well (queued order is authoritative)');
  // A SINGLE-cast commit still pins nothing: there is no order to respect, and pinning would put a
  // --cast-order on every reference for no reason.
  const dec1 = { type: 'main_phase', turn: 4, main_ordinal: 3,
                 me: { life: 20, battlefield: [] }, opponent: { life: 20, battlefield: [] },
                 plans: [{ index: 0, casts: ['Spell A'] }] };
  S.choices = [1, 1]; S.steps = [{ n: 1 }, { n: 1 }];
  S.checkpoints = [{ histLen: 0 }, { histLen: 0 }, { histLen: 0 }];
  S.history = []; S.castOrder = {}; S.decision = dec1; S.prev = null; S.busy = false;
  S.plan = [{ name: 'Spell A', kind: 'spell' }];
  co.apply(0, 'single');
  chk(Object.keys(S.castOrder).length === 0, 'a single-cast commit pins no castOrder');

  // ---- FULL LINE ORDER: casts AND board activations, marked with a leading "*" -----------------
  // (2026-09-10.) `cast_order_canonical` lists hand casts only, so a queued board ACTIVATION was
  // filtered out of the pin entirely and the engine ran it in its trailing pass, ordered by
  // battlefield index. When the queued entries and the matched plan's ACTIONS are the same
  // multiset, the whole sequence is pinned instead, with the "*" marker that tells
  // ReorderPlanCasts to widen its reorderable slot set. Every plan above carries no `actions`
  // array, which is exactly the fallback case -- those assertions are the back-compat half.
  const decF = { type: 'main_phase', turn: 6, main_ordinal: 7,
                 me: { life: 20, battlefield: [] }, opponent: { life: 20, battlefield: [] },
                 plans: [{ index: 0, casts: ['Wild Growth', 'Clue Token', 'Emiel the Blessed'],
                           cast_order_canonical: ['Wild Growth', 'Clue Token'],
                           actions: [{ card: 'Wild Growth' },
                                     { card: 'Emiel the Blessed', activate: true, verb: 'blink' },
                                     { card: 'Clue Token', activate: true }] }] };
  function seedF(planOrder) {
    S.choices = [1, 1]; S.steps = [{ n: 1 }, { n: 1 }];
    S.checkpoints = [{ histLen: 0 }, { histLen: 0 }, { histLen: 0 }];
    S.history = []; S.castOrder = {}; S.decision = decF; S.prev = null; S.busy = false;
    S.plan = planOrder.map(n => ({ name: n, kind: n === 'Wild Growth' ? 'permanent' : 'activate' }));
  }
  // "crack the Clue to draw, THEN blink" -- the order the enumerated vector never offers.
  seedF(['Clue Token', 'Wild Growth', 'Emiel the Blessed']);
  co.apply(0, 'full order');
  chk(JSON.stringify(S.castOrder['7'])
      === JSON.stringify(['**', 'act=Clue Token', 'cast=Wild Growth', 'act=Emiel the Blessed']),
      `the whole queued segment is pinned with the ** marker (got ${JSON.stringify(S.castOrder['7'])})`);
  S.busy = false; co.rollback();
  chk(!('7' in S.castOrder), 'undo drops the full-order side-channel entry too');
  // THE WHOLE SEGMENT (the "**" list, 2026-10-22; USER: "The viewer should use exactly the order I
  // give."): the LAND and each Land's Edge discard are steps of the sequence too, at their queue
  // positions -- the "*" form left both out, so the engine played the land first and fired Land's Edge
  // after every cast whatever the queue said.
  seedF(['Clue Token', 'Wild Growth', 'Emiel the Blessed']);
  S.plan.splice(1, 0, { name: 'Aether Hub', kind: 'land' });
  S.plan.push({ name: 'Mountain', kind: 'le' });
  co.apply(0, 'full order + land');
  chk(JSON.stringify(S.castOrder['7'])
      === JSON.stringify(['**', 'act=Clue Token', 'land=Aether Hub', 'cast=Wild Growth',
                          'act=Emiel the Blessed', 'le=Mountain']),
      `the land and a Land’s Edge discard ride the pin at their queue positions (got ${JSON.stringify(S.castOrder['7'])})`);
  // A queue that does NOT name every plan action (an implicit sac-for-mana) is pinned all the same: the
  // ENGINE places what nobody queued (TurnSolver::ApplyHumanSequencePin). The old cast-only fallback
  // here is exactly what dropped the activation order.
  seedF(['Clue Token', 'Wild Growth']);
  co.apply(0, 'partial');
  chk(JSON.stringify(S.castOrder['7']) === JSON.stringify(['**', 'act=Clue Token', 'cast=Wild Growth']),
      `a queue that misses a plan action still pins its own order (got ${JSON.stringify(S.castOrder['7'])})`);
  // "cast Sol Ring, then play the Forest": ONE cast and a land is two steps, so it is pinned -- the land
  // after the cast, where the human put it.
  const decL = { type: 'main_phase', turn: 2, main_ordinal: 9,
                 me: { life: 20, battlefield: [] }, opponent: { life: 20, battlefield: [] },
                 plans: [{ index: 0, land: 'Forest', casts: ['Sol Ring'] }] };
  S.choices = [1, 1]; S.steps = [{ n: 1 }, { n: 1 }];
  S.checkpoints = [{ histLen: 0 }, { histLen: 0 }, { histLen: 0 }];
  S.history = []; S.castOrder = {}; S.decision = decL; S.prev = null; S.busy = false;
  S.plan = [{ name: 'Sol Ring', kind: 'permanent' }, { name: 'Forest', kind: 'land' }];
  co.apply(0, 'land after cast');
  chk(JSON.stringify(S.castOrder['9']) === JSON.stringify(['**', 'cast=Sol Ring', 'land=Forest']),
      `a land queued after a cast is pinned after it (got ${JSON.stringify(S.castOrder['9'])})`);
  return fails;
}
// The live client state. newGame() rebinds `let S` to a fresh object, so always re-read through the
// captured accessor rather than caching a stale reference.
function S(win) { return win.__getS(); }

// Wait until the client is at a genuine rest point: not mid-request (S.busy false) AND the async
// auto-advance chain (advanceTo -> commitLine -> step, each detached via its own await) has fully
// unwound. step() sets S.busy=true synchronously on entry, so a false reading between two timer
// ticks means no spawn is in flight and no chained step was scheduled.
function settle(win) {
  const tick = () => new Promise(r => win.setTimeout(r, 0));
  return (async () => {
    for (let i = 0; i < 20000; i++) {
      await tick();
      const st = S(win);
      if (st && !st.busy) { await tick(); const s2 = S(win); if (s2 && !s2.busy) return; }
    }
    throw new Error('settle timeout');
  })();
}

// A stable, comparable snapshot of the rendered history panel (the user-visible artifact). Reads the
// live DOM #hist list so it reflects exactly what the user sees, not just the S.history model.
function histSnapshot(win) {
  return Array.from(win.document.querySelectorAll('#hist li')).map(li => {
    const t = (li.querySelector('.t') || {}).textContent || '';
    const lab = (li.querySelector('.lab') || {}).textContent || '';
    return `${t}|${lab}|${li.className.trim()}`;
  });
}
function diff(a, b) {
  const n = Math.max(a.length, b.length), rows = [];
  for (let i = 0; i < n; i++) if (a[i] !== b[i]) rows.push(`  [${i}] before=${JSON.stringify(a[i])}  after=${JSON.stringify(b[i])}`);
  return rows;
}

// Drive one forward pass at the current decision, then settle. Returns false if there was nothing to
// do (game over / no decision). Decisions are driven through the SAME client entry points the GUI
// buttons call, so the bookkeeping (steps/checkpoints/history) is exercised exactly as in the browser:
//   - mulligan  -> KEEP the hand (commitMulligan(d,1)); durdling never wins, so we just want to play
//   - bottom    -> follow the AI's fill and commit the batch (commitBottomBatch)
//   - main      -> empty "Commit turn" (auto-passes the rest of the turn — the #2 auto-advance path)
//   - other sub -> the heuristic default via pushChoice
// Which decision types a scenario actually reached. A scenario only guards the types it PLAYS INTO,
// so without this the pass tells you nothing about coverage (an empty "Commit turn" line develops no
// board, so it may never reach e.g. a combat-damage lackey_put). --verbose prints the tally.
const TYPES_SEEN = new Map();
// Every panel-render error hit while walking a game, as "<type>: <message>". renderBoard() renders
// the modal for each sub-decision, but it is reached through an un-awaited async chain, so a throw
// inside a *PanelHtml function became a swallowed promise rejection and the check stayed green while
// the browser froze on a blank board (the lackey_put ReferenceError, shipped in 92c7ce07). Rendering
// it here as well makes that a hard, attributable failure.
const PANEL_ERRORS = [];
const RENDERED_TYPES = new Set();
async function stepForward(win, mainMode) {
  const st = S(win);
  if (st.over || !st.decision) return false;
  const d = st.decision, t = d.type;
  TYPES_SEEN.set(t, (TYPES_SEEN.get(t) || 0) + 1);
  if (t !== 'main_phase' && (win.__subdecisions || []).includes(t)) {
    try {
      win.__panel(d, t);
      const rendered = win.document.getElementById('decpanel');
      if (rendered && !rendered.innerHTML) PANEL_ERRORS.push(`${t}: panel rendered EMPTY`);
      else RENDERED_TYPES.add(t);
    } catch (e) { PANEL_ERRORS.push(`${t}: ${e && e.message ? e.message : e}`); }
  }
  // 'ai': play the model's own plan (index 0) through applyAccepted — the same entry point the
  // "click an enumerated plan" button uses — so the board develops and in-game decisions are reached.
  if (t === 'main_phase' && mainMode === 'ai') { st.plan = []; win.applyAccepted(0, 'AI plan'); }
  else if (t === 'main_phase') { st.plan = []; win.commitTurn(); }
  else if (t === 'mulligan') { win.commitMulligan(d, 1); }        // keep
  else if (t === 'bottom') { win.followAiBottom(d); win.commitBottomBatch(d); }
  else if (t === 'firebreathe') { win.commitFirebreathe(d, d.heuristic_default == null ? (d.max_count || 0) : d.heuristic_default); }
  else if (t === 'storage_hold') { win.commitStorageHold(d, d.heuristic_default == null ? 0 : d.heuristic_default); }
  else { const def = (d.heuristic_default == null ? 0 : d.heuristic_default); win.pushChoice(d, def, `${t}:auto`); }
  await settle(win);
  return true;
}

async function startGame(win, sc) {
  const opt = Array.from(win.document.getElementById('deck').options).find(o => o.value.replace(/\.[^.]+$/, '').toLowerCase() === sc.deck.toLowerCase());
  if (!opt) throw new Error('deck not listed: ' + sc.deck);
  win.document.getElementById('deck').value = opt.value;
  // A check that pins a CARD has to pin the LIST too. #deck holds only a deck NAME; the archived
  // lists live in #version as their own entries (server.js listDecks: id "<file>@<variant>"), and
  // fillVersions defaults to the SHIPPING list. So a card the shipping list has since cut leaves the
  // check silently playing a game it never meant to play -- which is exactly what happened to the
  // colourless-first repro when Wirewood Lodge was cut from StompySurprise. Match on the entry id
  // rather than DECK_META: that is a top-level `const`, so it is a lexical global and NOT a property
  // of `window` (the same reason the panel bridges are injected explicitly).
  win.fillVersions();
  if (sc.version) {
    const vsel = win.document.getElementById('version');
    const vopt = Array.from(vsel.options).find(o => o.value.endsWith('@' + sc.version));
    if (!vopt) throw new Error(`deck ${sc.deck} has no archived list "${sc.version}"`);
    if (vopt.disabled) throw new Error(`archived list ${sc.version} is unplayable (no profile)`);
    vsel.value = vopt.value;
  }
  win.document.getElementById('seed').value = String(sc.seed);
  // NO #maxturns input: ce487708 removed the box because max_turns keys the search's horizon, so
  // it is a FIXED const (MAX_TURNS = 8) rather than a user setting. This line used to write it and
  // threw `Cannot set properties of null` — which the runner catches with process.exit(2), so the
  // WHOLE check died here and not one scenario ever ran (that is why the lackey_put panel's
  // ReferenceError shipped: this is the only check that renders index.html's panels). A scenario's
  // `turns` is now an assertion about the page's constant, not an input.
  if (sc.turns != null && win.__MAX_TURNS !== sc.turns) {
    throw new Error(`scenario wants ${sc.turns} turns but index.html pins MAX_TURNS=${win.__MAX_TURNS}`);
  }
  await win.newGame();
  await settle(win);
}

async function playScenario(sc) {
  const win = buildDom();
  await settle(win);                              // loadDecks resolved
  await startGame(win, sc);

  // Forward pass through the game, snapshotting (choices, history) at every rest point BEFORE each
  // pass. We drive "Commit turn" (auto-passes the rest of the turn) since that is precisely the
  // auto-advance path issue #2 fingers.
  const rests = [];   // { choices, hist } captured at each user rest point, in order
  TYPES_SEEN.clear();   // tally THIS scenario's forward pass only (the undo passes replay it)
  let guard = 0;
  while (!S(win).over && guard++ < 80) {
    if (!S(win).decision) break;
    rests.push({ choices: S(win).choices.slice(), hist: histSnapshot(win) });
    if (!(await stepForward(win, sc.main))) break;
  }
  if (VERBOSE) {
    console.log(`  [${sc.deck} s${sc.seed}] played ${rests.length} rest points, over=${S(win).over}`);
    console.log(`  [${sc.deck} s${sc.seed}] decision types reached: ` +
                [...TYPES_SEEN].map(([t, n]) => `${t}×${n}`).join(' ')); }

  // Property: from rest R, take ONE more forward pass and undo it — the undo must reproduce rest R's
  // history EXACTLY (stateless replay ⇒ undo-then-nothing == never having taken the step). A fresh DOM
  // per R isolates each check from prior-undo residue.
  const failures = [];
  for (let r = rests.length - 1; r >= 1; r--) {
    const fresh = buildDom();
    await settle(fresh);
    await startGame(fresh, sc);
    let g2 = 0;
    while (!S(fresh).over && g2++ < 80 && S(fresh).choices.length < rests[r].choices.length) {
      if (!(await stepForward(fresh, sc.main))) break;
    }
    if (S(fresh).choices.length !== rests[r].choices.length) continue;   // couldn't reach this rest deterministically
    const atR = histSnapshot(fresh);
    if (S(fresh).over || !S(fresh).decision) continue;
    await stepForward(fresh, sc.main);   // one more forward pass
    await fresh.undo();                  // then undo it
    await settle(fresh);
    const afterUndo = histSnapshot(fresh);
    const rows = diff(atR, afterUndo);
    if (rows.length) failures.push({ r, atR, afterUndo, rows });
  }
  return { deck: sc.deck, seed: sc.seed, rests: rests.length, over: S(win).over, failures };
}

// Board-activated abilities (Krenko's "{T}: create X Goblins"; a Siege-Gang / Skirk Prospector sac
// outlet). The engine enumerates these INSIDE its plans and commits them with the ordinary
// `cast=<name>` verb — but the card is on the BATTLEFIELD, and the GUI's cast route only reaches the
// HAND, so for a long time there was no way for a human to use one at all: clicking Krenko did
// nothing. This drives the real board click and asserts the ability actually resolves, which is the
// only way to catch the affordance silently disappearing again (the plan-driven scenarios below
// commit plan indices directly, so they would never notice).
async function testBoardActivation() {
  const fails = [];
  const chk = (c, m) => { if (!c) fails.push(m); };
  const win = buildDom(); await settle(win);
  await startGame(win, { deck: 'Goblins', seed: 2, turns: 8 });
  const st = () => S(win);
  let guard = 0;
  while (guard++ < 40 && !(st().decision.type === 'main_phase' && st().decision.turn === 3)) {
    await stepForward(win, 'ai');
  }
  chk(st().decision && st().decision.turn === 3, 'reached Goblins s2 turn 3 (Krenko in play via a Lackey hit)');
  if (fails.length) return fails;

  const thumb = (n) => [...win.document.getElementById('board').querySelectorAll('.thumb[data-name]')]
                        .find(t => t.dataset.name === n);
  const krenko = thumb('Krenko, Mob Boss');
  chk(!!krenko, 'Krenko is rendered on the battlefield');
  chk(krenko && krenko.hasAttribute('data-activate'), 'Krenko is CLICKABLE (data-activate) — the ability is reachable');
  chk(thumb('Goblin Lackey') && !thumb('Goblin Lackey').hasAttribute('data-activate'),
      'a permanent with no activated ability stays non-clickable');
  if (!krenko || !krenko.hasAttribute('data-activate')) return fails;

  krenko.dispatchEvent(new win.MouseEvent('click', { bubbles: true }));
  chk(st().plan.length === 1 && st().plan[0].kind === 'activate', 'one click queues an activate entry');
  krenko.dispatchEvent(new win.MouseEvent('click', { bubbles: true }));
  chk(st().plan.length === 0, 'clicking again (past the cap) removes it');
  krenko.dispatchEvent(new win.MouseEvent('click', { bubbles: true }));

  const goblinsBefore = (st().decision.me.battlefield || [])
    .filter(p => !p.is_land && !/Token/i.test(p.name)).length;
  await win.commitLine(); await settle(win);
  chk(!S(win).hadReject, 'the activation line is ACCEPTED by the engine (not a reject)');
  const after = st().decision || st().result;
  const tokens = (((after || {}).me || {}).battlefield || []).filter(p => /Goblin Token/i.test(p.name)).length;
  // Krenko: X = Goblins controlled at resolution (itself + the other Goblins, tokens not yet there).
  chk(tokens === goblinsBefore, `the ability RESOLVED: ${tokens} tokens for ${goblinsBefore} Goblins controlled`);
  return fails;
}

// THE "＋ Plan ahead" PICKER (the stated rest, docs/design/viewer-partial-line-payment-2026-12-25.md), CLICKED. The
// line-build check covers the token building (checkStatedRest); this is the only layer that sees the DOM path: the ghost
// button opens the picker, its buttons add planned items (chips with ✕ after the queue), ✕ removes one, Done closes it,
// and the next commit carries the items as `rest=` tokens on its "**" pin -- which the engine accepts (an optional
// demand only: nothing planned is performed). Goblins s2 T3, the board testBoardActivation reaches (Krenko in play).
async function testPlanAhead() {
  const fails = [];
  const chk = (c, m) => { if (!c) fails.push(m); };
  const win = buildDom(); await settle(win);
  await startGame(win, { deck: 'Goblins', seed: 2, turns: 8 });
  const st = () => S(win);
  const doc = win.document;
  const click = el => el.dispatchEvent(new win.MouseEvent('click', { bubbles: true }));
  let guard = 0;
  while (guard++ < 40 && !(st().decision.type === 'main_phase' && st().decision.turn === 3)) {
    await stepForward(win, 'ai');
  }
  chk(st().decision && st().decision.turn === 3, 'reached Goblins s2 turn 3');
  if (fails.length) return fails;
  chk(!(st().rest || []).length, 'a new turn starts with nothing planned');
  const btn = doc.getElementById('planahead');
  chk(!!btn, 'the plan bar shows the "＋ Plan ahead" ghost button');
  if (!btn) return fails;
  click(btn); await settle(win);
  const panel = doc.getElementById('decpanel');
  chk(st().planPick && st().planPick.step === 'menu', 'the button opens the picker (S.planPick = menu)');
  chk(/Plan ahead \(optional\)/.test(panel.innerHTML), 'the picker renders in the decision panel');
  chk(st().planCards && (st().planCards.deck || []).length > 0, 'the picker loaded the deck list (/api/plan-cards)');
  // Attack with: one button per untapped creature of ours, carrying its number.
  const me = st().decision.me || {};
  const creature = (me.battlefield || []).find(p => p.power != null && !p.tapped);
  chk(!!creature, 'the board holds an untapped creature to plan an attack with');
  if (!creature) return fails;
  const atkBtn = () => [...panel.querySelectorAll('[data-pl]')].find(b => {
    const it = JSON.parse(b.dataset.pl); return it.kind === 'atk' && it.num === creature.num; });
  chk(!!atkBtn(), `an "Attack with" button for ${creature.name} #${creature.num}`);
  if (!atkBtn()) return fails;
  click(atkBtn()); await settle(win);
  chk((st().rest || []).length === 1 && st().rest[0].kind === 'atk' && st().rest[0].num === creature.num,
      'clicking it adds one planned attack, bound to the creature\'s number');
  // A library card a tutor will find (contents, not order).
  const libBtn = [...panel.querySelectorAll('[data-pl]')].find(b => JSON.parse(b.dataset.pl).from === 'library');
  chk(!!libBtn, 'the "card a tutor will find" section offers the library contents');
  if (libBtn) { click(libBtn); await settle(win); }
  chk((st().rest || []).length === 2, 'a second item is added after the first');
  // A token entry adds the token AND its activation, bound to it (@k).
  const tokBtn = panel.querySelector('[data-pltok]');
  chk(!!tokBtn, 'the token section is offered');
  if (tokBtn) {
    click(tokBtn); await settle(win);
    const r = st().rest || [];
    chk(r.length === 4 && r[2].kind === 'tok' && r[3].kind === 'act' && r[3].bindPlanned === 2,
        'a token entry adds the token and an activation bound to it');
  }
  // Done closes the picker; the chips stay on the plan bar.
  const done = panel.querySelector('[data-plcancel]');
  chk(!!done, 'the picker has a Done button');
  if (done) { click(done); await settle(win); }
  chk(!st().planPick, 'Done closes the picker');
  const chips = () => [...doc.querySelectorAll('.chip.planned')];
  chk(chips().length === (st().rest || []).length, `one "planned" chip per item (${chips().length} vs ${(st().rest || []).length})`);
  // ✕ on the token removes it together with the activation bound to it.
  if (tokBtn && chips().length === 4) {
    const x = chips()[2].querySelector('.x[data-rmrest]');
    chk(!!x, 'a chip has a ✕');
    if (x) { click(x); await settle(win); }
    chk((st().rest || []).length === 2 && chips().length === 2, '✕ on the token removes it and its bound activation');
  }
  // ✕ on the library card leaves the attack.
  const x1 = chips()[1] && chips()[1].querySelector('.x[data-rmrest]');
  if (x1) { click(x1); await settle(win); }
  chk((st().rest || []).length === 1 && st().rest[0].kind === 'atk', '✕ on one item leaves the others');
  // Commit an ordinary line: the pin carries the planned attack as a rest= token, and the engine accepts it.
  const krenko = [...doc.getElementById('board').querySelectorAll('.thumb[data-name]')].find(t => t.dataset.name === 'Krenko, Mob Boss');
  chk(krenko && krenko.hasAttribute('data-activate'), 'Krenko is clickable');
  if (!krenko) return fails;
  click(krenko);
  const ordinal = String(st().decision.main_ordinal);
  await win.commitLine(); await settle(win);
  chk(!st().hadReject, 'the line with a planned attack is ACCEPTED by the engine');
  const pin = (st().castOrder || {})[ordinal] || [];
  const want = `rest=atk/${creature.num}//${creature.name}`;
  chk(pin[0] === '**' && pin.includes(want), `the commit's pin carries ${want} (got ${JSON.stringify(pin)})`);
  return fails;
}

// The QUEUE-time activation picker (a source offering several distinct activations). It is not an
// engine decision type, so viewer_decision_types_check.js cannot see it and it renders only on
// boards a walked game may never reach — exactly the shape of the lackey_put ReferenceError. Render
// it directly against each verb so a break is caught whatever the deck does.
function testActivationPicker(win) {
  const fails = [];
  const chk = (c, m) => { if (!c) fails.push(m); };
  const cases = [
    { src: 'Stoneforge Mystic', opts: [{ verb: 'sfput', mode: null, name: 'Colossus Hammer' },
                                       { verb: 'sfput', mode: null, name: 'Bonesplitter' }] },
    { src: "Umezawa's Jitte",   opts: [{ verb: 'jittemode', mode: 1, name: "Umezawa's Jitte" },
                                       { verb: 'jittemode', mode: 2, name: "Umezawa's Jitte" }] },
    { src: 'Balan, Wandering Knight', opts: [{ verb: 'attachall', mode: null, name: 'Balan, Wandering Knight' },
                                             { verb: 'cast', mode: null, name: 'Balan, Wandering Knight' }] },
  ];
  cases.forEach(pick => {
    let html;
    try { html = win.__actpick(pick); }
    catch (e) { fails.push(`${pick.src}: threw ${e && e.message ? e.message : e}`); return; }
    chk(html && html.length > 0, `${pick.src}: picker rendered EMPTY`);
    const n = (html.match(/data-actopt="\d+"/g) || []).length;
    chk(n === pick.opts.length, `${pick.src}: rendered ${n} option tiles, expected ${pick.opts.length}`);
    chk(/data-actopt="-1"/.test(html), `${pick.src}: no Cancel button`);
  });
  return fails;
}

// CLUE FUSE, the GLOBAL option (docs/design/viewer-line-macros.md). USER, after the first cut:
// "I think I would much prefer to have the clue creation as a global option. It's kind of a pain to
// constantly have pop-ups."
//
// This is the only layer that can see the regression that prompted it. The line-build check drives
// linebuild.js, which knows nothing about options or pickers; the protocol and validate checks see
// the committed LINE, which is identical either way. The defect lived entirely in how many entries
// the click path offers: offering "Investigate & crack" beside the plain Investigate made
// `opts.length` 2, and toggleActivate opens a modal on `> 1` -- so a one-click activation became a
// dialog on every single investigate, on the deck that investigates most.
//
// PINS: the pair collapses to exactly ONE option in BOTH states (no dialog either way, which is what
// "global option" has to mean); the surviving option is the right flavour; the default is ON; the
// pref round-trips through localStorage (it must outlive a game AND a server restart); a source with
// no investigate is untouched; and clicking a fused Investigate OFF takes its deferred crack with it
// rather than orphaning it.
function testClueFuseOption(win) {
  const S = win.__getS(), fails = [];
  const chk = (c, m) => { if (!c) fails.push(m); };
  let di = 9000;
  // A synthetic main-phase frame whose land offers ONE activation: an Investigate. This is the exact
  // shape the regression hit -- the engine enumerates one action, the viewer used to offer two.
  const frame = (extraActions) => {
    S.decision = {
      type: 'main_phase', decision_index: ++di, turn: 3, phase: 'pre_main',
      me: { hand: [], battlefield: [{ name: 'Conservatory', num: 13, is_land: true }],
            land_drops_left: 0 },
      opponent: { life: 20 },
      plans: [{ index: 0, summary: 'investigate',
                actions: [{ card: 'Conservatory', activate: true, makes_clue: true }]
                          .concat(extraActions || []) }],
    };
    S.plan = []; S.over = false;
    return S.decision;
  };

  // ---- the default, and the collapse in BOTH states -------------------------------------------
  try { win.localStorage.removeItem('mdt_queue'); } catch (e) { /* jsdom always has it */ }
  chk(win.clueFuseEnabled() === true, 'clue fuse does not default ON (the user asked for it ON)');

  frame();
  let opts = win.clickActivationOptions('Conservatory');
  chk(opts.length === 1, `default ON: click offers ${opts.length} options, expected 1 (>1 opens the modal)`);
  chk(opts.length === 1 && !!opts[0].fuseClue, 'default ON: the surviving option is not the FUSED one');

  win.setQueueOpt('clue_fuse', false);
  chk(win.clueFuseEnabled() === false, 'setQueueOpt(false) did not take effect');
  frame();
  opts = win.clickActivationOptions('Conservatory');
  chk(opts.length === 1, `OFF: click offers ${opts.length} options, expected 1 (OFF must not pop a dialog either)`);
  chk(opts.length === 1 && !opts[0].fuseClue && !!opts[0].makesClue,
      'OFF: the surviving option is not the PLAIN investigate');

  // ---- persistence: it has to outlive a reload, not just a render -----------------------------
  // Asserted through the STORE, because that is what a new page load reads. A pref kept only in S
  // would pass every in-session check and still be gone after a server restart.
  let raw = null;
  try { raw = JSON.parse(win.localStorage.getItem('mdt_queue') || '{}'); } catch (e) { /* below */ }
  chk(raw && raw.clue_fuse === false, `pref did not persist to localStorage (got ${JSON.stringify(raw)})`);
  win.setQueueOpt('clue_fuse', true);
  try { raw = JSON.parse(win.localStorage.getItem('mdt_queue') || '{}'); } catch (e) { raw = null; }
  chk(raw && raw.clue_fuse === true, 'flipping the pref back did not persist');

  // ---- a source with no investigate is untouched ------------------------------------------------
  S.decision = {
    type: 'main_phase', decision_index: ++di, turn: 3, phase: 'pre_main',
    me: { hand: [], battlefield: [{ name: 'Emiel the Blessed', num: 21 }], land_drops_left: 0 },
    opponent: { life: 20 },
    plans: [{ index: 0, summary: 'blink', actions: [
      { card: 'Emiel the Blessed', activate: true, verb: 'blink', blink_target: 10,
        blink_target_name: 'Cloud of Faeries', blink_count: 1, repeatable: true }] }],
  };
  S.plan = [];
  const blinkOpts = win.clickActivationOptions('Emiel the Blessed');
  chk(blinkOpts.length === 1 && blinkOpts[0].verb === 'blink',
      `a non-investigate source was disturbed: ${JSON.stringify(blinkOpts.map(o => o.verb))}`);

  // ---- clicking a fused Investigate OFF takes its crack with it ---------------------------------
  // The cap path in toggleActivate used a bare splice, which removed the Investigate and left the
  // DEFERRED crack queued as an orphan segment -- a line that sacrifices a Clue nothing made.
  frame();
  win.toggleActivate('Conservatory');
  const queued = S.plan.length;
  chk(queued === 2, `a fused click queued ${queued} entries, expected 2 (investigate + deferred crack)`);
  chk(S.plan.length === 2 && S.plan[0].fuse === 'clue' && S.plan[1].fused === 'clue'
      && S.plan[1].defer === true, 'the fused pair is not (investigate, deferred crack)');
  win.toggleActivate('Conservatory');            // at the cap -> this removes it again
  chk(S.plan.length === 0,
      `clicking the fused Investigate off left ${S.plan.length} entr${S.plan.length === 1 ? 'y' : 'ies'} `
      + `(an orphaned crack), expected 0: ${JSON.stringify(S.plan.map(p => p.name))}`);
  return fails;
}

// LOOP THE LAST K COMMITTED LINES (docs/design/viewer-line-macros.md, feature 3).
// USER 2026-09-11, mid-game on EldraziDisplacerFlicker: "it would be nice if loops like kitchen
// activate -> untap were possible to repeat".
//
// The EXPANSION is linebuild's and is pinned there (viewer_linebuild_check.js); what only a DOM can
// see is the half that decides whether the human can reach it at all: is the control offered, is it
// offered only when it is real, does the central dialog wire through to the queue, and does the
// committed-segment log it reads survive an undo. Every one of those fails SILENTLY -- a control
// that never appears looks exactly like a feature that was never built, which is how the loop the
// user asked for would ship inert.
//
// DOM-only, off synthetic frames: the loop's own arithmetic is engine truth and is driven for real
// against the user's saved game in test/viewer_line_macros_check.py.
function testLoopMacro(win) {
  const S = win.__getS(), fails = [];
  const chk = (c, m) => { if (!c) fails.push(m); };
  let di = 7000;
  const frame = (turn) => {
    S.decision = {
      type: 'main_phase', decision_index: ++di, turn: turn || 4, phase: 'pre_main', main_ordinal: 9,
      me: { hand: [], battlefield: [{ name: 'Kitchen', num: 29, is_land: true }], land_drops_left: 0 },
      opponent: { life: 20 }, plans: [{ index: 0, summary: 'pass', actions: [] }],
    };
    S.plan = []; S.over = false; S.loopPick = null; S.macroRun = null;
    return S.decision;
  };
  // The two lines one EDF iteration commits as: the fused Investigate, then the deferred crack
  // together with the blink that untaps the land it just tapped.
  const segA = () => [{ name: 'Kitchen', src: 'Kitchen', kind: 'activate', verb: 'cast', fuse: 'clue' }];
  const segB = () => [{ name: 'Clue Token', src: 'Clue Token', kind: 'activate', verb: 'cast',
                        defer: true, fused: 'clue' },
                      { name: 'Eldrazi Displacer', src: 'Eldrazi Displacer', kind: 'activate',
                        verb: 'blink', repeatable: true, blinkTarget: 42, blinkCount: 1 }];
  const commit = (entries, turn, at) => ({ at, turn: turn || 4, entries });

  // ---- not offered when there is nothing to loop ------------------------------------------------
  frame(); S.steps = []; S.committed = [];
  chk(win.loopAvailable() === false, 'the loop control is offered with no committed line');

  // ---- offered once the loop has been played once -----------------------------------------------
  S.steps = [{ n: 1 }, { n: 1 }];
  S.committed = [commit(segA(), 4, 1), commit(segB(), 4, 2)];
  chk(win.loopAvailable() === true, 'the loop control is NOT offered after committing a loopable line');
  chk(win.loopTail().length === 2, `loopTail saw ${win.loopTail().length} lines, expected 2`);

  // ...and it is a real BOARD control, not a history-panel affordance (the play-viewer decision
  // principle: central dialog or board clicks, never the history panel).
  win.renderBoard();
  chk(!!win.document.getElementById('loopp'), 'the ⟲ Loop button does not render in the plan bar');
  chk(!win.document.getElementById('hist').querySelector('[id^=loop]'),
      'a loop control leaked into the history panel');

  // ---- the two-step central dialog reaches the queue --------------------------------------------
  win.document.getElementById('loopp').click();
  chk(S.loopPick && S.loopPick.k === null, 'clicking ⟲ Loop did not open the "how many lines?" step');
  let panel = win.document.getElementById('decpanel');
  chk(panel.className.indexOf('modal') >= 0 && panel.querySelectorAll('[data-loopk]').length === 2,
      `step 1 offered ${panel.querySelectorAll('[data-loopk]').length} line counts, expected 2 (k=1,2)`);
  panel.querySelector('[data-loopk="2"]').click();
  chk(S.loopPick && S.loopPick.k === 2, 'picking k did not advance to the "how many times?" step');
  panel = win.document.getElementById('decpanel');
  const ns = panel.querySelectorAll('[data-loopn]');
  chk(ns.length > 0, 'step 2 offered no repeat counts');
  // Pick ×3 and assert the QUEUE, which is the whole product: 2 lines x 3 = 6 committable segments,
  // each still the two separate lines a fused iteration has to be.
  const three = panel.querySelector('[data-loopn="3"]');
  chk(!!three, 'step 2 has no ×3');
  if (three) {
    three.click();
    chk(S.loopPick === null, 'the loop dialog stayed open after the pick');
    const segs = win.LineBuild.encodeSegments(S.plan);
    chk(segs.length === 6, `loop ×3 queued ${segs.length} lines, expected 6`);
    // A plain board activation writes act=, not cast= (cee9a4c1, USER 2026-10-06 "Frost Augur X?").
    chk(segs.every((s, i) => s === (i % 2 ? 'act=Clue Token;blink=Eldrazi Displacer@42*1' : 'act=Kitchen')),
        `loop ×3 queued the wrong lines: ${JSON.stringify(segs)}`);
    chk(S.macroRun && S.macroRun.kind === 'loop' && S.macroRun.segs === 6,
        `macroRun not set for the honest stop: ${JSON.stringify(S.macroRun)}`);
  }

  // ---- not offered while a queue is half-built (that is ⟲ Repeat's job) -------------------------
  chk(win.loopAvailable() === false, 'the loop control is still offered with a queue already built');

  // ---- THE HONEST STOP. A macro that meets a line the board cannot pay must say how much of it
  // really happened, and must not leave the rest queued to re-commit on the next click. Driven
  // through handleVerdict's own reject branch (the live path), with two of six lines landed.
  S.macroRun = { kind:'loop', k:2, n:3, segs:6, perIter:2, done:2 };
  S.plan = win.LineBuild.loopBlock([segA(), segB()], 3);
  win.handleVerdict({ verdict:'illegal', reason:"'Clue Token' is not in hand",
                      decision:{ plans:[] } }, 'cast=Kitchen;cast=Clue Token');
  const vtxt = win.document.getElementById('verdict').textContent;
  chk(/2 of 6 lines committed/.test(vtxt), `the reject panel does not say what landed: ${vtxt.slice(0, 160)}`);
  chk(/1 complete iteration\b/.test(vtxt), `the reject panel does not count iterations: ${vtxt.slice(0, 200)}`);
  chk(/stay played/.test(vtxt), 'the reject panel does not say the committed lines stay played');
  chk(S.plan.length === 0, `the stale rest of the macro stayed queued (${S.plan.length} entries)`);
  chk(S.macroRun === null, 'macroRun survived the stop and would mis-count the next one');
  // ...and an ordinary (non-macro) rejection is untouched: no count, no queue wipe.
  S.plan = segA().concat(); S.macroRun = null;
  win.handleVerdict({ verdict:'illegal', reason:'nope', decision:{ plans:[] } }, 'cast=Kitchen');
  chk(!/lines committed/.test(win.document.getElementById('verdict').textContent),
      'a plain rejection grew a macro count');
  chk(S.plan.length === 1, 'a plain rejection cleared the queue');
  S.plan = [];

  // ---- a committed line from ANOTHER TURN is not part of this turn's loop ------------------------
  frame(5); S.steps = [{ n: 1 }, { n: 1 }];
  S.committed = [commit(segA(), 4, 1), commit(segB(), 4, 2)];
  chk(win.loopAvailable() === false, "last turn's lines are offered as this turn's loop");

  // ---- a once-per-turn resource is refused rather than offered and then rejected -----------------
  frame(4); S.steps = [{ n: 1 }, { n: 1 }];
  S.committed = [commit([{ name: 'Kitchen', kind: 'land' }], 4, 1), commit(segB(), 4, 2)];
  chk(win.loopTail().length === 1,
      `loopTail crossed a land drop (${win.loopTail().length} lines, expected 1)`);

  // ---- UNDO drops the records whose step is gone --------------------------------------------------
  // Keyed on S.steps.length, so this needs no undo hook -- which is the point: the castOrder and
  // firebreathe side channels each grew a bug from a hook that fell out of step.
  frame(4); S.steps = [{ n: 1 }, { n: 1 }];
  S.committed = [commit(segA(), 4, 1), commit(segB(), 4, 2)];
  S.steps.pop();
  chk(win.pruneCommitted().length === 1,
      `pruneCommitted kept ${win.pruneCommitted().length} records after an undo, expected 1`);
  S.steps = []; S.committed = []; S.plan = []; S.macroRun = null;
  return fails;
}

// THE PRIMARY BUTTON THAT CHANGES MEANING UNDER YOUR FINGER (USER 2026-09-11, seed 16 T4:
// "it goes to the 2nd phase for no reason and I can't finish the combo").
// =================================================================================================
// `#commit` is ONE button labelled `empty ? 'Pass phase' : 'Commit Line'`. The instant a line
// commits, S.plan empties, renderPlanbar redraws, and the same element -- same id, same position,
// same class -- becomes a PHASE PASS that discards the floating pool. Grinding a 60-segment
// Emiel/Cloud loop means clicking that one pixel over and over, so the click that lands just after a
// commit resolves ends the main phase instead of committing anything.
//
// DRIVEN AT THE USER'S OWN FRAME (seed 16 / gi 15, turn 4, main_ordinal 62 -- the two-Aura line
// `Overgrowth → Brushland #1, Wild Growth → Brushland #1`, plan 742). Pre-fix this appended
// `[742, -1]` and landed post_main with the pool gone; the engine replay of `...,742` alone stays in
// pre_main at ordinal 63 with {G:6,C:2}, so the extra pass was purely the client's.
//
// ONLY A DOM CAN SEE IT. The protocol sweep replays plan indices, the save audit replays a finished
// stream, and the line-builder knows nothing of buttons -- none of them can produce a click that
// lands on a button whose label changed a moment earlier. The four assertions below are the guard's
// whole contract, and three of them are ways the guard could be worse than useless:
//   * the rapid click is refused AND SAYS WHY (the bug);
//   * a genuine pass still works in two deliberate clicks (not a lockout);
//   * a DOUBLE-click never passes, however fast -- a naive arm/confirm would let click 1 arm and
//     click 2 confirm, reproducing the bug through the fix;
//   * a pass with an EMPTY pool stays ONE click (the common case must not grow a confirmation).
const AURA_PREFIX = ('1,0,-1,-1,24,-1,-1,55,-1,-1,4,0,1,1,1,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,'
  + '2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,1,2,6,13,12,29,30,62,125,364,365,366')
  .split(',').map(Number);

async function testPassGuard() {
  const fails = [];
  const chk = (c, m) => { if (!c) fails.push(m); };
  const sleep = (ms) => new Promise(r => setTimeout(r, ms));
  const win = buildDom(); await settle(win);
  const $ = (id) => win.document.getElementById(id);
  const opt = Array.from($('deck').options).find(o => o.value.replace(/\.[^.]+$/, '') === 'Eldrazi Displacer Flicker');
  if (!opt) { console.log('  SKIP pass guard: EldraziDisplacerFlicker not listed'); return fails; }
  $('deck').value = opt.value; $('seed').value = '16'; win.fillVersions();
  const st = S(win);
  // Inject the prefix rather than replay 65 clicks: the bug is about ONE click on ONE frame, and
  // the frame is reached identically either way (the protocol is a stateless replay from choices).
  st.choices = AURA_PREFIX.slice();
  st.steps = AURA_PREFIX.map(() => ({ n: 1 }));
  await win.step(); await settle(win);
  const d0 = st.decision;
  if (!d0 || d0.type !== 'main_phase' || d0.main_ordinal !== 62) {
    console.log('  SKIP pass guard: seed 16 no longer reaches T4 ordinal 62 at this prefix'
                + (d0 ? ` (got ${d0.type} ord=${d0.main_ordinal})` : ' (no decision)'));
    return fails;
  }
  const bru = (d0.me.battlefield || []).find(o => o.name === 'Brushland');
  if (!bru) { console.log('  SKIP pass guard: no Brushland on that board'); return fails; }
  win.tryEnchantDrop('Overgrowth', 'permanent', bru.num);
  win.tryEnchantDrop('Wild Growth', 'permanent', bru.num);
  chk(st.plan.length === 2, `the two Auras queued (${st.plan.length} entries)`);
  chk($('commit').textContent === 'Commit Line', 'the primary button reads "Commit Line" with a line queued');
  const n0 = st.choices.length;
  await win.commitLine(); await settle(win);
  chk(st.choices.length === n0 + 1 && st.choices[n0] === 742,
      `the two-Aura line committed as plan 742 (appended ${JSON.stringify(st.choices.slice(n0))})`);
  const d1 = st.decision;
  chk(d1 && d1.phase === 'pre_main', `the commit stays in pre_main (got ${d1 && d1.phase})`);
  const pool1 = win.floatingTotal(d1);
  chk(pool1 > 0, `there is still a floating pool to lose (${pool1})`);
  // ...and the button has silently become a phase pass. This is the setup, not the bug.
  chk($('commit').textContent === 'Pass phase',
      `the same button now reads "${$('commit').textContent}" -- the meaning flip this guards`);

  // ADJACENT, FOUND WHILE REPRODUCING: `decision.plans` is a RANKED TOP SLICE past the emit cap,
  // so array POSITION and `.index` stop agreeing -- this frame emits 200 plans carrying indices up
  // to 771. applyAccepted used to read `plans[planIndex]`, i.e. some OTHER plan, and decide the
  // human's full-order pin against a line the engine was not applying. Pinned on the real frame
  // because a synthetic one always has position == index and can never show it.
  chk(d0.plans_total && d0.plans.length < d0.plans_total,
      `this frame no longer overflows the emit cap (${d0.plans.length}/${d0.plans_total}) -- `
      + 'the positional-lookup hazard is not being exercised');
  chk(d0.plans.some((p, i) => p.index !== i),
      'the emitted plan list is in index order here, so position==index and the lookup is untested');
  chk(d0.plans[742] === undefined && !d0.plans.some(p => p.index === 742),
      'plan 742 is unexpectedly present; the cap-overflow case moved');
  // ...and the fix itself, on this real frame. The emitted list is a contiguous head followed by
  // ranked EXTRAS with high indices (measured here: positions 0..176 match, then 177 holds index
  // 216, 178 holds 432, ...). That gives both failure modes of a positional read, and both are
  // pinned:
  const pos = d0.plans.findIndex((p, i) => p.index !== i);
  chk(pos > 0, 'the emitted plan list is wholly in index order here -- the hazard is not exercised');
  if (pos > 0) {
    const extra = d0.plans[pos];
    //  (a) RECOVERED: a ranked extra's index is past the array, so `plans[idx]` read undefined and
    //      NO pin was emitted for it. planByIndex finds it, so the pin fires again.
    chk(d0.plans[extra.index] === undefined,
        `plans[${extra.index}] is addressable positionally -- the recovery case moved`);
    chk(win.planByIndex(d0, extra.index) === extra,
        `planByIndex(${extra.index}) did not return the plan carrying that index`);
    //  (b) WRONG PLAN: position `pos` holds a plan whose index is NOT `pos`, so committing plan
    //      `pos` used to read that stranger's actions and decide the pin against them.
    chk(d0.plans[pos].index !== pos, `plans[${pos}].index is ${pos} -- the wrong-plan case moved`);
    chk(win.planByIndex(d0, pos) === null,
        `planByIndex(${pos}) must be null (that index is not emitted), not a stranger`);
  }
  chk(win.planByIndex(d0, 742) === null, 'planByIndex must return null for a plan past the cap');
  if (fails.length) return fails;

  // 1) THE BUG: a click landing right after the commit must not pass, and must say why.
  $('commit').click(); await settle(win);
  chk(st.choices.length === n0 + 1,
      `the immediate click PASSED THE PHASE (choices ${JSON.stringify(st.choices.slice(n0))})`);
  chk(st.decision.phase === 'pre_main', `the immediate click advanced to ${st.decision.phase}`);
  chk(win.floatingTotal(st.decision) === pool1, 'the immediate click discarded the floating pool');
  chk(/right after your line committed/.test($('verdict').textContent || ''),
      'the refusal does not explain itself (a silent no-op reads as a frozen viewer)');

  // 2) A DOUBLE-click, past the dead time, must STILL not pass: the confirming click has to dwell.
  await sleep(800);
  $('commit').click(); $('commit').click(); await settle(win);
  chk(st.choices.length === n0 + 1,
      `a double-click passed the phase (choices ${JSON.stringify(st.choices.slice(n0))})`);
  chk(st.decision.phase === 'pre_main', 'a double-click advanced the phase');

  // 3) A DELIBERATE pass still works: arm, dwell, confirm.
  chk($('commit').textContent.indexOf('lose') > 0,
      `the armed button does not say what is at stake (reads "${$('commit').textContent}")`);
  await sleep(500);
  $('commit').click(); await settle(win);
  chk(st.choices.length === n0 + 2 && st.choices[n0 + 1] === -1,
      `a deliberate second click did NOT pass (choices ${JSON.stringify(st.choices.slice(n0))})`);
  chk(st.decision && st.decision.phase === 'post_main',
      `the deliberate pass did not reach post_main (got ${st.decision && st.decision.phase})`);

  // 4) A pass with an EMPTY pool stays ONE click -- the common case must not grow a confirmation.
  const d3 = st.decision;
  if (win.floatingTotal(d3) === 0 && d3.type === 'main_phase') {
    const n1 = st.choices.length;
    await sleep(800);
    $('commit').click(); await settle(win);
    chk(st.choices.length > n1, 'a pass with NO floating mana was needlessly guarded (one click must do)');
  } else {
    console.log('  note: post-pass frame still holds mana; the empty-pool arm is covered by unit logic only');
  }
  return fails;
}

// THE ORDER PIN MUST SURVIVE THE EMIT CAP (docs/design/viewer-pass-guard.md, "what is still open" —
// closed 2026-09-11).
// =================================================================================================
// `decision.plans` is a RANKED TOP SLICE once a frame overflows MTG_PLAY_PLANS_CAP (200 by default),
// so a plan PAST the cap is not in it at all. applyAccepted decides whether to emit the human's `*`
// full-order pin by comparing the queued entries against the matched plan's ACTIONS — so with no
// plan object there was no comparison, no pin, and the declared sequence silently reverted to
// enumerator order. On the deck this matters for, that is the common case, not the edge: the user's
// own seed-16 turn-4 frame (main_ordinal 62) enumerates 772 plans and emits 200.
//
// DRIVEN ON A LINE WHOSE ORDER NO PLAN EXPRESSES, because an order the enumerator already offers
// would be honoured by picking that plan and the pin's loss would be invisible: queue
// `Emiel: blink Cloud of Faeries` FIRST and `Overgrowth → Brushland #1` second. A census of that
// frame's 772 plans finds 385 mixing a cast with an activation and the activation LAST in every one
// (the enumerator emits board activations in battlefield-index order — human-line-order-as-is.md),
// so activation-first exists ONLY through the pin. The line resolves to plan 759, which is NOT in
// the emitted slice (758 and 761 are; 759/760/762/763 are not), so `planByIndex` returns null and
// the ONLY source for that plan's actions is the verdict's own `matched_plans`.
//
// Measured on this engine, same prefix, `--choices …,759` (MTG_LINE_ORDER_TRACE=1):
//   no pin  → `plan searched=0 human=0 vector: Overgrowth Emiel the Blessed` / `trailing Emiel …`
//   pinned  → `plan searched=1 human=1 vector: Emiel the Blessed Overgrowth` / `activate Emiel …`
//             then `cast Overgrowth`
// i.e. the pin is exactly what turns the declared sequence into the applied one.
//
// A `choose` VERDICT, deliberately: CheckLine sets plan_index = -1 there and the human's plan is one
// of the VARIANTS, so a fix that only carried the accept's own plan would leave this open — and on
// this deck the sub-decision dialog is the normal way a line commits.
//
// THE GUARD MUST NOT BECOME TAUTOLOGICAL, so this also pins that the plan's actions come from the
// ENGINE and not from the queue read back: `matched_plans` for the committed plan must carry the
// engine's own order (Overgrowth, then Emiel) — the OPPOSITE of what the human queued. A client
// that synthesised the actions from its own queue would pass every other assertion here and pin
// every line unconditionally, which is precisely the check it exists to be.
async function testPastCapOrderPin() {
  const fails = [];
  const chk = (c, m) => { if (!c) fails.push(m); };
  const win = buildDom(); await settle(win);
  const $ = (id) => win.document.getElementById(id);
  const opt = Array.from($('deck').options).find(o => o.value.replace(/\.[^.]+$/, '') === 'Eldrazi Displacer Flicker');
  if (!opt) { console.log('  SKIP past-cap order pin: EldraziDisplacerFlicker not listed'); return fails; }
  $('deck').value = opt.value; $('seed').value = '16'; win.fillVersions();
  const st = S(win);
  st.choices = AURA_PREFIX.slice();
  st.steps = AURA_PREFIX.map(() => ({ n: 1 }));
  await win.step(); await settle(win);
  const d0 = st.decision;
  if (!d0 || d0.type !== 'main_phase' || d0.main_ordinal !== 62) {
    console.log('  SKIP past-cap order pin: seed 16 no longer reaches T4 ordinal 62 at this prefix'
                + (d0 ? ` (got ${d0.type} ord=${d0.main_ordinal})` : ' (no decision)'));
    return fails;
  }
  const cloud = (d0.me.battlefield || []).find(o => o.name === 'Cloud of Faeries');
  const bru   = (d0.me.battlefield || []).find(o => o.name === 'Brushland');
  if (!cloud || !bru) {
    console.log('  SKIP past-cap order pin: that board no longer holds Cloud of Faeries + Brushland');
    return fails;
  }
  // PRECONDITION — without an overflowing frame this test proves nothing.
  chk(d0.plans_total && d0.plans.length < d0.plans_total,
      `this frame no longer overflows the emit cap (${d0.plans.length}/${d0.plans_total})`);

  // Queue the ACTIVATION FIRST, then the cast. toggleActivate queues directly when the outlet has a
  // single blink target (one Cloud of Faeries here) and arms for a board click when it has several —
  // both routes end in the same queued entry, so take whichever this board offers.
  win.__blink.arm('Emiel the Blessed');
  if (st.blinkMode) { win.__blink.at(cloud.num); }
  win.tryEnchantDrop('Overgrowth', 'permanent', bru.num);
  chk(st.plan.length === 2 && st.plan[0].name === 'Emiel the Blessed' && st.plan[0].kind === 'activate'
      && st.plan[1].name === 'Overgrowth',
      `the activation-first line did not queue (${JSON.stringify(st.plan.map(p => p.name + ':' + p.kind))})`);
  if (fails.length) return fails;

  // THE EMITTER CONTRACT, checked against the REAL route before the commit consumes the frame: the
  // validation carries each committable plan's own actions / cast_order_canonical (main.cpp
  // WriteValidation's `matched_plans`), including plans the decision JSON does not contain.
  const seg = win.LineBuild.encodeSegments(st.plan)[0];
  const v = server.runValidate(win.cfg({}), seg);
  chk(v && (v.verdict === 'choose' || v.verdict === 'accept'),
      `the activation-first line no longer validates (got ${v && v.verdict}: ${v && v.reason})`);
  const committable = (v && v.verdict === 'accept') ? [v.plan_index]
                                                    : ((v && v.variants) || []).map(x => x.plan_index);
  chk(committable.length > 0, 'the verdict names no committable plan at all');
  const missing = committable.filter(i => !((v.matched_plans || []).some(p => p && p.index === i)));
  chk(missing.length === 0,
      `the validation carries no matched_plans entry for plan(s) ${JSON.stringify(missing)} it can commit `
      + `(keys: ${v ? Object.keys(v).join(',') : 'none'}) -- the client cannot run the order guard for them`);
  const pastCap = committable.filter(i => win.planByIndex(d0, i) === null);
  chk(pastCap.length > 0,
      `every committable plan (${JSON.stringify(committable)}) is inside the emitted slice -- the `
      + 'past-cap case moved and this test is inert');

  const n0 = st.choices.length;
  await win.commitLine(); await settle(win);
  const idx = st.choices[n0];
  chk(st.choices.length === n0 + 1 && committable.indexOf(idx) >= 0,
      `the line committed as ${JSON.stringify(st.choices.slice(n0))}, none of ${JSON.stringify(committable)}`);
  chk(win.planByIndex(d0, idx) === null,
      `the committed plan ${idx} is in the emitted slice, so the OLD positional/planByIndex route `
      + 'would have found it -- this run does not exercise the past-cap path');
  // NOT TAUTOLOGICAL: the engine's view of that plan is the enumerator's order, not the queue's.
  const mp = ((v && v.matched_plans) || []).find(p => p && p.index === idx) || null;
  chk(mp && JSON.stringify((mp.actions || []).map(a => a.card))
            === JSON.stringify(['Overgrowth', 'Emiel the Blessed']),
      `matched_plans[${idx}] carries ${JSON.stringify(mp && (mp.actions || []).map(a => a.card))}, not the `
      + `ENGINE's own order ["Overgrowth","Emiel the Blessed"] -- if it ever equals the queue, the `
      + 'multiset guard is comparing the queue with itself and pins every line unconditionally');

  // THE FIX: a pin is emitted at all, and it is the human's queued order -- since 2026-10-22 the "**"
  // whole-segment form, which no longer depends on the plan object at all, so the past-cap case is the
  // ordinary case by construction.
  const pin = (st.castOrder || {})['62'] || null;
  chk(!!pin, 'NO cast-order pin was emitted for a plan past the emit cap -- the human\'s declared '
           + 'order reverts to enumerator order (viewer-pass-guard.md, "what is still open")');
  // (The blink step names its target and count -- WHICH blink -- since the 2026-10-22 review.)
  const blinkTok = `blink=Emiel the Blessed@${cloud.num}*1`;
  chk(JSON.stringify(pin) === JSON.stringify(['**', blinkTok, 'cast=Overgrowth']),
      `the pin is ${JSON.stringify(pin)}, not the queued ['**','${blinkTok}','cast=Overgrowth']`);
  // ...and it really reaches the engine: the same argv builder the live server spawns with.
  const argv = server.buildArgs(win.cfg({}), null, null, false);
  const at = argv.indexOf('--cast-order');
  chk(at > 0 && argv[at + 1] === `62:**|${blinkTok}|cast=Overgrowth`,
      `the pin does not reach argv (--cast-order ${at > 0 ? argv[at + 1] : 'ABSENT'})`);
  // Undo must drop it, like every other pin (the `co` step marker) -- a pin left behind describes a
  // decision that no longer happened, and would reorder whatever is committed there next.
  await win.undo(); await settle(win);
  chk(!((S(win).castOrder || {})['62']), 'undo left the past-cap pin behind');
  return fails;
}

// STALE SERVER HANDSHAKE (tools/play/server.js SERVER_API <-> index.html CLIENT_API).
// index.html is re-read from disk on every load; `node server.js` is not, so a viewer left open
// across a server.js change runs a NEW client against an OLD server -- same routes, same payloads,
// different behaviour underneath. That is not hypothetical: a server started before the per-game
// engine pin (cee518af) runs build/Release/mtg unpinned, and a rebuild by anything else mid-session
// changes the engine under the game AND under the save, which re-runs the whole choice stream.
//
// The load-bearing case is the MISSING field: a server too old to know about the handshake cannot
// report a version, so `undefined` has to read as stale rather than as fine. Asserted here because
// getting it backwards makes the guard inert against precisely the servers it exists to catch.
function testStaleServerHandshake(win) {
  const fails = [];
  const chk = (c, m) => { if (!c) fails.push(m); };
  const el = win.document.getElementById('staleserver');
  chk(!!el, 'there is no #staleserver banner element to warn in');
  chk(typeof win.__clientApi === 'number', 'index.html declares no CLIENT_API to compare against');
  // The two constants must be in step on THIS tree, or the banner fires for every user on every
  // load -- a false alarm is how a real one gets ignored.
  chk(win.__clientApi === server.SERVER_API,
      `CLIENT_API (${win.__clientApi}) != SERVER_API (${server.SERVER_API}) -- bump both together`);
  if (!el) return fails;
  const shown = () => el.style.display !== 'none' && el.innerHTML.length > 0;

  el.style.display = 'none'; el.innerHTML = '';
  win.checkServerFresh({ decks: [], binExists: true, serverApi: win.__clientApi });
  chk(!shown(), 'a CURRENT server was reported as stale');

  el.style.display = 'none'; el.innerHTML = '';
  win.checkServerFresh({ decks: [], binExists: true });          // the pre-handshake server
  chk(shown(), 'a server with NO serverApi was treated as current -- the guard is inert against '
             + 'exactly the servers it exists to catch');
  chk(/restart/i.test(el.textContent), 'the stale banner does not tell the user to restart');

  el.style.display = 'none'; el.innerHTML = '';
  win.checkServerFresh({ decks: [], binExists: true, serverApi: win.__clientApi - 1 });
  chk(shown(), 'an OLDER reported serverApi was treated as current');
  // Dismissible, never modal: the game underneath is still playable and the user may be mid-turn.
  const x = win.document.getElementById('stalex');
  chk(!!x, 'the stale banner cannot be dismissed');
  if (x) { x.click(); chk(!shown(), 'dismissing the stale banner did not hide it'); }
  el.style.display = 'none'; el.innerHTML = '';
  return fails;
}

// MDFC LAND BACK on a nonland front (Turntimber Symbiosis // Turntimber, Serpentine Wood). The hand
// card's `kind` is the FRONT's ("nonpermanent"), so every route on the thumb -- double-click, drag --
// casts the {4}{G}{G}{G} sorcery, and the land drop the engine enumerates as `land=<front name>` had
// no affordance at all: user-reported 2026-08-24 with a saved rejection artifact (StompySurprise s5
// gi4 t2). DOM-only, driven off a synthetic decision, because the bug is entirely in the palette --
// the engine accepted `land=Turntimber Symbiosis;cast=Priest of Titania` all along.
// BLINK TARGETING ON THE BOARD (2026-09-07). The choice a blink outlet asks is "which creature",
// and that creature is on the board -- so clicking the outlet ARMS it and clicking the creature
// commits, instead of a grid of card images in a modal (USER: "Can we make the flicker decision
// targeting on the board rather than a dialog?"). Pins: arming highlights exactly the legal
// targets; a board click queues the right target's option; a repeatable outlet STAYS armed so
// repeat clicks stack; clicking the outlet again disarms; and a ONE-target outlet needs no arming
// at all (it queues directly -- "if there is no choice, just choose the only option").
function testBlinkBoardTargeting(win) {
  const S = win.__getS(), fails = [];
  const chk = (c, m) => { if (!c) fails.push(m); };
  const blinkAct = (tgtNum, tgtName) => ({
    card: 'Emiel the Blessed', activate: true, verb: 'blink', repeatable: true,
    blink_target: tgtNum, blink_target_name: tgtName, blink_count: 1,
  });
  const perm = (idx, num, name) => ({ idx, num, name, is_land: false, tapped: false });
  const mk = (idx, acts) => ({
    type: 'main_phase', decision_index: idx, turn: 4, phase: 'pre_main', on_the_play: true,
    me: { life: 20, library_size: 40, land_drops_left: 0, graveyard: [], hand: [],
          battlefield: [perm(0, 21, 'Emiel the Blessed'), perm(1, 42, 'Peregrine Drake'),
                        perm(2, 43, 'Cloud of Faeries')] },
    opponent: { life: 20, battlefield: [] },
    plans: acts.map((a, i) => ({ index: i, summary: 'land=none; cast: Emiel the Blessed: blink',
                                 land: null, casts: [], actions: [a] })),
  });
  const reset = d => { S.decision = d; S.prev = null; S.plan = []; S.over = false; S.busy = false;
                       S.handOrder = []; S.leMode = false; S.vialMode = null; S.blinkMode = null;
                       S._actSrcFor = null; S._actSrc = null; win.renderBoard(); };

  // TWO targets -> arming, not a modal.
  reset(mk(5, [blinkAct(42, 'Peregrine Drake'), blinkAct(43, 'Cloud of Faeries')]));
  win.__blink.arm('Emiel the Blessed');
  chk(!!S.blinkMode && S.blinkMode.src === 'Emiel the Blessed',
      'clicking a multi-target blink outlet ARMS board targeting');
  chk(!S.actPick, 'arming must NOT also open the modal picker');
  const lit = [...win.document.querySelectorAll('#playfield .thumb.selectable[data-num]')]
                .map(t => +t.dataset.num).sort((a, b) => a - b);
  chk(JSON.stringify(lit) === JSON.stringify([42, 43]),
      `exactly the legal targets light up, got ${JSON.stringify(lit)}`);

  // Clicking a target queues THAT target, and the repeatable outlet stays armed so clicks stack.
  const drake = win.document.querySelector('#playfield .thumb[data-num="42"]');
  chk(!!drake, 'the blink target has a clickable board thumb');
  if (drake) {
    drake.dispatchEvent(new win.MouseEvent('click', { bubbles: true }));
    chk(S.plan.length === 1 && S.plan[0].blinkTarget === 42,
        `a board click queues that target, got ${JSON.stringify(S.plan)}`);
    chk(!!S.blinkMode, 'a REPEATABLE outlet stays armed so repeat clicks stack');
    win.document.querySelector('#playfield .thumb[data-num="42"]')
       .dispatchEvent(new win.MouseEvent('click', { bubbles: true }));
    chk(S.plan.length === 2, `a second click stacks a second activation, got ${S.plan.length}`);
    chk(win.LineBuild.encodeSegments(S.plan).length === 2,
        'two stacked activations encode as TWO segments');
  }
  // Clicking the outlet again disarms without queueing anything more.
  const before = S.plan.length;
  win.__blink.arm('Emiel the Blessed');
  chk(!S.blinkMode, 'clicking the armed outlet again disarms it');
  chk(S.plan.length === before, 'disarming queues nothing');

  // ONE target -> no arming and no modal: it just queues (there is no choice to make).
  reset(mk(6, [blinkAct(42, 'Peregrine Drake')]));
  win.__blink.arm('Emiel the Blessed');
  chk(!S.blinkMode && !S.actPick, 'a single-target blink asks nothing');
  chk(S.plan.length === 1 && S.plan[0].blinkTarget === 42,
      `a single-target blink queues directly, got ${JSON.stringify(S.plan)}`);
  return fails;
}

function testBraidUpkeepSegment(win) {
  const S=win.__getS(), fails=[];
  const chk=(ok,message)=>{ if(!ok) fails.push(message); };
  const base={type:'upkeep_priority',decision_index:991,priority_window:'upkeep',turn:4,phase:'upkeep',
    stack_size:0,me:{life:20,library_size:40,graveyard:['Lightning Bolt'],floating_mana:{R:3},
      hand:[{name:'Comet Storm',num:20,kind:'nonpermanent'},
            {name:'Skyship Stalker',num:21,kind:'permanent'},
            {name:'Lightning Bolt',num:22,kind:'nonpermanent'}],
      battlefield:[{name:'Braid of Fire',num:10,idx:0,is_land:false},
                   {name:'Inferno Titan',num:11,idx:1,is_land:false},
                   {name:'Snow-Covered Mountain',num:12,idx:2,is_land:true}]},
    opponent:{life:20,battlefield:[{name:'1/1 Creature',num:77,idx:3,is_land:false}]},options:[
      {index:0,kind:'pass',label:'Pass — end upkeep'},
      {index:1,kind:'spell',name:'Comet Storm',cast_card_number:20,label:'Cast Comet Storm'},
      {index:2,kind:'activation',name:'Inferno Titan',card_number:11,label:'Firebreathing — Inferno Titan'},
      {index:3,kind:'activation',name:'Inferno Titan',activation_source_number:11,label:'Other instant ability'},
      {index:5,kind:'spell',name:'Lightning Bolt',cast_card_number:22,target_first:0,target_second:-2,label:'Lightning Bolt → opponent'},
      {index:6,kind:'spell',name:'Lightning Bolt',cast_card_number:22,target_first:77,target_second:-2,label:'Lightning Bolt → 1/1 Creature'},
      {index:7,kind:'spell',name:'Lightning Bolt',cast_card_number:22,target_first:-1,target_second:-2,label:'Lightning Bolt → you'},
    ]};
  S.decision=base; S.over=false; S.plan=[]; S.busy=false; S.upkeepFocus=null; S.upkeepPlan=[]; S.upkeepRun=null;
  win.renderBoard();
  chk(win.document.getElementById('decpanel').classList.contains('prompt'), 'Braid upkeep is not a bottom prompt');
  chk(win.document.getElementById('decback').style.display==='none', 'Braid upkeep still blocks the board');
  chk(!!win.document.querySelector('.zone.hand .thumb[data-upkeep-hand="20"].selectable'), 'legal instant is not clickable in hand');
  chk(!!win.document.querySelector('.zone.hand .thumb[data-name="Skyship Stalker"].handdim'), 'main-phase creature is not dimmed');
  chk(!!win.document.querySelector('#playfield .thumb[data-num="11"].selectable'), 'legal ability source is not highlighted');
  chk(!!win.document.querySelector('#playfield .thumb[data-num="10"].handdim'), 'Braid itself is not inaccessible');
  chk(!!win.document.querySelector('.zone.gy .thumb.handdim'), 'inaccessible graveyard card is not dimmed');
  chk(!win.document.querySelector('#tapmana'), 'manual mana tap is offered during Braid upkeep');
  chk(!win.document.querySelector('#decpanel [data-upkeep="4"]'), 'Braid segment displays a mana-tap choice');
  const beforeChoices=S.choices.length;
  win.document.querySelector('.zone.hand .thumb[data-upkeep-hand="20"]').click();
  chk((S.upkeepPlan||[]).length===1 && S.upkeepPlan[0].label==='Cast Comet Storm', 'hand spell did not enter the upkeep plan');
  chk(S.choices.length===beforeChoices, 'staging an upkeep action resolved it before confirmation');
  chk(!!win.document.querySelector('#upkeep-resolve:not([disabled])'), 'staged upkeep plan cannot be resolved');
  chk(win.upkeepPlanKey({kind:'pass',label:'Pass — end upkeep'})===
      win.upkeepPlanKey({kind:'pass',label:'Pass — resolve Comet Storm'}), 'queued pass cannot resolve a staged spell');
  win.document.querySelector('#playfield .thumb[data-num="11"]').click();
  chk(!!win.document.querySelector('#decpanel [data-upkeep-stage="2"]') &&
      !!win.document.querySelector('#decpanel [data-upkeep-stage="3"]'), 'source click does not reveal both legal abilities');
  win.document.querySelector('#decpanel [data-upkeep-stage="2"]').click();
  chk((S.upkeepPlan||[]).length===2, 'board ability did not append to the upkeep plan');
  win.document.querySelector('#upkeep-clear').click();
  chk((S.upkeepPlan||[]).length===0 && !!win.document.querySelector('#upkeep-resolve[disabled]'), 'clearing the upkeep plan failed');
  win.document.querySelector('.zone.hand .thumb[data-upkeep-hand="22"]').click();
  chk(!!S.upkeepAim && !!win.document.querySelector('.life b.opp.selectable') &&
      !!win.document.querySelector('.zone.oppz .thumb[data-num="77"].selectable'),
      'a targeted upkeep spell does not offer targets on the board');
  chk(!win.document.querySelector('#decpanel [data-upkeep-stage="5"]'),
      'targeted upkeep spell reverted to a target button list');
  win.document.querySelector('.zone.oppz .thumb[data-num="77"]').click();
  chk((S.upkeepPlan||[]).length===1 && S.upkeepPlan[0].label==='Lightning Bolt → 1/1 Creature'
      && !S.upkeepAim, 'clicking a board target did not stage the exact Bolt variant');
  win.document.querySelector('#upkeep-clear').click();
  win.document.querySelector('.zone.hand .thumb[data-upkeep-hand="22"]').click();
  win.document.querySelector('.life b.opp').click();
  chk((S.upkeepPlan||[]).length===1 && S.upkeepPlan[0].label==='Lightning Bolt → opponent'
      && !S.upkeepAim, 'clicking the opponent life total did not stage Bolt to opponent');
  win.document.querySelector('#upkeep-clear').click();
  win.document.querySelector('.zone.hand .thumb[data-upkeep-hand="20"]').click();
  win.document.querySelector('#playfield .thumb[data-num="11"]').click();
  win.document.querySelector('#decpanel [data-upkeep-stage="2"]').click();
  const committed=[];
  const fakeCommit=(frame,index)=>committed.push({index,auto:!!frame._autoStep});
  win.resolveUpkeepPlan(base,fakeCommit);
  chk(committed.length===1 && committed[0].index===1 && !committed[0].auto,
      'Resolve plan did not commit the first staged response as the user step');
  const next={...base,decision_index:992,options:[
    {...base.options[0],label:'Pass — resolve Comet Storm'},
    {...base.options[2],index:8}]};
  win.continueUpkeepPlan(next,fakeCommit);
  chk(committed.length===2 && committed[1].index===8 && committed[1].auto && !S.upkeepRun,
      'Resolve plan did not rematch and commit the second response as one undo group');
  S.decision=base; S.upkeepPlan=[]; win.renderBoard();
  win.document.querySelector('.zone.hand .thumb[data-upkeep-hand="22"]').click();
  win.document.querySelector('.zone.oppz .thumb[data-num="77"]').click();
  win.resolveUpkeepPlan(base,fakeCommit);
  chk(committed.at(-1)?.index===6 && S.upkeepRun?.pendingTarget===77,
      'Resolve plan lost its chosen board target');
  const spellPriority={...base,decision_index:995,options:[
    {...base.options[0],label:'Pass — resolve Lightning Bolt'}]};
  chk(!win.continueUpkeepPlan(spellPriority,fakeCommit) && S.upkeepRun?.pendingTarget===77,
      'intervening spell priority cleared the selected board target');
  const target={type:'target',turn:4,me:base.me,opponent:base.opponent,options:[
    {index:40,label:'Opponent (face)',targets:[{kind:'player',index:1}]},
    {index:41,label:'1/1 Creature',targets:[{kind:'permanent',index:3}]}]};
  win.continueUpkeepTarget(target,fakeCommit);
  chk(committed.at(-1)?.index===41 && committed.at(-1)?.auto && !S.upkeepRun,
      'Resolve plan did not auto-confirm the chosen target');
  S.decision=base; S.upkeepPlan=[];
  win.stageUpkeepOption(base,6); // creature-targeted Bolt, then a face-targeted Bolt on the stack
  win.stageUpkeepOption(base,5);
  win.resolveUpkeepPlan(base,fakeCommit);
  win.continueUpkeepPlan({...base,decision_index:996},fakeCommit);
  chk(S.upkeepRun?.targetStack?.join(',')==='77,0',
      'stacked targeted spells did not preserve both board picks');
  win.continueUpkeepTarget(target,fakeCommit);
  chk(committed.at(-1)?.index===40 && S.upkeepRun?.pendingTarget===77,
      'the top spell did not use its own face target first: '+JSON.stringify({last:committed.at(-1),run:S.upkeepRun}));
  win.continueUpkeepTarget(target,fakeCommit);
  chk(committed.at(-1)?.index===41 && !S.upkeepRun,
      'the lower spell did not retain its creature target: '+JSON.stringify({last:committed.at(-1),run:S.upkeepRun}));
  const multi={...base,decision_index:997,
    me:{...base.me,hand:[...base.me.hand,{name:'Searing Blaze',num:24,kind:'nonpermanent'}]},
    options:[base.options[0],
    {index:30,kind:'spell',name:'Searing Blaze',cast_card_number:24,
      target_first:0,target_second:77,label:'Searing Blaze → opponent, 1/1 Creature'},
    {index:31,kind:'spell',name:'Searing Blaze',cast_card_number:24,
      target_first:-1,target_second:11,label:'Searing Blaze → you, Inferno Titan'}]};
  S.decision=multi; S.upkeepPlan=[]; win.renderBoard();
  win.document.querySelector('.zone.hand .thumb[data-upkeep-hand="24"]').click();
  win.document.querySelector('.life b.opp').click();
  chk(S.upkeepAim?.step===2 && !S.upkeepPlan.length,
      'first Searing Blaze board target staged the spell before the second target');
  win.document.querySelector('.zone.oppz .thumb[data-num="77"]').click();
  chk(S.upkeepPlan[0]?.key===win.upkeepPlanKey(multi.options[1]) && !S.upkeepAim,
      'second Searing Blaze board target did not stage the exact two-target spell');
  win.resolveUpkeepPlan(multi,fakeCommit);
  win.continueUpkeepTarget(target,fakeCommit);
  chk(committed.at(-1)?.index===40 && S.upkeepRun?.pendingTarget===77,
      'paired burn did not confirm its first board target');
  win.continueUpkeepTarget(target,fakeCommit);
  chk(committed.at(-1)?.index===41 && !S.upkeepRun,
      'paired burn did not confirm its second board target');
  const rage={...base,decision_index:994,
    me:{...base.me,hand:[...base.me.hand,{name:'Temur Battle Rage',num:23,kind:'nonpermanent'}]},
    options:[base.options[0],{index:9,kind:'spell',name:'Temur Battle Rage',
      cast_card_number:23,target_first:11,target_second:-2,label:'Temur Battle Rage → Inferno Titan'}]};
  S.decision=rage; S.upkeepPlan=[]; win.renderBoard();
  win.document.querySelector('.zone.hand .thumb[data-upkeep-hand="23"]').click();
  chk(!!S.upkeepAim, 'one legal Rage target did not enter board target mode');
  win.document.querySelector('#playfield .thumb[data-num="11"]').click();
  chk(S.upkeepPlan[0]?.label==='Temur Battle Rage → Inferno Titan',
      'one legal Rage target was not staged from its board creature');
  // Braid's engine menu omits manual source taps. Other upkeep menus can
  // include them, and moving those menus onto the board must preserve them.
  const mana={index:4,kind:'mana',name:'Snow-Covered Mountain',card_number:12,label:'Activate mana: Snow-Covered Mountain'};
  const nonBraid={...base,decision_index:993,me:{...base.me,battlefield:base.me.battlefield.slice(1)},
    options:[...base.options,mana]};
  S.decision=nonBraid; S.upkeepPlan=[];
  win.renderBoard();
  chk(win.document.getElementById('decpanel').classList.contains('prompt') &&
      win.document.getElementById('decback').style.display==='none', 'non-Braid upkeep still blocks the board');
  chk(!!win.document.querySelector('.zone.hand .thumb[data-upkeep-hand="22"].selectable'),
      'non-Braid upkeep cannot stage spells from hand');
  const land=win.document.querySelector('#playfield .thumb[data-num="12"]');
  chk(land?.classList.contains('selectable'),'non-Braid upkeep mana source is inaccessible on the board');
  land?.click();
  chk(S.upkeepPlan[0]?.key===win.upkeepPlanKey(mana),'board mana source did not stage its actual upkeep option');
  win.resolveUpkeepPlan(nonBraid,fakeCommit);
  chk(committed.at(-1)?.index===4,'upkeep plan did not commit its staged mana ability');
  const multiMana={...nonBraid,decision_index:998,options:[...nonBraid.options,
    {...mana,index:18,label:'Activate other mana: Snow-Covered Mountain'}]};
  S.decision=multiMana; S.upkeepPlan=[]; win.renderBoard();
  win.document.querySelector('#playfield .thumb[data-num="12"]').click();
  chk(!!win.document.querySelector('[data-upkeep-stage="4"]') &&
      !!win.document.querySelector('[data-upkeep-stage="18"]'),'board mana source cannot choose between offered abilities');
  win.document.querySelector('[data-upkeep-stage="18"]')?.click();
  chk(S.upkeepPlan[0]?.label==='Activate other mana: Snow-Covered Mountain','board source did not stage the chosen mana variant');
  fails.push(...testUpkeepStops(win,base));
  return fails;
}

function testUpkeepStops(win,base) {
  const S=win.__getS(), fails=[], chk=(ok,msg)=>{if(!ok) fails.push(msg);};
  const deck=win.document.getElementById('deck'), originalDeck=deck.value;
  const storageKey='mdt_upkeep_stop', originalPrefs=win.localStorage.getItem(storageKey);
  const originalStep=win.step;
  const select=name=>{deck.value=name; chk(deck.value===name,'missing test deck '+name); win.fillVersions();};
  const frame=(options=base.options)=>({...base,options});
  const replies=[], commit=(d,index)=>replies.push({index,auto:!!d._autoStep});
  try {
    win.localStorage.removeItem(storageKey);
    S.upkeepPlan=[]; S.upkeepRun=null;
    select('Cantrips');
    chk(!win.document.getElementById('upkeepstop').checked,'Cantrips defaults to an upkeep stop');
    const pass={index:41,kind:'pass',label:'Pass upkeep'}, spell={index:13,kind:'spell',name:'Lightning Bolt'};
    chk(win.autoPassUpkeep(frame([spell,pass]),commit) && replies.at(-1)?.index===41 && replies.at(-1)?.auto,
        'optional upkeep did not auto-pass its actual index as an undo-grouped step');
    chk(win.autoPassUpkeep({...frame([spell,pass]),stack_size:1},commit),
        'upkeep planning off still stops at an optional stack response');
    chk(!win.autoPassUpkeep(frame([{index:9,kind:'trigger',label:'Order trigger'}]),commit),
        'auto-pass answered a mandatory upkeep choice');
    chk(!win.autoPassUpkeep({...frame([pass]),type:'target'},commit),
        'auto-pass skipped an effect target choice');
    for(const priority_window of ['main','attack','cleanup'])
      chk(!win.autoPassUpkeep({...frame([pass]),priority_window},commit),'auto-pass skipped '+priority_window+' priority');
    win.document.getElementById('upkeepstop').click();
    chk(win.upkeepStopEnabled() && !win.autoPassUpkeep(frame([spell,pass]),commit),
        'checking Plan upkeep did not retain optional choices');
    chk(win.autoPassUpkeep(frame([pass]),commit),'Pass-only upkeep still requires a click with planning enabled');
    select('Firebreathing');
    chk(win.document.getElementById('upkeepstop').checked,'Braid deck does not default to upkeep planning');
    win.document.getElementById('upkeepstop').click();
    chk(!win.upkeepStopEnabled(),'Braid deck cannot opt out of upkeep planning');
    select('Cantrips');
    chk(win.document.getElementById('upkeepstop').checked,'per-deck upkeep preference did not survive switching decks');
    select('Firebreathing');
    chk(!win.document.getElementById('upkeepstop').checked,'Braid opt-out did not persist separately');
    select('Cantrips'); win.setUpkeepStop(false);
    S.upkeepRun={turn:win.turnKey(base),items:[{kind:'spell',key:win.upkeepPlanKey(spell)}]};
    chk(!win.autoPassUpkeep(frame([pass]),commit),'auto-pass overtook a committed upkeep plan');
    S.upkeepRun=null; S.upkeepPlan=[{kind:'spell'}];
    chk(!win.autoPassUpkeep(frame([pass]),commit),'auto-pass discarded a staged upkeep plan');
    S.upkeepPlan=[];
    // Drive the real advance/push/rollback path without requesting a new engine
    // frame: automatic passes must remain replayable and undo with the user step.
    win.step=()=>{};
    S.choices=[91]; S.steps=[{n:1,auto:false}]; S.history=[]; S.checkpoints=[];
    win.advanceTo(frame([spell,pass]));
    chk(S.choices.join(',')==='91,41' && S.steps.at(-1)?.auto,
        'advanceTo did not record automatic upkeep in the positional protocol');
    win.advanceTo({...frame([pass]),decision_index:992});
    win.rollbackStep();
    chk(!S.choices.length && !S.steps.length,'Undo did not remove the automatic upkeep chain with its user action');
    S.undoing=true;
    win.advanceTo(frame([pass]));
    chk(!S.choices.length && win.document.getElementById('decpanel').classList.contains('prompt'),
        'Undo immediately recommitted the restored upkeep window');
  } finally {
    win.step=originalStep;
    if(originalPrefs===null) win.localStorage.removeItem(storageKey);
    else win.localStorage.setItem(storageKey,originalPrefs);
    deck.value=originalDeck; win.fillVersions();
  }
  return fails;
}

async function testCantripsUpkeepFlow() {
  const win=buildDom(), fails=[];
  const chk=(ok,msg)=>{if(!ok) fails.push(msg);};
  try {
    await settle(win);
    win.document.getElementById('deck').value='Cantrips'; win.fillVersions();
    win.document.getElementById('seed').value=1;
    await win.newGame(); await settle(win);
    chk(S(win).decision?.type==='mulligan','Cantrips did not start with its keep decision');
    if(S(win).decision?.type!=='mulligan') return fails;
    win.commitMulligan(S(win).decision,1); await settle(win);
    chk(S(win).decision?.type==='main_phase' && S(win).decision.turn===1,
        'Cantrips did not reach turn one main without an upkeep click');
    chk(S(win).steps.some(s=>s.auto),'turn one upkeep pass was not recorded');
    if(S(win).decision?.type!=='main_phase') return fails;
    win.commitTurn(); await settle(win);
    // Passing with eight cards still requires the real cleanup discard. The
    // upkeep preference must not answer it on the player's behalf.
    const cleanupChoice=S(win).decision?.type==='discard';
    if(cleanupChoice) {
      await stepForward(win);
    }
    chk(S(win).decision?.type==='main_phase' && S(win).decision.turn===2,
        'Cantrips did not reach turn two main without an upkeep click: '+JSON.stringify({type:S(win).decision?.type,window:S(win).decision?.priority_window,turn:S(win).decision?.turn}));
    chk(win.document.getElementById('decback').style.display==='none',
        'Cantrips main phase has an upkeep dialog backdrop');
    await win.undo(); await settle(win);
    if(cleanupChoice) {
      chk(S(win).decision?.type==='discard' && S(win).decision.turn===1,
          'Undo did not restore the required cleanup choice preceding automatic upkeep');
      await win.undo(); await settle(win);
    }
    chk(S(win).decision?.type==='main_phase' && S(win).decision.turn===1,
        'Undo across the automatic upkeep chain did not restore turn one main');
  } finally { win.close(); }
  return fails;
}

// Main priority uses the same board controls as upkeep, but the saved upkeep
// preference must not pass a main window without a committed continuation.
function testMainPriorityBoard(win) {
  const st=S(win), fails=[], chk=(ok,msg)=>{if(!ok) fails.push(msg);};
  const d={type:'upkeep_priority',decision_index:1101,priority_window:'main',turn:4,phase:'pre_main',
    stack_size:1,opponent_stack_pending:false,me:{life:20,library_size:40,graveyard:[],hand:[
      {name:'Lightning Bolt',num:29,kind:'nonpermanent'},
      {name:'Ponder',num:41,kind:'nonpermanent'}],battlefield:[
      {name:'Island',num:18,idx:0,is_land:true,taps:'U'},
      {name:'Guttersnipe',num:14,idx:1,is_land:false,power:2,toughness:2}]},
    opponent:{life:21,battlefield:[{name:'1/1 Creature',num:77,idx:2,is_land:false}]},options:[
      {index:37,kind:'pass',label:'Pass — resolve stack'},
      {index:4,kind:'mana',name:'Island',card_number:18,label:'Island: add U'},
      {index:8,kind:'mana',name:'Island',card_number:18,label:'Island: other offered mode'},
      {index:11,kind:'spell',name:'Lightning Bolt',cast_card_number:29,
        target_first:0,target_second:-2,label:'Lightning Bolt → opponent'},
      {index:12,kind:'spell',name:'Lightning Bolt',cast_card_number:29,
        target_first:77,target_second:-2,label:'Lightning Bolt → 1/1 Creature'}]};
  st.decision=d; st.over=false; st.busy=false; st.plan=[]; st.segmentsLeft=0;
  st.upkeepPlan=[]; st.upkeepRun=null; st.upkeepAim=null;
  win.renderBoard();
  chk(win.document.getElementById('decpanel').classList.contains('prompt') &&
      win.document.getElementById('decback').style.display==='none',
      'main priority still uses a modal instead of board controls');
  chk(!!win.document.querySelector('.zone.hand [data-upkeep-hand="29"].selectable'),
      'main-priority instant is not available from its hand card');
  chk(!!win.document.querySelector('.zone.hand [data-name="Ponder"].handdim'),
      'main-priority sorcery absent from the offered menu is not dimmed');
  const island=win.document.querySelector('#playfield [data-num="18"]');
  chk(island?.classList.contains('selectable'),'main-priority offered mana source is inaccessible');
  island?.click();
  chk(!!win.document.querySelector('[data-upkeep-stage="4"]') &&
      !!win.document.querySelector('[data-upkeep-stage="8"]'),
      'main-priority mana variants are not reachable from the source');
  win.document.querySelector('[data-upkeep-stage="8"]')?.click();
  const replies=[], commit=(frame,index)=>replies.push({index,auto:!!frame._autoStep});
  win.resolveUpkeepPlan(d,commit);
  chk(replies.at(-1)?.index===8,'main-priority board plan lost the chosen mana index');
  st.upkeepRun=null; st.upkeepPlan=[]; st.decision=d; win.renderBoard();
  win.document.querySelector('.zone.hand [data-upkeep-hand="29"]')?.click();
  chk(!!st.upkeepAim && !!win.document.querySelector('.zone.oppz [data-num="77"].selectable'),
      'main-priority spell did not enter board targeting');
  win.document.querySelector('.zone.oppz [data-num="77"]')?.click();
  chk(st.upkeepPlan[0]?.key===win.upkeepPlanKey(d.options[4]),
      'main-priority board target did not retain its exact option');
  win.resolveUpkeepPlan(d,commit);
  chk(replies.at(-1)?.index===12 && st.upkeepRun?.pendingTarget===77,
      'main-priority target was lost before actual resolution');
  const target={type:'target',source:'Lightning Bolt',turn:4,phase:'pre_main',me:d.me,opponent:d.opponent,
    options:[{index:45,targets:[{kind:'player',index:1}]},
             {index:46,targets:[{kind:'permanent',index:2}]}]};
  win.continueUpkeepTarget(target,commit);
  chk(replies.at(-1)?.index===46 && !st.upkeepRun,
      'main-priority staged target did not confirm its actual resolution index');
  st.upkeepPlan=[]; st.upkeepRun=null;
  const auto=[];
  const pass=(frame,index)=>auto.push({index,auto:!!frame._autoStep});
  st.mainContinuation=null;
  chk(win.autoPassPriority(d,pass),'own main priority still requires a committed continuation');
  st.mainContinuation={turn:win.turnKey(d),phase:'pre_main',started:false};
  chk(win.autoPassPriority(d,pass),'own main priority stopped before a plan prefix committed');
  st.mainContinuation.started=true;
  chk(win.autoPassPriority(d,pass) && auto.at(-1)?.index===37 && auto.at(-1)?.auto,
      'committed continuation did not pass the actual menu index as an Undo-grouped step');
  chk(!win.autoPassPriority({...d,type:'target'},pass),
      'continuation auto-passed a required target');
  chk(!win.autoPassPriority({...d,options:[{index:5,kind:'trigger'}]},pass),
      'continuation auto-selected a mandatory trigger order');
  chk(win.autoPassPriority({...d,turn:5},pass),
      'own priority on a later turn still needs a pass click');
  chk(!win.autoPassPriority({...d,opponent_stack_pending:true},pass),
      'ordinary plan skipped an opposing stack action');
  chk(!win.autoPassPriority({...d,opponent_stack_pending:undefined},pass),
      'older binary without stack ownership metadata silently skipped a response');
  for(const priority_window of ['attack','cleanup']){
    chk(win.autoPassPriority({...d,priority_window},pass) && auto.at(-1)?.index===37,
        priority_window+' own priority still shows a pass prompt');
    chk(!win.autoPassPriority({...d,priority_window,opponent_stack_pending:true},pass),
        priority_window+' skipped an opposing stack action');
  }
  const onlyPass={...d,opponent_stack_pending:undefined,options:[d.options[0]]};
  chk(win.autoPassPriority(onlyPass,pass) && auto.at(-1)?.index===37,
      'a pass-only legacy menu still shows a dialog');
  chk(win.autoPassPriority({...onlyPass,opponent_stack_pending:true},pass),
      'a pass-only opponent menu still asks for its only legal choice');
  chk(!win.autoPassPriority({...d,priority_window:'upkeep'},pass),
      'ordinary priority automation overtook the deck upkeep preference');
  st.upkeepPlan=[{kind:'spell'}];
  chk(!win.autoPassPriority(d,pass),'continuation overtook a staged response');
  st.upkeepPlan=[];
  const originalPushChoice=win.pushChoice;
  try {
    win.pushChoice=pass;
    const cleanup={...d,priority_window:'cleanup'};
    win.advanceTo(cleanup);
    chk(auto.at(-1)?.index===37 && auto.at(-1)?.auto,
        'real decision arrival did not auto-pass cleanup before rendering the modal');
  } finally { win.pushChoice=originalPushChoice; }
  const boundary='priority is required before the remaining queued steps; commit the prefix first';
  const original=[{name:'Lightning Bolt',kind:'nonpermanent',num:29},
    {name:'Ponder',kind:'nonpermanent',num:41}], verdict={verdict:'illegal',failed_action:boundary,
    reason:'your order cannot be played as queued: '+boundary};
  const routed=win.priorityBoundaryRoute(original,verdict);
  chk(routed?.length===2 && routed[0]===original[0] && routed[1].num===41 &&
      routed[1].defer && !original[1].defer,
      'priority route did not preserve Bolt/Ponder order and physical identity while splitting the suffix');
  chk(!win.priorityBoundaryRoute(original,{...verdict,failed_action:'cast Lightning Bolt'}),
      'priority route hid a different validation failure');
  chk(!win.priorityBoundaryRoute(original.slice(0,1),verdict),
      'priority route retried a line with no splittable suffix');
  const leading={kind:'pretap',name:'Island',num:18,color:'U'};
  const between={kind:'pretap',name:'Sulfur Falls',num:56,color:'U'};
  const ordered=[leading,original[0],between,original[1]];
  const sequential=win.sequentialMainPlan(ordered);
  const parts=win.LineBuild.segmentParts(sequential);
  chk(parts.length===2 && parts[0].length===2 && parts[0][0]===leading && parts[0][1]===original[0]
      && parts[1][0].num===56 && parts[1][1]===original[1],
      'proactive one-spell segmentation moved a leading or interleaved payment tap');
  chk(JSON.stringify(win.sequentialMainPlan(sequential))===JSON.stringify(sequential),
      'proactive one-spell segmentation changed an already split queue');
  st.mainContinuation=null;
  return fails;
}

async function testSequentialPlanPaymentPins() {
  const win=buildDom(), fails=[], chk=(ok,msg)=>{if(!ok) fails.push(msg);};
  try {
    await settle(win);
    const st=S(win), lines=[], preflights=[], commits=[], originalFetch=win.fetch;
    const d={type:'main_phase',decision_index:1201,main_ordinal:17,turn:4,phase:'pre_main',
      me:{life:20,library_size:40,graveyard:[],hand:[
        {name:'Lightning Bolt',num:29,kind:'nonpermanent',cost:'{R}'},
        {name:'Ponder',num:41,kind:'nonpermanent',cost:'{U}'}],battlefield:[]},
      opponent:{life:21,battlefield:[]},plans:[]};
    Object.assign(st,{decision:d,prev:null,over:false,busy:false,plan:[
      {kind:'pretap',name:'Sulfur Falls',num:56,color:'R'},
      {name:'Lightning Bolt',kind:'nonpermanent',num:29},
      {kind:'pretap',name:'Island',num:18,color:'U'},
      {name:'Ponder',kind:'nonpermanent',num:41}],
      choices:[],steps:[],history:[],checkpoints:[],castOrder:{},
      rest:[{kind:'atk',name:'Guttersnipe',num:14}],restKey:win.turnKey(d),
      mainContinuation:null,segmentsLeft:0,upkeepRun:null,upkeepPlan:[]});
    // Keep the production commit/advance/pin path; only the engine verdict and
    // subsequent frame transport are supplied by this DOM fixture.
    win.fetch=(url,opts)=>{
      if(url==='/api/step') throw new Error('payment-pin fixture must not invoke an engine');
      if(url!=='/api/validate') return originalFetch(url,opts);
      const body=JSON.parse(opts.body), n=lines.length;
      if(body.line.includes('cast=Lightning Bolt') && body.line.includes('cast=Ponder')){
        preflights.push(body.line);
        chk(commits.length===0,'whole-order preflight ran after a segment was already committed');
        const boundary='priority is required before the remaining queued steps; commit the prefix first';
        return Promise.resolve({ok:true,json:()=>Promise.resolve({kind:'validation',verdict:'illegal',
          failed_action:boundary,reason:'your order cannot be played as queued: '+boundary})});
      }
      lines.push(body.line);
      const card=n===0?'Lightning Bolt':'Ponder';
      return Promise.resolve({ok:true,json:()=>Promise.resolve({kind:'validation',verdict:'accept',
        plan_index:7+n,matched_summary:'cast '+card,
        matched_plans:[{index:7+n,actions:[{card,is_cast:true}],cast_order_canonical:[card]}]})});
    };
    win.step=()=>commits.push(JSON.parse(JSON.stringify({choices:st.choices,castOrder:st.castOrder})));
    await win.commitLine(); await settle(win);
    chk(preflights.length===1 && preflights[0].includes('tap=Sulfur Falls#56:R|cast=Lightning Bolt|tap=Island#18:U|cast=Ponder'),
        'whole-order preflight lost the authored payment/cast sequence');
    chk(lines.length===1 && commits.length===1,'first prefix did not validate and commit exactly once');
    const first=st.castOrder['17']||[];
    chk(first.includes('tap=Sulfur Falls#56:R') && first.includes('cast=Lightning Bolt') &&
        !first.includes('tap=Island#18:U') && !first.includes('cast=Ponder'),
        'first committed pin misplaced a payment or cast from the second segment');
    chk(first.includes('need=U') && first.includes('rest=cast/41//Ponder') &&
        first.includes('rest=atk/14//Guttersnipe'),
        'first committed pin lost later-spell demand or the planned attack');
    chk(lines[0]?.split(';seq=')[1]===first.slice(1).join('|'),
        'first validation and actual commit disagree on tap/need/rest order');
    chk(st.plan.length===2 && st.plan[0].kind==='pretap' && st.plan[0].num===18 &&
        st.plan[1].num===41 && st.steps[0]?.auto===false,
        'first commit lost its remaining payment/cast or its manual Undo anchor');
    win.advanceTo({...d,decision_index:1202,main_ordinal:18,
      me:{...d.me,hand:d.me.hand.slice(1)}});
    await settle(win);
    const second=st.castOrder['18']||[];
    chk(lines.length===2 && commits.length===2,'remaining segment did not continue exactly once');
    chk(second.includes('tap=Island#18:U') && second.includes('cast=Ponder') &&
        !second.includes('need=U') && !second.includes('rest=cast/41//Ponder') &&
        second.includes('rest=atk/14//Guttersnipe'),
        'second commit retained stale spell demand or lost its own payment/planned attack');
    chk(lines[1]?.split(';seq=')[1]===second.slice(1).join('|'),
        'second validation and actual commit disagree on tap/rest order');
    chk(!st.plan.length && st.steps[1]?.auto===true,
        'final segment was not consumed as the original plan continuation');
  } finally { win.close(); }
  return fails;
}

async function testPlanEditedDuringPreflight() {
  const fails=[], chk=(ok,msg)=>{if(!ok) fails.push(msg);};
  for(const edit of ['clear','remove','retarget']){
    const win=buildDom();
    try {
      await settle(win);
      const st=S(win),d={type:'main_phase',decision_index:1201,main_ordinal:17,turn:4,phase:'pre_main',
        me:{life:20,library_size:40,graveyard:[],hand:[
          {name:'Lightning Bolt',num:29,kind:'nonpermanent',cost:'{R}'},
          {name:'Ponder',num:41,kind:'nonpermanent',cost:'{U}'}],battlefield:[]},
        opponent:{life:21,battlefield:[]},plans:[]};
      Object.assign(st,{decision:d,prev:null,over:false,busy:false,plan:[
        {name:'Lightning Bolt',kind:'nonpermanent',num:29},
        {name:'Ponder',kind:'nonpermanent',num:41}],choices:[],steps:[],history:[],checkpoints:[],
        castOrder:{},rest:[],mainContinuation:null,segmentsLeft:0,upkeepRun:null,upkeepPlan:[],
        commitTurn:d.turn,commitTurnPasses:2});
      let finish,requests=0,commits=0;
      const fetch=win.fetch;
      win.fetch=(url,opts)=>{
        if(url!=='/api/validate')return fetch(url,opts);
        requests++;
        return new Promise(resolve=>{finish=resolve;});
      };
      win.step=()=>{commits++;};
      const pending=win.commitLine();
      chk(!!finish && st.busy,edit+': validation did not stay pending');
      if(edit==='clear')win.clearPlan();
      else if(edit==='remove')win.removePlanAt(1);
      else st.plan[0].target=123;
      const edited=JSON.stringify(st.plan);
      const boundary='priority is required before the remaining queued steps; commit the prefix first';
      finish({ok:true,json:()=>Promise.resolve({kind:'validation',verdict:'illegal',
        failed_action:boundary,reason:'your order cannot be played as queued: '+boundary})});
      await pending;await settle(win);
      chk(!commits && requests===1,edit+': stale validation committed or revalidated a discarded queue');
      chk(JSON.stringify(st.plan)===edited && !st.busy,edit+': stale validation restored a plan or left checking armed');
      chk(!st.mainContinuation,edit+': stale validation armed automatic continuation');
      chk(st.commitTurn===null && st.commitTurnPasses===0 && st.segmentsLeft===0,
        edit+': cancelled preflight retained a pending Pass turn');
    } finally {win.close();}
  }
  return fails;
}

async function testCantripsMainPriorityFlow(singleCast=false) {
  const win=buildDom(), fails=[], chk=(ok,msg)=>{if(!ok) fails.push(msg);};
  // Saved rejection Cantrips_cod_s1_gi0_t4.json, copied deliberately rather than
  // depending on an untracked user artifact. Logger gameIndex is zero here.
  const prior=[1,0,16,-1,-1,0,167,-1,-1,0,2,0,0,-1,-1,0];
  const pins={6:['**','land=Cascade Bluffs','cast=Guttersnipe']};
  const traffic=[];
  try {
    await settle(win);
    win.document.getElementById('deck').value='Cantrips'; win.fillVersions();
    win.document.getElementById('seed').value='1';
    const fetch=win.fetch;
    win.fetch=async (url,opts)=>{
      const response=await fetch(url,opts), data=await response.json();
      if(url==='/api/step' || url==='/api/validate') {
        const body=JSON.parse(opts.body), d=data.decision;
        traffic.push({url,choices:body.choices.slice(),line:body.line,kind:data.kind,verdict:data.verdict,
          reason:data.reason,decision:d && {type:d.type,source:d.source,phase:d.phase,turn:d.turn,
            decision_index:d.decision_index,priority_window:d.priority_window,
            opponent_stack_pending:d.opponent_stack_pending,
            pass:(d.options||[]).find(o=>o.kind==='pass')?.index},
          queued:S(win).plan.map(p=>({name:p.name,num:p.num,kind:p.kind}))});
      }
      return {ok:response.ok,json:()=>Promise.resolve(data)};
    };
    const restore=async ()=>{
      const st=S(win);
      win.clearPlan();
      Object.assign(st,{choices:prior.slice(),steps:prior.map(()=>({n:1,auto:false})),
        castOrder:JSON.parse(JSON.stringify(pins)),history:[],checkpoints:[],committed:[],
        lastGy:{},lastCasts:new Set(),decision:null,prev:null,over:false,busy:false,
        hadReject:false,lastValidation:null,commitTurn:null,commitTurnPasses:0,upkeepPlan:[],upkeepRun:null});
      await win.step(); await settle(win);
      const d=st.decision;
      chk(d?.type==='main_phase' && d.turn===4 && d.phase==='pre_main',
          'saved Cantrips prefix did not reach turn-four pre-main');
      chk(d?.me?.battlefield?.some(p=>p.name==='Guttersnipe' && p.num===14),
          'saved prefix did not retain physical Guttersnipe #14');
      chk([29,41].every(num=>d?.me?.hand?.some(c=>c.num===num)),
          'saved prefix did not retain Bolt #29 and Ponder #41');
      st.plan=[{name:'Lightning Bolt',kind:'nonpermanent',num:29},
               {name:'Ponder',kind:'nonpermanent',num:41}];
      if(singleCast) st.plan.pop();
      win.renderBoard();
      await win.commitLine(); await settle(win);
    };
    await restore();
    let undoChecked=false, ponder=null;
    for(let count=0;count<24 && !S(win).over;count++) {
      const st=S(win), d=st.decision;
      if(!d) break;
      chk(!st.hadReject,'Bolt → Ponder reached the illegal-line panel');
      // Inspect an automatic tail while stopped at the next real user choice.
      // Undo must remove it with its user anchor, retaining the exact earlier
      // choices/pins, and must not restart the queued suffix on the replay.
      if(!undoChecked && st.steps.at(-1)?.auto && st.choices.length>prior.length) {
        let anchor=st.steps.length-1;
        while(anchor>0 && st.steps[anchor].auto) anchor--;
        const keep=st.steps.slice(0,anchor).reduce((n,s)=>n+(s.n||0),0);
        const expected=st.choices.slice(0,keep);
        chk(keep>=prior.length,'first committed prefix became automatic and would undo an older user action');
        const removedPins=st.steps.slice(anchor).filter(s=>s.co!=null).map(s=>String(s.co));
        await win.undo(); await settle(win);
        chk(JSON.stringify(st.choices)===JSON.stringify(expected),
            'Undo did not remove automatic main passes with exactly their preceding user action');
        chk(!st.plan.length && !(st.segmentsLeft||0),'Undo retained a queued suffix or live continuation');
        chk(removedPins.every(key=>!(key in st.castOrder)),'Undo retained a removed segment cast-order pin');
        chk(JSON.stringify(st.castOrder[6])===JSON.stringify(pins[6]),'Undo removed the older Guttersnipe pin');
        undoChecked=true;
        await restore();
        continue;
      }
      if(singleCast && d.type==='main_phase' && st.choices.length>prior.length && !st.plan.length) {
        ponder=d; // the only spell resolved without asking for a self-response
        chk(d.turn===4 && d.phase==='pre_main','single Bolt advanced past its original main phase');
        chk(!d.me?.hand?.some(c=>c.num===29) && d.me?.hand?.some(c=>c.num===41),
            'single Bolt did not resolve independently of the unqueued Ponder');
        break;
      }
      if(!singleCast && ['dig','reorder','scry'].includes(d.type) && /Ponder/i.test(d.source||'')) {
        ponder=d;
        const choices=st.choices.slice();
        await settle(win);
        chk(JSON.stringify(st.choices)===JSON.stringify(choices) && st.decision===d,
            'mandatory Ponder choice was answered automatically');
        chk(win.document.getElementById('decpanel').style.display!=='none',
            'mandatory Ponder choice has no interactive controls');
        break;
      }
      if(d.type==='upkeep_priority' && d.priority_window==='main') {
        chk(win.document.getElementById('decpanel').classList.contains('prompt') &&
            win.document.getElementById('decback').style.display==='none',
            'actual main-priority rest point blocks the board');
        const pass=(d.options||[]).find(o=>o.kind==='pass');
        if(pass) {
          fails.push('ordinary plan stopped for its own response, including its final spell; metadata='+
            JSON.stringify(d.opponent_stack_pending));
          break;
        }
        const trigger=(d.options||[]).find(o=>o.kind==='trigger');
        if(trigger) { win.pushChoice(d,trigger.index,'Test: explicit trigger order'); await settle(win); continue; }
      }
      if(d.type==='target') {
        const opponent=(d.options||[]).find(o=>o.targets?.length===1 &&
          o.targets[0].kind==='player' && o.targets[0].index===1);
        chk(!!opponent,'expected an explicit opponent target for the pending burn spell');
        if(!opponent) break;
        win.pushChoice(d,opponent.index,'Test: choose opponent'); await settle(win); continue;
      }
      // A real target-variant picker may precede announcement. This is an
      // explicit test choice, never a priority auto-pass or a Ponder look choice.
      if(d.type==='main_phase' && st.lastValidation?.verdict==='choose' &&
          st.plan[0]?.name==='Lightning Bolt') {
        const v=st.lastValidation, pick=(v.variants||[]).find(x=>
          (x.subs||[]).some(s=>/opponent/i.test(s.choice||''))) || v.variants?.[0];
        chk(!!pick,'Bolt target-variant picker has no actual variant');
        if(!pick) break;
        win.applyAccepted(pick.plan_index,pick.label,win.validationPlanView(v,pick.plan_index));
        await settle(win); continue;
      }
      fails.push('unexpected Cantrips continuation rest: '+JSON.stringify({type:d.type,source:d.source,phase:d.phase}));
      break;
    }
    chk(undoChecked,'actual main-priority continuation exposed no automatic tail for the Undo check');
    chk(!!ponder,singleCast?'single Bolt did not resolve back to the main phase':
      'Bolt → Ponder did not reach the mandatory Ponder resolution choice');
    const boundary=traffic.find(r=>r.url==='/api/step' && r.decision?.priority_window==='main' &&
      (singleCast || r.queued.some(p=>p.name==='Ponder' && p.num===41)));
    chk(!!boundary,singleCast?'single Bolt did not exercise actual native priority':
      'physical Ponder #41 was not retained through actual main priority');
    if(boundary) {
      chk(boundary.decision.opponent_stack_pending===false,
          'actual binary lacks explicit own-stack metadata; rebuild PRIMARY before claiming opponent-aware flow');
      const passed=traffic.some(r=>r.url==='/api/step' && r.choices.length>boundary.choices.length &&
        boundary.choices.every((v,i)=>r.choices[i]===v) &&
        r.choices[boundary.choices.length]===boundary.decision.pass);
      chk(passed,'continuation did not record the actual main-menu pass index');
    }
    const accepted=traffic.filter(r=>r.url==='/api/validate' && r.verdict==='accept').map(r=>r.line||'');
    const bolt=accepted.findIndex(line=>line.includes('cast=Lightning Bolt') && !line.includes('cast=Ponder'));
    const p=accepted.findIndex((line,i)=>i>bolt && line.includes('cast=Ponder') && !line.includes('cast=Lightning Bolt'));
    chk(bolt>=0 && (singleCast ? p<0 : p>bolt),
        'validated commits did not preserve the one-spell queue and its declared order');
    chk(!traffic.some(r=>r.url==='/api/validate' && r.verdict==='illegal' &&
      !(r.reason?.includes('priority is required before the remaining queued steps; commit the prefix first') &&
        r.line?.includes('cast=Lightning Bolt') && r.line?.includes('cast=Ponder') && r.choices.length===prior.length)),
        'ordinary spell plan hit an illegal segment beyond its whole-order priority preflight');
    chk(!S(win).hadReject,'priority segmentation surfaced an illegal verdict to the user');
  } finally { win.close(); }
  return fails;
}

// MORPH hand badges, DOM-only (Den Protector: the face-down cast, down+up at once, and the hand-source
// "↑ flip it" that turns the face-down copy queued THIS line face up where it sits in the queue).
function testMorphHandBadges(win) {
  const S = win.__getS(), fails = [];
  const chk = (c, m) => { if (!c) fails.push(m); };
  const D = 'Den Protector';
  const d = { type: 'main_phase', decision_index: 7, turn: 4, phase: 'pre_main', on_the_play: true,
    me: { life: 20, library_size: 40, land_drops_left: 0, battlefield: [], graveyard: [],
          hand: [{ num: 12, name: D, cost: '{1}{G}', mv: 2, kind: 'permanent', is_creature: true },
                 { num: 13, name: 'Berserk', cost: '{G}', mv: 1, kind: 'nonpermanent' }] },
    opponent: { life: 20, battlefield: [] },
    plans: [{ index: 0, summary: 'cast: Den Protector', casts: [D], actions: [{ card: D }] },
            { index: 1, summary: 'cast: Den Protector (face down)', casts: [D], actions: [{ card: D, face_down: 1 }] },
            { index: 2, summary: 'cast: Den Protector (face down, then turned face up)', casts: [D], actions: [{ card: D, face_down: 2 }] },
            { index: 3, summary: 'cast: Den Protector (face down), Berserk, flip', casts: [D, 'Berserk'],
              actions: [{ card: D, face_down: 1 }, { card: 'Berserk' },
                        { card: D, activate: true, verb: 'face_up', face_up_pos: 'after casts', activate_source: D, face_up_from_hand: true }] }] };
  S.decision = d; S.prev = null; S.plan = []; S.over = false; S.busy = false; S.handOrder = [];
  S.leMode = false; S.vialMode = null; win.renderBoard();
  const q = sel => win.document.querySelector(sel);
  const click = el => el.dispatchEvent(new win.MouseEvent('click', { bubbles: true }));
  chk(!!q('#handrow .landface[data-facedown]'), 'the face-down badge renders');
  chk(!!q('#handrow .landface[data-facedownup]'), 'the down+up badge renders when the engine offers it');
  chk(!q('#handrow .landface[data-fliplater]'), 'no "flip it" badge before a face-down copy is queued');
  chk(!win.activationOptions(D).length, 'a hand-source flip never becomes a board activation option');
  click(q('#handrow .landface[data-facedown]'));
  chk(S.plan.length === 1 && S.plan[0].faceDown === 1, `face-down badge queues mode 1: ${JSON.stringify(S.plan)}`);
  win.queueCard('Berserk', 'nonpermanent');
  const flip = q('#handrow .landface[data-fliplater]');
  chk(!!flip, 'the "flip it" badge appears once the face-down cast is queued');
  if (flip) click(flip);
  chk(win.LineBuild.encodeLine(S.plan) === `cast=${D};cast=Berserk;facedown=${D};face_up=${D}`,
      `cast down, Berserk, flip encodes as "${win.LineBuild.encodeLine(S.plan)}"`);
  chk(win.LineBuild.sequenceTokens(S.plan).join('|') === `cast=${D}+facedown|cast=Berserk|face_up=${D}`,
      `...and pins "${win.LineBuild.sequenceTokens(S.plan).join('|')}"`);
  const chips = (q('#planbar') || win.document.body).textContent;
  chk(chips.includes('face down') && chips.includes('turn face up'), 'the chips say "face down" and "turn face up"');
  // Switching the cast to down+up drops the now-orphaned hand flip.
  click(q('#handrow .landface[data-facedownup]'));
  chk(S.plan.filter(p => p.name === D).length === 1 && S.plan[0].faceDown === 2,
      `down+up replaces the face-down cast and its flip: ${JSON.stringify(S.plan)}`);
  click(q('#handrow .landface[data-facedownup]'));
  chk(!S.plan[0].faceDown, 'clicking the active mode again casts it face up');
  return fails;
}

// BUYBACK badge, DOM-only (Sprout Swarm). USER 2026-12-15: "We should have the buyback option on the card like
// for kicker and such" and "We probably should have a way to loop it as well". The badge renders only when the
// engine publishes `buyback_cost_mv` for the card; it queues the bought-back cast (`buyback=` beside the cast,
// so the engine never asks "pay buyback?"), a further click buys it back AGAIN as its own deferred line, the
// card's own click then queues the final plain recast, and ⟲ Repeat ×N is offered for a single bought-back
// cast. The engine half (every such line ACCEPTS, no convoke dialog or tap prompt over a looped run) is
// test/viewer_buyback_loop_check.py and test/scenarios/buyback_sprout_*.json.
function testBuybackBadge(win) {
  const S = win.__getS(), fails = [];
  const chk = (c, m) => { if (!c) fails.push(m); };
  const SP = 'Sprout Swarm';
  const mk = (withBb) => ({ type: 'main_phase', decision_index: 9, turn: 5, phase: 'pre_main', on_the_play: true,
    me: { life: 20, library_size: 40, land_drops_left: 0, battlefield: [], graveyard: [],
          hand: [{ num: 57, name: SP, cost: '{1}{G}', mv: 2, kind: 'nonpermanent' }] },
    opponent: { life: 20, battlefield: [] },
    ...(withBb ? { buyback_cost_mv: { [SP]: 1 } } : {}),
    plans: [{ index: 0, summary: `cast: ${SP}`, casts: [SP], actions: [{ card: SP }] }] });
  const q = sel => win.document.querySelector(sel);
  const click = el => el && el.dispatchEvent(new win.MouseEvent('click', { bubbles: true }));
  const reset = (d) => { S.decision = d; S.prev = null; S.plan = []; S.over = false; S.busy = false; S.handOrder = [];
                         S.leMode = false; S.vialMode = null; win.renderBoard(); };
  reset(mk(false));
  chk(!q(`#handrow .landface[data-buyback="${SP}"]`), 'no buyback badge when the engine offers no bought-back cast');
  reset(mk(true));
  const badge = () => q(`#handrow .landface[data-buyback="${SP}"]`);
  chk(!!badge(), 'the buyback badge renders when buyback_cost_mv names the card');
  chk(badge() && /buyback \(\+1\)/.test(badge().textContent), `badge reads its extra cost: "${badge() && badge().textContent}"`);
  click(badge());
  chk(S.plan.length === 1 && S.plan[0].buyback === true, `the badge queues a bought-back cast: ${JSON.stringify(S.plan)}`);
  chk(win.LineBuild.encodeLine(S.plan) === `cast=${SP};buyback=${SP}`, `encodes "${win.LineBuild.encodeLine(S.plan)}"`);
  chk(((q('#planbar') || win.document.body).textContent).includes('buyback'), 'the queued chip says "buyback"');
  chk(!!q('#repeatp'), '⟲ Repeat ×N is offered for a single queued bought-back cast');
  click(badge());
  chk(S.plan.length === 2 && S.plan[1].buyback && S.plan[1].defer,
      `a second badge click buys it back again as its own line: ${JSON.stringify(S.plan)}`);
  win.queueCard(SP, 'nonpermanent');
  chk(S.plan.length === 3 && !S.plan[2].buyback && S.plan[2].defer,
      `the card's own click then queues the final plain recast: ${JSON.stringify(S.plan)}`);
  const segs = win.LineBuild.encodeSegments(S.plan);
  chk(JSON.stringify(segs) === JSON.stringify([`cast=${SP};buyback=${SP}`, `cast=${SP};buyback=${SP}`, `cast=${SP}`]),
      `three lines: ${JSON.stringify(segs)}`);
  reset(mk(true));
  return fails;
}

// MULTIKICKER / SQUAD kick-count dialog, DOM-only (Joraga Warcaller). USER 2026-11-27: the badge's
// click-to-cycle "works, but I would consider it non-intuitive ... It's probably better just to pop up a
// dialog". The badge opens #decpanel with one button per K = 0..max; max is the engine's FULL-enumeration
// `multikick_max` (here 6), NOT the largest K the capped `plans` subset happens to list (here 5, with gaps).
function testMultikickDialog(win) {
  const S = win.__getS(), fails = [];
  const chk = (c, m) => { if (!c) fails.push(m); };
  const W = 'Joraga Warcaller';
  const mk = (idx, withMax) => ({ type: 'main_phase', decision_index: idx, turn: 4, phase: 'pre_main', on_the_play: true,
    me: { life: 20, library_size: 40, land_drops_left: 0, battlefield: [], graveyard: [],
          hand: [{ num: 21, name: W, cost: '{G}', mv: 1, kind: 'permanent', is_creature: true }] },
    opponent: { life: 20, battlefield: [] },
    ...(withMax ? { multikick_max: { [W]: 6 }, multikick_cost_mv: { [W]: 1 } } : {}),
    plans: [{ index: 0, summary: `cast: ${W}`, casts: [W], actions: [{ card: W }] },
            { index: 1, summary: `cast: ${W} (kicked x1)`, casts: [W], actions: [{ card: W, kicked: true, kick_count: 1, kicked_cost_mv: 1 }] },
            { index: 2, summary: `cast: ${W} (kicked x5)`, casts: [W], actions: [{ card: W, kicked: true, kick_count: 5, kicked_cost_mv: 5 }] }] });
  // A FRESH object per decision: the viewer caches Maps on it (d.__feScan), which a JSON clone would mangle.
  S.decision = mk(9, true); S.prev = null; S.plan = []; S.over = false; S.busy = false; S.handOrder = [];
  S.leMode = false; S.vialMode = null; S._kickFor = null; win.renderBoard();
  const q = sel => win.document.querySelector(sel);
  const click = el => el.dispatchEvent(new win.MouseEvent('click', { bubbles: true }));
  const badge = () => q(`#handrow .landface[data-kick="${W}"]`);
  const panel = () => q('#decpanel');
  chk(!!badge(), 'the kicker badge renders on a multikick card');
  chk(badge() && /kick…/.test(badge().textContent), `unset badge reads "kick…": "${badge() && badge().textContent}"`);
  if (!badge()) return fails;
  click(badge());
  chk(/show/.test(panel().className), 'clicking the badge opens the dialog');
  chk(S.plan.length === 0, 'opening the dialog queues nothing');
  chk(panel().textContent.includes(`${W}: how many times to kick?`), 'the dialog asks how many times');
  const ks = [...panel().querySelectorAll('button[data-k]')].map(b => +b.dataset.k);
  chk(JSON.stringify(ks) === '[0,1,2,3,4,5,6]', `one button per K = 0..multikick_max, got ${JSON.stringify(ks)}`);
  const b3 = panel().querySelector('button[data-k="3"]');
  chk(b3 && /\+3/.test(b3.textContent), `K=3 shows its +3 mana, got "${b3 && b3.textContent}"`);
  // Cancel leaves the plan unchanged.
  click(q('#kickcancel'));
  chk(!/show/.test(panel().className) && S.plan.length === 0, 'Cancel closes the dialog and changes nothing');
  // K=3 (absent from the listed plans) queues the cast kicked three times.
  click(badge()); click(panel().querySelector('button[data-k="3"]'));
  chk(S.plan.length === 1 && S.plan[0].kickCount === 3, `K=3 queues a ×3 cast: ${JSON.stringify(S.plan)}`);
  chk(win.LineBuild.encodeLine(S.plan) === `cast=${W};kicked=${W} x3`, `encodes "${win.LineBuild.encodeLine(S.plan)}"`);
  chk(!/show/.test(panel().className), 'choosing a count closes the dialog');
  chk(badge() && /kicked ×3/.test(badge().textContent), `badge shows the count: "${badge() && badge().textContent}"`);
  // Reopening marks the current K and choosing 0 unkicks IN PLACE (the cast stays queued, no duplicate).
  click(badge());
  const cur = panel().querySelector('button.primary[data-k]');
  chk(cur && cur.dataset.k === '3', 'the current count is the highlighted button');
  click(panel().querySelector('button[data-k="0"]'));
  chk(S.plan.length === 1 && !S.plan[0].kicked, `K=0 casts it unkicked in place: ${JSON.stringify(S.plan)}`);
  // Fallback: a decision without `multikick_max` reads the max off the plans (5 here).
  S.decision = mk(10, false); S.plan = []; S._kickFor = null; win.renderBoard();
  click(badge());
  const ks2 = [...panel().querySelectorAll('button[data-k]')].map(b => +b.dataset.k);
  chk(ks2.length === 6 && ks2[5] === 5, `without multikick_max the dialog falls back to the plans' max 5, got ${JSON.stringify(ks2)}`);
  click(q('#kickcancel'));
  return fails;
}

function testMdfcLandFace(win) {
  const S = win.__getS(), fails = [];
  const chk = (c, m) => { if (!c) fails.push(m); };
  const mk = (idx, plans) => ({
    type: 'main_phase', decision_index: idx, turn: 2, phase: 'pre_main', on_the_play: true,
    me: { life: 20, library_size: 40, land_drops_left: 1, battlefield: [], graveyard: [],
          hand: [{ num: 46, name: 'Turntimber Symbiosis', cost: '{4}{G}{G}{G}', mv: 7,
                   kind: 'nonpermanent', mdfc_land_back: 'Turntimber, Serpentine Wood' }] },
    opponent: { life: 20, battlefield: [] },
    plans,
  });
  const reset = d => { S.decision = d; S.prev = null; S.plan = []; S.over = false; S.busy = false;
                       S.handOrder = []; S.leMode = false; S.vialMode = null; win.renderBoard(); };

  // OFFERED: a plan plays it as this phase's land -> the badge is there and names the back face.
  reset(mk(3, [{ index: 0, summary: 'land=Turntimber Symbiosis', land: 'Turntimber Symbiosis',
                 casts: [], actions: [] }]));
  const badge = win.document.querySelector('#handrow .landface[data-landface]');
  chk(!!badge, 'a nonland MDFC whose land side the engine offers renders the land badge');
  chk(badge && /Turntimber, Serpentine Wood/.test(badge.getAttribute('title') || ''),
      'the badge names the BACK face, so the player knows what they are playing');
  if (badge) {
    badge.dispatchEvent(new win.MouseEvent('click', { bubbles: true }));
    chk(S.plan.length === 1 && S.plan[0].kind === 'land',
        `clicking it queues the LAND face, got ${JSON.stringify(S.plan)}`);
    chk(win.LineBuild.encodeLine(S.plan) === 'land=Turntimber Symbiosis',
        `the line encodes as land=<front name>, got "${win.LineBuild.encodeLine(S.plan)}"`);
    // The front cast must still be reachable from the same thumb -- this adds a route, it does not
    // replace one.
    const thumb = win.document.querySelector('#handrow .thumb[data-card="Turntimber Symbiosis"]');
    chk(thumb && thumb.dataset.kind === 'nonpermanent',
        'the thumb still carries the FRONT kind, so double-click/drag still cast the sorcery');
  }
  // NOT OFFERED (drop already spent / no legal face): no badge -- a plan menu must never contain a
  // silent no-op option, which is why the affordance is gated on the enumerated plans, not on the
  // card being an MDFC.
  reset(mk(4, [{ index: 0, summary: 'cast: Priest of Titania', land: null, casts: ['Priest of Titania'],
                 actions: [{ card: 'Priest of Titania' }] }]));
  chk(!win.document.querySelector('#handrow .landface'),
      'no land badge when the engine enumerated no land drop for that card');
  return fails;
}

// ABILITY SELECTION AS AN AFFORDANCE ON THE CARD, not a modal list (synthetic board, no binary).
//
// USER 2026-09-25, after "the chooser is pretty poor. We should have a cleaner way to choose the mode
// that is not multiplicative": "Maybe a better option would be to separate the two abilities using a
// tag? So you click on a different part of the card or the tag at the bottom?" and "I don't actually
// need the sacrifice option very often."
//
// Utopia Mycon is the reported card: "remove three spore counters: create a Saproling" AND "sacrifice
// a Saproling: add one mana of any colour". The three properties, each silently losable:
//   1. the CARD BODY queues the primary ability -- NOT a modal, and NOT the sacrifice;
//   2. the TAG queues the sacrifice, encoded `sacout=` (the verb CheckLine matches the sac kinds by);
//   3. a permanent with only ONE kind of ability grows NO tag, so a pure sac outlet (Skirk Prospector)
//      keeps its plain body click rather than having its only affordance hidden behind a tag.
// (3) is the regression risk: hiding a lone ability behind a tag would make every sac outlet in every
// other deck look abilityless.
function testAbilityTagAffordance(win) {
  const S = win.__getS(), fails = [];
  const chk = (c, m) => { if (!c) fails.push(m); };
  const perm = (num, name) => ({ idx: num, num, name, tapped: false, is_land: false, kind: 'creature' });
  // Two actions on ONE permanent, exactly as the engine emits them: both `activate`, distinguished by
  // `act_label` (its own wording) and `sacout`. Neither carries a `verb` -- CheckLine matches both by
  // the source name -- which is why the viewer has to tell them apart itself.
  const mk = (idx, actions, bf) => ({
    type: 'main_phase', decision_index: idx, turn: 4, phase: 'pre_main', on_the_play: false,
    me: { life: 20, library_size: 40, land_drops_left: 1, graveyard: [], hand: [],
          battlefield: bf },
    opponent: { life: 20, battlefield: [] },
    plans: [{ index: 0, summary: 'activations', land: null, casts: [], actions }],
  });
  const reset = d => { S.decision = d; S.prev = null; S.plan = []; S.over = false; S.busy = false;
                       S.handOrder = []; S.leMode = false; S.vialMode = null; S.actPick = null;
                       S._actSrcFor = null; S._actSrc = null; S._actOpts = null;
                       win.renderBoard(); };

  const MYCON = [perm(11, 'Utopia Mycon'), perm(12, '1/1 Saproling Token')];
  const BOTH = [
    { card: 'Utopia Mycon', activate: true, act_label: 'remove three spore counters: create a Saproling' },
    { card: 'Utopia Mycon', activate: true, sacout: true, sac_count: 1 },
  ];
  reset(mk(7, BOTH, MYCON));
  const body = win.document.querySelector('#board .thumb[data-activate="Utopia Mycon"]');
  const tag  = win.document.querySelector('#board [data-sacact="Utopia Mycon"]');
  chk(!!body, 'a two-ability permanent still takes a body click');
  chk(!!tag,  'a permanent with BOTH a primary ability and a sac outlet grows the sacrifice tag');
  chk(body && /remove three spore counters/.test(body.getAttribute('title') || ''),
      'the body tooltip names the PRIMARY ability, not "activate its ability"');
  chk(tag && /sacrifice/i.test(tag.getAttribute('title') || ''),
      'the tag tooltip says it is the sacrifice');

  // (1) The body click queues the PRIMARY ability directly -- no modal at all, which is the whole
  // point of the change (two click targets instead of a cross-product list).
  if (body) {
    body.dispatchEvent(new win.MouseEvent('click', { bubbles: true }));
    chk(S.actPick == null, 'body click opens NO modal picker (the tag is the other ability)');
    chk(S.plan.length === 1 && !S.plan[0].sacout,
        `body click queues the primary ability, got ${JSON.stringify(S.plan)}`);
    // A plain board activation writes act= (cee9a4c1): the engine then requires the matched plan to
    // ACTIVATE the Mycon, so a same-named copy in hand cannot match instead.
    chk(win.LineBuild.encodeLine(S.plan) === 'act=Utopia Mycon',
        `the primary encodes as act=, got "${win.LineBuild.encodeLine(S.plan)}"`);
  }
  // (2) The tag queues the SACRIFICE, and it encodes as sacout= -- the verb CheckLine matches the
  // SacForMana / SacCreatureOutlet kinds by. Writing cast= here is the bug fixed in 32ce19cc.
  reset(mk(8, BOTH, MYCON));
  const tag2 = win.document.querySelector('#board [data-sacact="Utopia Mycon"]');
  if (tag2) {
    tag2.dispatchEvent(new win.MouseEvent('click', { bubbles: true }));
    chk(S.actPick == null, 'tag click opens no modal either');
    chk(S.plan.length === 1 && !!S.plan[0].sacout,
        `tag click queues the SACRIFICE, got ${JSON.stringify(S.plan)}`);
    chk(win.LineBuild.encodeLine(S.plan) === 'sacout=Utopia Mycon',
        `the sacrifice encodes as sacout=, got "${win.LineBuild.encodeLine(S.plan)}"`);
  }
  // A click on the tag must NOT also fire the body handler underneath it (the tag sits inside the
  // thumb). One gesture, one activation.
  chk(S.plan.length === 1, 'a tag click does not also queue the body ability (no double-fire)');

  // (3) SAC-ONLY permanent: no tag, and the body click still queues the sacrifice. Hiding a lone
  // ability behind a tag would make every ordinary sac outlet look abilityless.
  reset(mk(9, [{ card: 'Skirk Prospector', activate: true, sacout: true, sac_count: 1 }],
              [perm(21, 'Skirk Prospector'), perm(22, 'Mogg War Marshal')]));
  chk(!win.document.querySelector('#board [data-sacact="Skirk Prospector"]'),
      'a permanent whose ONLY ability is a sac outlet grows no tag');
  const solo = win.document.querySelector('#board .thumb[data-activate="Skirk Prospector"]');
  chk(!!solo, 'a sac-only permanent keeps its plain body click');
  if (solo) {
    solo.dispatchEvent(new win.MouseEvent('click', { bubbles: true }));
    chk(win.LineBuild.encodeLine(S.plan) === 'sacout=Skirk Prospector',
        `a sac-only body click still encodes sacout=, got "${win.LineBuild.encodeLine(S.plan)}"`);
  }
  // ...and the mirror: a permanent with only a NON-sac ability grows no tag either.
  reset(mk(10, [{ card: 'Krenko, Mob Boss', activate: true, act_label: 'create X 1/1 Goblins' }],
               [perm(31, 'Krenko, Mob Boss')]));
  chk(!win.document.querySelector('#board [data-sacact="Krenko, Mob Boss"]'),
      'a permanent with no sac outlet grows no tag');

  // sac_count IS NOT A MENU AXIS. This is the shape the engine really emits at the reported frame:
  // the spore ability PLUS "sacrifice 1 for mana" PLUS "sacrifice 2 for mana" -- three rows for two
  // abilities, and the last of the cross product the user objected to. The count belongs to repeated
  // CLICKS, so the tag must collapse the K fan and stay a single click.
  const KFAN = [
    { card: 'Utopia Mycon', activate: true, act_label: 'remove three spore counters: create a Saproling' },
    { card: 'Utopia Mycon', activate: true, sacout: true, sac_count: 1 },
    { card: 'Utopia Mycon', activate: true, sacout: true, sac_count: 2 },
  ];
  reset(mk(12, KFAN, MYCON));
  const kt = win.document.querySelector('#board [data-sacact="Utopia Mycon"]');
  chk(!!kt, 'K fan: the tag is still drawn');
  if (kt) {
    kt.dispatchEvent(new win.MouseEvent('click', { bubbles: true }));
    chk(S.actPick == null, 'K fan: the tag does NOT open a modal over "sacrifice 1" / "sacrifice 2"');
    chk(S.plan.length === 1 && !!S.plan[0].sacout,
        `K fan: one click queues ONE sacrifice, got ${JSON.stringify(S.plan)}`);
    // Two bodies are stated by clicking twice, which is what the cap (the largest burst) allows.
    win.document.querySelector('#board [data-sacact="Utopia Mycon"]')
       .dispatchEvent(new win.MouseEvent('click', { bubbles: true }));
    chk(S.plan.filter(p => p.sacout).length === 2,
        `K fan: clicking again queues a SECOND sacrifice, got ${JSON.stringify(S.plan)}`);
    chk(win.LineBuild.encodeLine(S.plan) === 'sacout=Utopia Mycon;sacout=Utopia Mycon',
        `K fan: two clicks encode two sacout= entries, got "${win.LineBuild.encodeLine(S.plan)}"`);
  }
  // The body click is unaffected by the K fan sitting beside it.
  reset(mk(13, KFAN, MYCON));
  const kb = win.document.querySelector('#board .thumb[data-activate="Utopia Mycon"]');
  if (kb) {
    kb.dispatchEvent(new win.MouseEvent('click', { bubbles: true }));
    chk(S.plan.length === 1 && !S.plan[0].sacout,
        `K fan: the body click still queues the primary ability, got ${JSON.stringify(S.plan)}`);
  }
  // A SAC-ONLY outlet with a K fan collapses too, so its body click stays a single click rather than
  // opening a modal that asks "how many" -- the count is clicks there as well.
  reset(mk(14, [{ card: 'Skirk Prospector', activate: true, sacout: true, sac_count: 1 },
                { card: 'Skirk Prospector', activate: true, sacout: true, sac_count: 3 }],
               [perm(21, 'Skirk Prospector'), perm(22, 'Mogg War Marshal')]));
  const sk = win.document.querySelector('#board .thumb[data-activate="Skirk Prospector"]');
  if (sk) {
    sk.dispatchEvent(new win.MouseEvent('click', { bubbles: true }));
    chk(S.actPick == null, 'K fan: a sac-only outlet opens no "how many" modal');
    chk(S.plan.length === 1 && !!S.plan[0].sacout,
        `K fan: a sac-only click queues one sacrifice, got ${JSON.stringify(S.plan)}`);
  }
  reset(mk(15, BOTH, MYCON));
  S.plan = [];
  return fails;
}

// MOVING an ATTACHED Equipment onto a SECOND creature with the SAME NAME (synthetic board, no
// binary). Two defects meet in this one gesture, both user-reported 2026-09-01:
//   * "When equipping, the equipment remains in two places, in the plan and separately on the
//     field" — the queued equip drew stacked on its intended host while the Equipment ALSO kept its
//     old spot (here, its stack under the creature it is being moved OFF).
//   * "It doesn't allow me to equip ... to the second Kor Duelist" — with two same-named hosts the
//     host could not be named at all, because it rode a sub-decision keyed on the host's NAME.
// Synthetic because a board with two same-named creatures AND an attached Equipment is not reliably
// reached by seed-driven play; the engine half is pinned by test/scenarios/kitty_equip_two_same_named_hosts.json.
function testEquipMoveRendersOnce(win) {
  const S = win.__getS(), fails = [];
  const chk = (c, m) => { if (!c) fails.push(m); };
  const GREAVES = 23, DUELIST_A = 19, DUELIST_B = 20;
  const dec = {
    type: 'main_phase', decision_index: 7, turn: 5, phase: 'pre_main', on_the_play: true,
    me: { life: 20, library_size: 40, land_drops_left: 1, graveyard: [], hand: [],
          battlefield: [
            { name: 'Kor Duelist', idx: 0, num: DUELIST_A, is_land: false },
            { name: 'Kor Duelist', idx: 1, num: DUELIST_B, is_land: false },
            { name: 'Lightning Greaves', idx: 2, num: GREAVES, is_land: false,
              is_equip: true, attached_to: DUELIST_A },
          ] },
    opponent: { life: 20, battlefield: [] },
    // The engine offers moving THIS Greaves onto the OTHER Duelist. Both hosts are called
    // "Kor Duelist", so only equip_host/equip_src can tell them apart.
    plans: [{ index: 0, summary: 'cast: equip Lightning Greaves', land: null, casts: [],
              actions: [{ card: 'Lightning Greaves', activate: true, verb: 'equip',
                          equip_host: DUELIST_B, equip_host_name: 'Kor Duelist', equip_src: GREAVES }] }],
  };
  S.decision = dec; S.prev = null; S.plan = []; S.over = false; S.busy = false;
  S.handOrder = []; S.leMode = false; S.vialMode = null; win.renderBoard();
  const greaves = () => [...win.document.querySelectorAll('#playfield .thumb[data-name]')]
                          .filter(t => t.dataset.name === 'Lightning Greaves');
  chk(greaves().length === 1, `attached, unqueued: 1 Greaves thumb expected, got ${greaves().length}`);

  const tgts = win.equipTargetsFor('Lightning Greaves', GREAVES);
  chk(Object.keys(tgts).length === 1 && (DUELIST_B in tgts),
      `the offered host is the OTHER Duelist by NUMBER, got ${JSON.stringify(tgts)}`);
  chk(win.tryEquipDrop('Lightning Greaves', DUELIST_B, GREAVES), 'the move is queued');
  const q = S.plan[0];
  chk(S.plan.length === 1 && q && q.srcNum === GREAVES && q.target === DUELIST_B,
      `the queued entry names both numbers, got ${JSON.stringify(S.plan)}`);
  chk(win.LineBuild.encodeLine(S.plan) === `equip=Lightning Greaves#${GREAVES}@${DUELIST_B}`,
      `line should name the second Duelist, got "${win.LineBuild.encodeLine(S.plan)}"`);
  // THE duplication check: it must have LEFT the creature it is being moved off.
  chk(greaves().length === 1, `queued move: 1 Greaves thumb expected, got ${greaves().length}`);
  chk(greaves().length === 1 && greaves()[0].classList.contains('planned'),
      'the one that remains is the PLANNED attachment on the new host');
  const group = greaves()[0].closest('.enchgroup');
  const host  = group && group.querySelector('.thumb.base[data-num]');
  chk(host && +host.dataset.num === DUELIST_B,
      `it is stacked on the SECOND Duelist (#${host && host.dataset.num}, wanted #${DUELIST_B})`);
  return fails;
}

// Equipment: the KittyEquipment deck's central action. The engine enumerates an Equip for every
// legal (Equipment, host) pair, but nothing told the GUI which permanent to click or which LineSpec
// verb to write, so an equipment deck simply could not be played by hand (user-reported 2026-08-23).
// Since 2026-08-24 the gesture is a DRAG onto the creature, not a click (USER: "rather than activate
// them normally you would drag them onto a creature") -- the same gesture Auras have always used, so
// the host is picked by the drop instead of by a post-commit dialog. Drives the whole chain: drag ->
// `equip=<name>` line with the host stamped -> engine accept -> ATTACHED, stacked behind its host.
async function testEquip() {
  const fails = [];
  const chk = (c, m) => { if (!c) fails.push(m); };
  const win = buildDom(); await settle(win);
  // Pinned to the v1 list: the seed-2 board (Shadowspear in play beside a creature at T3) is v1's.
  // On the shipped v3 list (34cfa9050) seed 2 reaches T3 with NO creature in play, so the only host
  // is a Puresteel Paladin still in hand and the drop never becomes an attachment.
  await startGame(win, { deck: 'Kitty Equipment', version: 'v1-kemba-balan', seed: 2, turns: 8 });
  const st = () => S(win);
  let guard = 0;
  while (guard++ < 40 && !(st().decision && st().decision.type === 'main_phase' && st().decision.turn === 3)) {
    if (!(await stepForward(win, 'ai'))) break;
  }
  chk(st().decision && st().decision.turn === 3, 'reached KittyEquipment s2 turn 3');
  if (fails.length) return fails;

  const thumb = (n) => [...win.document.getElementById('board').querySelectorAll('.thumb[data-name]')]
                        .find(t => t.dataset.name === n);
  const spear = thumb('Shadowspear');
  chk(!!spear, 'Shadowspear is on the battlefield');
  chk(spear && spear.getAttribute('draggable') === 'true' && spear.hasAttribute('data-equip'),
      'an Equipment in play is DRAGGABLE (draggable + data-equip)');
  chk(spear && !spear.hasAttribute('data-activate'),
      'an equip-only Equipment no longer offers a CLICK activation (it moved to the drag)');
  // ...and the drop targets it advertises are exactly the hosts the engine enumerated an Equip for.
  const hosts = win.equipTargetsFor('Shadowspear');
  chk(Object.keys(hosts).length > 0, 'the engine offers at least one legal host for Shadowspear');
  if (!spear || !Object.keys(hosts).length) return fails;

  const srcNum = +(spear.dataset.equipnum || 0);
  chk(srcNum > 0, 'the drag carries the EQUIPMENT permanent’s own m_number (data-equipnum)');
  const hostNum = +Object.keys(hosts)[0];
  chk(win.tryEquipDrop('Shadowspear', hostNum, srcNum), 'dropping it on a legal creature queues the equip');
  const q = st().plan[0];
  chk(st().plan.length === 1 && q && q.kind === 'activate' && q.verb === 'equip',
      'the drop queues an activate entry carrying the equip verb');
  chk(q && q.target === hostNum && q.targetName === hosts[hostNum],
      'the HOST rides on the queued entry, so no dialog has to re-ask it');
  // ...and it rides on the LINE, not just on the client entry. Leaving the host to the `equip`
  // sub-decision is what made two same-named hosts indistinguishable: the sub's choice is the host
  // NAME, so both variants shared a signature and the dedup dropped one (KittyEquipment seed 6,
  // "it doesn't allow me to equip ... to the second Kor Duelist").
  chk(win.LineBuild.encodeLine(st().plan) === `equip=Shadowspear#${srcNum}@${hostNum}`,
      `the line stamps source+host, got "${win.LineBuild.encodeLine(st().plan)}"`);
  // A queued equip is drawn ONCE -- stacked on the host it is about to attach to, NOT also where it
  // sits now ("the equipment remains in two places, in the plan and separately on the field").
  // Scoped to #playfield: #board also holds the HAND row, where a queued card legitimately stays
  // visible (with its queued count badge) until the commit resolves.
  const spearThumbs = [...win.document.querySelectorAll('#playfield .thumb[data-name]')]
                        .filter(t => t.dataset.name === 'Shadowspear');
  chk(spearThumbs.length === 1,
      `a queued equip renders the Equipment once, got ${spearThumbs.length} Shadowspear thumbs`);
  chk(spearThumbs.length === 1 && spearThumbs[0].classList.contains('planned'),
      'and the one that remains is the PLANNED attachment on its host');
  // Dropping it again MOVES it rather than queueing a second attach (an Equipment has one host).
  const otherNum = Object.keys(hosts).map(Number).find(n => n !== hostNum);
  if (otherNum != null) {
    win.tryEquipDrop('Shadowspear', otherNum, srcNum);
    chk(st().plan.length === 1 && st().plan[0].target === otherNum,
        're-dropping on another creature RE-AIMS the queued equip instead of duplicating it');
    win.tryEquipDrop('Shadowspear', hostNum, srcNum);
  }

  await win.commitLine(); await settle(win);
  // Any remaining dimension (a second Equipment's host, a tutor) is answered the way a human does;
  // the dragged host itself is auto-resolved, so it must NOT be re-asked.
  for (let i = 0; i < 6; i++) {
    const pick = win.document.querySelector('#decpanel .varpick');
    if (!pick) break;
    pick.dispatchEvent(new win.MouseEvent('click', { bubbles: true }));
    await settle(win);
  }
  chk(!S(win).hadReject, 'the equip line is ACCEPTED by the engine (not a reject)');
  const after = st().decision;
  const bf = (after && after.me && after.me.battlefield) || [];
  const eq = bf.find(p => p.name === 'Shadowspear');
  chk(eq && eq.attached_to > 0, `Shadowspear is ATTACHED after the commit (attached_to=${eq && eq.attached_to})`);
  // ...and is drawn the way an Aura is: inside its host's .enchgroup stack, not free-floating.
  const grouped = [...win.document.querySelectorAll('#board .enchgroup .thumb[data-name]')]
                    .some(t => t.dataset.name === 'Shadowspear');
  chk(grouped, 'the attached Equipment renders stacked behind its host (.enchgroup), like an Aura');
  return fails;
}

// Equip onto a creature cast EARLIER IN THE SAME LINE, on the SHIPPED Kitty list (v3). Seed 2 reaches
// T3 with Shadowspear in play and NO creature on the battlefield; the engine's only Shadowspear plans
// cast Puresteel Paladin first. Before 2026-10-23 equipTargetsFor offered the Paladin while it was
// still in hand -- a host the user cannot drop on, and an equip queued onto it without the cast
// committed as a silent no-op. Now the host appears exactly when its cast is queued, and the human's
// order (cast Paladin, then equip it) commits with Shadowspear attached.
async function testEquipQueuedHost() {
  const fails = [];
  const chk = (c, m) => { if (!c) fails.push(m); };
  const win = buildDom(); await settle(win);
  await startGame(win, { deck: 'Kitty Equipment', seed: 2, turns: 8 });
  const st = () => S(win);
  let guard = 0;
  while (guard++ < 40 && !(st().decision && st().decision.type === 'main_phase' && st().decision.turn === 3)) {
    if (!(await stepForward(win, 'ai'))) break;
  }
  chk(st().decision && st().decision.turn === 3, 'reached KittyEquipment (v3) s2 turn 3');
  if (fails.length) return fails;
  const bf0 = (st().decision.me && st().decision.me.battlefield) || [];
  const spear = bf0.find(p => p.name === 'Shadowspear');
  chk(!!spear, 'Shadowspear is on the battlefield');
  const hand = (st().decision.me && st().decision.me.hand) || [];
  chk(hand.some(c => (c.name || c) === 'Puresteel Paladin'), 'Puresteel Paladin is in hand');
  if (fails.length) return fails;
  const onField = new Set(bf0.map(p => p.num));
  const before = win.equipTargetsFor('Shadowspear', spear.num);
  chk(Object.keys(before).every(n => onField.has(+n)),
      `before the cast is queued, every offered host is in play (got ${JSON.stringify(before)})`);
  win.queueCard('Puresteel Paladin', 'permanent');
  const pal = st().plan.find(e => e.name === 'Puresteel Paladin');
  chk(pal && pal.num > 0, 'the queued Paladin carries its card number');
  if (fails.length) return fails;
  const after = win.equipTargetsFor('Shadowspear', spear.num);
  chk(pal.num in after, `once its cast is queued, the Paladin is an equip host (got ${JSON.stringify(after)})`);
  chk(win.tryEquipDrop('Shadowspear', pal.num, spear.num), 'dropping Shadowspear on the queued Paladin queues the equip');
  chk(win.LineBuild.encodeLine(st().plan) === `cast=Puresteel Paladin;equip=Shadowspear#${spear.num}@${pal.num}`,
      `the line keeps the user's order, got "${win.LineBuild.encodeLine(st().plan)}"`);
  await win.commitLine(); await settle(win);
  for (let i = 0; i < 6; i++) {
    const pick = win.document.querySelector('#decpanel .varpick');
    if (!pick) break;
    pick.dispatchEvent(new win.MouseEvent('click', { bubbles: true }));
    await settle(win);
  }
  chk(!S(win).hadReject, 'the cast-then-equip line is ACCEPTED by the engine');
  const bf = (st().decision && st().decision.me && st().decision.me.battlefield) || [];
  const eq = bf.find(p => p.name === 'Shadowspear');
  chk(eq && eq.attached_to === pal.num,
      `Shadowspear is ATTACHED to the Paladin after the commit (attached_to=${eq && eq.attached_to}, Paladin #${pal.num})`);
  return fails;
}

// Equipping decided FROM HAND (USER 2026-09-01: "Ideally we would allow equipping to be decided
// from hand or by dragging the equipment on the field. That would mean two operations, playing it
// plus equipping."). The engine has always enumerated the pair as ONE plan ("cast: Bonesplitter,
// equip Bonesplitter -> Kor Duelist"), but it was unreachable from the GUI: the only equip gesture
// was dragging a permanent that does not exist until the cast resolves, and the encoded line could
// not say the host anyway. Now dropping the HAND card on a creature queues both operations.
// KittyEquipment seed 6 T2 is the minimal shape: Kor Duelist in play, Bonesplitter in hand.
async function testEquipFromHand() {
  const fails = [];
  const chk = (c, m) => { if (!c) fails.push(m); };
  const win = buildDom(); await settle(win);
  // Pinned to the v1 list: v3 (shipped since 34cfa9050) plays no Kor Duelist and holds Bonesplitter
  // only in the sideboard, so this board does not exist on it.
  await startGame(win, { deck: 'Kitty Equipment', version: 'v1-kemba-balan', seed: 6, turns: 8 });
  const st = () => S(win);
  let guard = 0;
  while (guard++ < 40 && !(st().decision && st().decision.type === 'main_phase' && st().decision.turn === 2)) {
    if (!(await stepForward(win, 'ai'))) break;
  }
  chk(st().decision && st().decision.turn === 2, 'reached KittyEquipment s6 turn 2');
  if (fails.length) return fails;

  const hosts = win.handEquipTargetsFor('Bonesplitter');
  chk(Object.keys(hosts).length > 0, 'the engine offers a cast-AND-equip plan for the Bonesplitter in hand');
  if (!Object.keys(hosts).length) return fails;
  const hostNum = +Object.keys(hosts)[0];
  // The land first: the combined plan the engine enumerates plays one, and without it the line is
  // a real (correctly reported) mana shortfall rather than the gesture being wrong.
  win.queueCard('Plains', 'land');
  chk(win.tryEquipFromHandDrop('Bonesplitter', 'permanent', hostNum),
      'dropping the HAND Equipment on a creature is accepted as a cast-and-equip');
  const cast = st().plan.find(p => p.name === 'Bonesplitter' && p.kind !== 'activate');
  const eq   = st().plan.find(p => p.kind === 'activate' && p.verb === 'equip');
  chk(!!cast && !!eq, 'it queues BOTH operations: the cast and the equip');
  chk(eq && eq.fromHand === true && eq.target === hostNum,
      'the equip is tagged fromHand and carries the dropped host');
  const line = win.LineBuild.encodeLine(st().plan);
  chk(/^land=Plains;cast=Bonesplitter;equip=Bonesplitter#\d+@\d+$/.test(line),
      `the line encodes cast + host-stamped equip, got "${line}"`);
  // ...and the card is drawn ONCE (on its host), not as a planned cast AND a planned attachment.
  const boneThumbs = [...win.document.querySelectorAll('#playfield .thumb[data-name]')]
                       .filter(t => t.dataset.name === 'Bonesplitter');
  chk(boneThumbs.length === 1,
      `the queued cast-and-equip renders once, got ${boneThumbs.length} Bonesplitter thumbs`);

  await win.commitLine(); await settle(win);
  // No dialog should be needed at all -- the host is in the line, so exactly one plan matches.
  chk(!win.document.querySelector('#decpanel .varpick'),
      'no choose dialog: the stamped host leaves exactly one matching plan');
  chk(!S(win).hadReject, 'the cast-and-equip line is ACCEPTED by the engine');
  const bf = ((st().decision && st().decision.me) || {}).battlefield || [];
  const bone = bf.find(p => p.name === 'Bonesplitter');
  chk(bone && bone.attached_to === hostNum,
      `the Bonesplitter resolved ATTACHED to the dropped host (attached_to=${bone && bone.attached_to}, wanted ${hostNum})`);
  return fails;
}

// COLOURLESS-FIRST tap order, driven exactly as the user reported it (StompySurprise seed 9,
// 2026-08-24): T1 land=Forest + Llanowar Elves, then T2 `land=Wirewood Lodge; cast Sol Ring,
// Natural Order`. That line is exactly payable -- the Lodge's {C} pays Sol Ring's {1}, Forest +
// Llanowar make {G}{G}, and Sol Ring's own {C}{C} pays the {2} -- and the engine enumerates it, but
// a colourless-only source and a mono-coloured one both ranked 10 in ManaSourceRank, so the generic
// pip took the Forest and Natural Order was left one green short: silently dropped autonomously, a
// hard "not enough mana" reject in the viewer.
//
// It lives HERE, not in test/scenarios/, on purpose: the defect is in the PAYMENT, and CheckLine
// (which every validate_line fixture asserts on) accepted the line both before and after the fix --
// enumeration is deliberately optimistic. Only a real commit through the apply path can see it, and
// only the GUI turns the silent drop into a visible failure.
// COMMIT TURN SURVIVES A SAME-TURN SUB-DECISION (USER 2026-10-08, Bruna seed 13). "Commit turn"
// arms an auto-pass of the rest of the turn; a Karoo land's bounce prompt is a NON-main decision of
// that same turn, and advanceTo used to CANCEL the skip on it -- so after answering "return Forest"
// the user was dropped back into Main 1 of T2 instead of the game moving on to T3. This replays the
// user's own game: mulligan to 5 (bottom Colossification + Open the Armory), T1 Forest, then T2
// "Azorius Chancery" committed with Commit turn, answer the bounce -> the next frame must be T3.
async function testCommitTurnSurvivesBounce() {
  const fails = [];
  const chk = (c, m) => { if (!c) fails.push(m); };
  const win = buildDom(); await settle(win);
  await startGame(win, { deck: 'Bruna', seed: 13, turns: 8 });
  const st = () => S(win);
  const dec = () => st().decision;
  for (const k of [0, 0, 1]) {               // mulligan, mulligan, keep 5 (the user's choices)
    chk(dec() && dec().type === 'mulligan', `expected a mulligan frame, got ${dec() && dec().type}`);
    if (fails.length) return fails;
    win.commitMulligan(dec(), k); await settle(win);
  }
  chk(dec() && dec().type === 'bottom', `expected the bottom frame, got ${dec() && dec().type}`);
  if (fails.length) return fails;
  {
    const hand = dec().hand || [];
    const pick = ['Colossification', 'Open the Armory'].map(n => hand.findIndex(c => c.name === n));
    chk(pick.every(i => i >= 0), `the kept 7 holds Colossification + Open the Armory (hand: ${hand.map(c => c.name).join(', ')})`);
    if (fails.length) return fails;
    st().bottomSel = new Set(pick); win.commitBottomBatch(dec()); await settle(win);
  }
  chk(dec() && dec().type === 'main_phase' && dec().turn === 1, 'reached T1 main');
  if (fails.length) return fails;
  st().plan = []; win.queueCard('Forest', 'land');
  await win.commitTurn(); await settle(win);
  chk(dec() && dec().type === 'main_phase' && dec().turn === 2,
      `T1 Forest + Commit turn should land on T2 main, got ${dec() && dec().type} T${dec() && dec().turn}`);
  if (fails.length) return fails;
  chk((dec().me.hand || []).some(c => c.name === 'Azorius Chancery'), 'T2 hand holds Azorius Chancery');
  if (fails.length) return fails;
  st().plan = []; win.queueCard('Azorius Chancery', 'land');
  await win.commitTurn(); await settle(win);
  chk(dec() && dec().type === 'bounce' && dec().turn === 2,
      `Azorius Chancery should prompt its bounce on T2, got ${dec() && dec().type} T${dec() && dec().turn}`);
  if (fails.length) return fails;
  chk(st().commitTurn === 2, `the Commit-turn skip must stay ARMED across the bounce prompt (S.commitTurn=${st().commitTurn})`);
  const d = dec();
  win.pushChoice(d, d.heuristic_default == null ? 0 : d.heuristic_default, `${d.source}: return`);
  await settle(win);
  chk(dec() && dec().turn === 3,
      `after answering the bounce, Commit turn must finish T2 and move on -- got ${dec() && dec().type} T${dec() && dec().turn}`);
  // SAVING A REJECTION NO LONGER DEMOTES THE GAME (USER 2026-10-08, same game: the T4 two-Wish line
  // was rejected and saved, and the finished game could then only be saved as a logs/play/ game log).
  // The end screen must still offer the REFERENCE save, and the "should be faster" save on a win.
  st().hadReject = true;
  win.showResult({ won: true, win_turn: 6, events: [] });
  const btn = win.document.getElementById('saveref'), sub = win.document.getElementById('saveref-sub');
  chk(btn && btn.textContent === 'Save as reference',
      `after a saved rejection the end screen must still offer "Save as reference", got "${btn && btn.textContent}"`);
  chk(sub && sub.style.display !== 'none', 'the "should be faster" save is offered on a won game even after a saved rejection');
  return fails;
}

// HUMAN-PLAY KAROO TAP-IN-RESPONSE (USER 2026-10-08, Bruna seed 18 T3: "The engine is rejecting this
// even though this is a perfectly valid way to play the line. You just need to float the Green.").
// The user's own game: keep 7; T1 Remote Farm; T2 Forest + Avacyn's Pilgrim + Open the Armory ->
// Colossification; T3 Azorius Chancery with Wild Growth dragged onto it. The Chancery's ETB returns the
// Forest -- the land the {G} has to come from -- and the Forest is tapped for {G} IN RESPONSE (CR
// 605.3a), which then pays Wild Growth onto the Chancery. Before the fix the Forest went back untapped,
// Wild Growth came back as a dropped cast and the client rolled the whole line back ("not enough mana").
async function testKarooFloatWildGrowth() {
  const fails = [];
  const chk = (c, m) => { if (!c) fails.push(m); };
  const win = buildDom(); await settle(win);
  await startGame(win, { deck: 'Bruna', seed: 18, turns: 8 });
  const st = () => S(win);
  const dec = () => st().decision;
  chk(dec() && dec().type === 'mulligan', `expected the keep frame, got ${dec() && dec().type}`);
  if (fails.length) return fails;
  win.commitMulligan(dec(), 1); await settle(win);                   // keep 7
  chk(dec() && dec().type === 'main_phase' && dec().turn === 1, `reached T1 main, got ${dec() && dec().type}`);
  if (fails.length) return fails;
  st().plan = []; win.queueCard('Remote Farm', 'land');
  await win.commitTurn(); await settle(win);
  chk(dec() && dec().type === 'main_phase' && dec().turn === 2,
      `T1 Remote Farm + Commit turn should land on T2 main, got ${dec() && dec().type} T${dec() && dec().turn}`);
  if (fails.length) return fails;
  st().plan = [];
  win.queueCard('Forest', 'land');
  win.queueCard("Avacyn's Pilgrim", 'permanent');
  win.queueCard('Open the Armory', 'nonpermanent');
  await win.commitTurn(); await settle(win);
  for (let i = 0; i < 6 && dec() && dec().turn === 2; i++) {        // Open the Armory's search, answered
    const d = dec();
    if (d.type === 'tutor_etb') {
      const c = (d.candidates || []).findIndex(x => x.name === 'Colossification');
      win.pushChoice(d, c < 0 ? 0 : c, `${d.source}: Colossification`);
    } else if (d.type === 'main_phase') { st().plan = []; await win.commitLine(); }
    else if (!(await stepForward(win, 'ai'))) break;
    await settle(win);
  }
  chk(dec() && dec().type === 'main_phase' && dec().turn === 3,
      `reached T3 main, got ${dec() && dec().type} T${dec() && dec().turn}`);
  if (fails.length) return fails;
  const d3 = dec();
  const chancery = (d3.me.hand || []).find(c => c.name === 'Azorius Chancery');
  chk(chancery && (d3.me.hand || []).some(c => c.name === 'Wild Growth'), 'T3 hand holds Azorius Chancery + Wild Growth');
  chk((d3.me.battlefield || []).some(p => p.name === 'Forest') && (d3.me.battlefield || []).some(p => p.name === 'Remote Farm'),
      'T3 board holds the Forest and Remote Farm');
  if (fails.length) return fails;
  st().plan = [];
  win.queueCard('Azorius Chancery', 'land');
  chk(win.tryEnchantDrop('Wild Growth', 'permanent', chancery.num),
      'Wild Growth can be dragged onto the Azorius Chancery being played (the engine offers that host)');
  if (fails.length) return fails;
  await win.commitLine(); await settle(win);
  for (let i = 0; i < 6; i++) {                                      // any sub-decision, as a human answers it
    const p = win.document.querySelector('#decpanel .varpick');
    if (!p) break;
    p.dispatchEvent(new win.MouseEvent('click', { bubbles: true })); await settle(win);
  }
  chk(dec() && dec().type === 'bounce' && dec().source === 'Azorius Chancery',
      `the Chancery should prompt its bounce, got ${dec() && dec().type}`);
  if (fails.length) return fails;
  {
    const d = dec();
    const forest = (d.options || []).findIndex(o => o.name === 'Forest');
    chk(forest >= 0, 'the Forest is a legal land to return');
    if (fails.length) return fails;
    win.pushChoice(d, forest, `${d.source}: return Forest`);
    await settle(win);
  }
  const ve = win.document.getElementById('verdict');
  chk(!(ve && ve.style.display === 'block' && /not enough mana/.test(ve.textContent)),
      `the line must NOT be rolled back for mana (verdict: "${ve && ve.textContent.slice(0, 120)}")`);
  const after = dec();
  const bf = ((after || {}).me || {}).battlefield || [];
  const wg = bf.find(p => p.name === 'Wild Growth');
  chk(wg && wg.attached_to === chancery.num,
      `Wild Growth resolved onto the Chancery (attached_to=${wg && wg.attached_to}, want ${chancery.num})`);
  chk((((after || {}).me || {}).hand || []).some(c => c.name === 'Forest'), 'the Forest went back to hand');
  chk(bf.some(p => p.name === 'Remote Farm' && !p.tapped), 'Remote Farm is still untapped (its {W}{W} is still there)');
  return fails;
}

// A COMMITTED LINE IS NEVER REVERTED SILENTLY (USER 2026-10-08, Bruna seed 13 gi12 T5: "This line
// works, but if I cast Bruna and Glittering Wish in one step it reverts my line ... the auto reverts
// with no explanation or error"). Board: two Azorius Chanceries ({W}{U} each), Somberwald Sage
// (creature-only), Razorverge Thicket in hand.
//   A. An order that cannot pay is REJECTED with its reason, nothing committed (USER 2026-10-22: "You
//      should reject it in that case. The user should make their line playable." -- it used to be
//      replayed in the engine's order); queued "Thicket; Glittering Wish; Bruna" it commits, Bruna
//      resolves, and no order is changed behind the user's back.
//      The unpayable order is "Bruna; Glittering Wish; Thicket" (land LAST): before the Thicket there
//      is no {G} for the Wish. It used to be "Thicket; Bruna; Wish", the user's own click order, but
//      that order is LEGAL and the payer finds it since the Elves mana cluster (2026-11-26): Bruna
//      takes the Sage's creature-only {W}{W}{W} + one Chancery's {W}{U} + the other's {U}, floating that
//      Chancery's {W}, and the Wish pays {G}{W} from the Thicket + the floating {W}. (Checked by hand,
//      2026-12-06; the engine verdict for the land-last order is "only 1 mana available at that point".)
//   B. A line that DOES drop a cast, committed with "Commit turn": the rollback must keep the screen
//      -- the reason shown, no auto-pass landing on top of it. step() used to call advanceTo (which
//      fires Commit turn's un-awaited pass) BEFORE checking dropped_casts, so the pass moved the game
//      on and hid the reason.
const BRUNA13_T5 = [0,0,1,4,0,1,-1,-1,0,0,-1,-1,0,-1,-1,0,0,1,-1,-1];
async function brunaT5(win) {
  const $ = (id) => win.document.getElementById(id);
  const opt = Array.from($('deck').options).find(o => o.value.replace(/\.[^.]+$/, '') === 'Bruna');
  if (!opt) return null;
  $('deck').value = opt.value; win.fillVersions(); $('seed').value = '13';
  const st = S(win);
  st.choices = BRUNA13_T5.slice(); st.steps = BRUNA13_T5.map(() => ({ n: 1 }));
  await win.step(); await settle(win);
  const d = st.decision;
  return (d && d.type === 'main_phase' && d.turn === 5 && d.phase === 'pre_main') ? d : null;
}
async function testOneStepLineNoSilentRevert() {
  const fails = [];
  const chk = (c, m) => { if (!c) fails.push(m); };
  // A. an order that cannot pay (the land queued last): rejected with its reason, nothing committed.
  {
    const win = buildDom(); await settle(win);
    const d0 = await brunaT5(win);
    if (!d0) { console.log('  SKIP one-step line: Bruna s13 no longer reaches T5 pre_main at this prefix'); return fails; }
    const st = S(win), n0 = st.choices.length;
    st.plan = [];
    win.queueCard('Bruna, Light of Alabaster', 'permanent');
    win.queueCard('Glittering Wish', 'nonpermanent');
    win.queueCard('Razorverge Thicket', 'land');
    await win.commitLine(); await settle(win);
    const d = st.decision || {};
    chk(st.choices.length === n0, `an order that cannot pay was committed (${JSON.stringify(st.choices.slice(n0))})`);
    chk(d.type === 'main_phase' && d.turn === 5 && d.phase === 'pre_main',
        `after the rejection the game must wait on T5 pre_main, got ${d.type} T${d.turn} ${d.phase}`);
    const ve = win.document.getElementById('verdict');
    // A land queued after the casts travels as `landafter=` (not `seq=`), whose reason reads "can't pay
    // {W}{G} for 'Glittering Wish' before the land"; a mid-sequence step reads "cannot be paid at its
    // position". Either is right as long as it names the step that cannot be paid.
    const vt = (ve && ve.textContent) || '';
    chk(ve && ve.style.display === 'block' && /Glittering Wish/.test(vt) &&
        /(cannot be paid at its position|can't pay)/.test(vt),
        `the rejection does not name the step that cannot be paid (verdict: "${ve && (ve.textContent || '').slice(0, 160)}")`);
    // ...and queued in the order that pays, it commits as queued.
    st.plan = [];
    win.queueCard('Razorverge Thicket', 'land');
    win.queueCard('Glittering Wish', 'nonpermanent');
    win.queueCard('Bruna, Light of Alabaster', 'permanent');
    await win.commitLine(); await settle(win);
    for (let i = 0; i < 4 && st.decision && st.decision.type === 'tutor_etb'; i++) {
      const dd = st.decision;
      const k = Math.max(0, (dd.candidates || []).findIndex(c => c.name === 'Indrik Umbra'));
      win.pushChoice(dd, k, 'Glittering Wish: Indrik Umbra'); await settle(win);
    }
    const d2 = st.decision || {};
    const bf = ((d2.me || {}).battlefield || []).map(p => p.name);
    chk(st.choices.length > n0, 'the paying order "Thicket; Glittering Wish; Bruna" was rolled back');
    chk(bf.includes('Bruna, Light of Alabaster'),
        `Bruna is not on the battlefield after "Thicket; Glittering Wish; Bruna" (bf: ${bf.join(', ')})`);
    chk(!(st.history || []).some(h => /cannot pay/.test(h.label || '')),
        'the paying order was reported as reordered');
  }
  // B. a real drop under Commit turn keeps its explanation on screen.
  {
    const win = buildDom(); await settle(win);
    const d0 = await brunaT5(win);
    if (!d0) return fails;
    const st = S(win), n0 = st.choices.length;
    const p0 = (d0.plans || []).find(p => p.drops && p.drops.length);
    if (!p0) { console.log('  SKIP no-silent-revert B: T5 no longer offers a plan that drops a cast'); return fails; }
    st.commitTurn = d0.turn; st.commitTurnPasses = 0;      // the Commit-turn button's arming
    st.plan = [];
    win.__co.apply(p0.index, p0.summary); await settle(win);
    const d = st.decision || {};
    chk(st.choices.length === n0,
        `the dropping line left ${JSON.stringify(st.choices.slice(n0))} committed -- the rollback did not hold`
        + ' (an auto-pass landed on top of it)');
    chk(d.type === 'main_phase' && d.turn === 5 && d.phase === 'pre_main',
        `after the rollback the game must wait on T5 pre_main, got ${d.type} T${d.turn} ${d.phase}`);
    const ve = win.document.getElementById('verdict');
    chk(ve && ve.style.display === 'block' && /rolled back/.test(ve.textContent || ''),
        'the rollback reason is not on screen (the revert was silent)');
    // ...and it says what the dropped cast was short of (Q37, USER 2026-10-29: "Seething Song plans should error
    // properly"): the engine's decision.dropped_reasons, read off the board at the failed payment.
    chk(ve && / costs \{[^;]*; /.test(ve.textContent || ''),
        `the rollback does not name the dropped cast's cost and the mana left (verdict: "${ve && (ve.textContent || '').slice(0, 240)}")`);
    chk(st.commitTurn == null, 'a rolled-back line must disarm Commit turn');
  }
  return fails;
}

// Gods seed 1: the turn draw plus Study's two draws are three real dredge
// decisions. A validation preview must not add a fourth history entry, and
// replaying a Study draw after Undo must not duplicate the previous entry.
async function testGodsStudyDredgeHistory() {
  const fails = [];
  const chk = (ok, msg) => { if (!ok) fails.push(msg); };
  const win = buildDom(); await settle(win);
  await startGame(win, { deck:'Gods', seed:1, turns:8 });
  const prefix = [0,1,0,1,5,0,0,0,1];
  for (const pick of prefix) {
    const d = S(win).decision;
    chk(!!d, `prefix ended before choice ${pick}`);
    if (!d) return fails;
    win.pushChoice(d, pick, `seed-1 setup ${d.type}`);
    await settle(win);
  }
  const st = S(win);
  chk(st.decision && st.decision.type === 'main_phase' && st.decision.turn === 2,
      `prefix did not reach T2 main phase (${st.decision && st.decision.type})`);
  if (fails.length) return fails;
  st.plan = [{ name:'Reflecting Pool', kind:'land' }, { name:'Careful Study', kind:'spell' }];
  await win.commitLine(); await settle(win);
  chk(st.history.some(h => h.label.includes('land=Reflecting Pool; cast: Careful Study')),
      'Study commit is missing from history');
  chk(st.decision && st.decision.heuristic_default === 1,
      'Study draw should suggest the available Stinkweed Imp');
  const drawImage = win.document.querySelector('#decpanel [data-opt="0"] img');
  chk(drawImage && drawImage.getAttribute('src').includes('backs.scryfall.io/normal/'),
      'ordinary-draw option is missing its Magic card back image');
  chk(!!win.document.querySelector('#decpanel [data-opt="1"] .deftag'),
      'the AI badge should mark the dredger, not the ordinary draw');
  for (const name of ['Stinkweed Imp', 'Golgari Grave-Troll']) {
    const d = st.decision;
    chk(d && d.type === 'dredge' && (d.options || []).some(o => o.index === 1 && o.name === name),
        `expected ${name} dredge, got ${d && d.type}`);
    if (fails.length) return fails;
    win.commitDredge(d, 1); await settle(win);
  }
  chk(st.decision && st.decision.type === 'discard',
      `Study should ask for two discards after two draws (got ${st.decision && st.decision.type}, di=${st.decision && st.decision.decision_index}, choices=${st.choices.join(',')}, castOrder=${JSON.stringify(st.castOrder)}, options=${JSON.stringify(st.decision && st.decision.options)})`);
  const before = histSnapshot(win);
  chk(before.filter(x => x.includes('|Dredge ')).length === 2,
      `expected two Study dredges, got ${before.filter(x => x.includes('|Dredge ')).length}`);
  await win.undo(); await settle(win);
  chk(st.decision && st.decision.type === 'dredge', 'Undo did not return to second Study draw');
  if (st.decision && st.decision.type === 'dredge') {
    win.commitDredge(st.decision, 1); await settle(win);
    chk(JSON.stringify(histSnapshot(win)) === JSON.stringify(before),
        'replaying the second Study dredge duplicated or changed its history');
  }
  return fails;
}

async function testColorlessFirstTapOrder() {
  const fails = [];
  const chk = (c, m) => { if (!c) fails.push(m); };
  const win = buildDom(); await settle(win);
  // The list matters as much as the seed: Wirewood Lodge was CUT when StompySurprise was revised, so
  // on the shipping list this game has no Lodge to play and the check failed on its own setup rather
  // than on the payment it exists to guard. The reported game belongs to the list it was reported on,
  // which is archived and still selectable -- so pin it (2026-09-25).
  await startGame(win, { deck: 'Stompy Surprise', version: 'v1-arborelf-worldspine4', seed: 9, turns: 8 });
  const st = () => S(win);
  let guard = 0;
  while (guard++ < 10 && st().decision && st().decision.type === 'mulligan') {
    win.commitMulligan(st().decision, 1); await settle(win);
  }
  chk(st().decision && st().decision.type === 'main_phase' && st().decision.turn === 1,
      'reached StompySurprise s9 turn 1 main phase');
  if (fails.length) return fails;

  st().plan = []; win.queueCard('Forest', 'land'); win.queueCard('Llanowar Elves', 'permanent');
  await win.commitLine(); await settle(win);
  for (let i = 0; i < 6; i++) {
    const p = win.document.querySelector('#decpanel .varpick');
    if (!p) break;
    p.dispatchEvent(new win.MouseEvent('click', { bubbles: true })); await settle(win);
  }
  // Walk to turn 2. Committing a line no longer ENDS the phase (2026-09-04: "Commit Line literally
  // means let me play more things"), so turn 1 hands back one or more further main-phase frames --
  // possibly with nothing in them -- and the way past those is to PASS, i.e. commit an empty line.
  // Anything that is not a main phase is still stepped by the AI. Before that change this loop only
  // had to skip non-main decisions, which is why it read `type !== 'main_phase'`.
  guard = 0;
  while (guard++ < 20 && st().decision
         && !(st().decision.type === 'main_phase' && st().decision.turn === 2)) {
    if (st().decision.type === 'main_phase') { st().plan = []; await win.commitLine(); await settle(win); }
    else if (!(await stepForward(win, 'ai'))) break;
  }
  chk(st().decision && st().decision.turn === 2, `reached turn 2, got ${st().decision && st().decision.turn}`);
  if (fails.length) return fails;

  st().plan = [];
  win.queueCard('Wirewood Lodge', 'land');
  win.queueCard('Sol Ring', 'permanent');
  win.queueCard('Natural Order', 'nonpermanent');
  chk(win.LineBuild.encodeLine(st().plan) === 'land=Wirewood Lodge;cast=Sol Ring;cast=Natural Order',
      `the line encodes as expected, got "${win.LineBuild.encodeLine(st().plan)}"`);
  await win.commitLine(); await settle(win);
  // Natural Order's fetch is a `choose` dimension -- answer it the way a human does.
  for (let i = 0; i < 8; i++) {
    const p = win.document.querySelector('#decpanel .varpick');
    if (!p) break;
    p.dispatchEvent(new win.MouseEvent('click', { bubbles: true })); await settle(win);
  }
  chk(!st().hadReject,
      'Wirewood Lodge + Sol Ring + Natural Order is PAID, not rejected for mana (colourless-first)');
  // Same walk as the turn-1 one above, and for the same reason: the committed line no longer ends
  // the phase, so reaching turn 3 means passing turn 2's remaining main-phase frames rather than
  // just letting the engine carry on. The assertions below still want a turn-3 board.
  guard = 0;
  while (guard++ < 20 && st().decision
         && !(st().decision.type === 'main_phase' && st().decision.turn === 3)) {
    if (st().decision.type === 'main_phase') { st().plan = []; await win.commitLine(); await settle(win); }
    else if (!(await stepForward(win, 'ai'))) break;
  }
  chk(st().decision && st().decision.turn === 3,
      `the phase resolved and play moved on, got turn ${st().decision && st().decision.turn}`);
  const bf = ((st().decision || {}).me || {}).battlefield || [];
  chk(bf.some(p => p.name === 'Sol Ring'), 'Sol Ring resolved');
  chk(!(((st().decision || {}).me || {}).hand || []).some(c => c.name === 'Natural Order'),
      'Natural Order actually left hand (it was silently dropped before the fix)');
  return fails;
}

// MORPH (CR 702.37 -- decks/Morph). USER 2026-11-13: "How do I morph my creatures in the viewer? It seems to
// not be available?" -- the engine enumerated the face-down cast (`face_down: 1`) and the main-phase flip
// (`verb: face_up`) all along; the viewer had no gesture for either, and drew a face-down permanent as its
// face-up card. This walks one real game through the GUI's own entry points: the hand thumb's "▽ face down"
// badge queues the {3} cast (`cast=X;facedown=X`), the commit resolves to a FACE-DOWN row on the board
// (drawn as such), and a later main phase's click on that row queues `face_up=X`, which turns it face up.
async function testMorph() {
  const fails = [];
  const chk = (c, m) => { if (!c) fails.push(m); };
  const win = buildDom(); await settle(win);
  const seed = parseInt(argVal('morph-seed', '1'), 10);
  await startGame(win, { deck: 'Morph', seed, turns: 8 });
  const st = () => S(win);
  const resolvePicks = async () => {
    for (let i = 0; i < 6; i++) {
      const pick = win.document.querySelector('#decpanel .varpick');
      if (!pick) break;
      pick.dispatchEvent(new win.MouseEvent('click', { bubbles: true }));
      await settle(win);
    }
  };
  // 1) Walk on the model's line to the first main phase that offers a face-down cast.
  let guard = 0, fdName = null;
  while (guard++ < 80 && !st().over) {
    const d = st().decision;
    if (d && d.type === 'main_phase') {
      const fd = win.faceDownSources();
      fdName = Object.keys(fd).find(n => fd[n].fd1) || null;
      if (fdName) break;
    }
    if (!(await stepForward(win, 'ai'))) break;
  }
  chk(!!fdName, `Morph seed ${seed}: some main phase offers a face-down cast`);
  if (fails.length) { await settle(win); win.close(); return fails; }
  const turn1 = st().decision.turn;
  st().plan = []; win.renderBoard();
  const badge = [...win.document.querySelectorAll('#handrow .landface[data-facedown]')]
                  .find(b => b.dataset.facedown === fdName);
  chk(!!badge, `the hand thumb of ${fdName} carries the "▽ face down" badge`);
  if (!badge) { await settle(win); win.close(); return fails; }
  badge.dispatchEvent(new win.MouseEvent('click', { bubbles: true }));
  chk(st().plan.length === 1 && st().plan[0].faceDown === 1, `the badge queues a face-down cast: ${JSON.stringify(st().plan)}`);
  chk(win.LineBuild.encodeLine(st().plan) === `cast=${fdName};facedown=${fdName}`,
      `the face-down line alone is "${win.LineBuild.encodeLine(st().plan)}"`);
  // Play a land FIRST when the hand holds one (the {3} usually needs the drop).
  st().plan = []; win.renderBoard();
  const land = (((st().decision || {}).me || {}).hand || []).find(c => c.kind === 'land');
  if (land) { win.queueCard(land.name, 'land'); }
  [...win.document.querySelectorAll('#handrow .landface[data-facedown]')].find(b => b.dataset.facedown === fdName)
    .dispatchEvent(new win.MouseEvent('click', { bubbles: true }));
  const encoded = win.LineBuild.encodeLine(st().plan);
  chk(encoded === (land ? `land=${land.name};` : '') + `cast=${fdName};facedown=${fdName}`, `the face-down line with its land is "${encoded}"`);
  const chip = (win.document.getElementById('planbar') || win.document.body).textContent;
  chk(chip.includes('face down'), 'the queued chip says "face down"');
  await win.commitLine(); await settle(win); await resolvePicks();
  chk(!st().hadReject, 'the face-down line is ACCEPTED by the engine');
  let bf = ((st().decision || {}).me || {}).battlefield || [];
  const row = bf.find(p => p.name === fdName && p.face_down);
  if (!row && VERBOSE) console.log('after commit:', st().decision && st().decision.type, JSON.stringify((st().decision||{}).me && st().decision.me.hand), JSON.stringify((st().history||[]).slice(-4)), (win.document.getElementById('verdict')||{}).textContent, (win.document.getElementById('decpanel')||{}).textContent.slice(0,600));
  chk(!!row, `${fdName} is on the battlefield FACE DOWN after the commit (board: ${JSON.stringify(bf.map(p => p.name + (p.face_down ? '[fd]' : '')))})`);
  chk(row && row.power === 2 && row.toughness === 2, `the face-down ${fdName} is a 2/2 (${row && row.power}/${row && row.toughness})`);
  const fdThumb = [...win.document.querySelectorAll('#board .thumb.facedown[data-name]')].find(t => t.dataset.name === fdName);
  chk(!!fdThumb && !!fdThumb.querySelector('.fdbadge'), 'the board draws it face down (.facedown + ▽ badge)');
  if (fails.length) { await settle(win); win.close(); return fails; }
  // 2) Walk on (passing, so the morph card is not spent) to a main phase where that permanent can turn face up.
  const num = row.num;
  guard = 0;
  let flipThumb = null;
  while (guard++ < 80 && !st().over) {
    const d = st().decision;
    if (d && d.type === 'main_phase' && d.turn > turn1) {
      flipThumb = [...win.document.querySelectorAll('#board .thumb.facedown[data-activate]')]
                    .find(t => +(t.dataset.num || 0) === num);
      if (flipThumb) break;
    }
    if (!(await stepForward(win, d && d.type === 'main_phase' && d.turn === turn1 ? 'pass' : 'ai'))) break;
    bf = ((st().decision || {}).me || {}).battlefield || [];
    if (!bf.some(p => p.num === num && p.face_down)) break;   // flipped / gone by the model's own line
  }
  chk(!!flipThumb, `a later main phase offers turning the face-down ${fdName} (#${num}) face up by clicking it`);
  if (!flipThumb) { await settle(win); win.close(); return fails; }
  st().plan = []; win.renderBoard();
  flipThumb = [...win.document.querySelectorAll('#board .thumb.facedown[data-activate]')].find(t => +(t.dataset.num || 0) === num);
  flipThumb.dispatchEvent(new win.MouseEvent('click', { bubbles: true }));
  if (win.document.querySelector('#decpanel [data-actopt]')) {   // a picker (only if the source had several options)
    win.document.querySelector('#decpanel [data-actopt]').dispatchEvent(new win.MouseEvent('click', { bubbles: true }));
  }
  const q = st().plan[0];
  chk(st().plan.length === 1 && q && q.verb === 'face_up' && q.name === fdName,
      `the click queues a face_up step naming the REAL card: ${JSON.stringify(st().plan)}`);
  chk(win.LineBuild.encodeLine(st().plan) === `face_up=${fdName}`, `the flip line is "${win.LineBuild.encodeLine(st().plan)}"`);
  await win.commitLine(); await settle(win); await resolvePicks();
  chk(!st().hadReject, 'the flip line is ACCEPTED by the engine');
  bf = ((st().decision || {}).me || {}).battlefield || [];
  const after = bf.find(p => p.num === num);
  chk(after && !after.face_down && after.name === fdName, `${fdName} #${num} is FACE UP after the commit (${JSON.stringify(after)})`);
  await settle(win); win.close();
  return fails;
}

(async () => {
  if (process.argv.includes('--only-scenarios')) {
    let failed=false;
    for(const sc of SCENARIOS) {
      let res;
      try { res=await playScenario(sc); }
      catch(e) { console.error(`✗ ${sc.deck} s${sc.seed}: harness error: ${e.stack||e}`); process.exit(2); }
      if(res.failures.length) {
        failed=true;
        console.error(`✗ ${res.deck} s${res.seed}: ${res.failures.length} undo-divergence(s)`);
        res.failures.forEach(f=>console.error(f.rows.join('\n')));
      } else console.log(`✓ ${res.deck} s${res.seed}: ${res.rests} rest points, undo reproduces history exactly`);
    }
    if(PANEL_ERRORS.length) {
      failed=true;
      [...new Set(PANEL_ERRORS)].forEach(m=>console.error('decision panel: '+m));
    }
    process.exit(failed?1:0);
  }
  if (process.argv.includes('--only-ref-recovery')) {
    const fails = await testReferenceSaveRecovery();
    fails.forEach(m => console.error('reference recovery: ' + m));
    if (!fails.length) console.log('✓ reference save survives server failure and page reload');
    process.exit(fails.length ? 1 : 0);
  }
  if (process.argv.includes('--only-braid-upkeep') || process.argv.includes('--only-upkeep')) {
    const w=buildDom(); await settle(w);
    const fails=testBraidUpkeepSegment(w); w.close();
    fails.push(...await testCantripsUpkeepFlow());
    fails.forEach(m=>console.error('Upkeep: '+m));
    if(!fails.length) console.log('✓ upkeep board plans, per-deck opt-in, automatic passes and Undo');
    process.exit(fails.length?1:0);
  }
  if (process.argv.includes('--only-main-priority') || process.argv.includes('--only-main-priority-dom')) {
    let fails;
    try {
      const w=buildDom(); await settle(w);
      try { fails=testMainPriorityBoard(w); } finally { w.close(); }
      fails.push(...await testSequentialPlanPaymentPins());
      fails.push(...await testPlanEditedDuringPreflight());
      if(!process.argv.includes('--only-main-priority-dom')) {
        fails.push(...await testCantripsMainPriorityFlow());
        fails.push(...await testCantripsMainPriorityFlow(true));
      }
    } catch(e) { console.error('main priority: harness error: '+(e.stack||e)); process.exit(2); }
    fails.forEach(m=>console.error('main priority: '+m));
    if(!fails.length) console.log(process.argv.includes('--only-main-priority-dom')
      ? '✓ main-priority board controls, opponent/legacy guards and proactive one-spell segmentation (DOM only)'
      : '✓ main-priority board controls, sequential/single Cantrips casts, required Ponder choice and Undo');
    process.exit(fails.length?1:0);
  }
  if (process.argv.includes('--only-plan-ahead')) {
    let fails;
    try { fails = await testPlanAhead(); }
    catch (e) { console.error(`plan ahead: harness error: ${e.stack || e}`); process.exit(2); }
    fails.forEach(m => console.error(m));
    if (!fails.length) console.log('✓ plan ahead');
    process.exit(fails.length ? 1 : 0);
  }
  if (process.argv.includes('--only-morph')) {
    let fails;
    { const w = buildDom(); await settle(w); fails = testMorphHandBadges(w); await settle(w); w.close();
      fails.forEach(m => console.error('hand badges: ' + m)); if (!fails.length) console.log('✓ morph hand badges'); }
    if (fails.length) process.exit(1);
    try { fails = await testMorph(); }
    catch (e) { console.error(`morph: harness error: ${e.stack || e}`); process.exit(2); }
    fails.forEach(m => console.error(m));
    if (!fails.length) console.log('✓ morph (face-down cast badge → face-down 2/2 on the board → click to turn face up)');
    process.exit(fails.length ? 1 : 0);
  }
  if (process.argv.includes('--only-graveyard-cast')) {
    const fails = await testGraveyardCastAndHistoryText();
    fails.forEach(m => console.error(m));
    process.exit(fails.length ? 1 : 0);
  }
  if (process.argv.includes('--only-coin-pickers')) {
    const fails=await testCoinFlipVariantPickers();
    fails.forEach(m=>console.error(m));
    process.exit(fails.length?1:0);
  }
  if (process.argv.includes('--only-loam-picker')) {
    const fails = await testLoamTargetPicker();
    fails.forEach(m => console.error(m));
    process.exit(fails.length ? 1 : 0);
  }
  if (process.argv.includes('--only-magus-upkeep')) {
    const fails = await testMagusUpkeepPanel();
    fails.forEach(m => console.error(m));
    process.exit(fails.length ? 1 : 0);
  }
  if (process.argv.includes('--only-mystic-retrieval')) {
    const fails = await testMysticRetrievalPanel();
    fails.forEach(m => console.error(m));
    process.exit(fails.length ? 1 : 0);
  }
  if (process.argv.includes('--only-gods-seed5')) {
    const fails = testGodsSeed5NoPreviewDredge();
    fails.forEach(m => console.error(m));
    process.exit(fails.length ? 1 : 0);
  }
  if (process.argv.includes('--only-gods-study')) {
    const fails = await testGodsStudyDredgeHistory();
    fails.forEach(m => console.error(m));
    process.exit(fails.length ? 1 : 0);
  }
  let anyFail = false;
  {
    const fails = await testGraveyardCastAndHistoryText();
    if (fails.length) { anyFail = true; console.log(`✗ graveyard cast/history text: ${fails.length} fail`); fails.forEach(m => console.log('  - ' + m)); }
    else { console.log('✓ graveyard cast types and copyable history spacing'); }
  }
  {
    const coinFails=await testCoinFlipVariantPickers();
    if(coinFails.length){anyFail=true;coinFails.forEach(m=>console.error(m));}
    const fails = await testLoamTargetPicker();
    if (fails.length) { anyFail = true; console.log(`✗ Life from the Loam target picker: ${fails.length} fail`); fails.forEach(m => console.log('  - ' + m)); }
    else { console.log('✓ Life from the Loam graveyard land picker'); }
  }
  {
    const fails = await testMagusUpkeepPanel();
    if (fails.length) { anyFail = true; console.log(`✗ Magus upkeep choice: ${fails.length} fail`); fails.forEach(m => console.log('  - ' + m)); }
    else { console.log('✓ Magus upkeep choice'); }
  }
  {
    const fails = await testMysticRetrievalPanel();
    if (fails.length) { anyFail = true; console.log(`✗ Mystic Retrieval target choice: ${fails.length} fail`); fails.forEach(m => console.log('  - ' + m)); }
    else { console.log('✓ Mystic Retrieval graveyard target choice'); }
  }
  {
    const fails = await testTutorSearchedMarks();
    if (fails.length) { anyFail = true; console.log(`✗ tutor searched/recommended marks: ${fails.length} fail`); fails.forEach(m => console.log('  - ' + m)); }
    else { console.log('✓ tutor searched/recommended marks'); }
  }
  {
    const fails = testGodsSeed5NoPreviewDredge();
    if (fails.length) { anyFail = true; console.log(`✗ Gods seed 5 upkeep dredge: ${fails.length} fail`); fails.forEach(m => console.log('  - ' + m)); }
    else { console.log('✓ Gods seed 5 upkeep excludes speculative dredge choices'); }
  }
  // #4 firebreathe GUI bookkeeping (fast, DOM-only — no game needed).
  {
    const win = buildDom(); await settle(win);
    const cyclonePrompt = win.__fcPanel({ source: 'Unpredictable Cyclone',
      candidates: [{ index: 0, name: 'Ponder' }], heuristic_default: 0 });
    if (!cyclonePrompt.includes('bottom of your library in a random order')
        || cyclonePrompt.includes('goes to your hand')) {
      anyFail = true; console.log('✗ Cyclone decline prompt gives the wrong destination');
    } else { console.log('✓ Cyclone decline prompt says the hit is bottomed in random order'); }
    const fbFails = testFirebreatheBookkeeping(win);
    if (fbFails.length) { anyFail = true; console.log(`✗ firebreathe bookkeeping: ${fbFails.length} fail`); fbFails.forEach(m => console.log('  - ' + m)); }
    else { console.log('✓ firebreathe GUI bookkeeping (side-channel + zero-int step + undo)'); }
    // #6 storage tap-vs-charge GUI bookkeeping (fast, DOM-only).
    const shFails = testStorageHoldBookkeeping(win);
    if (shFails.length) { anyFail = true; console.log(`✗ storage_hold bookkeeping: ${shFails.length} fail`); shFails.forEach(m => console.log('  - ' + m)); }
    else { console.log('✓ storage_hold GUI bookkeeping (side-channel + zero-int step + undo)'); }
    // Multi-victim sacrifice "pick 2" (fast, DOM-only — no deck here plays a sac outlet twice).
    const sbFails = testSacBurstMultiSelect(win);
    if (sbFails.length) { anyFail = true; console.log(`✗ multi-victim sacrifice: ${sbFails.length} fail`); sbFails.forEach(m => console.log('  - ' + m)); }
    else { console.log('✓ multi-victim sacrifice ("pick 2": whole cost stated, forced case read-only, rest replayed or dropped)'); }
    // #10 cast-order GUI bookkeeping (fast, DOM-only).
    const coFails = testCastOrderBookkeeping(win);
    if (coFails.length) { anyFail = true; console.log(`✗ cast_order bookkeeping: ${coFails.length} fail`); coFails.forEach(m => console.log('  - ' + m)); }
    else { console.log('✓ cast_order GUI bookkeeping (canonical diff + side-channel + undo)'); }
    // Queue-time activation picker (fast, DOM-only).
    const apFails = testActivationPicker(win);
    if (apFails.length) { anyFail = true; console.log(`✗ activation picker: ${apFails.length} fail`); apFails.forEach(m => console.log('  - ' + m)); }
    else { console.log('✓ activation picker renders for sfput / jittemode / attachall'); }
    // Blink targeting happens on the BOARD, not in a modal (fast, DOM-only).
    const btFails = testBlinkBoardTargeting(win);
    if (btFails.length) { anyFail = true; console.log(`✗ blink board targeting: ${btFails.length} fail`); btFails.forEach(m => console.log('  - ' + m)); }
    else { console.log('✓ blink targets picked on the board (arm → click creature → stacks; 1 target asks nothing)'); }
    // The clue gesture is a GLOBAL option, not a per-click dialog (fast, DOM-only).
    const cfFails = testClueFuseOption(win);
    if (cfFails.length) { anyFail = true; console.log(`✗ clue fuse option: ${cfFails.length} fail`); cfFails.forEach(m => console.log('  - ' + m)); }
    else { console.log('✓ clue fuse is a persisted GLOBAL option (one click, no modal, either state)'); }
    // "Do that loop again ×N", read off the COMMITTED lines (fast, DOM-only).
    const lpFails = testLoopMacro(win);
    if (lpFails.length) { anyFail = true; console.log(`✗ loop macro: ${lpFails.length} fail`); lpFails.forEach(m => console.log('  - ' + m)); }
    else { console.log('✓ loop macro (board control → central 2-step dialog → k×n committable lines; turn-scoped, undo-safe)'); }
    // New client on an OLD server must say so out loud (fast, DOM-only).
    const ssFails = testStaleServerHandshake(win);
    if (ssFails.length) { anyFail = true; console.log(`✗ stale server handshake: ${ssFails.length} fail`); ssFails.forEach(m => console.log('  - ' + m)); }
    else { console.log('✓ stale-server handshake (a missing/older serverApi warns loudly and is dismissible)'); }
    // MDFC land back reachable from the palette (fast, DOM-only).
    const lfFails = testMdfcLandFace(win);
    if (lfFails.length) { anyFail = true; console.log(`✗ mdfc land face: ${lfFails.length} fail`); lfFails.forEach(m => console.log('  - ' + m)); }
    else { console.log('✓ MDFC land back playable from the palette (badge → land= line, gated on the offer)'); }
    const mkFails = testMultikickDialog(win);
    if (mkFails.length) { anyFail = true; console.log(`✗ multikick dialog: ${mkFails.length} fail`); mkFails.forEach(m => console.log('  - ' + m)); }
    else { console.log('✓ multikick dialog (badge → "how many times to kick?" K = 0..multikick_max; Cancel is a no-op; ×K on the badge)'); }
    const bbFails = testBuybackBadge(win);
    if (bbFails.length) { anyFail = true; console.log(`✗ buyback badge: ${bbFails.length} fail`); bbFails.forEach(m => console.log('  - ' + m)); }
    else { console.log('✓ buyback badge (queues buyback= beside the cast; again = its own line; plain recast after; Repeat offered)'); }
    const mhFails = testMorphHandBadges(win);
    if (mhFails.length) { anyFail = true; console.log(`✗ morph hand badges: ${mhFails.length} fail`); mhFails.forEach(m => console.log('  - ' + m)); }
    else { console.log('✓ morph hand badges (face down / down+up toggle the cast mode; "flip it" queues the hand-source flip)'); }
    // Ability selection as a tag on the card rather than a modal list (fast, DOM-only).
    const atFails = testAbilityTagAffordance(win);
    if (atFails.length) { anyFail = true; console.log(`✗ ability tag affordance: ${atFails.length} fail`); atFails.forEach(m => console.log('  - ' + m)); }
    else { console.log('✓ ability tag affordance (body = primary ability, 🩸 tag = the sacrifice; no tag when there is nothing to split)'); }
    // Moving an attached Equipment onto a SECOND same-named creature (fast, DOM-only).
    const emFails = testEquipMoveRendersOnce(win);
    if (emFails.length) { anyFail = true; console.log(`✗ equip move: ${emFails.length} fail`); emFails.forEach(m => console.log('  - ' + m)); }
    else { console.log('✓ equip move (re-host to the SECOND same-named creature; drawn once, not in two places)'); }
    const buFails = testBraidUpkeepSegment(win);
    if (buFails.length) { anyFail = true; console.log(`✗ Braid upkeep segment: ${buFails.length} fail`); buFails.forEach(m => console.log('  - ' + m)); }
    else { console.log('✓ Braid upkeep uses highlighted hand/board actions and a bottom prompt'); }
    const mpFails = testMainPriorityBoard(win);
    if (mpFails.length) { anyFail = true; console.log(`✗ main-priority board: ${mpFails.length} fail`); mpFails.forEach(m => console.log('  - '+m)); }
    else { console.log('✓ main priority exposes offered spells, mana modes and targets on the board'); }
  }
  {
    let fails;
    try { fails=[...await testSequentialPlanPaymentPins(),...await testPlanEditedDuringPreflight(),...await testCantripsMainPriorityFlow(),...await testCantripsMainPriorityFlow(true)]; }
    catch(e) { console.error('✗ main priority: harness error: '+(e.stack||e)); process.exit(2); }
    if(fails.length) { anyFail=true; console.log(`✗ Cantrips main-priority continuation: ${fails.length} fail`); fails.forEach(m=>console.log('  - '+m)); }
    else console.log('✓ Cantrips Bolt → Ponder retains its continuation across priority, choices and Undo');
  }
  // The primary button must not pass the phase because a commit emptied the queue under it
  // (needs a real frame with a floating pool, so it runs on its own).
  {
    let pgFails;
    try { pgFails = await testPassGuard(); }
    catch (e) { console.error(`✗ pass guard: harness error: ${e.stack || e}`); process.exit(2); }
    if (pgFails.length) { anyFail = true; console.log(`✗ pass guard: ${pgFails.length} fail`); pgFails.forEach(m => console.log('  - ' + m)); }
    else { console.log('✓ pass guard (a click right after a commit cannot discard the floating pool; two deliberate clicks still can)'); }
  }
  // The human's declared order must survive the plan EMIT CAP (needs a real 772-plan frame).
  {
    let pcFails;
    try { pcFails = await testPastCapOrderPin(); }
    catch (e) { console.error(`✗ past-cap order pin: harness error: ${e.stack || e}`); process.exit(2); }
    if (pcFails.length) { anyFail = true; console.log(`✗ past-cap order pin: ${pcFails.length} fail`); pcFails.forEach(m => console.log('  - ' + m)); }
    else { console.log('✓ past-cap order pin (a plan past MTG_PLAY_PLANS_CAP still pins the human\'s queued order, from the validation\'s own view)'); }
  }
  // Board-activated ability reachable + resolving (needs a real game walk, so it runs on its own).
  {
    let baFails;
    try { baFails = await testBoardActivation(); }
    catch (e) { console.error(`✗ board activation: harness error: ${e.stack || e}`); process.exit(2); }
    if (baFails.length) { anyFail = true; console.log(`✗ board activation: ${baFails.length} fail`); baFails.forEach(m => console.log('  - ' + m)); }
    else { console.log('✓ board-activated ability (Krenko: clickable → queued → accepted → tokens)'); }
  }
  // The "＋ Plan ahead" picker, clicked through (needs a real game walk).
  {
    let paFails;
    try { paFails = await testPlanAhead(); }
    catch (e) { console.error(`✗ plan ahead: harness error: ${e.stack || e}`); process.exit(2); }
    if (paFails.length) { anyFail = true; console.log(`✗ plan ahead: ${paFails.length} fail`); paFails.forEach(m => console.log('  - ' + m)); }
    else { console.log('✓ plan ahead (＋ Plan ahead → picker → attack / library / token items → ✕ → Done → rest= on the commit\'s pin, accepted)'); }
  }
  // Morph: face-down cast badge, face-down board row, click-to-flip (needs a real game walk).
  {
    let mFails;
    try { mFails = await testMorph(); }
    catch (e) { console.error(`✗ morph: harness error: ${e.stack || e}`); process.exit(2); }
    if (mFails.length) { anyFail = true; console.log(`✗ morph: ${mFails.length} fail`); mFails.forEach(m => console.log('  - ' + m)); }
    else { console.log('✓ morph (face-down cast badge → face-down 2/2 on the board → click to turn face up)'); }
  }
  // Equip reachable + resolving + displayed like an Aura (needs a real game walk).
  {
    let eqFails;
    try { eqFails = await testEquip(); }
    catch (e) { console.error(`✗ equip: harness error: ${e.stack || e}`); process.exit(2); }
    if (eqFails.length) { anyFail = true; console.log(`✗ equip: ${eqFails.length} fail`); eqFails.forEach(m => console.log('  - ' + m)); }
    else { console.log('✓ equip (Equipment: DRAGGED onto a creature → equip= line + stamped host → accepted → attached)'); }
  }
  // "EQUIP ALL FREE TO X" selection logic (USER 2026-10-02). SYNTHETIC, not a game walk: the
  // gesture only appears with >= 2 free LOOSE Equipment on one host, and a self-driving walk does
  // not reliably build that board -- the same reason the Cid rebuy and multi-victim sac cases are
  // driven directly. What matters here is precisely which pieces the bundle picks up, so the stub
  // puts one of every excluded shape next to the two it should take.
  {
    const fFails = [];
    const win = buildDom();
    const S = win.__getS();
    win.renderBoard = () => {};          // the stub decision is not a full board
    S.over = false;
    S.plan = [];
    S.decision = {
      type: 'main_phase',
      me: { battlefield: [
        { num: 1,  name: 'Puresteel Paladin' },
        { num: 10, name: 'Kite Shield',      is_equip: true, attached_to: 0 },
        { num: 11, name: 'Kite Shield',      is_equip: true, attached_to: 0 },
        { num: 12, name: 'Colossus Hammer',  is_equip: true, attached_to: 0 },
        { num: 13, name: 'Bone Saw',         is_equip: true, attached_to: 1 },
      ] },
      plans: [ { actions: [
        { card: 'Kite Shield',     verb: 'equip', equip_host: 1, equip_host_name: 'Puresteel Paladin', equip_src: 10, equip_cost: 0 },
        { card: 'Kite Shield',     verb: 'equip', equip_host: 1, equip_host_name: 'Puresteel Paladin', equip_src: 11, equip_cost: 0 },
        // equip_cost 2: NOT free right now, so the bundle must leave it.
        { card: 'Colossus Hammer', verb: 'equip', equip_host: 1, equip_host_name: 'Puresteel Paladin', equip_src: 12, equip_cost: 2 },
        // free, but ALREADY ATTACHED -- equipping it again is a MOVE, never part of "equip all free".
        { card: 'Bone Saw',        verb: 'equip', equip_host: 1, equip_host_name: 'Puresteel Paladin', equip_src: 13, equip_cost: 0 },
        // free, but no equip_src => it is in HAND and rides a cast; must not be bundled.
        { card: 'Spidersilk Net',  verb: 'equip', equip_host: 1, equip_host_name: 'Puresteel Paladin', equip_cost: 0 },
        // equip_cost ABSENT (an artifact saved before the field existed): unknown must not read free.
        { card: 'Kite Shield',     verb: 'equip', equip_host: 1, equip_host_name: 'Puresteel Paladin', equip_src: 14 },
      ] } ],
    };
    const hosts = win.freeEquipHosts();
    if (hosts.length !== 1 || hosts[0].hostNum !== 1) {
      fFails.push(`expected exactly one offered host (#1), got ${JSON.stringify(hosts.map(h=>h.hostNum))}`);
    } else if (hosts[0].pieces.length !== 2) {
      fFails.push(`expected 2 free pieces, got ${hosts[0].pieces.length}: `
                  + JSON.stringify(hosts[0].pieces));
    } else {
      const got = hosts[0].pieces.map(p=>p.srcNum).sort((a,b)=>a-b).join(',');
      if (got !== '10,11') { fFails.push(`expected pieces 10,11; got ${got}`); }
    }
    const n = win.queueAllFreeEquips(1, 'Puresteel Paladin');
    if (n !== 2) { fFails.push(`queueAllFreeEquips returned ${n}, expected 2`); }
    const eq = S.plan.filter(e=>e.kind==='activate' && e.verb==='equip');
    if (eq.length !== 2) { fFails.push(`expected 2 queued equips, got ${S.plan.length} entries`); }
    if (eq.some(e=>e.target !== 1)) { fFails.push('a queued equip did not target the chosen host'); }
    if (eq.map(e=>e.srcNum).sort((a,b)=>a-b).join(',') !== '10,11') {
      fFails.push(`queued the wrong copies: ${eq.map(e=>e.srcNum).join(',')}`);
    }
    // IDEMPOTENT: the pieces are queued now, so the gesture has nothing left to add and the button
    // must stop offering that host (otherwise a second click would re-aim or duplicate entries).
    if (win.queueAllFreeEquips(1, 'Puresteel Paladin') !== 0) {
      fFails.push('a second "equip all free" queued something again');
    }
    if (win.freeEquipHosts().length !== 0) {
      fFails.push('host still offered after everything free was queued (dead control)');
    }
    if (fFails.length) { anyFail = true; console.log(`\u2717 equip all free: ${fFails.length} fail`); fFails.forEach(m=>console.log('  - '+m)); }
    else { console.log('\u2713 equip all free to X (bundles only FREE, LOOSE, un-queued battlefield Equipment; idempotent)'); }
  }
  // ...AND THE SINGLE-ACTION ROUTE, which is what the gesture actually ships as.
  //
  // The N-token route tested above is the FALLBACK, kept only for an engine that does not publish
  // `free_equip_all` (a replay of an older reference, or a game still pinned to a pre-feature
  // binary). It cannot be made to work on the boards this feature exists for: it writes one
  // `equip=` per piece, and N independent equip digits do not fit the viewer's plan-space bound at
  // any keep policy, so most of those tokens name groups the valve dropped and CheckLine rejects
  // them. That is what the user reported as "it only equipped a few". When the engine offers
  // Action::Kind::AttachAllFreeEquipment the viewer must take it instead and queue exactly ONE
  // entry -- so this asserts the preference, the single entry, and the token it encodes to.
  {
    const oFails = [];
    const win = buildDom();
    const S = win.__getS();
    win.renderBoard = () => {};
    S.over = false;
    S.plan = [];
    // Deliberately BOTH fields present, with the per-piece one listing only two pieces while the
    // bundle covers eleven. If the viewer preferred `free_equips` the count would read 2 and ten
    // pieces would be left behind -- which is the exact under-delivery being fixed, so the
    // disagreement between the two numbers is the test.
    S.decision = {
      type: 'main_phase',
      me: { battlefield: [
        { num: 1,  name: 'Kor Duelist' },
        { num: 2,  name: 'Puresteel Paladin' },
        { num: 10, name: 'Kite Shield', is_equip: true, attached_to: 0 },
        { num: 11, name: 'Kite Shield', is_equip: true, attached_to: 0 },
      ] },
      free_equips: [ { host: 1, host_name: 'Kor Duelist',
                       pieces: [ { src: 10, name: 'Kite Shield' },
                                 { src: 11, name: 'Kite Shield' } ] } ],
      free_equip_all: [ { host: 1, host_name: 'Kor Duelist',      pieces: 11 },
                        { host: 2, host_name: 'Puresteel Paladin', pieces: 11 },
                        // Below FREE_EQUIP_MIN: a one-piece bundle is just a drag, so it must not
                        // be offered (a dead-ish control is what the \u27f2 macros avoid being).
                        { host: 3, host_name: 'Sram, Senior Edificer', pieces: 1 } ],
      plans: [],
    };
    const offers = win.freeEquipOffers();
    if (offers.length !== 2) {
      oFails.push(`expected 2 bundle hosts offered, got ${JSON.stringify(offers)}`);
    } else if (offers[0].count !== 11) {
      oFails.push(`offer count came from the wrong field: ${offers[0].count} (want 11, the bundle's)`);
    }
    const n = win.queueAllFreeEquips(1, 'Kor Duelist');
    if (n !== 11) { oFails.push(`queueAllFreeEquips returned ${n}, expected 11`); }
    if (S.plan.length !== 1) {
      oFails.push(`expected ONE queued entry, got ${S.plan.length}: `
                  + JSON.stringify(S.plan.map(e=>e.verb)));
    } else {
      const e = S.plan[0];
      if (e.verb !== 'equipallfree') { oFails.push(`queued verb is ${e.verb}, expected equipallfree`); }
      if (e.hostNum !== 1)           { oFails.push(`queued hostNum is ${e.hostNum}, expected 1`); }
      const tok = win.LineBuild.encodeLine(S.plan);
      if (tok !== 'equipallfree=1') { oFails.push(`encoded to "${tok}", expected "equipallfree=1"`); }
    }
    // IDEMPOTENT, and for a different reason than the N-token route: there is one entry to find, so
    // a second click must recognise it rather than stack a duplicate the engine would reject.
    if (win.queueAllFreeEquips(1, 'Kor Duelist') !== 0) {
      oFails.push('a second bundle click queued a duplicate entry');
    }
    if (S.plan.length !== 1) { oFails.push(`plan grew to ${S.plan.length} entries on re-click`); }
    if (oFails.length) { anyFail = true; console.log(`\u2717 equip all free (single action): ${oFails.length} fail`); oFails.forEach(m=>console.log('  - '+m)); }
    else { console.log('\u2713 equip all free is ONE action when the engine offers it (free_equip_all preferred over free_equips; encodes equipallfree=<host>)'); }
  }
  // Equip onto a creature whose cast is queued earlier in the same line (the shipped v3 list).
  {
    let eqFails;
    try { eqFails = await testEquipQueuedHost(); }
    catch (e) { console.error(`✗ equip queued host: harness error: ${e.stack || e}`); process.exit(2); }
    if (eqFails.length) { anyFail = true; console.log(`✗ equip queued host: ${eqFails.length} fail`); eqFails.forEach(m => console.log('  - ' + m)); }
    else { console.log('✓ equip queued host (v3: a hand creature is a host only once its cast is queued; cast-then-equip commits attached)'); }
  }
  // Equipping decided from HAND: one drop queues the cast AND the equip (needs a real game walk).
  {
    let ehFails;
    try { ehFails = await testEquipFromHand(); }
    catch (e) { console.error(`✗ equip from hand: harness error: ${e.stack || e}`); process.exit(2); }
    if (ehFails.length) { anyFail = true; console.log(`✗ equip from hand: ${ehFails.length} fail`); ehFails.forEach(m => console.log('  - ' + m)); }
    else { console.log('✓ equip from hand (drop a hand Equipment on a creature → cast + host-stamped equip → attached)'); }
  }
  // Colourless-first tap order: an exactly-payable line must not lose a coloured pip to a generic one.
  {
    let gdFails;
    try { gdFails = await testGodsStudyDredgeHistory(); }
    catch (e) { console.error(`✗ Gods Study dredge history: harness error: ${e.stack || e}`); process.exit(2); }
    if (gdFails.length) { anyFail = true; console.log(`✗ Gods Study dredge history: ${gdFails.length} fail`); gdFails.forEach(m => console.log('  - ' + m)); }
    else { console.log('✓ Gods seed 1 Study: one cast, two dredges, Undo replay keeps history exact'); }
  }
  {
    let cfFails;
    try { cfFails = await testColorlessFirstTapOrder(); }
    catch (e) { console.error(`✗ colourless-first tap order: harness error: ${e.stack || e}`); process.exit(2); }
    if (cfFails.length) { anyFail = true; console.log(`✗ colourless-first tap order: ${cfFails.length} fail`); cfFails.forEach(m => console.log('  - ' + m)); }
    else { console.log('✓ colourless-first tap order (s9 T2: Lodge {C} pays Sol Ring, Natural Order keeps its {G}{G})'); }
  }
  // Commit turn keeps going after a same-turn sub-decision (a Karoo bounce).
  {
    let ctFails;
    try { ctFails = await testCommitTurnSurvivesBounce(); }
    catch (e) { console.error(`✗ commit turn across a bounce: harness error: ${e.stack || e}`); process.exit(2); }
    if (ctFails.length) { anyFail = true; console.log(`✗ commit turn across a bounce: ${ctFails.length} fail`); ctFails.forEach(m => console.log('  - ' + m)); }
    else { console.log('✓ commit turn across a bounce (Bruna s13 T2: Azorius Chancery, answer the bounce -> T3) + a saved rejection still offers Save as reference'); }
  }
  // Karoo tap-in-response in human play: float the returned Forest's {G} for Wild Growth.
  {
    let kfFails;
    try { kfFails = await testKarooFloatWildGrowth(); }
    catch (e) { console.error(`✗ karoo float: harness error: ${e.stack || e}`); process.exit(2); }
    if (kfFails.length) { anyFail = true; console.log(`✗ karoo float: ${kfFails.length} fail`); kfFails.forEach(m => console.log('  - ' + m)); }
    else { console.log('✓ karoo float (Bruna s18 T3: Azorius Chancery returns the Forest, tapped for {G} in response -> Wild Growth on the Chancery)'); }
  }
  // A committed line is never reverted silently (Bruna s13 T5 one-step "Bruna + Glittering Wish").
  {
    let nsFails;
    try { nsFails = await testOneStepLineNoSilentRevert(); }
    catch (e) { console.error(`✗ no silent revert: harness error: ${e.stack || e}`); process.exit(2); }
    if (nsFails.length) { anyFail = true; console.log(`✗ no silent revert: ${nsFails.length} fail`); nsFails.forEach(m => console.log('  - ' + m)); }
    else { console.log('✓ no silent revert (Bruna s13 T5: "Bruna; Glittering Wish; Thicket" is rejected with its reason, "Thicket; Glittering Wish; Bruna" commits as queued; a dropped line under Commit turn keeps its reason on screen)'); }
  }
  for (const sc of SCENARIOS) {
    let res;
    try { res = await playScenario(sc); }
    catch (e) { console.error(`✗ ${sc.deck} s${sc.seed}: harness error: ${e.stack || e}`); process.exit(2); }
    if (res.failures.length) {
      anyFail = true;
      console.log(`✗ ${res.deck} s${res.seed}: ${res.failures.length} undo-divergence(s) over ${res.rests} rest points`);
      for (const f of res.failures.slice(0, 4)) {
        console.log(`  at rest ${f.r} — history after undo != history before the undone step:`);
        f.rows.slice(0, 8).forEach(row => console.log(row));
      }
    } else {
      console.log(`✓ ${res.deck} s${res.seed}: ${res.rests} rest points, undo reproduces history exactly`);
    }
  }
  // Panel-render errors collected across every walked frame. Deduped by type+message: a broken panel
  // throws once per time the deck plays into it, and one line per distinct break is what you want.
  {
    const uniq = [...new Set(PANEL_ERRORS)];
    if (uniq.length) {
      anyFail = true;
      console.log(`✗ decision panel render: ${uniq.length} distinct error(s) — the modal cannot be drawn, so the game is stuck on a dead board:`);
      uniq.forEach(m => console.log('  - ' + m));
    } else {
      console.log(`✓ decision panels rendered clean for every type reached (${[...RENDERED_TYPES].sort().join(' ') || 'none'})`);
    }
  }
  process.exit(anyFail ? 1 : 0);
})();
