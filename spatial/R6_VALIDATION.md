# R6 — robust blind moving spatial engine

Experimental RobustSpatial<N> is additive; R4 supervised and R5 blind engines remain intact. Same-thread target/adaptive/broadband controls. No heap or locks in process. Rank-one purity guard, diagonal loading 0.08, solves staggered across four hops, Hermitian covariance update, cached steering and FFT plan, two packed forward transforms instead of four, bounded norm and smoothed weights. 256 sample default latency. Broadband mode is opt-in known-direction delay-and-sum blended with reference mic above conservative alias limit; not unambiguous blind broadband source separation.

## Local evidence

Release GCC C++17, warnings-as-errors, all 6/6 CTest passed. New robust_tests separately passed ASan/UBSan. Exact local source hashes verified against repository tree before publishing. AMD EPYC 9V74 Linux environment.
- Same-frequency 1500 Hz overlapping tone with time-varying interferer: R5 -0.295579 dB vs fixed steering, R6 +1.76821 dB, +2.06378 dB R6/R5 error power improvement.
- Independent 1500/1537 Hz tones: R5 +21.5791, R6 +21.6057 dB vs fixed.
- Known target 6000 Hz, interference 6137 Hz: R6 optional high-band blend +3.14418 dB target error improvement vs fixed reference.
- Moving target test RMSE R5 0.000928005 (R5 recorded test), R6 0.000332071.

Recorded source comparison (not held-out): two private dry vocal WAVs converted from stereo to mono and resampled 44.1->48 kHz; eight-second highest-RMS excerpt searched at one-second steps; RMS 0.08 each. 4 cm square planar simulated array, target azimuth 0, interference 90 degrees, two reflections 625/1511 samples and gains .20/.10, directions (-.8,.6) or (.6,-.8) as specified by local simulation, independent noise 0.005 RMS, seed 6. Fixed/R5/R6 use both sources from first sample. R4 supervised uses target-absent first two seconds and a separately generated noise realization. Scores on 3s through 1024 samples before end, aligned by 256 samples, mean removed. R5 fixed full-band/band SI-SDR 1.43814/3.10333; R5 blind 2.38726/4.75718; R6 blind 3.02866/5.74317; R6 wide 3.08766/5.74398; R4 supervised 5.57262/14.03660 (band 300–2800 Hz, zero-phase sixth-order Butterworth). Parameters tuned on these clips, not independent validation. No private audio committed.

Four streams, 128 samples per block, 60 seconds equivalent at each rate, deterministic random data. Same bench executable and seed, R5 then R6 sequential on one Linux thread. Times exclude input generation:
| Rate | Blocks/version | R5 mean us | R6 mean us | R5 max us | R6 max us | R5 misses | R6 misses |
|---|---:|---:|---:|---:|---:|---:|---:|
|48000|22500|115.192|49.2428|2375.73|9686|0|1|
|96000|45000|97.1553|41.9089|2870.15|2886.77|38|8|
|192000|90000|88.525|40.1357|11539.8|3359.39|154|49|

Mean workload reduced 54.7–57.3%; 192 vs 58 deadline misses in 157500 blocks per version. Still fails zero-deadline-miss acceptance. Timing includes OS scheduling and varies; not a hard real-time guarantee.

No physical array, Windows host/plugin integration, independent listening or full blind broadband validation. Do not replace stereo-only plugin DSP with four-channel array assumptions. No UI changes. Keep draft.
