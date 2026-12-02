# Multi-direction association and bounded dual-output spatial weights

Additive experimental worker-side modules. MultiDirectionTracker accepts at most three unit-vector observations, assigns one-to-one using exhaustive global association, predicts on the sphere, rejects duplicate peaks, confirms births after three observations, preserves trajectory IDs through short gaps, and expires tracks after 300 ms. IDs indicate motion trajectories, not speaker identity. No production audio path changes.

Strict local GCC Release and ASan/UBSan tests passed. Three simulated moving tracks, reordered detections, deterministic angular jitter, two crossing paths with one missing peak for 200 ms, independent 130 ms dropout, expiry/rebirth and isolated false detections:
| interval | angular RMSE (deg) | max error (deg) | predicted track samples |
|---|---:|---:|---:|
| 10 ms | .080346 | .491094 | 31 |
| 20 ms | .127206 | .743698 | 15 |
| 40 ms | .224530 | .893433 | 8 |
No track lost or ID switch in these controlled tests. Variable 12–30ms update interval, missing and invalid measurements: worst .688195 deg. Observations are simulated direction measurements, not actual estimated peaks in a moving overlapping-vocal recording. Persistent false peaks, extended unresolved crossings, and trajectory changes can still lead to switches.

DualDirectionWeights computes two distortionless weight vectors from known directions with a bounded null-space correction, conservative high-frequency reference fade, and a maximum squared norm of 1. It does not require a covariance matrix. At the same direction, it falls back to fixed steering. Worker-side weight calculation for an existing STFT; smoothing and streaming reconstruction remain caller responsibilities. Does not solve spatial aliasing or blind source discovery. Local strict compilation and ASan/UBSan passed; 961 frequencies from 0 to 24kHz for two directions, target response maximum error 7.99438e-15, minimum interference response 0, maximum squared norm 1. Near-coincident and invalid inputs tested.

## Recorded-source known-direction evaluation

Five existing private mono-converted 48kHz speech/vocal recordings. Strongest 6s excerpts selected on one-second RMS grid, normalized .1 RMS; Fourier fractional delays, four orthogonal microphones, .04m edge from origin. Four pairs of voices/directions, azimuth/elevation pairs in radians: (0,.2)/(1.57,-.1); (-1,.5)/(0,-.3); (2,-.4)/(2.55,.1); (.5,.2)/(.75,.2). Equal source RMS, .003 independent Gaussian noise (seed 1902). Reflection directions for sources (-2.2,.5)/(1.1,-.6), 137/211 sample delays; secondary (.9,-.3)/(-.9,.4), 379/283 sample delays, half amplitude. Primary reflection gain 0/.25/.5. Python SciPy STFT/I-STFT 1024 FFT, 256 hop; exact compiled C++ weights supplied by weight_probe. Baseline fixed steering uses identical high-band reference fade and FFT/OLA. SI-SDR computed after removing first/last 12000 samples; band metric 300–2600 Hz fifth-order Butterworth zero-phase filter. Eight target outputs per condition, 24 total. Arithmetic mean of individual dB scores:
| condition | full band fixed | dual | gain | band fixed | dual | gain |
|---|---:|---:|---:|---:|---:|---:|
| direct | .2237 | 2.3125 | 2.0888 | .3237 | 3.6096 | 3.2859 |
| moderate | -.4048 | 1.4901 | 1.8949 | -.3229 | 2.6258 | 2.9487 |
| strong | -1.9144 | -.3624 | 1.5520 | -1.7847 | .5774 | 2.3621 |
24/24 outputs improve in each metric; minimum full-band improvement .5145 dB, minimum band improvement .5250 dB. Strong reflection and near-coincident cases still have low or negative SI-SDR. Known stationary directions, simulated microphone data, reused source recordings; no proof of automatic moving-source separation, physical-array performance, or perceptual listening improvement. No private recordings committed.

Previous single-direction tracker CI passed Windows/Linux at 114b7ba (46969072489). New exact local tested source and test hashes verified before push. New cross-platform and MUSIC-to-tracker integration regression pending. No JUCE or plugin interface changes.
