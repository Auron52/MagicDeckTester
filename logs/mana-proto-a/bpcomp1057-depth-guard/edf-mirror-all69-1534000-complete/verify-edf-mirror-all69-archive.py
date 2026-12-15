#!/usr/bin/env python3
"""Independently verify the archived mirror screen from raw game receipts."""

import gzip
import hashlib
import json
import re
import tarfile
from collections import Counter, defaultdict
from pathlib import Path


HERE = Path(__file__).resolve().parent
BASE = HERE.parent
PUBLISHED = BASE / 'full-shipped-1534000-complete'
EDF = 'EldraziDisplacerFlicker'
ROW_RE = re.compile(r'^(\S+): played=(\d+) avg=\S+ digest=\S+ ms=\d+ units=(\d+) cpu=(\d+)(?: .*)?$')
CPU_RE = re.compile(r'\[mana-play\] job=(\S+) gi=(\d+) seed=(\d+) .*?game_ns=(\d+) ggi=(\d+) wt=(-?\d+) fp=(\d+)')


def sha256(path):
    h = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def raw_members(path):
    with tarfile.open(path, 'r:gz') as archive:
        return {item.name: archive.extractfile(item).read()
                for item in archive.getmembers() if item.isfile()}


def score(turn):
    return turn if turn > 0 else 9


def printed_rows(path):
    rows = {}
    for line in path.read_text().splitlines():
        match = ROW_RE.fullmatch(line)
        if match:
            name, played, units, cpu = match.groups()
            assert name not in rows
            rows[name] = (int(played), int(units), int(cpu))
    return rows


def fd_record(line):
    if '[fd-diverge]' in line:
        return dict(re.findall(r'\b([a-z_]+)=([^\s]+)', line.split('[fd-diverge]', 1)[1]))
    return None


def game_rows(run, result):
    manifest = json.loads((run / 'manifest.json').read_text())
    raw = raw_members(run / 'wins.tar.gz')
    printed = printed_rows(run / 'batch.out')
    assert len(raw) == 2 * len(manifest['jobs']) == 2 * len(printed)
    rows = defaultdict(dict)
    names = set()
    for job in manifest['jobs']:
        name = job['name']
        assert name not in names and name in printed
        names.add(name)
        wraw, uraw = raw[f'wins/{name}.wins'], raw[f'wins/{name}.units']
        assert hashlib.sha256(wraw).hexdigest() == result['job_sha256'][name]['wins']
        assert hashlib.sha256(uraw).hexdigest() == result['job_sha256'][name]['units']
        wins, units = wraw.decode().splitlines(), uraw.decode().splitlines()
        assert len(wins) == len(units) == job['games'] == printed[name][0]
        assert sum(int(line.split()[1]) for line in units) == printed[name][1]
        deck = name.split('__', 1)[1].rsplit('_fresh_c', 1)[0]
        for offset, (win, unit) in enumerate(zip(wins, units)):
            seed, turn, digest = win.split()
            unit_seed, count = unit.split()
            assert seed == unit_seed and int(seed) == job['seed'] + offset
            assert seed not in rows[deck]
            rows[deck][seed] = {'wt': int(turn), 'digest': digest, 'units': int(count)}
    assert names == set(printed)
    return manifest, rows, printed


def main():
    receipt = json.loads((HERE / 'receipt.json').read_text())
    for name, expected in receipt['files_sha256'].items():
        assert sha256(HERE / name) == expected, name
    assert sha256(PUBLISHED / 'manifest.json') == receipt['published_manifest_sha256']
    assert sha256(PUBLISHED / 'all-games.json.gz') == receipt['published_all_games_sha256']
    with gzip.open(PUBLISHED / 'all-games.json.gz', 'rt') as stream:
        published = json.load(stream)

    full_run = HERE / 'trial-all69'
    full_meta = json.loads((full_run / 'meta.json').read_text())
    full = json.loads((full_run / 'result.json').read_text())
    assert full_meta['status'] == 'ENGINE_COMPLETE' and full_meta['engine_exit'] == 0
    assert full['status'] == 'COMPLETE' and full['games_checked'] == 69000
    assert sha256(full_run / 'manifest.json') == full['manifest_sha256']
    full_manifest, trial, full_printed = game_rows(full_run, full)
    assert len(full_manifest['jobs']) == len(full_printed) == 6900
    assert set(trial) == set(published) and len(trial) == 69
    assert all(len(rows) == 1000 for rows in trial.values())
    full_cpu = defaultdict(dict)
    full_fp = defaultdict(dict)
    full_fd = []
    with gzip.open(full_run / 'batch.err.gz', 'rt', errors='replace') as stream:
        for line in stream:
            match = CPU_RE.search(line)
            if match:
                name, gi, seed, ns, ggi, turn, fp = match.groups()
                deck = name.split('__', 1)[1].rsplit('_fresh_c', 1)[0]
                assert seed == ggi and trial[deck][seed]['wt'] == int(turn)
                assert seed not in full_cpu[deck]
                full_cpu[deck][seed], full_fp[deck][seed] = int(ns), fp
            record = fd_record(line)
            if record is not None:
                full_fd.append(record)
    assert all(set(full_cpu[deck]) == set(trial[deck]) for deck in trial)
    assert sum(map(lambda rows: sum(rows.values()), full_cpu.values())) == full['cpu_ns_mirror']
    assert full_fd == full['forecast_divergences_variant']
    changed = {}
    later_off = {}
    for deck in sorted(trial):
        old = published[deck]['old']
        baseline = published[deck]['trial']
        mirror = trial[deck]
        assert set(old) == set(baseline) == set(mirror)
        net = sum(score(mirror[s]['wt']) - score(old[s]['wt']) for s in mirror)
        assert net == full['decks'][deck]['mirror_net_turns']
        assert sum(full_cpu[deck].values()) == full['decks'][deck]['mirror_cpu_ns']
        a_early = [int(s) for s in sorted(mirror, key=int)
                   if score(mirror[s]['wt']) < score(baseline[s]['wt'])]
        a_late = [int(s) for s in sorted(mirror, key=int)
                  if score(mirror[s]['wt']) > score(baseline[s]['wt'])]
        if a_early or a_late:
            changed[deck] = {'earlier': a_early, 'later': a_late}
        old_late = [int(s) for s in sorted(mirror, key=int)
                    if score(mirror[s]['wt']) > score(old[s]['wt'])]
        if old_late:
            later_off[deck] = old_late
        for seed in mirror:
            assert full_fp[deck][seed].isdigit()
    assert changed == full['changed_win_turn_seeds']
    assert later_off == full['later_vs_original_seeds']

    old_run = HERE / 'original-edf'
    old_meta = json.loads((old_run / 'meta.json').read_text())
    old_result = json.loads((old_run / 'result.json').read_text())
    assert old_meta['status'] == 'ENGINE_COMPLETE' and old_meta['engine_exit'] == 0
    assert old_result['status'] == 'COMPLETE' and old_result['games_checked'] == 1000
    assert old_meta['source_tree'] == full_meta['source_tree'] == receipt['source_tree']
    assert old_meta['binary_sha256'] == full_meta['binary_sha256'] == receipt['binary_sha256']
    assert sha256(old_run / 'manifest.json') == old_result['manifest_sha256']
    old_manifest, old_rows, old_printed = game_rows(old_run, old_result)
    assert len(old_manifest['jobs']) == len(old_printed) == 100
    assert set(old_rows) == {EDF} and len(old_rows[EDF]) == 1000
    old_cpu, old_fp, old_fd = {}, {}, []
    with gzip.open(old_run / 'batch.err.gz', 'rt', errors='replace') as stream:
        for line in stream:
            match = CPU_RE.search(line)
            if match:
                name, gi, seed, ns, ggi, turn, fp = match.groups()
                assert seed == ggi and old_rows[EDF][seed]['wt'] == int(turn)
                assert seed not in old_cpu
                old_cpu[seed], old_fp[seed] = int(ns), fp
            record = fd_record(line)
            if record is not None:
                old_fd.append(record)
    assert set(old_cpu) == set(old_rows[EDF])
    assert sum(old_cpu.values()) == old_result['original_on_cpu_ns']
    assert not old_result['forecast_divergences_extra']
    matched_net = sum(score(trial[EDF][s]['wt']) - score(old_rows[EDF][s]['wt'])
                      for s in trial[EDF])
    matched_later = [int(s) for s in sorted(trial[EDF], key=int)
                     if score(trial[EDF][s]['wt']) > score(old_rows[EDF][s]['wt'])]
    assert matched_net == old_result['mirror_A_vs_original_on_net_turns']
    assert matched_later == old_result['mirror_A_vs_original_on_later_seeds']
    summary = json.loads((HERE / 'summary.json').read_text())
    matched_decks = dict((d, full['decks'][d]['mirror_net_turns']) for d in full['decks'])
    matched_decks[EDF] = matched_net
    assert summary['matched_deck_net_turns'] == matched_decks
    matched_later_all = dict(later_off)
    matched_later_all.pop(EDF, None)
    if matched_later:
        matched_later_all[EDF] = matched_later
    assert summary['matched_later_seeds'] == matched_later_all

    d8_run = HERE / 'depth8'
    d8_meta = json.loads((d8_run / 'meta.json').read_text())
    d8_manifest = json.loads((d8_run / 'manifest.json').read_text())
    d8_raw = raw_members(d8_run / 'wins.tar.gz')
    assert d8_meta['status'] == 'COMPLETE' and d8_meta['engine_exit'] == 0
    assert len(d8_manifest['jobs']) == 5 and len(d8_raw) == 10
    assert not d8_meta['fd_lines']
    for job in d8_manifest['jobs']:
        name = job['name']
        deck = name.split('__', 1)[1].rsplit('_', 2)[0]
        seed, turn, digest = d8_raw[f'wins/{name}.wins'].decode().split()
        unit_seed, units = d8_raw[f'wins/{name}.units'].decode().split()
        assert seed == unit_seed == str(job['seed'])
        row = d8_meta['rows'][f'{deck}:{seed}']
        assert row['d8_turn'] == int(turn) and row['digest'] == digest
        assert row['units'] == int(units)
    for deck, seeds in matched_later_all.items():
        for seed in seeds:
            key = f'{deck}:{seed}'
            assert key in d8_meta['rows']
            old_turn = old_rows[EDF][str(seed)]['wt'] if deck == EDF else published[deck]['old'][str(seed)]['wt']
            assert score(d8_meta['rows'][key]['d8_turn']) <= score(old_turn), key
    print(f'PASS: {full["games_checked"]} trial games, 1,000 matched original EDF games, '
          f'{len(d8_manifest["jobs"])} depth-8 jobs; {sum(map(len, matched_later_all.values()))} later games recover')


if __name__ == '__main__':
    main()
