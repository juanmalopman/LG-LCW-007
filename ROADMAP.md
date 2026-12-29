# LG LCW-007 Wi-Fi Bridge Roadmap

## ❓ Why this firmware?
Inside the air conditioner, LG's module talks to the A/C over a serial link. This firmware turns the module into a plain bridge, so a program anywhere in the network can use that link by itself.

It began as a copy of a lights controller for the SAM E53. The coding standards, the build script, the TCP/IP code, the log and the timers come from there.

## ⛔ Scope & Non-Goals
*   **Platform:** Only the LG LCW-007 (Realtek RTL8711AM). No effort will be made to port this firmware to other modules.
*   **A/C Messages:** The firmware passes them on and nothing else. Understanding them is up to the program at the other end.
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
    - Pass the bytes between the TCP client and the A/C, both ways. The A/C has answered a test message.

## 🚧 Phase 2: Into the Flash (Current Focus)
*Goal: The module starts the bridge by itself at power-up.*
- [x] **Installation:**
    - `-CheckFlash` and `-Install` in `build.ps1`. Tested on a PC, with an emulated module and supply failures in the middle of writing.
- [ ] **Measurement on the Module:**
    - Check the write protection of the flash and eFuse byte 211 with `-CheckFlash`.
- [ ] **First Installation on the Module:**
    - After switching it off and on, the A/C answers the test message and the J-Link still reads the log.

## 🛡️ Phase 3: Robustness
*Goal: Leave it alone for months. All of this has only been tested on a PC so far.*
- [ ] **Lost Network:**
    - Switch the router's Wi-Fi off and on: the module joins again.
    - Power up the module while the router is off: it joins once the router is back.
- [ ] **Release Build:**
    - Install it and repeat the test message.
- [ ] **Whole Night:**
    - Keep one client connected for hours, with a message every minute.
- [x] **Failures:**
    - The watchdog restarts the module 30 s after the firmware gets stuck or crashes. Tested on the module with an endless loop and with a crash.

## 🏁 Phase 4: Final Installation
- [x] **Clean-Up:**
    - Remove what was left of the lights controller.
- [ ] **Final Version:**
    - Choose between Debug and Release, install it and test it without the J-Link.
- [ ] **Safety:**
    - Check whether the A/C's low-voltage side is isolated from the mains before a J-Link is connected there again.
