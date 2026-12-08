/**
 * @file    viewer_proto_test.c
 * @brief   Self-test for a PC (gcc). Checks viewer_proto.c without an STM32.
 * @author  JeongWhan Lee (KKU-BME)
 * @build   gcc -std=c99 -Wall -Wextra -Wpedantic -fsanitize=address,undefined \
 *              viewer_proto.c viewer_proto_test.c -o vp_test && ./vp_test [dump_prefix]
 *          If dump_prefix is given, <prefix>_text.txt, <prefix>_stream.bin and <prefix>_frame.bin are written.
 */
#include "viewer_proto.h"
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <stdlib.h>

static int g_fail, g_total;
#define CHECK(c) do { g_total++; if (!(c)) { g_fail++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

/* Fake UART: collects the bytes sent. g_busy imitates the transmitting state. */
static uint8_t g_cap[8192];
static size_t  g_caplen;
static int     g_busy;

static int fake_write(void *u, const uint8_t *d, size_t n)
{
    (void)u;
    if (g_caplen + n > sizeof g_cap) return -1;
    memcpy(g_cap + g_caplen, d, n);
    g_caplen += n;
    return 0;
}
static int fake_busy(void *u) { (void)u; return g_busy; }
static int fake_write_dma(void *u, const uint8_t *d, size_t n) { g_busy = 1; return fake_write(u, d, n); }

static void write_file(const char *path, const uint8_t *d, size_t n)
{
    FILE *f = fopen(path, "wb");
    if (f) { fwrite(d, 1, n, f); fclose(f); }
}

int main(int argc, char **argv)
{
    static uint8_t txbuf[1100];
    vp_t vp;
    char tmp[32];
    int an;

    /* 1) CRC standard check value */
    CHECK(vp_crc16((const uint8_t *)"123456789", 9) == 0x29B1u);

    /* 2) Number conversion */
    CHECK(vp_fmt_u32(tmp, 0) == 1 && tmp[0] == '0');
    CHECK(vp_fmt_i32(tmp, -2147483647 - 1) == 11 && memcmp(tmp, "-2147483648", 11) == 0);
    { size_t n = vp_fmt_f32(tmp, 3.14159f, 2, &an); CHECK(n == 4 && memcmp(tmp, "3.14", 4) == 0 && an == 0); }
    { size_t n = vp_fmt_f32(tmp, -0.001f, 2, &an); CHECK(n == 4 && memcmp(tmp, "0.00", 4) == 0); }   /* avoid -0.00 */
    { size_t n = vp_fmt_f32(tmp, 0.999f, 2, &an);  CHECK(n == 4 && memcmp(tmp, "1.00", 4) == 0); }   /* rounding up */
    { size_t n = vp_fmt_f32(tmp, -12.5f, 0, &an);  CHECK(n == 3 && memcmp(tmp, "-13", 3) == 0);   /* rounding: absolute value 12.5 -> 13 */ }
    { vp_fmt_f32(tmp, NAN, 2, &an);  CHECK(an == 1); }
    { vp_fmt_f32(tmp, INFINITY, 2, &an); CHECK(an == 1); }
    { size_t n = vp_fmt_f32(tmp, 5e10f, 1, &an); CHECK(an == 2 && memcmp(tmp, "999999999.0", n) == 0); }

    /* 3) Text */
    vp_init(&vp, txbuf, sizeof txbuf, fake_write, fake_busy, NULL);
    {
        const char *names[3] = { "ECG", "PPG", "ACC" };
        int16_t s[3] = { 123, -456, 789 };
        float   f[3] = { 1.5f, -2.25f, 0.0f };
        g_caplen = 0;
        CHECK(vp_text_header(&vp, names, 3, 500) == VP_OK);
        CHECK(vp_text_sample_i16(&vp, s, 3) == VP_OK);
        CHECK(vp_text_sample_f32(&vp, f, 3, 2) == VP_OK);
        CHECK(vp_text_log(&vp, "123 starts with digit") == VP_OK);
        CHECK(vp_text_log(&vp, "boot ok") == VP_OK);
        CHECK(g_caplen == strlen("#names,ECG,PPG,ACC\n#fs,500\n123,-456,789\n1.50,-2.25,0.00\nlog: 123 starts with digit\nboot ok\n"));
        CHECK(memcmp(g_cap, "#names,ECG,PPG,ACC\n#fs,500\n123,-456,789\n1.50,-2.25,0.00\nlog: 123 starts with digit\nboot ok\n", g_caplen) == 0);
        if (argc > 1) { char p[256]; snprintf(p, sizeof p, "%s_text.txt", argv[1]); write_file(p, g_cap, g_caplen); }
    }
    {   /* error handling */
        const char *bad1[1] = { "a,b" }, *bad2[1] = { " x" }, *bad3[1] = { "" };
        CHECK(vp_text_names(&vp, bad1, 1) == VP_ERR_FORMAT);
        CHECK(vp_text_names(&vp, bad2, 1) == VP_ERR_FORMAT);
        CHECK(vp_text_names(&vp, bad3, 1) == VP_ERR_FORMAT);
        CHECK(vp_text_fs(&vp, 1001) == VP_ERR_ARG);
        CHECK(vp_text_fs(&vp, 0) == VP_ERR_ARG);
    }

    /* 3-1) header: both lines must go out even if the UART is busy right after a write (DMA) */
    {
        const char *names[3] = { "ECG", "PPG", "ACC" };
        const char *want = "#names,ECG,PPG,ACC\n#fs,500\n";
        uint8_t small[22];
        vp_t v3;
        vp_init(&v3, txbuf, sizeof txbuf, fake_write_dma, fake_busy, NULL);
        g_caplen = 0; g_busy = 0;
        CHECK(vp_text_header(&v3, names, 3, 500) == VP_OK);
        CHECK(g_caplen == strlen(want) && memcmp(g_cap, want, g_caplen) == 0);
        CHECK(v3.dropped == 0);
        /* nothing is sent when an argument is wrong or the buffer is too small */
        g_caplen = 0; g_busy = 0;
        CHECK(vp_text_header(&v3, names, 3, 1001) == VP_ERR_ARG && g_caplen == 0);
        vp_init(&v3, small, sizeof small, fake_write, NULL, NULL);
        CHECK(vp_text_header(&v3, names, 3, 500) == VP_ERR_TOO_BIG && g_caplen == 0);
        g_busy = 0;
    }

    /* 4) Binary stream */
    {
        int16_t d[6] = { 1, -1, 256, -256, 32767, -32768 };    /* 2 channels, 3 samples */
        uint8_t *p = g_cap;
        size_t expect = VP_PACKET_SIZE_STREAM(2u, 3u, 2u);
        g_caplen = 0;
        CHECK(expect == 6u + 12u + 12u + 2u);
        CHECK(vp_send_stream(&vp, 1, 2, VP_DT_INT16, 3, 500.0f, d) == VP_OK);
        CHECK(g_caplen == expect);
        CHECK(p[0] == 0xA5 && p[1] == 0x5A && p[2] == 0x01 && p[3] == 0x01);
        CHECK(p[4] == 24 && p[5] == 0);                         /* LEN = 12 + 12 */
        CHECK(p[6] == 1 && p[7] == 2 && p[8] == 0 && p[9] == 0);
        CHECK(p[10] == 0 && p[11] == 0 && p[12] == 3 && p[13] == 0);   /* SEQ=0, NS=3 */
        CHECK(p[14] == 0 && p[15] == 0 && p[16] == 0xFA && p[17] == 0x43);   /* 500.0f = 0x43FA0000 */
        CHECK(p[18] == 1 && p[19] == 0 && p[20] == 0xFF && p[21] == 0xFF);   /* 1, -1 */
        CHECK(p[22] == 0 && p[23] == 1 && p[24] == 0 && p[25] == 0xFF);      /* 256, -256 */
        {
            uint16_t crc = vp_crc16(p + 2, 4 + 24);
            CHECK(p[expect - 2] == (crc & 0xFF) && p[expect - 1] == (crc >> 8));
        }
        if (argc > 1) { char q[256]; snprintf(q, sizeof q, "%s_stream.bin", argv[1]); write_file(q, g_cap, g_caplen); }

        /* SEQ increment and loss (busy) handling */
        g_caplen = 0;
        CHECK(vp_send_stream(&vp, 1, 2, VP_DT_INT16, 3, 500.0f, d) == VP_OK);
        CHECK(g_cap[10] == 1);                                  /* SEQ=1 */
        g_busy = 1;
        CHECK(vp_send_stream(&vp, 1, 2, VP_DT_INT16, 3, 500.0f, d) == VP_ERR_BUSY);   /* SEQ=2 is consumed */
        CHECK(vp.dropped == 1);
        g_busy = 0;
        g_caplen = 0;
        CHECK(vp_send_stream(&vp, 1, 2, VP_DT_INT16, 3, 500.0f, d) == VP_OK);
        CHECK(g_cap[10] == 3);                                  /* the viewer can tell that SEQ=2 was lost */
        CHECK(vp_send_stream(&vp, 0, 2, VP_DT_INT16, 3, 500.0f, d) == VP_OK);          /* a different SRC is counted separately */
        CHECK(g_cap[expect + 10] == 0);
    }
    {   /* argument errors, size overflow */
        int16_t d[2] = { 0, 0 };
        uint8_t small[10]; size_t n;
        CHECK(vp_build_stream(small, sizeof small, 0, 1, VP_DT_INT16, 0, 1, 1.0f, d, &n) == VP_ERR_TOO_BIG);
        CHECK(vp_build_stream(txbuf, sizeof txbuf, 9, 1, VP_DT_INT16, 0, 1, 1.0f, d, &n) == VP_ERR_ARG);
        CHECK(vp_build_stream(txbuf, sizeof txbuf, 0, 0, VP_DT_INT16, 0, 1, 1.0f, d, &n) == VP_ERR_ARG);
        CHECK(vp_build_stream(txbuf, sizeof txbuf, 0, 1, (vp_dtype_t)7, 0, 1, 1.0f, d, &n) == VP_ERR_ARG);
    }

    /* 5) Binary frame */
    {
        static float mag[256];
        static uint8_t big[VP_PACKET_SIZE_FRAME(256u, 4u)];
        vp_t v2; size_t i, n;
        for (i = 0; i < 256; i++) mag[i] = (float)i * 0.5f;
        vp_init(&v2, big, sizeof big, fake_write, NULL, NULL);
        g_caplen = 0;
        CHECK(vp_send_frame(&v2, 2, vp_new_fid(&v2), VP_KIND_MAG, VP_DT_FLOAT32, VP_XUNIT_HZ,
                            256, 0.0f, 0.9765625f, mag) == VP_OK);
        n = g_caplen;
        CHECK(n == 6u + 16u + 1024u + 2u);
        CHECK(g_cap[3] == 0x02 && g_cap[6] == 2 && g_cap[9] == 1 && g_cap[10] == 3 && g_cap[11] == 2);
        CHECK(g_cap[12] == 0 && g_cap[13] == 1);                 /* N=256 */
        { uint16_t crc = vp_crc16(g_cap + 2, n - 4);
          CHECK(g_cap[n - 2] == (crc & 0xFF) && g_cap[n - 1] == (crc >> 8)); }
        CHECK(vp_new_fid(&v2) == 1);
        if (argc > 1) { char q[256]; snprintf(q, sizeof q, "%s_frame.bin", argv[1]); write_file(q, g_cap, g_caplen); }
    }

    /* 6) Text frame (@F) */
    {
        float v[4] = { 1.0f, 2.5f, -3.0f, 0.125f };
        g_caplen = 0; g_busy = 0;
        CHECK(vp_text_frame_f32(&vp, 0, 5, VP_KIND_MAG, VP_XUNIT_HZ, 0.0f, 10.0f, v, 4, 3) == VP_OK);
        CHECK(memcmp(g_cap, "@F,0,5,1,2,0.000000,10.000000,4,1.000,2.500,-3.000,0.125\n", g_caplen) == 0);
    }

    /* 7) Counting of abnormal values */
    {
        float v[2] = { NAN, 5e10f };
        g_caplen = 0;
        CHECK(vp_text_sample_f32(&vp, v, 2, 1) == VP_OK);
        CHECK(vp.nonfinite == 1 && vp.clipped == 1);
        CHECK(memcmp(g_cap, "0.0,999999999.0\n", g_caplen) == 0);
    }

    printf("%s: %d/%d passed\n", g_fail ? "FAILED" : "ALL OK", g_total - g_fail, g_total);
    return g_fail ? 1 : 0;
}
