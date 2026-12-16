"""Launch an isolated, PRIMARY-only HTTP experiment without touching port8081."""
import argparse, datetime, hashlib, json, os, socket, subprocess, time
from pathlib import Path

p = argparse.ArgumentParser()
p.add_argument('--run', action='store_true')
p.add_argument('--out', type=Path, required=True)
a = p.parse_args()
assert a.run
P = Path('/workspaces/MagicDeckTester')
R = P/'build/scratch/claude-orchard/current-recovery-20261216'
image = R/'plan-owned-build-07517454902c-spectacle-main2-contract/pgo/mtg'
sha = lambda f: hashlib.sha256(f.read_bytes()).hexdigest()
assert sha(image) == '3b14a5562cc41fd195080c34b1e0dbff275fe5b9d4efdecd22e099091e146223'
assert a.out.resolve().is_relative_to(R) and not a.out.exists()
assert not subprocess.check_output(['git','status','--porcelain','--','src','tools/play','decks','references'],cwd=P,text=True).strip()
with socket.socket() as s:
    s.bind(('127.0.0.1',8082))
a.out.mkdir()
env = {k:v for k,v in os.environ.items() if not k.startswith(('MTG_','PLAY_','PGO_'))}
env.update(MTG_BIN=str(image), PLAY_PIN_BIN='0', PLAY_AUTO_BENCH='0',
           PLAY_SEARCH_DEFAULTS='1', PLAY_HOST='127.0.0.1', PORT='8082',
           MDT_REFERENCE_BACKUP_DIR='/home/vscode/.claude/mdt-reference-backups')
cmd = ['bash',str(P/'scripts/box_lane.sh'),'--slots','1','--cap-gb','2','--','node','tools/play/server.js']
with (a.out/'server.stdout').open('wb') as stdout, (a.out/'server.stderr').open('wb') as stderr:
    child = subprocess.Popen(cmd,cwd=P,env=env,stdin=subprocess.DEVNULL,
                             stdout=stdout,stderr=stderr,start_new_session=True)
start = Path(f'/proc/{child.pid}/stat').read_text().split(') ')[1].split()[19]
r = dict(started=datetime.datetime.now(datetime.timezone.utc).isoformat(),
         sid=child.pid,start=start,command=cmd,stage='OWN_PRIMARY_SERVER_STARTING',
         source='07517454902c77932a6e17e1bad31b72e413ded3',image_sha256=sha(image),
         purpose='Corrected finite manual HTTP decision walk; existing8081 untouched',published_references=False)
receipt=a.out/'server-receipt.json'
receipt.write_text(json.dumps(r,indent=2)+'\n')
while True:
    assert child.poll() is None, 'Own server failed; preserve output'
    for item in Path('/proc').iterdir():
        if not item.name.isdigit(): continue
        try:
            fields=(item/'stat').read_text().split(') ')[1].split()
            if fields[3] != str(child.pid): continue
            words=(item/'cmdline').read_bytes().split(b'\0')
            if words[:2] != [b'node',b'tools/play/server.js']: continue
            assert (item/'cwd').resolve()==P
            r.update(node_pid=int(item.name),node_start=fields[19],stage='OWN_PRIMARY_HTTP_SERVER_READY')
            receipt.write_text(json.dumps(r,indent=2)+'\n');print(json.dumps(r),flush=True)
            raise SystemExit(0)
        except (FileNotFoundError, ProcessLookupError): pass
    time.sleep(.2)
