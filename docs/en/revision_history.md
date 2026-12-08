---
title: STM32 Serial Data Viewer - Revision History
author: Lee, JeongWhan
date: 2026-12-08
version: 5
---

# STM32 Serial Data Viewer - Revision History

- Author: JeongWhan Lee, KKU-BME
- Target course: Biomedical Engineering Capstone Design and Practice (STM32, VS Code based education)
- Purpose: to record the development done on 2026-12-07 and 2026-12-08 (M1 stage, STM32 transmission library, M2 binary parser, bilingual Korean/English release for GitHub), so that the next work can be resumed at once.
- Reference specification: [`detailed_spec.md`](detailed_spec.md)
- Korean version: [`../ko/revision_history.md`](../ko/revision_history.md)

[TOC]

---

## 1. Current Status

**Table 1.** Summary

| Item | Content |
|:---|:---|
| Latest viewer | `viewer/serial_data_viewer_M2_v15.html` |
| Latest connection test page | `viewer/serial_connection_test_v06.html` |
| Development stage | M1 complete. M2 complete: binary parser (stream and frame packet reception, CRC, loss counting) and the **frame view panel (v15)** |
| STM32 transmission library | `firmware/viewer_proto/` (C99 + HAL porting layer, 61 PC tests pass). Korean-comment version in `firmware/ko/viewer_proto/` |
| User guide | [`protocol_user_guide.md`](protocol_user_guide.md) |
| Additional functions | Channel settings in the left column of each separate lane, y-axis label, Record and CSV saving, PNG saving of graphs, Review of past intervals |
| Language | **Korean/English toggle** inside the single HTML file (v14) |
| Implementation | Single HTML file without external libraries (HTML5, CSS3, plain JavaScript) |
| Automatic test | All 30 items of the built-in self-test pass (13 for M1 + 9 binary tests for M2 + 3 ADC conversion tests + 2 serial tests + 3 frame view tests) |
| Test on real hardware | Confirmed working on a real STM32 board by the author (2026-12-08). |

> The functions of the two pages are not synchronized completely. The connection test page (v06) has the About window, the fixed-width counters and the language toggle; changes of viewer v06 and later do not apply to it.

---

## 2. Repository Layout

```text
STM32-Serial-Data-Viewer/
├── README.md, README_ko.md
├── LICENSE
├── viewer/
│   ├── serial_data_viewer_M2_v15.html      # latest viewer (text + binary parser, frame view, KO/EN)
│   └── serial_connection_test_v06.html     # Web Serial connection test page (KO/EN)
├── firmware/
│   ├── viewer_proto/                       # STM32 transmission library, English comments
│   └── ko/viewer_proto/                    # same code, Korean comments
└── docs/
    ├── en/                                 # English documents
    └── ko/                                 # Korean documents (originals)
```

- File management rule used in the original working folder: append `_vNN` to the file name, keep only the latest version in the working folder and move older ones to `_old`. This repository contains only the latest versions; the history is kept in this document.

---

## 3. Viewer Version History (M1-M2)

**Table 2.** Changes of `M1_vNN.html` and `M2_vNN.html`

| Version | Changes |
|:---:|:---|
| v01 | First M1 implementation. Simulator, text parser, strip panel with roll and sweep, separate lane per channel (Stack) and overlay in one lane (Overlay) |
| v02 | Larger program title and credit line at the bottom. Credit wording fixed |
| v03 | All explanatory texts on the screen changed to polite Korean expressions |
| v04 | About button and splash window, fixed-width number cells in the status bar |
| v05 | In Stack layout the channel settings are shown in the left column of the graph. Overlay keeps the table |
| v06 | Simulator signal equations added to the About window |
| v07 | Y-axis label of each lane, Record and CSV saving, PNG saving per panel |
| v08 | Sampling rate (fs) limit of 1 kHz, recording limit notice (1 hour at 8 channels and 1 kHz) |
| v09 | "Screen buffer" wording in the status bar, Review slider for past intervals, fix of the overwritten-interval calculation of the paused screen |
| v10 | An identical `#names` line received again is ignored (prevents rebuilding the settings panel, losing input focus and duplicate logs). `Source.setNames()` returns whether the names changed. |
| v11 (M2) | Binary parser: `A5 5A` packets at the start of a line (stream and frame), CRC-16 check, counting of SEQ and FID losses, recovery after an error, mixed reception with text. Interpretation of `@F` lines. Packets, CRC errors and losses added to the status bar. 9 self-tests added |
| v12 (M2) | Korean/English toggle (see section 6). Same functions as v11. 22/22 self-tests pass in both languages. |
| v13 (M2) | **ADC to voltage conversion**: toolbar group with resolution, Vref, gain and unit sets scale, offset and unit of all channels (scale = Vref/(2^N-1)/G); default unit renamed from `counts` to **LSB**; fixed y range set to 0..Vref/G; "Saved values" selector (raw LSB or converted) for the CSV recording, units added to column names; 3 new self-tests (25/25 in both languages). See section 5.3. |
| v14 (M2) | **Toolbar regrouped into cards** (Simulator, Serial, Display, ADC to Voltage, Record) with the title row holding the language and About buttons; **connected port display** (USB VID:PID, vendor name, baud) and automatic disconnect on unplugging; **command sending** over serial (Enter or [Send], line end LF/CR+LF/CR/none, history with the Up/Down keys, `TX>` log). 2 new self-tests (27/27 in both languages). See section 5.4. |
| **v15 (M2)** | **Frame view panel**: draws binary frames and `@F` lines. Latest curve per source and kind, one lane per kind and x unit, Hold, Clear frames, PNG saving. The panel appears at the top of the panel list when the first frame arrives. 3 new self-tests (30/30 in both languages). See section 5.5. |

> The version boundaries of v01-v03 were reconstructed from the order of the requests and may not be exact. From v04 on they match the files.

### 3.1 Performance fixes (applied in v01-v02)

- With 4 panels, 2 kS/s and a 60 s time window, the screen refresh was as low as 22 fps.
- A shared cache (`_cols`) that keeps only the minimum and maximum per pixel column was introduced, and the drawing interval was lowered from 30 ms to 20 ms (about 30 fps).
- The measured JavaScript cost was about 1-1.5 ms per panel.
- Channel name tags hidden behind the waveform were fixed by drawing them after the waveform on a translucent white background. (In v07 the tags were replaced by the left y-axis label.)

---

## 4. Connection Test Page Version History

**Table 3.** Changes of `serial_connection_test_vNN.html`

| Version | Changes |
|:---:|:---|
| v01-v02 | Minimal page that only checks the Web Serial connection. Title and credit |
| v03 | Polite expressions applied |
| v04 | Resizable receive window, saving the received content as TXT (string or HEX), sending with Enter in the transmit field |
| v05 | About button and window, fixed-width counters, credit v05 |
| **v06** | **Korean/English toggle** (same mechanism as viewer v12) |

> This table is also reconstructed from the order of the requests. The boundaries of v01-v03 are uncertain.

---

## 5. Current Design Summary (viewer v15)

### 5.1 Components

**Table 4.** Components

| Element | Description |
|:---|:---|
| Source | One `Float32Array` ring buffer per channel. Length = at most `fs x 125 s`, within 24 million values in total (at least 2048) |
| Parser (`TextParser`, also binary since v11) | Accepts byte fragments cut at any position. Handles `#names`, `#fs`, CSV number lines, log lines, `@F` lines and binary packets. Maximum line length 1024 characters. When the number of channels changes, the same count must appear on 3 consecutive lines before the reset. The upper limit of a binary body is 20000 bytes (`MAX_BODY`). |
| Simulator | Sine + noise, two presets (ECG/PPG and acceleration). Text bytes are fed to the parser in random fragments of 1-64 bytes. There is an option to insert error lines. |
| Strip panel | Roll and sweep, stack and overlay, automatic or fixed y range, per-channel scale, offset and unit (displayed value = raw value x scale + offset), minimum/maximum simplification per pixel column |
| Recorder | Keeps all samples from start to stop independently of the screen buffer and saves them as CSV. |
| Review | While stopped, a slider moves the reference position (head) of the screen back into the past inside the screen buffer. |

### 5.2 Main constants and limits

**Table 5.** Fixed values in the code

| Constant | Value | Meaning |
|:---|---:|:---|
| `MAX_FS` | 1000 Hz | Upper limit of the sampling rate. Applies to the simulator, manual input and the `#fs` line of the device. A `#fs` above it is counted as an error and ignored. |
| Screen buffer length | 125 s | A sweep over a 60 s time window needs up to twice the length. |
| `REC_MAX_FLOATS` | 28.8 million values | 8 channels x 1 kHz x 3600 s. Recording stops automatically at the limit. |
| `REC_ROWS` | 8192 rows | Chunk size of the recorder |
| Drawing interval | 20 ms | About 30 fps at most |

The recording limit time is given by Equation (1).

$$
T_{max}=\frac{N_{max}}{n_{ch}\,f_s},\qquad N_{max}=2.88\times10^{7}\tag{1}
$$

Here $n_{ch}$ is the number of channels and $f_s$ the sampling rate. For example, 3 channels at 500 Hz give about 5.3 hours.

### 5.3 Simulator signal equations

At sample number $n$ the time is $t=n/f_s$, $\eta$ is the noise intensity factor (dimensionless) and $g$ is a standard Gaussian random number.

$$
\begin{aligned}
\text{NOISY} &= 2048 + 1500\sin(2\pi f t) + \eta\cdot 200\cdot g \\
\text{MIX} &= 2048 + 1000\sin(2\pi f t) + 500\sin(2\pi\cdot 50\,t)
\end{aligned}
$$

ECG and PPG are approximated by a sum of Gaussians centered at the heartbeat times $t_k$, at 72 bpm. The detailed equations are in the About window.

---

## 5A. STM32 Transmission Library (`firmware/viewer_proto/`)

**Table 6.** Files

| File | Role |
|:---|:---|
| `viewer_proto.h` | Specification comments (text, binary, CRC, bandwidth, error handling), constants, types, API |
| `viewer_proto.c` | Packet builder. Standard C99, hardware independent, little-endian byte-wise writing, table-driven CRC, own floating-point conversion (no `printf`) |
| `viewer_proto_hal.h` / `.c` | HAL UART glue. Selectable DMA or blocking transmission; busy state decided by `huart->gState` |
| `viewer_proto_example.c` | Examples: text 3 channels, binary stream, spectrum frame |
| `viewer_proto_test.c` | PC self-test (61 checks) |

Design decisions:

- When busy, `txbuf` is not touched and the packet is dropped, but SEQ (stream) or `vp_new_fid()` (frame) is incremented so that the viewer can count the loss.
- NaN and infinity are replaced by 0 (`nonfinite`); absolute values of $10^9$ or more are limited to $\pm 999999999$ (`clipped`).
- A channel name must be ASCII 0x20-0x7E; commas, leading/trailing blanks and empty names are rejected. If a log starts with a digit or `+ - . # @`, `log: ` is put in front.
- Not thread-safe and not callable from an ISR. A Cortex-M7 needs cache handling before DMA (noted in the comments).

Test results:

- No warnings with `gcc -std=c99 -Wall -Wextra -Wpedantic -Wconversion` and the address/undefined-behavior sanitizers; 61 self-tests pass.
- CRC-16/CCITT-FALSE check value `"123456789"` -> 0x29B1.
- Length, CRC and field values of packets verified independently with Python agree.
- Text, stream and frame data produced by the C code were fed to the viewer v11 parser; values, fs and channel names agree.
- The HAL layer and the examples were only checked to compile with a fake `main.h` (DMA 0 and 1).


---

## 5B. viewer_proto 1.0.1 (2026-12-08)

- **Header fix:** `vp_text_header()` wrote `#names` and `#fs` separately, so with DMA transmission `#fs` was dropped with `VP_ERR_BUSY`. Both lines are now built in `txbuf` and sent in one write. On an argument error or a small buffer nothing is sent, and `sent_packets` counts the header as one.
- **Guidance:** the `viewer_proto_hal.h` comments and the user guide (sections 2.2, 7.1, 9) now state that DMA transmission needs the UART global interrupt. The `vp_hal_init` call shown in `viewer_proto_hal.h` was corrected to match its arguments.
- **Tests:** 5 checks added using a mock that becomes busy right after a write (61 pass). Compiled with the NUCLEO-F411RE HAL for DMA 0 and 1.

---


### 5.3 ADC to voltage conversion (v13)

**Table 5A.** Design decisions

| Item | Decision |
|:---|:---|
| Unit name of raw values | **LSB** (the unit of an ADC code); `counts` and `digital value` were considered and not used |
| Scope | One common input (resolution, Vref, gain, unit) applied to all channels of all panels; per-channel scale, offset and unit stay editable afterwards |
| Formula | scale = Vref/(2^N - 1)/G, x 1000 for mV (same convention as the ST LL macro) |
| New channels | Created with the current default: LSB with scale 1, or the converted scale while a conversion is applied |
| CSV | The recorder keeps raw Float32 values; the choice (raw or converted) is made at save time with the ADC settings of that moment. Channel table scale/offset are not used. File name suffix `_V`/`_mV` for converted files |
| Tests | T23-T25: full-scale code equals Vref, mV is 1000x V and gain 2 halves the scale, defaults of new channels |


### 5.4 Toolbar, port display and command sending (v14)

**Table 5B.** Design decisions

| Item | Decision |
|:---|:---|
| Toolbar | Five cards with a title each: Simulator (with fs), Serial (connection and command), Display, ADC to Voltage, Record. The Review bar stays below the cards. |
| Port name | Web Serial exposes only `getInfo()` (USB VID and PID); the OS port name is not available. The label is `USB VID:PID (vendor)`. |
| Disconnect | The `disconnect` event of `navigator.serial` and the end of the read loop both close the connection and update the display. |
| Command | One `TextEncoder` encoding with a selectable line end; writes are serialized through a promise chain so that quick sends keep their order; a `TX>` log line per send. |
| Tests | T26 (line ends) and T27 (port label). The actual transmission was checked with a mock serial port (`navigator.serial`) in a headless browser. |

> On 2026-12-08 a NUCLEO-F411RE switched its firmware to scope (frame) mode on the command `s` sent from the command box.

### 5.5 Frame view (v15)

**Table 5C.** Design decisions

| Item | Decision |
|:---|:---|
| Position | One fixed panel at the top of the panel list. It stays hidden until the first frame arrives, so the screen of stream-only users does not change. |
| Storage | The latest frame per `kind\|src`. Frames are not grouped by waiting for a full FID, so curves of the same FID arriving one after another do not flicker. |
| Lanes | `frameGroups()` splits the lanes by kind and x unit and computes the x and y ranges. Each lane has its own x axis. |
| Drawing | If the points are not more than the pixels, the points are joined; otherwise the minimum and maximum of each pixel column are joined (same method as the strip panel). |
| Hold | While Hold in the panel or [Pause] in the toolbar is on, the view does not change. [Clear data] and a new connection also clear the frames. |
| Tests | T28 (lane grouping and ranges), T29 (latest frame per source, Hold), T30 (a curve is drawn on the canvas). Scope-mode bytes made by the C library were fed in 37-byte pieces: 0 errors, 0 lost, 3 curves. |


## 6. Release for GitHub (2026-12-08): Bilingual Version

This section records the work done to publish the folder on GitHub.

### 6.1 Viewer i18n design (v12 and test page v06)

**Table 7.** Mechanism

| Item | Content |
|:---|:---|
| Dictionary | The Korean source string is the key (`I18N_EN`); English strings are the values. |
| Runtime strings | `_T(ko)` wraps every Korean string literal in the JavaScript. Fragments are written so that the English concatenation reads correctly. |
| Static DOM text | `i18nTree(root)` translates text nodes and the `title`, `placeholder` and `aria-label` attributes. The originals are kept in WeakMaps so that the language can be switched back. The log (`#log`), event (`#ev`) and receive (`#rx`) areas, `script`, `style`, `.l-ko` and `.l-en` are skipped. |
| Long bodies | The help and About bodies exist twice as `.l-ko` and `.l-en` blocks, switched by the CSS rule on `html[data-lang]`. |
| Switching | `setLang(l, persist)` updates `document.title`, the label of `btnLang`, `localStorage` key `sdv.lang`, and calls `app.refreshDynamicTexts()`. It is applied at `DOMContentLoaded` so that HTML located after the script is also included. |
| Language order | `?lang=en` or `?lang=ko` in the URL, then `localStorage`, then `navigator.language` (Korean if it starts with `ko`, otherwise English). |
| Input kind | `inputName` was replaced by `inputKind` ("none", "sim", "serial") plus `inputBaud` and a getter, so that the label can be rebuilt in either language. |

### 6.2 English firmware sources

- `firmware/viewer_proto/` contains English comments only; the code is identical to the Korean version (`firmware/ko/viewer_proto/`).
- Both versions pass the 56 PC tests and the HAL stub compile.
- The comments in the Korean header `viewer_proto.h` were outdated (M2 "to be implemented", a non-existent `vp_hal_init_blocking(&vp,&hal,...)`, the `#names` note of v09). They were corrected in `viewer_proto_v02` (Korean) and in the English version to describe the M2 status and the actual `vp_hal_init` API.

### 6.3 Documents

- README (English, with a Korean copy), protocol user guide, revision history and detailed specification exist in both languages (`docs/en/`, `docs/ko/`).
- File names in the repository are in English. The Korean file names used during development map as follows.

**Table 8.** File name mapping

| Development name | Repository name |
|:---|:---|
| `시리얼데이터뷰어_M2_v12.html` | `viewer/serial_data_viewer_M2_v12.html` (renamed to v13 later) |
| `시리얼연결테스트_v06.html` | `viewer/serial_connection_test_v06.html` |
| `viewer_proto_v02/` | `firmware/ko/viewer_proto/` |
| `viewer_proto_en/` | `firmware/viewer_proto/` |
| `시리얼데이터뷰어_프로토콜_사용설명서_v02.md` | `docs/ko/protocol_user_guide.md` |
| `시리얼데이터뷰어_revision_history_v02.md` | `docs/ko/revision_history.md` |
| `시리얼데이터뷰어_상세스펙_v0.md` | `docs/ko/detailed_spec.md` |

---

## 7. Design Decisions

**Table 9.** Decisions

| Item | Decision | Reason |
|:---|:---|:---|
| Place of channel settings | Decided by the **layout (Stack/Overlay)**, not by the mode (Roll/Sweep). Stack: left column of the graph; Overlay: a "Channel settings" button and a table | An ambiguous request was interpreted this way. Stack + Sweep also shows the left column. |
| Restoring hidden channels | Switch them on again from the "Hidden:" list at the top of the left column. | A hidden channel's lane disappears, so a way back is needed. |
| Record format | CSV with the header `t_s,ch1,ch2,...` and time (s) with **raw values** | Scale and offset are only for display; the original is preserved. |
| Recording stop condition | Stops when the number of channels or fs changes, or when the input is changed or the data is cleared. The recorded content remains and can be saved. | Prevents different formats from being mixed in one file. |
| Overwriting a record | A confirmation window appears before starting a new record if an unsaved record exists. | Prevents data loss. |
| Review | Moving the slider or buttons stops the display automatically. All panels move to the same position. | The same way of use after stop and after disconnection. |
| Image saving | PNG per panel. The saving time, the version and the input kind are appended at the bottom. The left settings column is not included. | Only the graph is needed in a report. |
| Display rules | Screen texts polite; labels on the graphs in English; terms as "Korean (English)" in Korean text | Author's preference |
| Binary start condition | `0xA5` is treated as the start of a packet only at the start of a line. Text is ASCII only, so there is no conflict. | Text and binary can be mixed on one connection (header as text, waveform as binary). |
| Binary error recovery | On a header anomaly or CRC error the packet is discarded and the parser skips to the next `A5 5A` or the end of the line. Upper limit of the body length is 20000 bytes. | A single noise byte must not stop text reception. |
| Several SRC | Only the first SRC received is displayed; the others are ignored. | The viewer displays one source at a time. Multiple sources are a later task. |
| Loss handling | Lost packets are counted and warned in the log, but no gap is inserted in the time axis. | Keeps the display structure unchanged. The time axis may shift. |
| Language toggle | One HTML file with a KO/EN toggle (not two files) | One file is easy to hand out and to maintain; the setting is remembered. |

---

## 8. Tests

### 8.1 Environment

- Headless Google Chrome and Playwright (Python) in a cloud workspace were used.
- The serial port was replaced by a `navigator.serial` mock object.
- For testing, the app exposes `window.__runSelfTest()` and `window.__app`.
- The test scripts were in the cloud workspace and may not be preserved. Rewrite them from the check list below if needed.

### 8.2 Checked items

**Table 10.** Test items and results

| Item | Result |
|:---|:---:|
| Built-in self-test, 30 items (M1 13 + M2 9 + ADC conversion 3 + serial 2 + frame view 3), in both Korean and English | Pass |
| Frame view: scope-mode bytes made by the C library (header, samples, log, 6 int16 frames) fed in 37-byte pieces | Pass |
| Binary: stream packets (fragments of 1, 7 and 1000 bytes), mixing with text, 3 lost SEQ counted, recovery after a CRC error, recovery of text after noise bytes, frame packets and `@F` lines | Pass |
| Receiving the same `#names` again keeps the version number; different names are applied | Pass |
| Two simulator presets running, error line insertion | Pass |
| Mock serial port connection and reception | Pass |
| About window open and close (button, Esc, outside click) | Pass |
| Other elements do not move when the number of digits in the status bar changes | Pass |
| Left settings column: hide, restore, layout switch | Pass |
| Record start, stop, CSV saving (4.1 s, 2050 rows, time step 1/500 s) | Pass |
| PNG saving per panel | Pass |
| fs limit: `#fs,2000` rejected, manual fs 5000 rejected, simulator fs adjusted | Pass |
| Review: slider, one-screen move, 1-second move, return to live, overwrite correction | Pass |
| Language toggle: static DOM, dynamic status texts, About and help bodies, `?lang=` and `localStorage` | Pass |
| Console errors | None |
| Firmware: 56 PC tests (Korean and English sources), HAL stub compile (DMA 0 and 1) | Pass |

> The tests were done only on one browser engine (Chromium).

---

## 9. Known Limitations and Unchecked Items

- **Web Serial on a local file:** whether Web Serial works on a page opened as a local file (`file://`) must be checked on the target PC. If it does not, switch to a `localhost` server or HTTPS hosting. [to be confirmed]
- **Throughput:** 8 channels at 1 kHz in text need about 40 kB/s if a line is about 40 bytes. The throughput of 115200 baud is about 11.5 kB/s, so text is not enough. The binary format (received by viewer v11 or later) or a higher baud rate is needed.
- **Near the recording limit:** long recordings that reach the limit (28.8 million values) and saving a CSV of that size were not tested. A CSV is text and near the limit it becomes hundreds of MB and uses much browser memory. Saving in parts of a few hours is safer.
- **Pause text:** the text "PAUSED (reception continues)" at the upper right of a paused screen is the same even if the input has already ended.
- **Toolbar height:** the toolbar grows to three lines and the Review line and takes much of the upper screen.
- **Frame view:** only the latest frame of each source (SRC) and kind is drawn. The curve of a source that stopped sending stays until [Clear frames] is pressed. There is no frame history or cursor measurement.
- **Gaps of lost binary packets:** the gap is not filled in the time axis, so the time of the waveform after it is shifted.
- **Several sources:** even if the binary packets have several SRC, only the first SRC is displayed.
- **Buffer overwrite while paused:** if reception continues while paused, the interval being viewed can be overwritten, and the position is then corrected automatically to the oldest point.
- **Language toggle:** lines already written to the log keep the language in which they were written. The label of the toggle button always shows the name of the other language. JavaScript code comments in the viewer remain in Korean.
- **English examples:** the comments of `viewer_proto_example.c` mention "viewer M1" in one place; this is slightly outdated, since the examples also work with M2.

---

## 10. Candidates for Future Work

1. **Frame view improvements:** cursor measurement, frame history, names for SRC (linked to channel names)
2. **Binary mode of the simulator:** an option to reproduce the binary path and loss situations without a board.
3. **Handling of lost intervals:** consider filling the time axis with gaps (NaN) when SEQ skips.
4. **Replay of a recorded file:** load a saved CSV again and show it with the same parser and panels. (An input item of the specification)
5. **Recording improvements:** automatic split saving (for example every 10 minutes), remaining recording time, adjustable limit
6. **Viewing comfort:** collapsible Review line, mouse wheel movement, dragging on the panel
7. **Test page synchronization:** reflect the About content and version notation of the viewer in the connection test page
8. **Teaching material:** write down the throughput limit at 115200 baud and the criteria for choosing the number of channels and fs; write a library lab example from the CubeMX setting to the connection
9. **Display of several sources:** separate the sources by SRC and show them at the same time.

---

## 11. How to Resume the Work

1. Read this document and [`detailed_spec.md`](detailed_spec.md) first.
2. Copy the latest file `viewer/serial_data_viewer_M2_v15.html` to `_v16` and edit it. For the firmware, copy `firmware/viewer_proto/` and edit it.
3. After editing, run `window.__runSelfTest()` and check that all 30 items pass and that there are no console errors. For the firmware, run the 61 items of `viewer_proto_test.c` on a PC. If both sides are changed, feed the `.bin` files made by the C code to the viewer parser and check that they agree.
4. To find the place to edit, follow the section comments of the code (1. Source, 2. Parser (text and binary), 3. Simulator, 4. Strip panel, 5. Application (App)).
5. New screen texts are written in Korean first and added to the dictionary `I18N_EN` with their English translation. Labels on graphs are in English.
6. The version number appears in five places (title, subtitle, credit, About window and the code constant `VERSION_TAG`); change them together.

---

## Appendix A. Glossary

**Table A1.** Terms

| Term | Meaning |
|:---|:---|
| Ring buffer | Fixed-size buffer whose end is connected back to its start |
| Strip chart / Panel | Display that scrolls a waveform along the time axis |
| Roll | The waveform scrolls from the right to the left |
| Sweep | The trace is drawn from left to right and returns to the start (oscilloscope style) |
| Stack | One separate lane per channel |
| Overlay | All channels overlaid in one lane |
| Text parser | Part that interprets the received bytes as text lines |
| Sampling rate ($f_s$) | Number of samples per second |
| Recorder | Part that keeps all samples from start to stop |
| Review | Looking back at a past interval of the screen buffer |
| Gaussian noise | Noise with a normal distribution |
| Self-test | Built-in test of the program |
| Mock | Replacement object used for testing |
| Chunk | A block of data handled together |
| CRC (Cyclic Redundancy Check) | Checksum that detects errors in a block of data |
| Sync byte | Fixed byte that marks the start of a packet |
| SEQ (Sequence number) | Number that increases with each packet |
| Frame | A single still curve (for example a spectrum) sent at once |
| HAL (Hardware Abstraction Layer) | Vendor library that hides register-level details |

## Appendix B. Symbols

**Table B1.** Symbols

| Symbol | Meaning | Unit |
|:---|:---|:---|
| $f_s$ | Sampling rate | Hz |
| $n_{ch}$ | Number of channels | - |
| $N_{max}$ | Maximum number of recorded values | - |
| $T_{max}$ | Maximum recording time | s |
| $\eta$ | Noise intensity factor | dimensionless |
| $g$ | Standard Gaussian random number | dimensionless |
| $t_k$ | Time of the $k$-th heartbeat (R wave) | s |
