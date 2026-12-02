# R5 experimental moving blind spatial processing

Independent opt-in MovingSpatial class; R4 remains unchanged. Mixture-covariance MPDR uses no noise-only labels, not a learned interferer detector. Fixed target or same-thread target() updates, 360-degree/sec slew, weight smoothing and distortionless constraint, bounded weight norm. Requires calibrated four-channel planar array; no inferred true 3D from stereo. Out-of-aperture bins pass reference mic, not broadband separation. 256 samples latency.

Full-sphere multi-peak MUSIC uses trimmed log spectra across frequency bins, local maxima, angular nonmaximum suppression, coarse grid and refinement. Requires noncoplanar array and caller-supplied source counts; two sources tested, three unverified. No new 3D tracker.

## Results
GCC Release 5/5 CTest passed. Distinct overlapping 1500/1537 Hz tones: 21.5791 dB target-error-power improvement against fixed steering; original coherent same-frequency test regressed by 0.295579 dB, so blind mode remains experimental. Moving single tone, angular seam crossing, RMSE 0.000928005. Two-source analytic covariance with weak reflected-direction component and noise: worst 3D angular error 0.840664 degrees. Not a real-room localization benchmark.

Real vocal excerpts from prior R4 simulated array (reflections/noise): cut first 2 seconds before feeding either fixed or adaptive R5, so both vocals present from the start and no gate supplied. 48 kHz, 256-sample alignment, evaluate after 1 second warmup. Full-band SI-SDR fixed 1.444085, adaptive 2.385191 dB. 300-2800 Hz fixed 3.089718, adaptive 4.683230 dB. Not better than supervised R4 and no listening or physical capture claim.

Four streams, 128-frame blocks, 10 seconds equivalent per rate, random PCM, one calling thread. At 48/96/192 kHz respectively: 3750/7500/15000 blocks, mean 112.306/92.5962/84.7375 us, max 347.603/1670.22/1601.8 us, misses 0/1/5. Not long-duration acceptance; callback deadlines not guaranteed.

No product integration, broad-band alias mitigation or physical recordings verified. No private audio committed. Keep draft.