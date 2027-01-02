[Polski](../INSTRUKCJA.md) | **English**

# Kons K1 — Manual

How to run K1 in a virtual machine and on a laptop, install it, update it, turn on Secure Boot with K1's key, build it and test it. Project overview and security policy: [`README.md`](../../README.md) (Polish: [`README.pl.md`](../../README.pl.md)), [`SECURITY`](../../SECURITY). Roadmap and hardware tests (in Polish): [`DO_ZROBIENIA.txt`](../DO_ZROBIENIA.txt).

## What Is Already Here (0.33.8)
- **Where it runs:** virtual machine, USB stick and laptop disk. Verified laptops: ThinkPad X230, Lenovo IdeaPad 110, ASUS ROG Zephyrus G14 (2022). Installer can use the whole disk or free space **beside Windows**; Windows stays untouched.
- **Language and appearance:** Polish or English, selectable time zone (34 zones in Settings → Date and time, also applied to the browser and Store apps), light or dark theme, built-in wallpaper or your own photo, interface scale 75–150% (K1 picks it automatically for the screen). Chinese, Japanese and Korean text and emoji in K1 windows and on web pages. Desktop with icons, bottom taskbar, Start menu and top bar: network, battery, brightness, sound and clock.
- **Built-in K1 apps:** Files, Notes, Viewer (PNG, JPEG, GIF, BMP, WebP), Music (MP3, FLAC, WAV, Ogg Vorbis, including Hi-Res), Clock with a second world city, Calculator, Resources, Settings, Store and Installer.
- **Files:** Windows-style folders, Trash, drag-and-drop (also onto the windows of Notes, Viewer and Music), “Open with”. Everything is stored encrypted on the `K1-DANE` partition.
- **USB sticks and SD cards:** up to four at once, under their own names. K1 reads FAT, exFAT and NTFS, opens files straight from the stick and saves to FAT and exFAT.
- **Browser:** Firefox in its own micro-VM, with General, Bank and Private sessions. Web pages and videos can be accelerated by the graphics card (Intel Gen9 through Meteor / Arrow Lake, integrated and laptop AMD Radeon GPUs). Downloaded files go straight to Files.
- **Store:** LibreOffice, Discord and Spotify, each in its own micro-VM, with permissions shown before installation and independent updates.
- **Sound:** separate volume for every session, equaliser, Kons Spatial Audio, automatic switching to headphones, also on USB; the microphone is heard only by what the user allows, with an indicator shown on the bar.
- **Bluetooth:** keyboards, mice, headphones and speakers; a sign on the top bar, pairing in Settings → Bluetooth.
- **Notifications:** a new version of K1, pages from the Browser and Discord at the top right; the list under the bell, “Do not disturb”, sources in Settings → Notifications.
- **Network:** cable, Wi-Fi (Intel, Qualcomm up to Wi-Fi 7, MediaTek, Realtek, Broadcom, Marvell, Ralink; USB cards too) and the internet of an Android phone over a USB cable.
- **Laptop:** a touchpad with two-finger zoom and three-finger gestures, power plans, screen brightness, **sleep** (Start menu, lid, power button) with battery monitoring; hardware drivers and card firmware load on demand from the signed `sterowniki.img` image only for hardware present in the computer.
- **Security:** Secure Boot with K1's key, signed kernel modules loaded solely by the isolated `ladowacz` process, password entered only on the security screen (Ctrl+Alt+Del) and at startup, explicit consent for a new USB keyboard, network card or sound card, the data key out of memory during sleep, signed updates with automatic rollback, rescue mode.

**What is not here yet:** voice calls in web pages (Meet, Teams), webcam, audio over HDMI, the microphone of Bluetooth headphones, the internet of an iPhone over a cable, LTE modems, the sound of the newest Intel laptops (SoundWire), fast graphics on NVIDIA and Intel Arc cards, hibernation, automatic sleep on idle, writing to NTFS sticks. Full list (in Polish): [`DO_ZROBIENIA.txt`](../DO_ZROBIENIA.txt), section 3. Visual design (in Polish): [`WYGLAD.md`](../WYGLAD.md).

## Running in a Virtual Machine
1. Download the image: **Releases** → latest `k1-vX.Y.Z` → `k1-X.Y.Z.iso`. It holds the whole system: from the disc K1 starts, opens the Browser and installs onto the machine's disk.
   (Or Actions → “K1 build and tests” → latest green run → Artifacts → `k1-<version>-obraz`.)
2. **VirtualBox** (recommended): New machine → type *Other Linux (64-bit)*. A hard disk is needed only for installing (at least 8 GB).
   - Memory: at least **2048 MB**, **4096 MB** with the Browser; processors: **2**.
   - Mouse and keyboard work out of the box. The pointing device may be a PS/2 mouse or a USB tablet (System → Motherboard); with the tablet there is no need to capture the pointer.
   - **Turn “Enable EFI” on** (System → Motherboard) if you want to install K1 onto the machine's disk: an installed K1 only starts with UEFI. From the disc alone K1 works without it too, and the Installer says when it is missing.
   - Display: graphics controller **VMSVGA**, video memory **64 MB or more** (higher resolutions need more video memory). Choose the resolution inside K1 under **Settings → Display** (interface size — “Scale” — is there too; in a VM K1 normally picks 100%). If VMSVGA shows no picture at all, switch the controller to **VBoxSVGA** — K1 will then use the firmware framebuffer (under EFI this defaults to 1024×768; for a larger mode, run:
     `"C:\Program Files\Oracle\VirtualBox\VBoxManage.exe" setextradata "VM NAME" VBoxInternal2/EfiGraphicsResolution 1920x1080`).
   - Storage: optical drive → select the downloaded ISO file. Network and sound work with VirtualBox's default cards (also with the type *Other/Unknown*); both may be turned off.
   - **Installing onto the machine's disk:** *Install K1* on the welcome screen, or the K1 mark → **Installer**. After installing, take the disc out of the drive and start the machine again. K1 can be used from the disc alone too, but the data disappears on shutdown.
   - **The browser in a virtual machine** needs virtualization turned on in the machine itself: System → Processor → “Enable Nested VT-x/AMD-V” (when the box is grey: `VBoxManage modifyvm "VM NAME" --nested-hw-virt on`). We have not yet tried the browser in VirtualBox itself; a real computer is the surest way.
3. Start the VM. After a few seconds the welcome screen appears (the language first), then the desktop. With a PS/2 mouse, click inside the VM window to capture it (Right Ctrl releases it). Polish diacritics: Right Alt + letter (e.g. Right Alt + a = ą).
4. Shutting down: K1 icon on the bottom taskbar → **Shut down**.

K1 also runs in VMware (UEFI or BIOS; UEFI for installing onto the disk) and QEMU/virt-manager (`std` or `virtio` graphics card; not `vmware` — the VMware driver does not work with QEMU's virtual card). Hyper-V (generation 1 from the disc only, generation 2 from the disk too; Secure Boot off or with K1's key) has its drivers since 0.33.6, but nobody has checked it yet.

## Running on a Laptop — From a USB Stick, With Persistent Data
A separate image is provided for USB sticks: **`k1-X.Y.Z-usb.img.xz`** (in Releases). It includes space for user data (settings, notes) — **encrypted on the same USB stick**. Without an explicit user decision, K1 **never writes anything to the laptop's internal disk** — only Installer modifies it (step 7). The USB stick itself will be completely overwritten.
1. Write `k1-X.Y.Z-usb.img.xz` to a USB stick (≥ 2 GB): on Windows use **Rufus** → choose the file (Rufus decompresses `.xz` automatically; if prompted, choose DD image mode) → Start. Alternatively use balenaEtcher.
   (The `.iso` image also boots and installs from a USB stick, but without persistent storage — everything disappears on shutdown, and Settings → Password reports “No place for data was found”. You can verify storage status in Settings → About: “Data: encrypted on the K1 USB stick (partition K1-DANE)”.)
   From the very first boot, the USB stick uses its entire capacity for data (used and free space: Settings → Storage).
2. Turn on the laptop, press **F12** repeatedly (other laptops: Esc, F8, F9 or F11) and select the USB stick (USB HDD). The laptop boots via UEFI (ThinkPad: Startup → **UEFI/Legacy Boot**: *Both* or *UEFI Only*).
   **Secure Boot can stay enabled.** If the computer does not yet know K1's key, instead of booting straight into the system it shows the **“One more step: K1's key”** card — the section “Secure Boot With K1's Key” below walks through it step by step. Developer builds (without a release signature) require Secure Boot to be turned off.
3. After a few seconds the **welcome screen** appears: choose the language (Polish or English), theme (light or dark) and what to do next — *Install K1* (Installer opens right in the same place; step 7) or *Use it from the USB stick*. Along the way, the **“Your computer”** card shows what K1 sees — processor, graphics cards, memory, disks, Secure Boot and TPM — and whether fast graphics will be available. Then the desktop opens. On subsequent boots from the same USB stick K1 will not ask again; it can be installed at any time via Installer from the Start menu.
   Keyboard, TrackPoint, touchpad (pointer movement, clicks, two-finger scrolling and zoom; three fingers up show the windows, down the desktop, sideways the next window) and a USB mouse with scroll wheel should all work. On the top bar next to the speaker icon sits the battery indicator (percentage; lightning bolt when the charger is connected — updates within 15 s; clicking it opens a pop-up with remaining time and power draw). Next to the battery sits the **sun icon**: clicking it opens the “Brightness” pop-up with a slider; brightness can also be adjusted in Settings → Display and with the brightness keys (Fn), which briefly show a sun pill at the top of the screen. K1 never goes below 5% so the display never turns completely black; after a restart, brightness stays where the computer left it. On external monitors without host-controlled backlight (and in virtual machines) the sun icon is hidden. **Interface scaling** is chosen automatically for the display (automatic scale: X230 and IdeaPad — 100%, Zephyrus G14 — 150% because of its high pixel density). A different scale can be picked in **Settings → Display → Scale** (75, 100, 125 or 150%; scales too large for the screen are greyed out) — the desktop and K1 windows update immediately, browser sessions on their next start. **Refresh rate** defaults to the highest rate the display reports (Zephyrus G14 — 120 Hz, X230 and IdeaPad — 60 Hz); a lower rate to save battery can be selected in the same place, next to resolution.
4. Shutting down: K1 icon → **Shut down** (the laptop powers off by itself), then remove the USB stick.
   **Sleep:** K1 icon → **Sleep**, closing the lid, or a short press of the power button. A key press, power button or opening the lid wakes the laptop; windows and sessions stay as they were, and if a password is set K1 asks for it upon wake-up. K1 monitors the battery while asleep, checking it periodically and performing a clean shutdown at 5%. Duration and battery drain of the last sleep are shown in Settings → Battery. If the screen remains blank after waking up, press the power button once: K1 re-initialises the display (a second press puts it back to sleep). Do not unplug the USB stick K1 is running from while the computer is asleep. Holding down the power button forces power-off as usual.
5. Persistence check: change the wallpaper or theme (Settings), write something in Notes, shut down and start again — everything should return. Without a password the data is encrypted, but anyone holding the USB stick can read it.
6. Password (only on K1's security screen): **Ctrl+Alt+Del** → *Password* → type the password twice → Save (on first boot K1 also prompts “Set a password”). On the next startup the password screen appears. **A forgotten password = a new account** (data encrypted with the old password is lost — the USB stick must be written again). Any window that asks for the K1 password in the middle of a session is a fake — K1 only asks for it after Ctrl+Alt+Del and at startup.
   **If K1 fails to boot:** press **Esc** during the first second of startup (or K1 opens the menu automatically after two failed starts) → *Rescue mode*: *Start the previous version* (right after installing: *Start the spare copy*) or *Save a report to a USB stick* (a FAT32 USB stick — attach the report to a GitHub issue). If nothing appears for 90 s after boot (stuck on the logo or a black screen), K1 automatically writes a report to any connected ordinary FAT32 USB stick.
7. **Installing to the laptop disk** (whole disk): K1 icon → **Installer** (or *Install K1* straight from the welcome screen) → select a disk (each disk states what K1 can do on it) → *Install* (on a disk with Windows: *Whole disk* → *Next*) → type **DELETE** (in Polish: **USUŃ**) → *Erase all and install*. **Everything on that disk will be erased** (Windows, files). Once “Done” appears: *Shut down*, remove the USB stick and power on the laptop — K1 boots from the disk (if not: F12 → disk), and encrypted user data gets the entire disk. Language and theme carry over from the USB stick; other data on the stick is not copied (fresh account). **Set a password** (step 6) — without it, a thief can read the data on the laptop. Disk size: at least 4 GB (K1 uses 3 GB for the system and updates, the rest is for user data).
   **If the installation fails**, the window says what happened, where (the disk, the stick or the disc) and what to do now; a second try starts where the first one stopped. “Save a report to a USB stick” collects everything a bug report needs. K1 tries the disk first and erases only then. The disk holds two copies of the system: if one breaks, rescue mode starts the other.

   **Installing beside Windows** (Windows stays untouched; K1 only uses free space, at least 16 GB):
   1. In Windows, **save your BitLocker recovery key** if the drive is encrypted: search for “Manage BitLocker” → “Back up your recovery key” (or Microsoft account → Devices). Windows may ask for it once after changes to the computer's boot configuration.
   2. **Make free space:** right-click Start → *Disk Management* → right-click drive C: → *Shrink Volume* → enter how many MB to free (e.g. `40000` is ~40 GB) → *Shrink*. This creates “Unallocated” space — do not format it. K1 never shrinks Windows partitions itself.
   3. Windows *Fast startup* does not interfere with K1 (K1 never reads the Windows partition) — there is no need to turn it off.
   4. Boot K1 from the USB stick → **Installer** → select the disk → *Install* → **“Next to other systems”** → *Next* → set the **“Start K1 by default”** toggle (when off, the computer keeps booting Windows as before and K1 is chosen from the boot menu) → *Install*.
   5. **Boot menu:** at power-on press **F12** (ThinkPad; others: Esc, F8, F9 or F11) → *Kons K1* or *Windows Boot Manager*.

   On a disk with K1 installed beside Windows, Installer also offers **“Again in K1's place”** (Windows stays, K1 data is erased) and **“Remove K1 from this disk”** (after typing DELETE; the space returns as “Unallocated” — *Extend Volume* in Windows reclaims it, and “Kons K1” is removed from the boot menu). One K1 installation per disk.

   **Updating over the network:** K1 on disk checks automatically (when connected to the internet and every 6 hours), downloads a new version and tells you with the notification “A new version of K1 is here” at the top right — it installs only after *Install* is clicked; a downloaded version waits 20 minutes before K1 offers it (so if someone compromised K1's GitHub account, there is time to pull the release). Everything lives in **Settings → Updates**: *Check now*, *Check automatically*, *Go back to the previous version*. When running from a USB stick, K1 only notifies that a newer version exists — write a new USB stick.
   New versions are published either by the project maintainer (new features) or by the GitHub robot (Linux kernel and browser security fixes, described as “This update has important security and quality fixes.”) — every release passes the full test suite and is signed with K1's key; K1 accepts nothing else.

   **Update channel (Main and Beta):** in **Settings → Updates** the user can choose the **Main** channel (default, recommended — stable releases and robot security updates) or **Beta** (new features earlier, labelled “BETA”, may contain bugs). Switching from Beta back to Main does not downgrade immediately: K1 stays on the current Beta version with an explanation until Main publishes a newer version (to return sooner, use *Go back to the previous version* if the previous slot holds a Main release). If Beta changes are ever discarded, the project maintainer publishes a **rollback release** (Main code with the next version number) so Beta laptops return to Main through a normal update with no data loss. Procedures for promoting to Main, discarding Beta, reverting a single Beta and emergency fixes (in Polish): [`aktualizacja.md`](../komponenty/aktualizacja.md#procedury-gałęzi-beta-adr-0090), [`robot.md`](../komponenty/robot.md#procedury-gałęzi-beta-i-rola-robota-0220-krok-8-adr-0090).

   **Updating from a USB stick** (K1 on disk without internet): write the newer `k1-…-usb.img.xz` to a USB stick, **start K1 from the internal disk** (without F12), plug in the USB stick, open **Settings → Updates** → *Update K1 on the disk to …*. Only the system is replaced — user data stays untouched.
   K1 checks the hash and signature of the system and refuses downgrades to older versions (that is why booting from the disk is preferred: the installed system verifies the stick, not the other way around).
   The new version is written **beside** the current one (A/B): after reboot it starts as a trial, and if it fails to boot, the previous version comes back automatically and K1 reports this in a desktop pop-up and in Settings → Updates. Updates also replace boot files (shim, GRUB) safely, even if power is lost mid-update.

8. **Browser:** Start menu → **Browser** — genuine Firefox inside a separate virtual machine (zone).
   **First, enable virtualisation once in the BIOS:** ThinkPad X230 — F1 → Security → Virtualization → “Intel Virtualization Technology” and “Intel VT-d Feature”: *Enabled*; IdeaPad 110 — F2 → Configuration → “Intel Virtual Technology”: *Enabled*; ASUS laptops with AMD processors (e.g. Zephyrus) — F2, Advanced mode (F7) → Advanced → “SVM Mode” (sometimes under “CPU Configuration”): *Enabled*; F10 to save. Without this, K1 will report that the browser cannot start.
   Sessions (“Which session to open?” pop-up when clicking Browser): **General** and **Bank** remember sign-ins, bookmarks and history (encrypted inside K1's data); **Private** forgets everything on close. Under Settings → **Browser** you can toggle remembers/forgets, rename sessions and use “Clear data…”.
   **Memory:** K1 shares out the computer's memory every second: first every session gets what it needs, then what is on the screen gets more. 768 MB on a 4 GB computer (1 GB from 6 GB up) stays with K1. On 4 GB the Browser and Discord fit together, or two light sessions. When RAM runs low, K1 takes memory from background sessions little by little, then shows the “Low memory” pop-up listing the sessions with a “Close” button for each. **Resources → Memory** shows who uses it; the lighter part of the bar is files a session keeps at hand, which K1 takes back when they are needed (more: [`pamiec.md`](../komponenty/pamiec.md), in Polish).

## Signing Key (Repository Maintainer, One-Time Setup)
GitHub signs K1 releases with a key known only to the repository owner (and GitHub Actions). **The key is never placed anywhere else — neither in the repository nor in a chat with an assistant.**
1. On Windows, open **PowerShell** and run (generates 32 random bytes):
   `$b = New-Object byte[] 32; [Security.Cryptography.RandomNumberGenerator]::Create().GetBytes($b); [Convert]::ToBase64String($b)`
2. Copy the output (44 characters ending in `=`). Store it safely as well (in a password manager) — without it, it is impossible to ship an update that an installed K1 will accept.
3. GitHub → project repository → **Settings** → **Environments** → **New environment** → name `release-signing` → **Configure environment** (if it is already on the list, just open it).
4. **Deployment branches and tags** → **Selected branches and tags** → **Add deployment branch or tag rule** → `main`, then the same for `beta`. From now on only releases get the key, never a PR (ADR 0125).
5. Below, **Environment secrets** → **Add environment secret**: Name `K1_KLUCZ_PODPISU`, Value: the copied string → **Add secret**.
6. If the key has been a secret of the whole repository so far: once Main has K1 0.31.0 or newer, remove the old entry (**Settings** → **Secrets and variables** → **Actions** → **Repository secrets** → `K1_KLUCZ_PODPISU` → the bin). To check: **Actions** → **Daily announcement** → **Run workflow** on `main` ends green.
7. The next release will be signed (release description: “System: podpisane kluczem K1”). Install it **from scratch** or update to it — from then on, the installed K1 will only accept releases signed with this key. The same secret also derives the Secure Boot key — nothing else is needed.

## Secure Boot With K1's Key
With Secure Boot enabled, the laptop will only boot a K1 signed with K1's key — a tampered or corrupted system will not start. Computers ship knowing only Microsoft's keys, so K1's key has to be enrolled once. A human at the keyboard must do this; K1 cannot enrol its own key.

**On first boot (USB stick, disc or disk), with Secure Boot enabled:**
1. K1 shows the **“One more step: K1's key”** card with the same steps as below (**L** switches language). Press **Enter**.
2. The blue **MokManager** screen opens (English only): press any key within 10 seconds. Then use the arrow keys: **Enroll key from disk** → Enter → **K1-EFI** → Enter → **K1.cer** (first on the list) → Enter.
3. **Continue** → **Yes** → finally **Reboot**.
4. The computer restarts and K1 boots normally. The card will not appear again — including after future updates.

If 10 seconds pass without a key press, the card simply comes back. **B** opens the BIOS settings, **S** shuts the computer down.

**A firmware error appears instead of the card** (“Secure Boot Violation”, “Invalid signature”): the computer does not even trust Linux's bootloader. On some newer laptops (ThinkPads, “Secured-core”) enable **Allow Microsoft 3rd Party UEFI CA** in the BIOS; on older machines without that option, turn Secure Boot off, boot K1 and enrol the key as described below.

**From a running K1** (with Secure Boot still turned off): Start menu → **Installer** → **Secure Boot…** at the bottom → **Prepare the K1 key** → **Restart**. On the blue screen press any key within 10 seconds → **Enroll MOK** → **Continue** → **Yes** → password **kons** → **Reboot**. Then turn Secure Boot on in the BIOS. Installer → Secure Boot… will show “on, K1 key: enrolled”.

**BitLocker:** if Windows encrypted with BitLocker is installed alongside K1, changing Secure Boot settings may cause Windows to ask for its *recovery key* — keep it at hand (Microsoft account → Devices) or suspend BitLocker protection in Windows beforehand.

## Reporting Bugs
Security vulnerabilities should be reported privately as described in [`SECURITY`](../../SECURITY). For all other feedback use **Issues → New issue** (templates: *Feedback z testu*, *Błąd*, *Pomysł*). Please include the K1 version, laptop model, BIOS version and the report from Settings → About → “Save a report to a USB stick”. Checklist of what to test in a new release (in Polish): [`DO_ZROBIENIA.txt`](../DO_ZROBIENIA.txt), section 4.

## How to Check Tests Without Installing Anything
Every change to the system passes the full test suite on GitHub before landing on `beta` or `main`:

1. **Pull requests** tab → closed PR → **Checks** tab (or **Actions** → “K1 build and tests” → run for the PR branch).
2. Green ✔ means the system built cleanly and passed all tests (logs and screenshots are in the `k1-<version>-logi` artefact). After merging, CI runs build and release only.

## Building and Testing (for Developers)
Ubuntu 24.04:
```bash
scripts/przygotuj-srodowisko.sh   # packages (once)
scripts/zbuduj.sh                 # kernel + programs + images + ISO → build/wynik/
scripts/testy.sh                  # all tests (QEMU, including negative tests)
scripts/uruchom-qemu.sh           # manual boot; log: build/qemu/serial.log
scripts/uruchom-qemu.sh --iso build/wynik/k1-$(cat VERSION).iso --uefi --vga virtio   # like in a VM
```
Details: [`ARCHITECTURE.md`](ARCHITECTURE.md), [`docs/TESTY.md`](../TESTY.md) (in Polish).

## Documentation
- [`ARCHITECTURE.md`](ARCHITECTURE.md) — how K1 is built, repository map
- [`RISKS.md`](RISKS.md) — what the system does not protect against yet
- [`docs/DO_ZROBIENIA.txt`](../DO_ZROBIENIA.txt) — roadmap: current state, next steps, owner decisions and laptop test checklist (in Polish)
- [`docs/SPEC.md`](../SPEC.md) — master specification (in Polish), [`docs/adr/`](../adr/README.md) — architecture decision records (in Polish)
- [`docs/komponenty/`](../komponenty/) — detailed description of every system component (in Polish)
- [`docs/SLOWNIK.md`](../SLOWNIK.md) — K1 glossary, one word = one meaning (in Polish)
- [`docs/WYGLAD.md`](../WYGLAD.md) — visual design decisions (in Polish), [`docs/TESTY.md`](../TESTY.md) — testing (in Polish)
- [`docs/ZALEZNOSCI.md`](../ZALEZNOSCI.md) — third-party dependencies and rationale (in Polish)
- [`CHANGELOG.md`](../../CHANGELOG.md) — changes in every release (history up to 0.18.x is in the previous repository, [Conrad3k/Kons-OS](https://github.com/Conrad3k/Kons-OS)) (in Polish)
