// Real PRIMARY HTTP walk. No server import, synthetic state, or reference publication.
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
const SOURCE = '6b63bd916d387fd7efb42ac3a848d19021efab8b';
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
assert.equal(git('rev-parse', 'HEAD:src'), SOURCE);
assert.equal(git('status', '--porcelain', '--', 'src', 'tools/play', 'decks', 'references'), '');
const pins = Object.fromEntries([
  'build/Release/mtg', 'tools/play/server.js', 'tools/play/linebuild.js',
  'decks/Triple Triad/Triple Triad.cod', 'decks/Triple Triad/Triple Triad.profile.json',
  'build.lock', 'run4.pid',
].map(p => [p, sha(path.join(P, p))]));
assert.equal(pins['build/Release/mtg'], 'ae7688ef18f3c1d31bde32c19192a4c4151531194a76c3f2952e58e9de839b5e');
assert.equal(pins['decks/Triple Triad/Triple Triad.cod'], 'b395ecaa7fc1b40ec3168136025d20a9baedb1ac31085b021a0d091b013619a7');
const LB = require(path.join(P, 'tools/play/linebuild.js'));
fs.mkdirSync(out);
const receipt = { started: new Date().toISOString(), pid, start, seed, source: SOURCE,
  primaryHead: git('rev-parse', 'HEAD'), pins, stage: 'RUNNING_REAL_PRIMARY_HTTP',
  publishesReferences: false, requests: 0, types: {}, selectedPriority: [], validations: [] };
const save = () => fs.writeFileSync(path.join(out, 'receipt.json'), JSON.stringify(receipt, null, 2) + '\n');
save();
const allowed = new Set(['/api/decks', '/api/step', '/api/validate', '/api/save']);
async function request(route, payload) {
  assert(allowed.has(route)); identity();
  const n = receipt.requests++;
  const begin = Date.now();
  const response = await fetch(`http://127.0.0.1:8081${route}`, payload === undefined ? {} :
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
  assert(triple && triple.hasProfile && triple.tier !== 'unplayable');
  assert(decks.referenceSafety && !decks.referenceSafety.startup?.error);
  assert(!decks.referenceSafety.backupDirWarning);
  receipt.deckListing = triple;
  const p = { deck: triple.deck, seed, gameIndex: 0, maxTurns: 8, depth: 0, choices: [] };
  let validated = false, maxTurn = 0;
  const usedUpkeepSpells = new Set();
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
      if (!validated && land && d.me.land_drops_left > 0) {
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
        const plan = (d.plans || []).find(plan => plan.index === 0);
        assert(plan, 'AI proposal index0 missing; do not confuse array position with plan index');
        pick = plan.index;
      }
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
  const saved = await request('/api/save', p);
  assert(saved.savedAs?.startsWith('logs/play/'));
  assert(saved.verified > 0 && saved.unverified === 0);
  for (const [file, digest] of Object.entries(pins)) assert.equal(sha(path.join(P, file)), digest, file);
  assert.equal(git('status', '--porcelain', '--', 'references'), '');
  receipt.savedTrace = saved;
  receipt.stage = 'COMPLETE_REAL_PRIMARY_HTTP_REQUIRES_COVERAGE_REVIEW';
  receipt.finished = new Date().toISOString();
  save();
  console.log(JSON.stringify(receipt));
}
main().catch(error => {
  receipt.stage = 'FAILED_PRESERVED_NO_RETRY'; receipt.error = String(error.stack || error); save();
  console.error(receipt.error); process.exitCode = 1;
});
