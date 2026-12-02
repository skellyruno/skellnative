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
No product integration, complete source separation or UI is shipped. Do not claim ordinary stereo has recoverable true 3D direction.

Tests currently use deterministic synthetic signals and geometry. Real microphone recordings, fractional lag accuracy under noise/reverb, CPU deadline measurements, Windows and host validation remain necessary.


## R2 spectral DSP
Header: native/include/SkellNative/SpatialSpectral.h.
- GCC-PHAT: FFT-based, zero-padded normalized cross spectrum, signed fractional peak, rejection heuristics. Worker thread only; default 2048 FFT, input 1024 samples maximum, search radius 64 samples.
- StereoBands: Hann-windowed averaged spectral powers and cross spectrum, band coherence, phase and balance. Requires at least two windows, ideally independent; reset after 4096. Phase is L relative to R. Band-integrated coherence can decrease with phase variation across bins. No callback use.
- CubicDelay: four-tap Lagrange interpolation, 1–64 samples, fixed storage; no automatic smoothing. Adds one-sample minimum latency. Preserve legacy linear class.
- Beamformer4: fixed-steering, causal delay-and-sum, 4-channel input. Set up off-thread while stopped; no adaptive suppression or click-free steering. Aligns at latest arrival plus one sample.
- R2 synthetic tests: GCC-PHAT 5 signed noisy integer lags within 0.15 samples, silence and independent-noise rejection; spectral anti-phase and reset; cubic vs linear sine error power ratio 0.0208438 (3.5 samples, 0.9 rad/sample); four-mic integer delay alignment. GCC 126.554 us/1024 samples averaged over 200 calls on Linux AMD EPYC 9V74, GCC Release; not a real-time deadline guarantee.
- Local GCC 14.2 Release and ASan/UBSan CTest 2/2 passed; Windows CI and real audio still unverified. No upstream source copied (both research repos lack declared licenses).

## R3 adaptive spatial research

SpatialAdaptive.h adds four-channel complex covariance, a Hermitian Jacobi eigensolver, fixed-elevation broadband MUSIC azimuth search, a conservative source-count heuristic, diagonal-loaded MVDR weights, two azimuth tracks, near-field point-source delays and relative gains, and a stereo alignment proposal. All analysis is worker-side. No new dependencies. No upstream code copied.

- accumulateBin<N>: Hann-windowed PCM-to-covariance for one positive-frequency bin; caller provides N samples per channel and independent frames. Multiple bins currently repeat FFT work; optimize shared FFTs before production.
- scanMusic: up to 16 frequency bins, 1-degree azimuth grid, known fixed elevation, 4 calibrated coplanar microphones, no range estimation. Rejects degenerate geometry, near-vertical elevation and frequencies above a conservative aperture-based alias limit. Score and source-count thresholds are uncalibrated heuristics. Closely spaced or coherent sources, reverberation and three-source cases are unverified.
- mvdr: Cholesky solve on loaded noise covariance. Apply the resulting complex weights per bin with y = inner(w,x). Requires target steering and noise-only covariance; no end-to-end STFT synthesis, adaptive covariance scheduling or click-free transitions yet.
- Tracker2: two circular azimuth tracks with prediction, assignment and four-frame dropout hold. No guaranteed identity through crossing or long occlusion.
- nearField: geometric direct-path relative delay and inverse-distance gain, not room simulation. No claim of distance estimation.
- alignment: maps an accepted signed lag into two causal cubic-delay targets, each at least one sample. Apply only after validation and smoothing; never alter polarity or original audio automatically.

### R3 measured evidence
Local GCC 14.2 C++17 Release with warnings-as-errors and ASan/UBSan: 3/3 CTest in each configuration. Analytic covariance plus three frequencies (1800/2300/2800 Hz) and synthetic four-channel PCM (48 windows, 512 samples, 48 kHz, 2250 Hz, additive deterministic noise) resolve azimuths -40 and +63 degrees for targets -0.7 and 1.1 radians. Worst analytic eigensolver residual 1.30e-15. MVDR target complex response error below 1e-9, interfering steering response below 0.04 at each tested frequency (over 27.9 dB amplitude rejection). These are synthetic acceptance results, not real-world separation performance. Tracking test uses supplied simulated peaks, not end-to-end real motion.

### Consumer integration contract
Sound Match: use GCC-PHAT on matched dry recordings, reject invalid/ambiguous results; alignment is opt-in and metadata records delay. Afar: use nearField for calibrated direct-path models, add room/air and distance cues separately. Spacer: use StereoBands on existing worker, compare masking and transient preservation before affecting audio. Separator: use measured four-channel geometry and noise covariance to produce per-bin MVDR weights, then implement verified overlap-add synthesis. Motion/Studio: use timestamped worker peaks/tracks, never infer absolute source positions from ordinary stereo. All existing product states/automation/UI untouched. Real calibrated recordings, Windows/host builds, CPU deadlines and actual product integration are outstanding.
