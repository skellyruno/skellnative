# Skell Spatial Engine (experimental)

Shared JUCE-free C++17 module in native/include/SkellNative/Spatial.h.
Reference: https://github.com/Rernamp/MicrophoneArray.Modeling
The upstream Python research project has no declared license and uses RnmpPy.
This module implements independent mathematical primitives; no upstream source or recordings were copied.

## Build
    cmake -S spatial -B build/spatial -DCMAKE_BUILD_TYPE=Release
    cmake --build build/spatial --config Release
    ctest --test-dir build/spatial -C Release --output-on-failure

## Contract
- stereo(): bounded broadband correlation, mid/side mean square and energy balance; up to 4096 frames.
- estimateLag(): mean-removed normalized cross-correlation with parabolic peak interpolation and ambiguity gate. Positive lag means the second signal arrives later. Max radius 64 samples. Use a worker thread, not the audio callback. The radius must cover the physical delays. The margin and correlation thresholds are heuristics, not calibrated probability.
- planarDirection(): four known coplanar microphone positions, lags in samples relative to mic zero, returns radians and sample residual. Assumes one far-field source and upper hemisphere; cannot resolve mirror ambiguity, distance, or near-vertical azimuth.
- FractionalDelay: fixed storage, causal linear interpolation, 0–64 samples. No allocation or locks. Delay changes are not smoothed; use controlled transitions. Linear interpolation colors high frequencies. No guarantee of transparent full-band alignment.

## Integration roadmap
1. Sound Match: offline pair alignment and stereo diagnostics; reject ambiguous lags.
2. Spacer: per-band spatial covariance and conflict estimation, then validate stereo masking without changing existing parameters.
3. Afar: calibrated physical geometry, high-quality fractional delay and acoustic rendering.
4. Separator: multichannel spatial covariance, GCC-PHAT/MUSIC and beamforming; evaluate real multichannel recordings.
5. Motion and Studio: worker-thread spatial analysis with explicit channel geometry.
No product integration, source separation, frequency-selective covariance, MUSIC eigensolver, GCC-PHAT or UI is shipped in this first module. Do not claim ordinary stereo has recoverable true 3D direction.

Tests currently use deterministic synthetic signals and geometry. Real microphone recordings, fractional lag accuracy under noise/reverb, CPU deadline measurements, Windows and host validation remain necessary.
