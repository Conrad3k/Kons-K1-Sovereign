[Polski](README.md) | **English**

# Kons K1 "Sovereign"
An open-source operating system built on the Linux kernel, under the Apache 2.0 licence. What sets it apart from other systems based on the Linux kernel is its own architecture: third-party applications run in isolated environments, without giving up GPU acceleration.

K1 is the first release of the Kons system. It is covered by full update support and is currently in active development (more below).

*This is a translation. If the two versions ever differ, the Polish one is binding.*

## Languages
K1 speaks Polish and English. You choose the language on the welcome screen when you start K1 from a USB stick, and you can change it at any time in Settings → Appearance. The code, the documentation in `docs/` and the system's own logs are in Polish.

## Hardware Requirements
To run K1, a computer must:

- Have a 64-bit x86 processor.
- Have virtualisation enabled in the BIOS (without it, third-party applications such as browsers will not start).
- Have at least 2 GB of RAM.
- Have at least 20 GB of disk space.
- Secure Boot support is recommended.

## GPU Acceleration Support

The system currently supports integrated and dedicated AMD cards, as well as Intel cards from the Intel HD/UHD Graphics series. Support for newer Intel chips is planned.

IMPORTANT: GPU acceleration, especially on AMD, may contain bugs and cause visual artefacts. If you have epilepsy, we recommend not using acceleration before the 1.0.0 release.

## Secure Boot

For the first start, turn Secure Boot off in the BIOS, and then activate it in the installer once the system is installed. This is because K1's cryptographic signature is not known to motherboards, as it does not come from a large corporation.

## Code and Artificial Intelligence
The system's own code was written by the following LLM models:

- Claude Opus 5.5, at the "High" effort level - Responsible for the whole foundation of the system - the Supervisor (Nadzorca), the graphics and its built-in applications.
- Gemini 4 Neon, at the "xHigh" effort level - Working as the second main system engineer since version 0.21.5.

Every session uses our own "Kons-Dev" skill, which keeps development tied to strict documentation rules. Since version 0.21.5 we also aim to be independent of LLM providers and to have both main engineers, Claude and Gemini, verify each other's code.

The project is supervised by Konrad Wieczorek, known by the pseudonym "Conrad3k", who is also the owner and maintainer of the Kons system.

Found a bug? Be sure to read "SECURITY".

## Supported Versions

| System Version  | Support Status               | Security Updates                 |
| ------          | ---------------------------- | -------------------------------- |
| K1              | Active development (<1.0.0)  | Until 31 January 2028 (at least) |

## Updates Are the Foundation of Security

We ship them automatically, by means of a robot, as soon as a new stable release of the Linux kernel or of the built-in Firefox browser appears. In parallel, K1 is tested for vulnerabilities in its own code and for further ways of isolating the user's sensitive data.

The end of support for the system is planned for no earlier than 31 January 2028. We declare that we will meet this commitment; should unexpected circumstances arise, we will inform users both in the repository and with a message in K1 itself.

## Vision and Development

In recent years and months, LLM agents have shown an enormous growth in their capabilities. We can all see where this may lead and how great the threats on the digital horizon may be. That is why K1 is designed the way it is: we want to build a system that, in uncertain times, assumes from the outset that a breach may happen somewhere, and does not let it turn into a domino effect. The decision to publish the whole source code has similar motives: a system developed by a single person can earn trust only by making it physically possible for anyone to have an LLM agent analyse the code, line by line.

K1 is currently in a phase of verification, compatibility improvements and audits before the release of version 1.0.0. New features are being added too. The project stands on solid foundations and has already been through several independent audits, but the full functionality and compatibility that a user expects from a modern operating system have not been implemented yet.

## Security, Technical Debt and Vibe-Coding

A project of this scale, written by language models, grows astronomically fast, and with it grows the number of potential security vulnerabilities. To counter this, we have worked out an iron rule of tests and audits which, combined with dedicated skills, aim to thoroughly verify every newly added function and feature.

Every function in the code is documented. This makes it quick to understand what is responsible for what, while keeping the growth of technical debt to a minimum. There are also separate sessions in which the number of unnecessary dependencies between functions is reduced.
