/**
 ******************************************************************************
 * @file    viewer_proto_example.c
 * @brief   viewer_proto 사용 예제 (CubeMX 프로젝트의 main.c에 옮겨 쓴다)
 * @author  JeongWhan Lee (KKU-BME)
 *
 * 이 파일은 그대로 빌드하는 용도가 아니라 "복사해서 쓰는" 예제이다.
 * 아래 세 가지 예 중 필요한 것 하나만 사용한다.
 *   예 1) 텍스트 3채널 500 Hz   (뷰어 M1에서 바로 동작)
 *   예 2) 바이너리 3채널 500 Hz, 50샘플씩 묶음 (뷰어 M2 이후)
 *   예 3) 스펙트럼 프레임 1개 (뷰어 M2 이후)
 ******************************************************************************
 */
#include "viewer_proto_hal.h"
#include VP_HAL_HEADER

extern UART_HandleTypeDef huart2;          /* CubeMX가 만든 UART 핸들 */

static vp_t g_vp;

/* ------------------------------------------------------------------ */
/* 예 1) 텍스트 3채널 500 Hz                                           */
/* ------------------------------------------------------------------ */
void example_text_init(void)
{
    static const char *const names[3] = { "ECG", "PPG", "ACC" };

    vp_hal_init(&g_vp, &huart2, NULL, 0);          /* 내장 버퍼 사용 */
    HAL_Delay(100);                                /* 뷰어가 연결될 시간을 준다 */
    vp_text_header(&g_vp, names, 3, 500);          /* "#names,..." 와 "#fs,500" 한 번만 */
    vp_text_log(&g_vp, "boot ok");                 /* 로그 줄 (뷰어 로그창에 표시) */
}

/* 샘플링 타이머 인터럽트가 세운 플래그를 메인 루프에서 처리한다. */
volatile uint8_t g_sample_ready;
volatile int16_t g_adc[3];

void example_text_loop(void)
{
    if (g_sample_ready) {
        int16_t v[3];
        g_sample_ready = 0;
        v[0] = g_adc[0]; v[1] = g_adc[1]; v[2] = g_adc[2];
        vp_text_sample_i16(&g_vp, v, 3);           /* "123,456,789\n" */
    }
}

/* ------------------------------------------------------------------ */
/* 예 2) 바이너리 3채널 500 Hz, 50샘플씩 묶어서 전송                   */
/* ------------------------------------------------------------------ */
#define NCH 3u
#define NS  50u
static int16_t  g_block[NS * NCH];                 /* 인터리브: s0c0,s0c1,s0c2,s1c0,... */
static uint8_t  g_txbin[VP_PACKET_SIZE_STREAM(NCH, NS, 2u)];   /* 320 byte */
static uint16_t g_idx;

void example_bin_init(void)
{
    vp_hal_init(&g_vp, &huart2, g_txbin, sizeof g_txbin);
}

/* 샘플 한 개가 준비될 때마다 부른다. 50개가 모이면 패킷 1개를 보낸다. */
void example_bin_push(int16_t c0, int16_t c1, int16_t c2)
{
    g_block[g_idx * NCH + 0u] = c0;
    g_block[g_idx * NCH + 1u] = c1;
    g_block[g_idx * NCH + 2u] = c2;
    if (++g_idx >= NS) {
        g_idx = 0;
        /* 전송 중이면 이 묶음은 버려지고 SEQ가 올라 뷰어가 누락을 센다. */
        (void)vp_send_stream(&g_vp, 0u, NCH, VP_DT_INT16, NS, 500.0f, g_block);
    }
}

/* ------------------------------------------------------------------ */
/* 예 3) 스펙트럼 프레임 1개 (진폭 N=256, 0~250 Hz, 간격 0.9765625 Hz)   */
/* ------------------------------------------------------------------ */
static float   g_mag[256];
static uint8_t g_txframe[VP_PACKET_SIZE_FRAME(256u, 4u)];      /* 6+16+1024+2 = 1048 byte */

void example_frame_send(void)
{
    uint16_t fid = vp_new_fid(&g_vp);              /* 프레임마다 번호를 올린다 */
    /* ... g_mag[]를 FFT 결과로 채운다 ... */
    (void)g_txframe;                               /* 바이너리 전송 시 vp_hal_init에 넘긴 버퍼 */
    (void)vp_send_frame(&g_vp, 0u, fid, VP_KIND_MAG, VP_DT_FLOAT32, VP_XUNIT_HZ,
                        256u, 0.0f, 0.9765625f, g_mag);
}
