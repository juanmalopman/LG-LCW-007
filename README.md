# I2C Lights Controller Firmware

A high-performance, bare-metal C firmware for the **ATSAME53J20A-AU** microcontroller. This device acts as an Ethernet-to-I2C bridge designed primarily to control smart home endpoints like RGBW lamps and motorized blinds.

Unlike standard IoT devices that rely on heavy RTOS setups and third-party network stacks (like LwIP), this firmware features a completely custom, from-scratch GMAC driver and TCP/IP handler optimized for speed and deterministic execution.

## ✨ Core Features

* **Custom Bare-Metal Ethernet Stack:** Hand-written GMAC driver capable of handling ARP requests, local IP resolution, and raw TCP/HTTP unencrypted traffic.
* **Dual-Mode Networking:**
  * **Server Mode:** Actively listens for incoming HTTP connections to translate API requests into physical I2C commands for local hardware (lights, blinds).
  * **Client Mode:** Periodically reaches out to a remote server as a client to report its current public IP. This acts as a custom Dynamic DNS (DDNS) client, ensuring the controller is always reachable from the WAN even without a static ISP IP address.
* **Direct Hardware Access:** Migrated to Microchip DFP structures for zero-overhead, highly maintainable peripheral manipulation.

## 🏗️ Architecture & Coding Standards

This project is currently undergoing a modernization phase to adhere to strict embedded C best practices. The firmware architecture strictly enforces:
* **C23 Standard Compliance:** Leveraging modern C features (such as `constexpr`) where supported by the `arm-none-eabi-gcc` toolchain.
* **Strict Encapsulation:** Variables and functions are strictly scoped. Internal module logic utilizes `static` declarations to prevent namespace pollution and eliminate unnecessary global state.
* **Modular Includes:** Header inclusion is strictly minimized to what each specific module requires, eliminating monolithic global headers.
* **Namespace Prefixing:** All global/public functions utilize a strict module-prefix naming convention (e.g., `gmac_init()`, `i2c_send()`) to guarantee namespace clarity.

## 📡 Network Configuration & Testing

By default, the controller is configured with the following network parameters:
* **MAC Address:** `00:04:A3:00:00:00` 
* **Gateway / AP IP:** `192.168.0.1`
* **Device IP:** `192.168.0.2` *(Adjust based on your subnet settings)*

### Sending Test Commands
You can manually trigger the I2C endpoints by sending HTTP GET requests to the MCU. 

If your router hasn't cached the MCU's MAC address yet, you can force the ARP mapping locally on your PC:
```bash
arp -s 192.168.0.2 00-04-A3-00-00-00
```

Then, use `curl` to send GET data:
```bash
curl -X GET http://192.168.0.2 -d "PASSWORDsomething=test"
```

## ⚡ Running the Firmware

The firmware runs from the RAM of the LG LCW-007 module (Realtek RTL8711AM). The flash isn't written: when the module loses its supply, LG's own firmware comes back.

| J-Link pin | Module |
|---|---|
| 7 | SWDIO |
| 9 | SWDCLK |
| 4 | GND |

The J-Link's pin 1 (VTref) isn't wired, so it needs a fixed 3.3 V: run `VTREF 3300` once in J-Link Commander, then unplug the J-Link and plug it back in.

**To build, load and start it:**
```powershell
powershell .\build.ps1 -Program
```
*Note: Without the first word, `cmd.exe` starts the script but drops its switches, so it would only build. PowerShell doesn't need it.*

**To see its log:** J-Link only knows this chip as a generic Cortex-M3, so RTT Viewer has to be told that the RTT control block is at `0x1006F000`:
```powershell
JLinkRTTViewer.exe --device CORTEX-M3 --connection usb --interface swd --speed 1000 --rttaddr 0x1006F000 --autoconnect
```

### Realtek's files
`vendor/realtek/` isn't in this repository because Realtek marks its files as proprietary. They come unmodified from [ambiot/amb1_sdk](https://github.com/ambiot/amb1_sdk), commit `63d5484`, in the same folders as there. Only the ones that `build.ps1` compiles or links, and the headers they include, are needed.

## 📋 Known Issues & TODOs

### TCP Reassembly (HTTP Headers)
Currently, the custom TCP stack lacks robust packet reassembly for fragmented HTTP requests. If an incoming connection has long HTTP headers, the payload gets split across multiple TCP frames. 

---
*For planned features and architectural upgrades, see `ROADMAP.md`.*