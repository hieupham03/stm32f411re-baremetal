# STM32F411RE Bare-Metal Firmware

Register-level bare-metal firmware for the **STM32F411RE (ARM Cortex-M4F)** on **Nucleo-F411RE**, developed directly with **CMSIS** device headers (`stm32f411xe.h`) — **without STM32Cube HAL or LL**.

**Technologies:** C, ARM Cortex-M4, CMSIS, GNU Arm Toolchain (`arm-none-eabi-gcc`), Makefile, OpenOCD.

---

## Key Features

- **C-Based Core & Memory Initialization (`core/`, `f411re.ld`)**
  - Custom linker script mapping 512 KB Flash (`0x08000000`) and 128 KB SRAM (`0x20000000`).
  - C-based `Reset_Handler` copying `.data` from Flash to SRAM, zero-initializing `.bss`, placing a `const` interrupt vector table in Flash (`.isr_vector`), enabling the FPU (`CPACR`), and configuring the Main PLL from HSI (16 MHz) to **100 MHz** (VOS Scale 1, Flash 3 Wait States, AHB 100 MHz, APB1 50 MHz, APB2 100 MHz).
- **Register-Level Peripheral Drivers (`bsp/`)**
  - **GPIO (`gpio.c`)**: Atomic LED2 (`PA5`) control via `BSRR` / `ODR`.
  - **SysTick (`systick.c`)**: 1 ms system tick interrupt (`SysTick_Handler`), non-blocking `get_tick()`, and `delay_ms()`.
  - **EXTI (`button.c`)**: External interrupt on `PC13` (`EXTI13`, falling edge) with 50 ms SysTick software debounce and callback/flag interface.
  - **UART (`uart.c`)**: `USART2` (`PA2`/`PA3`, AF7, 115200 8N1) supporting polling TX/RX, `RXNE` interrupt with Overrun (`ORE`) handling, and a 128-byte ring buffer.
  - **DMA TX Prototype (`dma.c`)**: Non-blocking `USART2` TX via `DMA1 Stream 6 (Channel 4)` (`Memory-to-Peripheral`, `MINC`, idle check via `DMA_SxCR_EN`).
- **Application & Binary Protocol (`app/`)**
  - **FSM Packet Parser (`protocol.c`)**: Non-blocking finite-state machine parsing `[Header 0xAA | CMD | LEN | PAYLOAD | XOR Checksum]` with max-length (`<= 64 B`) and XOR checksum validation.

---

## Software Architecture

```text
STM32F411RE-Bare-Metal/
├── app/
│   ├── inc/  (main.h, protocol.h)
│   └── src/  (main.c, protocol.c)
├── bsp/
│   ├── inc/  (bsp.h, gpio.h, systick.h, button.h, uart.h, dma.h)
│   └── src/  (bsp.c, gpio.c, systick.c, button.c, uart.c, dma.c)
├── core/
│   ├── inc/  (CMSIS Core + stm32f411xe.h)
│   └── src/  (startup_stm32f411xe.c, system_stm32f4xx.c)
├── f411re.ld
├── Makefile
└── .github/workflows/ci.yml
```

---

## Hardware Pinout (Nucleo-F411RE)

| Peripheral | Pin | Configuration | Purpose |
| :--- | :--- | :--- | :--- |
| **LED2** | `PA5` | GPIO Output Push-Pull | Status heartbeat / Protocol LED control |
| **User Button B1** | `PC13` | GPIO Input Pull-Up, `EXTI13` | Falling-edge interrupt + 50 ms debounce |
| **USART2 (ST-Link VCP)** | `PA2` (TX), `PA3` (RX) | `AF7`, 115200 8N1 | Interrupt RX ring buffer + DMA1 Stream 6 TX |

---

## Protocol Frame Format

```text
+--------+---------+--------+-------------------+--------------+
| Header | Command | Length | Payload (0..64 B) | XOR Checksum |
|  0xAA  |  1 byte | 1 byte |     N bytes       |    1 byte    |
+--------+---------+--------+-------------------+--------------+
```
- `Checksum = CMD ^ LEN ^ PAYLOAD[0] ^ ... ^ PAYLOAD[N-1]`
- Commands in `app/src/main.c`:
  - `0x01` (`CMD_PING`): Replies with `"PONG"`
  - `0x02` (`CMD_LED_CTRL`): Sets LED `PA5` state (`payload[0] = 0` or `1`)
  - `0x03` (`CMD_GET_BTN_COUNT`): Returns 4-byte little-endian `PC13` button press count

---

## Build & Flash

### Prerequisites
- `arm-none-eabi-gcc` (GNU Arm Embedded Toolchain)
- `mingw32-make` (Windows) or `make` (Linux/macOS)
- `openocd` (with ST-Link V2-1 on Nucleo-F411RE)

### Commands
```bash
# Clean & build (outputs build/app.elf, build/app.hex, build/app.bin)
mingw32-make clean
mingw32-make all

# Optional: select a specific demo mode (1:Blink+EXTI, 2:UART Echo, 3:Protocol [default], 4:DMA TX)
mingw32-make clean
mingw32-make all APP_MODE=4

# Flash to Nucleo-F411RE via OpenOCD
mingw32-make flash
```

---

## Hardware Verification (Nucleo-F411RE)

- **Clock & UART (100 MHz PLL, 115200 8N1 on ST-Link VCP):** Verified clean serial output with accurate baudrate (`PCLK1 = 50 MHz`).
- **UART TX Polling vs. DMA (`DMA1 Stream 6 Ch4`):** Verified non-blocking 50-byte transfer on Nucleo-F411RE — polling TX takes **~4,256 µs** of CPU busy-wait vs. **< 1 µs** CPU setup time for DMA TX.
- **EXTI13 & Protocol Parser:** Verified debounced `PC13` button interrupts and non-blocking `USART2` RX ring buffer feeding the FSM packet parser.
