# CMC Burn user-directed bucket generation — 2026-12-14 23:15 UTC

Root owns the still-active Triple/Orchard recovery objective. User selected
merges to make CMC Burn generation practical. Exact rulings:

> I would merge Autochthon Wurm and Emrakul first. They are virtually identical in an 8 turn game as you can practically cast neither.

> The other non-draco 15 drops are likely also okay to merge, though Shadow of Mortality and Earthquake Dragon are potentially castable late. Shadow you would need to hurt yourself a lot with Ancient Tomb and Earthquake Dragon through a 6-mana Draco.

> I like Stomping Ground + Sacred Foundry + Blood Crypt (why not also merge these with Mountain?) and Ziatora + Savai.

Root stated it includes Mountain, the four non-Draco15-drops, and Ziatora/Savai,
leaving actual casting, land choices and triggers modelled. Human policy is
`decks/CMC Burn/CMC Burn.buckets.json`, SHA
`c213d2494ba45aed8dfeea3dc05eb56fa27bf9b1d931920458628f5745c3d58d`.
These are accepted mulligan approximations, not exact gameplay equivalences.
Expected K17:155,884 size7 +75,832 smaller compositions, 463,432 play/draw
sides, 14.04% of original3,299,642. Runtime savings not yet measured.

Original K24 R3 driver212981/start72597977 intentionally retired23:07:44
with pidfd SIGTERM and its existing owned-session cleanup. ChildSID213060/
start72598984 and engine213122 gone; no guard fired. Completion944 drained,
session91548 closed. Generic FAILED_PRESERVED_NO_AUTO_RETRY receipt denotes
intentional supersession, not a quality failure. No table was adopted.

Host preservation directory:
`logs/CMC_Burn_mullgen/r3-k24-intentional-retirement-20261214/`.
`retirement.json` records exact stop; `bank-index.json` SHA
`958d5f43973370534e052e6e3587168b77e7d64bcc3868a72897ebdc8d87edd9`
verifies12 gzip archives by decompressed/original SHA. Five original generated
siblings moved within HOST only into `originals/`: journal184,801,786bytes,
bak1 184,544,721, bak2 179,668,353, probe179,713,492, gencache20,865.
`originals-location.json` records exact locations/hashes. Old profile/deck/log/
recipe/identity/receipts also archived. No reference files moved or removed.

R4 recipe `/workspaces/MagicDeckTester/build/scratch/codex-artifacts-20261214-r4-user-buckets/run.py`
SHA `af5599da808d6d5e101505da2e574b7e93818c1e198cddeff6fcb63a9b192b2e`.
AST and no-launch preparation pass. Launch explicit phases, reviewing each:

```
python3 /workspaces/MagicDeckTester/build/scratch/codex-artifacts-20261214-r4-user-buckets/run.py 'CMC Burn' settings --launch
python3 /workspaces/MagicDeckTester/build/scratch/codex-artifacts-20261214-r4-user-buckets/run.py 'CMC Burn' scout --launch
python3 /workspaces/MagicDeckTester/build/scratch/codex-artifacts-20261214-r4-user-buckets/run.py 'CMC Burn' generate --launch
```

Recipe pins user policy, retired host-bank index, cards, list, profile (after
settings), src c9aec00fb0c0af967049a904d9ab6256edc08f6b, test
0d3eef11ffbac83c515f868f3af1ec8789eb1d2a, scripts
cc85d3c2546dd9365c53839b43aa6c0834a24f52, and unchanged official R4 PGO
binaries. Whole owned SID14GiB; host reserve4GiB, swap reserve10GiB; host disk
6GiB admission/4GiB running reserve; actual nproc/full workers, ALONE, BIG
lock, exact process identities/no automatic retry. No engine-source change
or PGO retraining required. Settings may change only three gen contract keys.
Actual discovery must confirm17. Separate completed matching scout required
before canonical fastR30 generation; no lower sample/validation gates.

Owner timers4019788/start67159635 + observer750; shared4095203/start68170506
+ observer58; PRIMARY viewer110960/start70658088 at8081. Root remains active
through all dependent stages. Next root23:20:28/separate00:00:28; shared
23:28:57/separate01:07. No verified closed-host wakeup. Forward tracked broad
owner/progress helpers from retired R3 pins after replacement launch. Then
preserve new scout inputs before generation and forward R3 adoption-preparation
contracts to the actual R4 receipt/policy identity. Actual canonical zero alone
is not PASS; keep/bottom A/B, expanded production coverage and attribution,
deliberate GT review/adoption, artifact commit/push, then private leaf metadata
fix and leaf generation remain. Other private trees stay untouched.
