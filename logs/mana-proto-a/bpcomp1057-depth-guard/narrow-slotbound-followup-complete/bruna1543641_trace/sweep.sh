O=/workspaces/MagicDeckTester/build/scratch/mana-proto-a/bruna1543641-trace
cd /workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-sidecar-slim
for v in $(env | grep -o '^MTG_[A-Z0-9_]*'); do unset $v; done
source $O/../bruna1543641-ablation/sidecar.env
mkdir -p $O/sweep
build/Release/mtg --batch $O/sweep.json --threads 2 --game-log-dir $O/sweep > $O/sweep.out 2> $O/sweep.err
