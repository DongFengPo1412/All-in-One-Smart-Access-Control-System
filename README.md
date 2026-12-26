# Three-Mode Access Control Prototype

A course access-control prototype combining STM32F103, K210 face processing, RFID, and a fingerprint module.

[简体中文](README_ZH.md) · **English** · [日本語](README_JA.md)

**Explore:** [Technical notes](docs/technical-notes.en.md) · [Setup and operation](docs/setup.en.md)

Card, fingerprint, and face matching are alternative access paths. STM32 manages menus, credentials, display, and a servo; K210 runs existing KPU detection/alignment/feature models, while AS608 performs fingerprint feature extraction and search internally. The engineering focus is peripheral protocols, state interaction, and device integration, rather than jointly trained modalities or mandatory three-factor authentication.

## System architecture

```mermaid
flowchart LR
    Card[RFID card] --> RC[MFRC522 software SPI]
    RC --> MCU[STM32F103C8T6]
    Finger[Fingerprint] --> AS[AS608 USART1]
    AS --> MCU
    Camera[Camera] --> KPU[K210 detection alignment matching]
    KPU -->|UART1 to USART2 ASCII 1| MCU
    MCU --> Servo[TIM4 servo]
    MCU --> OLED[OLED and four-key menu]
    MCU --> Flash[Four UID slots]
```

Branches are polled rather than all authentication running concurrently. Any accepted path can call the same unlock routine. K210 sends a one-byte event, not an authenticated identity/checksum/replay-protected protocol.

## Features and implementation

| Feature | Current source |
| :--- | :--- |
| Card access | Request and level-one anticollision return a four-byte UID. Only active records in the four slots participate in matching. Erased and deleted slots are excluded. |
| Fingerprint access and management | USART1 at 57600 baud. The AS608 captures images, extracts features and combines two samples. Enrollment and lookup use slots 0–3. Unlocking requires an in-range match with a score above 100. |
| Face access/enrollment | K210 YOLO2 API, five-point affine alignment, encoded features/library comparison; score strictly above 80 sends `1`; the local button enrolls a single detected face after a complete SD write. |
| Interaction/storage | The four-key OLED menu requires confirmation before enrolling a card or fingerprint in slots 0–3. Each fingerprint confirmation permits one store request. Both delete screens show the selected slot before polling the keys and refresh it after each change. UIDs reside in STM32 Flash, face features on SD, and templates in the fingerprint module. |
| Lock demonstration | Two TIM4_CH4 PWM settings, blocking 3000 ms hold, then reset; servo mock mechanism. |

[Protocols, timing, and source](docs/technical-notes.en.md). No completed liveness detection, encrypted credential storage, two-factor policy, tamper alarm, or security certification is established.

## Demonstration and validation

![Course prototype](docs/images/demo_hardware_rig.png)

[Historical demonstration](https://www.bilibili.com/video/BV1qi3UzGEwH) and photos show the prototype, not measured sub-100 ms latency, FAR/FRR, or long-term reliability.

ARM GCC 13.3 (`-Os`) compiled and linked the STM32 firmware (text 20,144 B, data 112 B, bss 4,800 B). WebAssembly tests covered RFID slot validity and readback failures, 8 ACK parser cases, 18 access, enrollment and deletion checks, UART rearming across idle gaps and AS608 notepad checksums for all 16 pages. The K210 script passed a syntax check and five host tests of enrollment and SD handling.

For enrollment, storage, deletion and template counts, the AS608 driver uses elapsed HAL ticks to enforce a two-second deadline per command. The enrollment screen waits for a finger. A timeout before storage displays `AS608 TIMEOUT`, cancels enrollment and disables fingerprint requests until restart. A timeout while storing or deleting a template or reading the template count also disables fingerprint requests until restart. This keeps a late reply from confirming the next command. If storage times out, restart the controller and check whether the template was saved in the selected slot before authorizing another write. Card and face recognition remain available.

The unlock screen keeps polling cards, face events and AS608 replies while a key is held. If a valid reply is pending when the 2 s deadline has elapsed, the controller discards it and retries once from image capture. A missing reply or a second timeout disables fingerprint operations until restart. The GCC build routes `printf` through `__io_putchar` to USART3.

## Quick start

1. Follow the [source-derived pin table](docs/setup.en.md#hardware): fingerprint uses USART1; USART3 is debug.
2. Import `STM32_Project` into STM32CubeIDE, check toolchain/Flash usage/receive interrupts, then build and program.
3. K210 needs compatible Maix firmware, camera, LCD, SD, three models, and `/sd/data.txt`. The supplied warning requires encrypted models matching each board's machine code.
4. Follow [separate-device setup](docs/setup.en.md); the two applications are not one flash image.

The `.ioc` does not describe the current peripherals/72 MHz setup; regenerating it would not reproduce the handwritten source.

## Limits and next steps

The unlock screen accepts each face event once, within 1 s of receipt. Leaving the screen clears pending events. Fingerprint deletion reports success only for an AS608 confirmation code of `0x00`. A rejected request and a missing reply produce distinct messages.

The linker now limits program Flash to 36 KiB to preserve the existing RFID UID page. Atomic updates, power-loss recovery and wear leveling remain absent. K210 remote enrollment/clearing is still disconnected. Next verify UART timing, power-loss behavior, administrator authorization and model setup before quantitative recognition/security tests. [Detailed limits](docs/technical-notes.en.md#implementation-status)

## Team and license

Historical documentation lists **Chaoran Liu, Shanlin Yuan, and Gaofeng Chen**. This describes the team system; exact personal ownership requires member records. Module-internal fingerprint algorithms, pretrained models, and inherited drivers are not individual original implementations.

Application license: [MIT](LICENSE). ST HAL/CMSIS, attributed peripheral/Flash code, Maix/KPU, and encrypted models retain their source terms. [Technical notes](docs/technical-notes.en.md) · [Setup](docs/setup.en.md)

## Maintenance revision (2026-10)

Fingerprint ACKs now have bounded length, address and additive-checksum validation. Only USART1 uses IDLE interrupts to delimit fingerprint frames. The ISR publishes a snapshot with a 16-bit length. USART2 rearms after each K210 byte and sends a nonblocking, best-effort acknowledgement. Startup attempts AS608 at most five times; absence disables fingerprint operations while preserving card/face paths.

The [eight ACK parser cases](tests/as608_packet_test.c) ran in Node.js after compilation to WebAssembly with Clang. They cover valid frames, truncation, address and checksum errors, and payload length checks.
