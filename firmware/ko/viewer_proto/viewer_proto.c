/**
 ******************************************************************************
 * @file    viewer_proto.c
 * @brief   STM32 시리얼 데이터 뷰어 전송 프로토콜 모듈 (구현)
 * @author  JeongWhan Lee (KKU-BME)
 * @note    프로토콜 설명과 사용법은 viewer_proto.h의 머리말을 본다.
 *          이 파일은 하드웨어에 의존하지 않는다. (표준 C99, <stdint.h>, <stddef.h>, <string.h>)
 ******************************************************************************
 */

#include "viewer_proto.h"
#include <string.h>

/* ========================================================================== */
/* CRC-16/CCITT-FALSE (다항식 0x1021, 초기값 0xFFFF, 반전 없음, XOR 없음)     */
/* ========================================================================== */

/* 바이트 단위 계산표 (256 x 2 byte = 512 byte, 플래시에 둔다) */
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
/* 리틀 엔디언 쓰기 도우미: CPU의 바이트 순서와 무관하게 같은 바이트열을 만든다   */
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
    memcpy(&u, &v, sizeof u);          /* IEEE-754 float32의 비트 패턴 */
    put_u32(p, u);
}

/* data 배열(dtype 형식)에서 count개 값을 읽어 리틀 엔디언으로 dst에 쓴다.
 * memcpy로 읽으므로 data의 정렬 상태와 무관하다. */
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

/* 패킷 머리(SYNC, VER, TYPE, LEN)를 쓴다. */
static void put_header(uint8_t *buf, uint8_t type, uint16_t body_len)
{
    buf[0] = (uint8_t)VP_SYNC0;
    buf[1] = (uint8_t)VP_SYNC1;
    buf[2] = (uint8_t)VP_PROTO_VER;
    buf[3] = type;
    put_u16(buf + 4, body_len);
}

/* 패킷 꼬리(CRC16)를 쓴다. CRC는 VER(오프셋 2)부터 BODY 끝까지이다. */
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
/* 바이너리 패킷 만들기                                                       */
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
/* 초기화와 전송 공통부                                                       */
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

/* 보내기 전 점검: 초기화 상태와 전송 중 여부. 전송 중이면 누락으로 센다. */
static vp_status_t pre_send(vp_t *vp)
{
    if (vp == NULL || vp->write == NULL || vp->txbuf == NULL) return VP_ERR_ARG;
    if (vp->busy != NULL && vp->busy(vp->user) != 0) {
        vp->dropped++;
        return VP_ERR_BUSY;
    }
    return VP_OK;
}

/* txbuf의 앞 len바이트를 쓰기 함수로 보낸다. */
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
/* 바이너리 전송                                                              */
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
    if (st == VP_ERR_BUSY) {            /* 누락: SEQ는 올려서 뷰어가 빠진 패킷을 알게 한다 */
        vp->seq[src] = (uint16_t)(seq + 1u);
        return st;
    }
    if (st != VP_OK) return st;

    st = vp_build_stream(vp->txbuf, vp->txcap, src, nch, dtype, seq, ns, fs, data, &len);
    if (st != VP_OK) return st;         /* 만들지 못한 패킷은 SEQ를 올리지 않는다 */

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
/* 숫자 -> 10진 문자열 (printf를 쓰지 않는다)                                 */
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
        u = 0u - (uint32_t)v;           /* INT32_MIN도 안전하다 */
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

    if (v != v || v > 3.4e38f || v < -3.4e38f) {     /* NaN 또는 무한대 */
        v = 0.0f;
        flag = 1;
    }
    neg = (v < 0.0f);
    a = neg ? -v : v;

    if (a >= 1.0e9f) {                               /* 범위를 넘으면 줄인다 */
        ip = 999999999u;
        fp = 0u;
        flag = 2;
    } else {
        ip = (uint32_t)a;
        fp = (uint32_t)((a - (float)ip) * (float)scale + 0.5f);   /* 반올림 */
        if (fp >= scale) { ip += 1u; fp -= scale; }  /* 0.999.. -> 1.000 올림 처리 */
    }
    if (ip == 0u && fp == 0u) neg = 0;               /* "-0.00" 방지 */

    if (anomaly != NULL) *anomaly = flag;

    if (neg) dst[n++] = '-';
    n += vp_fmt_u32(dst + n, ip);
    if (decimals > 0u) {
        uint8_t d;
        dst[n++] = '.';
        for (d = 0; d < decimals; d++) {             /* 앞자리 0을 채워 decimals자리로 쓴다 */
            scale /= 10u;
            dst[n++] = (char)('0' + (fp / scale) % 10u);
        }
    }
    return n;
}

/* ========================================================================== */
/* 텍스트 줄 만들기와 전송                                                    */
/* ========================================================================== */

/* txbuf에 줄을 이어 쓰는 작은 도구. 한계를 넘으면 overflow를 세운다. */
typedef struct {
    uint8_t *p;        /* txbuf                     */
    size_t   len;      /* 지금까지 쓴 길이           */
    size_t   limit;    /* 쓸 수 있는 최대 길이       */
    int      overflow;
} line_t;

static void line_init(line_t *L, vp_t *vp)
{
    size_t lim = VP_TEXT_MAX_LINE;
    if (vp->txcap < lim + 1u) lim = (vp->txcap > 1u) ? (vp->txcap - 1u) : 0u;   /* 마지막 1바이트는 '\n' 자리 */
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

/* 줄 끝에 '\n'을 붙여 보낸다. */
static vp_status_t line_send(vp_t *vp, line_t *L)
{
    if (L->overflow) return VP_ERR_TOO_BIG;
    L->p[L->len++] = (uint8_t)'\n';
    return do_send(vp, L->len);
}

/* 쉼표로 구분하는 숫자 줄을 만들 때의 공통 점검 */
static vp_status_t text_sample_check(vp_t *vp, const void *v, uint8_t nch)
{
    if (vp == NULL || v == NULL || nch < 1u || nch > VP_MAX_CH) return VP_ERR_ARG;
    return pre_send(vp);
}

/* 채널 이름 점검 */
static vp_status_t names_check(const char *const *names, uint8_t nch)
{
    uint8_t i;
    const char *s;
    size_t k, slen;

    /* 이름 점검: ASCII 0x20~0x7E, ',' 금지, 앞뒤 공백 금지, 빈 이름 금지 */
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

/* "#names,..." 줄의 내용을 쓴다. ("\n" 제외) */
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

    /* 두 줄을 한 번에 보낸다. 나누어 보내면 DMA 전송에서는 첫 줄이 나가는 동안
     * 둘째 줄이 VP_ERR_BUSY로 버려진다. */
    line_init(&L, vp);
    line_put_names(&L, names, nch);
    /* VP_TEXT_MAX_LINE은 줄마다의 한계이므로, 둘째 줄은 txbuf 안에서 이어 쓴다. */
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
        line_puts(&L, "log: ");          /* 샘플이나 메타 줄로 오인되지 않게 한다 */
    }
    for (k = 0; msg[k] != '\0'; k++) {
        unsigned char u = (unsigned char)msg[k];
        line_putc(&L, (u >= 0x20u && u <= 0x7Eu) ? (char)u : '?');
    }
    if (L.len == 0u) line_puts(&L, "log");   /* 빈 줄은 뷰어가 무시하므로 한 단어를 보낸다 */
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
        if (L.overflow) break;          /* 한계를 넘으면 더 만들지 않는다 */
    }
    return line_send(vp, &L);
}
