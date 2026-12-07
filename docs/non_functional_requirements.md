# Non-functional requirements

| ID | Requirement |
|---|---|
| NFR-1 | All native components are C99. They compile with `qcc -Vgcc_ntox86_64 -Wall -Wextra -Werror` and produce zero warnings. |
| NFR-2 | Every incoming message (resmgr write/devctl, IPC, gateway JSON) is checked for size, type and range before use. Copies are bounded and only `snprintf` is used. |
| NFR-3 | There is no dynamic memory allocation in the control loop. |
| NFR-4 | The build is reproducible with the documented commands and has no hidden manual steps. The only prerequisites are the QNX SDP and the container. |
| NFR-5 | Network exposure: the gateway is reachable only through QEMU user-mode NAT on Mac 127.0.0.1. The bridge binds only to 127.0.0.1. |
| NFR-6 | No secrets in the repository. `.gitignore` covers the SSH keys, `.env` files, the QNX SDK and build output. |
| NFR-7 | Honesty: every number shown is a SafeDose functional result labelled "QEMU x86_64 (emulated) on Apple Silicon". No QNX timing or comparison figures are shown (licence section 4.6(i)). |
| NFR-8 | The dashboard loads in under 2 s locally, shows no console errors, works at widths from 1280 px to 1920 px, and still reads at 1024 px. |
| NFR-9 | Disk: the repository and its build output stay under 200 MB. The project adds less than 1.5 GB in total, including `node_modules`. |
| NFR-10 | Cost: zero. No paid services and nothing in the cloud. |
| NFR-11 | Language: everything in English. The medical disclaimer appears in the README, in the dashboard footer and in the video. |
| NFR-12 | Code licence: Apache-2.0 (patent grant, OSI-approved, compatible with npm dependencies under MIT). |
