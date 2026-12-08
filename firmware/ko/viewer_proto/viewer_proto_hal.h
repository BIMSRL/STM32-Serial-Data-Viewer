/**
 ******************************************************************************
 * @file    viewer_proto_hal.h
 * @brief   viewer_proto를 STM32 HAL(UART)에 연결하는 얇은 포팅 계층
 * @author  JeongWhan Lee (KKU-BME)
 *
 * [사용 방법]
 *   1) CubeMX에서 UART(예: USART2, ST-LINK 가상 COM 포트)를 켜고 코드를 생성한다.
 *   2) 아래 매크로 VP_HAL_HEADER를 사용하는 MCU 계열의 HAL 헤더로 맞춘다.
 *        예) "stm32f4xx_hal.h", "stm32g4xx_hal.h", "stm32l4xx_hal.h" ...
 *      (프로젝트의 컴파일 옵션 -DVP_HAL_HEADER="\"stm32f4xx_hal.h\"" 로 정해도 된다.)
 *   3) 전송 방식을 고른다. 기본은 DMA 전송이다.
 *        - 차단(Blocking) 전송: -DVP_HAL_USE_DMA=0   (간단, 전송 중 CPU가 기다린다)
 *        - DMA 전송         : -DVP_HAL_USE_DMA=1   (기본, CPU 부담이 거의 없다)
 *   4) 한 번만 vp_hal_init(&hlog, &huart2, NULL, 0)를 부르고, 이후 vp_* 함수를 쓴다.
 *
 * [DMA 사용 시 주의]
 *   - CubeMX에서 해당 UART의 TX에 DMA를 켜 둔다. (Normal 모드)
 *   - NVIC에서 해당 UART의 global interrupt도 켠다. 끄면 HAL이 전송 완료를 처리하지
 *     못해 첫 전송 이후의 줄이 모두 버려진다.
 *   - 보내는 동안 txbuf 내용을 바꾸면 안 된다. 이 모듈은 busy 함수로 전송 중임을
 *     확인하여 txbuf를 건드리지 않고 그 패킷을 포기(누락)한다.
 *   - Cortex-M7(STM32F7/H7)처럼 데이터 캐시가 있는 MCU는 txbuf를 캐시되지 않는
 *     영역에 두거나 SCB_CleanDCache_by_Addr()를 호출해야 한다. (vp_hal.c 참고)
 ******************************************************************************
 */
#ifndef VIEWER_PROTO_HAL_H
#define VIEWER_PROTO_HAL_H

#ifdef __cplusplus
extern "C" {
#endif

#include "viewer_proto.h"

/* 사용하는 MCU 계열의 HAL 헤더. 필요하면 프로젝트 설정에서 바꾼다. */
#ifndef VP_HAL_HEADER
#define VP_HAL_HEADER "main.h"      /* CubeMX가 만든 main.h는 HAL 헤더를 포함한다 */
#endif

#ifndef VP_HAL_USE_DMA
#define VP_HAL_USE_DMA 1            /* 1: DMA 전송, 0: 차단 전송 */
#endif

#ifndef VP_HAL_TX_TIMEOUT_MS
#define VP_HAL_TX_TIMEOUT_MS 100u   /* 차단 전송의 제한 시간 [ms] */
#endif

#ifndef VP_HAL_TXBUF_SIZE
#define VP_HAL_TXBUF_SIZE 1100u     /* 내장 송신 버퍼 크기 [byte]: 텍스트 한 줄(1000)+여유 */
#endif

/**
 * @brief  HAL UART에 연결하여 vp_t를 초기화한다.
 * @param  vp     초기화할 컨텍스트
 * @param  huart  UART_HandleTypeDef 포인터 (void*로 받아 헤더가 HAL에 의존하지 않게 한다)
 * @param  txbuf  송신 버퍼. NULL이면 내장 정적 버퍼(VP_HAL_TXBUF_SIZE)를 쓴다.
 * @param  txcap  txbuf 크기. txbuf가 NULL이면 무시한다.
 *
 * 바이너리 패킷을 보낼 때는 최대 패킷 크기에 맞는 버퍼를 직접 넘겨야 한다.
 *   예) 3채널 int16 NS=50 : 6+12+300+2 = 320 byte
 */
void vp_hal_init(vp_t *vp, void *huart, uint8_t *txbuf, size_t txcap);

#ifdef __cplusplus
}
#endif

#endif /* VIEWER_PROTO_HAL_H */
