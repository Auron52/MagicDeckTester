#!/usr/bin/env python3
"""Archive the two terminal exact-candidate 1523401 depth-8 cap exits."""

import gzip
import hashlib
import json
import shutil
import subprocess
from pathlib import Path


MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
CANDIDATE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-fd')
S8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
BASE = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard'
DEST = BASE / 'old-aa1523401-two-cap-exits-complete'
SOURCE_TREE = '949c0e3d77b59231a04f6c6305b34a6a76b31b12'
BINARY_SHA = 'bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4'
PLAY_MANIFEST_SHA = '624b91dc551d62725ce2abfbf4cbfc1c0e051188cf74fa0b1501a620c705c114'
RUNS = {
    'cap24': ('bpcomp1057dg-oldaa-d8-1523401-cap24', 24, None),
    'mem8-cap12': ('bpcomp1057dg-oldaa-d8-1523401-mem8-cap12', 12, 8192),
}


def sha256(path):
    h = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def main():
    assert not DEST.exists(), DEST
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD:src'],
                                   cwd=CANDIDATE, text=True).strip() == SOURCE_TREE
    assert sha256(S8 / 'bpcomp1057/mtg-bpc1-dg') == BINARY_SHA
    assert sha256(BASE / 'old-aa1059-play/manifest.json') == PLAY_MANIFEST_SHA
    stage = DEST.with_name(DEST.name + '-staging')
    assert not stage.exists(), stage
    stage.mkdir()
    result = {'status': 'COMPLETE', 'seed': 1523401,
              'original_play_turn': 4, 'A_play_turn': 5,
              'binary_sha256': BINARY_SHA, 'source_tree': SOURCE_TREE,
              'cap_exits': {}, 'recovery_verdict': 'unresolved'}
    reference_manifest = None
    for label, (dirname, cap, cache) in RUNS.items():
        source = S8 / dirname
        meta = json.loads((source / 'meta.json').read_text())
        manifest = json.loads((source / 'manifest.json').read_text())
        if reference_manifest is None:
            reference_manifest = manifest
        else:
            assert manifest == reference_manifest
        assert meta['status'] == 'FAILED' and meta['engine_own_exit'] == 137
        assert meta['result'] is meta['recovered'] is None
        assert meta['seed'] == 1523401 and meta['rss_cap_gb'] == cap
        assert meta.get('mem_budget_mb') == cache
        assert meta['binary_sha256'] == BINARY_SHA and meta['source_tree'] == SOURCE_TREE
        assert meta['play_manifest_sha256'] == PLAY_MANIFEST_SHA
        assert meta['play_old_wt'] == 4 and meta['play_A_wt'] == 5
        assert meta['cli_banners'] == 1 and meta['fd_lines'] == []
        assert meta['started_utc'] < meta['completed_utc']
        assert len(manifest['jobs']) == 1 and manifest['jobs'][0]['seed'] == 1523401
        job = manifest['jobs'][0]
        assert job['name'] == 'trial__AccomplishedAlchemist_1523401_d8b0'
        assert job['depth'] == 8 and job['budget_ms'] == 0
        assert job['ignore_play_profile'] is True
        assert not list(source.glob('wins/*.wins')) and not list(source.glob('wins/*.units'))
        out = (source / 'batch.out').read_text()
        err = (source / 'batch.err').read_text()
        assert job['name'] not in out
        assert '[fd-diverge]' not in err
        marker = f'EXCEEDS the cap {cap:.2f}G (MTG_RSS_CAP_GB)'
        assert marker in err, (label, marker)
        folder = stage / label
        folder.mkdir()
        for name in ('manifest.json', 'meta.json'):
            shutil.copy2(source / name, folder / name)
        for name in ('batch.out', 'batch.err'):
            with (source / name).open('rb') as raw, gzip.open(folder / (name + '.gz'), 'wb') as compressed:
                shutil.copyfileobj(raw, compressed)
        result['cap_exits'][label] = {
            'rss_cap_gb': cap, 'mem_budget_mb': cache,
            'started_utc': meta['started_utc'], 'completed_utc': meta['completed_utc'],
            'engine_exit': 137, 'has_win_row': False,
            'forecast_divergence_lines': 0, 'own_rss_cap_marker': True,
        }
    (stage / 'result.json').write_text(json.dumps(result, indent=2) + '\n')
    (stage / 'report.md').write_text(
        '# Older Alchemist 1523401: two candidate depth-8 cap exits\n\n'
        'The exact composite-candidate A arm replayed the older play-setting '
        'later seed at depth 8 and budget 0. The original play run won turn 4; '
        'A won turn 5. Both one-game replays used the pinned candidate binary, '
        'source tree and play job template.\n\n'
        '| Replay | Cache budget | RSS cap | Terminal result |\n'
        '|---|---:|---:|---|\n'
        '| Default cache | Default | 24 GiB | Own RSS cap exit 137; no win row |\n'
        '| Lower cache | 8 GiB | 12 GiB | Own RSS cap exit 137; no win row |\n\n'
        'Both engine streams contain their own explicit `EXCEEDS the cap` '
        'marker. Each has one depth-8/unlimited CLI banner and no forecast '
        'divergence. These are inconclusive recovery attempts; no turn-4 or '
        'turn-5 depth-8 verdict can be inferred. The lower cache setting '
        'matches five previously verified candidate depth-8 controls. '
        'The compressed streams, exact manifests, metadata and SHA-256 '
        'receipt are preserved here.\n')
    shutil.copy2(Path(__file__), stage / Path(__file__).name)
    receipt = {'binary_sha256': BINARY_SHA, 'source_tree': SOURCE_TREE,
               'play_manifest_sha256': PLAY_MANIFEST_SHA,
               'files_sha256': {str(p.relative_to(stage)): sha256(p)
                                for p in sorted(stage.rglob('*')) if p.is_file()}}
    (stage / 'receipt.json').write_text(json.dumps(receipt, indent=2) + '\n')
    stage.rename(DEST)
    print(json.dumps({'archive': str(DEST), 'files': len(receipt['files_sha256']),
                      'recovery_verdict': 'unresolved'}), flush=True)


if __name__ == '__main__':
    main()
