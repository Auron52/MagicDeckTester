# PRIMARY guarded no-trade Windows negative v1

Exact CI51295020888, head e043a95d67f227be2b60878f647c4e1fc2580be8,
source0d8ddb39c351f1313d400fed686365dc672ac63c/test7f77154ada9d43a3476f05efa745efab6e66bccc.
Release build succeeded10:14:14; full units failed10:16:25:5433cases,5432passed,
3893627assertions,3893625passed. Only failure is test_mana_oracle.cpp2204,
“a drop on a line that has already won is DROP-COVERED”: expected APPLY-DROP2217
and DROP-COVERED2222 are absent (both verdict vectors empty). Cause/correction under
static review; do not treat as green or a demonstrated win-turn loss. Viewer checks skipped.

Original monitor/network EOF failure is separately retained, host actual1/timer0;
its metadata/log query children failed1 with empty stdout. Fresh terminal metadata
and full logs captured in terminal-capture-v2, both actual child0; ROOT capture
session82693 actual0. These new receipts do not overwrite failed monitor receipts.

No local engine/build/source/test change; PRIVATE cost remains frozen. Linux
validation pending after timing cohort. No CI qualification/adoption claim.
