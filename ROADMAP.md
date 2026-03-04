# I2C-Lights-Controller Modernization Roadmap

## ❓ Why the refactor?
The original code was a highly performant, bare-metal, functioning firmware. However, relying entirely on raw memory addresses (magic numbers) without vendor headers made programming error-prone, and relying on Google Drive for backups instead of standard version control hindered maintainability.

This modernization prioritizes codebase health, stability, and scalability. It integrates Microchip's DFP headers for structured peripheral access, officially migrates the project to Git, and introduces a hardware abstraction layer to seamlessly support both legacy and modern board revisions.

**New Capabilities:**
*   **Version Control:** Track changes, experiment safely, and maintain history via Git.
*   **Granular Configuration:** Compile for hardware v2 or v3 simply by toggling a `#define`.
*   **Maintainable Hardware Access:** Zero magic numbers; fully mapped vendor structures.
*   **Fault-Tolerant I2C:** Auto-recovering I2C bus designed to survive electrical noise.
*   **Networked Timekeeping:** Alarm and scheduling capabilities via GMAC/Internet time sync, circumventing the lack of a precision RTC crystal.
*   **Strict Encapsulation:** Modular, C23-compliant architecture with minimized global state.

## ⛔ Scope & Non-Goals
*   **Platform:** Strictly targeted at **SAME53 MCUs**. No effort will be made to port this firmware to other MCU architectures or HALs.
*   **OTA Updates:** No Over-The-Air (OTA) or internal bootloader update mechanisms are planned for this phase.
*   **RTOS:** The firmware will remain strictly bare-metal/interrupt-driven. No FreeRTOS or threading overhead will be introduced.

## 🚧 Phase 1: Foundation & Abstraction (Current Focus)
*Goal: Establish a standard, version-controlled embedded environment.*
- [x] **Version Control Migration:**
    - Initialize Git repository and decouple project backups from Google Drive.
    - Implement appropriate `.gitignore` for build artifacts (`.bin`, `.elf`, `.map`).
- [x] **Vendor Header Integration:**
    - Import Microchip ATSAME53 Device Family Pack (DFP) headers.
    - Setup include paths to replace hardcoded offsets with standard C structures.
- [ ] **Address Refactoring:**
    - Methodically replace raw pointer casts (e.g., `(*(volatile uint8_t*) 0x40001030U)`) with DFP structure accesses (e.g., `OSCCTRL->Dpll[0]...`).
- [ ] **Codebase Modernization & Encapsulation:**
    - Purge monolithic "catch-all" header includes; restrict modules to strictly required headers.
    - Enforce module-prefixing for all public function names (e.g., `gmac_setup()`, `i2c_write()`).
    - Declare local module functions and variables as `static` to eliminate global namespace pollution.
    - Migrate toolchain arguments to compile under the **C23 standard** (verifying `arm-none-eabi-gcc` support).
    - Transition macro constants to `constexpr` where applicable for better type safety.
- [ ] **Hardware Revision Flags:**
    - Implement a centralized `hw_config.h` to define `HW_REV_2` or `HW_REV_3`.
    - Conditionally compile the quadrature encoder logic (v2) vs. user button logic (v3).

## ⚙️ Phase 2: Core Logic & Peripheral Robustness
*Goal: Bulletproof the hardware interfaces and prevent silent failures.*
- [ ] **I2C Fault Tolerance:**
    - Implement an I2C state machine with strict timeouts.
    - Develop a bus-recovery routine (e.g., clock-toggling the SCL line to free stuck slave devices).
    - Ensure the MCU *never* hangs in a `while()` loop if I2C communication is interrupted by electrical noise.
- [ ] **Input Management (v3 Hardware):**
    - Implement robust software debouncing for the new User Button.
    - Map button interrupts/events to the lighting control logic.
- [ ] **PHY Indication Control (v3 Hardware):**
    - Implement GPIO logic to programmatically disable/enable the Ethernet PHY indication LED.

## 🚀 Phase 3: Timekeeping & Scheduling
*Goal: Introduce reliable alarm capabilities without relying on a dedicated RTC crystal.*
- [ ] **GMAC/Network Initialization:**
    - Ensure the Ethernet peripheral is reliably initializing and obtaining a network connection.
- [ ] **Network Time Protocol (NTP):**
    - Implement a lightweight UDP/NTP client to fetch standard time from remote servers.
    - *Fallback strategy:* HTTP header time-grabbing if standard NTP ports are blocked.
- [ ] **Software RTC:**
    - Utilize the PHY's clock or the MCU's internal SysTick, synchronized periodically against the NTP time.
    - Create a standard UNIX timestamp interface (e.g., `get_current_time()`).
- [ ] **Alarm Logic:**
    - Build a scheduling engine to trigger specific I2C lighting states based on the synced time-of-day.