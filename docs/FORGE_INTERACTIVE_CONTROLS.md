# Forge interactive control binding (DEV)

This is a portable, renderer-independent SkellDraw interaction model. It sends
balanced begin/edit/end gestures through a delegate and uses exact generated
parameter identities/defaults. The test delegate drives the compiled generated
DSP on one thread to prove that edits affect audio. It is not a production DAW
controller; a real UI delegate must enqueue edits through the host, not mutate
audio-thread state directly.

## Reproduce the test

Use Forge commit `f690378e7c74d744e93eba5f62e508233e307249` and this native checkout.

From the Forge root:

```sh
python -m skellforge.factory_interactive --prompt "Create a stereo effect: gain -6 dB, lowpass 3.5 kHz, saturation 1.7." --product-uuid fca5187c-4222-4a45-a9d4-0fb843713b87 --out /tmp/forge-interactive
python -m skellforge.factory_control_header --prompt "Create a stereo effect: gain -6 dB, lowpass 3.5 kHz, saturation 1.7." --product-uuid fca5187c-4222-4a45-a9d4-0fb843713b87 --out /tmp/forge-interactive/GeneratedControls.h
```

From the SkellNative root:

```sh
c++ -std=c++17 -O2 -Wall -Wextra -Werror -Inative/skelldraw/include -I/tmp/forge-interactive native/skelldraw/tests/GeneratedKnobsTest.cpp /tmp/forge-interactive/graph.cpp -o /tmp/forge-knobs-test
/tmp/forge-knobs-test
```

The model is tested against actual generated DSP, not a screenshot, a native
VST3 GUI, or physical host automation. The fixed Forge Graph DEV VST3 is
unchanged. Its state and class IDs are intentionally not reused.
