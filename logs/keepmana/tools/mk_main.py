# Main d0/leaf evaluation manifest: one pooled batch, paired seeds, every arm the same kept hands
# (run with MTG_BOTTOM_ROLLOUTS=0 on the whole process). Usage: mk_main.py OUT.json
import json, sys
D = '/workspaces/MagicDeckTester2/.claude/worktrees/keepmana/decks/Keep Mana/'
SEEDS = [(2002, 60), (3003, 40)]
ARMS = [  # name, depth, budget, flags
    ('d0', 0, 0, {}),
    ('d1b0', 1, 0, {}),
    ('d3b10', 3, 10, {}),
    ('d3b0', 3, 0, {}),
    ('d5b20', 5, 20, {}),
    ('d5b0', 5, 0, {}),
    ('d8b0', 8, 0, {}),
    ('d3b10_nogr', 3, 10, {'MTG_LEAF_GRADE_NOWIN': 0}),
    ('d3b10_perms', 3, 10, {'MTG_LEAF_TB_PERMS': 1}),
    ('d5b20_nogr', 5, 20, {'MTG_LEAF_GRADE_NOWIN': 0}),
    ('d5b20_perms', 5, 20, {'MTG_LEAF_TB_PERMS': 1}),
]
jobs = []
for base, n in SEEDS:
    for name, d, b, fl in ARMS:
        j = dict(name='%s_s%d' % (name, base), deck=D + 'Keep Mana.cod', profile=D + 'Keep Mana.profile.json',
                 games=n, seed=base, depth=d, budget_ms=b)
        if fl: j['flags'] = fl
        jobs.append(j)
json.dump({'jobs': jobs}, open(sys.argv[1], 'w'), indent=1)
print(len(jobs), 'jobs', sum(j['games'] for j in jobs), 'games')
