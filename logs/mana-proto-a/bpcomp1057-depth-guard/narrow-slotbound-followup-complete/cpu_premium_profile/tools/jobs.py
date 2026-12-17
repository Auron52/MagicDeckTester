import re,json,collections
D='/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a/logs/mana-proto-a/bpcomp1057-depth-guard/narrow-slotbound-followup-complete'
def load(p,pre):
    r={}
    for l in open(p):
        m=re.match(r'(\S+): played=(\d+) avg=\S+ digest=(\S+) ms=(\d+) units=(\d+) cpu=(\d+)',l)
        if m: r[m.group(1)[len(pre):]]=dict(digest=m.group(3),ms=int(m.group(4)),units=int(m.group(5)),cpu=int(m.group(6)))
    return r
o=load(D+'/published_pure_sidecar_original/batch.out','old__')
s=load(D+'/published_pure_sidecar_sidecar/batch.out','trial__')
print(len(o),len(s))
same=[k for k in o if k in s and o[k]['digest']==s[k]['digest']]
print('identical-digest jobs',len(same))
def agg(keys):
    a=sum(o[k]['cpu'] for k in keys);b=sum(s[k]['cpu'] for k in keys)
    ua=sum(o[k]['units'] for k in keys);ub=sum(s[k]['units'] for k in keys)
    return a,b,b/a,ub/ua
print('all',agg(list(o)))
print('same',agg(same))
bydeck=collections.defaultdict(list)
for k in o: bydeck[k.rsplit('_alpha',1)[0]].append(k)
json.dump(dict(o=o,s=s),open('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/cpu-premium-profile/jobs.json','w'))
for d in ['BloodSun','Snow','UnpredictableCyclone','EldraziDisplacerFlicker','Gods','AccomplishedAlchemist','MeliraPod','FiveColour']:
    ks=bydeck[d]; sm=[k for k in ks if o[k]['digest']==s[k]['digest']]
    print(d,len(ks),len(sm),'all %.3f u%.4f'%agg(ks)[2:],'same %.3f u%.4f'%agg(sm)[2:] if sm else '')
