5e/5g continuation (stage5b). Scratch: build/scratch/wwelves/s5b/.
s1.json: the 11 oracle-faster games (std 199,261,263,397,545 @9401001+gi; 2HG 1,36,65,82,125,316 @9402001+gi), default
  engine at d5b20 + d8b0 (S1); s1d5.json at d5b20 under MTG_SEARCH_ORDER=1 (SO) and MTG_FULL_DEPTH=1 MTG_FD_ORACLE=1 (FD).
s2.json: the 11 games x {d5b20,d8b0} x MTG_ELVES_SINK_LAST off/on (S2).
s3.json: x {off, sink, cheap, both} of MTG_ELVES_SINK_LAST / MTG_ELVES_FEEDER_CHEAP_FIRST (S3).
ab.json: held-out A/B, fresh seeds std 9411001 / 2HG 9412001, d5 b20, both levers off vs on, Wellwisher Elves
  (3000 std / 1500 2HG) and decks/Elves (2000 / 1000, at ITS play setting: value_play d6 from its profile) (AB). Per game: python3 logs/wwelves/s5/pairdiff.py AB.err off on <blk>.
