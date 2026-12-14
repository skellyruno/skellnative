# Interactive Forge DEV pilot

Separate from the fixed Graph DEV pilot. Forge f690378e generates graph code, parameter descriptors, and preset fingerprint from the fixed initial prompt. Processor and controller use separate DEV IDs. The Windows target consumes the generated graph and controls, accepts bounded host sample-offset step events, and transfers preset snapshots through lock-free atomic mailboxes (host state writers serialized outside process()). No UI thread accesses live DSP state. The SkellDraw editor uses the generated IDs for begin/edit/end host gestures, a resizable three-knob panel and actual physical-value readouts.

The public Windows workflow builds the exact pinned source and runs official validator, portable contract tests and independent loaded-binary automation/state/audio plus five real editor captures before packaging. No physical DAW, Quick4 or release qualification implied. Continuous automation ramps, smoothing and production catalog reservation remain outstanding.

To opt in locally, add -DSKELLFORGE_INTERACTIVE_SOURCE=<exact-local-forge-checkout> to the existing cached Windows SDK configuration. Build SkellForgeInteractiveBinaryTests and SkellForgeInteractiveContractTests and run CTest -R SkellForgeInteractive. The bundle and captures are separate artifacts.
