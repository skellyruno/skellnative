# Forge fixed-prompt native graph DEV pilot

This is an **experimental stereo-only, headless, fixed-control effect**, not a general plugin generator or a release. It owns separate VST3 processor and controller class IDs. It does not modify existing products or expose nonfunctional controls.

## Immutable input

Prompt: `Create a stereo effect: gain -6 dB, lowpass 3.5 kHz, saturation 1.7.`

Forge checkout: `349035bdb4a465dadf53f29f77f00e8be3d508fd` (four imported Python files pinned by normalized SHA-256).
Generated C++ SHA-256: `aedf1f9be1706b036523ac1b3e238889f9f783ac7d3b36fafd8c9a8815f46679`.

Generation runs off the audio thread from the verified source. The controller and processor only accept the immutable graph-state token. The token retains the original source fingerprint fc248acebfee90484f8c00d31be04bc32836cbcb76ed7b86d7dbe87694eeb3bf for compatibility: V7 only changes the accepted sample-rate interval, not the DSP equations or graph. The new generated-source fingerprint above remains independently verified. The pilot opts into 1000–2000000 Hz including the official validator's nonstandard rates; existing PreparedGraph callers retain their previous bounds. A changed prompt must receive a different DEV product identity and its own qualification.

## Build and verify

Use the existing pinned, cached SDK and Forge checkouts. For the Windows public build, set `SKELLFORGE_SOURCE` to the exact local Forge checkout. This opts in to `SkellForgeGraphDev`, `SkellForgeGraphRuntimeTests` and `SkellForgeGraphBinaryTest`. Existing public CI includes them in the same build, validates factory metadata, runs the official SDK validator and loads the actual binary through the SDK host. The package is separate from other DEV plugins, with per-file hashes and commit/run metadata.

```powershell
cmake -S native/vst3 -B build-forge -A x64 -DSKELLNATIVE_STEINBERG_SDK=<cached-sdk> -DSKELLFORGE_SOURCE=<pinned-forge>
cmake --build build-forge --config Release --target SkellForgeGraphBinaryTest SkellForgeGraphRuntimeTests
ctest --test-dir build-forge -C Release -R SkellForgeGraph --output-on-failure
```

The runtime uses preallocated silent buffers; a silent-input flag does not skip the one-pole filter's tail. The two precisions share the same generated graph. Corresponding channel in-place processing is supported; overlapping cross-channel regions are outside the ABI contract. No audio-thread heap allocation, dynamic module loading or prompt execution is intended.

## Qualification boundaries

The SDK loaded-binary test is independent of the compiled processor, but is not Quick4, REAPER, FL Studio or Skell Studio. No custom UI exists yet. No production-grade saturation, automatable parameter state, live graph replacement or real cross-framework speed claim is made. Battle Mode must retain missing measurements and failed quality gates rather than produce a fabricated winner. Keep this pilot isolated until the real VST3 and host checks pass.

Next: automate new unique graph identities and parameter descriptors, real native editor, Quick4 capture and real DAW acceptance, and same-graph JUCE/native comparison with exact source/fixture/hardware provenance.
