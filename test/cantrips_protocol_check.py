#!/usr/bin/env python3
"""Exercise Cantrips choices through the real CLI protocol, without a viewer server."""
import argparse
import json
import os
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


def priority_replay():
    # Stage-5h seed96930004: Cascade Bluffs alone cannot pay Bolt's {R}.
    # The optimistic proposal and its target choice must remain replayable.
    def decision(answers):
        result = subprocess.run([str(binary), str(root/'decks/Cantrips/Cantrips.cod'),
                                 '--claude-play', '--seed', '96930004', '--game-index', '3',
                                 '--max-turns', '12', '--reveal', '6', '--jitte-prompt',
                                 '--firebreathe-prompt', '--choices', answers], cwd=root,
                                env=dict(os.environ, MTG_PLAY_PLANS_CAP='0'),
                                capture_output=True, text=True)
        found = frame.search(result.stdout)
        assert result.returncode == 70 and found, result.stdout + result.stderr
        return json.loads(found.group(1))

    offered = decision('0,1,1,0')
    assert offered['type'] == 'main_phase' and offered['plan_contract'] == 'enumerated_proposals', offered
    proposal = next(p for p in offered['plans'] if p['index'] == 0)
    assert proposal['casts'] == ['Lightning Bolt', 'Manamorphose'], proposal
    target = decision('0,1,1,0,0')
    assert target['type'] == 'target' and target['source'] == 'Lightning Bolt', target
    resumed = decision('0,1,1,0,0,0')
    assert resumed['type'] == 'main_phase' and resumed['turn'] == 1, resumed
    assert resumed['decision_index'] == target['decision_index'] + 1, resumed
    # Main menus include --reveal's forecast; target frames omit that UI field.
    resumed_me = {k: v for k, v in resumed['me'].items() if k != 'upcoming_draws'}
    assert resumed_me == target['me'] and resumed['opponent'] == target['opponent'], resumed
    assert resumed['dropped_casts'] == ['Lightning Bolt'], resumed
    assert resumed['dropped_reasons'] and resumed['dropped_reasons'][0], resumed
    assert any(e['kind'] == 'step_dropped' and 'Lightning Bolt' in e['text']
               for e in resumed.get('events', [])), resumed
    assert not any('paused for priority' in e['text'] for e in resumed.get('events', [])), resumed
    assert any('Lightning Bolt' in p.get('casts', []) for p in resumed['plans']), resumed
    assert resumed['pass']['index'] == -1, resumed
    print('priority replay PASS: unpaid Bolt reports its drop and returns the intact T1 menu')


if args.case in (None, 'priority'):
    priority_replay()


def full_deck_priority():
    # Seed96930001 T2 used to reject an unpinned Bolt/Sleight proposal, then
    # apply Plan{} and greedily play Boilerworks instead of the chosen Island.
    prefix = [1,0,1,0,-1,0]
    def run(answers, extra=()):
        result = subprocess.run([str(binary), str(root/'decks/Cantrips/Cantrips.cod'),
            '--profile', '-', '--claude-play', '--seed', '96930001', '--game-index', '0',
            '--max-turns', '12', '--reveal', '6', '--jitte-prompt', '--firebreathe-prompt',
            '--choices', ','.join(map(str, answers)), *extra], cwd=root,
            env=dict(os.environ, MTG_PLAY_PLANS_CAP='0'), capture_output=True, text=True)
        return result
    result = run(prefix)
    assert result.returncode == 70, result.stdout + result.stderr
    offered = json.loads(frame.search(result.stdout).group(1))
    proposal = next(p for p in offered['plans'] if p.get('land') == 'Island'
                    and p.get('casts') == ['Lightning Bolt', 'Sleight of Hand']
                    and p['actions'][0].get('burn_target') == 'opponent')
    answers = prefix + [proposal['index']]
    for _ in range(10):
        result = run(answers)
        assert result.returncode == 70, result.stdout + result.stderr
        d = json.loads(frame.search(result.stdout).group(1))
        if d['type'] == 'main_phase':
            assert d['turn'] == 2 and d['phase'] == 'pre_main', d
            assert 'Lightning Bolt' in d['me']['graveyard'], d
            assert 'Sleight of Hand' in [c['name'] for c in d['me']['hand']], d
            names = [p['name'] for p in d['me']['battlefield']]
            assert 'Island' in names and 'Izzet Boilerworks' not in names, d
            assert d['opponent']['life'] == 17, d
            assert any('paused for priority' in e['text'] for e in d.get('events', [])), d
            print('full deck priority PASS: chosen Island and payable Bolt commit before a fresh main menu')
            return
        answers.append(d.get('heuristic_default', 0))
    raise AssertionError('paid proposal never returned to the main menu')


if args.case in (None, 'full-prefix'):
    full_deck_priority()


def validation_priority():
    prefix = [1, 0, 1, 0, -1, 0]
    command = [str(binary), str(root/'decks/Cantrips/Cantrips.cod'), '--profile', '-',
               '--claude-play', '--seed', '96930001', '--game-index', '0',
               '--max-turns', '12', '--reveal', '6', '--jitte-prompt', '--firebreathe-prompt',
               '--choices', ','.join(map(str, prefix))]
    environment = dict(os.environ, MTG_PLAY_PLANS_CAP='0')
    validation = re.compile(r'<<<CLAUDE_VALIDATION>>>\s*(.*?)\s*<<<END_VALIDATION>>>', re.S)
    lines = [
        ('land=Island;cast=Lightning Bolt;seq=land=Island|cast=Lightning Bolt', False),
        ('land=Island;cast=Lightning Bolt;cast=Sleight of Hand;'
         'seq=land=Island|cast=Lightning Bolt|cast=Sleight of Hand', True),
    ]
    plain = subprocess.run(command, cwd=root, env=environment, capture_output=True, text=True)
    assert plain.returncode == 70 and frame.search(plain.stdout), plain.stdout + plain.stderr
    original = json.loads(frame.search(plain.stdout).group(1))
    assert original['type'] == 'main_phase' and original['decision_index'] == len(prefix), original

    def check(answer, rejected):
        assert answer['decision_index'] == len(prefix) and answer['decision'] == original, answer
        if rejected:
            assert answer['verdict'] == 'illegal' and 'priority' in answer['reason'].lower(), answer
        else:
            assert answer['verdict'] in ('accept', 'choose') and answer['search_lines'], answer
            for audit in answer['search_lines']:
                assert audit['partial'] == 'requires actual priority decisions', audit
                assert not audit['engine_full'] and not audit['payable'], audit
                assert audit['sibling'] == -1 and not audit['pays'], audit

    # The exact stateless argv used by /api/validate must complete its block, never emit a live target.
    for line, rejected in lines:
        result = subprocess.run(command + ['--validate-line', line], cwd=root, env=environment,
                                capture_output=True, text=True)
        found = validation.search(result.stdout)
        assert result.returncode == 71 and found and not frame.search(result.stdout), result.stdout + result.stderr
        check(json.loads(found.group(1)), rejected)

    def read_block(child):
        output, end = [], None
        for line in child.stdout:
            output.append(line)
            if line.strip() == '<<<CLAUDE_DECISION>>>':
                end = '<<<END_DECISION>>>'
            elif line.strip() == '<<<CLAUDE_VALIDATION>>>':
                end = '<<<END_VALIDATION>>>'
            if end and line.strip() == end:
                return ''.join(output)
        raise AssertionError('interactive child ended before its next block: ' + ''.join(output))

    # Exercise both validations twice on ONE parked child, then commit the original proposal.
    # This also proves the scratch sinks and cursor survive an interrupted oracle apply.
    child = subprocess.Popen(command + ['--interactive'], cwd=root, env=environment,
                             stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                             stderr=subprocess.STDOUT, text=True, bufsize=1)
    try:
        offered = json.loads(frame.search(read_block(child)).group(1))
        assert offered == original, offered
        for _ in range(2):
            for line, rejected in lines:
                child.stdin.write('@validate-line ' + line + '\n')
                child.stdin.flush()
                output = read_block(child)
                found = validation.search(output)
                assert found and not frame.search(output), output
                check(json.loads(found.group(1)), rejected)
        proposal = next(p for p in original['plans'] if p.get('land') == 'Island'
                        and p.get('casts') == ['Lightning Bolt', 'Sleight of Hand']
                        and p['actions'][0].get('burn_target') == 'opponent')
        choice = proposal['index']
        for _ in range(10):
            child.stdin.write(str(choice) + '\n')
            child.stdin.flush()
            d = json.loads(frame.search(read_block(child)).group(1))
            if d['type'] == 'main_phase':
                assert d['turn'] == 2 and d['phase'] == 'pre_main', d
                assert 'Lightning Bolt' in d['me']['graveyard'], d
                assert 'Sleight of Hand' in [c['name'] for c in d['me']['hand']], d
                names = [p['name'] for p in d['me']['battlefield']]
                assert 'Island' in names and 'Izzet Boilerworks' not in names, d
                assert d['opponent']['life'] == 17, d
                assert any('paused for priority' in e['text'] for e in d.get('events', [])), d
                break
            choice = d.get('heuristic_default', 0)
        else:
            raise AssertionError('actual prefix did not commit after validation')
    finally:
        child.stdin.close()
        child.stdin = None
        child.communicate()
    assert child.returncode == 70, child.returncode
    print('validation priority PASS: both routes preserve the original frame, cursor and actual Island/Bolt commit')


if args.case in (None, 'validation'):
    validation_priority()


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
