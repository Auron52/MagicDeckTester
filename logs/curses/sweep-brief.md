# Curses Stage 5d claude-play sweep -- per-game player brief

You play ONE game of the Curses deck (Jund enchant-player Curses + land wipes) through the engine's stateless
`--claude-play` protocol and report correctness flags. You change NO file in the repository, start no viewer, push
nothing, and wrap no command in a timeout.

Working tree: /workspaces/MagicDeckTester/.claude/worktrees/curses-land-20261228 (cd there first).
Binary: BIN=/workspaces/MagicDeckTester/build/scratch/claude-curses/land/bin-1e2d98227/mtg (a frozen snapshot; do NOT
build anything). Use $BIN wherever this brief says ./build/Release/mtg.
BOX RULE: the box is shared and saturated. Run EVERY engine invocation through the small-job lane, one slot:
`bash scripts/box_lane.sh --slots 1 --cap-gb 2 -- <the mtg command>`. Admission can take minutes; if a command is
moved to the background, wait for its completion notification (do not start a second copy, do not poll in a loop).
Never run more than one engine process at a time.
Deck: decks/Curses/Curses.cod   Profile: decks/Curses/Curses.profile.json
Your seed: SEED (given in your prompt). `--game-index` does NOT vary the game under --claude-play; vary nothing but
your seed.

1. Read `.claude/skills/claude-play.md` (RULE 0, "Stateless-replay protocol", "Playing well", "Flagging bugs").
2. RULE 0: read the deck's cards from `src/cards/data/cards.json` before judging any card (the skill prints the exact
   command). Card recall is unreliable; most unverified flags are card-data misreads. Key cards: Curse of Misfortunes
   (upkeep: search for a differently-named Curse and attach it to the same player), Curse of Thirst (enchanted player's
   upkeep: damage = Curses attached to that player), Curse of Bloodletting (damage to that player is doubled), Cruel
   Reality (their upkeep: sacrifice a creature or lose 5), Curse of Fool's Wisdom (drain 2 per card they draw),
   Brainspoil (casting it is PRUNED by a USER ruling; its transmute {1}{B}{B} finds an MV-5 card), Jokulhaups /
   Wildfire (land wipes; offered only when the attached Curses kill within 4 opponent upkeeps -- a USER ruling, not a
   bug), Utopia Sprawl, Kodama's Reach, Birds, Lightning Bolt, Toxic Deluge, Savage Lands (enters tapped).
   The opponent is a passive goldfish whose spawned creatures never attack or block.
3. Benchmark the search for your game:
   `./build/Release/mtg decks/Curses/Curses.cod --profile decks/Curses/Curses.profile.json --games 1 --seed SEED --depth 5 --budget-ms 20 --max-turns 8`
   ("avg (turns) : N" is the AI win turn; "No wins recorded." = no win by turn 8).
4. Play: `./build/Release/mtg decks/Curses/Curses.cod --profile decks/Curses/Curses.profile.json --claude-play --seed SEED --max-turns 8 --reveal 6 --choices "<CSV>"`
   Start with no --choices; append ONE plan index per decision; re-invoke with the FULL CSV. Exit 70 = next decision.
   Play to win as fast as you can (you see the next 6 draws).
5. FLAG (the primary value): an illegal or impossible plan, a missing legal play you needed, a wrong state change
   (life, damage, Curse attachments, mana, lands after a wipe, a Curse trigger that did not fire or fired wrongly), or
   a card behaving against its cards.json text. For each flag give: the full --choices CSV that reaches it, the turn,
   what you expected (quoting cards.json), and what happened. A slower or faster win than the AI is a WEAK signal:
   report it, but it is not a flag unless you can name the illegal/missing play.
6. Return ONLY this JSON object as your final message:
   {"seed": SEED, "ai_win": <int or null>, "claude_win": <int or null>, "choices": "<final CSV>",
    "flags": [{"turn": T, "csv": "...", "expected": "...", "observed": "...", "cards_json_quote": "..."}],
    "summary": "<3-6 sentences>"}
Keep your context small: never cat whole files; grep the cards you need. If your context passes ~250K tokens, stop and
return what you have with "summary" saying where you stopped.
