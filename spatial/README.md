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
4. Separator: multichannel spatial covariance, multichannel GCC-PHAT/MUSIC and adaptive beamforming; evaluate real multichannel recordings.
5. Motion and Studio: worker-thread spatial analysis with explicit channel geometry.
No product integration, complete source separation, MUSIC eigensolver or UI is shipped. Do not claim ordinary stereo has recoverable true 3D direction.

Tests currently use deterministic synthetic signals and geometry. Real microphone recordings, fractional lag accuracy under noise/reverb, CPU deadline measurements, Windows and host validation remain necessary.


## R2 spectral DSP
Header: native/include/SkellNative/SpatialSpectral.h.
- GCC-PHAT: FFT-based, zero-padded normalized cross spectrum, signed fractional peak, rejection heuristics. Worker thread only; default 2048 FFT, input 1024 samples maximum, search radius 64 samples.
- StereoBands: Hann-windowed averaged spectral powers and cross spectrum, band coherence, phase and balance. Requires at least two windows, ideally independent; reset after 4096. Phase is L relative to R. Band-integrated coherence can decrease with phase variation across bins. No callback use.
- CubicDelay: four-tap Lagrange interpolation, 1–64 samples, fixed storage; no automatic smoothing. Adds one-sample minimum latency. Preserve legacy linear class.
- Beamformer4: fixed-steering, causal delay-and-sum, 4-channel input. Set up off-thread while stopped; no adaptive suppression or click-free steering. Aligns at latest arrival plus one sample.
- R2 synthetic tests: GCC-PHAT 5 signed noisy integer lags within 0.15 samples, silence and independent-noise rejection; spectral anti-phase and reset; cubic vs linear sine error power ratio 0.0208438 (3.5 samples, 0.9 rad/sample); four-mic integer delay alignment. GCC 126.554 us/1024 samples averaged over 200 calls on Linux AMD EPYC 9V74, GCC Release; not a real-time deadline guarantee.
- Local GCC 14.2 Release and ASan/UBSan CTest 2/2 passed; Windows CI and real audio still unverified. No upstream source copied (both research repos lack declared licenses).
