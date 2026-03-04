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

## ⚡ Flashing the Firmware

To program the SAME53 MCU using a J-Link debugger, open your J-Link Commander (`JLinkExe`) from the project root directory and run the following commands. 

*Note: Because these use relative paths, you must launch J-Link from the root folder containing the `bin/` directory.*

**To flash the binary:**
```text
Connect
loadbin bin/my_firmware.bin 0x00000000
r
g
```

**Alternatively, to load the ELF file for debugging:**
```text
loadfile bin/my_firmware.elf
```

## 📋 Known Issues & TODOs

### TCP Reassembly (HTTP Headers)
Currently, the custom TCP stack lacks robust packet reassembly for fragmented HTTP requests. If an incoming connection has long HTTP headers, the payload gets split across multiple TCP frames. 

---
*For planned features and architectural upgrades, see `ROADMAP.md`.*