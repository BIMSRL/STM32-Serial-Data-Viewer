---
title: STM32 Serial Data Viewer - Detailed Specification (v0)
author: Lee, JeongWhan
date: 2026-12-07
version: v0
---

# STM32 Serial Data Viewer - Detailed Specification (v0)

- Author: JeongWhan Lee, KKU-BME
- Target course: Biomedical Engineering Capstone Design and Practice 2 (spring semester 2027); also reusable for Capstone Design and Practice 1
- Purpose of this document: to fix the requirements, data protocol, screen specification and development stages of a program that displays signals sent by an STM32 over a serial (UART) link as graphs.
- Status: draft. Items marked **[to be confirmed]** will be revised after pilot verification or an instructor decision.
- Korean original: [`../ko/detailed_spec.md`](../ko/detailed_spec.md)

> **Note on the implementation status.** This is the original design document (v0). The implemented viewer follows it with some differences (for example, the frame panel is implemented in a basic form that draws only the latest frame, without persistence, averaging, peak marks or cursors, file replay is not implemented yet, and the screen text is bilingual Korean/English). See [`revision_history.md`](revision_history.md) for what has actually been implemented.

[TOC]

---

## 1. Purpose and Scope

### 1.1 Purpose

One program provides both display methods.

1. **Continuous stream:** data of several channels keeps arriving and is drawn flowing across parallel or separate lanes. (Example: synchronous ECG, PPG and acceleration acquisition in W5)
2. **Frame:** each time a block of data of fixed length arrives, a still graph is refreshed like the screen of an oscilloscope. (Example: time waveform and FFT spectrum in W7)

### 1.2 Usage scenes

**Table 1.** Usage scenes by week

| Week | Method | Displayed content |
|:---:|:---|:---|
| W2 | Stream | Observation of aliasing in ADC samples |
| W5-W6 | Stream | Synchronously acquired waveforms of ECG, PPG and ADXL345 |
| W7 | Frame | Frame refresh of raw samples (time) and magnitude spectrum (frequency) |
| W10-W12 | Stream + Frame | Comparison of filter input and output, spectrum comparison |
| W13-W14 (track A) | Stream | Convergence of an adaptive filter, display of detection results |

---

## 2. Decisions Made

**Table 2.** Decisions

| Item | Decision | Reason and constraint |
|:---|:---|:---|
| Execution method | **Standalone HTML file** (Web Serial API) | It can be handed to students as a single file with no installation. Serial connection works only on desktop Chrome or Edge (Chromium-based) browsers; it is impossible on Firefox and Safari. |
| Data format | **Both text (CSV) and binary frames** | Text is for the introductory weeks (usable at once with `printf`); binary is for frames from W7 on and for high-speed transfer. |
| Screen composition | **Panel based** | A data source and a display mode are assigned to each panel, and panels are shown at the same time. |

> A normal artifact (a claude.ai page) is judged unable to access serial devices, so this program is distributed as an HTML file that is opened locally. A page published as an artifact can be used only as a preview of the simulator and file replay functions.
>
> Whether Web Serial works on a page opened as a local file (`file://`) needs pilot verification on the lab PCs. If it does not work, switch to a `localhost` server or HTTPS hosting. [to be confirmed]

---

## 3. System Structure

```mermaid
flowchart LR
    A["Serial Port (Web Serial)"] --> P["Parser (Text / Binary)"]
    F["File Replay"] --> P
    S["Built-in Simulator"] --> P
    P --> D["Data Store (Ring Buffers, Frame Store)"]
    D --> V1["Panel: Strip Mode"]
    D --> V2["Panel: Frame Mode"]
    D --> L["Logger (CSV Save)"]
```

- **Input:** three kinds: the serial port, replay of a saved file, and the built-in simulator. Every input goes through the same parser.
- **Parser:** detects text and binary automatically and puts the packets into the data store.
- **Data store:** has a ring buffer per source and a frame store. Panels only read from the store.
- **Display:** a panel reads data from the store and draws it. Because the parser and the display are separate, adding a panel does not affect the input method.

---

## 4. Data Protocol

### 4.1 Automatic detection rule

In the received byte stream, if the first byte is `0xA5` and the next byte is `0x5A`, it is interpreted as a binary packet; every other byte is interpreted as an ASCII text line (terminated by `\n`). The parser can tell the two formats apart even when they are mixed. Text lines are restricted to ASCII; multibyte characters such as Korean text are not used because they may contain `0xA5`.

### 4.2 Text format (for beginners)

**Table 3.** Text format

| Kind | Format | Example |
|:---|:---|:---|
| Consecutive samples | One line of comma-separated channel values | `1234,2048,-12` |
| Channel names | `#names,name1,name2,...` (ASCII recommended) | `#names,ECG,PPG,AX` |
| Sampling rate | `#fs,value` (Hz) | `#fs,500` |
| Frame | One line `@F,src,fid,kind,xunit,x0,dx,n,v0,v1,...` | `@F,1,7,1,2,0,0.488,3,0.1,0.8,0.2` |
| Any other line | Shown in the log console | `boot ok` |

> Each field of a frame text line has the same meaning as the corresponding field of the frame packet in section 4.3. The number of values must equal `n`.

### 4.3 Binary format (high speed, for frames)

All numeric fields are **little endian** (the same as the default byte order of the Cortex-M).

**Table 4.** Common packet structure

| Offset | Size | Field | Description |
|---:|---:|:---|:---|
| 0 | 1 | SYNC0 | `0xA5` |
| 1 | 1 | SYNC1 | `0x5A` |
| 2 | 1 | VER | protocol version, currently `0x01` |
| 3 | 1 | TYPE | `0x01`: stream, `0x02`: frame |
| 4 | 2 | LEN | number of bytes of the body (uint16) |
| 6 | LEN | BODY | body that depends on TYPE |
| 6+LEN | 2 | CRC16 | CRC-16/CCITT-FALSE (polynomial `0x1021`, initial value `0xFFFF`) over VER through the end of BODY |

When an unknown TYPE arrives, it is skipped by LEN bytes so that the format stays compatible with later versions.

**Table 5.** Body of the TYPE `0x01` stream packet

| Offset | Size | Field | Description |
|---:|---:|:---|:---|
| 0 | 1 | SRC | source number (distinguishes sensor groups) |
| 1 | 1 | NCH | number of channels |
| 2 | 1 | DTYPE | `0`: int16, `1`: uint16, `2`: int32, `3`: float32 |
| 3 | 1 | RSV | reserved (0) |
| 4 | 2 | SEQ | per-source packet sequence number (uint16, for loss detection) |
| 6 | 2 | NS | samples per channel (uint16) |
| 8 | 4 | FS | sampling rate [Hz] (float32) |
| 12 | NS x NCH x size | DATA | samples arranged alternately in channel order (interleaved) |

**Table 6.** Body of the TYPE `0x02` frame packet

| Offset | Size | Field | Description |
|---:|---:|:---|:---|
| 0 | 1 | SRC | source number |
| 1 | 2 | FID | frame number (uint16). A time waveform and a spectrum made from the same frame use the same FID. |
| 3 | 1 | KIND | `0`: time waveform, `1`: magnitude spectrum, `2`: power spectrum, `3`: other |
| 4 | 1 | DTYPE | same as Table 5 |
| 5 | 1 | XUNIT | `0`: index, `1`: seconds (s), `2`: hertz (Hz) |
| 6 | 2 | N | number of points (uint16, at most 4096) |
| 8 | 4 | X0 | x value of the first point (float32) |
| 12 | 4 | DX | x spacing (float32) |
| 16 | N x size | DATA | values of a single channel |

The x values of a frame are computed as $x[i]=X_0+i\cdot DX$. Send $DX=1/F_s$ [s] for a time waveform and $DX=F_s/N_{fft}$ [Hz] for a spectrum; the viewer then needs no separate axis setting. A frame of several channels is sent as several packets with the same FID and different SRC.

### 4.4 Error handling

- A packet whose CRC does not match is discarded, the error counter is incremented, and the parser resynchronizes by searching for the next `0xA5 0x5A`.
- If SEQ is not consecutive, the number of lost packets is computed and shown in the status bar.
- If FID is not consecutive, the missing frames are counted.

### 4.5 Data rate budget (example)

**Table 7.** Data rate at 115200 baud (UART throughput about 11.5 kB/s)

| Content | Size | Period | Average rate |
|:---|---:|---:|---:|
| Stream: 3 channels int16, 500 Hz | about 3 kB/s | continuous | about 3 kB/s |
| Frame: ECG N=1024, time (int16) + spectrum (float32) | about 4 kB | 2.05 s | about 2 kB/s |
| Frame: PPG N=512, time + spectrum | about 2 kB | 5.12 s | about 0.4 kB/s |

> Design so that the sum is at most half of the throughput.

---

## 5. Screen Specification

### 5.1 Overall layout

- **Top toolbar:** connect and disconnect, baud rate selection, start and stop, pause, simulator on/off, file open and replay, save, add panel
- **Panel area:** grid (1x1, 1x2, 2x1, 2x2) or vertical stack. Panels can be added, deleted and resized.
- **Bottom status bar:** received byte rate, packets per second, CRC error count, number of lost packets and frames, connection state
- **Log console (collapsible):** shows the other lines of the text format (debug messages).

### 5.2 Common panel functions

**Table 8.** Common panel functions

| Function | Content |
|:---|:---|
| Data source | Select several sources (SRC) and channels |
| Mode | Stream (Strip) or Frame |
| Axes | y axis automatic or fixed range, grid lines on/off |
| Display | Channels on/off; use no more than 3-5 colors and also distinguish by solid and dashed lines |
| Cursor | x and y values at the mouse position; when two points are selected, $\Delta x$ and $\Delta y$ are shown |
| Style | White background; characters on the graph (axes, legend, title) in English; units shown |
| ADC conversion | Resolution, Vref, gain and unit set scale, offset and unit of all channels at once (scale = Vref/(2^N - 1)/G); raw values are shown in LSB |
| Serial command | Text input (Enter or Send) with selectable line end; the connected USB port (VID:PID) is displayed |

### 5.3 Stream mode (Strip)

**Table 9.** Stream mode specification

| Item | Content |
|:---|:---|
| Display method | **Roll:** new data enters from the right and flows to the left. **Sweep:** draws from left to right and returns to the start at the end, with a bar marking the erasing position (oscilloscope style) |
| Channel layout | Stacked separate lanes per channel, or overlaid in one lane |
| Time window | Selectable from 1 s to 60 s |
| Pause | The screen stops while reception continues; it resumes updating when resumed |
| Scale | Automatic scale per channel; the user enters conversion coefficients (scale, offset) to display in physical units (for example V, g) |
| Sampling rate | Binary uses FS of the packet; text uses the `#fs` line or manual input |
| Rendering | When there are more samples than screen pixels, only the minimum and maximum per pixel are drawn to keep speed |

### 5.4 Frame mode (Frame)

**Table 10.** Frame mode specification

| Item | Content |
|:---|:---|
| Refresh | When a frame arrives, the content of the still screen is replaced by the new frame (no scrolling) |
| x axis | Set automatically from X0, DX and XUNIT of the frame packet (seconds or Hz) |
| Display options | Latest frame only; persistence (overlays the latest N frames with increasing fade, N = 1-50); averaging; peak hold |
| y axis | Switch between linear and dB ($20\log_{10}$) |
| Peak marks | Labels the positions (frequency or time) of the top $k$ peaks (used for spectrum frames) |
| Freeze | Freezes the current frame and only receives later frames. The frozen frame can be saved as an image or CSV |
| Frame linking | A time waveform panel and a spectrum panel with the same FID are refreshed at the same time. |
| Status | Frame number, frame rate (frames/s), number of lost frames |

> Oscilloscope-style triggering (level, edge) is by default done on the MCU side, which decides the start position of the frame it sends. A soft trigger on the viewer side will be considered in a later stage.

---

## 6. Data Input/Output and Simulator

**Table 11.** Input/output functions

| Function | Content |
|:---|:---|
| Save (stream) | Save the data being received as CSV (including a time column) |
| CSV value choice | Raw (LSB) or converted (V/mV, from the ADC conversion settings); the unit is added to each column name |
| Save (frame) | Save a frame as CSV (x column and value column) |
| Save screen | Save a panel as PNG |
| File replay | Replay a saved CSV through the same parser (selectable speed); useful for experiment explanation videos and course material |
| Simulator | Virtual signal sources for testing without a board: sine + noise, ECG-like waveform, FFT frame |

> In a standalone HTML file, saving is handled as a browser download. The saving method (download or file picker) is confirmed in the pilot. [to be confirmed]

---

## 7. Performance and Non-functional Requirements

**Table 12.** Performance and non-functional requirements

| Item | Requirement |
|:---|:---|
| Reception | Process a total sample rate of at least 8 kS/s (for example 4 channels x 2 kS/s) without interruption [to be verified] |
| Rendering | About 30 fps with four panels displayed at once |
| Buffer | A ring buffer per source holding at least 60 s |
| Long run | Memory does not keep growing during 30 minutes of continuous reception |
| Separation | Structure the parser and the rendering so that they do not block user interaction (Web Worker if needed) |
| Dependencies | Works offline as a single HTML file without external libraries (drawn directly with Canvas) |
| Language | Screen UI text in Korean, characters on graphs in English [to be confirmed] (the implemented viewer offers a Korean/English toggle) |
| Security and privacy | The serial port is chosen by the user in the browser's selection dialog; data is not sent out and is processed locally only. |
| Browser | Serial connection: desktop Chrome or Edge. Simulator and file replay: all recent browsers |

---

## 8. Firmware Support Code (MCU Side)

A C module that pairs with the viewer is provided with the course material.

**Table 13.** Firmware module composition (proposal)

| File | Content |
|:---|:---|
| `viewer_proto.h`, `viewer_proto.c` | Packet building functions: `vp_send_stream()`, `vp_send_frame()`, CRC16 computation |
| Transmit method | UART DMA or interrupt transmission. If the next frame arrives during a transmission, it is treated as a drop and reflected in FID |
| Examples | W5: stream transmission of ECG, PPG and acceleration. W7: frame transmission of time waveform and spectrum |

> The hardware-independent packet building code and the HAL transmit code are separated so that unit tests are possible on a PC. (The same principle as the separation of `ball_core` in Practice 1.)

---

## 9. Development Stages

**Table 14.** Development stages

| Stage | Content | Deliverable |
|:---:|:---|:---|
| M1 | Simulator, text parser, stream panel (roll and sweep) | A prototype that works without hardware |
| M2 | Binary parser (CRC, resynchronization), frame panel (persistence, averaging, peak hold) | W7 demonstration possible |
| M3 | Panel layout, cursor measurement, saving and file replay, status bar | A version usable in class |
| M4 | Pilot verification: Web Serial operation on lab PCs, throughput, long-run test | Verification report |
| M5 | MCU example code and linking with course material (W5, W7, W12) | Included in the course material |

### 9.1 Verification plan

- **Unit test:** compare the output of the parser and the panels with expected values using simulator input
- **Error injection:** check resynchronization for CRC errors, byte loss and mixed-format input
- **Loopback test:** display a known signal generated by the MCU (DDS) in the viewer and check that the waveform and spectrum match expectations
- **Long-run test:** continuous reception of 30 minutes or more; check the number of lost frames and the memory use

---

## 10. Items to Be Confirmed

1. Whether Web Serial works on an HTML file opened locally (including the Chrome or Edge version on the lab PCs)
2. The language of the UI text (Korean or English)
3. Upper limits of the number of channels and sources (proposal: 8 sources, 8 channels per source)
4. Whether to include a soft trigger on the viewer side
5. Whether the conversion coefficients (scale, offset) are UI inputs or included in the packet
6. Whether to make a separate installable artifact version only for the instructor's PC

---

## Appendix A. Glossary

**Table A1.** Glossary

| Korean | English |
|:---|:---|
| 연속 스트림 | Continuous stream |
| 프레임 | Frame |
| 링 버퍼 | Ring buffer |
| 인터리브 | Interleave |
| 리틀 엔디언 | Little-endian |
| 순환 중복 검사 | Cyclic Redundancy Check (CRC) |
| 재동기 | Resynchronization |
| 잔상 | Persistence |
| 피크 홀드 | Peak hold |
| 스윕 | Sweep |
| 스크롤 | Roll |
| 시리얼 통신 | UART (Universal Asynchronous Receiver/Transmitter) |
| 웹 시리얼 | Web Serial API |
