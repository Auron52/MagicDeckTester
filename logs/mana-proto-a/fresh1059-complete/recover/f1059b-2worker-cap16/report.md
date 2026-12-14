# Fresh1059 Alchemist depth-8 replay: two-worker 16 GiB attempt

The six later AccomplishedAlchemist seeds were submitted in both arms with
frozen i137, `--depth 8 --budget-ms 0`, and the published arm flags. The
engine printed 12 CLI depth/budget banners, but both jobs for the first seed
1523401 remained in flight after two hours. RSS reached the 16 GiB process
cap; the engine exited 137 with **zero completed game rows**. This attempt
therefore gives no recovery verdict for any seed. The remaining games were
not started. The manifest, terminal metadata and both batch streams are
archived here.

The next attempt runs only the six A-arm jobs, one worker at a time with a
30 GiB cap. A reaching the original play-setting turn or earlier is enough
to establish recovery for a later A game. Its scratch output is
`S8/recover1019-f1059b-trial30/`.
