# Causal spherical direction tracking

Additive worker-side single-source tracker for JointDirectionEstimate. Unit-vector prediction and innovation avoid azimuth wrap discontinuities; bounded tangent velocity, confidence and angular gating reject isolated jumps, three consistent observations acquire/relocate, predictions expire after 0.25 seconds and carry observed=false. No audio-path, plugin-state or latency change. This is not source identity tracking, multi-source tracking, or a microphone calibration algorithm.

Local strict GCC Release (-Wall -Wextra -Wpedantic -Wconversion -Wshadow -Werror) and ASan/UBSan tests passed. 600 frames each at 10/20/40 ms, smooth azimuth/elevation movement, deterministic jitter, 25 isolated corrupted estimates per run plus missing estimates. Raw angular RMSE 23.355/21.6735/22.3929 degrees; tracked 0.483019/0.768281/1.06451. Worst tracked 0.972703/1.69211/2.90954. All 75 injected isolated jumps rejected. Tested persistent relocation, expiry, reacquisition and invalid interval reset.

## Continuous recorded-source simulation

Five existing private speech/vocal sources converted to mono 48 kHz, strongest 5.12 s excerpt by one-second-grid RMS; normalized RMS .1. Four-mic orthogonal tetrahedron, 4 cm, same as prior tests. Linear fractional-sample interpolation, moving azimuth 2.85+.38*t and elevation .3+.2*sin(.8*t). Independent noise .004 RMS, seed 8721. Two reflection directions (.6,-.8,0) and (-.6,0,.8), delays 83 and 251 samples, amplitudes .28/.14 or .55/.275; direct has zero reflection. Two all-channel noise-only intervals at frames 100–105 and 190–209. Process 240 consecutive nonoverlapping 1024-sample windows per scene, compare raw joint estimate and causal tracker to center-frame truth. Exclude first three frames and explicit noise-only intervals, 1055 eligible windows per condition across five recordings.

| Condition | Raw valid | Tracked valid | Raw <=5 deg | Tracked <=5 deg | Raw >15 deg | Tracked >15 deg | Accepted RMSE raw/tracked |
|---|---:|---:|---:|---:|---:|---:|---:|
| Direct | 605 | 894 | 597 | 873 | 0 | 0 | 1.596/2.086 |
| Moderate | 582 | 868 | 576 | 852 | 0 | 0 | 1.872/2.092 |
| Strong | 496 | 835 | 411 | 745 | 2 | 0 | 4.040/3.330 |

Tracked valid includes predicted directions, not new independent observations. Coverage improved at the cost of some smoothing lag in clean/direct conditions. These are simulated microphone scenes, same source recordings as previous work, not independent physical-array validation. The tracker can still follow a persistent incorrect direction; rapid source changes may be delayed. No private audio committed.

Preceding JointDirection commit 81f3bae passed Windows/Linux CI (46963949475). New exact source/test blob hashes verified before push; new cross-platform checks pending. No claim of improved audio separation or DAW validation.
