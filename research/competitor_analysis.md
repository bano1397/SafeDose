# Competitor and prior-art analysis

## Closest existing work
| Project | What it is | Similar | Different from SafeDose |
|---|---|---|---|
| **FDA / UPenn Generic PCA pump (GPCA)**: https://rtg.cis.upenn.edu/medical/gpca/gpca.html, https://www.fda.gov/medical-devices/infusion-pumps/infusion-pump-software-safety-research-fda | A reference hazard analysis and safety requirements, with UPPAAL models, verified and turned into generated code on a real PCA pump | Infusion safety requirements and safe states | Formal verification and design-time work. It is not an RTOS process-isolation and runtime fault-recovery demonstrator. SafeDose has **no** formal verification. |
| **MathWorks Infusion Pump example**: https://www.mathworks.com/matlabcentral/fileexchange/121303-infusion-pump | Model-based design and test of a pump in Simulink | Pump control simulation | A desktop simulation. No OS-level driver isolation and no process restart. |
| **QNX resmgr samples** (`/dev/sample`, in the QNX 8.0 docs) | Skeleton resource managers | Same API family | No safety logic, supervision or recovery |
| **OpenAPS** | Open-source automated insulin dosing | Dosing safety limits | Different domain (insulin, phone or Raspberry Pi). Not researched in depth. |

## Hackathon entries seen in Devpost Discussions (7 Dec)
- QNX Trace Studio, qnx-mcp, CAN FD for QNX in QEMU
- F Prime port
- open62541 and libmodbus ports
- Pathfuzz (fuzzing resource managers)
- A service-readiness fault-injection developer tool
- A C++ AI gateway port
- Raspberry Pi control-loop entries

**Overlap risk:**
- **Pathfuzz** and the **service-readiness tool** also inject faults into QNX processes. But they are developer tools, not an end-user medical product.
- **F Prime** (flight software with SLM restart) shows restart in another domain.
- **No medical or infusion entry is visible.** The gallery is unpublished, so this is **not proof** that none exists.

## What makes SafeDose distinctive (stated honestly)
1. **A domain product, not a tool.** It is a complete operator-facing safety system for a QNX medical-market scenario.
2. **"Restart is not recovery."** Most restart demos stop at "the process came back". SafeDose shows that a restarted driver must re-earn trust: a validation window of consecutive valid samples, then explicit operator acknowledgement, before dosing is allowed again.
3. **An explainable Safety Incident Replay** built from the controller's real event log. It shows what was received, which check failed, which state followed, and why recovery was or was not allowed.
4. **Every rule is traceable** to a requirement ID and a test ID that was run on QNX.

## Originality caveats
- None of these mechanisms is new in safety engineering. Plausibility checks, watchdogs, supervised restart and operator acknowledgement are standard practice. The originality is the combination, plus a judge-friendly explanation on QNX 8.0.
- We will **not** claim "first" or "unique".
