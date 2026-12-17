import re,sys,json
def load(p):
    r={}
    for l in open(p):
        m=re.match(r'(?:old__|trial__)(\S+): played=(\d+) avg=\S+ digest=(\S+) ms=(\d+) units=(\d+) cpu=(\d+)',l)
        if m: r[m.group(1)]=dict(digest=m.group(3),ms=int(m.group(4)),units=int(m.group(5)),cpu=int(m.group(6)))
    return r
o=load(sys.argv[1]+'-original/batch.out'); s=load(sys.argv[1]+'-sidecar/batch.out')
J=json.load(open('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/cpu-premium-profile/jobs.json'))
for k in sorted(o):
    print('%-42s %7d %7d %.3f u%.4f pub %.3f dig_o=%s dig_s=%s'%(k,o[k]['cpu'],s[k]['cpu'],s[k]['cpu']/o[k]['cpu'],s[k]['units']/o[k]['units'],J['s'][k]['cpu']/J['o'][k]['cpu'],o[k]['digest']==J['o'][k]['digest'],s[k]['digest']==J['s'][k]['digest']))
a=sum(x['cpu'] for x in o.values()); b=sum(s[k]['cpu'] for k in o)
ua=sum(x['units'] for x in o.values()); ub=sum(s[k]['units'] for k in o)
pa=sum(J['o'][k]['cpu'] for k in o); pb=sum(J['s'][k]['cpu'] for k in o)
print('TOTAL cpu %d -> %d ratio %.4f units ratio %.5f | published ratio %.4f'%(a,b,b/a,ub/ua,pb/pa))
