[Polski](README.md) | **English**

# Kons K1 "Sovereign"
An open-source operating system built on the Linux kernel, under the Apache 2.0 licence. What sets it apart from other systems based on the Linux kernel is its own [architecture](docs/ENGLISH/ARCHITECTURE.md): third-party applications run in isolated environments, without giving up GPU acceleration.

K1 is the first release of the Kons system. It is covered by full update support and is currently in active development (more below).


## What K1 Can Do

- **An isolated Firefox browser** - it runs in its own virtual micro-machine, with separate sessions: General, Bank and Private. A page that takes over the browser sees neither your files nor the rest of the system.
- **A store with applications** - LibreOffice and Discord, each in its own micro-machine and only with the access the Store shows before the installation.
- **Built-in applications** - Files, Notes, Image Viewer, Music (Hi-Res Lossless too), Clock, Calculator, Resources and Settings.
- **Encrypted data** - files, notes and settings are encrypted from the very first start. The password is set only on the security screen (Ctrl+Alt+Del), which no web page can forge.
- **Sleep** - from the Start menu, by closing the lid or with the power button. K1 does nothing in the background while it sleeps, watches the battery and shuts the computer down before it runs out.
- **Sound** - a separate volume for every session, an equaliser, Kons Spatial Audio, and a microphone heard only by what the user allows.
- **Two languages** - Polish and English, chosen at the first start and in Settings, along with a light and a dark theme.
- **Updates without risk** - a new version is installed beside the old one and starts on trial; if anything goes wrong, the previous one comes back. For the worst case there is also a rescue mode.

## Getting Started

1. Download the USB image from [Releases](https://github.com/Conrad3k/Kons-K1-Sovereign/releases) and write it to a USB stick (for example with Rufus).
2. Start the computer from the stick. The welcome screen asks for the language and the theme, and then shows the "Your computer" card - what K1 sees in it and whether fast graphics will be available - before you decide to install anything.
3. Use K1 from the stick or install it on a disk - on the whole disk or beside Windows.

Step-by-step details are in the [manual](docs/ENGLISH/MANUAL.md).

## Hardware Requirements
To run K1, a computer must:

- Have a 64-bit x86 processor.
- Have virtualisation enabled in the BIOS (without it, third-party applications such as browsers will not start).
- Have at least 2 GB of RAM.
- Have at least 20 GB of disk space.
- Secure Boot support is recommended.

## GPU Acceleration Support

The system currently supports integrated and dedicated AMD cards, as well as integrated Intel cards from the Intel HD/UHD Graphics series (from the sixth generation of Core processors) and newer ones, up to Meteor Lake and Arrow Lake. On older cards K1 works normally, while web pages and third-party applications are drawn by the processor. Support for the newest Intel chips and Arc cards is planned.

IMPORTANT: GPU acceleration, especially on AMD, may contain bugs and cause visual artefacts. If you have epilepsy, we recommend not using acceleration before the 1.0.0 release.

## Secure Boot

Secure Boot can stay on. K1's cryptographic signature is not known to motherboards, as it does not come from a large corporation, so at the first start K1's key has to be added once to the list of trusted ones. The system guides you through it: first it shows a screen saying what is about to appear and what to choose, and then it opens MokManager, where the key is added. Later starts and updates need nothing more.

On some newer laptops the BIOS option "Allow Microsoft 3rd Party UEFI CA" has to be turned on first.

## Code and Artificial Intelligence
The system's own code was written by the following LLM models:

- Claude Opus 5.5, 5.6 - Responsible for the whole foundation of the system - the Supervisor (Nadzorca), the graphics and its built-in applications.
- Gemini 4 Neon - Working as the second main system engineer since version 0.21.5.

Every session uses our own "Kons-Dev" skill, which keeps development tied to strict documentation rules. Since version 0.21.5 we also aim to be independent of LLM providers and to have both main engineers, Claude and Gemini, verify each other's code.

The project is supervised by Konrad Wieczorek, known by the pseudonym "Conrad3k", who is also the owner and maintainer of the Kons system.

Found a bug? Be sure to read "SECURITY".

## Supported Versions

| System Version  | Support Status               | Security Updates                 |
| ------          | ---------------------------- | -------------------------------- |
| K1              | Active development (<1.0.0)  | Until 31 January 2028 (at least) |
| Phoenix         | Not yet started              | Not yet defined                  |

## Updates Are the Foundation of Security

We ship them automatically, by means of a robot, as soon as a new stable release of the Linux kernel or of the built-in Firefox browser appears. In parallel, K1 is tested for vulnerabilities in its own code and for further ways of isolating the user's sensitive data.

The end of support for the system is planned for no earlier than 31 January 2028. We declare that we will meet this commitment; should unexpected circumstances arise, we will inform users both in the repository and with a message in K1 itself.

## Vision and Development

In recent years and months, LLM agents have shown an enormous growth in their capabilities. We can all see where this may lead and how great the threats on the digital horizon may be. That is why K1 is designed the way it is: we want to build a system that, in uncertain times, assumes from the outset that a breach may happen somewhere, and does not let it turn into a domino effect. The decision to publish the whole source code has similar motives: a system developed by a single person can earn trust only by making it physically possible for anyone to have an LLM agent analyse the code, line by line.

K1 is currently in a phase of verification, compatibility improvements and audits before the release of version 1.0.0. New features are being added too. The project stands on solid foundations and has already been through several independent audits, but the full functionality and compatibility that a user expects from a modern operating system have not been implemented yet.

## Security, Technical Debt and Vibe-Coding

A project of this scale, written by language models, grows astronomically fast, and with it grows the number of potential security vulnerabilities. To counter this, we have worked out an iron rule of tests and audits which, combined with dedicated skills, aim to thoroughly verify every newly added function and feature.

Every function in the code is documented. This makes it quick to understand what is responsible for what, while keeping the growth of technical debt to a minimum. There are also separate sessions in which the number of unnecessary dependencies between functions is reduced.

## Documentation

English documentation is available in [`docs/ENGLISH/`](docs/ENGLISH/):

- [Manual](docs/ENGLISH/MANUAL.md) — running K1 in a virtual machine or on a laptop, installation, updates, Secure Boot, building and tests.
- [Architecture](docs/ENGLISH/ARCHITECTURE.md) — repository map, build and boot flow, conventions and core mechanisms.
- [Known Limitations and Risks](docs/ENGLISH/RISKS.md) — what the system does not protect against yet or cannot protect against, current mitigations and plans.

Additional technical documentation (specification, ADRs, component descriptions and glossary) is located in [`docs/`](docs/) (in Polish).
