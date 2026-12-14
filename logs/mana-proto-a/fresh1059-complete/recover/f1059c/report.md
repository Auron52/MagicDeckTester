# Fresh1059 EDF 1523110: A-only depth-8 win

Frozen i137 Release binary, SHA-256
`9a0abbc0105df56ab488eb4e40040bee9ce5bb2b28570db5a1057d8f760379af`.
The completed fresh1059 play-settings pair is original unwon by turn 8 versus
A turn 8; `play-settings/` preserves the completed c11 jobs, their 10-game
win and unit files, and the fresh1059 manifest pair. The old and trial
templates from the replay helper's fresh1017
manifest were checked identical to fresh1059 except name, seed, game index and
games. The replay manifest keeps the same arm flags and sets depth 8, budget
0, and `ignore_play_profile` for both arms.

Both replay jobs completed with engine exit 0 and two CLI depth/budget banners.
Original remains unwon by turn 8 (`wt=-1`, scored as turn 9); A wins on turn 8.
Neither arm emitted `[fd-diverge]`. The manifest, batch streams, per-game win
and unit files, and both traces are archived here. The helper's `meta.json`
retains its historical `fresh1017` scope label; this report states the actual
fresh1059 source of the pair.

This is a held-out example where the original arm cannot recover A's win at
the stipulated depth-8/unlimited backstop. It supports the user's requirement
to preserve useful A lines when optimizing CPU or finite-budget scheduling.
It does not satisfy the separate pooled per-deck no-worse adoption bar, and
the full fresh1059 population has not yet completed.
