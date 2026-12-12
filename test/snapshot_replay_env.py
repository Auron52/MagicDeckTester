#!/usr/bin/env python3
"""Record and restore the two default-sensitive Hinata flags for baseline replay."""
import json
from pathlib import Path
import os

KEYS = ('MTG_HINATA_ALL_MAIN2', 'MTG_HINATA_PAYOFF_ORCHARD_PREP')


def capture(environment):
    # null preserves UNSET, which differs from explicit 0 after a default changes.
    return {key: environment.get(key) for key in KEYS}


def _unique_keys(pairs):
    result = {}
    for key, value in pairs:
        if key in result:
            raise ValueError("duplicate replay_env object key")
        result[key] = value
    return result


def baseline_environment(binary, ambient):
    environment = dict(ambient)
    metadata = Path(str(binary) + '.meta')
    if not metadata.is_file():
        return environment
    entries = [line[len('replay_env='):] for line in metadata.read_text().splitlines()
               if line.startswith('replay_env=')]
    if not entries:
        return environment  # Legacy snapshots retain their existing behavior.
    if len(entries) != 1:
        raise ValueError('duplicate replay_env snapshot metadata')
    pins = json.loads(entries[0], object_pairs_hook=_unique_keys)
    if not isinstance(pins, dict) or set(pins) != set(KEYS):
        raise ValueError('snapshot replay_env must contain exactly the two Hinata flags')
    for key, value in pins.items():
        if value is None:
            environment.pop(key, None)
        elif isinstance(value, str):
            environment[key] = value
        else:
            raise ValueError('snapshot replay_env values must be strings or null')
    return environment


if __name__ == '__main__':
    print('replay_env=' + json.dumps(capture(os.environ), sort_keys=True, separators=(',', ':')))
