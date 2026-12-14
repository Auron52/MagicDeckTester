"""Read forecast-divergence stderr records despite concurrent line interleaving."""

import re


FIELDS = ('seed', 'job', 'gi', 'realized_win', 'predicted_win', 'proven_at_turn')
CONTINUATION = re.compile(r'^(old|trial)__\S+ gi=\d+ realized_win=')


def read_forecast_divergences(directory):
    records = []
    repairs = []
    for path in sorted(directory.glob('batch*.err')):
        with path.open() as stream:
            line_no = 0
            while line := stream.readline():
                line_no += 1
                if '[fd-diverge]' not in line:
                    continue
                logical = line[line.index('[fd-diverge]'):]
                split = re.match(r'^\[fd-diverge\] seed=(\d+) job=\[mana-play\]', logical)
                if split:
                    continuation = stream.readline()
                    line_no += 1
                    assert CONTINUATION.match(continuation), (path, line_no, continuation)
                    repairs.append({'file': path.name, 'first_line': line_no - 1,
                                    'raw_first': line.rstrip('\n'),
                                    'raw_second': continuation.rstrip('\n')})
                    logical = f'[fd-diverge] seed={split.group(1)} job=' + continuation
                fields = dict(re.findall(r'(\w+)=(\S+)', logical))
                assert all(key in fields for key in FIELDS), (path, line_no, logical)
                assert re.fullmatch(r'(old|trial)__\S+', fields['job']), (path, line_no, fields)
                records.append(fields)
    return records, repairs
