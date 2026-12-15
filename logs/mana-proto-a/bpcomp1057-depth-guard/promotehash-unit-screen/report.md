# Promotion-index variant unit screen (2026-12-15)

Isolated variant commit `b399ad4c3`, source tree `e4b0dd5d8126f931e8b0e9195e11cf4d8c439504`, freshly built Release `mtg-test` SHA-256 `20bd80165d5f862221b0ec7142f9a5e6514f65aa0050bb8d0cf559a905c42a95`.

- `--source-file=*test_bp_dev_seq.cpp`: **10/10 cases, 246/246 assertions pass**.
- Full suite: **4,866/4,867 cases**, 3,858,789/3,858,792 assertions pass. The one failure is `FIT: a shallow rollout cannot inherit the native EDF1199992 probe horizon` (`test_manasolve_resource.cpp:3982`), with three assertions about the returned line's committed depth and phase count.
- The same FIT case fails with the same three assertions when run alone. The observed line wins T6 with committed depth 2 and two phases. This may be a stronger verified line than the test expected, but **attribution is pending** a freshly rebuilt fixed-candidate control. Do not call the variant's full suite green.

The full stdout/stderr and isolated outputs are retained with SHA-256 receipt. No engine/source default is adopted on the main prototype branch.
