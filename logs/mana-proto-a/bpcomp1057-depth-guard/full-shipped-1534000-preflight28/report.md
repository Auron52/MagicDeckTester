# Sixth shipped-settings population: 28-worker launch preflight

A second dry run pins 28 workers on cores 4–31 and a 16 GiB process RSS cap after the Bloom diagnostic released a small-job slot. It generates exactly the same 13,800-job, 138,000-game manifest as the earlier sixth preflight, SHA-256 `801a97342e74300e8e1b65a87356e497d870686af7f11d564ec0abccabc74048`. All 381 input hashes, both shared flags and shipped play profiles match that preflight. Worker count and RSS cap are execution limits and do not change any job.

`FRESH_PREP_ONLY=1` exited 0; no sixth engine launched. The pinned launch chain now uses these settings. The two fixed-candidate AA tails and matched CPU replay still occupy the small-job lane; available system memory was about 20 GiB after Bloom exited. The 16 GiB process cap bounds the new big run independently. This is an input and resource preflight, not a quality or adoption result.
