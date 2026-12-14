"""Explicit-only priority retirement. --preflight never signals; no timers/retry/launch."""
import argparse,datetime,hashlib,importlib.util,json,os,select,signal
from pathlib import Path
S=Path('/workspaces/MagicDeckTester/build/scratch/claude-orchard');Q=S/'codex25-validation-review';D=S/'codex26-d8-all-slower'
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def identity(pid):
 p=Path('/proc')/str(pid);stat=(p/'stat').read_text().split(') ',1)[1].split()
 return {'pid':pid,'start_ticks':int(stat[19]),'command':(p/'cmdline').read_bytes().decode().strip('\0').split('\0')}
def preflight():
 spec=importlib.util.spec_from_file_location('approved_d8',Q/'followups-d8-all-slower.py');f=importlib.util.module_from_spec(spec);spec.loader.exec_module(f);f.check_prerequisites('d8')
 startup=json.loads((S/'codex26-d8-all-slower-actual-startup.json').read_text())['actual_processes']
 expected={'guard':startup['d8_all_slower_launcher'],'engine':startup['d8_all_slower_engine']};actual={}
 for name,want in expected.items():
  a=identity(want['pid']);assert a['start_ticks']==want['start_ticks'];assert ' '.join(a['command'])+' '==want['command'];actual[name]=a
 meta=json.loads((D/'provenance.json').read_text());assert actual['engine']['command']==meta['command']
 assert meta['source']==f.SRC and meta['binary_sha256']==f.HASHES['candidate']
 assert sha(D/'manifest.json')==sha(S/'codex26-d8-all-slower.json')=='568aeb1eefde6fb948fcc2acf2e719cc46031b12fe499c04d91458a6cbd1ac23'
 assert not(D/'DONE').exists() and not(D/'guard-stop.json').exists() and not(D/'monitor-error.json').exists()
 return f,actual
if __name__=='__main__':
 parser=argparse.ArgumentParser();mode=parser.add_mutually_exclusive_group(required=True);mode.add_argument('--preflight',action='store_true');mode.add_argument('--retire',action='store_true');args=parser.parse_args()
 f,actual=preflight()
 if args.preflight:
  print(json.dumps({'status':'INTENTIONAL_RETIREMENT_PREFLIGHT_ONLY_NO_SIGNAL','identities':actual}));raise SystemExit(0)
 # This file is created only in response to root's actual post-instrumented-build priority stop direction.
 authpath=S/'codex26-d8-intentional-retirement-after-instrumented-authorization.json';auth=json.loads(authpath.read_text())
 assert auth['approved'] is True and auth['authority']=='/root' and auth['stage']=='codex26-d8-all-slower'
 assert auth['classification']=='INCOMPLETE_NOT_A_RECOVERY_FAILURE' and auth['identities']==actual
 assert auth['direction_basis']=='AFTER_INSTRUMENTED_BUILD_TERMINAL_ROOT_PRIORITY_DIRECTION'
 assert auth['full_pgo_completed'] is False and auth['root_message']
 assert hashlib.sha256(auth['root_message'].encode()).hexdigest()==auth['root_message_sha256']
 assert sha(Q/'intentionally-retire-d8.py')==auth['original_retirement_helper_sha256']=='90cde1c656034b217c373ca22dee0b8125598cd5a8f569d4f98c8d875e9b3fd0'
 for path,pin in auth['instrumented_stage_evidence'].items():assert sha(Path(path))==pin['sha256']
 log=(S/'codex26-root-instrumented-build-terminal-snapshot.log').read_text()
 assert '[37/37] Linking CXX executable mtg-analyze' in log and 'pgo 2/3: training' in log
 assert json.loads((S/'codex26-root-pgo-running-receipt-snapshot.json').read_text())['stage']=='RUNNING_OFFICIAL_PGO' 
 assert not(S/'codex26-d8-intentional-retirement-decision.json').exists(),'No duplicate priority stop'
 engine=actual['engine'];fd=os.pidfd_open(engine['pid']);poll=select.poll();poll.register(fd,select.POLLIN);assert not poll.poll(0)
 # Recheck after acquiring the pidfd; never target a reused or different process.
 assert identity(engine['pid'])==engine
 decision={'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'classification':'INCOMPLETE_NOT_A_RECOVERY_FAILURE','reason':'Root-directed artifact priority; optional recovery cannot waive independent quality/branch blockers','authority_sha256':sha(authpath),'identities':actual,'signal_scope':'ONLY exact engine pidfd SIGTERM; guard/waiter remain to reap and preserve','manifest_sha256':sha(D/'manifest.json'),'requirements_sha256':sha(S/'codex26-d8-all-slower-requirements.json'),'source':f.SRC,'binary_sha256':f.HASHES['candidate'],'pass_d8':None,'complete':False,'automatic_retry':False}
 decision.update(direction_basis=auth['direction_basis'],full_pgo_completed=False,instrumented_stage_evidence=auth['instrumented_stage_evidence'],root_message_sha256=auth['root_message_sha256'])
 f.guard.write_json(S/'codex26-d8-intentional-retirement-decision.json',decision)
 signal.pidfd_send_signal(fd,signal.SIGTERM);os.close(fd)
 print(json.dumps(decision));print('INTENTIONAL_ENGINE_ONLY_RETIREMENT_SIGNAL_SENT; await exact existing guard waiter, preserve bank, no full comparator on prefix')
