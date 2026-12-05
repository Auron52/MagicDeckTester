# A TRACED duel takes its mulligan by the SAME route as an untraced one (eleventh duel agent 2026-12-05).
W='/workspaces/MagicDeckTester/.claude/worktrees/duel'
def rep(path, old, new, cnt=1):
    p=W+'/'+path; s=open(p).read(); assert s.count(old)==cnt,(path,old,s.count(old)); open(p,'w').write(s.replace(old,new))
rep('src/duel/DuelRunner.cpp','''std::shared_ptr<const MullEntry> ComputeMulligan(const SideConfig& c, int gi, int force_play, int max_turns,
                                                 long long abandon_units)''','''std::shared_ptr<const MullEntry> ComputeMulligan(const SideConfig& c, int gi, int force_play, int max_turns,
                                                 long long abandon_units, const std::string* trace_id = nullptr)''')
rep('src/duel/DuelRunner.cpp','''            GameLogger lg{ /*digest_only=*/true };
            lg.StartGame(std::string(), sgi, std::string(), c.seed, {});
            eng.SetLogger(&lg);
            gamework::Begin(abandon_units);
            eng.BeginDuelGame(st, max_turns);''','''            // A traced duel's mulligan is logged in full (its trace shows the mulligan); the digest is the same.
            GameLogger lg{ /*digest_only=*/trace_id == nullptr };
            lg.StartGame(std::string(), sgi, trace_id != nullptr ? *trace_id : std::string(), c.seed, {});
            eng.SetLogger(&lg);
            gamework::Begin(abandon_units);
            eng.BeginDuelGame(st, max_turns);''')
rep('src/duel/DuelRunner.cpp','''        if (!c.share_key.empty() && cfg.trace_dir.empty())
        {''','''        if (!c.share_key.empty() && !cfg.trace_dir.empty())
        {
            // TRACED: the mulligan is computed on a helper thread exactly as an untraced duel's (with a full logger,
            // never cached), so a traced replay plays the SAME game as the batch run it replays. It used to run on the
            // side's own thread (the first slice's route), which left that thread in a different state from the batch
            // route's (warm per-game caches from the bottoming playouts, the mulligan's own GameEngine): 1 of 24 exp5
            // develop replays (RD antilife e008) played a different game under --game-trace-dir (eleventh duel agent,
            // 2026-12-05; the batch route itself reproduced the exp5 digest alone, after its R0 twin, and with log on).
            const std::string tid = std::string(cfg.job) + ":" + c.name;
            e = ComputeMulligan(c, gi, force_play, cfg.max_turns, cfg.abandon_units, &tid);
            computed_cpu = e->cpu_us;
            x.mull = 1;
        }
        else if (!c.share_key.empty())
        {''')
print('ok')
