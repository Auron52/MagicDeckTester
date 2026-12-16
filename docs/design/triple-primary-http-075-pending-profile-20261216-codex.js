// PREPARED: real isolated PRIMARY HTTP check of075 pending-profile manual mode. No reference publication.
'use strict';
const assert = require('assert/strict');
const fs = require('fs');
const path = require('path');
const crypto = require('crypto');
const { execFileSync } = require('child_process');
const args = process.argv.slice(2);
const arg = key => (args.find(a => a.startsWith(`--${key}=`)) || '').slice(key.length + 3);
if (!args.includes('--run')) {
  console.log('PREPARED_NOT_RUN: --run --pid=NODE_PID --start=PROC_START --seed=N --out=FRESH_BUILD_DIR');
  process.exit(0);
}
const P = '/workspaces/MagicDeckTester';
const SOURCE = '07517454902c77932a6e17e1bad31b72e413ded3';
const W = P + '/.claude/worktrees/triple-native-spectacle-fix-20261216-codex';
const IMAGE = P + '/build/scratch/claude-orchard/current-recovery-20261216/plan-owned-build-07517454902c-spectacle-main2-contract/pgo/mtg';
const port = Number(arg('port')); assert(Number.isSafeInteger(port) && port > 8081 && port < 65536);
const PRIMARY_SOURCE = '6b63bd916d387fd7efb42ac3a848d19021efab8b';
const pid = Number(arg('pid')), start = arg('start'), seed = Number(arg('seed'));
assert(Number.isSafeInteger(pid) && pid > 1 && start);
assert(Number.isSafeInteger(seed) && seed > 0);
const out = path.resolve(arg('out'));
assert(out.startsWith(`${P}/build/`) && !fs.existsSync(out));
const git = (...a) => execFileSync('git', a, { cwd: P, encoding: 'utf8' }).trim();
const sha = p => crypto.createHash('sha256').update(fs.readFileSync(p)).digest('hex');
const identity = () => {
  const stat = fs.readFileSync(`/proc/${pid}/stat`, 'utf8').split(') ')[1].split(' ');
  assert.equal(stat[19], start);
  assert.notEqual(stat[0], 'Z');
  assert.equal(fs.realpathSync(`/proc/${pid}/cwd`), P);
  assert(fs.readFileSync(`/proc/${pid}/cmdline`, 'utf8').includes('tools/play/server.js'));
};
identity();
assert.equal(git('rev-parse', 'HEAD:src'), PRIMARY_SOURCE);
assert.equal(execFileSync('git', ['rev-parse','HEAD:src'], {cwd:W,encoding:'utf8'}).trim(), SOURCE);
assert.equal(execFileSync('git', ['status','--porcelain','--','src'], {cwd:W,encoding:'utf8'}).trim(), '');
assert.equal(git('status', '--porcelain', '--', 'src', 'tools/play', 'decks', 'references'), '');
const pins = Object.fromEntries([
  'build/Release/mtg', 'tools/play/server.js', 'tools/play/linebuild.js',
  'decks/Triple Triad/Triple Triad.cod',
  'build.lock', 'run4.pid',
].map(p => [p, sha(path.join(P, p))]));
assert.equal(pins['build/Release/mtg'], 'ae7688ef18f3c1d31bde32c19192a4c4151531194a76c3f2952e58e9de839b5e');
assert.equal(pins['decks/Triple Triad/Triple Triad.cod'], 'b395ecaa7fc1b40ec3168136025d20a9baedb1ac31085b021a0d091b013619a7');
assert.equal(sha(IMAGE), '3b14a5562cc41fd195080c34b1e0dbff275fe5b9d4efdecd22e099091e146223');
const env = Object.fromEntries(fs.readFileSync(`/proc/${pid}/environ`, 'utf8').split('\0').filter(Boolean).map(s=>{ const i=s.indexOf('='); return [s.slice(0,i),s.slice(i+1)]; }));
assert.equal(env.MTG_BIN, IMAGE); assert.equal(env.PLAY_HOST, '127.0.0.1');
assert.equal(env.PORT, String(port)); assert.equal(env.PLAY_AUTO_BENCH, '0');
assert.equal(env.PLAY_PIN_BIN, '0');
const LB = require(path.join(P, 'tools/play/linebuild.js'));
fs.mkdirSync(out);
const receipt = { started: new Date().toISOString(), pid, start, seed, source: SOURCE,
  primaryHead: git('rev-parse', 'HEAD'), primarySource:PRIMARY_SOURCE, image:IMAGE, port, profilePending:true, pins, stage: 'RUNNING_REAL_PRIMARY_HTTP',
  publishesReferences: false, requests: 0, types: {}, selectedPriority: [], validations: [] };
const save = () => fs.writeFileSync(path.join(out, 'receipt.json'), JSON.stringify(receipt, null, 2) + '\n');
save();
const allowed = new Set(['/api/decks', '/api/step', '/api/validate']);
async function request(route, payload) {
  assert(allowed.has(route)); identity();
  const n = receipt.requests++;
  const begin = Date.now();
  const response = await fetch(`http://127.0.0.1:${port}${route}`, payload === undefined ? {} :
    { method: 'POST', headers: { 'content-type': 'application/json' }, body: JSON.stringify(payload) });
  const text = await response.text();
  fs.writeFileSync(path.join(out, `${String(n).padStart(5, '0')}.json`),
    JSON.stringify({ route, payload, status: response.status, elapsedMs: Date.now() - begin, raw: text }, null, 2) + '\n');
  assert.equal(response.status, 200);
  const value = JSON.parse(text);
  assert.notEqual(value.kind, 'error', JSON.stringify(value));
  save();
  return value;
}
async function main() {
  const decks = await request('/api/decks');
  assert(decks.binExists);
  const triple = decks.decks.find(d => d.name === 'Triple Triad' && !d.version);
  assert(triple && !triple.hasProfile, 'This probe requires the existing pending-profile manual mode');
  assert(decks.referenceSafety && !decks.referenceSafety.startup?.error);
  assert(!decks.referenceSafety.backupDirWarning);
  receipt.deckListing = triple;
  const p = { deck: triple.deck, seed, gameIndex: 0, maxTurns: 8, depth: 0, choices: [] };
  let validated = false, maxTurn = 0;
  const usedUpkeepSpells = new Set();
  const manualBanked = new Set();
  async function chooseManualLine(d, segment) {
    const line = LB.validationLine(segment);
    const v = await request('/api/validate', { ...p, line });
    assert.equal(v.kind, 'validation');
    assert(['accept', 'choose'].includes(v.verdict), JSON.stringify(v));
    const index = v.verdict === 'accept' ? v.plan_index : v.variants[0].plan_index;
    assert(Number.isInteger(index) && v.matched_plans?.some(plan => plan.index === index));
    if (LB.sequencePinned(segment)) {
      p.castOrder = { ...(p.castOrder || {}), [d.main_ordinal]: ['**', ...LB.sequenceTokens(segment)] };
    }
    receipt.validations.push({ line, pick:index, verdict:v.verdict, turn:d.turn, manual:true,
      mainOrdinal:d.main_ordinal, castOrder:p.castOrder });
    return index;
  }
  for (;;) {
    const response = await request('/api/step', p);
    if (response.kind === 'result') { receipt.result = response.result; break; }
    assert.equal(response.kind, 'decision');
    const d = response.decision;
    assert(d && d.type);
    assert(!d.dropped_casts?.length, JSON.stringify(d.dropped_casts));
    maxTurn = Math.max(maxTurn, d.turn || 0);
    receipt.types[d.type] = (receipt.types[d.type] || 0) + 1;
    let pick = d.heuristic_default ?? 0;
    if (d.type === 'mulligan') pick = 1;
    else if (d.type === 'main_phase') {
      const land = (d.me.hand || []).find(c => c.kind === 'land' && !c.is_staged);
      const board = d.me.battlefield || [];
      const triad = d.me.hand.find(c => c.name === 'Triple Triad');
      const garden = board.find(c => c.name === "Jetmir's Garden" && !c.tapped);
      const untapper = board.find(c => c.name === 'Arbor Elf' && !c.tapped &&
        !manualBanked.has(`${d.turn}:${c.num}`));
      if (args.includes('--manual-triad') && d.phase === 'pre_main' && d.turn >= 4 &&
          triad && !board.some(c => c.name === 'Triple Triad') &&
          board.filter(c => c.is_land).length >= 4 && garden && untapper) {
        // Use separate committed segments for repeated taps of one physical land,
        // matching the viewer's tap/activate/re-prompt flow. Humans choose red.
        pick = await chooseManualLine(d, [
          {kind:'pretap',name:garden.name,num:garden.num,color:'R'},
          {kind:'activate',name:untapper.name,srcNum:untapper.num,target:garden.num},
        ]);
        manualBanked.add(`${d.turn}:${untapper.num}`);
      } else if (args.includes('--manual-triad') && d.phase === 'pre_main' && triad &&
          [...manualBanked].filter(k => k.startsWith(`${d.turn}:`)).length >= 2 &&
          !board.some(c => c.name === 'Triple Triad')) {
        pick = await chooseManualLine(d, [{kind:'cast',name:triad.name,castCardNumber:triad.num}]);
      } else if (!validated && land && d.me.land_drops_left > 0) {
        const queued = LB.queueCard(d, [], land.name, 'land');
        assert.equal(queued.length, 1);
        const line = LB.encodeLine(queued);
        const validation = await request('/api/validate', { ...p, line });
        assert.equal(validation.kind, 'validation');
        assert(['accept', 'choose'].includes(validation.verdict), JSON.stringify(validation));
        pick = validation.verdict === 'accept' ? validation.plan_index : validation.variants[0].plan_index;
        assert(Number.isInteger(pick) && pick >= 0);
        assert(validation.matched_plans?.some(plan => plan.index === pick));
        receipt.validations.push({ line, pick, verdict: validation.verdict, turn: d.turn });
        validated = true;
      } else {
        // The menu is explicitly enumerated_proposals, not a legality promise.
        // Known-drop entries are retained for human line editing. Picking index0
        // blindly selected a proposal already declaring Triple Triad unpayable.
        const available = (d.plans || []).filter(plan =>
          plan.declared_order_payability !== 'known_drops' && !plan.drops?.length);
        const plan = available.find(plan => (plan.actions || []).some(a =>
          a.card === 'Triple Triad' && !a.activate)) || available[0];
        assert(plan, 'No non-dropping proposal in displayed slice; inspect before extending driver');
        receipt.skippedKnownDrops = (receipt.skippedKnownDrops || 0) +
          (d.plans || []).filter(plan => plan.declared_order_payability === 'known_drops').length;
        pick = plan.index;
      }
    } else if (d.type === 'sac_tutor') {
      // Match commitSacTutorBatch: one 0/1 flag per candidate, one request.
      // This is not one scalar prompt per creature. Select actual creature
      // targets to exercise Congregation's following top-order decision.
      const candidates = d.candidates || [];
      assert(candidates.length && Number.isInteger(d.max_puts));
      const selected = candidates.filter(c => /Emrakul|Kozilek|Ulamog/.test(c.name))
        .slice(0, d.max_puts);
      if (!selected.length) selected.push(...candidates.slice(0, d.max_puts));
      const indices = new Set(selected.map(c => c.index));
      const flags = candidates.map(c => indices.has(c.index) ? 1 : 0);
      p.choices.push(...flags);
      receipt.choices = p.choices;
      receipt.maxTurn = maxTurn;
      receipt.sacTutorSelections = [...(receipt.sacTutorSelections || []),
        { turn: d.turn, source: d.source, selected: selected.map(c => c.name), flags }];
      save();
      continue;
    } else if (d.type === 'upkeep_priority') {
      // Optionally exercise a real tutor response once per physical card and turn.
      const spell = args.includes('--tutor-upkeep') && (d.options || []).find(o =>
        o.kind === 'spell' && !usedUpkeepSpells.has(`${d.turn_seq ?? d.turn}:${o.cast_card_number}`));
      if (spell) {
        assert(spell.cast_card_number > 0);
        usedUpkeepSpells.add(`${d.turn_seq ?? d.turn}:${spell.cast_card_number}`);
        pick = spell.index;
      }
      const option = (d.options || []).find(o => o.index === pick);
      assert(option, 'Priority pick must name an actual current menu option');
      receipt.selectedPriority.push({ turn: d.turn, ...option });
    } else if (['firebreathe', 'storage_hold', 'jitte', 'divide'].includes(d.type)) {
      throw new Error(`Unexpected side-channel/multi-int type ${d.type}: inspect raw frame before extending driver`);
    }
    assert(Number.isInteger(pick));
    p.choices.push(pick);
    receipt.choices = p.choices;
    receipt.maxTurn = maxTurn;
    save();
  }
  assert(validated && maxTurn >= 2 && receipt.types.upkeep_priority > 0);
  for (const [file, digest] of Object.entries(pins)) assert.equal(sha(path.join(P, file)), digest, file);
  assert.equal(git('status', '--porcelain', '--', 'references'), '');
  assert.equal(sha(IMAGE), '3b14a5562cc41fd195080c34b1e0dbff275fe5b9d4efdecd22e099091e146223');
  assert.equal(git('rev-parse','HEAD:src'),PRIMARY_SOURCE);
  receipt.stage = 'COMPLETE_CANDIDATE_HTTP_PENDING_PROFILE_REQUIRES_COVERAGE_REVIEW';
  receipt.finished = new Date().toISOString();
  save();
  console.log(JSON.stringify(receipt));
}
main().catch(error => {
  receipt.stage = 'FAILED_PRESERVED_NO_RETRY'; receipt.error = String(error.stack || error); save();
  console.error(receipt.error); process.exitCode = 1;
});
