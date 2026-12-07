# Problem validation

SafeDose is an engineering demonstrator. It is **not** a medical device, not clinically validated, and not compliant with or certified to any standard.

## The real problem (sourced)
- **FDA Infusion Pump Improvement Initiative (2010):**
  - FDA reports about **56,000 adverse event reports** linked to infusion pumps between 2005 and 2009, and **87 recalls** in the same period (70 of them Class II).
  - FDA states that "many of the problems that have been reported are related to software malfunctions". It gives examples such as a "key bounce" defect and confusing instructions.
  - FDA itself notes that its examples are illustrative, and that a report does not prove the device caused the event.
  - Sources: https://www.fda.gov/medical-devices/infusion-pumps/white-paper-infusion-pump-improvement-initiative and https://www.fda.gov/medical-devices/infusion-pumps/infusion-pump-improvement-initiative
  - We did not find an exact percentage of software-caused problems, so **we will not quote one**.
- **FDA guidance "Infusion Pumps Total Product Life Cycle" (Dec 2014):**
  - It identifies common problems in software, human factors and reliability.
  - It asks for hazard analysis, information on alarms and safety control mechanisms, and a safety assurance case.
  - It names alarm failures in both directions: missing alarms and false alarms.
  - Source: https://www.fda.gov/regulatory-information/search-fda-guidance-documents/infusion-pumps-total-product-life-cycle
- **Standard hazard categories:** free-flow, occlusion, air-in-line, sensor faults, dose and programming errors, alarm handling.
- **Context only, no compliance claimed:**
  - IEC 62304 (software life cycle, classes A/B/C)
  - IEC 60601-2-24 (infusion pumps)
  - ISO 14971 (risk management)

## The specific problem SafeDose addresses
Software in a dosing device must never act on data it cannot trust, and must recover safely when a component fails. SafeDose demonstrates the **runtime architecture** for four failure classes:
1. **Untrustworthy sensor data:** stale, out of range, implausibly changing, or corrupt.
2. **Unsafe commands:** a dosing request outside limits, or one arriving when the system isn't ready.
3. **Component failure:** the sensor driver process crashes or hangs, or the controller process crashes.
4. **Unsafe recovery:** a restarted component must not silently resume dosing. Recovery needs a validation period plus explicit operator acknowledgement.

**Note:** stale-data handling and post-restart recovery are SafeDose design concerns. No FDA source names them in those exact words, so we present them as our design choices and not as FDA findings.

## Why a QNX microkernel fits
- Drivers run as separate user-space processes (resource managers). A crashing sensor driver cannot corrupt the controller's memory.
- The controller learns of the failure through IPC, by disconnect pulses or failed I/O, and enters a defined safe state.
- QNX markets certified variants (QNX OS for Safety, IEC 62304 Class C) for exactly this domain. SafeDose uses the **non-certified** QNX SDP 8.0 and claims nothing about certification.

## Out of scope (stated in README and video)
- Real pumping hardware, motors and patient data.
- Air-in-line and occlusion physics, beyond simulated sensor status flags.
- Clinical drug libraries.
- Formal verification (unlike UPenn GPCA).
- Certification, and any statement of standards compliance.
- QNX performance or timing evaluation (licence section 4.6(i)).

## What we can credibly demonstrate
Every claim below will be backed by a test ID that was actually run on QNX:
- Rejected unsafe requests, with the reasons shown.
- Defined safe-state entry for each injected fault.
- Detection of a killed driver, a bounded restart policy, and no automatic return to READY.
- An auditable incident timeline built from the controller's real event log.
