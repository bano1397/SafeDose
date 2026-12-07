# SafeDose requirements overview

**SafeDose** is a QNX 8.0 fault-resilient infusion safety simulator. It is an engineering demonstrator, not a medical device.

## Documents
- `safety_requirements.md`: the core invariant SR-0 and the rules SR-1 to SR-15.
- `functional_requirements.md`: FR-A (sensor resource manager), FR-B (controller), FR-C (supervisor), FR-D (gateway, bridge and dashboard), FR-E (tooling).
- `non_functional_requirements.md`: NFR-1 to NFR-12.
- `acceptance_criteria.md`: AC-1 to AC-21, each linked to a test ID.
- `risk_register.md`: the risks and their mitigations.

## Priority summary
- **Must have:**
  - `/dev/flow0` resource manager with fault injection;
  - controller with the 8-state machine and validation;
  - supervisor with a bounded restart policy and operator-gated recovery;
  - gateway, bridge and dashboard showing live QNX state, the incident timeline and replay;
  - fault-injection tests FI-01 to FI-12 run on QNX;
  - README and build instructions;
  - a video under 3 minutes.
- **Should have:**
  - multi-client resource manager;
  - controller self-restart;
  - slog2 logging;
  - test results panel;
  - one-click scenario runner.
- **Optional (only after the core is stable):**
  - an advisory AI summary of incidents (no control path);
  - a codelab PR for the Best Codelab bonus;
  - a secpol policy.
- **Excluded:**
  - hardware and patient data;
  - certification claims;
  - QNX benchmarks;
  - cloud services;
  - graphics on QNX.

## Refinement of the proposed states
- **Added:** `AWAITING_ACK`. Without it, "eligible for acknowledgement" would be a hidden flag inside RECOVERY_VALIDATION. As a visible state it is easier to test and easier for judges to see.
- **Kept:** `WARNING`, a transient anomaly state. New dosing requests are refused while in it.
- **Final list:** INITIALIZING, READY, WARNING, SAFE_HOLD, RECOVERY_PENDING, RECOVERY_VALIDATION, AWAITING_ACK, SHUTDOWN.
- **Dashboard only:** OFFLINE describes the link to QNX, not the controller's state.
