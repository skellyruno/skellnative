# Snap native DEV checkpoint

- The new headless prototype reuses the exact baseline portable Snap engine, not the audition patch. Both variants remain covered by portable adapter tests; choosing baseline for first binary avoids promoting unapproved sound changes.
- Skelly Talk declares all 21 reference parameters, including sharp note labels, named choices and physical snap/curve values. IDs are hash-derived candidates, not binary-confirmed. Separate DEV processor/controller UUIDs and native state prevent accidental replacement of installed Snap.
- No custom editor yet. No production JUCE-state import, binary parameter equivalence or dynamic PDC restart notification verified. Never call host restart from the audio thread. Physical FL Studio and real-vocal tests remain release gates.
- The build is opt-in and uses the pinned public source overlay and compiler. The native binary requires official validator and control-contract tests before any owner preview.
