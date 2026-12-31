#!/usr/bin/env node
// Viewer VALIDATE-LINE regression check (engine CheckLine layer).
// ============================================================================
// The two existing viewer checks have a blind spot: neither exercises `--validate-line`
// (TurnSolver::CheckLine). viewer_protocol_check.py feeds chosen plan INDICES; the
// linebuild check drives linebuild.js and asserts reconstruction — but nobody validates
// the reconstructed line against the engine. So a CheckLine regression (e.g. the payability
// accept-gate wrongly rejecting a payable line, or the affordability sim false-flagging a
// flexible mana source like Lotus Bloom as unpayable) would pass both checks silently.
//
// This check closes that gap. References under references/<deck>/ are CLEAN accepted games
// (no rejects), so EVERY main-phase line in them was accepted at play time. For each such
// line we rebuild it exactly as the GUI would (linebuild.js queueCard + encodeLine), replay
// the deterministic choices prefix, and run `--validate-line`. The verdict MUST be
// accept / choose (or unsupported for an X/tutor line the v1 checker declines) — an
// `illegal` or `legal_not_enumerated` verdict on a line the user actually played is a
// CheckLine regression (a payable/enumerated line now judged unpayable/unenumerated).
//
// v1 CheckLine has KNOWN limitations (X / tutor / alt-cost lines it declines, and a few refs whose
// deterministic choices prefix lands the validator on a sub-decision -> NO_VALIDATION_BLOCK). Those
// are not regressions, so this check is BASELINE-GATED: test/viewer_validate_baseline.txt records the
// known-fail signatures (deck/file | turn/phase | encoded line), and the check fails ONLY on a fail
// whose signature is NOT in the baseline -- a genuine CheckLine regression. Regenerate the baseline
// with --update-baseline after an intended CheckLine change (inspect the diff first).
//
// ALIGNMENT (fixed 2026-08-08 -- this was the old "positional --choices replay" caveat): the
// prefix for each line is no longer the recording's raw indices. It comes from
// viewer_protocol_check.py --emit-resolved, which walks the reference against the CURRENT engine
// and hands back the content-resolved pick stream plus each recorded main-phase frame's offset
// into it (see resolveAlignment). That makes this check immune to added human-play breakpoints --
// MTG_PLAY_SEGMENT_ALWAYS's intra-phase re-prompt shifted every later choice by one and produced
// ~290 bogus `illegal` / NO_VALIDATION_BLOCK verdicts before this.
//
// The two checks therefore share ONE alignment implementation. Keep it that way: the divergence
// between them is precisely how this check sat at 141 stale failures unnoticed
// (docs/design/viewer-validate-stream-alignment.md).
//
// SECOND AXIS, not baseline-gated (2026-09-11): every accept/choose must carry `matched_plans` for
// every plan it can COMMIT — the accept's own plan, and each `choose` variant's. That is the only
// source the viewer has for a plan past the display cap (`decision.plans` is a ranked top slice),
// and without it the client cannot compare the queued entries against the plan's actions, emits no
// `*` full-order pin, and the human's declared sequence reverts to enumerator order
// (docs/design/viewer-pass-guard.md). A missing key is never a v1 CheckLine limitation, so it fails
// the run outright rather than joining the baseline.
//
// Usage:  node test/viewer_validate_check.js [--update-baseline] [deckFilter ...]
'use strict';
const fs = require('fs');
const path = require('path');
const { execFileSync } = require('child_process');

const ROOT = path.resolve(__dirname, '..');
const LB = require(path.join(ROOT, 'tools', 'play', 'linebuild.js'));
const REFROOT = path.join(ROOT, 'references');
const DECKS = path.join(ROOT, 'decks');
const CARDS = path.join(ROOT, 'src', 'cards', 'data', 'cards.json');
// Probe BOTH names so this check runs on Windows too: build/Release/mtg on Linux/macOS,
// build/Release/mtg.exe on Windows/MSVC (same two-candidate probe as tools/play/server.js
// and test/lib/harness.sh).
const BIN = process.env.MTG_BIN
  || ['mtg', 'mtg.exe'].map(n => path.join(ROOT, 'build', 'Release', n)).find(p => fs.existsSync(p))
  || path.join(ROOT, 'build', 'Release', process.platform === 'win32' ? 'mtg.exe' : 'mtg');
const BASELINE = path.join(__dirname, 'viewer_validate_baseline.txt');
const args = process.argv.slice(2);
const UPDATE = args.includes('--update-baseline');
const FILTER = args.filter(a => a !== '--update-baseline');

// `deck` is the dir relative to references/: "<Deck>" or "<Deck>/v<N>-<slug>". Only the FOLDER
// carries a version -- the decklist inside it is still named for the deck -- so the filename stem is
// always the first segment. (This is the fallback path; the primary source is the resolver in
// viewer_protocol_check.py, which must agree with this. See the alignment comment below.)
function resolveDeck(deck) {
  const dir = path.join(DECKS, deck);
  const stem = deck.split('/')[0];
  for (const ext of ['cod', 'txt']) {
    const f = path.join(dir, stem + '.' + ext);
    if (fs.existsSync(f)) {
      const prof = path.join(dir, stem + '.profile.json');
      return { deckPath: f, profilePath: fs.existsSync(prof) ? prof : null };
    }
  }
  return null;
}

function flatten(chosen) { return Array.isArray(chosen) ? chosen.slice() : [chosen]; }

// Decision types on a keyed SIDE-CHANNEL (not the positional --choices stream): skipped from --choices,
// reconstructed as --firebreathe / --storage-hold / --cast-order (keyed by turn / land# / main-ordinal).
const SIDE_CHANNEL = new Set(['firebreathe', 'storage_hold']);

// Types --force-mulligan resolves INTERNALLY: under force the engine never calls the external
// chooser for keep/bottom, so they consume no --choices slot. Mirrors viewer_protocol_check.py's
// FORCED_MULLIGAN_TYPES -- flatten and forceArg MUST agree or the positional stream desyncs.
const FORCED_MULLIGAN_TYPES = new Set(['mulligan', 'bottom']);

// Reconstruct the recorded opening hand. WITHOUT this the check replays the LIVE mulligan, so a
// reference recorded after mulliganing to 3 is validated against a 7-card game -- every positional
// choice then indexes a different decision and the verdicts are meaningless. That was this check's
// dominant failure mode: references carrying mulligan FRAMES accidentally compensated (their
// recorded keep/bottom answers were replayed positionally AS the live mulligan), so the breakage
// stayed hidden until ref_regenerate.py folded those frames into the `mulligan` header and removed
// the accident. Measured on treasure_hunt/claude_s4_gi3 T2: `illegal (land drop unavailable)`
// without force, `accept` with it.
function forceArg(ref) {
  const m = ref.mulligan;
  if (!m) { return null; }   // predates mulligan recording -> the engine's live mulligan is used
  return `${m.count || 0}:` + (m.bottom || []).join(',');
}

function sideChannelArgs(decisions) {
  const fb = [], sh = [], co = [], fe = [];
  for (const de of decisions) {
    const d = de.decision || {}, t = d.type;
    if (t === 'firebreathe') fb.push(`${d.turn}:${de.chosen}`);
    else if (t === 'storage_hold') sh.push(`${d.turn}:${d.land_idx}:${de.chosen}`);
    else if (t === 'main_phase' && Array.isArray(de.cast_order) && de.cast_order.length) co.push(`${d.main_ordinal}:${de.cast_order.join('|')}`);
    // FULL-ENUM frames: the named cards were PINNED into the plan-space valve's keep set there (the
    // player's "play it anyway" override for a rules-legal line the valve had dropped), so that
    // frame's menu -- and hence the recorded positional index -- differs from the ordinarily-valved
    // one. Not reconstructing it, NAMES AND ALL, replays a different line. Checked independently of
    // cast_order: a frame can carry either or both.
    if (t === 'main_phase' && Array.isArray(de.full_enum) && de.full_enum.length
        && Number.isInteger(d.main_ordinal) && d.main_ordinal >= 0) {
      fe.push(`${d.main_ordinal}:${de.full_enum.join('|')}`);
    }
  }
  const extra = [];
  if (fb.length) extra.push('--firebreathe', fb.join(','));
  if (sh.length) extra.push('--storage-hold', sh.join(','));
  if (co.length) extra.push('--cast-order', co.join(';'));
  if (fe.length) extra.push('--full-enum', fe.join(';'));
  return extra;
}

function runValidate(dk, seed, gi, maxTurns, choices, line, extra, force, valve) {
  const args = [dk.deckPath];
  if (dk.profilePath) args.push('--profile', dk.profilePath);
  args.push('--cards-json', CARDS, '--claude-play', '--seed', String(seed),
            '--game-index', String(gi), '--max-turns', String(maxTurns), '--depth', '0',
            '--choices', choices.join(','), '--validate-line', line);
  if (force !== null && force !== undefined) args.push('--force-mulligan', force);
  if (extra && extra.length) args.push(...extra);
  let out;
  // `valve` MUST MATCH the bound the resolver replayed this reference under (al.valve), and that
  // is a correctness coupling rather than a tidiness one: `choices` is the content-RESOLVED pick
  // stream viewer_protocol_check.py produced against ITS menu, and a plan reply is a positional
  // index into the menu the engine enumerates. Replay the same stream under a different bound and
  // every index addresses a different plan. Null (the normal case) = the viewer's own default, so
  // this is inert for every reference that did not need the reduced-bound retry.
  let env = process.env;
  if (valve) {
    env = Object.assign({}, process.env, { MTG_VIEWER_PLAN_CAP_POSITIONS: String(valve) });
  }
  try { out = execFileSync(BIN, args, { encoding: 'utf8', maxBuffer: 64 * 1024 * 1024, env }); }
  catch (e) { out = (e.stdout || '') + (e.stderr || ''); }   // exit 71 is expected (validation)
  const m = /<<<CLAUDE_VALIDATION>>>([\s\S]*?)<<<END_VALIDATION>>>/.exec(out);
  if (!m) return { verdict: 'NO_VALIDATION_BLOCK' };
  try { return JSON.parse(m[1]); } catch (e) { return { verdict: 'PARSE_ERROR' }; }
}

// Ask viewer_protocol_check.py for the CONTENT-RESOLVED replay of each reference: the pick stream
// that actually reproduces the recorded game, plus where every recorded main-phase frame sits in it.
//
// Why borrow instead of reimplementing: the positional `--choices` stream assumes the engine still
// presents exactly the frames the reference recorded, and that stops being true the moment a
// human-play decision point is added. MTG_PLAY_SEGMENT_ALWAYS re-prompts inside a main phase, so a
// pre-segment recording of "T2: play Mountain" is followed by a SECOND T2/pre_main frame nobody
// answered, and every later choice slips by one -- Goblins/claude_s22_gi21's T3 line reported
// "land drop unavailable" purely because the prefix had landed on T2/post_main. The protocol
// checker already solves this (frame_ident alignment: pass an unaligned main_phase, answer any
// other unaligned frame as the unattended engine would, re-anchor stale indices by plan content),
// so this check consumes that walk rather than growing a second, divergent copy -- two independent
// alignment implementations is exactly how this check drifted to 141 stale failures unnoticed.
// One python process for the whole set; each line of stdout is one reference.
function resolveAlignment(files) {
  const out = new Map();
  if (!files.length) return out;
  let stdout;
  try {
    stdout = execFileSync('python3', [path.join(__dirname, 'viewer_protocol_check.py'),
                                      '--emit-resolved', ...files],
                          { encoding: 'utf8', maxBuffer: 512 * 1024 * 1024, cwd: ROOT });
  } catch (e) {
    stdout = (e.stdout || '');
    if (!stdout.trim()) {
      console.log('FAIL: could not run viewer_protocol_check.py --emit-resolved: ' + (e.message || e));
      return out;
    }
  }
  for (const ln of stdout.split('\n')) {
    const t = ln.trim();
    if (!t.startsWith('{')) continue;
    try { const o = JSON.parse(t); out.set(o.path, o); } catch (e) { /* not a result line */ }
  }
  return out;
}

// Walk references/ to ANY depth, excluding the aspirational trees by NAME.
//
// This used to read exactly one level, which quietly excluded a VERSIONED list's references --
// CLAUDE.md puts those at references/<Deck>/v<N>-<slug>/ (a reference belongs to the list it was
// played on), so they were checked by nothing at all. Depth was never the right test for "is this
// an aspirational known-slow game"; the folder NAME is. Recursing makes the enumeration
// depth-proof, so a reference cannot silently leave the gate by being filed one level deeper.
//
// `deck` is the dir RELATIVE to references/ ("Kitty_Equipment", or
// "Kitty_Equipment/v2-puresteel-hammer"), which is the key viewer_protocol_check.py's resolver uses.
function collectRefs() {
  const out = [];
  const walk = (dir, rel) => {
    for (const e of fs.readdirSync(dir, { withFileTypes: true })) {
      if (e.isDirectory()) {
        if (!rel && (e.name === 'suboptimal' || e.name === 'optimal')) continue;
        walk(path.join(dir, e.name), rel ? `${rel}/${e.name}` : e.name);
      } else if (rel && /^claude_s.*_gi.*\.json$/.test(e.name)) {
        // FILTER matches either the deck segment or the full relative dir, so `--deck KittyEquipment`
        // still selects that deck's versioned references too.
        if (FILTER.length && !FILTER.includes(rel) && !FILTER.includes(rel.split('/')[0])) continue;
        out.push({ deck: rel, file: path.join(dir, e.name) });
      }
    }
  };
  walk(REFROOT, '');
  return out.sort((a, b) => a.file.localeCompare(b.file));
}

function main() {
  const refs = collectRefs();
  if (!refs.length) { console.log('no references found'); return runPinned() ? 1 : 0; }
  const tally = { accept: 0, choose: 0, unsupported: 0, skipped: 0 };
  const fails = [];
  // EMITTER-CONTRACT gaps (2026-09-11), tracked apart from `fails` and NOT baseline-gated: a
  // missing `matched_plans` entry is never a v1 CheckLine limitation, it is the emitter dropping a
  // field the client depends on. See the block that fills it.
  const contractGaps = [];
  // CAN THE SEARCH FIND THIS LINE (`search_lines`, manaoracle::AuditLine, 2026-10-27). INFORMATIONAL, never
  // a failure: a played line whose plan the ENGINE'S OWN payment cannot cast in full (and no same-actions
  // menu entry can) is a line the human reached with their own order or taps that the search never scores.
  const searchTally = { findable: 0, lost: 0, unaudited: 0 };
  const searchLost = [];
  const unauditedWhy = new Map();   // why a line was not audited -> count (a combo-route macro, an old binary)
  let unaligned = 0;   // refs/frames the resolver could not place (reported, never silent)
  const aligned = resolveAlignment(refs.map(r => r.file));
  for (const { deck, file } of refs) {
    const ref = JSON.parse(fs.readFileSync(file, 'utf8'));
    const maxTurns = Math.max(8, (ref.win_turn || 8) + 1);
    const rel = path.relative(REFROOT, file);
    const force = forceArg(ref);   // reconstruct the recorded opening hand (see forceArg)

    const al = aligned.get(file);
    // Side-channel args come from the RESOLVER's walk when available (al.side), so this check
    // replays with exactly the args the protocol walk used -- including channels added later
    // (--force-attackers / --tap-pref) that the local fallback below does not know. Rebuilding
    // them independently is the two-implementations drift this file's header warns about.
    const extra = (al && Array.isArray(al.side) && al.side.length)
      ? al.side
      : sideChannelArgs(ref.decisions || []);   // fallback: --firebreathe / --storage-hold / --cast-order
    if (ref.magus_upkeep_prompt && !extra.includes('--magus-upkeep-prompt')) extra.push('--magus-upkeep-prompt');
    if (!ref.reservoir_manual_activation && !extra.includes('--legacy-reservoir-auto-fire')) extra.push('--legacy-reservoir-auto-fire');
    // Deck + profile come from the RESOLVER, not from a second name->path guess here. The
    // references/<dir> name need not match decks/<dir> (references/Creature_Giving vs
    // "decks/Creature Giving"), and the local guess silently skipped that whole deck.
    const dk = al && al.deck ? { deckPath: al.deck, profilePath: al.prof || null } : resolveDeck(deck);
    if (!dk) { console.log(`  SKIP  ${deck} (deck file not found)`); unaligned++; continue; }
    if (!al || !al.ok) {
      console.log(`  SKIP  ${rel} (protocol replay could not resolve it: ${al ? al.detail : 'no alignment'})`);
      unaligned++;
      continue;
    }
    // kept: the decisions that occupy a positional slot -- MUST match the resolver's own filter,
    // which is asserted per frame below (turn/phase agreement) rather than assumed.
    const kept = (ref.decisions || []).filter(de => {
      const t = (de.decision || {}).type;
      return !SIDE_CHANNEL.has(t) && !(force !== null && FORCED_MULLIGAN_TYPES.has(t));
    });

    for (const fr of al.frames) {
      const de = kept[fr.ri];
      const d = (de && de.decision) || {};
      if (d.turn !== fr.turn || d.phase !== fr.phase) {
        console.log(`  SKIP  ${rel} | T${fr.turn}/${fr.phase} (frame filter disagrees with the ` +
                    `resolver -- SIDE_CHANNEL/FORCED_MULLIGAN_TYPES have diverged)`);
        unaligned++;
        continue;
      }
      // A frame whose recorded casts were already made by an upstream inserted free_cast frame
      // (the walk's satisfied-early skip, see freecast_done in viewer_protocol_check.py): the
      // line happened, just earlier -- rebuilding it against THIS state would validate a cast of
      // a card that is already on the battlefield and mis-read as a CheckLine regression.
      if (fr.satisfied_early) { tally.skipped++; continue; }
      const ch = fr.recorded_index;
      if (!(typeof ch === 'number' && ch >= 0)) { continue; }  // a pass
      // The recorded pick is the plan's ENGINE index (its `index` field), not an array position: the
      // viewer's display cap (MTG_PLAY_PLANS_CAP) saves a ranked top slice with gaps, so position and
      // index part ways as soon as one plan is hidden. Anchor on the field exactly as the resolver does
      // (viewer_protocol_check.py, "Anchor by each stored plan's own index FIELD"); positional lookup is
      // the fallback for pre-"index"-field references only. Positional lookup rebuilt Walls s9_gi8 T3's
      // played "Plains; Wall of Omens, Wall of Blossoms" (index 47) as array slot 47 -- index 62, a
      // labelled known_drops plan with two X=0 Green Sun's Zeniths -- and reported the engine's payment
      // of THAT plan as a search hole (2026-12-02).
      const dplans = d.plans || [];
      let plan = dplans.find(pp => pp && pp.index === ch);
      if (!plan && dplans.length && !('index' in (dplans[0] || {}))) { plan = dplans[ch]; }
      if (!plan) { continue; }   // beyond the saved slice: no recorded plan to rebuild the line from
      // A COMBO-OFF plan is committed from its own button (index.html excludes combo_off from the
      // hand-built walk), never as a queued line, so there is no human line here to validate. It
      // only ever "validated" as a bare `cast=<outlet>` name match, which LineSpec's hand-cast
      // mirror (2026-10-06) now correctly reads as casting the copy in hand.
      if (plan.combo_off) { tally.skipped++; continue; }
      const casts = plan.casts || [];
      const hand = (d.me && d.me.hand) || [];
      // Non-hand casts (retrace from yard) go through a different GUI path than queueCard ->
      // out of scope for validate v1 (same exclusion as the linebuild check).
      if (casts.some(nm => !hand.some(c => c.name === nm))) { tally.skipped++; continue; }
      // An Aether Vial deploy IS in hand but is NOT cast -- no mana is paid. Encoding it as
      // `cast=` asks CheckLine to pay a cost that never existed, which is why
      // Goblins/claude_s18_gi17 T4 read `illegal (can't pay {1}{R}{R} for 'Goblin Chieftain')`
      // on a line that was played by putting it onto the battlefield with a vial. The plan JSON
      // carries no structured flag for this (unlike `activate`/`sacout`), so key off the summary
      // tag the emitter appends -- exact-match per cast name, since names contain commas
      // ("Krenko, Mob Boss") and a regex over the joined summary would mis-split them.
      // PER NAME, not one cursor over the whole section: the summary lists entries in RESOLUTION
      // order (a Vial put is sequenced like a cast -- it can sit anywhere among them) while `casts`
      // is plan-vector order, so a single left-to-right cursor missed a put the summary printed
      // FIRST (Soldiers s5_gi4 T2: "Champion of the Parish (vial), Harbin" against casts
      // [Harbin, Champion] read the Champion as a hand cast). For each name, collect its whole-name
      // occurrences in summary order and hand their (vial) flags to that name's casts in order, so
      // "Marshal of Zhalfir, Marshal of Zhalfir (vial)" still marks only the second copy. Whole-name
      // matching (bounded by the section start / ", " and by ", " / " (" / the end) survives commas
      // inside names ("Krenko, Mob Boss") and a name that prefixes another.
      const summary = plan.summary || '';
      const ci = summary.indexOf('cast:');
      const castSec = ci >= 0 ? summary.slice(ci + 5).replace(/^ /, '') : '';
      const flagsByName = {};
      const flagsOf = nm => {
        if (flagsByName[nm]) return flagsByName[nm];
        const out = [];
        for (let at = castSec.indexOf(nm); at >= 0; at = castSec.indexOf(nm, at + 1)) {
          const pre = at === 0 || castSec.startsWith(', ', at - 2);
          const end = at + nm.length;
          const post = end === castSec.length || castSec.startsWith(', ', end) || castSec.startsWith(' (', end)
                    || castSec.startsWith(';', end);
          if (pre && post) out.push(castSec.startsWith(' (vial)', end));
        }
        return (flagsByName[nm] = out);
      };
      const seenName = {};
      const vialFlag = casts.map(nm => {
        const k = seenName[nm] = (seenName[nm] || 0) + 1;
        const f = flagsOf(nm);
        return f.length >= k ? f[k - 1] : false;
      });
      let built = [];
      if (plan.land) built = LB.queueCard(d, built, plan.land, 'land');
      // A name that is ALSO a board permanent may be that permanent's ACTIVATION (`activate: true`
      // on the recorded action -- Goblins s13 T2: the Lackey-put Siege-Gang's sacrifice ability
      // with a second copy in hand). The viewer queues a board click as an 'activate' entry, which
      // encodes as `act=`; queueing it as a hand cast wrote `cast=`, which CheckLine now reads as
      // "cast the copy in HAND" (LineSpec::board_acts and its mirror). Walk the recorded actions
      // with a cursor so two same-named entries keep their own flags. Only a plain activation (no
      // verb, or verb 'cast') is rebuilt this way; a verbed one keeps the historical hand path.
      const acts = plan.actions || [];
      const used = new Array(acts.length).fill(false);
      casts.forEach((nm, i) => {
        const j = acts.findIndex((a, k) => !used[k] && a && a.card === nm);
        if (j >= 0) used[j] = true;
        const a = j >= 0 ? acts[j] : null;
        if (a && a.activate && (!a.verb || a.verb === 'cast') && !vialFlag[i]) {
          built = built.concat([{ name: nm, src: nm, kind: 'activate', verb: 'cast' }]);
          return;
        }
        // A blink activation the same way (Emiel s9 T4: one Emiel in play blinking, one in hand),
        // carrying the target and count the viewer's board click stamps on it.
        if (a && a.activate && a.verb === 'blink' && !vialFlag[i]) {
          built = built.concat([{ name: nm, src: nm, kind: 'activate', verb: 'blink',
                                  blinkTarget: a.blink_target || 0, blinkCount: a.blink_count || 1 }]);
          return;
        }
        // An Arcanum Wings AURA SWAP (Bruna) names the Aura coming IN, and that card IS in hand -- so
        // without this branch it was rebuilt as `cast=Colossification`, a hardcast of a {5}{G}{G} the
        // board never paid, and every swap line read as an illegal "regression" (s6, s11, s16, s17,
        // s20 -- seven lines the USER played). The viewer queues it as an activation of the Wings
        // carrying verb 'auraswap', which encodes as `auraswap=<Aura>`.
        if (a && a.activate && a.verb === 'auraswap' && !vialFlag[i]) {
          built = built.concat([{ name: nm, src: a.activate_source || 'Arcanum Wings', kind: 'activate',
                                  verb: 'auraswap', inCombat: !!a.in_combat }]);
          return;
        }
        // EQUIP ALL FREE (Puresteel Paladin / Kor Duelist host) is ONE board activation whose `casts`
        // entry is the HOST's name, so the hand path rebuilt it as `cast=Puresteel Paladin` -- a {W}{W}
        // hardcast of the copy in hand on a board whose lands were all tapped. Kitty_Equipment's nine
        // "illegal" lines were exactly that (2026-12-02): picks beyond the 200-plan saved slice, which
        // the positional lookup skipped until it anchored on the plan's `index` field. Rebuild it the
        // way the viewer queues the host click (index.html: kind 'activate', verb 'equipallfree').
        if (a && a.activate && a.verb === 'equipallfree' && !vialFlag[i]) {
          built = built.concat([{ name: nm, src: nm, kind: 'activate', verb: 'equipallfree',
                                  hostNum: a.host || 0, srcNum: a.host || 0 }]);
          return;
        }
        // Suspend pays its alternate cost from hand; rebuilding it as a normal
        // cast asks CheckLine to pay a different bill (Rift Bolt is {R}, not {2}{R}).
        if (a && a.verb === 'suspend' && !vialFlag[i]) {
          built = built.concat([{ name: nm, kind: 'suspend' }]);
          return;
        }
        const hc = hand.find(c => c.name === nm);
        built = LB.queueCard(d, built, nm, vialFlag[i] ? 'vial' : hc.kind);
        // A morph is still the printed card in the hand and plan's `casts` list.
        // Preserve the recorded alternate cast mode when rebuilding the human
        // line; otherwise Akroma's {3} face-down cast is rechecked as {5}{R}{R}{R}.
        if (a && a.face_down && built.length)
        { built[built.length - 1].faceDown = a.face_down; }
      });
      const line = LB.encodeLine(built);
      // The resolver's prefix: replaying it leaves the engine offering exactly THIS frame.
      const choices = al.resolved.slice(0, fr.prefix_len);
      const v = runValidate(dk, ref.seed, ref.game_index, maxTurns, choices, line, extra, force,
                            al && al.valve);
      const verdict = v.verdict;
      // THE MATCHED-PLAN VIEW MUST COVER EVERY PLAN THE VERDICT CAN COMMIT — the accept's own plan,
      // and each `choose` variant's (CheckLine sets plan_index = -1 for a choose, so the variants
      // ARE the committable set). `matched_plans` is the ONLY source the viewer has for a plan past
      // the display cap, because `decision.plans` is a ranked top slice; without it applyAccepted
      // cannot compare the queued entries against the plan's actions, emits no `*` full-order pin,
      // and the human's declared sequence silently reverts to enumerator order
      // (docs/design/viewer-pass-guard.md, docs/design/human-line-order-as-is.md). Checked over
      // every played line of every reference because that breadth is the point: the client check
      // pins one frame, this pins the shape wherever a real game went.
      if (verdict === 'accept' || verdict === 'choose') {
        const want = verdict === 'accept' ? [v.plan_index]
                                          : (v.variants || []).map(x => x.plan_index);
        const have = new Set((v.matched_plans || []).map(p => p && p.index));
        const gaps = want.filter(i => i >= 0 && !have.has(i));
        if (gaps.length) {
          contractGaps.push(`${rel} | T${d.turn}/${d.phase} | ${line} | ${verdict} carries no `
                          + `matched_plans for ${JSON.stringify(gaps.slice(0, 5))}`
                          + (gaps.length > 5 ? ` (+${gaps.length - 5} more)` : ''));
        }
      }
      if (verdict === 'accept' && v.plan_index >= 0) {   // (a pass commits no plan)
        const sl = (v.search_lines || []).find(x => x && x.plan_index === v.plan_index);
        if (!sl || !sl.audited) {
          searchTally.unaudited++;
          const why = !sl ? 'no search_lines entry for the accepted plan' : (sl.partial || '?');
          const e = unauditedWhy.get(why) || { n: 0, eg: `${rel} | T${d.turn}/${d.phase} | ${line} | plan ${v.plan_index}` };
          e.n++;
          unauditedWhy.set(why, e);
        }
        else if (sl.engine_full || sl.sibling >= 0) { searchTally.findable++; }
        else {
          searchTally.lost++;
          searchLost.push(`${rel} | T${d.turn}/${d.phase} | ${line} | the engine's payment drops ${sl.dropped}`
            + (sl.payable ? (sl.other_order ? ` -- only the order ${sl.other_order} pays`
                                            : ` -- payable here, rollback ${sl.rollback}`)
                          : sl.partial ? ` -- no verdict (${sl.partial})` : ' -- the oracle found no payment'));
        }
      }
      if (verdict === 'accept' || verdict === 'choose' || verdict === 'unsupported') { tally[verdict]++; }
      else {
        const sig = `${rel} | T${d.turn}/${d.phase} | ${line}`;
        fails.push({ sig, verdict, reason: v.reason || '' });
      }
    }
  }
  // --update-baseline: record the current known-fail signatures (only meaningful for a FULL run).
  if (UPDATE) {
    if (FILTER.length) { console.log('refusing to update baseline from a FILTERED run -- run over all decks'); return 1; }
    const lines = fails.map(f => f.sig).sort();
    fs.writeFileSync(BASELINE, lines.join('\n') + (lines.length ? '\n' : ''));
    console.log(`wrote ${lines.length} known-fail signatures to ${path.relative(ROOT, BASELINE)}`);
    return 0;
  }

  const baseline = new Set(
    fs.existsSync(BASELINE) ? fs.readFileSync(BASELINE, 'utf8').split('\n').map(s => s.trim()).filter(Boolean) : []);
  const nowSigs = new Set(fails.map(f => f.sig));
  const regressions = fails.filter(f => !baseline.has(f.sig));
  const fixed = FILTER.length ? [] : [...baseline].filter(s => !nowSigs.has(s));   // only meaningful on a full run

  for (const f of regressions) {
    console.log(`  REGRESSION  ${f.sig}  -> ${f.verdict}` + (f.reason ? `  (${f.reason})` : ''));
  }
  console.log(`\nViewer validate-line: ${tally.accept} accept, ${tally.choose} choose, ` +
              `${tally.unsupported} unsupported, ${tally.skipped} skipped (non-hand cast), ` +
              `${fails.length} known-fail(v1 limits), ${regressions.length} REGRESSION  (${refs.length} refs)` +
              (unaligned ? `  [${unaligned} unaligned -- see SKIP lines]` : ''));
  if (regressions.length) {
    console.log('  REGRESSION = a played line that USED TO validate now fails (not in the baseline) -> a real');
    console.log('  CheckLine regression. If intended, inspect then rebaseline: node test/viewer_validate_check.js --update-baseline');
  }
  if (fixed.length) { console.log(`  (${fixed.length} baseline known-fail(s) now pass -- rebaseline to drop them.)`); }
  console.log(`  Search can find the accepted line (mana): ${searchTally.findable} yes, ${searchTally.lost} NO, `
              + `${searchTally.unaudited} not audited`);
  searchLost.forEach(g => console.log('    SEARCH-CANNOT-PAY  ' + g));
  for (const [why, e] of unauditedWhy) { console.log(`    not audited: ${e.n} x ${why}  (e.g. ${e.eg})`); }
  if (contractGaps.length) {
    console.log(`  CONTRACT: ${contractGaps.length} verdict(s) carry no matched_plans for a plan they can commit`);
    contractGaps.slice(0, 8).forEach(g => console.log('    ' + g));
    console.log('  Without it the viewer cannot pin the human\'s declared order for a plan past the');
    console.log('  display cap (MTG_PLAY_PLANS_CAP) -- see docs/design/viewer-pass-guard.md.');
  }
  const pinnedFails = runPinned();
  return (regressions.length || contractGaps.length || pinnedFails) ? 1 : 0;
}

// PINNED VERDICTS -- hand-written lines with the verdict the USER has ruled on. The reference sweep
// above can only ever show that PLAYED lines still validate; it cannot see a line that validates
// when it must NOT, because no clean reference holds an illegal line. These can.
//   * Bruna seed 13 gi12 T4 (USER 2026-10-08, logs/play/rejections/Bruna_cod_s13_gi12_t4.json):
//     "land=Razorverge Thicket; Glittering Wish; Glittering Wish" on Azorius Chancery ({W}{U}),
//     Forest, Somberwald Sage (creature-only mana) -- three useful pips for {G}{W}{G}{W}. It read
//     "rules-legal ... a same-turn cost reducer makes it payable": the flat pool credited the
//     Sage's restricted mana and the Chancery's {W}{U} as wild. "is actually an illegal line and
//     shouldn't be marked as Rules-legal." Control: ONE Wish is payable.
//   * the same game's T5 one-step line (USER: "if I cast Bruna and Glittering Wish in one step it
//     reverts my line"): payable -- the Wish's Chancery {U} floats into Bruna -- in either click order.
//   * Gods seed 1 T2: previewing Careful Study used to emit a dredge prompt from a simulated draw
//     before the validation verdict, so the viewer lost the Reflecting Pool and Study cast history.
const PINNED = [
  { deck: 'Gods', seed: 1, gi: 0, choices: [0,1,0,1,5,0,0,0,1],
    line: 'land=Reflecting Pool;cast=Careful Study', want: ['accept'] },
  { deck: 'Bruna', seed: 13, gi: 12, choices: [0,0,1,4,0,1,-1,-1,0,0,-1,-1,0,-1,-1],
    line: 'land=Razorverge Thicket;cast=Glittering Wish;cast=Glittering Wish', want: ['illegal'] },
  { deck: 'Bruna', seed: 13, gi: 12, choices: [0,0,1,4,0,1,-1,-1,0,0,-1,-1,0,-1,-1],
    line: 'land=Razorverge Thicket;cast=Glittering Wish', want: ['accept', 'choose'] },
  { deck: 'Bruna', seed: 13, gi: 12, choices: [0,0,1,4,0,1,-1,-1,0,0,-1,-1,0,-1,-1,0,0,1,-1,-1],
    line: 'land=Razorverge Thicket;cast=Glittering Wish;cast=Bruna, Light of Alabaster', want: ['accept', 'choose'] },
  { deck: 'Bruna', seed: 13, gi: 12, choices: [0,0,1,4,0,1,-1,-1,0,0,-1,-1,0,-1,-1,0,0,1,-1,-1],
    line: 'land=Razorverge Thicket;cast=Bruna, Light of Alabaster;cast=Glittering Wish', want: ['accept', 'choose'] },
];
function runPinned() {
  let bad = 0, ran = 0;
  for (const c of PINNED) {
    if (FILTER.length && !FILTER.some(f => c.deck.includes(f))) { continue; }
    const dk = resolveDeck(c.deck);
    if (!dk) { console.log(`  PINNED SKIP ${c.deck}: deck not found`); continue; }
    const v = runValidate(dk, c.seed, c.gi, 8, c.choices, c.line, [], null, null);
    ++ran;
    if (!c.want.includes(v.verdict)) {
      ++bad;
      console.log(`  PINNED FAIL ${c.deck} s${c.seed} gi${c.gi} | ${c.line} -> ${v.verdict}`
                  + ` (want ${c.want.join('/')})` + (v.reason ? `  (${v.reason})` : ''));
    }
  }
  console.log(`Pinned verdicts: ${ran - bad}/${ran} as ruled`);
  return bad;
}

process.exit(main());
