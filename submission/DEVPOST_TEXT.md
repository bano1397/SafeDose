DRAFT for Devpost. Shehar Bano pastes and submits it herself. Plain prose, no markdown symbols in the fields.

PROJECT NAME
SafeDose

TAGLINE
Restart is not recovery. A fault-resilient infusion safety controller on QNX 8.0.

INSPIRATION
Infusion pumps depend on sensor software, and software fails. Restarting a crashed driver is easy. Deciding when its data can be trusted again is the hard part, and it is where a careless design hurts a patient. I wanted to show, on a real-time operating system built for safety, what it looks like to get that decision right. This is a real problem: the US FDA announced its Infusion Pump Improvement Initiative in April 2010 after about 56,000 adverse event reports and 87 recalls involving infusion pumps between 2005 and 2009, and it named software defects among the most common problems (FDA white paper, fda.gov/medical-devices/infusion-pumps/white-paper-infusion-pump-improvement-initiative).

WHAT IT DOES
SafeDose is an engineering simulation of an infusion pump's safety controller. A simulated two-channel flow sensor runs as a QNX resource manager at /dev/flow0. A controller reads it ten times a second, checks every sample for freshness, range, plausibility, integrity, sensor flags and channel agreement, and allows the pump to run only when all of those hold. A supervisor restarts crashed or hung processes a bounded number of times and then latches. A restarted sensor never puts the system back into therapy by itself: it must deliver 50 consecutive valid samples and then a person must acknowledge. Every decision is logged with the safety rule that made it, and a dashboard shows live state, lets you inject faults, and replays incidents.

WHY QNX
On QNX the sensor driver is an ordinary user process, not part of the kernel. When it crashes or freezes, the kernel, the safety controller and the supervisor keep running: the controller stops the pump, and the supervisor kills and restarts the driver. That isolation is what makes it possible to restart a driver and then make it earn trust back. Real-time priorities let a watchdog thread outrank the control loop, and a priority inheritance mutex keeps a low priority thread from holding it up.

WHERE TO LOOK IN THE VIDEO
0:19 the four SafeDose processes on QNX 8.0 and a live read of /dev/flow0. 0:49 validation 50 of 50, then dosing refused before the operator acknowledges (0:57) and accepted after (1:03). 1:11 the sensor driver is killed: safe hold under rule SR-8, restart, and the system stops at awaiting operator, never READY by itself. 1:42 the two channels disagree: safe hold under SR-16. 2:03 the driver freezes: the watchdog stops the pump (safe hold, SR-8) and the supervisor restarts the driver (hang detections go from 0 to 1 at 2:13). 2:23 the audit log filtered by safety rule. 2:36 the saved fault injection results from clean run 4, 24 of 24 (the latest run, with one more test added since, passed 25 of 25).

HOW I BUILT IT
I built it myself, using AI coding assistants for code review and drafting; every change was tested on QNX before it was kept.
Four QNX processes written in C and built with qcc from QNX SDP 8.0: the resource manager sensor, the controller with control, watchdog and server threads under a priority inheritance mutex, the supervisor using posix_spawn and waitpid, and a TCP gateway that listens only on the local machine and is reached through SSH. The dashboard and the gateway prove to each other that they share a secret with an HMAC challenge response, so the secret never crosses the network. They talk through QNX message passing, pulses and devctl. The safety logic is plain C with no operating system calls, so the same code is unit tested on my Mac and on QNX. Everything runs in QEMU. On the Mac a small Node bridge relays the gateway to a React dashboard.

CHALLENGES
My first design bounded the call to the sensor with a kernel timeout. The hung driver test failed: the controller's call to the sensor stayed blocked, and the supervisor never detected the frozen driver. As the QNX documentation describes, a resource manager's channel waits for the server to answer the unblock request, and my hung driver never answers. Expecting the timeout alone to free the controller was my mistake. I fixed it with a higher priority watchdog thread that stops the pump if control cycles stop completing, and a supervisor ping that runs in its own thread and kills the hung driver. An independent review by an AI code-review agent then found that the pump target survived a controller crash, and that repeated dose requests could bypass the volume limit. A second round of AI-assisted adversarial review found that if only the supervisor died, the controller kept infusing. My first fix watched the parent process id, and that check never fired in the test, so the final fix checks directly, with kill(pid, 0), whether the supervisor is still alive. All of these are fixed and covered by tests.

ACCOMPLISHMENTS
Seven clean runs from a fresh build passed every suite on the QNX target in QEMU. The latest run: 52 of 52 unit tests, 25 of 25 fault injection and recovery tests, 17 of 17 gateway and security tests, and 12 of 12 steps of the demo sequence driven through the whole stack. On the Mac, 22 of 22 bridge tests pass. Two rounds of adversarial review by AI review agents, which I checked and fixed myself, found real problems, including a supervisor crash that left the controller infusing unsupervised. Each was fixed and covered by a test, and the failing runs from before each fix are kept in the repository.

SECURITY AND AI, BY DESIGN
Only root processes (the gateway and the operator tool) may start a dose, acknowledge, kill a process or reset the latch. The controller and supervisor check each sender's credentials with QNX ConnectClientInfoExt, and test FI-23 shows a normal user is refused while stopping a dose stays open to everyone, because stopping can never make things less safe. The dashboard includes an optional incident analyst that runs a local language model over the audit log. It is advisory only and is isolated by design: it reads events and returns text, and has no path to any command. A test feeds it a hostile model whose answer contains dose and kill commands, and proves that nothing reaches the gateway. AI can help a person understand an incident, but it never gets a vote on therapy.

WHAT I LEARNED
A restart policy is not a safety policy. Liveness has to be checked from outside the call that might block. QNX's process model makes that natural: a driver is just a process that can be watched, killed and restarted without touching the kernel.

WHAT'S NEXT
Who it is for: engineers who build safety software for infusion pumps and similar devices, as a worked pattern for recovering from sensor faults. A path to a real device would need real sensor and pump hardware, development under the medical device software standard IEC 62304 with a risk analysis, and independent verification; none of that is done here. Technical next steps: a hardware watchdog or the QNX High Availability Manager to restart the supervisor itself, per message signatures between local QNX processes on top of today's user id check, a tamper evident audit log, and running it on real QNX hardware.

BUILT WITH
QNX SDP 8.0, QNX Neutrino RTOS, C, qcc, QEMU, resource manager, message passing, pulses, devctl, slog2, Node.js, React, TypeScript, Vite, Docker

DISCLAIMER
Engineering simulation only. Not a medical device. No QNX performance figures are published.
