# Heap profiling preflight on frozen i137

2026-12-14. The six fresh1059 Accomplished Alchemist depth-8/unlimited
recovery checks are still running on the frozen i137 binary. This separate
one-game Gods 1519162 play-setting control tested heap profiling on that
**same binary** (SHA-256
`9a0abbc0105df56ab488eb4e40040bee9ce5bb2b28570db5a1057d8f760379af`).
It did not touch the live recovery process.

The control used its archived manifest and a one-worker 8 GiB lane. With
`MALLOC_CONF=prof:true,prof_active:true,prof_final:true,prof_gdump:false,lg_prof_interval:30,prof_prefix:<scratch>/heap`,
it exited 0, won T7 with digest `acc05fecc262009e` and 57,019 units, exactly
matching the unprofiled i137 Gods result. No forecast divergence was emitted.
The archive contains the manifest, batch streams, win file and
`profiles.tar.gz` with all ten interval profiles plus the final profile.
`jeprof --text` successfully
symbolized an interval profile against the frozen Release binary; its top
sampled in-use sites include `BpEnumEntryFor` and STL map allocation.

Two trial profiling settings were discarded: `prof_gdump:true` emitted 2,120
files on this short game at the default sample setting and 1,937 even with
`lg_prof_sample:26`; `lg_prof_interval:20` emitted 8,931 files. Those
high-frequency scratch outputs were not archived. A possible diagnostic retry
after a memory-cap exit should use periodic profiles at a much larger
allocation interval, without `prof_gdump`, and check its disk growth while
running. A heap profile would identify a memory owner; it would not itself
prove a depth-8 recovery result. The live 30 GiB retry remains authoritative
until it finishes or reports a terminal cap exit.
