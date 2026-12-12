from pathlib import Path
import json,os,subprocess,sys
root=Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a');s=Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
csv=sys.argv[1];label=sys.argv[2];auto=len(sys.argv)>3
cmd=[str(s/'mtg-i79-pgo'),'decks/Mirrorwing Dragon/Mirrorwing Dragon.cod','--profile','decks/Mirrorwing Dragon/Mirrorwing Dragon.profile.json','--claude-play','--seed','30024000','--game-index','24000','--max-turns','8','--depth','8','--budget-ms','0','--ignore-play-profile','--choices',csv]
if auto:cmd+=['--choices-then-auto','--log-dir',str(s/('mirror555-'+label+'-traces'))]
p=subprocess.run(cmd,cwd=root,env=dict(os.environ,MTG_MANA_SOLVER_AUGMENT=('0' if os.environ.get('MIRROR555_PAYMENT_OFF')=='1' else '1'),MTG_MANA_PLAN_CERT='1',MTG_MANA_IDEAL_ORDER='1',MTG_MANA_NATIVE_TAIL='1'),capture_output=True,text=True)
(s/('mirror555-'+label+'.out')).write_text(p.stdout);(s/('mirror555-'+label+'.err')).write_text(p.stderr)
print('exit',p.returncode,'choices',csv)
if p.returncode==70:
 d=json.loads(p.stdout.split('<<<CLAUDE_DECISION>>>')[1].split('<<<END_DECISION>>>')[0]);(s/('mirror555-'+label+'.json')).write_text(json.dumps(d,indent=2)+'\n');print('frame',d.get('type'),d.get('turn'),d.get('phase'));print('keys',list(d));print('me',str(d.get('me'))[:3500]);print('hand',d.get('hand'));print('plans',len(d.get('plans',[])))
 for k in ('plans','options','ai_choice','heuristic_default'):
  if k in d:print(k,str(d[k])[:8000])
elif p.returncode==0:print(p.stdout[-2500:]);print(p.stderr[-1500:])
else:print(p.stderr[-2500:]);sys.exit(p.returncode)
