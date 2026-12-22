#!/usr/bin/env python3
"""Exercise Cantrips choices through the real CLI protocol, without a viewer server."""
import argparse
import json
from pathlib import Path
import re
import subprocess
import tempfile

parser = argparse.ArgumentParser()
parser.add_argument('--root', type=Path, default=Path(__file__).resolve().parents[1])
parser.add_argument('--bin', type=Path)
parser.add_argument('--case')
args = parser.parse_args()
root = args.root.resolve()
binary = (args.bin or root / 'build/Release/mtg').resolve()
frame = re.compile(r'<<<CLAUDE_DECISION>>>\s*(.*?)\s*<<<END_DECISION>>>', re.S)


def drive(deck, seed, wanted, required):
    answers, seen, mana = [], set(), []
    for step in range(55):
        result = subprocess.run([str(binary), str(deck), '--claude-play', '--ignore-play-profile',
                                 '--seed', str(seed), '--max-turns', '4', '--choices',
                                 ','.join(map(str, answers))], cwd=root, capture_output=True, text=True)
        found = frame.search(result.stdout)
        if not found:
            assert '<<<CLAUDE_RESULT>>>' in result.stdout, result.stdout + result.stderr
            break
        assert result.returncode == 70, result.stdout + result.stderr
        try:
            d = json.loads(found.group(1))
        except json.JSONDecodeError:
            (root/'build/cantrips-protocol-failure.log').write_text(result.stdout+result.stderr)
            raise
        kind = d['type']
        if kind == 'mulligan':
            choice = 1
        elif kind == 'main_phase':
            plans = d.get('plans', [])
            def priority(plan):
                text = plan.get('summary', '')
                return (sum((len(wanted)-i)*100 for i,n in enumerate(wanted) if n in text), len(text))
            choice = max(plans, key=priority)['index'] if plans else -1
        else:
            choice = d.get('heuristic_default', 0)
        source = d.get('source', '')
        if kind == 'scry' and source.startswith('Opt'):
            seen.add('opt_scry')
        if kind == 'dig' and source.startswith('Sleight of Hand'):
            assert 'mandatory' in d.get('note', '').lower(), d
            seen.add('sleight_dig')
        if kind == 'target' and source.startswith('Portent'):
            seen.add('portent_target')
        if kind == 'reorder' and source.startswith('Portent'):
            assert len(d.get('looked', d.get('cards', []))) or d.get('options'), d
            seen.add('portent_reorder')
        if kind == 'choose_color' and source == 'Manamorphose':
            assert d.get('context') == 'mana', d
            assert len(d['colors']) == 5, d
            mana.append(d)
            if len(mana) >= 2:
                # Both choices belong to the same resolution and precede its draw.
                assert mana[-2].get('me', {}).get('hand') == mana[-1].get('me', {}).get('hand')
                seen.add('mana_pair')
        if kind == 'sacrifice' and d.get('role') == 'ring_bearer':
            assert not d.get('allow_decline'), d
            assert d.get('me', {}).get('ring_level', 0) >= 1, d
            assert d.get('options'), d
            seen.add('ring_bearer')
        if kind == 'discard' and 'Ring' in source:
            assert d.get('discard_context') == 'effect', d
            seen.add('ring_loot')
        if required <= seen:
            return seen
        answers.extend(choice if isinstance(choice, list) else [choice])
    return seen


with tempfile.TemporaryDirectory(prefix='cantrips-protocol-') as directory:
    scratch = Path(directory)
    cases = [
        ('opt', [(20,'Island'), (4,'Opt')], ['Opt'], {'opt_scry'}),
        ('sleight', [(20,'Island'), (4,'Sleight of Hand')], ['Sleight of Hand'], {'sleight_dig'}),
        ('portent', [(20,'Island'), (4,'Portent')], ['Portent'], {'portent_target','portent_reorder'}),
        ('mana', [(20,'Mountain'), (4,'Manamorphose')], ['Manamorphose'], {'mana_pair'}),
        ('ring', [(20,'Mountain'), (4,'Young Pyromancer'), (4,'Fiery Inscription')],
         ['Young Pyromancer','Fiery Inscription'], {'ring_bearer','ring_loot'}),
    ]
    for title, cards, wanted, required in cases:
        if args.case and args.case != title:
            continue
        deck = scratch / (title + '.cod')
        rows = ''.join(f'<card number="{count}" name="{name}"/>' for count,name in cards)
        deck.write_text('<cockatrice_deck version="1"><deckname>Cantrips protocol</deckname>'
                        '<zone name="main">' + rows + '</zone></cockatrice_deck>')
        seen = set()
        for seed in range(1, 13):
            seen |= drive(deck, seed, wanted, required)
            if required <= seen:
                break
        assert required <= seen, (title, required-seen)
        print(title + ' protocol PASS: ' + ', '.join(sorted(seen)))
