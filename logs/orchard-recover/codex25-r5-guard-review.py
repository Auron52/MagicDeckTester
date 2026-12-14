"""Review draft. Only --launch starts the immutable missing-only engine attempt."""
import argparse,datetime,fcntl,hashlib,json,os,re,shutil,signal,subprocess,time
from pathlib import Path
S=Path('/workspaces/MagicDeckTester/build/scratch/claude-orchard')
Q=S/'codex25-validation-review';D=S/'codex25-validation-r5'
W=Path('/workspaces/MagicDeckTester/.claude/worktrees/orchard-recover-claude')
GIB_KIB=1024*1024
LIMITS=dict(process_committed_kib=14*GIB_KIB,host_swap_free_kib=8*GIB_KIB,host_available_kib=GIB_KIB,admission_available_kib=16*GIB_KIB,admission_swap_free_kib=10*GIB_KIB)
def guard_reason(sample,low_count):
 low_count=low_count+1 if sample['host_available_kib']<LIMITS['host_available_kib'] else 0
 if sample['committed_kib']>=LIMITS['process_committed_kib']:return 'PROCESS_RSS_PLUS_SWAP',low_count
 if sample['host_swap_free_kib']<LIMITS['host_swap_free_kib']:return 'HOST_SWAP_RESERVE',low_count
 if low_count>=2:return 'HOST_AVAILABLE_RESERVE',low_count
 return None,low_count
def fields(path):
 return {l.split(':',1)[0]:l.split(':',1)[1].strip() for l in path.read_text().splitlines() if ':' in l}
def host():
 m=fields(Path('/proc/meminfo'));return dict(host_available_kib=int(m['MemAvailable'].split()[0]),host_swap_free_kib=int(m['SwapFree'].split()[0]))
def process_sample(pid):
 try:s=fields(Path('/proc')/str(pid)/'status')
 except FileNotFoundError:return None
 if s.get('State','').startswith('Z') or 'VmRSS' not in s or 'VmSwap' not in s:return None
 rss=int(s['VmRSS'].split()[0]);swap=int(s['VmSwap'].split()[0])
 return dict(utc=datetime.datetime.now(datetime.timezone.utc).isoformat(),pid=pid,rss_kib=rss,swap_kib=swap,committed_kib=rss+swap,**host())
def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()
def write_json(path,value):
 tmp=path.with_suffix(path.suffix+'.tmp');tmp.write_text(json.dumps(value,indent=1)+'\n');os.replace(tmp,path)
def mark(message):
 with (D/'status').open('a') as f:f.write(datetime.datetime.now(datetime.timezone.utc).isoformat()+' '+message+'\n')
def verify(audit):
 assert sha(S/'mtg-codex23-pgo')==audit['binary_sha256']
 assert sha(S/'codex22-validation.json')==audit['original_manifest_sha256']
 assert sha(Q/'manifest.json')==audit['remaining_manifest_sha256']
 assert subprocess.check_output(['git','rev-parse','HEAD:src'],cwd=W,text=True).strip()==audit['source']
 assert subprocess.run(['git','diff','--quiet','HEAD','--','src'],cwd=W).returncode==0
 for name,digest in audit['original_artifacts'].items():assert sha(S/name)==digest,(name,'changed archived artifact')
 assert sha(Path('/usr/lib/x86_64-linux-gnu/libjemalloc.so.2'))==audit['allocator_sha256']
 for relative,pin in audit['runtime_inputs'].items():
  p=W/relative;st=p.stat();assert dict(sha256=sha(p),size=st.st_size,mtime_ns=st.st_mtime_ns)==pin,(relative,'changed runtime input')
 for relative,names in audit['runtime_directories'].items():assert sorted(p.name for p in (W/relative).iterdir() if p.is_file())==names,(relative,'runtime sibling presence changed')
 if (D/'manifest.json').exists():assert sha(D/'manifest.json')==audit['remaining_manifest_sha256']
def launch():
 audit=json.loads((Q/'coverage-audit.json').read_text());verify(audit)
 paired=json.loads((S/'codex24-memory/comparison.json').read_text())
 assert paired['status']=='FOUR_NORMAL_MATCHED_PHYSICAL_GAMES' and paired['turn_digest_units_equal']
 assert audit['remaining_jobs']==56 and audit['remaining_games']==22870
 assert sum(x['checksum_valid_unique_records'] for x in audit['partials_to_copy'])==300 and len(audit['partials_to_copy'])==3
 assert not any(k.startswith('MTG_') for k in os.environ),'Decline inherited MTG environment that changes resume identity or semantics'
 assert not D.exists(),'Refuse duplicate attempt'
 assert sorted(os.sched_getaffinity(0))==paired['arms']['jemalloc-sparse']['provenance']['affinity'],'Preserve measured full affinity/cache budgets'
 D.mkdir();shutil.copy2(Q/'manifest.json',D/'manifest.json')
 (D/'w').mkdir()
 for item in audit['partials_to_copy']:
  p=Path(item['path']);assert sha(p)==item['sha256'];shutil.copy2(p,D/'w'/p.name);assert sha(D/'w'/p.name)==item['sha256']
 write_json(D/'preflight.json',dict(audit,threads=3,affinity=sorted(os.sched_getaffinity(0)),limits=LIMITS,resume_from_first_launch=True,allocator='LD_PRELOAD=/usr/lib/x86_64-linux-gnu/libjemalloc.so.2; no MALLOC_CONF/profiling'))
 (D/'pid').write_text(str(os.getpid())+'\n');mark('WAITING_BIG pid='+str(os.getpid()))
 try:
  with Path('/workspaces/MagicDeckTester/build/scratch/claude_box.lock').open('w') as lock:
   while True:
    fcntl.flock(lock,fcntl.LOCK_EX)
    h=host()
    if h['host_available_kib']>=LIMITS['admission_available_kib'] and h['host_swap_free_kib']>=LIMITS['admission_swap_free_kib']:break
    fcntl.flock(lock,fcntl.LOCK_UN);mark('WAITING_MEMORY '+json.dumps(h));time.sleep(15)
   verify(audit);mark('LOCKED threads=3 affinity='+str(len(os.sched_getaffinity(0))))
   command=[str(S/'mtg-codex23-pgo'),'--batch',str(D/'manifest.json'),'--resume','--threads','3','--game-log-dir',str(D/'w')]
   write_json(D/'provenance.json',dict(source=audit['source'],binary_sha256=audit['binary_sha256'],manifest_sha256=sha(D/'manifest.json'),command=command,limits=LIMITS,admission=h))
   with (D/'out.txt').open('w') as out,(D/'err.txt').open('w') as err:
    p=subprocess.Popen(command,cwd=W,env={k:v for k,v in dict(os.environ,MTG_RSS_CAP_GB='18',LD_PRELOAD='/usr/lib/x86_64-linux-gnu/libjemalloc.so.2').items() if k!='MALLOC_CONF'},stdin=subprocess.DEVNULL,stdout=out,stderr=err)
    fd=None;count=0;peak=0;guarded=False;maps_verified=False;resume_verified=False
    try:
     fd=os.pidfd_open(p.pid);(D/'engine.pid').write_text(str(p.pid)+'\n');mark('ENGINE pid='+str(p.pid))
     assert sorted(os.sched_getaffinity(p.pid))==sorted(os.sched_getaffinity(0)), 'Child must retain full measured affinity'
     child_env=(Path('/proc')/str(p.pid)/'environ').read_bytes().split(b'\0');assert not any(x.startswith(b'MALLOC_CONF=') for x in child_env)
     while p.poll() is None:
      if not resume_verified:
       matches=re.findall(r'\[batch-partial\] resume: REUSED (\d+) finished game\(s\) across (\d+) job\(s\)',(D/'err.txt').read_text())
       if matches:
        assert len(matches)==1 and tuple(map(int,matches[0]))==(sum(x['checksum_valid_unique_records'] for x in audit['partials_to_copy']),len(audit['partials_to_copy'])),'Engine resume identity/ceiling acceptance differs from audited300 records/3jobs'
        resume_verified=True;mark('RESUME_VERIFIED games='+matches[0][0]+' jobs='+matches[0][1])
      sample=process_sample(p.pid)
      if sample is None:
       time.sleep(0.1);continue
      peak=max(peak,sample['committed_kib']);sample['observed_peak_committed_kib']=peak
      if not maps_verified and sample['rss_kib']>20000:
       maps=(Path('/proc')/str(p.pid)/'maps').read_text();(D/'maps.txt').write_text(maps);assert 'libjemalloc' in maps,'Expected allocator not loaded';maps_verified=True;mark('JEMALLOC_MAPS_VERIFIED')
      with (D/'memory.jsonl').open('a') as f:f.write(json.dumps(sample)+'\n')
      reason,count=guard_reason(sample,count)
      if reason:
       receipt=dict(sample,reason=reason,method='exact child pidfd SIGTERM',limits=LIMITS,command=command,authority='Existing user resource-management authority and root-reviewed bounded validation continuation',partial_persistence='--resume enabled from first launch; no original artifact modified')
       write_json(D/'guard-stop.json',receipt);mark('RESOURCE_GUARD '+reason)
       try:signal.pidfd_send_signal(fd,signal.SIGTERM,None,0)
       except ProcessLookupError:mark('CHILD_ALREADY_EXITED_BEFORE_SIGNAL')
       guarded=True;break
      time.sleep(2)
     rc=p.wait()
     assert maps_verified,'No verified allocator maps; decline normal evidence'
     assert resume_verified,'No authoritative engine resume acceptance; decline normal evidence'
     if rc==0:
      verify(audit);mark('POSTRUN_FROZEN_INPUTS_VERIFIED')
    except BaseException as error:
     # A monitor failure must not orphan an unguarded engine.
     if p.poll() is None:
      try:
       if fd is not None:signal.pidfd_send_signal(fd,signal.SIGTERM,None,0)
       else:p.terminate() # own unreaped Popen child when pidfd setup failed
      except ProcessLookupError:pass
      p.wait()
     try:write_json(D/'monitor-error.json',dict(error=repr(error),pid=p.pid,rc=p.returncode,method='fail-closed exact child pidfd SIGTERM'))
     except OSError:pass
     raise
    finally:
     if fd is not None:os.close(fd)
   write_json(D/'result.json',dict(rc=rc,guarded=guarded,maps_verified=maps_verified,resume_verified=resume_verified,observed_peak_committed_kib=peak,quality_verdict='PENDING_COVERAGE_AND_COMPARATORS' if rc==0 else 'UNDETERMINED_INCOMPLETE'))
   mark('DONE rc='+str(rc));return rc
 except Exception as e:mark('DONE rc=1 exception='+repr(e));raise
def selftest():
 normal=dict(committed_kib=4*GIB_KIB,host_available_kib=2*GIB_KIB,host_swap_free_kib=9*GIB_KIB)
 assert guard_reason(normal,0)==(None,0)
 assert guard_reason(dict(normal,committed_kib=14*GIB_KIB),0)[0]=='PROCESS_RSS_PLUS_SWAP'
 assert guard_reason(dict(normal,committed_kib=13*GIB_KIB),0)[0] is None
 assert guard_reason(dict(normal,host_swap_free_kib=8*GIB_KIB),0)[0] is None
 assert guard_reason(dict(normal,host_swap_free_kib=8*GIB_KIB-1),0)[0]=='HOST_SWAP_RESERVE'
 low=dict(normal,host_available_kib=GIB_KIB-1)
 assert guard_reason(low,0)==(None,1)
 assert guard_reason(low,1)==('HOST_AVAILABLE_RESERVE',2)
 assert guard_reason(normal,1)==(None,0)
 print('SELFTEST_PASS normal/combined/hostswap/two-sample-low/reset; no process launched or signaled')
if __name__=='__main__':
 parser=argparse.ArgumentParser();group=parser.add_mutually_exclusive_group(required=True);group.add_argument('--selftest',action='store_true');group.add_argument('--launch',action='store_true');args=parser.parse_args()
 if args.selftest:selftest()
 else:raise SystemExit(launch())
