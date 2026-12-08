/**
 ******************************************************************************
 * @file    viewer_proto_hal.c
 * @brief   viewer_proto의 STM32 HAL(UART) 포팅 구현
 * @author  JeongWhan Lee (KKU-BME)
 ******************************************************************************
 */
#include "viewer_proto_hal.h"
#include VP_HAL_HEADER

static uint8_t s_default_tx[VP_HAL_TXBUF_SIZE];

/* 쓰기 함수: txbuf의 data[0..len-1]을 UART로 보낸다. 0이면 성공이다. */
static int hal_write(void *user, const uint8_t *data, size_t len)
{
    UART_HandleTypeDef *h = (UART_HandleTypeDef *)user;

#if VP_HAL_USE_DMA
    if (len == 0u || len > 0xFFFFu) return -1;     /* HAL의 길이 인자는 16비트이다 */
    /* Cortex-M7(F7/H7) 사용 시 DMA 전에 캐시를 비워야 한다:
     *   SCB_CleanDCache_by_Addr((uint32_t *)((uint32_t)data & ~31u), (int32_t)((len + 63u) & ~31u));
     * 또는 txbuf를 비캐시 영역(MPU 설정)에 둔다. */
    return (HAL_UART_Transmit_DMA(h, (uint8_t *)data, (uint16_t)len) == HAL_OK) ? 0 : -1;
#else
    while (len > 0u) {                              /* 65535 byte씩 나누어 보낸다 */
        uint16_t chunk = (len > 0xFFFFu) ? 0xFFFFu : (uint16_t)len;
        if (HAL_UART_Transmit(h, (uint8_t *)data, chunk, VP_HAL_TX_TIMEOUT_MS) != HAL_OK) return -1;
        data += chunk;
        len  -= chunk;
    }
    return 0;
#endif
}

/* 전송 중 여부: 0이면 한가함, 0이 아니면 전송 중이다. */
static int hal_busy(void *user)
{
#if VP_HAL_USE_DMA
    UART_HandleTypeDef *h = (UART_HandleTypeDef *)user;
    return (h->gState != HAL_UART_STATE_READY) ? 1 : 0;
#else
    (void)user;
    return 0;                                       /* 차단 전송은 호출이 끝나면 항상 한가하다 */
#endif
}

void vp_hal_init(vp_t *vp, void *huart, uint8_t *txbuf, size_t txcap)
{
    if (txbuf == NULL) {
        txbuf = s_default_tx;
        txcap = sizeof s_default_tx;
    }
    vp_init(vp, txbuf, txcap, hal_write, hal_busy, huart);
}
