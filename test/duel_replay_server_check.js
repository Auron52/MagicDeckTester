#!/usr/bin/env node
'use strict';
// Headless check of the play server's duel replay routes (tools/play/duel_replay.js), on the REAL http server
// (require()d, so the refsafe gate never applies and nothing is served to a browser) with a scratch replay root and a
// scratch references repo. usage: node test/duel_replay_server_check.js [<real trace dir with a _duel.json>]
// Checks: the page and list routes; replay fetch incl. path traversal refusal; feedback is APPEND-ONLY (two saves on
// one step keep both entries, in order), bad verdicts are refused, an unreadable feedback file is never overwritten.
const fs = require('fs');
const os = require('os');
const path = require('path');
const http = require('http');
const { execFileSync } = require('child_process');

const ROOT = path.resolve(__dirname, '..');
const scratchBase = path.join(ROOT, 'build', 'scratch');
fs.mkdirSync(scratchBase, { recursive: true });
const S = fs.mkdtempSync(path.join(scratchBase, 'duel_replay_server_check-'));
process.env.MDT_DUEL_REPLAY_DIR = path.join(S, 'replays');
process.env.MDT_REFERENCE_BACKUP_DIR = path.join(S, 'backups');
const refs = path.join(S, 'refs');
fs.mkdirSync(refs, { recursive: true });
execFileSync('git', ['init', '-q', refs]);
execFileSync('git', ['-C', refs, '-c', 'user.name=t', '-c', 'user.email=t@t', 'commit', '-q', '--allow-empty', '-m', 'init']);

// A replay: the real one given on the command line, else a minimal synthetic one.
const set = path.join(process.env.MDT_DUEL_REPLAY_DIR, 'set1', 'trace');
fs.mkdirSync(set, { recursive: true });
const realDir = process.argv[2];
let file = null;
if (realDir) {
  file = fs.readdirSync(realDir).find(f => f.endsWith('_duel.json'));
  fs.copyFileSync(path.join(realDir, file), path.join(set, file));
} else {
  file = 'T__x__e000_g00_gi0_duel.json';
  const b = { life: 20, battlefield: [], hand: [], graveyard: [], exile: [], library: 53 };
  fs.writeFileSync(path.join(set, file), JSON.stringify({ format: 'duel-replay-1', job: 'T__x__e000_g00', gi: 0,
    sides: { A: { seed: 1, gameIndex: 0, digest: '0' }, B: { seed: 2, gameIndex: 0, digest: '0' } },
    result: { winner: 'A', round: 1 },
    steps: [{ seq: 0, round: 1, actor: 'A', kind: 'TURN', boards: { A: b, B: b } },
            { seq: 1, round: 1, actor: 'A', kind: 'GAME_OVER', action: { winner: 'A' }, boards: { A: b, B: b } }] }));
}
const d = JSON.parse(fs.readFileSync(path.join(set, file), 'utf8'));
fs.writeFileSync(path.join(process.env.MDT_DUEL_REPLAY_DIR, 'set1', 'index.json'), JSON.stringify({ set: 'set1',
  commit: 'test', replays: [{ key: `${d.job}_gi${d.gi}`, job: d.job, gi: d.gi, opp: 'Test Opp', ee: 'Enchanted Evening',
  file: 'trace/' + file, seed: d.sides.A.seed, oppSeed: d.sides.B.seed, winner: d.result.winner, round: d.result.round }] }));

const srv = require(path.join(ROOT, 'tools', 'play', 'server.js'));
srv.setReferenceRepoForTest(refs);
let fails = 0;
function ok(c, msg) { console.log((c ? 'ok   ' : 'FAIL ') + msg); if (!c) fails++; }
function req(method, p, body) {
  return new Promise((resolve, reject) => {
    const port = srv.httpServer.address().port;
    const data = body ? JSON.stringify(body) : null;
    const r = http.request({ host: '127.0.0.1', port, path: p, method,
      headers: data ? { 'Content-Type': 'application/json', 'Content-Length': Buffer.byteLength(data) } : {} }, (res) => {
      let s = ''; res.on('data', c => s += c); res.on('end', () => resolve({ code: res.statusCode, body: s }));
    });
    r.on('error', reject); if (data) r.write(data); r.end();
  });
}

srv.httpServer.listen(0, '127.0.0.1', async () => {
  try {
    const page = await req('GET', '/duel-replay');
    ok(page.code === 200 && page.body.includes('Duel Replay') && page.body.includes('id="speed"'), 'GET /duel-replay serves the page (speed control present)');
    const list = JSON.parse((await req('GET', '/api/duel-replays')).body);
    ok(list.replays.length === 1 && list.replays[0].file === 'set1/trace/' + file && list.replays[0].feedback === 0, 'list: one replay, no feedback yet');
    const rep = await req('GET', '/api/duel-replay?file=' + encodeURIComponent('set1/trace/' + file));
    ok(rep.code === 200 && JSON.parse(rep.body).steps.length === d.steps.length, 'replay fetch');
    const trav = await req('GET', '/api/duel-replay?file=' + encodeURIComponent('../../../etc/passwd'));
    ok(trav.code === 404, 'path traversal refused');
    const key = `${d.job}_gi${d.gi}`;
    const e1 = await req('POST', '/api/duel-replay-feedback', { opp: 'Test Opp', key, replay: { key },
      entry: { step: 1, actor: 'A', kind: d.steps[1].kind, verdict: 'misplay', note: 'first' } });
    const e2 = await req('POST', '/api/duel-replay-feedback', { opp: 'Test Opp', key,
      entry: { step: 1, actor: 'A', verdict: 'good', note: 'changed my mind' } });
    const e3 = await req('POST', '/api/duel-replay-feedback', { opp: 'Test Opp', key, entry: { overall: true, note: 'overall' } });
    ok(e1.code === 200 && e2.code === 200 && e3.code === 200, 'three feedback saves accepted');
    const rel = JSON.parse(e1.body).savedAs;
    ok(rel === `references/duel/review/replay_feedback/vs-Test_Opp/${key}.json`, 'feedback path ' + rel);
    const doc = JSON.parse(fs.readFileSync(path.join(refs, rel), 'utf8'));
    ok(doc.entries.length === 3 && doc.entries[0].note === 'first' && doc.entries[1].verdict === 'good'
       && doc.entries[2].overall === true, 'append-only: all three entries kept, in order');
    const b = JSON.parse(e1.body).backup;
    ok(b && b.autosave_commit && b.localPaths.length === 1, 'protected: outside-repo backup + autosave commit');
    const bad = await req('POST', '/api/duel-replay-feedback', { opp: 'Test Opp', key, entry: { step: 1, verdict: 'great' } });
    ok(bad.code === 400, 'unknown verdict refused');
    const g = JSON.parse((await req('GET', `/api/duel-replay-feedback?opp=${encodeURIComponent('Test Opp')}&key=${key}`)).body);
    ok(g.doc && g.doc.entries.length === 3, 'feedback read back');
    const list2 = JSON.parse((await req('GET', '/api/duel-replays')).body);
    ok(list2.replays[0].feedback === 3, 'list counts the feedback');
    fs.writeFileSync(path.join(refs, rel), 'not json');
    const e4 = await req('POST', '/api/duel-replay-feedback', { opp: 'Test Opp', key, entry: { step: 0, note: 'x' } });
    ok(e4.code === 400 && fs.readFileSync(path.join(refs, rel), 'utf8') === 'not json', 'an unreadable feedback file is never overwritten');
  } catch (e) { ok(false, 'exception ' + (e.stack || e)); }
  srv.httpServer.close();
  fs.rmSync(S, { recursive: true, force: true });
  console.log(fails ? `${fails} FAILED` : 'all duel replay server checks passed');
  process.exit(fails ? 1 : 0);
});
