/**
 ******************************************************************************
 * @file    viewer_proto.c
 * @brief   Transmit protocol module for the STM32 Serial Data Viewer (implementation)
 * @author  JeongWhan Lee (KKU-BME)
 * @note    See the header comment of viewer_proto.h for the protocol description and usage.
 *          This file does not depend on any hardware. (standard C99, <stdint.h>, <stddef.h>, <string.h>)
 ******************************************************************************
 */

#include "viewer_proto.h"
#include <string.h>

/* ========================================================================== */
/* CRC-16/CCITT-FALSE (polynomial 0x1021, init 0xFFFF, no reflection, no XOR)  */
/* ========================================================================== */

/* Byte-wise lookup table (256 x 2 bytes = 512 bytes, kept in flash) */
static const uint16_t s_crc_tab[256] = {
    0x0000, 0x1021, 0x2042, 0x3063, 0x4084, 0x50A5, 0x60C6, 0x70E7,
    0x8108, 0x9129, 0xA14A, 0xB16B, 0xC18C, 0xD1AD, 0xE1CE, 0xF1EF,
    0x1231, 0x0210, 0x3273, 0x2252, 0x52B5, 0x4294, 0x72F7, 0x62D6,
    0x9339, 0x8318, 0xB37B, 0xA35A, 0xD3BD, 0xC39C, 0xF3FF, 0xE3DE,
    0x2462, 0x3443, 0x0420, 0x1401, 0x64E6, 0x74C7, 0x44A4, 0x5485,
    0xA56A, 0xB54B, 0x8528, 0x9509, 0xE5EE, 0xF5CF, 0xC5AC, 0xD58D,
    0x3653, 0x2672, 0x1611, 0x0630, 0x76D7, 0x66F6, 0x5695, 0x46B4,
    0xB75B, 0xA77A, 0x9719, 0x8738, 0xF7DF, 0xE7FE, 0xD79D, 0xC7BC,
    0x48C4, 0x58E5, 0x6886, 0x78A7, 0x0840, 0x1861, 0x2802, 0x3823,
    0xC9CC, 0xD9ED, 0xE98E, 0xF9AF, 0x8948, 0x9969, 0xA90A, 0xB92B,
    0x5AF5, 0x4AD4, 0x7AB7, 0x6A96, 0x1A71, 0x0A50, 0x3A33, 0x2A12,
    0xDBFD, 0xCBDC, 0xFBBF, 0xEB9E, 0x9B79, 0x8B58, 0xBB3B, 0xAB1A,
    0x6CA6, 0x7C87, 0x4CE4, 0x5CC5, 0x2C22, 0x3C03, 0x0C60, 0x1C41,
    0xEDAE, 0xFD8F, 0xCDEC, 0xDDCD, 0xAD2A, 0xBD0B, 0x8D68, 0x9D49,
    0x7E97, 0x6EB6, 0x5ED5, 0x4EF4, 0x3E13, 0x2E32, 0x1E51, 0x0E70,
    0xFF9F, 0xEFBE, 0xDFDD, 0xCFFC, 0xBF1B, 0xAF3A, 0x9F59, 0x8F78,
    0x9188, 0x81A9, 0xB1CA, 0xA1EB, 0xD10C, 0xC12D, 0xF14E, 0xE16F,
    0x1080, 0x00A1, 0x30C2, 0x20E3, 0x5004, 0x4025, 0x7046, 0x6067,
    0x83B9, 0x9398, 0xA3FB, 0xB3DA, 0xC33D, 0xD31C, 0xE37F, 0xF35E,
    0x02B1, 0x1290, 0x22F3, 0x32D2, 0x4235, 0x5214, 0x6277, 0x7256,
    0xB5EA, 0xA5CB, 0x95A8, 0x8589, 0xF56E, 0xE54F, 0xD52C, 0xC50D,
    0x34E2, 0x24C3, 0x14A0, 0x0481, 0x7466, 0x6447, 0x5424, 0x4405,
    0xA7DB, 0xB7FA, 0x8799, 0x97B8, 0xE75F, 0xF77E, 0xC71D, 0xD73C,
    0x26D3, 0x36F2, 0x0691, 0x16B0, 0x6657, 0x7676, 0x4615, 0x5634,
    0xD94C, 0xC96D, 0xF90E, 0xE92F, 0x99C8, 0x89E9, 0xB98A, 0xA9AB,
    0x5844, 0x4865, 0x7806, 0x6827, 0x18C0, 0x08E1, 0x3882, 0x28A3,
    0xCB7D, 0xDB5C, 0xEB3F, 0xFB1E, 0x8BF9, 0x9BD8, 0xABBB, 0xBB9A,
    0x4A75, 0x5A54, 0x6A37, 0x7A16, 0x0AF1, 0x1AD0, 0x2AB3, 0x3A92,
    0xFD2E, 0xED0F, 0xDD6C, 0xCD4D, 0xBDAA, 0xAD8B, 0x9DE8, 0x8DC9,
    0x7C26, 0x6C07, 0x5C64, 0x4C45, 0x3CA2, 0x2C83, 0x1CE0, 0x0CC1,
    0xEF1F, 0xFF3E, 0xCF5D, 0xDF7C, 0xAF9B, 0xBFBA, 0x8FD9, 0x9FF8,
    0x6E17, 0x7E36, 0x4E55, 0x5E74, 0x2E93, 0x3EB2, 0x0ED1, 0x1EF0,
};

uint16_t vp_crc16_update(uint16_t crc, const uint8_t *data, size_t len)
{
    while (len--) {
        crc = (uint16_t)((crc << 8) ^ s_crc_tab[(uint8_t)((crc >> 8) ^ *data++)]);
    }
    return crc;
}

uint16_t vp_crc16(const uint8_t *data, size_t len)
{
    return vp_crc16_update(0xFFFFu, data, len);
}

/* ========================================================================== */
/* Little-endian write helpers: produce the same byte sequence regardless of CPU byte order */
/* ========================================================================== */

static void put_u16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)(v >> 8);
}

static void put_u32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
    p[2] = (uint8_t)((v >> 16) & 0xFFu);
    p[3] = (uint8_t)(v >> 24);
}

static void put_f32(uint8_t *p, float v)
{
    uint32_t u;
    memcpy(&u, &v, sizeof u);          /* bit pattern of an IEEE-754 float32 */
    put_u32(p, u);
}

/* Read count values from the data array (type dtype) and write them to dst in little endian.
 * Values are read with memcpy, so the alignment of data does not matter. */
static void put_values(uint8_t *dst, const void *data, size_t count, vp_dtype_t dtype)
{
    const uint8_t *s = (const uint8_t *)data;
    size_t i;
    switch (dtype) {
    case VP_DT_INT16: {
        for (i = 0; i < count; i++) {
            int16_t x; memcpy(&x, s + 2u * i, 2u);
            put_u16(dst + 2u * i, (uint16_t)x);
        }
        break;
    }
    case VP_DT_UINT16: {
        for (i = 0; i < count; i++) {
            uint16_t x; memcpy(&x, s + 2u * i, 2u);
            put_u16(dst + 2u * i, x);
        }
        break;
    }
    case VP_DT_INT32: {
        for (i = 0; i < count; i++) {
            int32_t x; memcpy(&x, s + 4u * i, 4u);
            put_u32(dst + 4u * i, (uint32_t)x);
        }
        break;
    }
    default: {                          /* VP_DT_FLOAT32 */
        for (i = 0; i < count; i++) {
            float x; memcpy(&x, s + 4u * i, 4u);
            put_f32(dst + 4u * i, x);
        }
        break;
    }
    }
}

/* Write the packet header (SYNC, VER, TYPE, LEN). */
static void put_header(uint8_t *buf, uint8_t type, uint16_t body_len)
{
    buf[0] = (uint8_t)VP_SYNC0;
    buf[1] = (uint8_t)VP_SYNC1;
    buf[2] = (uint8_t)VP_PROTO_VER;
    buf[3] = type;
    put_u16(buf + 4, body_len);
}

/* Write the packet trailer (CRC16). The CRC covers VER (offset 2) through the end of BODY. */
static void put_crc(uint8_t *buf, uint16_t body_len)
{
    uint16_t crc = vp_crc16(buf + 2, 4u + (size_t)body_len);   /* VER, TYPE, LEN(2), BODY */
    put_u16(buf + VP_HEADER_SIZE + body_len, crc);
}

static int dtype_ok(vp_dtype_t dt)
{
    return (int)dt >= (int)VP_DT_INT16 && (int)dt <= (int)VP_DT_FLOAT32;
}

/* ========================================================================== */
/* Building binary packets                                                    */
/* ========================================================================== */

vp_status_t vp_build_stream(uint8_t *buf, size_t cap, uint8_t src, uint8_t nch,
                            vp_dtype_t dtype, uint16_t seq, uint16_t ns, float fs,
                            const void *data, size_t *out_len)
{
    size_t sz, cnt, body, total;

    if (buf == NULL || data == NULL || out_len == NULL) return VP_ERR_ARG;
    *out_len = 0;
    if (src >= VP_MAX_SRC || nch < 1u || nch > VP_MAX_CH || ns < 1u || !dtype_ok(dtype)) return VP_ERR_ARG;

    sz   = VP_DTYPE_SIZE((unsigned)dtype);
    cnt  = (size_t)nch * (size_t)ns;
    body = VP_STREAM_BODY_HDR + cnt * sz;
    if (body > VP_BODY_MAX) return VP_ERR_TOO_BIG;
    total = VP_HEADER_SIZE + body + VP_CRC_SIZE;
    if (total > cap) return VP_ERR_TOO_BIG;

    put_header(buf, (uint8_t)VP_TYPE_STREAM, (uint16_t)body);
    buf[6]  = src;                          /* SRC   */
    buf[7]  = nch;                          /* NCH   */
    buf[8]  = (uint8_t)dtype;               /* DTYPE */
    buf[9]  = 0u;                           /* RSV   */
    put_u16(buf + 10, seq);                 /* SEQ   */
    put_u16(buf + 12, ns);                  /* NS    */
    put_f32(buf + 14, fs);                  /* FS    */
    put_values(buf + 18, data, cnt, dtype); /* DATA  */
    put_crc(buf, (uint16_t)body);

    *out_len = total;
    return VP_OK;
}

vp_status_t vp_build_frame(uint8_t *buf, size_t cap, uint8_t src, uint16_t fid,
                           vp_kind_t kind, vp_dtype_t dtype, vp_xunit_t xunit,
                           uint16_t n, float x0, float dx,
                           const void *data, size_t *out_len)
{
    size_t sz, body, total;

    if (buf == NULL || data == NULL || out_len == NULL) return VP_ERR_ARG;
    *out_len = 0;
    if (src >= VP_MAX_SRC || n < 1u || !dtype_ok(dtype)) return VP_ERR_ARG;
    if ((int)kind < (int)VP_KIND_TIME || (int)kind > (int)VP_KIND_OTHER) return VP_ERR_ARG;
    if ((int)xunit < (int)VP_XUNIT_INDEX || (int)xunit > (int)VP_XUNIT_HZ) return VP_ERR_ARG;
    if (n > VP_FRAME_MAX_N) return VP_ERR_TOO_BIG;

    sz   = VP_DTYPE_SIZE((unsigned)dtype);
    body = VP_FRAME_BODY_HDR + (size_t)n * sz;
    if (body > VP_BODY_MAX) return VP_ERR_TOO_BIG;
    total = VP_HEADER_SIZE + body + VP_CRC_SIZE;
    if (total > cap) return VP_ERR_TOO_BIG;

    put_header(buf, (uint8_t)VP_TYPE_FRAME, (uint16_t)body);
    buf[6]  = src;                          /* SRC   */
    put_u16(buf + 7, fid);                  /* FID   */
    buf[9]  = (uint8_t)kind;                /* KIND  */
    buf[10] = (uint8_t)dtype;               /* DTYPE */
    buf[11] = (uint8_t)xunit;               /* XUNIT */
    put_u16(buf + 12, n);                   /* N     */
    put_f32(buf + 14, x0);                  /* X0    */
    put_f32(buf + 18, dx);                  /* DX    */
    put_values(buf + 22, data, n, dtype);   /* DATA  */
    put_crc(buf, (uint16_t)body);

    *out_len = total;
    return VP_OK;
}

/* ========================================================================== */
/* Initialization and common transmit part                                    */
/* ========================================================================== */

void vp_init(vp_t *vp, uint8_t *txbuf, size_t txcap,
             vp_write_fn write, vp_busy_fn busy, void *user)
{
    if (vp == NULL) return;
    memset(vp, 0, sizeof *vp);
    vp->write = write;
    vp->busy  = busy;
    vp->user  = user;
    vp->txbuf = txbuf;
    vp->txcap = txcap;
}

/* Check before sending: initialization state and busy state. A busy state is counted as a drop. */
static vp_status_t pre_send(vp_t *vp)
{
    if (vp == NULL || vp->write == NULL || vp->txbuf == NULL) return VP_ERR_ARG;
    if (vp->busy != NULL && vp->busy(vp->user) != 0) {
        vp->dropped++;
        return VP_ERR_BUSY;
    }
    return VP_OK;
}

/* Send the first len bytes of txbuf with the write function. */
static vp_status_t do_send(vp_t *vp, size_t len)
{
    if (vp->write(vp->user, vp->txbuf, len) != 0) {
        vp->errors++;
        return VP_ERR_WRITE;
    }
    vp->sent_packets++;
    vp->sent_bytes += (uint32_t)len;
    return VP_OK;
}

/* ========================================================================== */
/* Binary transmission                                                        */
/* ========================================================================== */

vp_status_t vp_send_stream(vp_t *vp, uint8_t src, uint8_t nch, vp_dtype_t dtype,
                           uint16_t ns, float fs, const void *data)
{
    vp_status_t st;
    size_t len;
    uint16_t seq;

    if (vp == NULL || src >= VP_MAX_SRC) return VP_ERR_ARG;
    seq = vp->seq[src];

    st = pre_send(vp);
    if (st == VP_ERR_BUSY) {            /* drop: still increment SEQ so that the viewer can notice the missing packet */
        vp->seq[src] = (uint16_t)(seq + 1u);
        return st;
    }
    if (st != VP_OK) return st;

    st = vp_build_stream(vp->txbuf, vp->txcap, src, nch, dtype, seq, ns, fs, data, &len);
    if (st != VP_OK) return st;         /* a packet that could not be built does not consume a SEQ */

    vp->seq[src] = (uint16_t)(seq + 1u);
    return do_send(vp, len);
}

uint16_t vp_new_fid(vp_t *vp)
{
    uint16_t id;
    if (vp == NULL) return 0u;
    id = vp->fid;
    vp->fid = (uint16_t)(id + 1u);
    return id;
}

vp_status_t vp_send_frame(vp_t *vp, uint8_t src, uint16_t fid, vp_kind_t kind,
                          vp_dtype_t dtype, vp_xunit_t xunit,
                          uint16_t n, float x0, float dx, const void *data)
{
    vp_status_t st;
    size_t len;

    st = pre_send(vp);
    if (st != VP_OK) return st;

    st = vp_build_frame(vp->txbuf, vp->txcap, src, fid, kind, dtype, xunit, n, x0, dx, data, &len);
    if (st != VP_OK) return st;
    return do_send(vp, len);
}

/* ========================================================================== */
/* Number -> decimal string (printf is not used)                              */
/* ========================================================================== */

size_t vp_fmt_u32(char *dst, uint32_t v)
{
    char tmp[10];
    size_t n = 0, i;
    do {
        tmp[n++] = (char)('0' + (v % 10u));
        v /= 10u;
    } while (v != 0u);
    for (i = 0; i < n; i++) dst[i] = tmp[n - 1u - i];
    return n;
}

size_t vp_fmt_i32(char *dst, int32_t v)
{
    size_t n = 0;
    uint32_t u;
    if (v < 0) {
        dst[n++] = '-';
        u = 0u - (uint32_t)v;           /* safe even for INT32_MIN */
    } else {
        u = (uint32_t)v;
    }
    return n + vp_fmt_u32(dst + n, u);
}

size_t vp_fmt_f32(char *dst, float v, uint8_t decimals, int *anomaly)
{
    static const uint32_t p10[7] = { 1u, 10u, 100u, 1000u, 10000u, 100000u, 1000000u };
    size_t n = 0;
    uint32_t ip, fp, scale;
    float a;
    int neg, flag = 0;

    if (decimals > 6u) decimals = 6u;
    scale = p10[decimals];

    if (v != v || v > 3.4e38f || v < -3.4e38f) {     /* NaN or infinity */
        v = 0.0f;
        flag = 1;
    }
    neg = (v < 0.0f);
    a = neg ? -v : v;

    if (a >= 1.0e9f) {                               /* clip when out of range */
        ip = 999999999u;
        fp = 0u;
        flag = 2;
    } else {
        ip = (uint32_t)a;
        fp = (uint32_t)((a - (float)ip) * (float)scale + 0.5f);   /* rounding */
        if (fp >= scale) { ip += 1u; fp -= scale; }  /* carry for 0.999.. -> 1.000 */
    }
    if (ip == 0u && fp == 0u) neg = 0;               /* avoid "-0.00" */

    if (anomaly != NULL) *anomaly = flag;

    if (neg) dst[n++] = '-';
    n += vp_fmt_u32(dst + n, ip);
    if (decimals > 0u) {
        uint8_t d;
        dst[n++] = '.';
        for (d = 0; d < decimals; d++) {             /* zero-pad to exactly `decimals` digits */
            scale /= 10u;
            dst[n++] = (char)('0' + (fp / scale) % 10u);
        }
    }
    return n;
}

/* ========================================================================== */
/* Building and sending text lines                                           */
/* ========================================================================== */

/* Small helper that appends to a line in txbuf. Sets overflow when the limit is exceeded. */
typedef struct {
    uint8_t *p;        /* txbuf                     */
    size_t   len;      /* length written so far       */
    size_t   limit;    /* maximum writable length     */
    int      overflow;
} line_t;

static void line_init(line_t *L, vp_t *vp)
{
    size_t lim = VP_TEXT_MAX_LINE;
    if (vp->txcap < lim + 1u) lim = (vp->txcap > 1u) ? (vp->txcap - 1u) : 0u;   /* the last byte is reserved for '\n' */
    L->p = vp->txbuf; L->len = 0; L->limit = lim; L->overflow = 0;
}

static void line_put(line_t *L, const char *s, size_t n)
{
    if (L->len + n > L->limit) { L->overflow = 1; return; }
    memcpy(L->p + L->len, s, n);
    L->len += n;
}

static void line_putc(line_t *L, char c) { line_put(L, &c, 1u); }

static void line_puts(line_t *L, const char *s) { line_put(L, s, strlen(s)); }

static void line_put_u32(line_t *L, uint32_t v)
{
    char t[12]; size_t n = vp_fmt_u32(t, v); line_put(L, t, n);
}

static void line_put_i32(line_t *L, int32_t v)
{
    char t[12]; size_t n = vp_fmt_i32(t, v); line_put(L, t, n);
}

static void line_put_f32(line_t *L, vp_t *vp, float v, uint8_t decimals)
{
    char t[24]; int an = 0; size_t n = vp_fmt_f32(t, v, decimals, &an);
    if (an == 1) vp->nonfinite++;
    else if (an == 2) vp->clipped++;
    line_put(L, t, n);
}

/* Append '\n' to the end of the line and send it. */
static vp_status_t line_send(vp_t *vp, line_t *L)
{
    if (L->overflow) return VP_ERR_TOO_BIG;
    L->p[L->len++] = (uint8_t)'\n';
    return do_send(vp, L->len);
}

/* Common check when building a comma-separated numeric line */
static vp_status_t text_sample_check(vp_t *vp, const void *v, uint8_t nch)
{
    if (vp == NULL || v == NULL || nch < 1u || nch > VP_MAX_CH) return VP_ERR_ARG;
    return pre_send(vp);
}

/* Check the channel names. */
static vp_status_t names_check(const char *const *names, uint8_t nch)
{
    uint8_t i;
    const char *s;
    size_t k, slen;

    /* Name check: ASCII 0x20-0x7E only, no ',', no leading/trailing space, no empty name */
    for (i = 0; i < nch; i++) {
        s = names[i];
        if (s == NULL) return VP_ERR_ARG;
        slen = strlen(s);
        if (slen == 0u || s[0] == ' ' || s[slen - 1u] == ' ') return VP_ERR_FORMAT;
        for (k = 0; k < slen; k++) {
            unsigned char c = (unsigned char)s[k];
            if (c < 0x20u || c > 0x7Eu || c == (unsigned char)',') return VP_ERR_FORMAT;
        }
    }
    return VP_OK;
}

/* Write the "#names,..." line (without "\n"). */
static void line_put_names(line_t *L, const char *const *names, uint8_t nch)
{
    uint8_t i;
    line_puts(L, "#names");
    for (i = 0; i < nch; i++) { line_putc(L, ','); line_puts(L, names[i]); }
}

vp_status_t vp_text_names(vp_t *vp, const char *const *names, uint8_t nch)
{
    vp_status_t st;
    line_t L;

    if (vp == NULL || names == NULL || nch < 1u || nch > VP_MAX_CH) return VP_ERR_ARG;
    st = names_check(names, nch);
    if (st != VP_OK) return st;

    st = pre_send(vp);
    if (st != VP_OK) return st;

    line_init(&L, vp);
    line_put_names(&L, names, nch);
    return line_send(vp, &L);
}

vp_status_t vp_text_fs(vp_t *vp, uint32_t fs_hz)
{
    vp_status_t st;
    line_t L;

    if (vp == NULL || fs_hz < 1u || fs_hz > VP_FS_MAX_HZ) return VP_ERR_ARG;
    st = pre_send(vp);
    if (st != VP_OK) return st;

    line_init(&L, vp);
    line_puts(&L, "#fs,");
    line_put_u32(&L, fs_hz);
    return line_send(vp, &L);
}

vp_status_t vp_text_header(vp_t *vp, const char *const *names, uint8_t nch, uint32_t fs_hz)
{
    vp_status_t st;
    line_t L;

    if (vp == NULL || names == NULL || nch < 1u || nch > VP_MAX_CH) return VP_ERR_ARG;
    if (fs_hz < 1u || fs_hz > VP_FS_MAX_HZ) return VP_ERR_ARG;
    st = names_check(names, nch);
    if (st != VP_OK) return st;

    st = pre_send(vp);
    if (st != VP_OK) return st;

    /* Send both lines in one write. If they were written separately, DMA transmission
     * would still be busy with the first line and drop the second with VP_ERR_BUSY. */
    line_init(&L, vp);
    line_put_names(&L, names, nch);
    /* VP_TEXT_MAX_LINE is a per-line limit, so the second line may use the rest of txbuf. */
    L.limit = (vp->txcap > 1u) ? (vp->txcap - 1u) : 0u;
    line_putc(&L, '\n');
    line_puts(&L, "#fs,");
    line_put_u32(&L, fs_hz);
    return line_send(vp, &L);
}

vp_status_t vp_text_sample_i32(vp_t *vp, const int32_t *v, uint8_t nch)
{
    vp_status_t st = text_sample_check(vp, v, nch);
    line_t L;
    uint8_t i;
    if (st != VP_OK) return st;

    line_init(&L, vp);
    for (i = 0; i < nch; i++) {
        if (i) line_putc(&L, ',');
        line_put_i32(&L, v[i]);
    }
    return line_send(vp, &L);
}

vp_status_t vp_text_sample_i16(vp_t *vp, const int16_t *v, uint8_t nch)
{
    vp_status_t st = text_sample_check(vp, v, nch);
    line_t L;
    uint8_t i;
    if (st != VP_OK) return st;

    line_init(&L, vp);
    for (i = 0; i < nch; i++) {
        if (i) line_putc(&L, ',');
        line_put_i32(&L, (int32_t)v[i]);
    }
    return line_send(vp, &L);
}

vp_status_t vp_text_sample_f32(vp_t *vp, const float *v, uint8_t nch, uint8_t decimals)
{
    vp_status_t st = text_sample_check(vp, v, nch);
    line_t L;
    uint8_t i;
    if (st != VP_OK) return st;

    line_init(&L, vp);
    for (i = 0; i < nch; i++) {
        if (i) line_putc(&L, ',');
        line_put_f32(&L, vp, v[i], decimals);
    }
    return line_send(vp, &L);
}

vp_status_t vp_text_log(vp_t *vp, const char *msg)
{
    vp_status_t st;
    line_t L;
    size_t k;
    char c;

    if (vp == NULL || msg == NULL) return VP_ERR_ARG;
    st = pre_send(vp);
    if (st != VP_OK) return st;

    line_init(&L, vp);
    c = msg[0];
    if ((c >= '0' && c <= '9') || c == '+' || c == '-' || c == '.' || c == '#' || c == '@') {
        line_puts(&L, "log: ");          /* prevent the line from being mistaken for a sample or meta line */
    }
    for (k = 0; msg[k] != '\0'; k++) {
        unsigned char u = (unsigned char)msg[k];
        line_putc(&L, (u >= 0x20u && u <= 0x7Eu) ? (char)u : '?');
    }
    if (L.len == 0u) line_puts(&L, "log");   /* the viewer ignores empty lines, so send one word */
    return line_send(vp, &L);
}

vp_status_t vp_text_frame_f32(vp_t *vp, uint8_t src, uint16_t fid, vp_kind_t kind,
                              vp_xunit_t xunit, float x0, float dx,
                              const float *v, uint16_t n, uint8_t decimals)
{
    vp_status_t st;
    line_t L;
    uint16_t i;

    if (vp == NULL || v == NULL || src >= VP_MAX_SRC || n < 1u || n > VP_FRAME_MAX_N) return VP_ERR_ARG;
    if ((int)kind < (int)VP_KIND_TIME || (int)kind > (int)VP_KIND_OTHER) return VP_ERR_ARG;
    if ((int)xunit < (int)VP_XUNIT_INDEX || (int)xunit > (int)VP_XUNIT_HZ) return VP_ERR_ARG;
    st = pre_send(vp);
    if (st != VP_OK) return st;

    line_init(&L, vp);
    line_puts(&L, "@F,");
    line_put_u32(&L, src);              line_putc(&L, ',');
    line_put_u32(&L, fid);              line_putc(&L, ',');
    line_put_u32(&L, (uint32_t)kind);   line_putc(&L, ',');
    line_put_u32(&L, (uint32_t)xunit);  line_putc(&L, ',');
    line_put_f32(&L, vp, x0, 6u);       line_putc(&L, ',');
    line_put_f32(&L, vp, dx, 6u);       line_putc(&L, ',');
    line_put_u32(&L, n);
    for (i = 0; i < n; i++) {
        line_putc(&L, ',');
        line_put_f32(&L, vp, v[i], decimals);
        if (L.overflow) break;          /* stop building once the limit is exceeded */
    }
    return line_send(vp, &L);
}
