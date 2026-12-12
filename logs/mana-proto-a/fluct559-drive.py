from pathlib import Path
import json,os,subprocess
s=Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8');root=Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
csv='1,1,-1,-1,1,1,-1,-1,0,4';history=[];env=dict(os.environ,MTG_PLAY_PLANS_CAP='0',MTG_MANA_SOLVER_PLAY='0',MTG_MANA_SOLVER_AUGMENT='0')
trace=s/'fluct559-authored-traces';trace.mkdir(exist_ok=True)
while True:
 cmd=[str(s/'mtg-i79-pgo'),'decks/Fluctuator/Fluctuator.cod','--profile','decks/Fluctuator/Fluctuator.profile.json','--claude-play','--seed','1060075','--game-index','1060075','--max-turns','8','--depth','8','--budget-ms','0','--ignore-play-profile','--choices',csv,'--log-dir',str(trace)]
 p=subprocess.run(cmd,cwd=root,env=env,capture_output=True,text=True)
 (s/'fluct559-drive-last.out').write_text(p.stdout);(s/'fluct559-drive-last.err').write_text(p.stderr)
 if p.returncode==0:
  print(p.stdout[-2500:],flush=True);break
 assert p.returncode==70,p.stderr[-2500:]
 d=json.loads(p.stdout.split('<<<CLAUDE_DECISION>>>')[1].split('<<<END_DECISION>>>')[0]);assert d['turn']==3,str(d)[:1000]
 typ=d['type'];choice=None;reason=''
 if typ=='main_phase':
  me=d['me'];bf=me['battlefield'];hand=me['hand'];stinger=any(c['name']=='Drannith Stinger' for c in bf);held_unearth=any(c['name']=='Unearth' for c in hand);gy_stinger='Drannith Stinger' in me['graveyard']
  if gy_stinger and held_unearth and not stinger:
   candidates=[x for x in d['plans'] if x.get('casts')==['Unearth'] and not x.get('land')]
   assert candidates,'No Unearth proposal';choice=candidates[0]['index'];reason='reanimate the cycled Stinger'
  if choice is None:
   candidates=[x for x in d['plans'] if len(x.get('actions',[]))==1 and x['actions'][0].get('dig') and not x.get('land')]
   assert candidates,'No cycling proposal'
   # All choices use only visible hand/board. Protect the last Unearth until a Stinger is active.
   def rank(x):
    name=x['actions'][0]['card']
    if name=='Drannith Stinger' and held_unearth and not stinger:return -2
    if name=='Hollow One':return -1
    if name=='Unearth' and not stinger:return 99
    if name=='Drannith Stinger' and not stinger:return 98
    return 0
   candidates.sort(key=rank);assert rank(candidates[0])<98,'Only protected fuel remains'
   choice=candidates[0]['index'];reason='cycle '+candidates[0]['actions'][0]['card']
 elif typ=='tutor_etb':
  candidates=[x for x in d['candidates'] if x.get('name')=='Drannith Stinger'];assert candidates,str(d)[:1000];choice=candidates[0]['index'];reason='choose Stinger for Unearth'
 else:raise AssertionError(str(d)[:1500])
 history.append({'choice':choice,'reason':reason,'frame':d})
 print(len(history),reason,'opp',d['opponent']['life'],'lib',d['me'].get('library_size'),flush=True)
 csv+=','+str(choice)
(s/'fluct559-authored.json').write_text(json.dumps({'csv':csv,'engine_exit':p.returncode,'history':history},indent=2)+'\n')
