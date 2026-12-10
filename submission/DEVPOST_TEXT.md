DRAFT for Devpost. Shehar Bano pastes and submits it herself. Plain prose, no markdown symbols in the fields.

PROJECT NAME
SafeDose

TAGLINE
Restart is not recovery. A fault-resilient infusion safety controller on QNX 8.0.

INSPIRATION
Infusion pumps depend on sensor software, and software fails. Restarting a crashed driver is easy. Deciding when its data can be trusted again is the hard part, and it is where a careless design hurts a patient. I wanted to show, on a real-time operating system built for safety, what it looks like to get that decision right.

WHAT IT DOES
SafeDose is an engineering simulation of an infusion pump's safety controller. A simulated two-channel flow sensor runs as a QNX resource manager at /dev/flow0. A controller reads it ten times a second, checks every sample for freshness, range, plausibility, integrity, sensor flags and channel agreement, and allows the pump to run only when all of those hold. A supervisor restarts crashed or hung processes a bounded number of times and then latches. A restarted sensor never puts the system back into therapy by itself: it must deliver 50 consecutive valid samples and then a person must acknowledge. Every decision is logged with the safety rule that made it, and a dashboard shows live state, lets you inject faults, and replays incidents.

HOW I BUILT IT
Four QNX processes written in C and built with qcc from QNX SDP 8.0: the resource manager sensor, the controller with control, watchdog and server threads under a priority inheritance mutex, the supervisor using posix_spawn and waitpid, and a TCP gateway that only listens locally, reached through SSH, where the dashboard and the gateway prove to each other that they share a secret with an HMAC challenge response, so the secret never crosses the network. They talk through QNX message passing, pulses and devctl. The safety logic is plain C with no operating system calls, so the same code is unit tested on my Mac and on QNX. Everything runs in QEMU. On the Mac a small Node bridge relays the gateway to a React dashboard.

CHALLENGES
My first design bounded the call to the sensor with a kernel timeout. The hung driver test failed: the controller's call to the sensor stayed blocked, and the supervisor never detected the frozen driver. As the QNX documentation describes, a resource manager's channel waits for the server to answer the unblock request, and my hung driver never answers. Expecting the timeout alone to free the controller was my mistake. I fixed it with a higher priority watchdog thread that stops the pump if control cycles stop completing, and a supervisor ping that runs in its own thread and kills the hung driver. An independent review by an AI code-review agent then found that the pump target survived a controller crash, and that repeated dose requests could bypass the volume limit. A second round of AI-assisted adversarial review found that if only the supervisor died, the controller kept infusing. My first fix watched the parent process id, and that check never fired in the test, so the final fix checks directly whether the supervisor is still alive. All of these are fixed and covered by tests.

ACCOMPLISHMENTS
Five clean runs from a fresh build gave the same results on the QNX target in QEMU: all unit tests (52 of 52 in the latest run), 24 of 24 fault injection and recovery tests, 17 of 17 gateway and security tests, and 12 of 12 steps of the demo sequence driven through the whole stack. On the Mac, 21 of 21 bridge tests pass. Two rounds of adversarial review by AI review agents, which I checked and fixed myself, found real problems, including a supervisor crash that left the controller infusing unsupervised. Each was fixed and covered by a test, and the failing runs from before each fix are kept in the repository.

WHAT I LEARNED
A restart policy is not a safety policy. Liveness has to be checked from outside the call that might block. QNX's process model makes that natural: a driver is just a process that can be watched, killed and restarted without touching the kernel.

WHAT'S NEXT
A hardware watchdog or the QNX High Availability Manager to restart the supervisor itself, per message authentication of local QNX clients and of the gateway link, a tamper evident audit log, and running it on real QNX hardware.

BUILT WITH
QNX SDP 8.0, QNX Neutrino RTOS, C, qcc, QEMU, resource manager, message passing, pulses, devctl, slog2, Node.js, React, TypeScript, Vite, Docker

DISCLAIMER
Engineering simulation only. Not a medical device. No QNX performance figures are published.
