# Actual PRIMARY HTTP verification of candidate075

The corrected manual walk wins on turn5 with no dropped casts. It makes59 real
HTTP requests against an isolated loopback8082 listener rooted in PRIMARY, using
the immutable075 PGO binary and existing modern PRIMARY viewer server. Existing
8081 remains untouched. This verifies pending-profile manual mode; it does not
adopt075 or complete the still-running1000-game baseline.

The walk keeps seed1's actual opening, builds and validates a land line through
the production linebuild module, searches with Wooded Foothills, chooses shock
entry, selects three Congregation creatures and orders them. At turn4 it commits
two separate explicit red-tap/Arbor-Elf-untap segments, then validates and casts
Triple Triad. It reaches12 upkeep-priority frames, including Triad resolution,
passing priority and ordering Emrakul's annihilator trigger. The game wins on
turn5. Counts: mulligan1, main_phase31, tutor_etb3, land_entry4, sac_tutor1,
reorder1, upkeep_priority12. No spell response during upkeep was available in
this walk; that distinct choice is not claimed covered here.

The earlier seed1 walk failed because its driver blindly selected proposal0,
already labelled known_drops for Triple Triad. The emitted main-phase contract
explicitly describes enumerated proposals, not a legality guarantee. At that
frame138 of200 displayed proposals had known drops;62 did not. The first driver
also answered Congregation's one-bit-per-candidate vector through12 separate
requests. These findings establish driver errors; that failure is not evidence
of a newly introduced engine casting bug. A second corrected proposal-only walk
reached turn8 without drops but missed Triad/upkeep coverage. Its failed coverage
assertion is preserved. The final manual walk supplies that missing coverage.

Independent review parses all59 numbered responses, requires HTTP200, restricts
routes to decks/step/validate, rejects any reported drop, verifies the turn5 win,
all initial physical pins, three manual validations and actual priority counts.
Evidence under BUILD scratch/claude-orchard/current-recovery-20261216/
primary-isolated-http-075-corrected-walk/walk-s1-manual-bank includes every
request/response, receipt and terminal-reviewed.json. The initial failed walk
remains under primary-isolated-http-075-pending-profile/walk-s1. No reference-save
route was called and no profile, source, deck, UI or reference was changed.

After the result was reviewed, ONLY owned experiment session533932/start10162768
was ended with the trusted exact-session guard. Its node533943/start10162772 and
session are physically absent. Baseline519575/start9945597, detached resource
guardian522118/start10005973 and protected viewer402729/start8489564/root401971/
start8481058 still match their original identities. The actual baseline must
finish and be independently reviewed before profile delivery. Coin's current075
searched+1 total turn in each format remains an unresolved source-adoption limit.
