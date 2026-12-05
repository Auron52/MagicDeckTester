import sys, collections
by = collections.defaultdict(dict)
for l in open(sys.argv[1]):
    if l.startswith('[duel] '):
        d = dict(kv.split('=', 1) for kv in l.split()[1:])
        arm, deck, pair = d['job'].split('__')
        win = d['winner'] == 'A' and int(d['round']) <= 12
        by[(deck, pair)][arm] = (int(win), d['round'], d['a_play'], d['a_life'], d['b_life'])
for deck in sys.argv[2:]:
    print('==', deck)
    for (dk, p), r in sorted(by.items()):
        if dk == deck and r['R0'][0] == 1 and r['RD'][0] == 0:
            print(p, ' '.join(f"{a}:{r[a][0]}/r{r[a][1]}/p{r[a][2]}/{r[a][3]}-{r[a][4]}" for a in ('R0','RD','RW','RDW','RL0D')))
