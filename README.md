# ESP32 CAN Logger

## 1. Introduction

This repository contains the ESP32-S3 CAN logger developed during a university internship and bachelor's thesis in Electronic and Computer Engineering at the University of Ferrara, Italy. It was used to study dual-channel Classic CAN acquisition and the effect of acquisition and SD-card logging choices on frame loss.

CAN1 uses the ESP32-S3's on-chip TWAI controller; CAN2 uses an MCP2515 connected over SPI. Both paths send frames to a shared FreeRTOS FIFO. A logging task drains the FIFO to `/sdcard/logger.csv` and prints capture statistics when the session ends.

## 2. Hardware Setup

The setup requires an ESP32-S3 board, a CAN transceiver for CAN1, an MCP2515 with an 8 MHz oscillator and transceiver for CAN2, a FAT-formatted SD card, and terminated CAN traffic sources. The transceivers must be compatible with the ESP32-S3 logic levels.

| Interface | ESP32-S3 connections |
| --- | --- |
| CAN1 via external transceiver | TWAI TX: GPIO 47, TWAI RX: GPIO 48 |
| CAN2 via MCP2515 | MISO: GPIO 11, MOSI: GPIO 10, SCLK: GPIO 9, CS: GPIO 46 |
| Four-bit SDMMC | CLK: GPIO 1, CMD: GPIO 2, D0–D3: GPIO 35–38 |

The pin assignments are defined in [twai_can.c](main/can1/twai_can.c), [main.c](main/main.c), and [sd_logger.c](main/common/sd_logger.c). Check them against the particular board and modules before wiring the circuit.

## 3. Architecture

```mermaid
flowchart LR
    twai["CAN1: native TWAI\ninterrupt callback"] --> fifo["Shared FreeRTOS FIFO\n50 messages"]
    mcp["CAN2: MCP2515\nSPI polling task"] --> fifo
    fifo --> logger["Logging task"] --> sd["SD card\nlogger.csv"]
    main["Capture coordinator"] -. starts/stops .-> twai
    main -. stops .-> mcp
    logger -. completion .-> main
```

CAN1 enqueues with the ISR-safe FreeRTOS API. CAN2 polls the MCP2515 and enqueues without waiting. The logger blocks when the FIFO is empty and writes each received frame through one open CSV stream. At the end of the fixed capture interval, the coordinator stops both receiver paths, adds an end marker to the FIFO, and waits for the logger to drain the queue and close the file.

The CSV fields are the frame number, hexadecimal CAN identifier, DLC, the payload bytes present in the frame, and the source channel (`CAN1` or `CAN2`).

## 4. Experimental Results

### Experimental setup

PCAN-USB and PCAN-View generated traffic on a single CAN bus monitored by both logger interfaces. The bus ran at 250 kbit/s with standard identifier `0x100`, a DLC of 8 bytes, and a nominal capture duration of 20 seconds.

### SD logging optimization

The original implementation opened and closed the CSV file for each record. The optimized implementation kept the stream open throughout capture. Both used a shared FIFO of 50 messages, matching the current repository default. The queue-drop rate is the number of failed enqueue operations divided by the total number of frames read by software across both CAN interfaces.

| Transmission period | Original queue-drop rate | Optimized queue-drop rate |
| --- | ---: | ---: |
| 100 ms | 0.00% | 0.00% |
| 10 ms | 63.62% | 0.00% |
| 1 ms | 95.81% | 18.85% |

Each original result represents one run. Each optimized result uses counters aggregated across three runs at the same transmission period.

Keeping acquisition and storage independent lets both producers enqueue without waiting while the logger blocks on an empty FIFO. The FIFO absorbs short bursts until it is full; failed non-blocking enqueue operations are counted as queue drops. The optimized logger truncates the previous file at startup, keeps the file open during capture, and closes it after the FIFO has drained.

### MCP2515 polling optimization

This test used a 1 ms transmission period, a 1,000 Hz FreeRTOS tick rate, SD logging enabled, and a 500-message FIFO. The current repository default is 50 messages.

| Polling wait when no frame is available | Mean CAN2 software-received frames |
| --- | ---: |
| 10 ms | 7,489 |
| 1 ms | 20,602 |

Each mean is based on three runs. Reducing the polling wait from 10 ms to 1 ms increased the mean number of frames read by software on CAN2 by approximately 175%. The polling task waits 1 ms after an empty read and 100 ms after a receive or SPI error; a stop notification can interrupt either wait. The higher acquisition rate exposed the remaining storage throughput bottleneck.

## 5. Build & Configuration

The project uses C, ESP-IDF 6.1, FreeRTOS, and the ESP-IDF TWAI, SPI, SDMMC, FATFS, and VFS APIs. Python with `python-can` is used only by the optional PCAN-USB generator in [script.py](script.py).

From an activated ESP-IDF 6.1 terminal, run:

```sh
idf.py set-target esp32s3
idf.py build
```

With the board connected and an SD card inserted, replace `PORT` with the serial port:

```sh
idf.py -p PORT flash monitor
```

The capture starts at boot and runs once for 20,000 ms. The firmware currently enables both channels, uses a 50-message FIFO, and writes `/sdcard/logger.csv`. CAN1 and CAN2 are configured for 250 kbit/s. CAN2 uses an 8 MHz MCP2515 oscillator and SPI2 at 1 MHz, mode 0, with automatic DMA channel selection and device queue depth 4. The FreeRTOS tick rate is 1,000 Hz; task priorities are 3 for the logger and 2 for CAN2 polling. Serial CSV echo is disabled.

The CSV file is truncated at the start of each session. Retrieve it from the SD card after the capture and inspect the final statistics in the serial monitor. The optional development container uses the `latest` ESP-IDF image by default; ESP-IDF 6.1 is required to match the project configuration.

## 6. Limitations

- Capture sessions have a fixed duration and run once after boot.
- CSV records do not contain timestamps.
- Frames may be dropped when traffic exceeds the acquisition, queue, or SD-writing capacity.
- Queue-drop statistics count failed software enqueue operations, but do not account for all frame losses in the CAN controller, MCP2515 receive buffers, bus, or other hardware stages.
