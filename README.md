# STM32 Serial Data Viewer

[한국어](README_ko.md)

A single-file, no-install **web viewer** that plots signals sent by an STM32 microcontroller over a serial (UART) link, together with a small **C library** (`viewer_proto`) that formats the data on the firmware side. It was developed for the course *Biomedical Engineering Capstone Design and Practice* (STM32, VS Code based education) at KKU-BME.

- **Viewer:** one HTML file, plain JavaScript, no external libraries, works offline. Uses the Web Serial API (desktop Chrome or Edge). Korean/English UI toggle. Strip panels (roll and sweep), frame view panel, per-channel scale/offset/unit, ADC-code-to-voltage conversion, CSV recording (raw or converted values), serial port display and a command box to send text to the board.
- **Firmware library:** standard C99 core (hardware independent, testable on a PC) plus an STM32 HAL UART layer (DMA or blocking).
- **Protocol:** human-readable text lines, or compact binary packets with CRC-16 and loss counting. Both can be mixed on one connection.

![Serial Data Viewer showing simulated ECG, PPG and acceleration signals in Roll and Sweep strip panels](images/viewer_en.png)

*Viewer M2 v15 running the built-in ECG / PPG / Accel simulator: a Roll panel with one lane per channel (top) and a Sweep panel with all channels overlaid (bottom).*

> **Status.** Verified with the built-in simulator, a mock serial port, packets generated on a PC and a real STM32 board. Since viewer v15, frames (time waveforms and spectra) are drawn in the frame view panel. See [`docs/en/revision_history.md`](docs/en/revision_history.md).

## Repository layout

```text
.
├── viewer/
│   ├── serial_data_viewer_M2_v15.html      # the viewer (simulator, text + binary parser, frame view)
│   └── serial_connection_test_v06.html     # minimal Web Serial connection test page
├── firmware/
│   ├── viewer_proto/                       # C library, English comments
│   └── ko/viewer_proto/                    # same code, Korean comments
├── docs/
│   ├── en/   protocol_user_guide.md, detailed_spec.md, revision_history.md
│   └── ko/   (Korean originals of the same documents)
└── LICENSE
```

## Quick start

### 1. Try the viewer without hardware

1. Open `viewer/serial_data_viewer_M2_v15.html` in any recent browser.
2. Start the built-in simulator (sine + noise, or an ECG/PPG-like preset) and watch the strip chart.
3. Use the **EN/KO** button in the corner to switch the language. You can also force it with `?lang=en` or `?lang=ko` in the URL.

### 2. Connect a real board

1. Copy `firmware/viewer_proto/viewer_proto.{h,c}` and `viewer_proto_hal.{h,c}` into your STM32 project.
2. Send three channels at 500 Hz as text:

   ```c
   #include "viewer_proto_hal.h"
   extern UART_HandleTypeDef huart2;
   static vp_t g_vp;

   static const char *const names[3] = { "ECG", "PPG", "ACC" };
   vp_hal_init(&g_vp, &huart2, NULL, 0);
   vp_text_header(&g_vp, names, 3, 500);          /* once, at start */

   int16_t v[3] = { ecg, ppg, acc };
   vp_text_sample_i16(&g_vp, v, 3);               /* each sample, e.g. "123,-456,789\n" */
   ```

3. Open the viewer in Chrome or Edge, press the connect button, pick the ST-LINK port and set the same baud rate. The channel names and fs appear automatically.

Details, bandwidth calculation, binary packets and troubleshooting: [`docs/en/protocol_user_guide.md`](docs/en/protocol_user_guide.md).

### 3. Test the library on a PC

```bash
cd firmware/viewer_proto
gcc -std=c99 -Wall -Wextra -Wpedantic -fsanitize=address,undefined \
    viewer_proto.c viewer_proto_test.c -lm -o vp_test
./vp_test            # expect: ALL OK: 61/61 passed
```

## Protocol at a glance

| Kind | Format | Example |
|---|---|---|
| Sample line | comma-separated numbers | `123,-456,789` |
| Channel names | `#names,...` | `#names,ECG,PPG,ACC` |
| Sampling rate | `#fs,Hz` (1-1000) | `#fs,500` |
| Log line | any other ASCII line | `boot ok` |
| Binary packet | `A5 5A`, VER, TYPE, LEN, BODY, CRC-16/CCITT-FALSE | stream (`0x01`) or frame (`0x02`) |

The header lines are optional: plain comma-separated numbers, one line per sample, are displayed too (channels `CH1`, `CH2`, ...; fs from the manual field of the toolbar). See section 3.5 of the user guide.

At 115200 baud a UART carries about 11.5 kB/s, so 3 channels at 500 Hz in text (about 65 % load) is near the practical limit; use binary packets or a higher baud rate for more. See section 4 of the user guide.

## Documentation

| Document | English | Korean |
|---|---|---|
| Protocol user guide | [docs/en/protocol_user_guide.md](docs/en/protocol_user_guide.md) | [docs/ko/protocol_user_guide.md](docs/ko/protocol_user_guide.md) |
| Detailed specification (original design, v0) | [docs/en/detailed_spec.md](docs/en/detailed_spec.md) | [docs/ko/detailed_spec.md](docs/ko/detailed_spec.md) |
| Revision history and status | [docs/en/revision_history.md](docs/en/revision_history.md) | [docs/ko/revision_history.md](docs/ko/revision_history.md) |

## Known limitations

- Whether Web Serial works on a page opened from `file://` must be checked on the target PC; otherwise serve the page from `localhost` or over HTTPS.
- The frame view draws only the latest frame of each source (SRC); there is no frame history or cursor measurement yet.
- Lost binary packets are counted but not filled in the time axis; only the first SRC is displayed.
- Tested on Chromium only.

## Author

JeongWhan Lee (KKU-BME)

## License

MIT License, see [LICENSE](LICENSE).
