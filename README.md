# ESP32 CAN Logger

## Overview

ESP32 CAN Logger captures Classic CAN traffic from two interfaces on an ESP32-S3. CAN1 uses the native TWAI controller, and CAN2 uses an MCP2515 over SPI. Both feed a shared FreeRTOS queue. A dedicated task writes the frames to a CSV file on an SD card, and the firmware prints capture statistics to the serial console at the end of the session.

## Key Features

- Dual-channel capture at 250 kbit/s with channel labels in the CSV.
- Interrupt-driven reception on CAN1 and SPI polling on CAN2.
- A bounded, shared FIFO with non-blocking enqueue and per-channel queue-drop counters.
- One capture session per boot, followed by a queue drain, CSV close, and serial summary.
- An optional PCAN-USB traffic generator for bench testing.

## Hardware Requirements

- An ESP32-S3 development board exposing the GPIOs listed below.
- An external CAN transceiver compatible with the ESP32-S3 logic levels for CAN1.
- An MCP2515 with an 8 MHz oscillator and a CAN transceiver for CAN2. The transceiver may be integrated into the module.
- An SD card with a FAT filesystem and a slot wired for four-bit SDMMC.
- CAN traffic sources and suitable bus termination for the bench setup.

| Interface | ESP32-S3 connections |
| --- | --- |
| CAN1 via external transceiver | TWAI TX: GPIO 47, TWAI RX: GPIO 48 |
| CAN2 via MCP2515 | MISO: GPIO 11, MOSI: GPIO 10, SCLK: GPIO 9, CS: GPIO 46 |
| Four-bit SDMMC | CLK: GPIO 1, CMD: GPIO 2, D0–D3: GPIO 35–38 |

The pin assignments are in [twai_can.c](main/can1/twai_can.c), [main.c](main/main.c), and [sd_logger.c](main/common/sd_logger.c). Check GPIO availability and logic-level compatibility for the specific board and modules.

## Technologies

- C, ESP-IDF 6.1, and FreeRTOS.
- ESP-IDF TWAI, SPI master, SDMMC, FATFS, and VFS APIs.
- CMake and the ESP-IDF build tools.
- Python and `python-can` for the optional PCAN-USB test script.

## System Architecture

```mermaid
flowchart LR
    subgraph Producers["CAN producers"]
        bus1["CAN1 bus"] --> twai["CAN transceiver and native TWAI"]
        twai --> isr["TWAI RX callback (ISR)"]
        bus2["CAN2 bus"] --> mcp["CAN transceiver and MCP2515"]
        mcp -->|"SPI"| poll["FreeRTOS CAN2 RX task (polling)"]
    end

    isr -->|"xQueueSendFromISR"| fifo["Shared FreeRTOS FIFO (50 entries)"]
    poll -->|"xQueueSend, zero wait"| fifo
    fifo --> logger["Dedicated logging task (consumer)"]
    logger -->|"CSV rows"| sd["SD card via SDMMC and FATFS"]

    isr -. RX and enqueue counters .-> stats["Statistics protected by a spinlock"]
    poll -. RX and enqueue counters .-> stats
    logger -. CSV write results .-> stats
    stats -->|"Final snapshot"| serial["Serial summary"]

    main["Capture coordinator (app_main)"] -. Disable TWAI .-> twai
    main -. Stop notification .-> poll
    poll -. Stop acknowledgment .-> main
    main -. End marker after RX stops .-> fifo
    logger -. Completion notification after CSV close .-> main
```

Both producers enqueue the same `CAN_Message` type. The TWAI callback uses the ISR-safe queue API and reports whether a higher-priority task was woken. At shutdown, `app_main` disables TWAI reception and waits for the CAN2 task to acknowledge its stop request before placing a channel-zero marker in the FIFO. The logger consumes the preceding frames, closes the file, and notifies `app_main`.

The serial summary reports frames read, frames enqueued, queue-full drops, receive errors, row write results, and the maximum observed FIFO occupancy. The statistics code takes a snapshot inside a critical section and prints it after releasing the lock.

## Repository Structure

| Path | Contents |
| --- | --- |
| [main/main.c](main/main.c) | Capture setup, task startup, shutdown, and CSV line count |
| [main/can1/](main/can1/) | Native TWAI setup and ISR-based reception |
| [main/can2/](main/can2/) | MCP2515 initialization, SPI setup, and polling task |
| [main/common/](main/common/) | Queue message type, logging task, SD handling, and statistics |
| [components/mcp2515/](components/mcp2515/) | Bundled MCP2515 driver |
| [sdkconfig.defaults](sdkconfig.defaults) | Default target and FreeRTOS tick rate |
| [script.py](script.py) | PCAN-USB generator for a standard 8-byte CAN frame with an incrementing final byte |
| [.devcontainer/](.devcontainer/) | Optional ESP-IDF development container |

## Performance Optimization

- **Acquisition and storage run independently.** Both producers enqueue without waiting, while the logging task blocks when the FIFO is empty. The FIFO absorbs bursts up to its available capacity. When the FIFO fills, producers drop incoming frames and record the enqueue failures.
- **The CSV stream stays open during capture.** Startup truncates the previous log, then opens the file in append mode. The logger writes rows through the same stream and closes it after draining the FIFO. File open and close operations occur outside the per-frame path.
- **MCP2515 polling adapts to the last result.** The task polls again after a successful frame, waits one tick (nominally 1 ms at 1 kHz) when neither receive buffer has a frame, and waits 100 ms after a receive or SPI error. A stop notification can interrupt either wait. The effective polling rate depends on traffic, SPI transaction time, and task scheduling.

## Experimental Results

### Experimental Setup

PCAN-USB and PCAN-View generated traffic on a single CAN bus monitored by both logger interfaces. The bus ran at 250 kbit/s with standard identifier `0x100`, a DLC of 8 bytes, and a nominal capture duration of 20 seconds.

### SD Logging Optimization

The original implementation opened and closed the CSV file for each record. The optimized implementation kept the stream open throughout capture. Both used a shared FIFO of 50 messages, matching the current repository default. The queue-drop rate is the number of failed enqueue operations divided by the total number of frames read by software across both CAN interfaces.

| Transmission period | Original queue-drop rate | Optimized queue-drop rate |
| --- | ---: | ---: |
| 100 ms | 0.00% | 0.00% |
| 10 ms | 63.62% | 0.00% |
| 1 ms | 95.81% | 18.85% |

Each original result represents one run. Each optimized result uses counters aggregated across three runs at the same transmission period.

### MCP2515 Polling Optimization

This test used a 1 ms transmission period, a 1,000 Hz FreeRTOS tick rate, SD logging enabled, and a 500-message FIFO. The current repository default is 50 messages.

| Polling wait when no frame is available | Mean CAN2 software-received frames |
| --- | ---: |
| 10 ms | 7,489 |
| 1 ms | 20,602 |

Each mean is based on three runs. Reducing the polling wait from 10 ms to 1 ms increased the mean number of frames read by software on CAN2 by approximately 175%. The higher acquisition rate exposed the remaining storage throughput bottleneck.

## Configuration

| Setting | Repository value | Source |
| --- | --- | --- |
| Capture channels | CAN1 and CAN2 enabled | [main.c](main/main.c) |
| Capture delay | 20,000 ms | [main.c](main/main.c) |
| Shared FIFO capacity | 50 messages | [main.c](main/main.c) |
| CAN1 bitrate | 250 kbit/s | [twai_can.c](main/can1/twai_can.c) |
| CAN2 bitrate and oscillator | 250 kbit/s with an 8 MHz MCP2515 oscillator | [mcp_can.c](main/can2/mcp_can.c) |
| MCP2515 SPI | SPI2, mode 0, 1 MHz, automatic DMA channel selection, device queue depth 4 | [set_spi.c](main/can2/set_spi.c) |
| FreeRTOS tick rate | 1,000 Hz | [sdkconfig.defaults](sdkconfig.defaults) |
| Task priorities | Logger: 3, CAN2 polling: 2 | [main.c](main/main.c) |
| CSV logging | Enabled | [can_log_task.c](main/common/can_log_task.c) |
| Serial CSV echo | Disabled | [main.c](main/main.c) |

The firmware truncates `/sdcard/logger.csv` at the start of each session. Each row contains the frame number, hexadecimal CAN identifier, data length code (DLC), one hexadecimal field per payload byte, and the source channel (`CAN1` or `CAN2`).

## Build Instructions

Open an activated ESP-IDF 6.1 terminal and run these commands from the repository root:

```sh
idf.py set-target esp32s3
idf.py build
```

With the hardware connected and an SD card inserted, replace `PORT` with the ESP32-S3 serial port and run:

```sh
idf.py -p PORT flash monitor
```

The capture starts on boot. Inspect the final statistics in the serial monitor and retrieve `logger.csv` from the SD card after the capture completes. The optional development container defaults to the `latest` ESP-IDF image. Use ESP-IDF 6.1 to match the project configuration.

## Academic Context

This project was developed as part of a university internship and an experimental thesis for the bachelor's degree in Electronic and Computer Engineering at the University of Ferrara, Italy. The work covered the development, experimental characterization, and performance optimization of an ESP32-S3 embedded system for dual-channel CAN acquisition and SD logging.
