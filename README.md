# LG LCW-007 Wi-Fi Bridge Firmware

C firmware for the **LG LCW-007**, the Wi-Fi module inside LG air conditioners (Realtek **RTL8711AM**, a Cortex-M3 with Wi-Fi). It replaces LG's firmware: the module joins your network and passes every byte between a TCP client and the A/C, unchanged and both ways.

It never parses, answers or generates A/C messages. The program at the other end of the connection does that.

## ✨ Core Features

* **Transparent Bridge:** TCP port 8888 on one side, the A/C's serial link (9600 baud, 8N1) on the other.
* **Custom TCP/IP Stack:** Hand-written ARP, ping and TCP, without lwIP. Realtek's Wi-Fi library and FreeRTOS are only there for the radio.
* **Joins Again by Itself:** If the network disappears, or isn't there yet at power-up, the module keeps trying until it's back.
* **One Script for Everything:** `build.ps1` compiles the firmware, tries it out in the module's RAM or installs it in the flash, all with a J-Link.

## 🏗️ Architecture & Coding Standards

The firmware strictly enforces:
* **C23 Standard Compliance:** Leveraging modern C features (such as `constexpr`) where supported by the `arm-none-eabi-gcc` toolchain.
* **Strict Encapsulation:** Variables and functions are strictly scoped. Internal module logic utilizes `static` declarations to prevent namespace pollution and eliminate unnecessary global state.
* **Modular Includes:** Header inclusion is strictly minimized to what each specific module requires, eliminating monolithic global headers.
* **Namespace Prefixing:** All global/public functions utilize a strict module-prefix naming convention (e.g., `wifi_setup()`, `uart_write()`) to guarantee namespace clarity.

| File | What it does |
|---|---|
| `src/main.c` | Start and infinite loop |
| `src/wifi.c` | Joins the network and exchanges frames with Realtek's library |
| `src/ethernet.c` | ARP, ping and TCP |
| `src/bridge.c` | Passes the bytes between the client and the A/C |
| `src/uart.c` | Serial link with the A/C |
| `src/rtt.c` | Log |
| `src/tick.c`, `src/critical_section.c` | Timers and protection from interrupts |
| `src/wifi_stubs.c` | Functions that Realtek's library asks for and this firmware doesn't need |
| `src/flash_writer.c` | Not part of the firmware: a small program that `build.ps1` runs in the module to write its flash |

## 📡 Network Configuration

Copy `secrets/secrets_example.h` to `secrets/secrets.h` and fill it in. Git ignores that file.
* **Wi-Fi name and password:** The network has to be 2.4 GHz with WPA2.
* **Device IP:** `192.168.0.2` by default. The module doesn't ask the router for an address, so use one that the router doesn't give to other devices.
* **Port:** `8888` by default.

Any TCP client can connect there. Its bytes go to the A/C, and the A/C's bytes come back. There's only one client at a time: a new one replaces the one before. What the A/C sends while nobody is connected gets lost.

## 🔌 Wiring

| J-Link pin | Module |
|---|---|
| 7 | SWDIO |
| 9 | SWDCLK |
| 4 | GND |

The J-Link's pin 1 (VTref) isn't wired, so it needs a fixed 3.3 V: run `VTREF 3300` once in J-Link Commander, then unplug the J-Link and plug it back in.

The module's VIN gets 5 V from your own supply or 12 V from the A/C, never both.

⚠️ **Not checked:** whether the A/C's low-voltage side is isolated from the mains. If it isn't, a J-Link that's connected while the module is wired to the A/C puts your PC and you in danger.

## ⚡ Installing the Firmware

You need [Realtek's files](#realteks-files), and `arm-none-eabi-gcc` (14.2.1) and the J-Link software (V8.42) in your PATH. Run the script in PowerShell: `cmd.exe` also starts it, but drops its switches.

⚠️ **This overwrites LG's firmware.** Save a copy of the whole flash (4 MB) first if you may want it back.

**1. Look at the module's flash, without writing anything:**
```powershell
.\build.ps1 -CheckFlash
```
Nothing in red should appear. Before the first installation, it says that the flash doesn't hold this build.

**2. Build the firmware and write it into the flash:**
```powershell
.\build.ps1 -Install
```
It refuses to write if the flash isn't the expected one, if part of it is write-protected, or if the J-Link couldn't connect anymore afterwards. At the end, it reads everything back and compares it.

**3. Switch the module off and on.** From now on it starts this firmware by itself.

**If the installation gets interrupted**, run it again. The part that makes the flash start is written last. Without it, the chip waits with its debug port on, so the J-Link can connect.

| Switch | What it does |
|---|---|
| None | Builds with debug information and the log |
| `-Release` | The same, but optimized and without the log. Combine it with the ones below |
| `-Program` | Loads the firmware into the RAM and starts it, without touching the flash. At the next power-up, the module starts what's in the flash |
| `-CheckFlash` | Says whether the flash holds this build |
| `-Install` | Writes the flash |
| `-Rebuild` | Compiles everything again |

### The log
J-Link only knows this chip as a generic Cortex-M3, so RTT Viewer has to be told that the RTT control block is at `0x1006F000`:
```powershell
JLinkRTTViewer.exe --device CORTEX-M3 --connection usb --interface swd --speed 1000 --rttaddr 0x1006F000 --autoconnect
```
The module keeps the last 4 KB of the log until somebody reads it, so you can also connect later.

### The watchdog
If the radio doesn't start, or if the firmware gets stuck or crashes, the chip's watchdog restarts the module after 30 s. About 20 s later it's back in the network. After `-Program`, such a restart starts the version in the flash.

### How it starts
The chip's ROM copies Realtek's boot loader from the flash into the RAM and starts it. The boot loader does the same with the firmware, so everything runs from RAM.

| Flash address | Contents |
|---|---|
| `0x000000` | Realtek's boot loader |
| `0x005000` | Left as it is. Realtek's code keeps the calibration of the flash here |
| `0x00B000` | 16-byte header and the firmware |

Before that, the ROM switches the debug port off, and the boot loader only switches it on again if bit 0 of eFuse byte 211 is 1. That's why `build.ps1` checks it.

### Realtek's files
`vendor/realtek/` isn't in this repository because Realtek marks its files as proprietary. They come unmodified from [ambiot/amb1_sdk](https://github.com/ambiot/amb1_sdk), commit `63d5484`, in the same folders as there. Only the ones that `build.ps1` compiles, links or installs, and the headers they include, are needed.

## 📋 Known Issues & TODOs

### No Password on the Port
Everybody in your network can connect to the port and control the A/C.

---
*For what's done, planned and out of scope, see `ROADMAP.md`.*
