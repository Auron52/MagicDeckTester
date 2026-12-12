#!/usr/bin/env python3
"""Engine-free regression coverage for default-sensitive baseline snapshots."""
import json
import os
from pathlib import Path
import subprocess
import tempfile
import unittest
from unittest.mock import patch

import explain_game
import snapshot_replay_env as replay


class ReplayEnvironmentTest(unittest.TestCase):
    def metadata(self, directory, pins):
        binary = Path(directory) / 'snapshot'
        Path(str(binary) + '.meta').write_text('git_state=clean\nreplay_env=' + json.dumps(pins) + '\n')
        return str(binary)

    def test_capture_distinguishes_unset_empty_and_explicit_zero(self):
        self.assertEqual(replay.capture({}), dict.fromkeys(replay.KEYS))
        self.assertEqual(replay.capture(dict(zip(replay.KEYS, ['', '0']))),
                         dict(zip(replay.KEYS, ['', '0'])))

    def test_baseline_pins_override_ambient_without_mutating_it(self):
        with tempfile.TemporaryDirectory() as td:
            ambient = {key: '0' for key in replay.KEYS} | {'PATH': 'preserved'}
            binary = self.metadata(td, dict.fromkeys(replay.KEYS, '1'))
            env = replay.baseline_environment(binary, ambient)
            self.assertEqual([env[key] for key in replay.KEYS], ['1', '1'])
            self.assertEqual(env['PATH'], 'preserved')
            self.assertEqual([ambient[key] for key in replay.KEYS], ['0', '0'])

    def test_captured_unset_removes_future_ambient_override(self):
        with tempfile.TemporaryDirectory() as td:
            binary = self.metadata(td, dict.fromkeys(replay.KEYS))
            self.assertEqual(replay.baseline_environment(binary, dict.fromkeys(replay.KEYS, '0')), {})

    def test_legacy_metadata_preserves_existing_environment(self):
        with tempfile.TemporaryDirectory() as td:
            binary = str(Path(td) / 'snapshot')
            Path(binary + '.meta').write_text('git_hash=abc123\n')
            self.assertEqual(replay.baseline_environment(binary, {'EXAMPLE': 'same'}), {'EXAMPLE': 'same'})

    def test_malformed_unknown_duplicate_and_nonstring_pins_fail_closed(self):
        with tempfile.TemporaryDirectory() as td:
            for pins in [{'LD_PRELOAD': 'bad'}, dict.fromkeys(replay.KEYS, 1), [], {}]:
                with self.subTest(pins=pins):
                    binary = self.metadata(td, pins)
                    with self.assertRaises(ValueError):
                        replay.baseline_environment(binary, {})
            binary = self.metadata(td, dict.fromkeys(replay.KEYS))
            with open(binary + '.meta', 'a') as f:
                f.write('replay_env={}\n')
            with self.assertRaises(ValueError):
                replay.baseline_environment(binary, {})
            Path(binary + '.meta').write_text('replay_env={"MTG_HINATA_ALL_MAIN2":"0","MTG_HINATA_ALL_MAIN2":"1","MTG_HINATA_PAYOFF_ORCHARD_PREP":"1"}\n')
            with self.assertRaisesRegex(ValueError, 'duplicate replay_env object key'):
                replay.baseline_environment(binary, {})
            Path(binary + '.meta').write_text('replay_env=not JSON\n')
            with self.assertRaises(ValueError):
                replay.baseline_environment(binary, {})

    def test_run_game_applies_only_to_baseline_and_preserves_job_flags(self):
        with tempfile.TemporaryDirectory() as td:
            binary = self.metadata(td, dict.fromkeys(replay.KEYS, '1'))
            job = dict(name='example', deck='example.cod', profile='example.json', games=2,
                       seed=101, budget_ms=30, flags={replay.KEYS[0]: False})
            spec = {'job': job, 'budget': 30}
            calls = []
            def fake_run(cmd, **kwargs):
                calls.append(dict(kwargs['env']))
                actual = json.loads(Path(cmd[cmd.index('--batch') + 1]).read_text())['jobs'][0]
                self.assertEqual(actual['flags'], job['flags'])
                self.assertEqual((actual['seed'], actual['game_index']), (102, 1))
                traces = Path(cmd[cmd.index('--game-trace-dir') + 1]); traces.mkdir()
                (traces / 'result.json').write_text(json.dumps({'result': {'winner': 'player', 'turn': 4}}))
                return subprocess.CompletedProcess(cmd, 0, '', '')
            ambient = dict.fromkeys(replay.KEYS, '0')
            with patch.dict(os.environ, ambient, clear=True), patch.object(explain_game.subprocess, 'run', side_effect=fake_run):
                explain_game.run_game(binary, spec, 1, baseline=True)
                explain_game.run_game(binary, spec, 1, baseline=False)
            self.assertEqual([calls[0][key] for key in replay.KEYS], ['1', '1'])
            self.assertEqual([calls[1][key] for key in replay.KEYS], ['0', '0'])


if __name__ == '__main__':
    unittest.main()
