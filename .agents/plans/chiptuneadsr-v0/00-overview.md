# Chiptune ADSR v0

Plan for Matt Spurlin's original Daisy Patch. No firmware has been implemented. Each gate controls its matching CV output. A note captures the four shared knob positions while both voices follow the same tempo and encoder depth. A full-range quarter-note attack at two bits crosses three voltage thresholds over one beat. Increasing depth adds thresholds without lengthening the attack.

## Application context

Inferred for a new personal firmware repository: has_active_users=false, backward_compatibility_required=false, feature_flags=not-applicable. No confirmation timestamp or digest exists. There are no prior firmware APIs, presets, migrations or rollout cohorts.

## Work order

1. [Envelope and clock](01-envelope-and-clock.md) defines the player controls, timing rules and deterministic native tests.
2. [Patch and display](02-patch-and-display.md) covers the DACs, MIDI receive path, interrupt ownership and both scope traces.
3. [Execution handoff](03-execution-handoff.md) specifies the host, cross-build and Matt-only bench checks.

[Selection record](research/decision.md) · [Grounding brief](research/brief.md) · [Technical references](research/sources.md)

The physical DAC and 1 ms update interval bound the staircase visible on the jacks. Adjacent high-depth settings can sound and look identical. The acceptance gates are the exact two-bit vector on host, independent gate operation, a reproducible ARM binary and Matt's scope measurements. This branch contains planning only.

Status: Ready for implementation planning handoff. Matt's four product choices have documented defaults; no interview is pending. Opus, Sol and agy completed the revised proposals and refinement. Final reviewed packet SHA-256: `d0547b709f6f143b53956bc3fc203a3fe535ed734ac0cf3c175af2f668323cf2`. [Review dispositions](research/refinement/dispositions.md) identify subsequent corrections. The application context above is inferred as requested.
