'use strict';
// DUEL REPLAY routes for the play server (tools/play/server.js): the engine-vs-engine duel step-through page
// (tools/replay/duel.html), its game list, and the USER's per-step feedback.
// docs/design/duel-references.md, "Duel replay viewer"; tools/replay/README.md, "Duel replays".
//
// * Replays are REGENERABLE engine output (<job>_gi<n>_duel.json, written by RunDuel next to the per-side traces when
//   a trace directory is set). They live on the build volume: <root>/build/scratch/duel/replays/<set>/, each set with
//   an index.json written by scripts/duel_replay.py (override the root with MDT_DUEL_REPLAY_DIR).
// * Feedback is USER-OWNED WORK: references/duel/review/replay_feedback/vs-<Opp slug>/<job>_gi<n>.json. It is
//   APPEND-ONLY (each save adds an entry; nothing is ever removed or rewritten) and every save goes through
//   refsafe.protect (outside-repo backup + references-autosave commit + push), like a saved reference game.
const fs = require('fs');
const path = require('path');
const { spawn } = require('child_process');

const FEEDBACK_FORMAT = 'duel-replay-feedback-1';
const VERDICTS = ['good', 'misplay', 'rules-bug', 'unsure'];

// The gauntlet v2 duel settings (build/scratch/duel/gauntlet_v2/full_manifest.json), for an on-demand replay of a seed
// pair that is not in a pre-generated set. `log` is on: the [duel-*] lines are the replay's "why".
const DUEL_DEFAULTS = {
  budget_ms: 20, race: 'on', respond: 'on', develop: 'on', develop_alt: 'on',
  a_turn_budget_ms: 100, b_turn_budget_ms: 100, log: true,
};
const EE_DECK = 'Enchanted Evening';

function slug(s) { return String(s).replace(/[^A-Za-z0-9]+/g, '_').replace(/^_+|_+$/g, ''); }
function safeName(s) { return String(s).replace(/[^A-Za-z0-9_.-]+/g, '_'); }

function create(ctx) {
  // ctx: { ROOT, refsRepo(), refsafe, resolveBin(), sendJson, readBody }
  const replayRoot = () => path.resolve(process.env.MDT_DUEL_REPLAY_DIR
                                        || path.join(ctx.ROOT, 'build', 'scratch', 'duel', 'replays'));
  const ondemandDir = () => path.join(replayRoot(), 'ondemand');
  const jobs = new Map();   // on-demand generations: key -> { state, started, file, error }

  function inside(root, p) {
    const rel = path.relative(root, p);
    return rel !== '' && !rel.startsWith('..') && !path.isAbsolute(rel);
  }
  function readJson(p) { try { return JSON.parse(fs.readFileSync(p, 'utf8')); } catch (e) { return null; } }

  // Every set's index.json (one directory level below the root), plus the on-demand set.
  function listReplays() {
    const root = replayRoot();
    const out = [];
    let sets = [];
    try { sets = fs.readdirSync(root, { withFileTypes: true }).filter(d => d.isDirectory()).map(d => d.name); }
    catch (e) { return { root, replays: [], error: 'no replay directory ' + root }; }
    for (const set of sets.sort()) {
      const idx = readJson(path.join(root, set, 'index.json'));
      if (!idx || !Array.isArray(idx.replays)) continue;
      for (const r of idx.replays) {
        if (!r.file || !fs.existsSync(path.join(root, set, r.file))) continue;
        out.push(Object.assign({}, r, { set, file: set + '/' + r.file, commit: r.commit || idx.commit || null }));
      }
    }
    const fbRoot = path.join(ctx.refsRepo(), 'references', 'duel', 'review', 'replay_feedback');
    for (const r of out) {
      const fb = readJson(path.join(fbRoot, 'vs-' + slug(r.opp), safeName(r.key) + '.json'));
      r.feedback = fb && Array.isArray(fb.entries) ? fb.entries.length : 0;
    }
    return { root, replays: out };
  }

  function feedbackRel(opp, key) {
    return path.join('references', 'duel', 'review', 'replay_feedback', 'vs-' + slug(opp), safeName(key) + '.json');
  }

  // APPEND one feedback entry (a step verdict and/or note, or the duel's overall note). Never removes anything.
  async function appendFeedback(body) {
    const { opp, key, replay } = body;
    if (!opp || !key) throw new Error('opp and key are required');
    const e = body.entry || {};
    const entry = { ts: new Date().toISOString() };
    if (e.overall) entry.overall = true;
    else {
      if (!Number.isInteger(e.step)) throw new Error('entry.step (integer) is required for a step verdict');
      entry.step = e.step;
      for (const k of ['actor', 'kind', 'round', 'label']) if (e[k] !== undefined) entry[k] = e[k];
    }
    if (e.verdict !== undefined && e.verdict !== null && e.verdict !== '') {
      if (!VERDICTS.includes(e.verdict)) throw new Error('verdict must be one of ' + VERDICTS.join(', '));
      entry.verdict = e.verdict;
    }
    if (typeof e.note === 'string' && e.note.trim()) entry.note = e.note;
    if (!entry.verdict && entry.note === undefined && !entry.overall) throw new Error('nothing to save');
    const rel = feedbackRel(opp, key);
    const abs = path.join(ctx.refsRepo(), rel);
    fs.mkdirSync(path.dirname(abs), { recursive: true });
    let doc = readJson(abs);
    if (fs.existsSync(abs) && !doc) {
      // Never overwrite a file we cannot read: it is the user's work.
      throw new Error(`SAVE REFUSED -- ${rel} exists but is not valid JSON; nothing was written`);
    }
    if (!doc) doc = { format: FEEDBACK_FORMAT, replay: replay || { key, opp }, entries: [] };
    if (!Array.isArray(doc.entries)) throw new Error(`SAVE REFUSED -- ${rel} has no entries list; nothing was written`);
    const before = doc.entries.length;
    doc.entries.push(entry);
    const tmp = abs + '.tmp-' + process.pid;
    fs.writeFileSync(tmp, JSON.stringify(doc, null, 1) + '\n');
    // Append-only check before replacing: every earlier entry is still there, byte for byte.
    const back = readJson(tmp);
    const old = readJson(abs);
    if (!back || back.entries.length !== before + 1
        || (old && JSON.stringify(old.entries) !== JSON.stringify(back.entries.slice(0, before)))) {
      fs.unlinkSync(tmp);
      throw new Error('SAVE REFUSED -- append check failed; nothing was written');
    }
    fs.renameSync(tmp, abs);
    const backup = await ctx.refsafe.protect(ctx.refsRepo(), [rel], {
      message: `autosave: duel replay feedback ${rel.split(path.sep).join('/')}`,
    });
    return { savedAs: rel.split(path.sep).join('/'), entries: doc.entries.length, entry, backup };
  }

  // ON-DEMAND: replay one seed pair (EE = A vs `opp`) with the server's engine, in the small-job lane (1 slot).
  function generate(body) {
    const opp = String(body.opp || '');
    const deckDir = path.join(ctx.ROOT, 'decks', opp);
    const cod = ['.cod', '.txt'].map(x => path.join(deckDir, opp + x)).find(p => fs.existsSync(p));
    if (!opp || !cod || !inside(path.join(ctx.ROOT, 'decks'), deckDir)) throw new Error('unknown opponent deck ' + opp);
    const ee = ['.cod', '.txt'].map(x => path.join(ctx.ROOT, 'decks', EE_DECK, EE_DECK + x)).find(p => fs.existsSync(p));
    const int = (v, name) => { const n = parseInt(v, 10); if (!Number.isFinite(n) || n < 0) throw new Error('bad ' + name); return n; };
    const seed = int(body.seed, 'seed'), oppSeed = int(body.oppSeed, 'oppSeed');
    const gi = int(body.gameIndex ?? 0, 'gameIndex'), oppGi = int(body.oppGameIndex ?? 0, 'oppGameIndex');
    const name = `OD__${slug(opp).toLowerCase()}__s${seed}-${oppSeed}`;
    const key = `${name}_gi${gi}`;
    const prev = jobs.get(key);
    if (prev && prev.state === 'running') return { key, state: 'running', started: prev.started };
    const dir = ondemandDir();
    const work = path.join(dir, 'work', key);
    fs.mkdirSync(work, { recursive: true });
    const rel = (p) => path.relative(ctx.ROOT, p).split(path.sep).join('/');
    const prof = (d, n) => { const p = path.join(d, n + '.profile.json'); return fs.existsSync(p) ? rel(p) : undefined; };
    const job = {
      name, deck: rel(ee), profile: prof(path.dirname(ee), EE_DECK), games: 1, seed, game_index: gi, max_turns: 15,
      duel: Object.assign({ deck: rel(cod), profile: prof(deckDir, opp), seed: oppSeed, game_index: oppGi }, DUEL_DEFAULTS),
    };
    fs.writeFileSync(path.join(work, 'manifest.json'), JSON.stringify({ jobs: [job] }, null, 1));
    const bin = ctx.resolveBin();
    const lane = path.join(ctx.ROOT, 'scripts', 'box_lane.sh');
    const args = ['--batch', path.join(work, 'manifest.json'), '--threads', '1', '--cards-json',
                  path.join(ctx.ROOT, 'src', 'cards', 'data', 'cards.json'), '--game-trace-dir', work,
                  '--game-log-dir', work];
    const useLane = fs.existsSync(lane) && process.platform !== 'win32';
    const cmd = useLane ? 'bash' : bin;
    const argv = useLane ? [lane, '--slots', '1', '--', bin, ...args] : args;
    const err = fs.openSync(path.join(work, 'batch.err'), 'w');
    const child = spawn(cmd, argv, { cwd: ctx.ROOT, stdio: ['ignore', 'ignore', err] });
    const rec = { state: 'running', started: new Date().toISOString(), key };
    jobs.set(key, rec);
    child.on('exit', (code) => {
      fs.closeSync(err);
      const out = path.join(work, `${name}_gi${gi}_duel.json`);
      if (code !== 0 || !fs.existsSync(out)) { rec.state = 'failed'; rec.error = `engine exit ${code}`; return; }
      try { indexOndemand(out, { opp, key, seed, oppSeed, gi, oppGi }); rec.state = 'done'; }
      catch (e) { rec.state = 'failed'; rec.error = e.message; }
    });
    return { key, state: 'running', started: rec.started };
  }

  function indexOndemand(out, m) {
    const dir = ondemandDir();
    const d = readJson(out);
    if (!d) throw new Error('unreadable replay ' + out);
    const idxPath = path.join(dir, 'index.json');
    const idx = readJson(idxPath) || { set: 'ondemand', replays: [] };
    idx.replays = idx.replays.filter(r => r.key !== m.key);
    idx.replays.push({
      key: m.key, job: d.job, gi: d.gi, opp: m.opp, ee: EE_DECK, file: path.relative(dir, out).split(path.sep).join('/'),
      seed: m.seed, oppSeed: m.oppSeed, gameIndex: m.gi, oppGameIndex: m.oppGi,
      winner: d.result && d.result.winner, round: d.result && d.result.round, steps: (d.steps || []).length,
      binary: ctx.resolveBin(), generated: new Date().toISOString(),
    });
    fs.writeFileSync(idxPath, JSON.stringify(idx, null, 1));
  }

  function sendFile(res, abs, type) {
    const data = fs.readFileSync(abs);
    res.writeHead(200, { 'Content-Type': type, 'Cache-Control': 'no-store', 'Content-Length': data.length });
    res.end(data);
  }

  // Returns true when the request was one of these routes.
  async function handle(req, res, url) {
    const p = url.pathname;
    if (req.method === 'GET' && (p === '/duel-replay' || p === '/duel-replay.html')) {
      sendFile(res, path.join(ctx.ROOT, 'tools', 'replay', 'duel.html'), 'text/html; charset=utf-8');
      return true;
    }
    if (req.method === 'GET' && p === '/api/duel-replays') {
      ctx.sendJson(res, 200, Object.assign(listReplays(), { verdicts: VERDICTS }));
      return true;
    }
    if (req.method === 'GET' && p === '/api/duel-replay') {
      const root = replayRoot();
      const abs = path.resolve(root, String(url.searchParams.get('file') || ''));
      if (!inside(root, abs) || !abs.endsWith('_duel.json') || !fs.existsSync(abs)) {
        ctx.sendJson(res, 404, { error: 'no such replay' });
        return true;
      }
      sendFile(res, abs, 'application/json');
      return true;
    }
    if (req.method === 'GET' && p === '/api/duel-replay-feedback') {
      const opp = url.searchParams.get('opp'), key = url.searchParams.get('key');
      if (!opp || !key) { ctx.sendJson(res, 400, { error: 'opp and key are required' }); return true; }
      const rel = feedbackRel(opp, key);
      ctx.sendJson(res, 200, { file: rel.split(path.sep).join('/'), doc: readJson(path.join(ctx.refsRepo(), rel)) });
      return true;
    }
    if (req.method === 'POST' && p === '/api/duel-replay-feedback') {
      try { ctx.sendJson(res, 200, await appendFeedback(await ctx.readBody(req))); }
      catch (e) { ctx.sendJson(res, 400, { error: e.message }); }
      return true;
    }
    if (req.method === 'POST' && p === '/api/duel-replay-generate') {
      try { ctx.sendJson(res, 200, generate(await ctx.readBody(req))); }
      catch (e) { ctx.sendJson(res, 400, { error: e.message }); }
      return true;
    }
    if (req.method === 'GET' && p === '/api/duel-replay-generate') {
      const k = url.searchParams.get('key');
      const j = jobs.get(k);
      ctx.sendJson(res, 200, j ? j : { key: k, state: 'unknown' });
      return true;
    }
    return false;
  }

  return { handle, listReplays, appendFeedback, generate, feedbackRel, replayRoot, VERDICTS };
}

module.exports = { create, FEEDBACK_FORMAT, VERDICTS, DUEL_DEFAULTS, slug, safeName };
