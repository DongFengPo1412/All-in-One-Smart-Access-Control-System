# Three-Mode Access Control Prototype — Technical notes

[简体中文](technical-notes.zh-CN.md) · **English** · [日本語](technical-notes.ja.md) · [Overview](../README.md)

<a id="source-map"></a>

## Source and version evidence

| Module | Source/responsibility |
| :--- | :--- |
| Main flow | [main.c](../STM32_Project/Core/Src/main.c): startup, six pages, three checks, enrollment/deletion. |
| UART | [usart.c](../STM32_Project/Core/Src/usart.c), [interrupts](../STM32_Project/Core/Src/stm32f1xx_it.c): fingerprint reception/face events. |
| Devices | [AS608.c](../STM32_Project/Core/Src/AS608.c), [RC522.c](../STM32_Project/Core/Src/RC522.c): packets/register access. |
| UI/actuation | [OLED.c](../STM32_Project/Core/Src/OLED.c), [key.c](../STM32_Project/Core/Src/key.c), [Servo.c](../STM32_Project/Core/Src/Servo.c), [tim.c](../STM32_Project/Core/Src/tim.c). |
| Storage | [myflash.c](../STM32_Project/Core/Src/myflash.c), [constants](../STM32_Project/Core/Inc/myflash.h). |
| Vision | [boot.py](../K210_Project/boot.py), [model limitation](../K210_Project/redme.md). |
| Project | [ioc](../STM32_Project/SmartAccessControlSystem.ioc), [linker script](../STM32_Project/STM32F103C8TX_FLASH.ld),`.cproject`. |

This maintenance revision fixes the course `7Project` baseline and is no longer byte-identical to the archive. Photos/models are preserved and features from different historical variants are not combined.

<a id="authentication"></a>

## What the three checks do

**Card:** main calls `PcdRequest/PcdAnticoll` and compares UIDs. Level-one anticollision retrieves four bytes with XOR BCC. Selection/CRC/sector authentication/read-write routines exist in the driver, but the unlock path does not use them to establish cryptographic authentication or a complete multi-card binary-tree traversal.

**Fingerprint.** The MCU builds packets with the EF01 header, address, type, length, command and additive checksum. The AS608 extracts features and searches templates. Enrollment uses buffers 1 and 2, then `Match`, `RegModel` and `StoreChar`. Each confirmation sends one store request. A missing or invalid ACK leaves the outcome unknown. The menu displays the result and the serial log reports a template count only on a successful query. Unlock searches cover the same four slots as enrollment, starting at 0. The driver checks the returned slot again. Unlocking requires a successful match in slots 0–3 with `mathscore > 100`. The score uses the module’s own scale.

**Face:** KPU YOLO2 detection, landmark network, five-point affine alignment, feature network,`face_encode/face_compare`. Comments say 196 dimensions, but architecture/training/output-shape evidence is absent; no original training or specific normalized cosine equation is claimed. SDK score `>80` is neither cosine 0.72 nor 80% accuracy. Liveness/photo resistance/FAR/FRR are not evaluated.

K210 local enrollment/loading is capped at ten named slots and requires one detection at the button edge for enrollment. The in-memory list changes only after a complete write and close. An SD error or incomplete record blocks further appends until inspection and restart. See [host tests](../tests/test_enrollment.py). Remote A/B/C input remains disabled. Face events remain ASCII `1` with best-effort acknowledgement, without identity, sequence or replay protection; this is not an authenticated production lock.

<a id="storage-actuation"></a>

## Persistence and servo

Four UIDs retain `0x08009000/04/08/0C`, four bytes per slot. The linker limits program Flash to 36 KiB, preserving the original UID page and failing on program overflow. Physical capacity is still 64 KiB; space after that page is not allocated to code. Writes are restricted to aligned ranges within the UID page. The [slot logic](../STM32_Project/Core/Inc/card_slots.h) reserves the erased and deleted values and rejects them at enrollment. After a write it checks the HAL result and reads back all four records. An unsuccessful update disables the target and any unexpectedly changed slots in RAM. A later successful update can restore a slot. Restarting reloads the existing Flash values. See the [slot regression](../tests/card_slots_test.c). The OLED and serial log report the same deletion result. Transactions and power-loss recovery are absent; avoid programmer mass erase when preserving enrollment.



For the configured 72 MHz timer clock, PSC 719, ARR 1999:

```math
T=\frac{(719+1)(1999+1)}{72\times10^6}=0.020\,s,\qquad t_{high}=CCR\times10\,\mu s
```

CCR 50/175 therefore produce 0.5/1.75 ms, not the old CCR 500/1500 values or calibrated 0°/90°. `ControlServo` waits 3 s then resets, with no door/bolt/position feedback.

<a id="state"></a>

## Main-loop behavior and tradeoffs

Page 0 checks the latest face event, KEY1 and the card reader, then polls the fingerprint module if no card is detected. KEY1 uses a 20 ms debounce on each edge and opens the menu on release without blocking the unlock loop. Page 1 selects one of four operations. Pages 2–5 add or delete cards and fingerprints. Management screens still wait for key release, and result screens use fixed delays.

The unlock screen accepts each face event once, within 1 s of receipt. Leaving the screen clears pending events. Fingerprint deletion reports success only for an AS608 confirmation code of `0x00`. A rejected request and a missing reply produce distinct messages.

Fingerprint ACKs now have bounded length, address and additive-checksum validation. Only USART1 uses IDLE interrupts to delimit fingerprint frames. The ISR publishes a snapshot with a 16-bit length. USART2 rearms after each K210 byte and sends a nonblocking, best-effort acknowledgement. Startup attempts AS608 at most five times; absence disables fingerprint operations while preserving card/face paths.

OLED bit-bangs PB6/7, sends write address 0x78, and ignores ACK; this is not configured hardware I2C. RC522 also uses GPIO software SPI. Two processors do not establish electrical isolation or a security boundary.

<a id="implementation-status"></a>

## Verification and incomplete work

ARM GCC 13.3 (`-Os`) compiled and linked the STM32 firmware (text 20,144 B, data 112 B, bss 4,800 B). WebAssembly tests covered RFID slot validity and readback failures, 8 ACK parser cases, 18 access, enrollment and deletion checks, UART rearming across idle gaps and AS608 notepad checksums for all 16 pages. The K210 script passed a syntax check and five host tests of enrollment and SD handling. [access_events_test.c](../tests/access_events_test.c) · [uart_idle_test.c](../tests/uart_idle_test.c) · [as608_notepad_test.c](../tests/as608_notepad_test.c) · [as608_unlock_test.c](../tests/as608_unlock_test.c)

The [delete menu test](../tests/test_delete_menu.py) covers immediate confirmation, slot changes, wraparound to slot 0 and both exits. The [ACK test](../tests/as608_unlock_test.c) models the extra HAL delay tick and timer wraparound. A reply sampled at 1,998 ms is accepted and one at 2,000 ms times out.

For enrollment, storage, deletion and template counts, the AS608 driver uses elapsed HAL ticks to enforce a two-second deadline per command. The enrollment screen waits for a finger. A timeout before storage displays `AS608 TIMEOUT`, cancels enrollment and disables fingerprint requests until restart. This covers both image captures, both feature extractions, matching and template generation. No store is attempted after a timeout in these steps. A timeout while storing or deleting a template or reading the template count also disables fingerprint requests until restart. This keeps a late reply from confirming the next command. Card and face recognition remain available.

The unlock screen keeps polling cards, face events and AS608 replies while a key is held. If a valid reply is pending when the 2 s deadline has elapsed, the controller discards it and retries once from image capture. A missing reply or a second timeout disables fingerprint operations until restart. The GCC build routes `printf` through `__io_putchar` to USART3.

The `.ioc` contains basic RCC/NVIC only, zero peripherals, and 8 MHz clocks, unlike handwritten 72 MHz/peripheral source. Regeneration is not a verified recovery method. The ARM GCC link is verified; CubeIDE regeneration and physical UART timing are not.

This maintenance revision fixes the course `7Project` baseline and is no longer byte-identical to the archive. Photos/models are preserved and features from different historical variants are not combined.
