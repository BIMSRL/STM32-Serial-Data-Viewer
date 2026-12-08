/**
 ******************************************************************************
 * @file    viewer_proto.h
 * @brief   Transmit protocol module for the STM32 Serial Data Viewer
 * @author  JeongWhan Lee (KKU-BME)
 * @version 1.0.1  (2026-12)
 ******************************************************************************
 *
 * ============================================================================
 *  1. What this module does
 * ============================================================================
 *  It formats the measurement data that an STM32 sends over a UART (serial) so
 *  that the PC-side "STM32 Serial Data Viewer" (serial_data_viewer_M2_vNN.html)
 *  can draw it as graphs.
 *
 *  - viewer_proto.h / viewer_proto.c : hardware-independent packet builder (pure C99).
 *                                      It can be unit-tested on a PC (gcc).
 *  - viewer_proto_hal.h / .c         : STM32 HAL (UART) transmit glue (thin layer)
 *  - viewer_proto_example.c          : usage examples for the Nucleo-64 (stream, frame)
 *  - viewer_proto_test.c             : unit test for a PC (not part of the firmware)
 *
 *  Structure (lower layers are closer to the hardware)
 *
 *      application code (sensor read, filter, FFT)
 *            |  vp_text_sample_*(), vp_send_stream(), vp_send_frame() ...
 *      viewer_proto.c   ........ builds a line/packet in txbuf and calls the write function once
 *            |  vp_write_fn / vp_busy_fn   (function pointers)
 *      viewer_proto_hal.c ...... HAL_UART_Transmit() or HAL_UART_Transmit_DMA()
 *            |
 *         UART --- ST-Link virtual COM port --- PC (Chrome/Edge, Web Serial)
 *
 *
 * ============================================================================
 *  2. The two transmit formats and viewer support
 * ============================================================================
 *
 *  +-----------+--------------------------------------------+------------------+
 *  | Format    | Purpose                                    | Viewer support   |
 *  +-----------+--------------------------------------------+------------------+
 *  | Text      | For beginners. Can be sent with printf.    | M1 and later     |
 *  |           | Human readable. Large amount of data.      |                  |
 *  | Binary    | High-speed streams, frames (time waveform, | Stream: M2 v11+  |
 *  |           | spectrum). Errors are detected by CRC.     | Frame: received  |
 *  |           |                                            | and validated;   |
 *  |           |                                            | display planned  |
 *  +-----------+--------------------------------------------+------------------+
 *
 *  Note: Text and binary may be mixed on one port. (See the auto-detection rule
 *        in section 4.1 of the detailed specification.)
 *  Note: An older viewer (M1) understands text only. If binary packets are sent to
 *        it they appear as garbled characters.
 *
 *
 * ============================================================================
 *  3. Text format (rules interpreted by the viewer)
 * ============================================================================
 *  Every line uses ASCII characters only and ends with a newline '\n' (0x0A).
 *  ('\r\n' is also accepted.) The maximum line length is 1024 characters. A longer
 *  line is discarded by the viewer and counted as an error.
 *  (This module limits lines to VP_TEXT_MAX_LINE = 1000 characters.)
 *
 *  The first character of a line decides its kind.
 *
 *   First char        Kind         Format and example
 *   ----------------  -----------  -----------------------------------------
 *   digit + - .       Sample line  one line of comma-separated channel values
 *                                  1234,2048,-12
 *   #                 Meta info    #names,ECG,PPG,AX      channel names
 *                                  #fs,500                sampling rate [Hz]
 *   @F,               Frame        @F,src,fid,kind,xunit,x0,dx,n,v0,v1,...
 *                                  (received and validated; display planned)
 *   anything else     Log line     boot ok   (shown in the viewer's log console)
 *
 *  Order of transmission (important)
 *   1) #names  2) #fs  3) sample lines ...
 *   - The number of values in a sample line decides the channel count. If a later
 *     line has a different number of values, it is counted as a "channel count
 *     mismatch" error. (Three consecutive lines with the same new count change the
 *     configuration.)
 *   - If samples come first and a different #fs comes later, the time axis changes
 *     and the viewer clears its display buffer. Therefore send the header
 *     (#names, #fs) first.
 *   - The sampling rate is at most 1000 Hz. A larger value is ignored by the viewer.
 *   - The viewer clears its previous state at the moment of connection. If the board
 *     was already running it cannot receive the header, so provide a button or a
 *     command that calls vp_text_header() again.
 *   - There is no need to repeat the same header every second. (Since viewer v10 an
 *     identical #names line is ignored, so a repeat is harmless, but it is not useful.)
 *
 *  A log line must not start with a digit, '+', '-', '.', '#' or '@', because it
 *  would be mistaken for a sample or meta line. vp_text_log() prepends "log: " in
 *  such cases.
 *
 *
 * ============================================================================
 *  4. Binary format (section 4.3 of the specification)
 * ============================================================================
 *  All numeric fields are little endian (the same as the Cortex-M default).
 *  This module writes every value byte by byte, so the same byte sequence is
 *  produced regardless of the compiler or the CPU byte order.
 *
 *  Common packet (offsets are counted from the start of the packet)
 *
 *     0     1     2     3     4..5    6..(6+LEN-1)   (6+LEN)..(7+LEN)
 *   +-----+-----+-----+-----+-------+--------------+----------------+
 *   |0xA5 |0x5A | VER |TYPE |  LEN  |     BODY     |     CRC16      |
 *   +-----+-----+-----+-----+-------+--------------+----------------+
 *    SYNC0 SYNC1 0x01  0x01=stream   body length     CRC-16/CCITT-FALSE
 *                      0x02=frame    in bytes         (from VER to the end of BODY)
 *                                    (uint16)
 *
 *  CRC-16/CCITT-FALSE : polynomial 0x1021, initial value 0xFFFF, no input or
 *                       output reflection, no final XOR. The CRC of "123456789"
 *                       is 0x29B1. The CRC is sent little endian (low byte first).
 *
 *  Stream packet body (TYPE 0x01): sends consecutive samples of several channels together.
 *
 *   Body offset  Size  Field  Description
 *   -----------  ----  -----  -------------------------------------------
 *    0            1    SRC    source number (distinguishes sensor groups, 0 - 7)
 *    1            1    NCH    number of channels
 *    2            1    DTYPE  0:int16  1:uint16  2:int32  3:float32
 *    3            1    RSV    reserved (0)
 *    4            2    SEQ    per-source packet sequence number (for loss detection)
 *    6            2    NS     samples per channel
 *    8            4    FS     sampling rate [Hz] (float32)
 *    12           ...  DATA   NS x NCH values, channels interleaved.
 *                             [ch0 s0][ch1 s0][ch2 s0][ch0 s1][ch1 s1]...
 *
 *  Frame packet body (TYPE 0x02): one static curve of one channel (time waveform or spectrum).
 *
 *   Body offset  Size  Field  Description
 *   -----------  ----  -----  -------------------------------------------
 *    0            1    SRC    source number
 *    1            2    FID    frame number. The time waveform and the spectrum made
 *                             from the same frame use the same FID.
 *    3            1    KIND   0:time waveform 1:magnitude spectrum 2:power spectrum 3:other
 *    4            1    DTYPE  same as for the stream
 *    5            1    XUNIT  0:index 1:seconds (s) 2:hertz (Hz)
 *    6            2    N      number of points (at most 4096)
 *    8            4    X0     x value of the first point (float32)
 *    12           4    DX     x spacing (float32)
 *    16           ...  DATA   N values
 *
 *    x[i] = X0 + i * DX.  Send DX = 1/fs [s] for a time waveform and
 *    DX = fs/N_fft [Hz] for a spectrum, and the viewer fits the axis automatically.
 *
 *  Total packet size [byte]
 *    stream = 6 + 12 + NS*NCH*(value size) + 2   --> VP_PACKET_SIZE_STREAM()
 *    frame  = 6 + 16 + N*(value size)      + 2   --> VP_PACKET_SIZE_FRAME()
 *
 *
 * ============================================================================
 *  5. Quick start
 * ============================================================================
 *
 *  (1) Prepare a transmit buffer and connect the write function. (On an STM32 the
 *      HAL glue layer does this for you.)
 *
 *      static uint8_t txbuf[VP_PACKET_SIZE_STREAM(3, 50, 2)];   // size of the largest packet
 *      static vp_t    vp;
 *      vp_hal_init(&vp, &huart2, txbuf, sizeof txbuf);          // see viewer_proto_hal.h
 *
 *  (2) Text format
 *
 *      const char *names[3] = { "ECG", "PPG", "AX" };
 *      vp_text_header(&vp, names, 3, 500);          // sends #names and #fs in one call
 *      ...
 *      int32_t v[3] = { ecg, ppg, ax };
 *      vp_text_sample_i32(&vp, v, 3);               // "1234,2048,-12\n"
 *
 *  (3) Binary format
 *
 *      vp_send_stream(&vp, 0, 3, VP_DT_INT16, 50, 500.0f, block);   // 50 samples x 3 channels
 *
 *      uint16_t fid = vp_new_fid(&vp);              // call exactly once per frame
 *      vp_send_frame(&vp, 0, fid, VP_KIND_TIME, VP_DT_INT16, VP_XUNIT_SEC,
 *                    1024, 0.0f, 1.0f / 500.0f, wave);
 *      vp_send_frame(&vp, 0, fid, VP_KIND_MAG, VP_DT_FLOAT32, VP_XUNIT_HZ,
 *                    513, 0.0f, 500.0f / 1024.0f, spec);
 *
 *  Every function returns a vp_status_t. VP_OK (0) means success.
 *
 *
 * ============================================================================
 *  6. Estimating the data rate (always check before using 115200 baud)
 * ============================================================================
 *  One UART byte is 1 start bit + 8 data bits + 1 stop bit = 10 bits, so
 *      maximum throughput [byte/s] = baud / 10          (115200 baud --> 11520 byte/s)
 *  For stable operation, design the average data rate to be at most half of the
 *  maximum throughput.
 *
 *      text line length [byte] ~ NCH x (digits + 1)            (commas and '\n' included)
 *      text data rate [byte/s]   = (line length) x fs
 *      binary stream [byte/s]    = (NCH x value size x fs) x (1 + 20/(NS x NCH x value size))
 *
 *   e.g. 3 channels, 4-digit values, 500 Hz text : 3 x 5 x 500 = 7500 byte/s
 *        --> 65 % of the 115200-baud throughput (11520): too tight. 460800 or higher is recommended.
 *   e.g. 3 channels int16, 500 Hz binary, NS = 50 : 3000 x (1 + 20/300) = 3200 byte/s (28 %)
 *   e.g. 8 channels, 4-digit values, 1 kHz text : 8 x 5 x 1000 = 40 kB/s.
 *        Impossible at 115200 baud (11.5 kB/s), and it uses 43 % even at 921600 baud (92 kB/s).
 *        The same condition as int16 binary is about 16 kB/s (17 %), so binary is recommended.
 *
 *
 * ============================================================================
 *  7. Errors and drops
 * ============================================================================
 *  - If the next packet is sent while a DMA transmission is running, VP_ERR_BUSY is
 *    returned and nothing is sent. The per-source SEQ is still incremented (stream),
 *    so the viewer counts it as a "lost packet". For frames, the same effect needs
 *    vp_new_fid() to be called for every frame. The number of drops accumulates in
 *    vp.dropped.
 *  - A NaN or infinite value is sent as 0 and vp.nonfinite is incremented. A value
 *    with magnitude of 1e9 or more is clipped to +-999999999 and vp.clipped is
 *    incremented. (This applies to the float conversion of text only. Binary sends
 *    values as they are.)
 *  - VP_ERR_TOO_BIG is returned if the body is too long or txbuf is too small, and
 *    VP_ERR_ARG if an argument is wrong. Nothing is sent and SEQ is not incremented.
 *
 *
 * ============================================================================
 *  8. Cautions
 * ============================================================================
 *  - It is not thread safe. Call a given vp_t from one place only (the main loop or
 *    one task). Do not call vp_* inside an interrupt; let the interrupt pass only a
 *    flag or a value.
 *  - The text conversion does not use snprintf, because %f of printf does not work
 *    with the default newlib-nano settings. This module uses its own integer-based
 *    conversion.
 *  - Values are copied into txbuf and sent in one call. When DMA is used, txbuf must
 *    not be touched until the transmission ends, so txbuf is written only after the
 *    busy check has passed.
 *  - To use DMA on an MCU with a data cache such as the Cortex-M7 (STM32F7/H7), place
 *    txbuf in a non-cacheable region or call SCB_CleanDCache_by_Addr() before the
 *    transmission.
 *
 ******************************************************************************
 */

#ifndef VIEWER_PROTO_H
#define VIEWER_PROTO_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include <stddef.h>

/* ------------------------------------------------------------------------ */
/* Version                                                                  */
/* ------------------------------------------------------------------------ */
#define VP_VERSION_MAJOR   1
#define VP_VERSION_MINOR   0
#define VP_VERSION_PATCH   1
#define VP_VERSION_STRING  "1.0.1"

/* ------------------------------------------------------------------------ */
/* Constants (specification v0, chapter 4)                                  */
/* ------------------------------------------------------------------------ */
#define VP_SYNC0            0xA5u    /* binary packet sync byte 0                */
#define VP_SYNC1            0x5Au    /* binary packet sync byte 1                */
#define VP_PROTO_VER        0x01u    /* protocol version                        */
#define VP_TYPE_STREAM      0x01u    /* stream packet                          */
#define VP_TYPE_FRAME       0x02u    /* frame packet                           */

#define VP_HEADER_SIZE      6u       /* SYNC0, SYNC1, VER, TYPE, LEN(2)          */
#define VP_CRC_SIZE         2u
#define VP_STREAM_BODY_HDR  12u      /* bytes in the stream body before DATA     */
#define VP_FRAME_BODY_HDR   16u      /* bytes in the frame body before DATA      */
#define VP_FRAME_MAX_N      4096u    /* maximum number of points of one curve    */
#define VP_BODY_MAX         65535u   /* LEN is a uint16                          */

#define VP_MAX_SRC          8u       /* source number 0 - 7                     */
#define VP_MAX_CH           16u      /* maximum channels of one source           */
#define VP_TEXT_MAX_LINE    1000u    /* max text line length (viewer limit 1024) */
#define VP_FS_MAX_HZ        1000u    /* viewer limit of the sampling rate [Hz]   */

/* Size of one value [byte]: DTYPE 0-3 */
#define VP_DTYPE_SIZE(dt)   (((dt) == 0u || (dt) == 1u) ? 2u : 4u)

/* Total packet size [byte]. Use it to size txbuf. (sz = value size, 2 or 4) */
#define VP_PACKET_SIZE_STREAM(nch, ns, sz) \
    (VP_HEADER_SIZE + VP_STREAM_BODY_HDR + (size_t)(nch) * (size_t)(ns) * (size_t)(sz) + VP_CRC_SIZE)
#define VP_PACKET_SIZE_FRAME(n, sz) \
    (VP_HEADER_SIZE + VP_FRAME_BODY_HDR + (size_t)(n) * (size_t)(sz) + VP_CRC_SIZE)

/* ------------------------------------------------------------------------ */
/* Types                                                                    */
/* ------------------------------------------------------------------------ */

/** Function return value. 0 means success, a negative value means failure. */
typedef enum {
    VP_OK           =  0,   /* success                                        */
    VP_ERR_ARG      = -1,   /* bad argument (NULL, out of range, unsupported type) */
    VP_ERR_TOO_BIG  = -2,   /* txbuf too small or line/body over the limit     */
    VP_ERR_BUSY     = -3,   /* previous transmission still running: not sent (drop) */
    VP_ERR_WRITE    = -4,   /* the write function reported a failure           */
    VP_ERR_FORMAT   = -5    /* a channel name etc. contains an unusable character */
} vp_status_t;

/** Value type (DTYPE field) */
typedef enum {
    VP_DT_INT16   = 0,
    VP_DT_UINT16  = 1,
    VP_DT_INT32   = 2,
    VP_DT_FLOAT32 = 3
} vp_dtype_t;

/** Frame kind (KIND field) */
typedef enum {
    VP_KIND_TIME  = 0,      /* time waveform */
    VP_KIND_MAG   = 1,      /* magnitude spectrum */
    VP_KIND_POWER = 2,      /* power spectrum */
    VP_KIND_OTHER = 3
} vp_kind_t;

/** Frame x-axis unit (XUNIT field) */
typedef enum {
    VP_XUNIT_INDEX = 0,
    VP_XUNIT_SEC   = 1,
    VP_XUNIT_HZ    = 2
} vp_xunit_t;

/**
 * Write function: sends len bytes starting at data out over the UART.
 * Returns 0 on success and a non-zero value on failure.
 * An implementation that uses DMA may only "start" the transmission and return at once.
 * In that case data (= txbuf of vp) must not change until the transmission ends, so a busy function is provided as well.
 */
typedef int (*vp_write_fn)(void *user, const uint8_t *data, size_t len);

/**
 * Busy check function (optional): returns a non-zero value while the previous transmission is still running.
 * Leave it NULL if only blocking transmission (HAL_UART_Transmit) is used.
 */
typedef int (*vp_busy_fn)(void *user);

/** Module state. Reading the members is free; write them only through the vp_*() functions. */
typedef struct {
    vp_write_fn  write;                 /* write function */
    vp_busy_fn   busy;                  /* busy check function (may be NULL) */
    void        *user;                  /* value passed to the two functions above */
    uint8_t     *txbuf;                 /* buffer in which lines/packets are built */
    size_t       txcap;                 /* size of txbuf [byte] */

    uint16_t     seq[VP_MAX_SRC];       /* next SEQ of each source */
    uint16_t     fid;                   /* next FID */

    /* Statistics */
    uint32_t     sent_packets;          /* number of lines/packets sent */
    uint32_t     sent_bytes;            /* number of bytes sent */
    uint32_t     dropped;               /* number not sent because a transmission was running (drops) */
    uint32_t     errors;                /* number of write function failures */
    uint32_t     nonfinite;             /* number of NaN/infinity values replaced by 0 */
    uint32_t     clipped;               /* number of values clipped because they were out of range */
} vp_t;

/* ------------------------------------------------------------------------ */
/* Initialization                                                          */
/* ------------------------------------------------------------------------ */

/**
 * @brief  Initialize the module.
 * @param  txbuf   buffer in which lines/packets are built. It must be larger than the largest line/packet to send.
 *                 (If only text is used, VP_TEXT_MAX_LINE + 2 bytes are enough.)
 * @param  write   write function (required)
 * @param  busy    busy check function (NULL for blocking transmission)
 * @param  user    value passed to write and busy
 */
void vp_init(vp_t *vp, uint8_t *txbuf, size_t txcap,
             vp_write_fn write, vp_busy_fn busy, void *user);

/* ------------------------------------------------------------------------ */
/* Text format (viewer M1 and later)                                        */
/* ------------------------------------------------------------------------ */

/**
 * @brief  Send the channel name line: "#names,ECG,PPG,AX\n"
 * @param  names  array of channel name strings. ASCII names are recommended.
 *                Use ASCII characters (0x20-0x7E) only; ',' is not allowed.
 *                Do not put leading or trailing spaces (the viewer strips them). Empty names are not allowed.
 * @param  nch    number of channels (1 - VP_MAX_CH)
 */
vp_status_t vp_text_names(vp_t *vp, const char *const *names, uint8_t nch);

/**
 * @brief  Send the sampling rate line: "#fs,500\n"
 * @param  fs_hz  sampling rate [Hz]. 1 - VP_FS_MAX_HZ (viewer limit of 1000 Hz)
 */
vp_status_t vp_text_fs(vp_t *vp, uint32_t fs_hz);

/**
 * @brief  Send the header (#names, then #fs). Call it right after connecting or at start-up.
 *         Both lines are built in txbuf and sent in one write. On failure nothing is sent.
 *         With DMA, a call right after another line returns VP_ERR_BUSY, so check that the
 *         previous transfer has ended (huart->gState == HAL_UART_STATE_READY) first.
 */
vp_status_t vp_text_header(vp_t *vp, const char *const *names, uint8_t nch, uint32_t fs_hz);

/**
 * @brief  Send one sample line. (nch channel values of the same instant)
 *         vp_text_sample_i32: "1234,2048,-12\n"
 *         vp_text_sample_i16: same as above; takes an int16_t array.
 *         vp_text_sample_f32: "0.512,-1.250\n"  rounded to `decimals` digits (0-6) after the decimal point.
 */
vp_status_t vp_text_sample_i32(vp_t *vp, const int32_t *v, uint8_t nch);
vp_status_t vp_text_sample_i16(vp_t *vp, const int16_t *v, uint8_t nch);
vp_status_t vp_text_sample_f32(vp_t *vp, const float *v, uint8_t nch, uint8_t decimals);

/**
 * @brief  Send a log line. It is shown in the viewer's log console.
 *         msg must use ASCII (0x20-0x7E) only. Other characters are replaced by '?'.
 *         If msg starts with a digit, '+', '-', '.', '#' or '@', "log: " is prepended.
 */
vp_status_t vp_text_log(vp_t *vp, const char *msg);

/**
 * @brief  Send a text frame line (interpreted by viewer M2 and later; M1 skips it):
 *         "@F,src,fid,kind,xunit,x0,dx,n,v0,v1,...\n"
 *         x0 and dx are sent with 6 decimals and the values with `decimals` digits.
 *         If a line exceeds VP_TEXT_MAX_LINE, VP_ERR_TOO_BIG is returned. (Use binary when there are more than a few dozen points.)
 */
vp_status_t vp_text_frame_f32(vp_t *vp, uint8_t src, uint16_t fid, vp_kind_t kind,
                              vp_xunit_t xunit, float x0, float dx,
                              const float *v, uint16_t n, uint8_t decimals);

/* ------------------------------------------------------------------------ */
/* Binary format (viewer M2 and later)                                      */
/* ------------------------------------------------------------------------ */

/**
 * @brief  Build and send one stream packet.
 * @param  src    source number (0 - VP_MAX_SRC-1). SEQ is incremented automatically for each source.
 * @param  nch    number of channels (1 - VP_MAX_CH)
 * @param  dtype  value type of the data array. data must be an array of this type.
 *                (int16_t, uint16_t, int32_t, float)
 * @param  ns     samples per channel (1 or more)
 * @param  fs     sampling rate [Hz]
 * @param  data   NS x NCH values, channels interleaved.
 *                data[i*nch + c] = i-th sample of channel c.
 */
vp_status_t vp_send_stream(vp_t *vp, uint8_t src, uint8_t nch, vp_dtype_t dtype,
                           uint16_t ns, float fs, const void *data);

/**
 * @brief  Return the next frame number (FID). Call it once for every frame.
 *         Send the time waveform and the spectrum made from the same frame with the same FID.
 *         FID is incremented even if the transmission is dropped, so the viewer counts a "lost frame".
 */
uint16_t vp_new_fid(vp_t *vp);

/**
 * @brief  Build and send one frame packet (one curve of one channel).
 * @param  fid    frame number returned by vp_new_fid()
 * @param  n      number of points (1 - VP_FRAME_MAX_N)
 * @param  x0,dx  x[i] = x0 + i*dx
 * @param  data   n values (an array of type dtype)
 */
vp_status_t vp_send_frame(vp_t *vp, uint8_t src, uint16_t fid, vp_kind_t kind,
                          vp_dtype_t dtype, vp_xunit_t xunit,
                          uint16_t n, float x0, float dx, const void *data);

/**
 * @brief  Only build the packet in buf and do not send it. (for unit tests and direct transmission)
 * @param  out_len  total length of the built packet [byte]
 */
vp_status_t vp_build_stream(uint8_t *buf, size_t cap, uint8_t src, uint8_t nch,
                            vp_dtype_t dtype, uint16_t seq, uint16_t ns, float fs,
                            const void *data, size_t *out_len);
vp_status_t vp_build_frame(uint8_t *buf, size_t cap, uint8_t src, uint16_t fid,
                           vp_kind_t kind, vp_dtype_t dtype, vp_xunit_t xunit,
                           uint16_t n, float x0, float dx,
                           const void *data, size_t *out_len);

/* ------------------------------------------------------------------------ */
/* CRC and number conversion (public: for unit tests and direct use)       */
/* ------------------------------------------------------------------------ */

/** CRC-16/CCITT-FALSE. Computed in one call. (initial value 0xFFFF) */
uint16_t vp_crc16(const uint8_t *data, size_t len);

/** CRC-16/CCITT-FALSE. Computed in several calls. Start with crc = 0xFFFF. */
uint16_t vp_crc16_update(uint16_t crc, const uint8_t *data, size_t len);

/** Write an unsigned integer as a decimal string. Returns the number of characters written. dst must have at least 11 bytes. No NUL is appended. */
size_t vp_fmt_u32(char *dst, uint32_t v);

/** Write a signed integer as a decimal string. dst must have at least 12 bytes. No NUL is appended. */
size_t vp_fmt_i32(char *dst, int32_t v);

/**
 * Write a float as a decimal string with `decimals` digits (0-6) after the decimal point. No NUL is appended.
 * dst must have at least 20 bytes. No sign is written when the rounded result is 0 (avoids "-0.00").
 * @param anomaly  if not NULL, receives the kind of abnormal value:
 *                 0 = normal, 1 = NaN or infinity (replaced by 0), 2 = 1e9 or more (clipped to +-999999999)
 */
size_t vp_fmt_f32(char *dst, float v, uint8_t decimals, int *anomaly);

#ifdef __cplusplus
}
#endif

#endif /* VIEWER_PROTO_H */
