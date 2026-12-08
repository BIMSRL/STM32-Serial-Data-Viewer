/**
 ******************************************************************************
 * @file    viewer_proto_hal.c
 * @brief   STM32 HAL (UART) port of viewer_proto
 * @author  JeongWhan Lee (KKU-BME)
 ******************************************************************************
 */
#include "viewer_proto_hal.h"
#include VP_HAL_HEADER

static uint8_t s_default_tx[VP_HAL_TXBUF_SIZE];

/* Write function: sends data[0..len-1] from txbuf over the UART. Returns 0 on success. */
static int hal_write(void *user, const uint8_t *data, size_t len)
{
    UART_HandleTypeDef *h = (UART_HandleTypeDef *)user;

#if VP_HAL_USE_DMA
    if (len == 0u || len > 0xFFFFu) return -1;     /* the HAL length argument is 16 bits */
    /* On a Cortex-M7 (F7/H7) the data cache must be cleaned before the DMA starts:
     *   SCB_CleanDCache_by_Addr((uint32_t *)((uint32_t)data & ~31u), (int32_t)((len + 63u) & ~31u));
     * or txbuf must be placed in a non-cacheable region (MPU setting). */
    return (HAL_UART_Transmit_DMA(h, (uint8_t *)data, (uint16_t)len) == HAL_OK) ? 0 : -1;
#else
    while (len > 0u) {                              /* send in chunks of at most 65535 bytes */
        uint16_t chunk = (len > 0xFFFFu) ? 0xFFFFu : (uint16_t)len;
        if (HAL_UART_Transmit(h, (uint8_t *)data, chunk, VP_HAL_TX_TIMEOUT_MS) != HAL_OK) return -1;
        data += chunk;
        len  -= chunk;
    }
    return 0;
#endif
}

/* Transmit state: returns 0 when idle, non-zero while a transmission is in progress. */
static int hal_busy(void *user)
{
#if VP_HAL_USE_DMA
    UART_HandleTypeDef *h = (UART_HandleTypeDef *)user;
    return (h->gState != HAL_UART_STATE_READY) ? 1 : 0;
#else
    (void)user;
    return 0;                                       /* a blocking transmit is always idle once the call returns */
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
