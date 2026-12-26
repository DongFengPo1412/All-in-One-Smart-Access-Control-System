# Three-Mode Access Control Prototype — Setup and operation

[简体中文](setup.zh-CN.md) · **English** · [日本語](setup.ja.md) · [Overview](../README.md)

<a id="hardware"></a>

## Actual interfaces

| Device | Source configuration |
| :--- | :--- |
| MCU | STM32F103C8T6, HSE×9/expected 72 MHz; physical Flash 64 KiB, linked program region 36 KiB, RAM 20 KiB. |
| AS608 | USART1 PA9 TX/PA10 RX,57600 8N1. |
| K210 | UART1 IO9 TX/IO10 RX to STM32 USART2 PA3 RX/PA2 TX,115200 8N1. |
| Debug | USART3 PB10 TX/PB11 RX,115200; printf uses this port. |
| RC522 | MISO PA5, RST PA6, SCK PA7, CS/SDA PB0, MOSI PB1, software SPI. |
| OLED | PB6 SCL/PB7 SDA, software I2C-like signaling. |
| Servo | PB9 TIM4_CH4. |
| Four keys | PB12–15 pull-ups, active low. |
| K210 enrollment | IO16 falling-edge input; QVGA RGB565 camera, LCD, SD. |

Check actual module power/levels and servo current. Source does not prove a rated supply or star grounding. Do not follow reversed USART1/3 assignments in old diagrams.

<a id="structure"></a>

## Structure and toolchains

```text
.
├── STM32_Project/   # CubeIDE, Core, HAL/CMSIS, linker, ioc
├── K210_Project/    # boot.py, three .smodel files, device warning
├── Face_recognitio_images/   # historical images
├── Instructions.pdf
└── docs/           # guides and photos
```

STM32 needs CubeIDE/ARM tools and a programmer; K210 needs firmware compatible with the older MaixPy KPU API. Desktop pip packages are not a device runtime. The [model warning](../K210_Project/redme.md) explicitly requires machine-code-matched encrypted models.

<a id="deployment"></a>

## Deploy separately

1. Import the project identified by `STM32_Project/.project`; preserve handwritten files rather than regenerating from ioc.
2. Inspect HSE, peripherals, printf, USART1 and the UID page, then review the map. The ARM GCC full link is verified; CubeIDE regeneration and programming on the actual board remain unverified.
3. Build/program STM32 with the actual programmer. No guaranteed cross-machine one-command build is supplied.
4. Obtain K210 machine-matched models at the SD root:`FaceDetection.smodel`,`FaceLandmarkDetection.smodel`,`FeatureExtraction.smodel`.
5. Prepare `/sd/data.txt`, initially empty if needed. Source opens it for reading without tolerant creation. Place `boot.py` and verify LCD/camera/IO9/10/16.
6. Check boards/UART separately before connecting the servo mechanism. Boolean events are not authenticated authorization frames.

Existing local `K210_Project/data.txt` is ignored and absent from clones. Do not commit face templates or identity data.

<a id="operation"></a>

## Operation and historical photos

From access mode, use Key1 to open the menu or cycle through options and Key2 to select an option. On either enrollment page, use Key1 to select slot 0–3 and press Key2 again to authorize overwriting that slot. Present the card or finger when prompted. Changing slots cancels confirmation. Key3 returns to the menu and Key4 to the home screen, both discarding the selection. If no valid reply arrives for a fingerprint write, the fingerprint channel stays disabled until restart. Restart the controller and check the selected slot and its contents before deciding whether to write again. For face enrollment, show one face and press the K210 button. Check the SD file and restart after a storage error. STM32 does not provide working remote face enrollment/clear.

| Historical card | Historical fingerprint | Historical face |
| :---: | :---: | :---: |
| ![Card](images/demo_live_rfid_card_test.jpg) | ![Fingerprint](images/demo_live_fingerprint_test.jpg) | ![Face](images/demo_live_k210_face_test.jpg) |

These record the course prototype, not this audit's testing or security approval. [Instructions PDF](../Instructions.pdf) is secondary; source takes precedence on conflicting pins/parameters.

<a id="checks"></a>

## Checks and troubleshooting

ARM GCC 13.3 (`-Os`) compiled and linked the STM32 firmware (text 20,144 B, data 112 B, bss 4,800 B). WebAssembly tests covered RFID slot validity and readback failures, 8 ACK parser cases, 18 access, enrollment and deletion checks, UART rearming across idle gaps and AS608 notepad checksums for all 16 pages. The K210 script passed a syntax check and five host tests of enrollment and SD handling.

For enrollment, storage, deletion and template counts, the AS608 driver uses elapsed HAL ticks to enforce a two-second deadline per command. The enrollment screen waits for a finger. A timeout before storage displays `AS608 TIMEOUT`, cancels enrollment and disables fingerprint requests until restart. A timeout while storing or deleting a template or reading the template count also disables fingerprint requests until restart. This keeps a late reply from confirming the next command. Card and face recognition remain available.

The unlock screen keeps polling cards, face events and AS608 replies while a key is held. If a valid reply is pending when the 2 s deadline has elapsed, the controller discards it and retries once from image capture. A missing reply or a second timeout disables fingerprint operations until restart. The GCC build routes `printf` through `__io_putchar` to USART3.

| Problem | Inspect |
| :--- | :--- |
| Stuck loading | Check AS608 power, USART1 and handshake; after at most five attempts, fingerprint menus report offline while card/face remain available. |
| K210 boot failure | Machine code/models, Maix version, SD/data.txt, camera/LCD. |
| Face accepted but no motion | Check ASCII `1`, 115200 baud, crossed TX/RX, the unlock screen and the 1 s event lifetime. |
| Lost/invalid enrollment | Three storage locations; Flash map, SD write, module response. |
| Different servo angle | CCR 50/175, actual clock, mechanism/power; not assumed 0°/90°. |
| Peripherals disappear after generation | The ioc does not describe handwritten code; restore and reconcile configuration. |
