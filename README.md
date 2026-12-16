# RTOS Air Drums — STM32F407 Discovery + Keil RTX5

Real-time 2D tilt-zone Air Drums implemented on the **STM32F407VG Discovery** board using **Keil RTX5 (CMSIS-RTOS2)**. Downward wrist flicks are detected by the onboard MEMS accelerometer and trigger drum samples streamed over circular I2S DMA to the onboard audio DAC, while the user pushbutton switches between two drum kits.

---

## How It Works

1. **Strike & Tilt Sensing (`100 Hz`):** `Sensor_Thread` runs every `10 ms` (`osDelay(10U)`), reads `X/Y/Z` from the onboard **LIS3DSH** accelerometer over `SPI1`, and checks for a downward Z-axis strike (`z < STRIKE_THRESHOLD`) (`STRIKE_THRESHOLD` = -2000 default in `drums.c`) with an `80 ms` refractory lockout (`REFRACTORY_US = 80000U` via `TIM2`, also in `drums.c`). When a strike is detected, X-axis tilt (left/right/center, holding the board with the USB cable toward you) selects the drum zone, turns on the matching hit LED, and posts `drum_id` by value to `g_hit_queue`:
   * **Left (`x < -3000`):** Hi-Hat (`drum_id = 0`, `PD12` Green LED)
   * **Center (`-3000 <= x <= 3000`):** Snare (`drum_id = 1`, `PD13` Orange LED)
   * **Right (`x > 3000`):** Tom / Kick (`drum_id = 2`, `PD14` Red LED)
   * After `80 ms` (`Micros_Since(last_hit_us) >= REFRACTORY_US`), `Sensor_Thread` clears the hit LEDs.
2. **Real-Time Audio Streaming (`~5.8 ms` half-buffer period):** The **CS43L22** audio DAC streams `22.05 kHz`, 16-bit stereo PCM via `I2S3` (`PLLI2SN = 429`, `PLLI2SR = 4`) and circular `DMA1_Stream5` (`g_dma_audio_buf[512]`, `256` samples / `128` **stereo** frames per half-buffer). On each Half-Transfer (`FLAG_DMA_HALF`) and Transfer-Complete (`FLAG_DMA_FULL`) interrupt, `Audio_Thread` polls `g_hit_queue` without blocking (`timeout = 0`), reads `active_kit` under `g_kit_mutex`, and fills the inactive buffer half from `KIT_SAMPLES[kit][drum_id]` scaled by `gain_pct = 40%` for volume output.
3. **Kit Switching:** Pressing the Blue User Button (`B1` on `PA0` -> `EXTI0`) wakes `UI_Thread` via `FLAG_BTN_PRESS`, debounces (`osDelay(25U)`, adjustable), toggles `active_kit` between **Kit 0 (Acoustic)** and **Kit 1 (Electronic 808)** under `g_kit_mutex`, and updates `PD15` (Blue LED: OFF for Kit 0, ON for Kit 1).

---

## Load-Bearing Feature Map

### Operating System Features (Keil RTX5 / CMSIS-RTOS2)

| OS Feature | Implementation | Location | Role |
| :--- | :--- | :--- | :--- |
| **Multithreading** | `Audio_Thread` (`osPriorityRealtime`, `1024 B`), `Sensor_Thread` (`osPriorityHigh`, `1024 B`), `UI_Thread` (`osPriorityNormal`, `512 B`) | `drums.c`, `main.c` | Separates hard-deadline DMA audio playback, `100 Hz` SPI sensing, and asynchronous button UI. |
| **Interrupt Deferral** | `DMA1_Stream5_IRQHandler` (`HAL_I2S_TxHalfCpltCallback` / `HAL_I2S_TxCpltCallback`), `EXTI0_IRQHandler`, `EXTI1_IRQHandler` (`HAL_GPIO_EXTI_Callback`) | `audio_dac.c`, `main.c` | Top-half ISRs clear hardware flags and call `osThreadFlagsSet()`; all buffer filling, SPI reads, and debouncing run in threads. NVIC priorities set `>= 5`. |
| **Message Queue & Thread Flags** | `g_hit_queue` (`osMessageQueueNew(8U, sizeof(uint8_t), NULL)`), `FLAG_DMA_HALF`, `FLAG_DMA_FULL`, `FLAG_BTN_PRESS` | `drums.c`, `audio_dac.h`, `main.c` | Non-blocking (`timeout = 0`) producer-consumer handoff of `drum_id` by value from `Sensor_Thread` to `Audio_Thread`, plus ISR-to-thread flag signaling. |
| **Priority-Inheritance Mutex** | `g_kit_mutex` (`osMutexPrioInherit`) | `drums.c`, `main.c` | Protects `DrumState_t` (`active_kit`, `total_hits`) across `UI_Thread`, `Sensor_Thread`, and `Audio_Thread` without unbounded priority inversion. |

### Hardware Features

| Hardware Peripheral | Bus / Pins | Driver Module | Role |
| :--- | :--- | :--- | :--- |
| **LIS3DSH Accelerometer** | `SPI1` (`PA5` SCK, `PA6` MISO, `PA7` MOSI, `PE3` CS, `PE1` `INT2` -> `EXTI1`) | `accel.h`, `accel.c` | `100 Hz` 3-axis strike and tilt-zone sensing (`WHO_AM_I = 0x3F`, `CTRL_REG4 = 0x67`, `CTRL_REG3 = 0xA8`). |
| **CS43L22 Audio DAC** | `I2C1` (`PB6` SCL, `PB9` SDA, `PD4` Reset, addr `0x94`) + `I2S3` (`PA4` WS, `PC7` MCLK, `PC10` SCK, `PC12` SD) + `DMA1_Stream5` | `audio_dac.h`, `audio_dac.c` | `22.05 kHz`, 16-bit stereo circular DMA playback (`40%` software gain) to the `3.5 mm` headphone jack. |
| **User Button & LEDs** | `PA0` (`B1` -> `EXTI0`), `PD12`–`PD15` | `main.c`, `drums.c` | Kit toggle (`B1` / `PD15`) and visual hit feedback (`PD12` Green, `PD13` Orange, `PD14` Red). |
| **Hardware Timer** | `TIM2` (`84 MHz` APB1 prescaled to `1 MHz` / `1 us` ticks) | `micros.h` | `80 ms` strike refractory timing, LED auto-off timing, DAC reset delays, and `us_audio_fill_max` profiling. |

---

## Repository Structure

```text
├── main.c           # 168 MHz clock config, SPI1/I2C1/I2S3/DMA/EXTI init, ISRs, RTX5 startup
├── drums.h / .c     # Audio_Thread, Sensor_Thread, UI_Thread, LED_HitOn, g_stats
├── accel.h / .c     # SPI1 master driver for LIS3DSH (Accel_Init, Accel_ReadReg, Accel_WriteReg, Accel_ReadXYZ)
├── audio_dac.h / .c # CS43L22 I2C1 setup, I2S3 + DMA1_Stream5 ping-pong buffer & callbacks
├── drum_samples.h   # Flash-resident const int16_t PCM arrays & KIT_SAMPLES[2][3] table
└── micros.h         # Free-running TIM2 1 us timer helpers (Micros_Init, Micros_Now, Micros_Since)
```

---

## Build & Flash Instructions (Keil µVision)

### Prerequisites
* **Hardware:** STM32F407VG Discovery board, Mini-USB cable (ST-Link), `3.5 mm` wired headphones/speakers.
* **Software:** Keil µVision (MDK-ARM) with **STM32F4xx Device Family Pack** and **CMSIS-RTOS2 (Keil RTX5)** pack installed.

### Project Configuration Check
* **Clocks:** `HSE_VALUE = 8000000U`, `SYSCLK = 168 MHz` (`AHB = 168 MHz`, `APB1 = 42 MHz`, `APB2 = 84 MHz`), `PLLI2S` (`N = 429`, `R = 4`).
* **Timebases:** Dedicated HAL timebase timer (leaving `SysTick` reserved for Keil RTX5).
* **HAL Modules:** `HAL_RCC`, `HAL_GPIO`, `HAL_DMA`, `HAL_I2S`, `HAL_SPI`, `HAL_I2C`, `HAL_CORTEX`.
* **NVIC Priorities:** `DMA1_Stream5_IRQn = 5`, `EXTI1_IRQn = 5`, `EXTI0_IRQn = 6` (`>= 5` for safe `osThreadFlagsSet()` calls).

### Steps
1. Open the `.uvprojx` project in **Keil µVision**.
2. Build the target (**`F7`**) and verify `0 Error(s)`.
3. Connect the STM32F407 Discovery board via Mini-USB and flash the firmware (**`F8`**).
4. Plug headphones into the onboard `3.5 mm` audio jack, hold the board with the USB cable facing toward you, and reset/run.
5. *(Optional Telemetry)* Open **View -> Watch Windows -> Watch 1** and add `g_stats` to inspect live `last_x/y/z`, `us_audio_fill_max`, `dma_frames_processed`, and remaining thread stack watermarks (`audio_stack_rem`, `sensor_stack_rem`, `ui_stack_rem`) without `printf` overhead.
