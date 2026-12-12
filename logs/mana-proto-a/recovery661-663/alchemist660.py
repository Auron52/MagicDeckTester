from pathlib import Path
import json,os,subprocess,sys
root=Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a'); s=Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
csv=sys.argv[1]; label=sys.argv[2]
cmd=[str(s/'mtg-i91-pgo'),'decks/Accomplished Alchemist/Accomplished Alchemist.cod','--profile','decks/Accomplished Alchemist/Accomplished Alchemist.profile.json','--claude-play','--seed','1060761','--max-turns','8','--reveal','6','--choices',csv]
if 'auto' in sys.argv[3:]:cmd+=['--choices-then-auto','--log-dir',str(s/('alchemist660-'+label+'-traces'))]
flags=dict(os.environ,MTG_AA_HOLD_EARLY_LIFE='1',MTG_MANA_SOLVER_AUGMENT='1',MTG_MANA_PLAN_CERT='1',MTG_MANA_IDEAL_ORDER='1',MTG_MANA_NATIVE_TAIL='1',MTG_AUGMENT_NONBINDING_BOUND='1',MTG_AUGMENT_NO_PLAN_PRICE='1',MTG_AUGMENT_LAZY_CAND_RESET='1')
if 'deep' in sys.argv[3:]:cmd+=['--depth','8','--budget-ms','0','--ignore-play-profile']
if 'old' in sys.argv[3:]:
 for k in list(flags):
  if k.startswith(('MTG_MANA_', 'MTG_AUGMENT_')):flags[k]='0'
p=subprocess.run(cmd,cwd=root,env=flags,capture_output=True,text=True)
(s/('alchemist660-'+label+'.out')).write_text(p.stdout);(s/('alchemist660-'+label+'.err')).write_text(p.stderr)
print('own_exit',p.returncode,'choices',csv)
if p.returncode==70:
 d=json.loads(p.stdout.split('<<<CLAUDE_DECISION>>>')[1].split('<<<END_DECISION>>>')[0]);(s/('alchemist660-'+label+'.json')).write_text(json.dumps(d,indent=2)+'\n'); print('frame',d.get('type'),d.get('turn'),d.get('phase')); print('keys',list(d))
 for k in ('me','hand','options','ai_choice','upcoming_draws','opponent','plans'):
  if k in d: print(k,str(d[k])[:12000 if k=='plans' else 2200])
else: print(p.stdout[-2500:]); print(p.stderr[-1000:])
if p.returncode not in (0,70):sys.exit(p.returncode)
