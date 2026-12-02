# R8.1 consumer components

CubicRingTap: causal four-point Lagrange interpolation on existing preallocated long delay ring, exact integer/zero delay, linear fallback below one sample, no added algorithmic delay. Moving 75.2–125.8 sample delays on 6 kHz sine: error-power ratios cubic/linear .0166116/.0120043/.000794634/.0000504418 at 44.1/48/96/192 kHz. Synthetic interpolation accuracy, not full Afar audio quality.

PhaseBandKey: separate mid/side TPT cascade power estimates and per-band max selection. A controlled mixed 500 Hz in-phase + 3 kHz antiphase test recovered the high-band detector energy 59.4–59.7 dB above mono fold-down leakage and retained low-band energy. Identical L/R matches mono detector exactly in tested signals. No FFT/lookahead; stereo filter-bank workload increases. The result is a detector test, not achieved suppression or a real audio separation score.

GCC Release CTest 11/11 and both new standalone ASan/UBSan tests passed. Windows/consumer full build, CPU, audio and UI verification outstanding. Defaults must remain unchanged until opt-in audio A/Bs verify the integrations. No physical array validation.
