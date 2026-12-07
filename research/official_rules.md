# Official rules: QNX Global Hackathon 2026

Read from https://qnx.devpost.com/ (Overview, Rules, Resources, Updates, Discussions) in Shehar Bano's Chrome on 7 Dec 2026. The project gallery is not published yet.

## Dates
- Submission period: 2 Nov 2026, 11:00 ET to **15 Dec 2026, 14:00 ET**. That is **16 Dec 2026, 00:00 PKT**.
- Judging and public voting: 15 to 29 Jan 2027. Winners are announced around 4 Feb 2027.
- Our target: submit by 14 Dec. 15 Dec is a buffer day.

## Eligibility (Rules section 3)
- Open to individuals aged 18 or over, teams and organisations.
- Excluded: residents of countries where US or local law forbids taking part (Brazil, Russia, Crimea, Cuba, Iran, North Korea and other countries under OFAC sanctions); employees of the sponsor or Devpost; judges; their families.
- Pakistan is **not excluded**.
- A project must not have received funding, a contract or a commercial licence from QNX or Devpost.
- Discussion thread 45845: QNX (John Hanam) confirmed that a free QNX Everywhere licence holder may publish an open-source repository and **accept a cash prize**.

## What to build
- A working project that runs on or targets **QNX 8.0 (QNX Everywhere)**. Either:
  - an application, driver, library or component running on QNX 8.0 on any supported target, **including QEMU**; or
  - a host tool.
- It must install and run consistently, and work as shown in the video and described in the text.
- It must be new, or significantly updated since 2 Nov 2026.

## Categories (choose exactly one)
Robotics & Medical (our choice), Automotive & Mobility, Low-level Software, Developer Tooling & Host Tools, Open-Source Contribution & Ports.

## Submission requirements
1. A public GitHub, GitLab or Bitbucket repository with **all source, assets and build and run instructions**.
2. An open-source licence file that shows in the repository's About section.
3. The repository must show the project **genuinely builds for or runs on QNX 8.0**. Naming QNX in the README is not enough.
4. Build and run instructions stating the **QNX version, the target (hardware or QEMU) and the toolchain**.
5. A text description of features and functionality.
6. **Evidence of QNX use**: point reviewers to the exact files, functions, output and video moments.
7. A video **under 3 minutes**, public on YouTube, showing the project running on its target. No third-party trademarks or copyrighted music without permission. Judges need not watch past 3:00.
8. English for all materials.
9. The project must be free for judges to test until judging ends. Judges may judge from the description and video alone.

## Judging
- **Stage 1** is pass/fail: does the project fit the theme and use QNX?
- **Stage 2** uses four criteria with equal weight:
  1. **Technological Implementation**: how well built it is, effective use of QNX 8.0, a non-trivial implementation that really runs on QNX.
  2. **Design**: a complete, coherent product experience, not just a proof of concept.
  3. **Potential Impact**: a credible, specific real problem in a QNX market, and why a real-time foundation like QNX is the right choice.
  4. **Innovation & AI Creativity**: a creative, non-obvious use of QNX, and real understanding of the problem space.
- Ties are broken by the criteria in the order above, so Technological Implementation counts first.
- The sponsor may use expert panels, peer review or **automated AI-driven analysis**. So the repository and description must state their evidence explicitly.

## Prizes
| Prize | Amount |
|---|---|
| Grand Prize | $10,000, plus a podcast and a coffee chat with the QNX CEO |
| Best of Robotics & Medical | $4,000, plus a chat with a QNX executive |
| Runner-up, Robotics & Medical | $2,000 |
| Honourable mentions (3) | $1,000 each |
| Bonus: Best Codelab/Tutorial | $3,500. Codelab written during the submission period, URL given on the form. A pull request to github.com/qnx/codelabs counts (QNX, thread 45882). |
| Bonus: Best use of QNX-specific technologies | $3,500. Examples: native message passing, resource managers, microkernel architecture, boot customisation, real-time services, security policies. |
| Community Choice | Feature and swag |

**Limit:** one project can win at most one overall prize, one bonus prize and Community Choice.

## Licence restriction (IMPORTANT)
- The QNX Everywhere non-commercial licence, section 4.6(i), forbids publishing performance or functional evaluations of QNX software without written approval.
- QNX's ruling in thread 45882, from John Hanam (staff) on about 28 Nov 2026: submissions must **not include performance or functional evaluations or comparisons of QNX-provided software** (the RTOS, middleware).
- Entrants **may** evaluate and publish results about **their own software**.
- QNX staff also confirmed as acceptable:
  - counts from your own test suite and fault-injection runs (Sara S, manager);
  - showing a QNX feature doing its job, for example a restart, with no timing shown;
  - pass/fail results of your own deadline checks.
- What this means for SafeDose:
  - no QNX-vs-Linux comparisons;
  - no kernel latency or jitter figures;
  - every number we publish describes SafeDose's own behaviour and is labelled "QEMU x86_64 on Apple Silicon (emulated)".

## Common mistakes QNX warned about (Updates)
- Naming QNX without showing it.
- A private repository, or no licence.
- See the Updates page for the rest.

## Conflicts with the master prompt
- **None material.** The prompt's deadline and requirements match the official rules.
- **Weights:** the prompt shows 25% for each criterion. The rules say only "equally weighted", which is the same thing.
- **OS version:** the prompt says "macOS 26.3", but this Mac runs **macOS 27.2.1** (see `environment_audit.md`).

## Open questions (not asked yet, ask only if needed)
- Can a codelab PR that describes our own Docker and QEMU workflow on macOS also mention SafeDose? The rules say a codelab does not need to relate to the project, so it is allowed either way.
