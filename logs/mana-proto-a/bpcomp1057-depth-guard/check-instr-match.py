#!/usr/bin/env python3
"""Verify and publish the terminal matched q1 instruction-count screen."""

import gzip
import hashlib
import json
import math
import re
import shutil
import subprocess
import tarfile
from pathlib import Path


MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
CANDIDATE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-fd')
S8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
SOURCE = S8 / 'bpcomp1057dg-instr-match'
DEST = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard/instr-match-complete'
ORDER = ('frozen1', 'candidate1', 'candidate2', 'frozen2')
NAME_RE = re.compile(r'(old|trial)__(.+)_fresh_c0')
BINARIES = {
    'frozen': (S8 / 'mtg-i137-fd', '9a0abbc0105df56ab488eb4e40040bee9ce5bb2b28570db5a1057d8f760379af'),
    'candidate': (S8 / 'bpcomp1057/mtg-bpc1-dg', 'bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4'),
}


def sha256(path):
    h = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def read_game_file(path, nfields):
    rows = {}
    for line in path.read_text().splitlines():
        fields = line.split()
        assert len(fields) == nfields, (path, line)
        seed = int(fields[0])
        assert seed not in rows
        rows[seed] = fields[1:]
    return rows


def main():
    assert not DEST.exists(), DEST
    meta = json.loads((SOURCE / 'meta.json').read_text())
    assert meta['status'] == 'COMPLETE', 'instruction screen still running or failed'
    assert tuple(meta['order']) == ORDER and set(meta['runs']) == set(ORDER)
    assert meta['jobs_per_pass'] == 20 and meta['games_per_pass'] == 200
    assert meta['source_manifest_sha256'] == '30ee35a5128312f92be8109ce9688d982c93254588c645c6f333c59655248523'
    assert meta['binary_sha256'] == {key: value[1] for key, value in BINARIES.items()}
    for arm, (binary, expected) in BINARIES.items():
        assert sha256(binary) == expected, arm
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=MAIN, text=True).strip() == 'af72a96edba169359c4d9b0ca5653be1109c6c9a'
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=CANDIDATE, text=True).strip() == '949c0e3d77b59231a04f6c6305b34a6a76b31b12'
    manifest = json.loads((SOURCE / 'manifest.json').read_text())
    expected_manifest = json.loads((MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard/q1-complete/manifest.json').read_text())
    assert manifest['same_seed_inflight'] == 0
    assert manifest['jobs'] == [job for job in expected_manifest['jobs'] if NAME_RE.fullmatch(job['name'])]
    assert len(manifest['jobs']) == 20
    published = {
        'frozen': json.load(gzip.open(MAIN / 'logs/mana-proto-a/fresh1049-complete/all-games.json.gz', 'rt')),
        'candidate': json.load(gzip.open(MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard/q1-complete/all-games.json.gz', 'rt')),
    }
    counts = {}
    checked = {}
    for label in ORDER:
        arm = re.sub(r'\d+$', '', label)
        directory = SOURCE / label
        run = meta['runs'][label]
        assert run['engine_exit'] == 0 and len(run['rows']) == 20
        perf = [line for line in (directory / 'perf.csv').read_text().splitlines() if ',instructions:u,' in line]
        assert len(perf) == 1 and perf[0].split(',')[0].isdigit()
        count = int(perf[0].split(',')[0])
        assert count == run['instructions_user'] and count > 0
        counts[label] = count
        games = 0
        for job in manifest['jobs']:
            name = job['name']
            match = NAME_RE.fullmatch(name)
            assert match
            side, deck, _ = match.groups()
            wins = directory / 'wins' / (name + '.wins')
            units = directory / 'wins' / (name + '.units')
            assert sha256(wins) == run['rows'][name]['wins_sha256']
            assert sha256(units) == run['rows'][name]['units_sha256']
            w = read_game_file(wins, 3)
            u = read_game_file(units, 2)
            assert set(w) == set(u) == set(range(job['seed'], job['seed'] + job['games']))
            for seed, fields in w.items():
                old = published[arm][deck][side][str(seed)]
                assert (int(fields[0]), fields[1], int(u[seed][0])) == (old['wt'], old['digest'], old['units'])
            games += len(w)
        assert games == 200
        checked[label] = games
    # Instructions are counted around the same serial one-worker job set in
    # each pass. Geometric ABBA ratio cancels common multiplicative drift.
    ratio = math.sqrt(counts['candidate1'] * counts['candidate2'] /
                      (counts['frozen1'] * counts['frozen2']))
    units = {'frozen': 0, 'candidate': 0}
    win_changes = digest_changes = 0
    for job in manifest['jobs']:
        side, deck, _ = NAME_RE.fullmatch(job['name']).groups()
        for seed in range(job['seed'], job['seed'] + job['games']):
            old = published['frozen'][deck][side][str(seed)]
            new = published['candidate'][deck][side][str(seed)]
            units['frozen'] += old['units']
            units['candidate'] += new['units']
            win_changes += old['wt'] != new['wt']
            digest_changes += old['digest'] != new['digest']
    result = {'status': 'COMPLETE', 'scope': 'ten q1 decks, one ten-game chunk per arm, 200 games per pass',
              'instructions_user': counts, 'games_verified_against_published': checked,
              'candidate_over_frozen_geometric_ratio': ratio,
              'deterministic_units': units, 'candidate_over_frozen_units_ratio': units['candidate'] / units['frozen'],
              'candidate_vs_frozen_win_changes': win_changes, 'candidate_vs_frozen_digest_changes': digest_changes,
              'frozen_repeat_ratio': counts['frozen2'] / counts['frozen1'],
              'candidate_repeat_ratio': counts['candidate2'] / counts['candidate1']}
    stage = DEST.with_name(DEST.name + '-staging')
    assert not stage.exists(), stage
    stage.mkdir()
    for name in ('manifest.json', 'meta.json'):
        shutil.copy2(SOURCE / name, stage / name)
    (stage / 'result.json').write_text(json.dumps(result, indent=2) + '\n')
    with tarfile.open(stage / 'runs.tar.gz', 'w:gz') as archive:
        for label in ORDER:
            for p in sorted((SOURCE / label).rglob('*')):
                if p.is_file():
                    archive.add(p, arcname=str(p.relative_to(SOURCE)))
    lines = ['# Matched composite instruction-count screen', '',
             'Frozen i137 and guard-on composite binaries ran the same 20 q1 jobs (200 games)',
             'serially in frozen/candidate/candidate/frozen order, one worker per pass.',
             'Both source trees, both binary hashes and the exact archived q1 job templates were pinned.',
             'Every pass exited 0, and all 200 win turns, digests and unit counts in each pass match',
             'the published frozen or candidate q1 per-game data. No shared default changed.', '',
             '| Pass | User-space instructions |', '|---|---:|']
    lines += [f'| {name} | {counts[name]:,} |' for name in ORDER]
    lines += ['', f'Candidate/frozen geometric ABBA ratio: **{ratio:.6f}**.',
              f'Frozen repeat ratio: {result["frozen_repeat_ratio"]:.6f}; candidate repeat ratio: {result["candidate_repeat_ratio"]:.6f}.',
              f'Deterministic units on the same 200 games: frozen {units["frozen"]:,}, candidate {units["candidate"]:,} '
              f'(ratio {result["candidate_over_frozen_units_ratio"]:.6f}); {win_changes} win-turn and {digest_changes} play-digest changes.',
              'This counts user-space instructions in the engine, box wrapper and perf child tree;',
              'the wrapper is small relative to the games. It is a focused matched q1 sample,',
              'not a candidate-vs-frozen all-deck CPU estimate. It does not replace the serial',
              'CPU replay prepared for after the long-tail d8 jobs or the strict quality gate.', '',
              '`runs.tar.gz` preserves each pass stream, perf CSV and all 40 win/unit files;',
              '`receipt.json` hashes the archive and summaries.']
    (stage / 'report.md').write_text('\n'.join(lines) + '\n')
    receipt = {str(p.relative_to(stage)): sha256(p) for p in sorted(stage.rglob('*')) if p.is_file()}
    (stage / 'receipt.json').write_text(json.dumps(receipt, indent=2) + '\n')
    stage.rename(DEST)
    print(DEST / 'report.md')


if __name__ == '__main__':
    main()
