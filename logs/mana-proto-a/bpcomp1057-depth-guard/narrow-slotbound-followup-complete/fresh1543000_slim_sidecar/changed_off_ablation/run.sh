O=/workspaces/MagicDeckTester/build/scratch/mana-proto-a/fresh1543000-changed-ablation
cd /workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-sidecar-slim
( for v in $(env | grep -o '^MTG_[A-Z0-9_]*'); do unset $v; done; source $O/off.env
  build/Release/mtg --batch $O/manifest.json --threads 2 --game-log-dir $O/off > $O/off.out 2> $O/off.err )
echo $? > $O/DONE
