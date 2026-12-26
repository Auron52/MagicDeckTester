#!/usr/bin/env python3
"""Full-count quality phase snapshot/run/qualification. AUTHORED is not admission.

Only stage/verify are read-only with respect to engines. run requires ROOT's
existing three-lock parent, explicit GO, admission and independently verified
supervision. compare never selects a finalist, adopts policy or certifies Stage5.
"""
import argparse
import datetime
import fcntl
import hashlib
import json
import math
import os
from pathlib import Path
import re
import resource
import shutil
import socket
import subprocess
import sys
import time

PRIMARY = Path('/workspaces/MagicDeckTester')
INPUT_DRIVER_SHA = '767d0332cc425da2476b298226e2f910c8ea718a79b6d2cfe2f6184878b3772e'
RECIPE_SHA = '4d7a18d26b8b5605e4846f9d334da42e4f358163d16df01256ed500027b23f9b'
MATRIX_SHA = 'c20b526d7c53b0c5933539e802f04eee48f740945129123bc3e05a4da629a498'
FLAGS = ('MTG_CANTRIPS_BUCKETS', 'MTG_CANTRIPS_CANTRIP_PRUNE',
         'MTG_CANTRIPS_SCRY_PRUNE', 'MTG_CANTRIPS_REORDER_PRUNE')
ARMS = ('base', 'buckets', 'cantrip', 'scry', 'reorder')
MEMORY = dict(rss_cap_gb=6, mem_budget_mb=8192, min_available_gib=14)
SCOPE = ('Stage5 full-count four-prune quality evidence only. No automatic finalist, '
         'policy/profile selection, GT acceptance, suite admission or clean/convergence certificate. '
         'All searched slower games require separate actual d8 budget0 recovery and diagnosis. '
         'Pooled/order-balanced ms/cpu/units are diagnostic; current baseline co-run evidence '
         'invalidates an isolated wall-saving claim.')
STRIP = ('MTG_', 'PGO_', 'DOCTEST_', 'LD_', 'MALLOC_', 'GLIBC_TUNABLES',
         'JEMALLOC_', 'TCMALLOC_', 'ASAN_', 'LSAN_', 'TSAN_', 'UBSAN_')
LOCKS = [str(PRIMARY / ('build/' + n)) for n in
         ('heavy.lock', 'cantrips-next-big.lock', 'cantrips-tail-next-big.lock')]


def need(ok, message):
    if not ok:
        raise RuntimeError(message)


def sha(path):
    h = hashlib.sha256()
    with Path(path).open('rb') as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b''):
            h.update(chunk)
    return h.hexdigest()


def read(path):
    def unique(pairs):
        out = {}
        for key, value in pairs:
            need(key not in out, 'Duplicate JSON key: ' + key)
            out[key] = value
        return out
    return json.loads(Path(path).read_text(), object_pairs_hook=unique,
                      parse_constant=lambda x: (_ for _ in ()).throw(ValueError(x)))


def write(path, value):
    with Path(path).open('x') as stream:
        stream.write(json.dumps(value, indent=2, sort_keys=True, allow_nan=False) + '\n')


def utc():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()


def relative(root, key):
    p = Path(key)
    need(not p.is_absolute() and '..' not in p.parts and key not in ('', '.'), 'Unsafe relative pin')
    return root / p


def check(pins, root):
    need(bool(pins), 'Empty pin map')
    for key, digest in pins.items():
        p = relative(root, key)
        need(p.is_file() and not p.is_symlink() and sha(p) == digest, 'Pin drift: ' + str(p))


def inventory(root):
    out = {}
    for p in sorted(root.rglob('*')):
        need(not p.is_symlink(), 'Symlink in immutable snapshot: ' + str(p))
        if p.is_file():
            out[str(p.relative_to(root))] = sha(p)
    need(out, 'Empty snapshot inventory')
    return out


def sanitized():
    # Preserve only harmless locale/tool lookup settings. Do not archive inherited
    # credentials or let an unlisted allocator/search/profiler variable reach ELF.
    safe = {k: v for k, v in os.environ.items() if k in ('PATH', 'LANG', 'LC_ALL', 'LC_CTYPE', 'TZ')}
    safe.setdefault('PATH', os.defpath)
    return safe


def normal(value, label):
    need(type(value.get('exit_code')) is int and value['exit_code'] == 0
         and value.get('normal_exit', True) is True, label + ' needs actual normal exit0')


def master_verify(master, execute=False):
    """No mutable original path is consulted after INPUT staging qualification."""
    st = read(master / 'STAGED.json')
    need(st['status'] == 'STAGED_NOT_STARTED' and st['profile_is_final'] is False
         and st['early_play_gate_passed'] is True and 0 < st['early_play_ratio'] <= 3,
         'Qualified INPUT stage and actual <=3 searched PLAY gate required')
    need(st['recipe_geometry'] == dict(training_arms=5, training_per_arm=2250, training_outcomes=11250,
         heldout_arms=2, heldout_per_arm=11200, heldout_outcomes=22400), 'INPUT geometry drift')
    check(st['pins'], master)
    for folder, expected in st['input_directories'].items():
        need(inventory(relative(master, folder)) == expected, 'Master INPUT inventory drift: ' + folder)
    need(set(st['input_directories']) == {'bin', 'lib', 'src', 'decks', 'receipts', 'recipe', 'provenance'},
         'Missing/extra immutable INPUT directory')
    need(sha(master / 'driver.py') == INPUT_DRIVER_SHA, 'Unreviewed INPUT stager')
    need(sha(master / 'recipe/prepare-prune-quality.py') == RECIPE_SHA
         and sha(master / 'recipe/provisional-suite-entry.json') == MATRIX_SHA, 'Unchanged canonical recipe/matrix required')
    need(sha(master / 'bin/mtg') == st['binary_sha256'], 'Qualified ELF bytes differ')
    need(sha(master / 'decks/Cantrips/Cantrips.profile.json') == st['original_profile_sha256'], 'Original common profile drift')
    provenance = read(master / 'provenance/index.json')
    need(set(provenance) == set(st['origin_pins']), 'Incomplete archived original input pins')
    for key, row in provenance.items():
        need(row['sha256'] == st['origin_pins'][key]
             and sha(relative(master, row['snapshot'])) == row['sha256'], 'Archived provenance drift')
    header_sha = read(master / 'receipts/qualified-pgo.json')['pins']['src/ai/HeuristicArm.h']
    headers = [row for key, row in provenance.items()
               if key.endswith('/src/ai/HeuristicArm.h') and row['sha256'] == header_sha]
    need(headers, 'Archived selected HeuristicArm source required')
    declared = set(re.findall(r'"(MTG_CANTRIPS_[A-Z0-9_]+)"',
                             relative(master, headers[0]['snapshot']).read_text()))
    need(declared == set(FLAGS) == set(st['candidate_flags'])
         and all(type(v) is bool for v in st['candidate_flags'].values()), 'Additional/unreviewed Cantrips lever')
    q = read(master / 'receipts/qualified-functional.json')
    need(q['source_tree'] == st['source_tree'] and q['test_tree'] == st['test_tree']
         and q['status'] == 'FRESH_FUNCTIONAL_QUALIFICATION_PASS' and q['all_checks_passed'] is True
         and q['mode'] == 'private' and q['full_convergence'] is False, 'Functional qualification drift')
    cost = read(master / 'receipts/early-play-comparison.json')
    need(cost['status'] == 'PRELIMINARY_ACTUAL_SEARCHED_PLAY_COST'
         and cost['source_tree'] == st['source_tree'] and cost['test_tree'] == st['test_tree']
         and cost['within_three_times'] is True and cost['candidate_over_hinata'] == st['early_play_ratio']
         and cost['same_binary_sha256'] == st['binary_sha256']
         and cost['preliminary_decision'] == 'WITHIN_RANGE_CONTINUE_QUALITY', 'Actual PLAY qualification drift')
    if execute:
        # This is the pinned engine-free INPUT verifier, not the manifest generator.
        subprocess.run([sys.executable, str(master / 'driver.py'), 'verify', str(master)],
                       check=True, cwd=master, env=sanitized(), capture_output=True, text=True)
    return st


def expected_manifest(matrix, phase, arms):
    need(phase in ('train', 'heldout'), 'Unknown phase')
    need(arms == list(ARMS) if phase == 'train' else
         len(arms) == 2 and arms[0] == 'base' and arms[1] in ARMS[1:], 'Wrong arms/new lever')
    tier, seed_start, full, row_count = ('regression', 97100001, 2250, 5) if phase == 'train' else ('overnight', 97200001, 11200, 16)
    rows = matrix['tiers'][tier]['rows']
    need(len(rows) == row_count and sum(r[3] for r in rows) == matrix['tiers'][tier]['games'] == full, 'Trimmed rows/counts')
    jobs, cells = [], []
    for ri, (deck, depth, old_seed, games, budget) in enumerate(rows):
        cell = f'{"2hg" if deck.endswith("2hg") else "std"}_d{depth}_r{ri}'
        cells.append(dict(cell=cell, depth=depth, budget_ms=budget, games_per_arm=games, source_row_seed=old_seed))
        for off in range(0, games, 16):
            rotate = (off // 16 + ri) % len(arms)
            for arm in arms[rotate:] + arms[:rotate]:
                bits = [i < ARMS.index(arm) for i in range(4)]
                job = dict(name=f'{arm}__{cell}_{off}', deck='decks/Cantrips/Cantrips.cod',
                    profile='decks/Cantrips/Cantrips.profile.json', depth=depth, budget_ms=budget,
                    games=min(16, games-off), seed=seed_start+ri*10000+off, game_index=off,
                    max_turns=8, ignore_play_profile=True, same_seed_inflight=0, flags=dict(zip(FLAGS, bits)))
                if deck.endswith('2hg'):
                    job.update(starting_life=30, opponent_heads=2)
                jobs.append(job)
    return dict(jobs=jobs), cells, full


def manifest_verify(master, manifest_path, receipt_path):
    st = master_verify(master)
    rec = read(receipt_path); manifest = read(manifest_path)
    need(rec['status'] == 'STAGED_NOT_STARTED' and rec['source_tree'] == st['source_tree'], 'Wrong manifest source/status')
    need(rec['source_matrix_sha256'] == MATRIX_SHA and rec['preparation_driver_sha256'] == RECIPE_SHA
         and rec['qualification_sha256'] == sha(master / 'receipts/qualified-functional.json')
         and rec['manifest_sha256'] == sha(manifest_path), 'Manifest receipt provenance mismatch')
    need(rec['all_checks_passed'] is False and rec['heldout_disjoint_from_train'] is True, 'Invalid preparation receipt')
    expected, cells, full = expected_manifest(read(master / 'recipe/provisional-suite-entry.json'), rec['phase'], rec['arms'])
    need(manifest == expected and rec['cells'] == cells and rec['games_per_arm'] == full
         and rec['jobs'] == len(expected['jobs']) and rec['rows'] == len(cells)
         and rec['outcomes'] == full * len(rec['arms']), 'Full canonical geometry/rotation/identities required')
    canonical = 'prune-quality-' + rec['phase'] + '.manifest.json'
    need(manifest_path.name == canonical and receipt_path.name == canonical.replace('.json', '.receipt.json'), 'Canonical generated filenames required')
    return st, rec


def runtime_prefix(master, runtime):
    row = runtime['libraries']['mtg']; original = runtime['command_prefix']['mtg']
    original_root = Path(original[-1]).parent.parent
    expected = [str(original_root / 'lib' / row['loader_name']), '--inhibit-cache',
                '--library-path', str(original_root / 'lib'), str(original_root / 'bin/mtg')]
    need(original == expected and Path(row['loader_name']).name == row['loader_name'], 'Unreviewed loader command prefix')
    for name, origin in row['paths'].items():
        need(Path(name).name == name and sha(master / 'lib' / name) == row['pins'][origin], 'Staged closure library drift')
    return [str(master / 'lib' / row['loader_name']), '--inhibit-cache', '--library-path',
            str(master / 'lib'), str(master / 'bin/mtg')]


def stage(master, manifest_path, receipt_path, dest):
    master, manifest_path, receipt_path = master.resolve(), manifest_path.resolve(), receipt_path.resolve()
    dest = dest.absolute()
    need(not dest.exists() and not dest.is_symlink() and dest.parent.is_dir(), 'NEW phase with existing parent required; never overwrite/resume')
    dest = dest.resolve()
    need(master != dest and master not in dest.parents and dest not in master.parents, 'Phase must be separate from immutable master')
    st, rec = manifest_verify(master, manifest_path, receipt_path)
    master_verify(master, execute=True)
    source_inputs = dict(master_stage_sha256=sha(master / 'STAGED.json'),
        manifest_sha256=sha(manifest_path), receipt_sha256=sha(receipt_path), master_runtime_sha256=sha(master / 'runtime.json'))
    dest.mkdir()
    for key, digest in {**st['pins'], 'STAGED.json': source_inputs['master_stage_sha256']}.items():
        source = relative(master, key); target = relative(dest / 'input', key)
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(source, target)
        need(sha(target) == digest, 'Snapshot copy drift: ' + key)
    for source, name in ((manifest_path, 'manifest.json'), (receipt_path, 'manifest.receipt.json'),
                         (Path(__file__).resolve(), 'driver.py')):
        shutil.copy2(source, dest / name)
    runtime = read(dest / 'input/runtime.json')
    prefix = runtime_prefix(dest / 'input', runtime)
    write(dest / 'runtime.json', dict(command_prefix=prefix, original_runtime_sha256=source_inputs['master_runtime_sha256'],
                                    input_master_sha256=source_inputs['master_stage_sha256']))
    immutable = inventory(dest)
    staged = dict(status='STAGED_NOT_STARTED', utc=utc(), phase=rec['phase'], arms=rec['arms'],
        source_tree=st['source_tree'], test_tree=st['test_tree'], source_commit=st['source_commit'],
        binary_sha256=st['binary_sha256'], profile_is_final=False, runner_memory=MEMORY,
        original_master=str(master), original_manifest=str(manifest_path), original_receipt=str(receipt_path),
        **source_inputs, pins=immutable, input_inventory=inventory(dest / 'input'),
        jobs=rec['jobs'], outcomes=rec['outcomes'], games_per_arm=rec['games_per_arm'], scope=SCOPE,
        all_checks_passed=False, overall_certificate=False)
    master_verify(master, execute=True)
    need(sha(master / 'STAGED.json') == source_inputs['master_stage_sha256']
         and sha(manifest_path) == source_inputs['manifest_sha256'] and sha(receipt_path) == source_inputs['receipt_sha256'],
         'Original immutable stage/manifest drift while copying')
    write(dest / 'STAGED.json', staged)
    for key in immutable:
        p = dest / key
        p.chmod(0o555 if '/bin/' in str(p) or '/lib/' in str(p) else 0o444)
    (dest / 'STAGED.json').chmod(0o444)
    for p in sorted((p for p in (dest / 'input').rglob('*') if p.is_dir()), reverse=True):
        p.chmod(0o555)
    (dest / 'input').chmod(0o555)
    verify(dest, execute=True)
    print(json.dumps({k: v for k, v in staged.items() if k not in ('pins', 'input_inventory')}, indent=2))


def verify(dest, execute=False):
    st = read(dest / 'STAGED.json'); check(st['pins'], dest)
    need(sha(Path(__file__).resolve()) == st['pins']['driver.py'], 'Use phase pinned driver')
    need(inventory(dest / 'input') == st['input_inventory'], 'Copied master input inventory drift')
    master = master_verify(dest / 'input', execute=execute)
    need(sha(dest / 'input/STAGED.json') == st['master_stage_sha256']
         and sha(dest / 'input/runtime.json') == st['master_runtime_sha256']
         and master['source_tree'] == st['source_tree'] and master['test_tree'] == st['test_tree'], 'Selected source/master drift')
    rec = read(dest / 'manifest.receipt.json')
    expected, cells, full = expected_manifest(read(dest / 'input/recipe/provisional-suite-entry.json'), st['phase'], st['arms'])
    need(read(dest / 'manifest.json') == expected and sha(dest / 'manifest.json') == st['manifest_sha256']
         and sha(dest / 'manifest.receipt.json') == st['receipt_sha256'] and rec['cells'] == cells
         and rec['games_per_arm'] == full and st['outcomes'] == full * len(st['arms'])
         and st['jobs'] == len(expected['jobs']) and st['runner_memory'] == MEMORY, 'Phase geometry drift')
    need(read(dest / 'runtime.json')['command_prefix'] == runtime_prefix(dest / 'input', read(dest / 'input/runtime.json')),
         'Explicit staged runtime prefix drift')
    return st


def environment(dest):
    env = sanitized()
    env.update(MTG_HEURISTIC_DEFAULTS_FILE=str(dest / 'input/src/ai/data/heuristic_defaults.env'),
        MTG_DUMP_WINS='1', MTG_DUMP_UNITS='1', MTG_ESC_SKIP_LOG='1', MTG_FLAG_NONCONV='1', MTG_FD_ORACLE='1',
        MTG_RSS_CAP_GB='6', MTG_MEM_BUDGET_MB='8192')
    return env


def control_environment(env):
    return {k: v for k, v in env.items() if k.startswith(STRIP)}


def argv_for(dest, workers):
    return read(dest / 'runtime.json')['command_prefix'] + ['--batch', str(dest / 'manifest.json'),
        '--threads', str(workers), '--gate-probe', '--game-log-dir', str(dest / 'wins')]


def locks_held_by(pid):
    lines = Path('/proc/locks').read_text().splitlines()
    for lock in LOCKS:
        s = Path(lock).stat()
        identity = (os.major(s.st_dev), os.minor(s.st_dev), s.st_ino)
        found = False
        for line in lines:
            fields = line.split()
            if len(fields) < 8 or fields[1:4] != ['FLOCK', 'ADVISORY', 'WRITE'] or fields[4] != str(pid):
                continue
            dev = fields[5].split(':')
            if (int(dev[0], 16), int(dev[1], 16), int(dev[2])) == identity:
                found = True
        need(found, f'Exact ROOT parent PID {pid} must hold {lock}')
        with open(lock, 'a') as stream:
            try:
                fcntl.flock(stream, fcntl.LOCK_EX | fcntl.LOCK_NB)
            except BlockingIOError:
                pass
            else:
                raise RuntimeError('Required lock is not held: ' + lock)


def admission(dest, path, workers):
    adm = read(path); digest = sha(dest / 'STAGED.json')
    need(adm['owner'] == '/root' and adm['admitted'] is True and adm['stage_sha256'] == digest
         and type(adm['workers']) is int and adm['workers'] == workers, 'Fresh ROOT full-affinity admission required')
    parent = read(dest / 'ROOT_PARENT.json'); go = read(dest / 'ROOT_GO.json')
    pid = os.getppid()
    need(adm['root_parent_pid'] == parent['pid'] == go['parent_pid'] == pid
         and parent['stage_sha256'] == go['stage_sha256'] == digest and go['owner'] == '/root'
         and go['admission_sha256'] == sha(path), 'Existing generic ROOT parent and explicit monitored GO required')
    need(parent['status'] == 'PARENT_LOCKS_HELD_AWAITING_MONITORED_GO'
         and parent['held_lock_paths'] == LOCKS and adm['held_lock_paths'] == LOCKS[1:]
         and adm['additional_global_heavy_lock'] == LOCKS[0], 'All three existing ROOT locks required')
    for key in ('completion_waiter_evidence', 'separate_two_hour_timer_evidence', 'ownership_timer_evidence',
                'box_load_evidence', 'same_type_backup'):
        need(bool(adm[key]), 'ROOT must independently verify ' + key)
    locks_held_by(pid)
    timer = read(dest / 'ROOT_2H_NEXT.json')
    need(timer['interval_seconds'] == 7200 and type(timer['pid']) is int
         and Path('/proc/' + str(timer['pid'])).is_dir(), 'Verified separate live2h timer required')
    return adm


def loader_rows(out, runtime, library_root):
    # The interpreter's LEFT alias may be absolute. Only aliases already in the
    # qualified runtime record normalize; every RIGHT resolved path stays staged.
    aliases = {runtime['interpreter']}
    aliases.update(m[1] for m in re.finditer(r'^\s*(/\S+) \(0x[0-9a-f]+\)', runtime['ldd'], re.M)
                   if Path(m[1]).name == runtime['loader_name'])
    rows = {}
    for line in out.splitlines():
        if re.fullmatch(r'\s*linux-vdso\.so\.\d+ \(0x[0-9a-f]+\)\s*', line):
            continue
        m = re.fullmatch(r'\s*(\S+) => (/\S+) \(0x[0-9a-f]+\)\s*', line)
        direct = re.fullmatch(r'\s*(/\S+) \(0x[0-9a-f]+\)\s*', line)
        need(m is not None or direct is not None, 'Unparsed ELF loader closure line: ' + line)
        name, raw = (m[1], m[2]) if m else (Path(direct[1]).name, direct[1])
        if name.startswith('/'):
            need(name in aliases and Path(name).name == runtime['loader_name'], 'Unreviewed absolute loader alias')
            name = runtime['loader_name']
        need(name not in rows and Path(raw).parent == library_root, 'Non-staged/duplicate runtime library: ' + raw)
        rows[name] = raw
    return rows


def loader_check(dest, env):
    prefix = read(dest / 'runtime.json')['command_prefix']
    command = prefix[:-1] + ['--list', prefix[-1]]
    before = time.monotonic()
    child = subprocess.Popen(command, cwd=dest / 'input', env=env, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
    out, err = child.communicate()
    value = dict(pid=child.pid, parent_pid=os.getpid(), argv=command, utc=utc(), exit_code=child.returncode,
                 normal_exit=child.returncode >= 0, stdout=out, stderr=err, wall_seconds=time.monotonic()-before)
    write(dest / 'LOADER.json', value)
    normal(value, 'Actual staged ELF --list')
    need(not err.strip() and 'not found' not in out, 'Loader closure unresolved/diagnostic')
    runtime = read(dest / 'input/runtime.json')['libraries']['mtg']
    actual = {}
    for name, raw in loader_rows(out, runtime, dest / 'input/lib').items():
        path = Path(raw).resolve()
        need(path.parent == (dest / 'input/lib').resolve(), 'Library escaped staged closure: ' + raw)
        actual[name] = dict(path=str(path), sha256=sha(path))
    expected = {name: dict(path=str(dest / 'input/lib' / name), sha256=runtime['pins'][origin])
                for name, origin in runtime['paths'].items()}
    need(actual == expected, 'Actual --list differs from full qualified staged library closure')
    write(dest / 'LOADER_VERIFIED.json', dict(utc=utc(), closure=actual, loader_sha256=sha(prefix[0]),
          binary_sha256=sha(prefix[-1]), loader_receipt_sha256=sha(dest / 'LOADER.json')))


def run(dest, admission_path):
    st = verify(dest, execute=True)
    need(not any((dest / n).exists() for n in ('STARTED.json', 'wins', 'LOADER.json', 'RUNNER_COMPLETE.json')),
         'Never rerun/resume failed or started phase; preserve evidence and choose NEW phase')
    workers = int(subprocess.check_output(['nproc'], text=True, env=sanitized()).strip())
    adm = admission(dest, admission_path, workers)
    mem = {k: int(v.split()[0]) for k, v in (line.split(':', 1) for line in Path('/proc/meminfo').read_text().splitlines())}
    need(mem['MemAvailable'] / 1024**2 >= MEMORY['min_available_gib'], 'At least14GiB actual available memory required')
    env = environment(dest); argv = argv_for(dest, workers)
    shutil.copy2(admission_path, dest / 'ADMISSION.json')
    write(dest / 'STARTED.json', dict(utc=utc(), pid=os.getpid(), parent_pid=os.getppid(), hostname=socket.gethostname(),
        stage_sha256=sha(dest / 'STAGED.json'), admission_sha256=sha(admission_path), workers=workers,
        argv=argv, cwd=str(dest / 'input'), env=control_environment(env), full_environment=env,
        memory_kib=mem, proc_loadavg=Path('/proc/loadavg').read_text(), stack_limit=resource.getrlimit(resource.RLIMIT_STACK),
        root_parent_sha256=sha(dest / 'ROOT_PARENT.json'), root_go_sha256=sha(dest / 'ROOT_GO.json'),
        timer_start=read(dest / 'ROOT_2H_NEXT.json'), scope=SCOPE))
    loader_check(dest, env)
    # Revalidate inputs and exact parent locks after loader inspection, before games.
    verify(dest); admission(dest, admission_path, workers)
    (dest / 'wins').mkdir()
    begin = time.monotonic()
    with (dest / 'batch.stdout').open('x') as stdout, (dest / 'batch.stderr').open('x') as stderr:
        child = subprocess.Popen(argv, cwd=dest / 'input', env=env, stdout=stdout, stderr=stderr)
        write(dest / 'ENGINE_STARTED.json', dict(pid=child.pid, parent_pid=os.getpid(), utc=utc(), argv=argv,
              stage_sha256=sha(dest / 'STAGED.json')))
        rc = child.wait()
    write(dest / 'ENGINE_EXIT.json', dict(exit_code=rc, normal_exit=rc >= 0, pid=child.pid,
          utc=utc(), stage_sha256=sha(dest / 'STAGED.json'), wall_seconds=time.monotonic()-begin))
    verify(dest, execute=True); locks_held_by(os.getppid())
    output_names = ('STARTED.json', 'ADMISSION.json', 'ROOT_PARENT.json', 'ROOT_GO.json', 'LOADER.json',
                    'LOADER_VERIFIED.json', 'ENGINE_STARTED.json', 'ENGINE_EXIT.json', 'batch.stdout', 'batch.stderr')
    outputs = {name: sha(dest / name) for name in output_names}
    outputs.update({'wins/' + key: value for key, value in inventory(dest / 'wins').items()})
    write(dest / 'RUNNER_COMPLETE.json', dict(status='NORMAL_RUNNER_COMPLETION', exit_code=rc,
          normal_exit=rc >= 0, utc=utc(), pid=os.getpid(), parent_pid=os.getppid(),
          stage_sha256=sha(dest / 'STAGED.json'), output_pins=outputs))
    raise SystemExit(rc if rc >= 0 else 1)


def fold_case(digests):
    value = 1469598103934665603
    for digest in digests:
        for octet in int(digest, 16).to_bytes(8, 'little'):
            value = ((value ^ octet) * 1099511628211) & ((1 << 64) - 1)
    return f'{value:016x}'


def parse_stream(err, tag, regex, fields):
    rows = {}
    for match in re.finditer(regex, err):
        name, gi, *tail = match.groups(); key = (name, int(gi))
        need(key not in rows, 'Duplicate streamed ' + tag + ' identity')
        rows[key] = fields(tail)
    need(err.count('[' + tag + ']') == len(rows), 'Malformed streamed ' + tag)
    return rows


def physical_results(dest, st, started):
    jobs = read(dest / 'manifest.json')['jobs']
    out, err = ((dest / name).read_text() for name in ('batch.stdout', 'batch.stderr'))
    footers = re.findall(r'^=== BATCH done \((\d+) jobs, (\d+) games\) ===$', out, re.M)
    need(footers == [(str(st['jobs']), str(st['outcomes']))] and '=== GATE PROBE ===' in out, 'Incomplete/extra batch footer')
    need(not re.search(r'SWALLOWED:|terminate called|std::bad_alloc|MEMORY.*ABORT|ABANDONED|BACKSTOP|output.*(?:fail|error)', err, re.I),
         'Runtime health failure/abandoned output')
    need(re.findall(r'^\[batch\] workers=(\d+) ', err, re.M) == [str(started['workers'])], 'Actual worker mismatch')
    need(err.count('[play] ') == len(jobs), 'Extra/missing effective play settings')
    records = {}
    pattern = r'^(\S+): played=(\d+) avg=([\d.]+) digest=([0-9a-f]{16}) ms=(\d+) units=(\d+) cpu=(\d+)(?: free_avg=[\d.]+ extra_avg=[\d.]+)?$'
    for m in re.finditer(pattern, out, re.M):
        name, n, avg, dg, ms, units, cpu = m.groups()
        need(name not in records, 'Duplicate summary')
        records[name] = dict(played=int(n), average=float(avg), digest=dg, ms=int(ms), units=int(units), cpu=int(cpu))
    need(len(re.findall(r'^\S+: played=', out, re.M)) == len(records)
         and set(records) == {j['name'] for j in jobs}, 'Malformed/missing/extra summaries')
    gdg = parse_stream(err, 'gdg', r'\[gdg\] job=(\S+) gi=(\d+) wt=(-?\d+) dg=([0-9a-f]{16}) u=(\d+)(?=\n|$)',
                       lambda t: (int(t[0]), t[1], int(t[2])))
    win = parse_stream(err, 'win', r'\[win\] job=(\S+) gi=(\d+) wt=(-?\d+)(?=\n|$)', lambda t: int(t[0]))
    physical, keys, file_names = [], set(), set()
    for job in jobs:
        name, off, n = job['name'], job['game_index'], job['games']
        settings = re.findall(r'^\[play\] ' + re.escape(name) + r' depth=(\d+) budget=(\d+)ms source=(\S+) provider=(\S+)(.*)$', err, re.M)
        need(settings == [(str(job['depth']), str(job['budget_ms']), 'cli(--ignore-play-profile)', 'Cantrips', '')],
             'Effective settings/provider mismatch: ' + name)
        tables = []
        for ext, count in (('wins', 3), ('units', 2)):
            file_names.add(name + '.' + ext); table = {}
            for line in (dest / 'wins' / (name + '.' + ext)).read_text().splitlines():
                if not line.strip() or line.startswith('#'):
                    continue
                parts = line.split()
                need(len(parts) == count, 'Malformed persisted ' + ext)
                gi = int(parts[0]); need(gi not in table, 'Duplicate persisted identity')
                table[gi] = (int(parts[1]), parts[2]) if ext == 'wins' else int(parts[1])
            need(set(table) == set(range(off, off+n)), 'Global gi coverage mismatch: ' + name)
            tables.append(table)
        wins, units = tables
        arm, rest = name.split('__'); fmt = '2hg' if rest.startswith('2hg_') else 'std'
        row = int(re.search(r'_r(\d+)_', name)[1])
        for gi, (wt, dg) in sorted(wins.items()):
            need((wt == -1 or 1 <= wt <= 8) and re.fullmatch('[0-9a-f]{16}', dg) and units[gi] >= 0,
                 'Invalid physical turn/digest/work')
            key = (name, gi); keys.add(key)
            need(gdg.get(key) == (wt, dg, units[gi]) and win.get(key) == wt, 'Persisted/streamed physical disagreement')
            physical.append(dict(job=name, arm=arm, format=fmt, deck='cantrips2hg' if fmt == '2hg' else 'cantrips',
                depth=job['depth'], budget_ms=job['budget_ms'], row=row, game_index=gi,
                physical_seed=job['seed'] + gi-off, row_seed=job['seed']-off,
                turn=wt, score=wt if wt > 0 else 9, digest=dg, units=units[gi]))
        rec = records[name]
        need(rec['played'] == n and rec['units'] == sum(units.values()), 'Physical count/work aggregate mismatch')
        need(abs(rec['average'] - sum(wt if wt > 0 else 9 for wt, dg in wins.values()) / n) <= 0.000051,
             'Loss-penalized average mismatch')
        need(rec['digest'] == fold_case(wins[gi][1] for gi in range(off, off+n)), 'FNV case digest mismatch')
        need(rec['ms'] >= 0 and rec['cpu'] >= 0, 'Invalid timing')
    need(len(physical) == st['outcomes'] and set(gdg) == set(win) == keys, 'Extra/missing physical outcomes')
    need(set(p.name for p in (dest / 'wins').iterdir()) == file_names, 'Extra/partial/abandoned/missing persisted output')
    flags = {tag: re.findall(r'\[' + tag + r'\][^\n]*(?:\n|$)', err) for tag in ('nonconv', 'fd-diverge')}
    need(sum(r['ms'] for r in records.values()) > 0 and sum(r['cpu'] for r in records.values()) > 0, 'Missing aggregate actual timing')
    return jobs, records, physical, flags


def paired_analysis(jobs, records, physical, arms):
    indexed = {(r['arm'], r['row'], r['game_index']): r for r in physical}
    pairs, aggregate = [], {}
    for current in physical:
        if current['arm'] == 'base':
            continue
        base = indexed['base', current['row'], current['game_index']]
        need(base['physical_seed'] == current['physical_seed'] and base['depth'] == current['depth']
             and base['budget_ms'] == current['budget_ms'] and base['format'] == current['format'], 'Unpaired physical identity')
        delta = current['score'] - base['score']
        pair = {k: current[k] for k in ('arm', 'format', 'deck', 'depth', 'budget_ms', 'row', 'row_seed', 'game_index', 'physical_seed')}
        pair.update(base_job=base['job'], arm_job=current['job'], baseline_turn=base['turn'], arm_turn=current['turn'],
            baseline_score=base['score'], arm_score=current['score'], loss_penalized_turn_delta=delta,
            baseline_digest=base['digest'], arm_digest=current['digest'], digest_changed=base['digest'] != current['digest'],
            baseline_units=base['units'], arm_units=current['units'], units_delta=current['units']-base['units'])
        pairs.append(pair)
        for label in (f"{current['arm']}/ALL", f"{current['arm']}/{current['deck']}",
                      f"{current['arm']}/{current['deck']}/d{current['depth']}", f"{current['arm']}/d{current['depth']}"):
            acc = aggregate.setdefault(label, dict(games=0, baseline_score_sum=0, arm_score_sum=0, delta_sum=0,
                faster=0, slower=0, equal=0, digest_changed=0, baseline_units=0, arm_units=0))
            acc['games'] += 1; acc['baseline_score_sum'] += base['score']; acc['arm_score_sum'] += current['score']
            acc['delta_sum'] += delta; acc['faster'] += delta < 0; acc['slower'] += delta > 0; acc['equal'] += delta == 0
            acc['digest_changed'] += pair['digest_changed']; acc['baseline_units'] += base['units']; acc['arm_units'] += current['units']
    for acc in aggregate.values():
        acc.update(mean_delta=acc['delta_sum']/acc['games'], baseline_average=acc['baseline_score_sum']/acc['games'],
                   arm_average=acc['arm_score_sum']/acc['games'], aggregate_noninferior=acc['delta_sum'] <= 0)
    positions = {j['name']: i for i, j in enumerate(jobs)}
    byname = {j['name']: j for j in jobs}; balanced = {}
    for arm in arms[1:]:
        strata = [dict(jobs=0, games=0, base_ms=0, arm_ms=0, base_cpu=0, arm_cpu=0, base_units=0, arm_units=0) for _ in range(2)]
        for job in jobs:
            if not job['name'].startswith(arm + '__'):
                continue
            base_name = 'base__' + job['name'].split('__')[1]
            need({k: v for k, v in job.items() if k not in ('name', 'flags')} ==
                 {k: v for k, v in byname[base_name].items() if k not in ('name', 'flags')}, 'Unbalanced settings')
            acc = strata[0 if positions[base_name] < positions[job['name']] else 1]
            acc['jobs'] += 1; acc['games'] += job['games']
            for metric in ('ms', 'cpu', 'units'):
                acc['base_' + metric] += records[base_name][metric]
                acc['arm_' + metric] += records[job['name']][metric]
        metrics = {}
        for metric in ('ms', 'cpu', 'units'):
            ratios = [s['arm_' + metric]/s['base_' + metric] if s['base_' + metric] else None for s in strata]
            den = sum(s['base_' + metric] for s in strata); num = sum(s['arm_' + metric] for s in strata)
            metrics[metric] = dict(naive_ratio=num/den if den else None, base_first_ratio=ratios[0], arm_first_ratio=ratios[1],
                balanced_ratio=math.sqrt(ratios[0]*ratios[1]) if None not in ratios and metric != 'units' else (num/den if den and metric == 'units' else None))
        balanced[arm] = dict(strata=strata, metrics=metrics, diagnostic_only=True, isolated_wall_savings_claim_valid=False)
    return pairs, aggregate, balanced


def compare(dest, launcher_exit, timer_exit):
    st = verify(dest, execute=True); stage_sha = sha(dest / 'STAGED.json')
    need(not (dest / 'comparison.json').exists(), 'Never overwrite completed/failed comparison evidence')
    started = read(dest / 'STARTED.json'); runner = read(dest / 'RUNNER_COMPLETE.json')
    engine = read(dest / 'ENGINE_EXIT.json'); parent = read(dest / 'ROOT_PARENT_COMPLETE.json')
    launch = read(launcher_exit); timer = read(timer_exit)
    need(launcher_exit.resolve() == (dest / 'launcher-exit.json').resolve(), 'Existing separate timer expects phase/launcher-exit.json')
    need(timer_exit.resolve() == (dest / 'timer-exit.json').resolve(), 'Preserve actual separate timer tool receipt in phase/timer-exit.json')
    for label, value in (('Engine', engine), ('Runner', runner), ('ROOT parent', parent), ('Actual ROOT tool launcher', launch), ('Actual separate2h timer tool exit', timer)):
        normal(value, label)
        need(value['stage_sha256'] == stage_sha, label + ' receipt bound to other phase')
    need(type(launch.get('pid')) is int and launch['pid'] == parent['pid'] == started['parent_pid']
         and bool(launch.get('observation') or launch.get('observed_by') or launch.get('observed_via')),
         'ROOT actual tool launcher exit needs observed PID/binding and observation source')
    need(type(timer.get('pid')) is int and timer['pid'] == started['timer_start']['pid']
         and bool(timer.get('observation') or timer.get('observed_by') or timer.get('observed_via'))
         and timer['launcher_exit_sha256'] == sha(launcher_exit), 'Observe separate timer actual exit after exact launcher receipt')
    need(not Path('/proc/' + str(timer['pid'])).exists(), 'Separate timer must actually finish before final pins/compare')
    check(runner['output_pins'], dest)
    need(runner['status'] == 'NORMAL_RUNNER_COMPLETION' and runner['pid'] == started['pid']
         and engine['pid'] == read(dest / 'ENGINE_STARTED.json')['pid']
         and runner['parent_pid'] == started['parent_pid'] and started['stage_sha256'] == stage_sha,
         'Actual engine/runner PID identities differ')
    adm = read(dest / 'ADMISSION.json')
    need(sha(dest / 'ADMISSION.json') == started['admission_sha256'] == parent['admission_sha256']
         and adm['owner'] == '/root' and adm['admitted'] is True and adm['stage_sha256'] == stage_sha
         and adm['root_parent_pid'] == started['parent_pid']
         and adm['held_lock_paths'] == LOCKS[1:] and adm['additional_global_heavy_lock'] == LOCKS[0]
         and adm['workers'] == started['workers'] and started['argv'] == argv_for(dest, started['workers'])
         and started['cwd'] == str(dest / 'input') and started['env'] == control_environment(environment(dest))
         and control_environment(started['full_environment']) == started['env']
         and set(started['full_environment']) <= set(started['env']) | {'PATH', 'LANG', 'LC_ALL', 'LC_CTYPE', 'TZ'},
         'Actual invocation/admission mismatch')
    need(started['root_parent_sha256'] == sha(dest / 'ROOT_PARENT.json')
         and started['root_go_sha256'] == sha(dest / 'ROOT_GO.json'), 'Parent/GO changed')
    engine_started = read(dest / 'ENGINE_STARTED.json')
    need(engine_started['argv'] == started['argv'] and engine_started['parent_pid'] == started['pid']
         and engine_started['stage_sha256'] == stage_sha, 'Actual engine invocation/PID drift')
    closure = read(dest / 'LOADER_VERIFIED.json'); loader = read(dest / 'LOADER.json')
    normal(loader, 'Actual loader')
    prefix = read(dest / 'runtime.json')['command_prefix']
    runtime = read(dest / 'input/runtime.json')['libraries']['mtg']
    expected_closure = {name: dict(path=str(dest / 'input/lib' / name), sha256=runtime['pins'][origin])
                        for name, origin in runtime['paths'].items()}
    parsed_closure = {name: dict(path=str(Path(raw).resolve()), sha256=sha(raw))
                      for name, raw in loader_rows(loader['stdout'], runtime, dest / 'input/lib').items()}
    need(loader['argv'] == prefix[:-1] + ['--list', prefix[-1]] and loader['parent_pid'] == started['pid']
         and type(loader['pid']) is int and not loader['stderr'].strip()
         and closure['loader_receipt_sha256'] == sha(dest / 'LOADER.json')
         and closure['loader_sha256'] == sha(prefix[0]) and closure['binary_sha256'] == st['binary_sha256']
         and closure['closure'] == parsed_closure == expected_closure, 'Actual loader closure/verification drift')
    jobs, records, physical, flags = physical_results(dest, st, started)
    pairs, aggregate, balanced = paired_analysis(jobs, records, physical, st['arms'])
    slower = [p for p in pairs if p['depth'] > 0 and p['loss_penalized_turn_delta'] > 0]
    flagged = any(flags.values())
    final = inventory(dest)
    result = dict(status='FULL_PHYSICAL_QUALITY_PHASE_COMPLETE_REQUIRES_REVIEW', utc=utc(), scope=SCOPE,
        phase=st['phase'], arms=st['arms'], source_tree=st['source_tree'], test_tree=st['test_tree'],
        binary_sha256=st['binary_sha256'], stage_sha256=stage_sha, master_stage_sha256=st['master_stage_sha256'],
        launcher_exit_sha256=sha(launcher_exit), separate_timer_exit_sha256=sha(timer_exit),
        jobs=records, physical_outcomes=physical, all_pairs_vs_base=pairs, aggregates=aggregate,
        searched_slower_games=slower, searched_slower_count=len(slower), actual_d8_budget0_recovery='UNRUN_BY_THIS_PHASE',
        balanced_diagnostics=balanced, mismatch_flags=flags,
        mismatch_counts={k: len(v) for k, v in flags.items()}, mismatch_flags_clean=not flagged,
        clean_certificate=False, all_checks_passed=False, overall_certificate=False,
        finalist_selected=False, policy_adopted=False, suite_admitted=False, profile_is_final=False,
        next_action='ROOT inspect every changed game and all flags; actually recover/diagnose every searched slower game at d8 budget0; review per-deck net<=0. Then explicitly select ONE finalist for separately staged heldout, or repair and requalify.',
        final_pins=final)
    verify(dest, execute=True); check(final, dest)
    write(dest / 'comparison.json', result)
    print(json.dumps({k: v for k, v in result.items() if k not in ('jobs', 'physical_outcomes', 'all_pairs_vs_base', 'searched_slower_games', 'final_pins', 'mismatch_flags')}, indent=2))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest='command', required=True)
    p = sub.add_parser('stage')
    for name in ('master', 'manifest', 'receipt', 'destination'):
        p.add_argument(name, type=Path)
    p = sub.add_parser('verify'); p.add_argument('phase', type=Path)
    p = sub.add_parser('run'); p.add_argument('phase', type=Path); p.add_argument('--admission', required=True, type=Path)
    p = sub.add_parser('compare'); p.add_argument('phase', type=Path)
    p.add_argument('--launcher-exit', required=True, type=Path); p.add_argument('--timer-exit', required=True, type=Path)
    args = parser.parse_args()
    if args.command == 'stage':
        stage(args.master, args.manifest, args.receipt, args.destination)
    elif args.command == 'verify':
        verify(args.phase.resolve(), execute=True); print('IMMUTABLE_FULL_COUNT_PHASE_VERIFIED; RUNTIME_NOT_CERTIFIED')
    elif args.command == 'run':
        run(args.phase.resolve(), args.admission.resolve())
    else:
        compare(args.phase.resolve(), args.launcher_exit.resolve(), args.timer_exit.resolve())


if __name__ == '__main__':
    main()
