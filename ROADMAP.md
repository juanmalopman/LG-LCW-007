# LG LCW-007 Wi-Fi Bridge Roadmap

## ❓ Why this firmware?
Inside the air conditioner, LG's module talks to the A/C over a serial link and to LG's servers over the internet. With this firmware, it answers your own network instead: a browser or a program anywhere in it can read and control the A/C by itself.

It began as a copy of a lights controller for the SAM E53. The coding standards, the build script, the TCP/IP code, the log, the timers and the form of the HTTP requests come from there.

## ⛔ Scope & Non-Goals
*   **Platform:** Only the LG LCW-007 (Realtek RTL8711AM). No effort will be made to port this firmware to other modules.
*   **LG's Protocol:** The firmware takes care of the link with the A/C, and passes values on by their number. What they mean and which ones make sense together is up to the program that asks. The automatic fan and the exact target are the only exceptions.
*   **HTTP:** One kind of GET request and no pages. No HTTPS either.
*   **Network:** One WPA2 network and one fixed IP address, both written in the code. No DHCP and no setup page.
*   **OTA Updates:** No Over-The-Air (OTA) updates are planned. New versions are installed with a J-Link.
*   **Realtek's Code:** The Wi-Fi library and FreeRTOS are only there for the radio. No lwIP.

## ✅ Phase 1: A Bridge in RAM
*Goal: Run on the module without touching its flash.*
- [x] **New Chip:**
    - Build with Realtek's SDK, load into RAM through the J-Link and log over RTT.
- [x] **Wi-Fi:**
    - Join a WPA2 network, and answer ARP, ping and TCP over it.
- [x] **Bridge:**
    - Pass the bytes between a TCP client and the A/C, both ways. The HTTP requests of phase 3 have replaced it.

## ✅ Phase 2: Into the Flash
*Goal: The module starts its firmware by itself.*
- [x] **Installation:**
    - `-CheckFlash` and `-Install` in `build.ps1`. Tested on a PC, with an emulated module and supply failures in the middle of writing.
- [x] **On the Module:**
    - Nothing in the flash is write-protected, and the J-Link can still connect after a start from the flash. Debug and Release have been installed several times.

## ✅ Phase 3: HTTP
*Goal: Control the A/C from a website, without knowing anything about its serial link.*
- [x] **LG's Protocol:**
    - Greet the A/C, acknowledge its messages, repeat what gets lost and keep all of its values.
- [x] **Requests:**
    - Commands and state in a single GET request with a password, for up to 8 clients at once. Tested with the A/C: all modes, fan, temperature, vane, jet, light, energy saving and timers.
- [x] **Automatic Fan:**
    - The module picks the fan's speed from the room temperature and the target. The A/C's remote control hasn't been tried with it yet.
- [x] **Exact Target:**
    - The module keeps the A/C from going past the target, by giving it other ones. The remote control hasn't been tried with it either, and nobody has watched it for hours in winter.

## 🚧 Phase 4: Robustness (Current Focus)
*Goal: Leave it alone for months.*
- [x] **Failures:**
    - The watchdog restarts the module 30 s after the firmware gets stuck or crashes. Tested on the module with an endless loop and with a crash.
- [x] **Lost Network:**
    - After switching the router's Wi-Fi off and on, the module joins again.
- [ ] **Power-Up:**
    - Switch the A/C's supply off and on: the module starts by itself.
    - The same while the router is off: it joins once the router is back.
- [ ] **Whole Night:**
    - Ask for the state every minute for hours, without a single failure.

## 🏁 Phase 5: Final Installation
- [x] **Clean-Up:**
    - Remove what was left of the lights controller.
- [x] **Final Version:**
    - Release, installed and tested without a program connected to the J-Link.
- [ ] **Safety:**
    - Check whether the A/C's low-voltage side is isolated from the mains before a J-Link is connected there again.
