#!/usr/bin/env node
// DUEL MODE check for the play viewer (tools/play/duel.js + the server.js wiring; stage 1d of
// docs/design/duel-references.md, contract: docs/design/duel-viewer-protocol.md section 4).
//
//   A. duel.js, pure: the reference path layout (slugs), the opponent-seed default, seed_seen_before, the
//      undo constraint (free within EE's own half-turn until the opponent reveals anything) and the save
//      audit's duel comparison (a digest mismatch is a refusal).
//   B. server.js, no binary: duel mode is INERT for goldfish (gameKey and argv byte-identical), a duel's
//      argv/key carry the opponent and its seed, only the gauntlet resolves, the audit compares the duel
//      half of each frame, and the step gate refuses + logs a rewind past a reveal.
//   C. the REAL routes over a socket (httpServer.listen(0), the way viewer_save_parity_check.js and
//      viewer_reference_backup_check.js drive them), saves redirected to a SCRATCH references repo: /api/decks
//      offers the gauntlet, /duel.js is served, /api/duel-reference-exists, a save onto an existing duel
//      reference is refused and leaves the file untouched, and /api/step refuses a rewind past a reveal
//      BEFORE touching the engine.
//   D. needs a binary that accepts --duel-opponent (SKIPS otherwise): a scripted duel vs Giants through
//      /api/step (every frame answered with its default / option 0) until a duel_* frame has appeared and the
//      game ends; then /api/save-reference into the scratch repo must pass the audit (fresh stateless replay,
//      per-decision fingerprints + every opponent digest), carry the provenance, go through the reference-
//      safety path (backup copy, autosave commit, push), and refuse a second save; and a save whose live
//      opponent digests were tampered with must be REFUSED and kept under logs/play/diverged/.
//   F. with DUEL_NON_EE_E2E=1 and a binary: Merfolk vs Midrange Burn through the real routes,
//      including a format-2 save, replay audit, backup push, and overwrite refusal.
//      DUEL_NON_EE_ONLY=1 skips the slower EE game when diagnosing F.
//
// NEVER writes under any real references/ directory: every save goes to a scratch git repo in os.tmpdir().
// Usage: node test/viewer_duel_check.js [--verbose]      (exit 0 pass, 1 fail, 2 setup)
'use strict';
const fs = require('fs');
const os = require('os');
const path = require('path');
const http = require('http');
const { spawnSync } = require('child_process');

const ROOT = path.resolve(__dirname, '..');
const VERBOSE = process.argv.includes('--verbose');
let fails = 0;
const fail = (m) => { console.log('  FAIL: ' + m); fails++; };
const ok = (m) => console.log('  ok: ' + m);
const chk = (c, m) => (c ? ok(m) : fail(m));

const SCRATCH = fs.mkdtempSync(path.join(os.tmpdir(), 'mdt-duel-'));
process.env.MDT_REFERENCE_BACKUP_DIR = path.join(SCRATCH, 'backups');
if (process.env.MTG_BIN) process.env.MTG_BIN = path.resolve(process.env.MTG_BIN);
const duel = require(path.join(ROOT, 'tools', 'play', 'duel.js'));
const server = require(path.join(ROOT, 'tools', 'play', 'server.js'));

function git(cwd, ...args) {
  const r = spawnSync('git', args, { cwd, encoding: 'utf8',
    env: Object.assign({}, process.env, { GIT_AUTHOR_NAME: 't', GIT_AUTHOR_EMAIL: 't@t',
                                          GIT_COMMITTER_NAME: 't', GIT_COMMITTER_EMAIL: 't@t' }) });
  if (r.status !== 0) throw new Error(`git ${args.join(' ')} in ${cwd}: ${r.stderr}`);
  return r.stdout.trim();
}
function makeRepo(name) {
  const origin = path.join(SCRATCH, name + '-origin.git');
  const repo = path.join(SCRATCH, name);
  git(SCRATCH, 'init', '-q', '--bare', origin);
  git(SCRATCH, 'init', '-q', '-b', 'main', repo);
  fs.mkdirSync(path.join(repo, 'references'), { recursive: true });
  fs.writeFileSync(path.join(repo, 'README'), 'x\n');
  git(repo, 'add', '-A'); git(repo, 'commit', '-q', '-m', 'init');
  git(repo, 'remote', 'add', 'origin', origin);
  git(repo, 'push', '-q', 'origin', 'main');
  return { repo, origin };
}

const EE = { deck: 'Enchanted Evening.cod' };
function duelP(extra) {
  return Object.assign({ deck: EE.deck, version: null, opponent: 'Giants', seed: 5, gameIndex: 4, depth: 0,
                         choices: [], firebreathe: {}, jitte: {}, storageHold: {}, castOrder: {} }, extra || {});
}
const frame = (di, type, opts) => Object.assign({ decision_index: di, type, turn: (opts && opts.turn) || 1,
  duel: { opponent_deck: 'Giants', opponent_turn: !!(opts && opts.oppTurn),
          opp: { life: 20, poison: 0, hand_size: 7, library_size: 33, battlefield: [], graveyard: [], exile: [] },
          log: new Array((opts && opts.log) || 0).fill({ round: 1, half: 'opp', text: 'x' }) } }, (opts && opts.extra) || {});

// ---------------------------------------------------------------------------------------------------------
function testPure() {
  console.log('--- A. duel.js (pure) ---');
  chk(duel.slug('Enchanted Evening') === 'Enchanted_Evening', 'slug: spaces -> _');
  chk(duel.slug('1 Drop Burn') === '1_Drop_Burn' && duel.slug('Anti-Lifegain') === 'Anti_Lifegain'
      && duel.slug('Modern  RW -- Burn') === 'Modern_RW_Burn', 'slug: every non-alphanumeric RUN -> one _');
  chk(duel.relDirSegments('Enchanted Evening', 'Prevent Damage', null).join('/')
      === 'references/duel/Enchanted_Evening/vs-Prevent_Damage', 'layout: references/duel/<EE>/vs-<Opp>/');
  chk(duel.relDirSegments('Enchanted Evening', 'Giants', 'v1-old').join('/')
      === 'references/duel/Enchanted_Evening/v1-old/vs-Giants', 'layout: an archived EE list nests its variant');
  chk(duel.fileName(5, 6, 4) === 'duel_s5-6_gi4.json', 'file name: duel_s<ee>-<opp>_gi<gi>.json');
  chk(duel.oppSeedOf({ seed: 7 }) === 8 && duel.oppSeedOf({ seed: 7, oppSeed: '' }) === 8
      && duel.oppSeedOf({ seed: 7, oppSeed: null }) === 8, 'opp seed defaults to seed + 1');
  chk(duel.oppSeedOf({ seed: 7, oppSeed: 0 }) === 0 && duel.oppSeedOf({ seed: 7, oppSeed: '42' }) === 42,
      'an explicit opp seed (0 included) is kept');
  chk(duel.GAUNTLET.length === 15 && !duel.GAUNTLET.includes('Breaching Dragonstorm'),
      'gauntlet: 15 opponents, Breaching Dragonstorm excluded');
  chk(duel.SMALL_SET.length === 5 && duel.SMALL_SET.every(h => duel.opponentsFor(h).length >= 4),
      'each small-set human deck has four small-set opponents');
  // seed_seen_before
  const names = ['duel_s5-6_gi4.json', 'duel_s5-60_gi4.json', 'claude_s5_gi4.json'];
  chk(duel.seedSeenBefore(names, 5, 6) === true, 'seed_seen_before: same pair, same gi');
  chk(duel.seedSeenBefore(['duel_s5-6_gi9.json'], 5, 6) === true, 'seed_seen_before: same pair, another gi');
  chk(duel.seedSeenBefore(names, 5, 7) === false && duel.seedSeenBefore(names, 50, 6) === false
      && duel.seedSeenBefore(['duel_s15-6_gi4.json'], 5, 6) === false, 'seed_seen_before: other pairs are not seen');
  // the undo constraint
  const L = (fs_) => fs_.map(duel.ledgerEntry);
  const own = L([frame(0, 'mulligan'), frame(1, 'main_phase'), frame(2, 'target'), frame(3, 'main_phase')]);
  chk(duel.undoAllowed(own, 1).ok && duel.undoAllowed(own, 0).ok, 'undo: free within your own half-turn');
  const opp = L([frame(1, 'main_phase'), frame(2, 'main_phase', { oppTurn: true }), frame(3, 'main_phase', { log: 2 })]);
  chk(!duel.undoAllowed(opp, 1).ok, 'undo: refused past a frame on the opponent\'s turn');
  const blk = L([frame(1, 'main_phase'), frame(2, 'duel_block')]);
  chk(!duel.undoAllowed(blk, 1).ok, 'undo: refused past a duel_* decision');
  const grew = L([frame(1, 'main_phase', { log: 3 }), frame(2, 'main_phase', { log: 4 })]);
  chk(!duel.undoAllowed(grew, 1).ok && /revealed/.test(duel.undoAllowed(grew, 1).reason),
      'undo: refused past a frame whose public log grew');
  const same = L([frame(1, 'main_phase', { log: 3 }), frame(2, 'target', { log: 3 })]);
  chk(duel.undoAllowed(same, 1).ok, 'undo: allowed when nothing new was revealed after the target');
  chk(!duel.undoAllowed(L([frame(4, 'duel_block', { oppTurn: true })]), 4).ok,
      'undo: refused when the target frame is itself on the opponent\'s turn');
  chk(!duel.undoAllowed(L([frame(6, 'main_phase', { log: 1 })]), 2).ok,
      'undo: an unknown target frame counts as an empty log (conservative)');
  chk(duel.frameFingerprint({ type: 'main_phase', me: {} }) === null, 'duel fingerprint: null for a goldfish frame');
  // the audit comparison
  const live = { outcome: { winner: 'opp', round: 6, ee_digest: 'e6', opp_digest: 'o6' },
                 seeds: { ee_seed: 5, opp_seed: 6, game_index: 4, ee_on_play: true },
                 opponent_log: [{ round: 1, half: 'ee', opp_digest: 'a', ee_digest: 'b' },
                                { round: 1, half: 'opp', opp_digest: 'c', ee_digest: 'd' }] };
  const clone = () => JSON.parse(JSON.stringify(live));
  chk(duel.compareDuelResults(clone(), live).length === 0, 'audit: an identical replay passes');
  const bad = clone(); bad.opponent_log[1].opp_digest = 'X';
  const pr = duel.compareDuelResults(bad, live);
  chk(pr.length === 1 && /opponent_log\[1\].*opp_digest/.test(pr[0]), 'audit: an opponent digest mismatch is a problem');
  const shorter = clone(); shorter.opponent_log.pop();
  chk(duel.compareDuelResults(shorter, live).some(x => /half-turns/.test(x)), 'audit: a missing half-turn is a problem');
  const won = clone(); won.outcome.winner = 'ee';
  chk(duel.compareDuelResults(won, live).length > 0, 'audit: a different outcome is a problem');
  chk(duel.compareDuelResults(clone(), null).length === 1, 'audit: no live result to compare is a problem (never a pass)');
  const rs = duel.resultSummary({ duel_result: Object.assign(clone(), { opponent_deck: 'Giants' }) });
  chk(rs && rs.won === false && /Giants won in round 6/.test(rs.text), 'result summary names the winner and the round');
}

// ---------------------------------------------------------------------------------------------------------
function testServerPure() {
  console.log('--- B. server.js (no binary) ---');
  const gold = { deck: 'Burn.txt', version: null, seed: 3, gameIndex: 2, maxTurns: 8, choices: [] };
  chk(server.gameKey(gold) === 'Burn.txt||3|2|8', 'goldfish gameKey byte-identical (' + server.gameKey(gold) + ')');
  chk(server.gameKey(Object.assign({}, gold, { opponent: '' })) === 'Burn.txt||3|2|8', 'an empty opponent is goldfish');
  const ga = server.buildArgs(gold, null, null, false);
  chk(!ga.includes('--duel-opponent') && !ga.includes('--duel-opp-seed'), 'goldfish argv has no duel flags');
  const dp = duelP();
  const k = server.gameKey(dp);
  chk(k !== server.gameKey(Object.assign({}, dp, { opponent: undefined })) && /\|duel\|Giants\|6$/.test(k),
      `duel gameKey carries opponent + opp seed (${k})`);
  chk(server.gameKey(duelP({ oppSeed: 9 })) !== k, 'a different opp seed is a different game');
  const da = server.buildArgs(dp, null, null, false);
  const oi = da.indexOf('--duel-opponent');
  chk(oi > 0 && /decks[\\/]Giants[\\/]Giants\.cod$/.test(da[oi + 1]), 'duel argv: --duel-opponent decks/Giants/Giants.cod');
  chk(da[da.indexOf('--duel-opp-seed') + 1] === '6', 'duel argv: --duel-opp-seed = seed + 1 by default');
  chk(da[da.indexOf('--max-turns') + 1] === '15', 'duel argv: --max-turns 15 by default');
  chk(/Enchanted Evening\.cod$/.test(da[0]), 'duel argv: the human side is Enchanted Evening');
  chk(server.buildArgs(duelP({ oppSeed: 77 }), null, null, false).join(' ').includes('--duel-opp-seed 77'), 'duel argv: a picked opp seed');
  let threw = null;
  try { server.buildArgs(duelP({ deck: 'Burn.txt' }), null, null, false); } catch (e) { threw = e.message; }
  chk(threw && /not a small-set human duel deck/.test(threw), 'a duel refuses a human deck outside the small set');
  for (const human of duel.SMALL_SET) {
    for (const opponent of duel.SMALL_SET.filter(n => n !== human)) {
      const args = server.buildArgs(duelP({ deck: human + '.cod', opponent }), null, null, false);
      const oppPath = args[args.indexOf('--duel-opponent') + 1];
      chk(path.basename(args[0]) === human + '.cod' && path.basename(path.dirname(args[0])) === human
          && path.basename(oppPath) === opponent + '.cod' && path.basename(path.dirname(oppPath)) === opponent,
          `viewer argv: ${human} vs ${opponent}`);
    }
  }
  threw = null;
  try { server.buildArgs(duelP({ deck: 'Merfolk.cod', opponent: 'Merfolk' }), null, null, false); }
  catch (e) { threw = e.message; }
  chk(threw && /cannot play Merfolk/.test(threw), 'a small-set deck cannot face itself');
  threw = null;
  try { server.buildArgs(duelP({ deck: 'Merfolk.cod', opponent: 'Giants' }), null, null, false); }
  catch (e) { threw = e.message; }
  chk(threw && /cannot play Giants/.test(threw), 'a non-EE human deck cannot select the legacy gauntlet');
  for (const bad of ['Breaching Dragonstorm', '../Giants', 'Giants/../Burn', 'Nope']) {
    let t = false; try { server.resolveDuelOpponent(bad); } catch (e) { t = true; }
    chk(t, `opponent "${bad}" is refused`);
  }
  const missing = duel.GAUNTLET.filter(n => { try { server.resolveDuelOpponent(n); return false; } catch (e) { return true; } });
  chk(missing.length === 0, `every gauntlet opponent resolves to its decklist${missing.length ? ' (missing: ' + missing.join(', ') + ')' : ''}`);
  const ch = server.duelChoices();
  chk(ch && ch.humans.length === 5 && ch.opponents.length === 17 && ch.ee.deck === 'Enchanted Evening.cod',
      '/api/decks duel block: five human decks and the EE gauntlet');
  // the goldfish deck list still hides EE (goldfish-disabled)
  chk(!server.listDecks().some(d => d.name === 'Enchanted Evening'), 'goldfish deck list still hides Enchanted Evening');

  // auditTrace's duel half
  const f0 = frame(0, 'mulligan'), f1 = frame(1, 'duel_block', { oppTurn: true, log: 2 });
  const trace = { decisions: [{ chosen: 1, decision: f0 }, { chosen: 0, decision: f1 }] };
  const frames = new Map([[0, server.frameFingerprint(f0)], [1, server.frameFingerprint(f1)]]);
  const dframes = new Map([[0, duel.frameFingerprint(f0)], [1, duel.frameFingerprint(f1)]]);
  chk(server.auditTrace(trace, frames, dframes).ok, 'auditTrace: a faithful duel trace passes');
  const f1b = JSON.parse(JSON.stringify(f1)); f1b.duel.opp.life = 17;
  const a2 = server.auditTrace({ decisions: [{ chosen: 1, decision: f0 }, { chosen: 0, decision: f1b }] }, frames, dframes);
  chk(!a2.ok && a2.problems.some(x => /opponent is not the one you played against/.test(x)),
      'auditTrace: a replay whose opponent differs (same EE board) is refused');
  chk(server.auditTrace({ decisions: [{ chosen: 1, decision: f0 }, { chosen: 0, decision: f1b }] }, frames).ok,
      'auditTrace without duel frames (goldfish call shape) is unchanged');

  // the step gate (undo constraint + log), driven directly
  const gp = duelP({ seed: 31 });
  const ledgerFrames = [frame(0, 'mulligan'), frame(1, 'main_phase'), frame(2, 'main_phase'),
                        frame(3, 'duel_block', { oppTurn: true, turn: 2, log: 1 }), frame(4, 'main_phase', { turn: 3, log: 2 })];
  chk(server.duelStepGate(Object.assign({}, gp, { choices: [1] })) === null, 'gate: first step proceeds');
  server.duelRecord(gp, { kind: 'decision', decision: ledgerFrames[1] });
  chk(server.duelStepGate(Object.assign({}, gp, { choices: [1, 0] })) === null, 'gate: an extension proceeds');
  server.duelRecord(gp, { kind: 'decision', decision: ledgerFrames[2] });
  chk(server.duelStepGate(Object.assign({}, gp, { choices: [1] })) === null, 'gate: an undo within the own half-turn proceeds');
  server.duelRecord(gp, { kind: 'decision', decision: ledgerFrames[1] });
  server.duelStepGate(Object.assign({}, gp, { choices: [1, 0] }));
  server.duelRecord(gp, { kind: 'decision', decision: ledgerFrames[2] });
  server.duelStepGate(Object.assign({}, gp, { choices: [1, 0, -1] }));
  server.duelRecord(gp, { kind: 'decision', decision: ledgerFrames[3] });
  server.duelStepGate(Object.assign({}, gp, { choices: [1, 0, -1, 0] }));
  server.duelRecord(gp, { kind: 'decision', decision: ledgerFrames[4] });
  const ref = server.duelStepGate(Object.assign({}, gp, { choices: [1, 0] }));
  chk(ref && ref.undoRefused && /UNDO REFUSED/.test(ref.error), 'gate: a rewind past a duel_block is REFUSED');
  const g = server.duelGame(gp);
  chk(g.undoEvents.length === 2 && g.undoEvents[0].allowed === true && g.undoEvents[1].allowed === false,
      `gate: both rewinds are logged, allowed + refused (${g.undoEvents.length})`);
  chk(server.duelStepGate(Object.assign({}, gp, { choices: [] })) === null && g.undoEvents[2].kind === 'restart'
      && g.undoEvents[2].clean === false, 'gate: a restart is never refused, but logged as not clean');
  const prov = server.duelProvenance(gp, true);
  chk(prov.kind === 'duel' && prov.format_version === 1 && prov.ee.deck === 'Enchanted Evening'
      && /^[0-9a-f]{64}$/.test(prov.ee.list_sha256 || '') && prov.ee.variant === null, 'provenance: ee block');
  chk(prov.opponent.deck === 'Giants' && /^[0-9a-f]{64}$/.test(prov.opponent.list_sha256 || '')
      && /^[0-9a-f]{64}$/.test(prov.opponent.profile_sha256 || '') && /^[0-9a-f]{64}$/.test(prov.opponent.keep_table_sha256 || ''),
      'provenance: opponent list/profile/keep-table hashes');
  chk(prov.engine.build_mode === 'Release' && /^[0-9a-f]{40}$/.test(prov.engine.src_tree || '')
      && typeof prov.engine.src_dirty === 'boolean' && /^[0-9a-f]{64}$/.test(prov.engine.cards_json_sha256 || ''),
      'provenance: engine commit/src_tree/src_dirty/cards_json');
  chk(prov.session.seed_seen_before === true && prov.session.undo_events.length === 3, 'provenance: session block');
  const merfolkProv = server.duelProvenance(duelP({ deck: 'Merfolk.cod', opponent: 'Midrange Burn' }), false);
  chk(merfolkProv.format_version === 2 && merfolkProv.human.deck === 'Merfolk' && !merfolkProv.ee
      && merfolkProv.opponent.deck === 'Midrange Burn', 'provenance: non-EE human deck has its own versioned block');
}

// ---------------------------------------------------------------------------------------------------------
function req(port, method, route, body) {
  return new Promise((resolve, reject) => {
    const data = body ? JSON.stringify(body) : '';
    const r = http.request({ host: '127.0.0.1', port, path: route, method,
                             headers: { 'Content-Type': 'application/json', 'Content-Length': Buffer.byteLength(data) } },
      (res) => { let s = ''; res.on('data', d => { s += d; }); res.on('end', () => resolve({ status: res.statusCode, body: s })); });
    r.on('error', reject); r.end(data);
  });
}
const post = async (port, route, body) => JSON.parse((await req(port, 'POST', route, body)).body);
const get = async (port, route) => JSON.parse((await req(port, 'GET', route)).body);

async function testRoutes(port, repo) {
  console.log('--- C. the real routes (scratch references repo) ---');
  const decks = await get(port, '/api/decks');
  chk(decks.serverApi === 7 && decks.duel && decks.duel.humans.length === 5 && decks.duel.opponents.length === 17,
      '/api/decks offers all five human decks and the duel gauntlet');
  const js = await req(port, 'GET', '/duel.js');
  chk(js.status === 200 && /DuelMode/.test(js.body), '/duel.js is served');
  const relDir = path.join(repo, 'references', 'duel', 'Enchanted_Evening', 'vs-Giants');
  fs.mkdirSync(relDir, { recursive: true });
  const existing = path.join(relDir, 'duel_s5-6_gi4.json');
  fs.writeFileSync(existing, '{"user":"game"}\n');
  const e1 = await get(port, '/api/duel-reference-exists?opponent=Giants&seed=5&gi=4');
  chk(e1.exists === true && e1.seen === true && e1.oppSeed === 6, 'duel-reference-exists: the saved pair, default opp seed');
  const e2 = await get(port, '/api/duel-reference-exists?opponent=Giants&seed=5&oppSeed=6&gi=8');
  chk(e2.exists === false && e2.seen === true, 'duel-reference-exists: same pair, another game index = seen');
  const e3 = await get(port, '/api/duel-reference-exists?opponent=Giants&seed=5&oppSeed=9&gi=4');
  chk(e3.exists === false && e3.seen === false, 'duel-reference-exists: another opp seed = not seen');
  const e4 = await get(port, '/api/duel-reference-exists?opponent=..%2Fx&seed=5&gi=4');
  chk(e4.exists === false && e4.error, 'duel-reference-exists: a non-gauntlet name is refused');
  const mdir = path.join(repo, 'references', 'duel', 'Merfolk', 'vs-Midrange_Burn');
  fs.mkdirSync(mdir, { recursive: true });
  fs.writeFileSync(path.join(mdir, 'duel_s5-6_gi4.json'), '{"user":"merfolk game"}\n');
  const em = await get(port, '/api/duel-reference-exists?deck=Merfolk.cod&opponent=Midrange%20Burn&seed=5&gi=4');
  chk(em.exists === true && em.path.includes('duel/Merfolk/vs-Midrange_Burn/'),
      'duel-reference-exists: selects the human deck reference directory');
  const ms = await post(port, '/api/save-reference', duelP({ deck: 'Merfolk.cod', opponent: 'Midrange Burn', choices: [1, 0] }));
  chk(ms.kind === 'error' && ms.exists && !ms.savedAs && /never overwritten/.test(ms.error),
      'save onto an existing non-EE duel reference is REFUSED');
  chk(fs.readFileSync(path.join(mdir, 'duel_s5-6_gi4.json'), 'utf8') === '{"user":"merfolk game"}\n',
      '... and the non-EE reference is untouched');
  const s1 = await post(port, '/api/save-reference', duelP({ choices: [1, 0] }));
  chk(s1.kind === 'error' && s1.exists && !s1.savedAs && /never overwritten/.test(s1.error),
      'save onto an existing duel reference is REFUSED');
  chk(fs.readFileSync(existing, 'utf8') === '{"user":"game"}\n', '... and the existing file is untouched');
  // /api/step refuses a rewind past a reveal before any engine spawn
  const sp = duelP({ seed: 41 });
  server.duelStepGate(Object.assign({}, sp, { choices: [1, 0, 0] }));
  server.duelRecord(sp, { kind: 'decision', decision: frame(1, 'main_phase') });
  server.duelRecord(sp, { kind: 'decision', decision: frame(2, 'duel_block', { oppTurn: true, log: 1 }) });
  server.duelRecord(sp, { kind: 'decision', decision: frame(3, 'main_phase', { log: 1 }) });
  const r = await post(port, '/api/step', Object.assign({}, sp, { choices: [1] }));
  chk(r.kind === 'error' && r.undoRefused === true, '/api/step: a rewind past the opponent\'s turn is refused');
  const bogus = await post(port, '/api/step', duelP({ opponent: 'Breaching Dragonstorm', seed: 42 }));
  chk(bogus.kind === 'error' && /cannot play|not a duel opponent/.test(bogus.error || ''),
      '/api/step: an unsupported pairing is refused');
}

// ---------------------------------------------------------------------------------------------------------
function binarySupportsDuel() {
  if (!fs.existsSync(server.BIN)) return `no engine binary at ${server.BIN} (the parent builds it; or set MTG_BIN)`;
  const args = server.buildArgs(duelP({ seed: 990100, gameIndex: 0 }), null, null, false);
  const r = spawnSync(server.BIN, args, { cwd: ROOT, encoding: 'utf8', maxBuffer: 64 * 1024 * 1024 });
  const out = (r.stdout || '') + (r.stderr || '');
  if (/unknown (flag|option|argument)/i.test(out) && /duel-opponent/.test(out)) return 'the binary does not accept --duel-opponent';
  if (!/<<<CLAUDE_DECISION>>>/.test(out) || !/"duel"\s*:/.test(out)) {
    return 'the binary does not emit duel frames for --duel-opponent (exit ' + r.status + '): ' + out.slice(0, 200).replace(/\n/g, ' | ');
  }
  return null;
}
function pick(d) {
  if (typeof d.type === 'string' && d.type.indexOf('duel_') === 0) return [0];
  if (d.type === 'bottom') {
    const K = d.bottom_total || 1;
    const set = Array.isArray(d.ai_set) && d.ai_set.length === K ? d.ai_set.slice() : Array.from({ length: K }, (_, i) => i);
    return set.sort((a, b) => b - a);
  }
  const ac = d.ai_choice;
  if (typeof ac === 'number') return [ac];
  if (ac && typeof ac.index === 'number') return [ac.index];
  if (typeof d.heuristic_default === 'number') return [d.heuristic_default];
  // A duel frame has no deep-search hint: passing every main phase leaves EE with no board, so it is never asked
  // to block or exile. Take the plan with the most casts (test/duel_human_e2e.py's policy).
  if (d.type === 'main_phase' && Array.isArray(d.plans) && d.plans.length) {
    let best = 0;
    d.plans.forEach((pl, i) => { if ((pl.casts || []).length > (d.plans[best].casts || []).length) best = i; });
    return [typeof d.plans[best].index === 'number' ? d.plans[best].index : best];
  }
  return [d.type === 'main_phase' ? -1 : 0];
}

async function testEndToEnd(port, repo, origin) {
  console.log('--- D. a scripted duel vs Giants through the real routes ---');
  const why = binarySupportsDuel();
  if (why) { console.log('  SKIP: ' + why); return; }
  // Whether EE is ever ASKED a duel decision depends on the deal, so walk a few seed pairs (the first ones the
  // e2e driver saw asking a block / sweep / FoV) and keep the first that asks one.
  let p = null, result = null, duelFrames = 0, frames = 0, seenTypes = new Set();
  for (const [seed, oppSeed] of [[990101, 990102], [1, 1001], [6, 1006], [29, 1029]]) {
    p = duelP({ seed, oppSeed, gameIndex: 0 });
    result = null; duelFrames = 0; frames = 0; seenTypes = new Set();
    for (let n = 0; n < 3000 && !result; n++) {
      const out = await post(port, '/api/step', p);
      if (out.kind === 'result') { result = out.result; break; }
      if (out.kind !== 'decision') { fail('duel walk: ' + (out.error || out.kind)); return; }
      const d = out.decision;
      frames++; seenTypes.add(d.type);
      if (!d.duel) { fail(`duel walk: frame ${d.decision_index} (${d.type}) has no "duel" key`); return; }
      if (d.type.indexOf('duel_') === 0) {
        duelFrames++;
        if (!(Array.isArray(d.options) && d.options.length && d.options[0].index === 0)) {
          fail(`duel walk: ${d.type} frame ${d.decision_index} has no option 0`); return;
        }
      }
      p.choices = p.choices.concat(pick(d));
    }
    if (!result || duelFrames > 0) break;
  }
  if (VERBOSE) console.log(`  frames ${frames}, types: ${[...seenTypes].join(' ')}`);
  chk(!!result, `the duel finished (${frames} frames)`);
  if (!result) return;
  chk(duelFrames > 0, `at least one duel_* frame appeared (${duelFrames}: ${[...seenTypes].filter(t => t.indexOf('duel_') === 0).join(' ')})`);
  chk(result.duel_result && result.duel_result.kind === 'duel' && Array.isArray(result.duel_result.opponent_log),
      'the result carries duel_result with an opponent_log');

  const s = await post(port, '/api/save-reference', p);
  const rel = path.join('references', 'duel', 'Enchanted_Evening', 'vs-Giants', `duel_s${p.seed}-${p.oppSeed}_gi0.json`);
  chk(s.savedAs && fs.existsSync(path.join(repo, rel)), `the duel saved into the scratch repo (${s.savedAs || s.error})`);
  if (!s.savedAs) { if (s.diverged) s.diverged.slice(0, 5).forEach(x => console.log('    ' + x)); return; }
  chk(s.liveDuelSource === 'server' && s.duelHalfTurnsVerified === result.duel_result.opponent_log.length,
      `audit compared every opponent half-turn against the server's live result (${s.duelHalfTurnsVerified})`);
  const saved = JSON.parse(fs.readFileSync(path.join(repo, rel), 'utf8'));
  chk(saved.kind === 'duel' && saved.format_version === 1 && saved.ee && saved.opponent && saved.engine && saved.session
      && saved.duel && Array.isArray(saved.decisions), 'the file = engine trace + provenance');
  chk(saved.session.seed_seen_before === false && Array.isArray(saved.session.undo_events), 'session: seed not seen, undo log present');
  chk(/^[0-9a-f]{64}$/.test(saved.engine.binary_sha256 || ''), 'engine.binary_sha256 recorded');
  chk(s.backup && s.backup.local === 'ok' && s.backup.autosave_commit && s.backup.pushed === true,
      `reference safety: backup copy + autosave commit + push (${JSON.stringify(s.backup && s.backup.errors)})`);
  chk(!!git(origin, 'rev-parse', `refs/heads/references-autosave:${rel.split(path.sep).join('/')}`),
      'the duel reference is on origin/references-autosave');
  const s2 = await post(port, '/api/save-reference', p);
  chk(s2.kind === 'error' && s2.exists, 'a second save of the same duel is refused (never overwritten)');

  // tamper with the LIVE opponent digests: the audit must refuse (via /api/save, which writes logs/play/)
  const g = server.duelGame(p);
  const keep = JSON.stringify(g.liveResult);
  g.liveResult.opponent_log[0].opp_digest = 'tampered';
  const bad = await post(port, '/api/save', p);
  chk(bad.kind === 'error' && !bad.savedAs && Array.isArray(bad.diverged) && bad.diverged.some(x => /opp_digest/.test(x)),
      'a save whose opponent digests differ from the live game is REFUSED');
  chk(bad.divergedAs && /logs[\\/]play[\\/]diverged/.test(bad.divergedAs) && fs.existsSync(path.join(ROOT, bad.divergedAs)),
      `... and kept under logs/play/diverged/ (${bad.divergedAs})`);
  g.liveResult = JSON.parse(keep);
}

// E. the save + audit round trip of a REAL human duel: the choices test/duel_human_e2e.py found (a block and a
// Wave exile taken), replayed statelessly through /api/step, saved into the scratch repo, and audited.
async function testE2EChoices(port, repo) {
  const file = process.env.DUEL_E2E_CHOICES;
  if (!file) { console.log('--- E. skipped (set DUEL_E2E_CHOICES=<duel_human_e2e.py --out json>) ---'); return; }
  console.log('--- E. save + audit round trip of a scripted human duel (' + file + ') ---');
  const why = binarySupportsDuel();
  if (why) { fail('E: ' + why); return; }
  const e2e = JSON.parse(fs.readFileSync(file, 'utf8'));
  const p = duelP({ opponent: e2e.opp, seed: e2e.ee_seed, oppSeed: e2e.opp_seed, gameIndex: e2e.game_index,
                    choices: e2e.choices.slice() });
  const out = await post(port, '/api/step', p);
  chk(out.kind === 'result', `E: the ${e2e.choices.length} choices replay to a result (${out.kind} ${out.error || ''})`);
  if (out.kind !== 'result') return;
  chk(JSON.stringify(out.result.duel_result) === JSON.stringify(e2e.duel_result),
      'E: the viewer replay ends in the same duel_result as the interactive run');
  const s = await post(port, '/api/save-reference', p);
  const rel = path.join('references', 'duel', 'Enchanted_Evening', 'vs-' + e2e.opp,
                        `duel_s${e2e.ee_seed}-${e2e.opp_seed}_gi${e2e.game_index}.json`);
  chk(s.savedAs && fs.existsSync(path.join(repo, rel)), `E: saved into the scratch repo (${s.savedAs || s.error})`);
  if (!s.savedAs) { if (s.diverged) s.diverged.slice(0, 5).forEach(x => console.log('    ' + x)); return; }
  chk(s.duelHalfTurnsVerified === out.result.duel_result.opponent_log.length,
      `E: the audit verified every opponent half-turn (${s.duelHalfTurnsVerified})`);
  const saved = JSON.parse(fs.readFileSync(path.join(repo, rel), 'utf8'));
  const taken = t => saved.decisions.some(e => e && e.decision && e.decision.type === t && typeof e.chosen === 'number' && e.chosen > 0);
  chk(taken('duel_block'), 'E: the saved file holds a duel_block decision with chosen > 0');
  chk(taken('duel_wave'), 'E: the saved file holds a duel_wave decision with chosen > 0');
}

async function testNonEeEndToEnd(port, repo, origin) {
  if (process.env.DUEL_NON_EE_E2E !== '1') {
    console.log('--- F. skipped (set DUEL_NON_EE_E2E=1 for a real non-EE duel) ---'); return;
  }
  console.log('--- F. Merfolk vs Midrange Burn through the real routes ---');
  const why = binarySupportsDuel();
  if (why) { fail('F: ' + why); return; }
  const p = duelP({ deck: 'Merfolk.cod', opponent: 'Midrange Burn', seed: 990131,
                    oppSeed: 990132, gameIndex: 0, maxTurns: 5 });
  let result = null, frames = 0;
  const started = Date.now();
  for (; frames < 1000 && !result; frames++) {
    let out;
    try { out = await post(port, '/api/step', p); }
    catch (e) {
      fail(`F: /api/step failed at frame ${frames} after ${Date.now() - started} ms: ${e}`);
      return;
    }
    if (out.kind === 'result') { result = out.result; break; }
    if (out.kind !== 'decision') { fail('F: duel walk: ' + (out.error || out.kind)); return; }
    if (!out.decision.duel) { fail(`F: frame ${out.decision.decision_index} has no duel state`); return; }
    p.choices = p.choices.concat(pick(out.decision));
  }
  chk(!!result, `F: the duel finished (${frames} frames)`);
  if (!result) return;
  chk(result.duel_result && result.duel_result.kind === 'duel'
      && result.duel_result.opponent_deck === 'Midrange Burn'
      && Array.isArray(result.duel_result.opponent_log), 'F: the result carries the selected opponent');
  const s = await post(port, '/api/save-reference', p);
  const rel = path.join(...duel.relDirSegments('Merfolk', 'Midrange Burn', null),
                        duel.fileName(p.seed, p.oppSeed, p.gameIndex));
  chk(s.savedAs && fs.existsSync(path.join(repo, rel)), `F: saved into the scratch repo (${s.savedAs || s.error})`);
  if (!s.savedAs) { if (s.diverged) s.diverged.slice(0, 5).forEach(x => console.log('    ' + x)); return; }
  chk(s.liveDuelSource === 'server' && s.duelHalfTurnsVerified === result.duel_result.opponent_log.length,
      `F: every opponent half-turn was audited (${s.duelHalfTurnsVerified})`);
  const saved = JSON.parse(fs.readFileSync(path.join(repo, rel), 'utf8'));
  chk(saved.kind === 'duel' && saved.format_version === 2 && saved.human
      && saved.human.deck === 'Merfolk' && !saved.ee && saved.opponent.deck === 'Midrange Burn'
      && Array.isArray(saved.decisions), 'F: format-2 provenance names both decks');
  chk(s.backup && s.backup.local === 'ok' && s.backup.autosave_commit && s.backup.pushed === true,
      'F: backup copy and autosave push passed');
  chk(!!git(origin, 'rev-parse', `refs/heads/references-autosave:${rel.split(path.sep).join('/')}`),
      'F: the format-2 reference reached origin/references-autosave');
  const again = await post(port, '/api/save-reference', p);
  chk(again.kind === 'error' && again.exists, 'F: a second save is refused');
}

(async () => {
  try {
    testPure();
    testServerPure();
    const { repo, origin } = makeRepo('refs');
    server.setReferenceRepoForTest(repo);
    const srv = server.httpServer;
    await new Promise(r => srv.listen(0, '127.0.0.1', r));
    const port = srv.address().port;
    try {
      await testRoutes(port, repo);
      if (process.env.DUEL_NON_EE_ONLY !== '1') {
        await testEndToEnd(port, repo, origin);
        await testE2EChoices(port, repo);
      }
      await testNonEeEndToEnd(port, repo, origin);
    } finally {
      await new Promise(r => srv.close(r));
      server.setReferenceRepoForTest(ROOT);
    }
  } catch (e) {
    console.log('  SETUP/UNEXPECTED: ' + (e && e.stack || e));
    fails++;
  } finally {
    fs.rmSync(SCRATCH, { recursive: true, force: true });
  }
  console.log(fails ? `viewer duel check: FAIL (${fails})` : 'viewer duel check: PASS');
  process.exit(fails ? 1 : 0);
})();
