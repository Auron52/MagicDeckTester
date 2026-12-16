#!/usr/bin/env python3
"""Strict 315-pair extension and combined 420-pair one-sided K16 report."""
import collections
import copy
import hashlib
import importlib.util
import json
import re
from pathlib import Path

ROOT = Path('/workspaces/MagicDeckTester/build/scratch/duel')
O = ROOT / 'k16_extension'
P = ROOT / 'k16_independent'
MANIFEST_SHA = '153909f723725faaab898ea152a6745e0f0d82d247a67a4df6649c99704e6c3d'
BINARY_SHA = '77c10bf090e31cae0c150cb8ec50d9117b621f450f36def21a98265498c21399'
KV = re.compile(r'(\w+)=(\S+)')


def pilot_module():
    spec = importlib.util.spec_from_file_location('pilot_report', P / 'report.py')
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def pilot_rows(mod):
    assert (P / 'ALL.DONE').read_text().strip() == 'rc=0'
    low = mod.manifest(P / 'base/manifest.json', mod.BASE_SHA, 8, '')
    high = mod.manifest(P / 'high/manifest.json', mod.HIGH_SHA, 16, 'K16__')
    assert set(low) == set(high)
    for key in low:
        a, b = copy.deepcopy(low[key]), copy.deepcopy(high[key])
        a['name'] = b['name'] = key
        a['duel']['a_nc_k'] = b['duel']['a_nc_k'] = 0
        assert a == b, key
    base = mod.rows(P / 'base/batch.err', low, '')
    hrows = mod.rows(P / 'high/batch.err', high, 'K16__')
    mod.check_wins(P / 'base/logs', low, base, '')
    mod.check_wins(P / 'high/logs', high, hrows, 'K16__')
    assert len(base) == len(hrows) == 105
    return low, base, hrows


def extended_rows():
    assert (O / 'batch.DONE').read_text().strip() == 'rc=0'
    assert hashlib.sha256((O / 'manifest.json').read_bytes()).hexdigest() == MANIFEST_SHA
    assert hashlib.sha256((P / 'mtg.run').read_bytes()).hexdigest() == BINARY_SHA
    jobs = json.loads((O / 'manifest.json').read_text())['jobs']
    assert len(jobs) == len({j['name'] for j in jobs}) == 630
    expected = {j['name']: j for j in jobs}
    assert len({j['duel']['deck'] for j in jobs}) == 21
    low, high = {}, {}
    for name, j in expected.items():
        if name.startswith('E315B__'):
            assert j['duel']['a_nc_k'] == j['duel']['b_nc_k'] == 8
            low[name[7:]] = j
        elif name.startswith('E315H__'):
            assert j['duel']['a_nc_k'] == 16 and j['duel']['b_nc_k'] == 8
            high[name[7:]] = j
        else:
            raise AssertionError(name)
    assert len(low) == len(high) == 315 and set(low) == set(high)
    for key in low:
        a, b = copy.deepcopy(low[key]), copy.deepcopy(high[key])
        a['name'] = b['name'] = key
        a['duel']['a_nc_k'] = b['duel']['a_nc_k'] = 0
        assert a == b, f'non-K configuration differs: {key}'
    rows = {}
    for line in (O / 'batch.err').read_text(errors='replace').splitlines():
        if not line.startswith('[duel] '):
            continue
        v = dict(KV.findall(line))
        name = v.get('job')
        assert name in expected, name
        j = expected[name]
        for field in ('gi', 'a_seed', 'b_seed', 'winner', 'round', 'a_cpu_ms',
                      'b_cpu_ms', 'a_digest', 'b_digest', 'parity'):
            assert field in v, (name, field)
        assert (int(v['gi']), int(v['a_seed']), int(v['b_seed'])) == (
            j['game_index'], j['seed'], j['duel']['seed']), name
        assert v['winner'] in ('A', 'B', 'none', 'draw') and v['parity'] in ('ok', 'forced')
        row = {'winner': v['winner'], 'round': int(v['round']),
               'a_cpu': int(v['a_cpu_ms']), 'b_cpu': int(v['b_cpu_ms']),
               'a_digest': v['a_digest'], 'b_digest': v['b_digest']}
        assert name not in rows or rows[name] == row, f'conflicting row {name}'
        rows[name] = row
    assert set(rows) == set(expected), f'rows={len(rows)}/630'
    files = {p.stem for p in (O / 'logs').glob('*.wins')}
    assert files == set(expected), f'wins files={len(files)}/630'
    for name, j in expected.items():
        v = rows[name]
        fields = (O / 'logs' / (name + '.wins')).read_text().split()
        assert len(fields) == 3 and fields[0] == str(j['game_index']), name
        assert fields[1] == str(v['round'] if v['winner'] == 'A' else -1), name
        digest = ((int(v['a_digest'], 16) * 1099511628211) & ((1 << 64) - 1)) \
            ^ int(v['b_digest'], 16)
        assert fields[2] == f'{digest:016x}', name
    b_rows = {key: rows[j['name']] for key, j in low.items()}
    h_rows = {key: rows[j['name']] for key, j in high.items()}
    return low, b_rows, h_rows


def main():
    mod = pilot_module()
    pjobs, pbase, phigh = pilot_rows(mod)
    ejobs, ebase, ehigh = extended_rows()
    all_jobs = {'pilot__' + k: v for k, v in pjobs.items()}
    all_jobs.update({'extra__' + k: v for k, v in ejobs.items()})
    base = {'pilot__' + k: v for k, v in pbase.items()}
    base.update({'extra__' + k: v for k, v in ebase.items()})
    high = {'pilot__' + k: v for k, v in phigh.items()}
    high.update({'extra__' + k: v for k, v in ehigh.items()})
    assert len(all_jobs) == len(base) == len(high) == 420
    decks = collections.defaultdict(list)
    for key, job in all_jobs.items():
        decks[job['duel']['deck']].append(key)
    assert len(decks) == 21 and {len(keys) for keys in decks.values()} == {20}
    print(mod.summary('ALL 420', sorted(all_jobs), base, high))
    print(mod.summary('NEW 315', sorted('extra__' + k for k in ejobs), base, high))
    for deck, keys in sorted(decks.items()):
        print(mod.summary(Path(deck).stem, sorted(keys), base, high))
    print('PASS: 420 matched deals, B fixed K8, only A K differs; exact wins and duel-row coverage')


if __name__ == '__main__':
    main()
