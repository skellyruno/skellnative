# R8 — sparse high-rate reconstruction and stereo evidence

Additive opt-in SpatialR8, R7 preserved. When <=5 unaliased positive bins and broadband blend is zero, compute selected-bin DFTs and reconstruct reference plus the inverse correction. Full FFT path remains for broadband and wider useful frequency bands. Tonal detector in sparse mode observes active bins, not out-of-band dominant peaks. No new latency (256 samples default); extra precomputed storage 10*N doubles. Target known, not a blind spatial alias solution.

GCC Release CTest 9/9, new R8 and StereoEvidence tests ASan/UBSan passed. R7/R8 output maximum absolute delta 0 at float precision on 65536 deterministic random samples at each 48/96/192 kHz, including target updates and broadband toggles. Exact reference reconstruction when active bin count is zero. This is not universal equivalence; out-of-band tonal adaptation behavior differs intentionally. R7 quality settings retained: experimental post-filter and high-band adaptation were rejected after development/held-out regressions; no new vocal separation improvement claimed.

Four engines in one thread, 128-sample blocks, 60 seconds of audio per rate per version; input generation outside measured interval. Local shared Linux CPU.
|rate|blocks|R7 mean us|R8 mean us|R7 max us|R8 max us|R7 misses|R8 misses|
|---|---:|---:|---:|---:|---:|---:|---:|
|48000|22500|47.1189|47.0313|1917.23|6632.92|0|1|
|96000|45000|40.7816|39.0583|591.404|8369.68|0|2|
|192000|90000|37.9394|24.1589|4079.32|10057.3|20|12|

Total misses 20->15, 192 kHz mean workload -36.3%. Misses remain and max wall time regressed, so no hard deadline guarantee. Host OS scheduling variability matters.

StereoEvidence is a reusable covariance-derived width cue for existing stereo STFTs; no extra FFT or added latency. With one second of synthetic coherent, anti-phase or hard-panned input, side cue scale .5; decorrelated rotating-phase input .9826-.9961 across 44.1/48/96/192 kHz. Bounded [.5,1], handles nonfinite, silence, reset. Does not classify voice or prove reverb. Consumer build, audio quality, physical array, Windows and host verification still required.
