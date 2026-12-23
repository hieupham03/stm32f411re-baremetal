# STM32F411RE Bare-Metal Firmware & Custom OTA Bootloader

Dự án xây dựng hoàn chỉnh hệ thống firmware **100% Bare-Metal ở cấp độ thanh ghi (Register-Level)** cho vi điều khiển **STM32F411RE (ARM Cortex-M4F @ 100 MHz)** trên board **Nucleo-F411RE**. Toàn bộ mã nguồn được phát triển trực tiếp dựa trên CMSIS header (`stm32f411xe.h`) và Reference Manual **RM0383**, **không sử dụng STM32Cube HAL hay LL**.

Dự án bao phủ trọn vẹn từ tầng khởi động Core (`startup`, `linker script`, `PLL 100 MHz`, `FPU`, `HardFault capture`), hệ thống Driver ngoại vi BSP (`GPIO`, `SysTick`, `EXTI`, `UART`, `Circular DMA`, `ADC DMA`, `DWT Profiler`, `TIM2`, `TIM1 PWM`, `I2C1 + Bus Recovery`, `OLED SSD1306 Dirty Rectangles`, `MPU6050`, `BME280`, `Sleep Mode`, `Internal Flash`), **Host-PC Unit Tests**, cho đến **Custom Bootloader + UART OTA Updater**.

---

## 1. Kiến trúc phần mềm (Layered Architecture)

```text
STM32F411RE-Bare-Metal/
├── app/                         # Application Layer (độc lập phần cứng)
│   ├── inc/
│   │   ├── main.h
│   │   ├── protocol.h           # FSM Protocol Parser [0xAA | CMD | LEN | PAYLOAD | XOR]
│   │   └── crc32.h              # IEEE 802.3 CRC-32 (khớp Python zlib.crc32)
│   └── src/
│       ├── main.c               # 7 chế độ demo (Full System, Blink, PWM, DMA Profiler, Sleep, Flash, HardFault)
│       ├── protocol.c
│       └── crc32.c
├── bsp/                         # Board Support Package (Register-Level Drivers)
│   ├── inc/ & src/
│   │   ├── bsp.*                # Khởi tạo tổng hợp ngoại vi
│   │   ├── gpio.*               # LED onboard PA5 (BSRR atomic write)
│   │   ├── systick.*            # Ngắt SysTick 1 ms, get_tick(), delay_ms()
│   │   ├── button.*             # EXTI13 (PC13) + software debounce 50 ms + callback
│   │   ├── fault.*              # HardFault stacked frame capture (PC/LR/CFSR/BFAR)
│   │   ├── uart.*               # USART2 115200 baud (Polling + RXNE IRQ + Ring Buffer + ORE handling)
│   │   ├── dma.*                # DMA1 Stream 6 Ch4 (USART2 TX) & Stream 5 Ch4 (USART2 RX Circular)
│   │   ├── adc.*                # ADC1 Continuous + DMA2 Stream 0 Ch0 (PA0) + Moving Average
│   │   ├── profiler.*           # Cortex-M4 DWT CYCCNT cycle profiler (10 ns resolution)
│   │   ├── tim2.*               # TIM2 periodic 1 ms interrupt (TIM2CLK = 100 MHz)
│   │   ├── tim1_pwm.*           # TIM1 CH1 PWM Mode 1 trên PA8 (AF1, BDTR.MOE)
│   │   ├── i2c.*                # I2C1 Master (100/400 kHz), timeout & 9-clock Bus Lock Recovery
│   │   ├── oled_ssd1306.*       # SSD1306 128x64 driver + Dirty Rectangles partial flush
│   │   ├── mpu6050.*            # MPU6050 6-axis IMU driver (I2C1)
│   │   ├── bme280.*             # BME280 Temp/Press/Hum driver + factory calibration
│   │   ├── power.*              # Sleep Mode (WFI) & EXTI Wakeup
│   │   └── flash.*              # Internal Flash Sector Erase (0..7) & Word/Buffer Program
├── core/                        # Core Startup, Clock & CMSIS Headers
│   ├── inc/                     # CMSIS Core + stm32f411xe.h
│   └── src/
│       ├── startup_stm32f411xe.c # Vector table đặt tại Flash (.isr_vector), copy .data, zero .bss
│       └── system_stm32f4xx.c   # FPU enable (CPACR), VOS Scale 1, Flash 3WS, PLL HSI -> 100 MHz
├── bootloader/                  # Custom UART OTA Bootloader (Sector 0 <= 16 KB)
│   ├── boot_f411.ld             # Linker script: Flash 0x08000000 (16 KB)
│   └── src/main.c               # OTA receiver, Flash erase/write, CRC32 verify, VTOR + Jump
├── tests/                       # Host-PC Unit Tests (Unity-style)
│   ├── unity_mini.h             # Assertion macros & test runner
│   └── test_main.c              # Test Protocol Parser, Ring Buffer, CRC32, Dirty Rectangles
├── tools/
│   └── send_ota.py              # Python CLI gửi firmware .bin qua UART (chunked ACK/NACK + CRC32)
├── f411re.ld                    # Standalone App Linker Script (0x08000000, 512 KB)
├── app_f411.ld                  # OTA App Linker Script (0x08004000, 368 KB)
├── Makefile                     # Build App, OTA-App, Bootloader, Unit Tests & OpenOCD Flash
└── docs/ & tailieu/             # Reference Manual RM0383 & tài liệu lộ trình
```

---

## 2. Sơ đồ chân phần cứng (Nucleo-F411RE Pinout)

| Ngoại vi | Chân MCU | Chức năng / AF | Ghi chú |
| :--- | :--- | :--- | :--- |
| **LED2 (Onboard)** | `PA5` | GPIO Output Push-Pull | Active-HIGH |
| **User Button B1** | `PC13` | GPIO Input Pull-Up / `EXTI13` | Active-LOW, Falling Edge, Debounce 50 ms |
| **USART2 (ST-Link VCP)** | `PA2` (TX), `PA3` (RX) | `AF7` — 115200 8N1 | DMA1 Stream 6 Ch4 (TX) & Stream 5 Ch4 (RX Circular) |
| **ADC1 Sensor (LDR)** | `PA0` | `ADC1_IN0` (Analog) | Continuous Mode + DMA2 Stream 0 Ch0 |
| **TIM1 PWM** | `PA8` | `AF1` (`TIM1_CH1`) | PWM Mode 1, 1 kHz, duty 0–100% |
| **I2C1 Bus** | `PB6` (SCL), `PB7` (SDA) | `AF4` Open-Drain Pull-Up | OLED SSD1306 (`0x3C`), MPU6050 (`0x68`), BME280 (`0x76`) |

---

## 3. Phân vùng bộ nhớ Flash (OTA Memory Map)

STM32F411RE sở hữu **512 KB Flash** (chia làm 8 Sector: 0–7) và **128 KB SRAM** (`0x20000000`):

| Phân vùng | Sector | Địa chỉ bắt đầu | Kích thước | Linker Script | Vai trò |
| :--- | :---: | :---: | :---: | :--- | :--- |
| **Bootloader** | Sector 0 | `0x08000000` | 16 KB | [boot_f411.ld](bootloader/boot_f411.ld) | Kiểm tra OTA trigger, ghi Flash, verify CRC32, set `SCB->VTOR` & Jump |
| **Application (OTA)** | Sector 1–6 | `0x08004000` | 368 KB | [app_f411.ld](app_f411.ld) | Firmware chính khi chạy cùng Bootloader |
| **User Config** | Sector 7 | `0x08060000` | 128 KB | — | Lưu cấu hình bền vững trên Flash nội |

*(Khi nạp độc lập không dùng Bootloader, dùng [f411re.ld](f411re.ld) tại `0x08000000`.)*

---

## 4. Yêu cầu công cụ

- **ARM Toolchain:** `arm-none-eabi-gcc`, `arm-none-eabi-objcopy`, `arm-none-eabi-size`
- **Build tool:** `mingw32-make` (Windows) hoặc `make` (Linux/macOS)
- **Host compiler (Unit Test):** `gcc`
- **Flash / Debug:** `openocd` + ST-Link V2-1 (tích hợp trên Nucleo-F411RE) + `arm-none-eabi-gdb`
- **OTA Host Script:** Python 3 + `pyserial` (`pip install pyserial`)

---

## 5. Hướng dẫn Build, Test, Flash & OTA

### 5.1. Build & nạp ứng dụng độc lập (Standalone)
```bash
mingw32-make clean
mingw32-make all            # Tạo build/app.elf, build/app.hex, build/app.bin
mingw32-make flash          # Nạp qua OpenOCD + ST-Link
```

Chọn chế độ demo cụ thể lúc build (mặc định `APP_MODE=0` — Full System):
```bash
mingw32-make clean
mingw32-make all APP_MODE=3 # 0:Full | 1:Blink | 2:TIM2+PWM | 3:DMA+Profiler | 4:Sleep | 5:Flash | 6:HardFault Lab
```

### 5.2. Chạy Unit Test trên Host PC
Kiểm thử độc lập logic **Protocol Parser FSM**, **Ring Buffer**, **IEEE CRC-32**, và **OLED Dirty Rectangles**:
```bash
mingw32-make test
```

### 5.3. Quy trình cập nhật Firmware qua UART OTA
1. **Build & nạp Bootloader vào Sector 0 (`0x08000000`)** (chỉ cần làm 1 lần bằng ST-Link):
   ```bash
   mingw32-make bootloader
   mingw32-make flash-boot
   ```
2. **Build bản Application cho OTA (link tại `0x08004000`)**:
   ```bash
   mingw32-make ota-app      # Tạo build/app_ota.bin
   ```
3. **Gửi firmware qua UART (không cần ST-Link)**:
   - Giữ nút **Blue User Button (PC13)** khi nhấn Reset (hoặc gửi trong vòng 2 giây sau Reset).
   - Chạy script Python:
   ```bash
   python tools/send_ota.py --port COM3 --baud 115200 --file build/app_ota.bin
   ```

### 5.4. Gỡ lỗi GDB & Thực hành HardFault
1. Build với chế độ HardFault Lab: `mingw32-make all APP_MODE=6`
2. Mở VS Code, nhấn `F5` để chạy cấu hình **Debug Bare-Metal (OpenOCD)** trong `.vscode/launch.json`.
3. Khi MCU dừng tại `__BKPT(0)` trong `Fault_CaptureFrame()`, kiểm tra biến `g_fault_info` trên GDB console:
   ```gdb
   p/x g_fault_info
   list *(g_fault_info.pc)
   ```
   Thanh ghi `pc`, `lr`, `cfsr`, `bfar` sẽ chỉ chính xác dòng lệnh gây crash.

---

## 6. Giao thức truyền thông (Binary Protocol)

### 6.1. Application Command Frame (`app/src/protocol.c`)
```text
+--------+---------+--------+-------------------+--------------+
| Header | Command | Length | Payload (0..64 B) | XOR Checksum |
|  0xAA  |  1 byte | 1 byte |     N bytes       |    1 byte    |
+--------+---------+--------+-------------------+--------------+
```
- `Checksum = CMD ^ LEN ^ PAYLOAD[0] ^ ... ^ PAYLOAD[N-1]`
- Danh sách lệnh hỗ trợ:
  - `0x01`: `CMD_PING` → phản hồi `"PONG"`
  - `0x02`: `CMD_SET_LED` (`payload[0] = 0/1`) → bật/tắt LED PA5
  - `0x03`: `CMD_SET_PWM` (`payload[0] = 0..100`) → chỉnh duty PWM PA8
  - `0x04`: `CMD_GET_TELEMETRY` → trả về 2 byte ADC average + 4 byte TIM2 ticks
  - `0x05`: `CMD_ENTER_SLEEP` → đưa MCU vào Sleep Mode, đánh thức bằng nút PC13

### 6.2. Bootloader OTA Handshake (`bootloader/src/main.c` ↔ `tools/send_ota.py`)
1. Host gửi `'U'` → Bootloader trả `'R'` (Ready).
2. Host gửi 4 byte `fw_size` (little-endian) → Bootloader xóa các Sector App cần thiết và trả `'A'`.
3. Host gửi từng chunk **64 byte + 1 byte XOR checksum** → Bootloader ghi Flash và trả `'A'` (ACK) hoặc `'N'` (NACK để retry).
4. Host gửi 4 byte **IEEE CRC-32** → Bootloader tự tính CRC-32 trên toàn bộ vùng Flash vừa ghi; khớp trả `'D'` và jump sang `0x08004000`, sai trả `'E'`.

---

## 7. Kiểm thử, Đo lường & Bằng chứng phần cứng (Verification & Benchmarks)

### 7.1. Kiểm thử tự động (CI & Host-PC Unit Tests)
Mỗi lần push lên nhánh `main`, GitHub Actions ([.github/workflows/ci.yml](.github/workflows/ci.yml)) tự động chạy:
- Biên dịch `app` (`0x08000000`), `app_ota` (`0x08004000`), và `bootloader` (`0x08000000`, đảm bảo ≤ 16 KB Sector 0) với `-Wall -Wextra`.
- Chạy 7 bài Unit Test trên Host PC (`make test`):
  - `test_protocol_valid_packet_with_payload`
  - `test_protocol_zero_length_payload`
  - `test_protocol_noise_and_bad_checksum_recovery`
  - `test_protocol_rejects_oversized_length`
  - `test_ring_buffer_fill_drain_and_wraparound`
  - `test_crc32_ieee_standard_vector` (`"123456789"` → `0xCBF43926`)
  - `test_oled_dirty_rect_bounding_box`

### 7.2. Bảng ghi nhận kết quả đo trên phần cứng thật (Nucleo-F411RE)
Chạy từng chế độ `APP_MODE` trên mạch thật và điền số liệu/ảnh chụp vào thư mục `docs/evidence/`:

| Hạng mục kiểm thử | Lệnh / Chế độ | Tiêu chí đạt | Kết quả đo thực tế (Nucleo-F411RE) | Trạng thái |
| :--- | :--- | :--- | :--- | :---: |
| **Host Unit Tests** | `mingw32-make test` | Toàn bộ test logic pass | **7/7 PASS** (Protocol, RingBuffer, CRC32, DirtyRect) | ✅ |
| **Build Footprint** | `mingw32-make size` | Bootloader `< 16 KB` Flash | Bootloader: **3,788 B** text / 4 B data / 152 B bss (`3.8 KB`); `app_ota.bin`: **8,720 B** | ✅ |
| **UART Polling vs DMA** | `APP_MODE=3` | DMA setup `<<` Polling TX | Polling TX (50B @ 115200): **4,256 µs** vs DMA TX setup: **< 1 µs (`0 µs`)** | ✅ |
| **ADC1 Continuous DMA** | `APP_MODE=3` | Đọc ADC PA0 không ngắt CPU | PA0 moving average: **1,120 mV** (DMA2 Stream 0 Ch0) | ✅ |
| **Sleep Mode & EXTI13** | `APP_MODE=4` | `WFI` chờ nút PC13 đánh thức | Tắt `SysTick` + `TIM2` trước `WFI`, PC13 EXTI đánh thức & debounce 50ms | 🧪 Ready |
| **Flash Sector 7 & OTA** | `APP_MODE=5` & `send_ota.py` | Ghi Flash & nạp OTA qua UART | Bootloader Sector 0 + `tools/send_ota.py --port COM7` | 🧪 Ready |
| **I2C OLED & Sensors** | `APP_MODE=0` | OLED Dirty Rect + Bus Recovery | Chạy với SSD1306 (`0x3C`), MPU6050 (`0x68`), BME280 (`0x76`) | 🔧 Optional HW |

