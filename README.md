# LG LCW-007 Wi-Fi Bridge Firmware

C firmware for the **LG LCW-007**, the Wi-Fi module inside LG air conditioners (Realtek **RTL8711AM**, a Cortex-M3 with Wi-Fi). It replaces LG's firmware: the module joins your network, and any browser or program there can read and control the A/C with plain HTTP requests. No cloud, no account and no app.

## ✨ Core Features

* **HTTP on One Side:** A single GET request sends the A/C a command and returns its whole state: temperatures, mode, fan, timers, power consumption and more.
* **LG's Protocol on the Other:** The module greets the A/C over its serial link, acknowledges its messages, repeats what gets lost and always knows the latest values.
* **Automatic Fan:** If you want, the module picks the fan's speed by itself: fast while the room is far from the target, slow once it's there.
* **Exact Target:** If you want, the module keeps the A/C from going past the target, like heating up to 29 °C when you asked for 25 °C.
* **Custom TCP/IP Stack:** Hand-written ARP, ping, TCP and HTTP, without lwIP. Realtek's Wi-Fi library and FreeRTOS are only there for the radio.
* **Joins Again by Itself:** If the network disappears, or isn't there yet at power-up, the module keeps trying until it's back. If the firmware gets stuck, the watchdog restarts the module.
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
| `src/ethernet.c` | ARP, ping and TCP, for up to 8 clients at once |
| `src/http.c` | Reads the requests and answers them |
| `src/ac.c` | Talks with the A/C in LG's protocol |
| `src/regulator.c` | The automatic fan and the exact target |
| `src/uart.c` | Serial link with the A/C (9600 baud, 8N1) |
| `src/led.c` | LED at `PB_3` of the chip: off, and it flashes once with every command. What the module changes by itself doesn't count |
| `src/watchdog.c` | Restarts the module if the infinite loop stops |
| `src/rtt.c` | Log |
| `src/tick.c`, `src/critical_section.c` | Timers and protection from interrupts |
| `src/wifi_stubs.c` | Functions that Realtek's library asks for and this firmware doesn't need |
| `src/flash_writer.c` | Not part of the firmware: a small program that `build.ps1` runs in the module to write its flash |

## 📡 Network Configuration

Copy `secrets/secrets_example.h` to `secrets/secrets.h` and fill it in. Git ignores that file.
* **Wi-Fi name and password:** The network has to be 2.4 GHz with WPA2.
* **Device IP:** `192.168.0.2` by default. The module doesn't ask the router for an address, so use one that the router doesn't give to other devices.
* **Port:** `8888` by default.
* **Password for the requests:** `AAA` by default. Use only letters and digits, because it's part of an address.

## 🌡️ Controlling the A/C

There's one kind of request. Right after the `?` comes the password, and right after the password what you want:

| Request | What it does |
|---|---|
| `GET /?AAAZ` | Only asks for the state. The A/C doesn't notice |
| `GET /?AAA1F7:1,1F9:0,1FA:6,1FE:44` | Sends the A/C a command: on, cool, fan at full speed, 22 °C |
| `GET /?AAA1F7:0` | Switches it off |

A command is a list of up to 16 values, separated by commas. Each one is the value's number in LG's protocol (3 hexadecimal digits), a colon and the value itself (decimal, up to 65535).

The answer to all of them is the A/C's state in the same form, with every value that it has reported so far, and the module's own ones (`400` to `402`) at the end:
```
06C:1,1F7:1,1F9:0,1FA:6,1FD:48,1FE:44,20D:0,...,400:0,401:0,402:44
```
After a command, the answer comes once the A/C has reported what has changed, after about 0.3 s. **It always shows what the A/C is really doing.** If the A/C ignores a command, the answer comes after 1 s with the old values.

If something goes wrong, there's a short text instead:

| Status | Text | Reason |
|---|---|---|
| 400 | `Wrong command` | It doesn't look like the ones above. The A/C didn't get anything |
| 400 | `Only GET /? works here`, `The request is too long` | It isn't one of the requests above |
| 403 | `Wrong password` | |
| 504 | `No connection to the A/C` | It has never answered, or not for a while |
| 504 | `No answer from the A/C` | It has stopped answering during this command |

### What you can change

| Number | What it is | Values |
|---|---|---|
| `1F7` | Power | `1` on, `0` off |
| `1F9` | Mode | `0` cool, `1` dry, `2` fan only, `4` heat, `6` auto |
| `1FA` | Fan | `2` to `6` for the speeds F1 to F5, `8` for natural wind |
| `1FE` | Target temperature | In half degrees: `44` is 22 °C. Dry and fan only don't use it |
| `321` | Vertical vane | `0` default, `1` to `6` fixed, `100` swing |
| `323` | Jet | `1` on, `0` off. In heat, the A/C makes a `2` of the `1` |
| `20D` | Energy saving | `1` on, `0` off. Only in cool |
| `21F` | Light of the display | `1` on, `0` off |
| `21A` | Sleep timer | Minutes until it switches off, up to 420. `0` for none. It counts down |
| `21B`, `21C` | Off timer, on timer | Minutes, up to 1440. `0` for none. They count down |
| `400` | [Automatic fan](#the-automatic-fan) | `1` on, `0` off. It belongs to the module, the A/C doesn't know it |
| `401` | [Exact target](#the-exact-target) | `1` on, `0` off. It belongs to the module too |

### What you can only read

| Number | What it is |
|---|---|
| `1FD` | Room temperature, in half degrees |
| `06C` | `1` while it's cooling or heating |
| `2B3`, `232` | Power in W, and energy in Wh since it was switched on |
| `22A` | How hard the compressor works, `0` to `15` |
| `2FB`, `331` | Target and actual speed of the fan, in 10 rpm |
| `221` | Error code, `0` for none |
| `402` | The target that the A/C has right now. `1FE` is always the one that you asked for, and only the [exact target](#the-exact-target) makes a difference between them |

### What the A/C expects
* **Mode, fan and target temperature go together**, all three in the same command. It ignores them one by one.
* **The target goes from 18 to 30 °C in cool and auto, and from 16 to 30 °C in heat.** A lower one becomes the lowest one. With a higher one, the A/C ignores the whole command.
* **To switch it on**, send the power first and those three behind it, like in the example above. Alone, `1F7:1` is ignored. Without it, those three also switch the A/C on.
* **It beeps at every command**, so don't repeat them. Asking for the state is silent.
* **While it's off**, the light, the on timer and the off timer still work. It ignores the vane, the sleep timer, jet and energy saving.
* **Jet** sets F5 and 18 °C (30 °C in heat), and they stay like that after it. To end it and get your own values back with one command, put its `0` first: `323:0,1F9:0,1FA:4,1FE:45`. In auto, jet also changes the mode to cool.
* **Energy saving** raises a lower target to 22 °C. Changing to heat ends it.

All of this was tested with one A/C. Others may have other values.

### The automatic fan
None of the A/C's own speeds is automatic, so the module can take care of it. `GET /?AAA400:1` switches it on, also together with other values: with `1F9:0,1FA:6,1FE:44,400:1`, the module puts the right speed in the place of the `6`, so the A/C only beeps once. From then on, the speed follows how far the A/C still has to cool or heat:

| Room and target | Speed when getting further apart | Speed when getting closer |
|---|---|---|
| At the target or past it | F1 | F1 |
| 0.5 °C apart | F1 | F2 |
| 1 °C | F2 | F3 |
| 1.5 °C | F3 | F4 |
| 2 °C | F4 | F4 |
| 2.5 °C | F4 | F5 |
| 3 °C or more | F5 | F5 |

* **Past the target means too cold in cool and too warm in heat.** Then the room only needs time, so F1 is enough. In auto, the A/C goes for the target from both sides, so only the distance counts.
* **The A/C beeps at each change**, so there are at least 2 minutes between two of them, and the two columns keep the speed from changing back and forth. After a new mode or target, it changes at once.
* **Picking a speed ends it**, with the remote control or with a command that has `1FA` and no `400:1`. If the remote control changes something else at the same time, it goes on.
* **It waits** while the A/C is off, in dry and fan only (they have no target) and during jet, and goes on by itself afterwards.
* **It's off after a restart of the module**, and the fan keeps its last speed.

### The exact target
The A/C often goes on past the target, above all in heat. `GET /?AAA401:1` makes the module stop that, and `GET /?AAA401:0` ends it. In both directions, the module gives the A/C other targets than yours:

* **Braking:** Once the room is 1 °C past your target and the A/C still works, it gets a target that is 6 °C less far (lower in heat, higher in cool), so it stops. When the room is back to half a degree, the braking ends.
* **Learning:** After each braking, the A/C's normal target also stays 1 °C less far than before, up to 6 °C, so it stops earlier by itself. If the room then stays 1 °C or more short of your target, half a degree of that goes away every 20 minutes. Another mode starts from zero.

What you should know about it:
* **`1FE` is always your target,** in commands and in answers. The A/C's own display shows the other one, and so does `402`.
* **The A/C beeps at each change.** In a simulated room with an A/C that goes 4 °C too far, there were 8 changes in the first 35 minutes and none after that.
* **It only works in cool and heat.** In auto, nobody knows whether the room is past the target or on its way there. While the A/C is off, in the other modes and during jet, it waits.
* **A new target counts right away,** from a command or from the remote control.
* **It's off after a restart of the module,** and the A/C keeps the last target that it got. Switching it off gives the A/C your target back, except while the A/C is off.

There's no PID controller on purpose, neither for the fan nor for the target. The A/C already regulates the temperature with its compressor, there are only 5 speeds and a sensor with steps of half a degree to go by, and it beeps at every change.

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
.\build.ps1 -Release -Install
```
It refuses to write if the flash isn't the expected one, if part of it is write-protected, or if the J-Link couldn't connect anymore afterwards. At the end, it reads everything back, compares it and restarts the module.

**3. Ask for the state** in a browser, with your own address and password: `http://192.168.0.2:8888/?AAAZ`. The module needs up to 25 s to join the network.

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
The module keeps the last 4 KB of the log until somebody reads it, so you can also connect later. It shows every message between the module and the A/C, and never the password.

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

### HTTP Isn't Encrypted
Whoever can listen to the connection can read the password. Your own Wi-Fi is encrypted, but a request from outside your network travels in the open unless something like an HTTPS proxy is in between.

### The First Request Can Take Longer
A device that hasn't talked with the module for a while has to ask the whole network for its address first. Wi-Fi doesn't repeat such questions when they get lost, so that can take some seconds. After that, the state arrives within milliseconds.

---
*For what's done, planned and out of scope, see `ROADMAP.md`.*
