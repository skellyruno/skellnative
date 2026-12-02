# Joint six-pair directional search

Additive worker-side single-dominant-source estimator. Uses common-support normalized pair correlation curves, 0.95 preemphasis, cubic interpolation, reduced weighting for the weakest pair, full-sphere coarse search and local refinement (2 then 1 degree). Coarse spacing is 10 degrees through 96 kHz and 5 degrees above, and confidence is evaluated after refinement. Absolute peak >=0.65 and competing direction margin >=0.01 outside 25 degrees. Similarity and margin are not calibrated probabilities. Existing six-pair geometric estimator unchanged. No plugin, audio-path or latency change; no multi-source isolation. Requires noncoplanar calibrated four-mic geometry and physically bounded pair spans <=62 samples.

Exact local strict GCC Release and ASan/UBSan tests passed: 64 analytic PCM direction cases (4 rates x 4 azimuths x 4 elevations), worst angular error 1.59331 degrees. Invalid inputs, unrelated noise, silence and planar geometry rejected. Initial high-rate coarse-grid failure resolved by smaller spacing and post-refinement threshold. No real-time callback timing claim.

## Paired recorded-source comparisons

Same five private recordings and 4cm tetrahedral simulation as ROBUST_DIRECTION_VALIDATION.md. Original development set: 180 direct, 180 moderate reflection and 180 strong reflection cases. Accepted / within 5 degrees (out of 180), old -> new:
- Direct: 155/153 -> 179/178; accepted median error 2.303 -> 1.025 degrees.
- Moderate: 149/147 -> 180/177; median 2.303 -> 1.213 degrees.
- Strong: 125/100 -> 179/144; median 3.144 -> 2.767 degrees.
- Unrelated: 0/100 accepted by either.

Distinct excerpt stress set: same recordings, different nonoverlapping 2048-sample segments (energy ranks 13 through 36, every other), directions (-2.1,.5),(.3,-.9),(1.8,.15), independent noise .004 RMS, two reflections from directions (.6,-.8,0),(-.6,0,.8), delays 83 and 251 samples, gains .30/.14 (strong scaled by 1.7); seed 2603. Settings fixed before this comparison except subsequent general high-rate grid/confidence-order correction, then both sets rerun. Not independent recordings.
- Direct: 163/156 -> 160/154; accepted median error 2.262 -> 1.210.
- Moderate: 141/124 -> 155/141; median 2.523 -> 1.796.
- Strong: 105/82 -> 143/103; median 3.250 -> 2.827; worst accepted error 17.21 -> 29.57 degrees.
- 0/100 unrelated noise accepted by either.

Joint method improves the tested reflection cases but can accept inaccurate directions. Direct-path success count regressed by two in the second set. Retain both methods; do not enable unconditionally or claim robust real-room performance. Simulated arrays using real audio, not physical microphone measurements. No private audio committed.

Prior commit 9135817 passed Linux/Windows CI (46962818694). New CI pending. Blind broadband separation, simultaneous-source isolation, physical-array and DAW validation remain open.
