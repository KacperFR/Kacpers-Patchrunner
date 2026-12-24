<p align="center">
  <img src="CheatRunner.png" alt="Kacpers-Patchrunner" width="240"/>
</p>

<h1 align="center">Kacpers-Patchrunner</h1>

<p align="center">
  <b>PS5 Firmware 14.23 port of <a href="https://github.com/notmaj0r/CheatRunner">CheatRunner</a> (v0.18.1) — web-based game patch &amp; cheat loader for PlayStation 5.</b>
</p>

<p align="center">
  <a href="https://github.com/KacperFR/Kacpers-Patchrunner/releases/latest"><img src="https://img.shields.io/github/v/release/KacperFR/Kacpers-Patchrunner?label=Release&logo=github&color=blue" alt="Latest release"/></a>
  <a href="https://github.com/KacperFR/Kacpers-Patchrunner/actions/workflows/build.yml"><img src="https://img.shields.io/github/actions/workflow/status/KacperFR/Kacpers-Patchrunner/build.yml?label=Build&logo=github" alt="Build status"/></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/License-GPLv3-blue.svg" alt="License: GPLv3"/></a>
</p>

---

**Kacpers-Patchrunner** is a PS5 firmware **14.23** port of **[notmaj0r/CheatRunner](https://github.com/notmaj0r/CheatRunner)** (`v0.18.1`), built for applying single-player game patches (such as 60 FPS, resolution, and QoL patches) and managing cheats over a web dashboard on port `9999`.

### What Changed for PS5 Firmware 14.23

- **Built against `ps5-payload-dev/sdk` HEAD**, which adds full `0x1423` (14.00–14.42) kernel offsets (`KERNEL_ADDRESS_ALLPROC`, `KERNEL_ADDRESS_ROOTVNODE`, `KERNEL_OFFSET_VMSPACE_P_ROOT = 0x1d0`, `KERNEL_OFFSET_VMSPACE_VM_PMAP = 0x2e8`) used by CheatRunner's CR3 page-table walker (`src/cr_mdbg.c`), privilege bootstrap (`src/jb.c`), and SceShellUI injector (`src/elfldr.c`).
- **`crt1.o` compiled from SDK source with `clang-18` / `lld-18`** (following [0iy/ps5-14.23-build-guide](https://github.com/0iy/ps5-14.23-build-guide)), avoiding the silent pre-`main()` crash on 14.23 caused by the `clang-22` `crt1.o` shipped in the SDK v0.50 release ZIP. Both `CheatRunner.elf` and the embedded `cr_getdata_payload.elf` link against this source-built `crt1.o`.
- **Clean CI build** via GitHub Actions (`ubuntu-24.04`) with automated `__kernel_init` verification and GitHub Release packaging, plus a `Makefile` guard so clean builds use the committed pre-generated `src/dashboard_*.inc` assets without requiring omitted generator scripts.
- **Native PS5 Media tab shortcut (`KPRN00001`)**: Automatically registers a **Kacpers Patchrunner** WebApp tile (`applicationCategoryType: 65536`) in the PS5 **Media** tab that opens `http://127.0.0.1:9999/` directly in the PS5 browser (no PKG file needed; respects `tile_autoinstall_enabled` and `http_port` in `config.ini`).
- Compatible with the **[ElNino](https://github.com/BreadJS/elnino)** WebKit jailbreak chain (`14.00–14.23`) and `elfldr`.

---

## Features

- **PS-Game-Patch XML patches** — version-aware (`AppVer`) single-player game patches (60 FPS, resolution, QoL), with mask-version support and automatic boot-time re-application via **Autoload Profiles**.
- **Games library** — PS5 / PS4 / Apps filters, covers, title ID, version, play time, last played, and one-click launch.
- **Local cheat files** — `.mc4`, `.shn`, and `.json` support with post-write verification, rollback, and crash-suspect detection.
- **Community sources** — download cheat & patch repositories directly to the console with live progress.
- **One payload, one dashboard** — serves the entire frontend from `CheatRunner.elf` at `http://<PS5-IP>:9999` on desktop, tablet, or phone (with QR code and 16 languages).
- **Optional controller shortcut & game menu** — off by default; can be enabled in Settings.

---

## Getting Started (PS5 14.23)

### Requirements

- A PS5 on firmware **14.23** jailbroken with **[ElNino](https://github.com/BreadJS/elnino)** (or another compatible 14.23 jailbreak running `elfldr` on port `9021`).
- A PC, phone, or tablet on the same local network.

### Run

1. Download `CheatRunner.elf` from the [latest release](https://github.com/KacperFR/Kacpers-Patchrunner/releases/latest).
2. Send `CheatRunner.elf` to your PS5's ELF loader (`<PS5-IP>:9021`).
3. Open **Kacpers Patchrunner** from the PS5 **Media** tab (auto-registered on first launch), or open the dashboard from any browser on your LAN:

   ```text
   http://<PS5-IP>:9999
   ```

### Local Patch & Cheat Paths

Patches are scanned from:

```text
/data/cheatrunner/patches/xml_prospero   ← PS5-native patches
/data/cheatrunner/patches/xml            ← PS4 BC / general patches
/data/elf-arsenal/patches/xml            ← elf-arsenal cross-compatibility
/data/cheatrunner/patches                ← loose .xml files
```

Cheats are scanned from:

```text
/data/cheatrunner/cheats                 ← primary path (mc4/, shn/, json/)
/data/etaHEN/cheats                      ← etaHEN cross-compatibility
/data/elf-arsenal/cheats                 ← elf-arsenal cross-compatibility
```

> **Tip for boot-time patches (e.g. 60 FPS patches):** Apply the patch once while the game is running, click **Save Autoload Profile** in the **Patches** tab, then restart the game so it is applied automatically at startup.

---

## Building from Source

The easiest way is the included GitHub Actions workflow ([`.github/workflows/build.yml`](.github/workflows/build.yml)), which runs on `ubuntu-24.04`, builds `ps5-payload-dev/sdk` HEAD with `clang-18` / `lld-18`, verifies `crt1.o`'s `__kernel_init` size (`>= 3000` bytes), and produces `build-make/CheatRunner.elf`.

To build manually on Ubuntu 24.04 / Linux:

```bash
sudo apt-get update
sudo apt-get install -y clang-18 lld-18 llvm-18 build-essential binutils python3 curl unzip git

# 1. Install SDK release ZIP (provides prebuilt libc++)
curl -fSL -o /tmp/ps5-payload-sdk.zip \
  https://github.com/ps5-payload-dev/sdk/releases/latest/download/ps5-payload-sdk.zip
sudo unzip -q -o /tmp/ps5-payload-sdk.zip -d /opt
sudo chown -R "$(id -u):$(id -g)" /opt/ps5-payload-sdk

# 2. Overlay ps5-payload-dev/sdk HEAD compiled with clang-18 / lld-18
git clone --depth=1 https://github.com/ps5-payload-dev/sdk.git /tmp/ps5-sdk-src
make -C /tmp/ps5-sdk-src install DESTDIR=/opt/ps5-payload-sdk LLVM_CONFIG=/usr/bin/llvm-config-18

# 3. Verify crt1.o (__kernel_init should be ~3830 bytes, NOT 2920)
readelf -s /opt/ps5-payload-sdk/target/lib/crt1.o | grep __kernel_init

# 4. Build CheatRunner.elf
make -j"$(nproc)" PS5_PAYLOAD_SDK=/opt/ps5-payload-sdk LLVM_CONFIG=/usr/bin/llvm-config-18
```

Output: `build-make/CheatRunner.elf`.

---

## Disclaimer

This project is **not a jailbreak**, **not an exploit**, and **not for stock/retail consoles**. It is intended strictly for applying local single-player game patches and trainers on your own already-jailbroken PS5. Runtime memory patching can crash games or corrupt saves — always back up your saves first.

---

## Credits

- **[notmaj0r](https://github.com/notmaj0r)** — creator and maintainer of **[CheatRunner](https://github.com/notmaj0r/CheatRunner)**, which this 14.23 port is based on (`v0.18.1`).
- **[ps5-payload-dev](https://github.com/ps5-payload-dev)** — [PS5 Payload SDK](https://github.com/ps5-payload-dev/sdk), `elfldr`, and `ftpsrv`.
- **[0iy](https://github.com/0iy)** — [ps5-14.23-build-guide](https://github.com/0iy/ps5-14.23-build-guide) documenting the `clang-18` `crt1.o` fix for PS5 14.23.
- **[BreadJS](https://github.com/BreadJS)**, **Ascend**, and **GK1899** — [ElNino](https://github.com/BreadJS/elnino) 14.00–14.23 WebKit jailbreak.
- **[etaHEN](https://github.com/etaHEN/etaHEN)** (LightningMods), **[onionHEN](https://github.com/aydencharles/onionHEN)** (aydencharles), **[illusionyy](https://github.com/illusionyy/ps-game-patch)** (PS-Game-Patch), and all upstream CheatRunner contributors and community cheat/patch authors.

---

## License

Licensed under the **GNU General Public License v3.0** (same as upstream CheatRunner). See [LICENSE](LICENSE).
