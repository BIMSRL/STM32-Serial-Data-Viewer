/**
 ******************************************************************************
 * @file    viewer_proto.h
 * @brief   STM32 시리얼 데이터 뷰어(Serial Data Viewer) 전송 프로토콜 모듈
 * @author  JeongWhan Lee (KKU-BME)
 * @version 1.0.1  (2026-12)
 ******************************************************************************
 *
 * ============================================================================
 *  1. 이 모듈이 하는 일
 * ============================================================================
 *  STM32가 UART(시리얼)로 보내는 측정 데이터를, PC의 "STM32 시리얼 데이터 뷰어"
 *  (시리얼데이터뷰어_M2_vNN.html)가 그래프로 그릴 수 있는 형식으로 만들어 준다.
 *
 *  - viewer_proto.h / viewer_proto.c : 하드웨어와 무관한 패킷 생성 코드 (순수 C99)
 *                                      PC(gcc)에서 단위 시험을 할 수 있다.
 *  - viewer_proto_hal.h / .c         : STM32 HAL(UART) 전송 연결부 (얇은 층)
 *  - viewer_proto_example.c          : Nucleo-64 사용 예 (W5 스트림, W7 프레임)
 *  - viewer_proto_test.c             : PC 단위 시험 (펌웨어에는 넣지 않는다)
 *
 *  구조 (아래쪽이 하드웨어에 가깝다)
 *
 *      응용 코드 (센서 읽기, 필터, FFT)
 *            |  vp_text_sample_*(), vp_send_stream(), vp_send_frame() ...
 *      viewer_proto.c   ........ 줄/패킷을 txbuf에 만들고, 쓰기 함수(write)를 한 번 부른다
 *            |  vp_write_fn / vp_busy_fn   (함수 포인터)
 *      viewer_proto_hal.c ...... HAL_UART_Transmit() 또는 HAL_UART_Transmit_DMA()
 *            |
 *         UART --- ST-Link 가상 COM 포트 --- PC (Chrome/Edge, Web Serial)
 *
 *
 * ============================================================================
 *  2. 두 가지 전송 형식과 뷰어 지원 단계
 * ============================================================================
 *
 *  +-----------+-------------------------------------------+------------------+
 *  | 형식      | 용도                                      | 뷰어 지원        |
 *  +-----------+-------------------------------------------+------------------+
 *  | 텍스트    | 입문. printf로도 보낼 수 있다. 사람이 읽을| M1 이상          |
 *  | (Text)    | 수 있다. 전송량이 크다.                   |                  |
 *  | 바이너리  | 고속 스트림, 프레임(시간 파형, 스펙트럼). | 스트림: M2 v11~  |
 *  | (Binary)  | CRC로 오류를 검출한다.                    | 프레임: 수신·검사|
 *  |           |                                           | (화면 표시 예정) |
 *  +-----------+-------------------------------------------+------------------+
 *
 *  ※ 텍스트와 바이너리를 한 포트에 섞어 보내도 된다. (스펙 4.1절의 자동 판별 규칙)
 *  ※ 이전 뷰어(M1)는 텍스트만 해석한다. 바이너리 패킷을 보내면 깨진 글자로 보인다.
 *
 *
 * ============================================================================
 *  3. 텍스트 형식 (뷰어가 해석하는 규칙)
 * ============================================================================
 *  모든 줄은 ASCII 문자만 쓰고, 줄바꿈 '\n'(0x0A)으로 끝난다. ('\r\n'도 허용)
 *  한 줄의 최대 길이는 1024자이다. 넘으면 뷰어가 그 줄을 버리고 오류로 센다.
 *  (이 모듈은 VP_TEXT_MAX_LINE = 1000자로 제한한다.)
 *
 *  줄의 첫 글자로 종류를 구분한다.
 *
 *   첫 글자           종류         형식과 예
 *   ----------------  -----------  -----------------------------------------
 *   숫자 + - .        연속 샘플    채널 값을 쉼표로 구분한 한 줄
 *                                  1234,2048,-12
 *   #                 메타 정보    #names,ECG,PPG,AX      채널 이름
 *                                  #fs,500                표본화율 [Hz]
 *   @F,               프레임       @F,src,fid,kind,xunit,x0,dx,n,v0,v1,...
 *                                  (수신·검사까지 지원, 화면 표시는 예정)
 *   그 밖             로그 줄      boot ok   (뷰어의 로그 콘솔에 표시된다)
 *
 *  보내는 순서 (중요)
 *   1) #names  2) #fs  3) 샘플 줄들 ...
 *   - 샘플 줄의 값 개수가 채널 수를 정한다. 이후 줄의 값 개수가 달라지면
 *     "채널 수 불일치" 오류로 센다. (같은 개수가 3줄 연속이면 새 구성으로 바뀐다.)
 *   - 샘플이 먼저 오고 나중에 다른 #fs가 오면, 뷰어는 시간축이 달라지므로 화면
 *     버퍼를 비운다. 그러므로 헤더(#names, #fs)를 먼저 보낸다.
 *   - 표본화율은 최대 1000 Hz이다. 더 큰 값은 뷰어가 무시한다.
 *   - 뷰어는 연결하는 순간 이전 상태를 지운다. 보드가 먼저 켜져 있었다면 헤더를
 *     못 받으므로, 버튼이나 명령으로 vp_text_header()를 다시 부를 수 있게 한다.
 *   - 같은 헤더를 1초마다 반복해서 보낼 필요는 없다. (뷰어 v10부터 이름이 같은 #names는
 *     무시하므로 반복해도 해롭지 않지만, 쓸모도 없다.)
 *
 *  로그 줄은 숫자, '+', '-', '.', '#', '@'로 시작하면 안 된다. 샘플이나 메타
 *  정보로 오인되기 때문이다. vp_text_log()는 이런 경우 앞에 "log: "를 붙인다.
 *
 *
 * ============================================================================
 *  4. 바이너리 형식 (스펙 4.3절, 뷰어 M2용)
 * ============================================================================
 *  모든 수치는 리틀 엔디언(Little-endian)이다. (Cortex-M의 기본과 같다.)
 *  이 모듈은 값을 한 바이트씩 직접 써 넣으므로, 컴파일러나 CPU의 바이트 순서에
 *  관계없이 같은 바이트열이 나온다.
 *
 *  공통 패킷 (오프셋은 패킷 맨 앞부터)
 *
 *     0     1     2     3     4..5    6..(6+LEN-1)   (6+LEN)..(7+LEN)
 *   +-----+-----+-----+-----+-------+--------------+----------------+
 *   |0xA5 |0x5A | VER |TYPE |  LEN  |     BODY     |     CRC16      |
 *   +-----+-----+-----+-----+-------+--------------+----------------+
 *    SYNC0 SYNC1 0x01  0x01=스트림   본문 바이트 수   CRC-16/CCITT-FALSE
 *                      0x02=프레임   (uint16)         (VER부터 BODY 끝까지)
 *
 *  CRC-16/CCITT-FALSE : 다항식 0x1021, 초기값 0xFFFF, 입력과 출력 반전 없음,
 *                       마지막 XOR 없음. "123456789"의 CRC는 0x29B1이다.
 *                       CRC는 리틀 엔디언(낮은 바이트 먼저)으로 보낸다.
 *
 *  스트림 패킷 본문 (TYPE 0x01) : 여러 채널의 연속 표본을 묶어서 보낸다.
 *
 *   본문 오프셋  크기  필드   설명
 *   -----------  ----  -----  -------------------------------------------
 *    0            1    SRC    소스 번호 (센서 묶음 구분, 0 ~ 7)
 *    1            1    NCH    채널 수
 *    2            1    DTYPE  0:int16  1:uint16  2:int32  3:float32
 *    3            1    RSV    예약 (0)
 *    4            2    SEQ    소스별 패킷 일련번호 (누락 검출용)
 *    6            2    NS     채널당 표본 수
 *    8            4    FS     표본화율 [Hz] (float32)
 *    12           ...  DATA   NS x NCH개 값. 채널을 번갈아 나열한다(인터리브).
 *                             [ch0 s0][ch1 s0][ch2 s0][ch0 s1][ch1 s1]...
 *
 *  프레임 패킷 본문 (TYPE 0x02) : 한 채널의 정지된 곡선 하나(시간 파형 또는 스펙트럼).
 *
 *   본문 오프셋  크기  필드   설명
 *   -----------  ----  -----  -------------------------------------------
 *    0            1    SRC    소스 번호
 *    1            2    FID    프레임 번호. 같은 프레임에서 만든 시간 파형과
 *                             스펙트럼은 같은 FID를 쓴다.
 *    3            1    KIND   0:시간 파형 1:크기 스펙트럼 2:전력 스펙트럼 3:기타
 *    4            1    DTYPE  스트림과 같음
 *    5            1    XUNIT  0:인덱스 1:초(s) 2:헤르츠(Hz)
 *    6            2    N      점 수 (최대 4096)
 *    8            4    X0     첫 점의 x 값 (float32)
 *    12           4    DX     x 간격 (float32)
 *    16           ...  DATA   N개 값
 *
 *    x[i] = X0 + i * DX.  시간 파형은 DX = 1/fs [s],
 *    스펙트럼은 DX = fs/N_fft [Hz]로 보내면 뷰어가 축을 자동으로 맞춘다.
 *
 *  패킷 전체 크기 [byte]
 *    스트림 = 6 + 12 + NS*NCH*(값 크기) + 2   --> VP_PACKET_SIZE_STREAM()
 *    프레임 = 6 + 16 + N*(값 크기)       + 2   --> VP_PACKET_SIZE_FRAME()
 *
 *
 * ============================================================================
 *  5. 사용 순서 (빠른 시작)
 * ============================================================================
 *
 *  (1) 전송 버퍼를 하나 잡고, 쓰기 함수를 연결한다. (STM32에서는 HAL 연결부가 해 준다)
 *
 *      static uint8_t txbuf[VP_PACKET_SIZE_STREAM(3, 50, 2)];   // 가장 큰 패킷 크기
 *      static vp_t    vp;
 *      vp_hal_init(&vp, &huart2, txbuf, sizeof txbuf);          // viewer_proto_hal.h 참고
 *
 *  (2) 텍스트 형식 (지금 뷰어 M1에서 사용)
 *
 *      const char *names[3] = { "ECG", "PPG", "AX" };
 *      vp_text_header(&vp, names, 3, 500);          // #names, #fs를 한 번에 보낸다
 *      ...
 *      int32_t v[3] = { ecg, ppg, ax };
 *      vp_text_sample_i32(&vp, v, 3);               // "1234,2048,-12\n"
 *
 *  (3) 바이너리 형식 (뷰어 M2부터)
 *
 *      vp_send_stream(&vp, 0, 3, VP_DT_INT16, 50, 500.0f, block);   // 50표본 x 3채널
 *
 *      uint16_t fid = vp_new_fid(&vp);              // 프레임마다 반드시 한 번 부른다
 *      vp_send_frame(&vp, 0, fid, VP_KIND_TIME, VP_DT_INT16, VP_XUNIT_SEC,
 *                    1024, 0.0f, 1.0f / 500.0f, wave);
 *      vp_send_frame(&vp, 0, fid, VP_KIND_MAG, VP_DT_FLOAT32, VP_XUNIT_HZ,
 *                    513, 0.0f, 500.0f / 1024.0f, spec);
 *
 *  모든 함수는 vp_status_t를 돌려준다. VP_OK(0)이면 성공이다.
 *
 *
 * ============================================================================
 *  6. 전송량 계산 (115200 baud를 쓰기 전에 반드시 확인)
 * ============================================================================
 *  UART 한 바이트는 시작 비트 1 + 데이터 8 + 정지 비트 1 = 10비트이므로
 *      최대 처리량 [byte/s] = baud / 10          (115200 baud --> 11520 byte/s)
 *  안정적으로 쓰려면 평균 전송량이 최대 처리량의 절반 이하가 되게 설계한다.
 *
 *      텍스트 한 줄 길이 [byte] ~ NCH x (자릿수 + 1)          (쉼표와 '\n' 포함)
 *      텍스트 전송량 [byte/s]   = (한 줄 길이) x fs
 *      바이너리 스트림 [byte/s] = (NCH x 값 크기 x fs) x (1 + 20/(NS x NCH x 값 크기))
 *
 *   예) 3채널, 4자리 값, 500 Hz 텍스트 : 3 x 5 x 500 = 7500 byte/s
 *       --> 115200 baud 처리량(11520)의 65 %로 너무 빡빡하다. 460800 이상을 권장한다.
 *   예) 3채널 int16, 500 Hz 바이너리, NS = 50 : 3000 x (1 + 20/300) = 3200 byte/s (28 %)
 *   예) 8채널 4자리 값, 1 kHz 텍스트 : 8 x 5 x 1000 = 40 kB/s.
 *       115200 baud(11.5 kB/s)로는 불가능하고, 921600 baud(92 kB/s)에서도 43 %를 쓴다.
 *       같은 조건의 int16 바이너리는 약 16 kB/s(17 %)이므로 바이너리를 권장한다.
 *
 *
 * ============================================================================
 *  7. 오류와 누락 처리
 * ============================================================================
 *  - DMA 전송 중에 다음 패킷을 보내려 하면 VP_ERR_BUSY를 돌려주고 보내지 않는다.
 *    이 경우에도 소스별 SEQ는 올라가므로(스트림), 뷰어가 "누락 패킷 수"로 센다.
 *    프레임은 vp_new_fid()를 프레임마다 불러야 같은 효과가 난다.
 *    누락 횟수는 vp.dropped에 쌓인다.
 *  - 값이 NaN 또는 무한대이면 0으로 바꿔 보내고 vp.nonfinite를 올린다.
 *    절댓값이 1e9 이상이면 +-999999999로 줄여 보내고 vp.clipped를 올린다.
 *    (텍스트의 float 변환에만 해당한다. 바이너리는 값을 그대로 보낸다.)
 *  - 본문이 너무 길거나 txbuf가 작으면 VP_ERR_TOO_BIG, 인자가 잘못되면
 *    VP_ERR_ARG를 돌려준다. 아무것도 보내지 않으며 SEQ도 올리지 않는다.
 *
 *
 * ============================================================================
 *  8. 주의 사항
 * ============================================================================
 *  - 스레드 안전하지 않다. 한 vp_t는 한 곳(메인 루프 또는 한 태스크)에서만 부른다.
 *    인터럽트 안에서 vp_*를 부르지 말고, 인터럽트는 플래그나 값만 넘긴다.
 *  - 텍스트 변환은 snprintf를 쓰지 않는다. newlib-nano 기본 설정에서는 printf의
 *    %f가 동작하지 않기 때문이며, 이 모듈은 자체 정수 변환을 쓴다.
 *  - 값을 txbuf에 복사해 만든 뒤 한 번에 보낸다. DMA를 쓰면 전송이 끝날 때까지
 *    txbuf를 건드리면 안 되므로, busy 검사를 통과한 때만 txbuf에 쓴다.
 *  - Cortex-M7(STM32F7/H7)처럼 데이터 캐시가 있는 MCU에서 DMA를 쓰려면, txbuf를
 *    캐시되지 않는 영역에 두거나 전송 전에 SCB_CleanDCache_by_Addr()를 부른다.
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
/* 버전                                                                     */
/* ------------------------------------------------------------------------ */
#define VP_VERSION_MAJOR   1
#define VP_VERSION_MINOR   0
#define VP_VERSION_PATCH   1
#define VP_VERSION_STRING  "1.0.1"

/* ------------------------------------------------------------------------ */
/* 상수 (스펙 v0, 4장)                                                      */
/* ------------------------------------------------------------------------ */
#define VP_SYNC0            0xA5u    /* 바이너리 패킷 동기 바이트 0              */
#define VP_SYNC1            0x5Au    /* 바이너리 패킷 동기 바이트 1              */
#define VP_PROTO_VER        0x01u    /* 프로토콜 버전                            */
#define VP_TYPE_STREAM      0x01u    /* 스트림 패킷                              */
#define VP_TYPE_FRAME       0x02u    /* 프레임 패킷                              */

#define VP_HEADER_SIZE      6u       /* SYNC0, SYNC1, VER, TYPE, LEN(2)          */
#define VP_CRC_SIZE         2u
#define VP_STREAM_BODY_HDR  12u      /* 스트림 본문에서 DATA 앞까지의 바이트 수  */
#define VP_FRAME_BODY_HDR   16u      /* 프레임 본문에서 DATA 앞까지의 바이트 수  */
#define VP_FRAME_MAX_N      4096u    /* 프레임 한 곡선의 최대 점 수              */
#define VP_BODY_MAX         65535u   /* LEN은 uint16                             */

#define VP_MAX_SRC          8u       /* 소스 번호 0 ~ 7                          */
#define VP_MAX_CH           16u      /* 한 소스의 최대 채널 수                   */
#define VP_TEXT_MAX_LINE    1000u    /* 텍스트 한 줄 최대 길이(뷰어 한계 1024자) */
#define VP_FS_MAX_HZ        1000u    /* 뷰어 M1의 표본화율 상한 [Hz]             */

/* 값 하나의 크기 [byte] : DTYPE 0~3 */
#define VP_DTYPE_SIZE(dt)   (((dt) == 0u || (dt) == 1u) ? 2u : 4u)

/* 패킷 전체 크기 [byte]. txbuf 크기를 정할 때 쓴다. (sz = 값 크기 2 또는 4) */
#define VP_PACKET_SIZE_STREAM(nch, ns, sz) \
    (VP_HEADER_SIZE + VP_STREAM_BODY_HDR + (size_t)(nch) * (size_t)(ns) * (size_t)(sz) + VP_CRC_SIZE)
#define VP_PACKET_SIZE_FRAME(n, sz) \
    (VP_HEADER_SIZE + VP_FRAME_BODY_HDR + (size_t)(n) * (size_t)(sz) + VP_CRC_SIZE)

/* ------------------------------------------------------------------------ */
/* 형식                                                                     */
/* ------------------------------------------------------------------------ */

/** 함수 반환값. 0이면 성공, 음수이면 실패이다. */
typedef enum {
    VP_OK           =  0,   /* 성공                                           */
    VP_ERR_ARG      = -1,   /* 인자 오류(NULL, 범위 밖 값, 지원하지 않는 형식) */
    VP_ERR_TOO_BIG  = -2,   /* txbuf가 작거나 줄/본문이 한계를 넘음           */
    VP_ERR_BUSY     = -3,   /* 이전 전송이 아직 끝나지 않아 보내지 않음(누락) */
    VP_ERR_WRITE    = -4,   /* 쓰기 함수가 실패를 돌려줌                      */
    VP_ERR_FORMAT   = -5    /* 채널 이름 등에 쓸 수 없는 문자가 있음          */
} vp_status_t;

/** 값 형식 (DTYPE 필드) */
typedef enum {
    VP_DT_INT16   = 0,
    VP_DT_UINT16  = 1,
    VP_DT_INT32   = 2,
    VP_DT_FLOAT32 = 3
} vp_dtype_t;

/** 프레임 종류 (KIND 필드) */
typedef enum {
    VP_KIND_TIME  = 0,      /* 시간 파형   */
    VP_KIND_MAG   = 1,      /* 크기 스펙트럼 */
    VP_KIND_POWER = 2,      /* 전력 스펙트럼 */
    VP_KIND_OTHER = 3
} vp_kind_t;

/** 프레임 x축 단위 (XUNIT 필드) */
typedef enum {
    VP_XUNIT_INDEX = 0,
    VP_XUNIT_SEC   = 1,
    VP_XUNIT_HZ    = 2
} vp_xunit_t;

/**
 * 쓰기 함수: data부터 len바이트를 UART로 내보낸다.
 * 성공하면 0, 실패하면 0이 아닌 값을 돌려준다.
 * DMA를 쓰는 구현은 전송을 "시작"만 하고 바로 돌아와도 된다.
 * 그 경우 data(= vp의 txbuf)는 전송이 끝날 때까지 바뀌면 안 되므로 busy 함수를 함께 둔다.
 */
typedef int (*vp_write_fn)(void *user, const uint8_t *data, size_t len);

/**
 * 전송 중 확인 함수(선택): 이전 전송이 아직 진행 중이면 0이 아닌 값을 돌려준다.
 * 블로킹 전송(HAL_UART_Transmit)만 쓰면 NULL로 둔다.
 */
typedef int (*vp_busy_fn)(void *user);

/** 모듈 상태. 멤버를 읽는 것은 자유이나, 쓰기는 vp_*() 함수를 통해서만 한다. */
typedef struct {
    vp_write_fn  write;                 /* 쓰기 함수                            */
    vp_busy_fn   busy;                  /* 전송 중 확인 함수 (NULL 가능)         */
    void        *user;                  /* 위 두 함수에 넘기는 값                */
    uint8_t     *txbuf;                 /* 줄/패킷을 만드는 버퍼                 */
    size_t       txcap;                 /* txbuf의 크기 [byte]                   */

    uint16_t     seq[VP_MAX_SRC];       /* 소스별 다음 SEQ                       */
    uint16_t     fid;                   /* 다음 FID                              */

    /* 통계 */
    uint32_t     sent_packets;          /* 보낸 줄/패킷 수                       */
    uint32_t     sent_bytes;            /* 보낸 바이트 수                        */
    uint32_t     dropped;               /* 전송 중이어서 보내지 못한 수 (누락)    */
    uint32_t     errors;                /* 쓰기 함수 실패 수                     */
    uint32_t     nonfinite;             /* NaN/무한대를 0으로 바꾼 수            */
    uint32_t     clipped;               /* 범위를 넘어 줄여 보낸 수              */
} vp_t;

/* ------------------------------------------------------------------------ */
/* 초기화                                                                   */
/* ------------------------------------------------------------------------ */

/**
 * @brief  모듈을 초기화한다.
 * @param  txbuf   줄/패킷을 만들 버퍼. 보낼 가장 큰 줄/패킷보다 커야 한다.
 *                 (텍스트만 쓰면 VP_TEXT_MAX_LINE + 2 바이트면 충분하다.)
 * @param  write   쓰기 함수 (필수)
 * @param  busy    전송 중 확인 함수 (블로킹 전송이면 NULL)
 * @param  user    write와 busy에 넘길 값
 */
void vp_init(vp_t *vp, uint8_t *txbuf, size_t txcap,
             vp_write_fn write, vp_busy_fn busy, void *user);

/* ------------------------------------------------------------------------ */
/* 텍스트 형식 (뷰어 M1)                                                    */
/* ------------------------------------------------------------------------ */

/**
 * @brief  채널 이름 줄을 보낸다: "#names,ECG,PPG,AX\n"
 * @param  names  채널 이름 문자열 배열. 영문 권장.
 *                공백이 아닌 ASCII(0x20~0x7E)만 쓰고 ','는 쓸 수 없다.
 *                앞뒤 공백은 뷰어가 지우므로 두지 않는다. 빈 이름은 허용하지 않는다.
 * @param  nch    채널 수 (1 ~ VP_MAX_CH)
 */
vp_status_t vp_text_names(vp_t *vp, const char *const *names, uint8_t nch);

/**
 * @brief  표본화율 줄을 보낸다: "#fs,500\n"
 * @param  fs_hz  표본화율 [Hz]. 1 ~ VP_FS_MAX_HZ (뷰어 M1의 상한 1000 Hz)
 */
vp_status_t vp_text_fs(vp_t *vp, uint32_t fs_hz);

/**
 * @brief  헤더(#names 다음 #fs)를 보낸다. 연결 직후나 시작할 때 부른다.
 *         두 줄을 txbuf에 함께 만들어 한 번에 보낸다. 실패하면 아무것도 보내지 않는다.
 *         DMA 전송에서 다른 줄을 보낸 직후에 부르면 VP_ERR_BUSY이므로,
 *         이전 전송이 끝난 것(huart->gState == HAL_UART_STATE_READY)을 확인하고 부른다.
 */
vp_status_t vp_text_header(vp_t *vp, const char *const *names, uint8_t nch, uint32_t fs_hz);

/**
 * @brief  샘플 한 줄을 보낸다. (같은 시각의 채널 값 nch개)
 *         vp_text_sample_i32: "1234,2048,-12\n"
 *         vp_text_sample_i16: 위와 같으며 int16_t 배열을 받는다.
 *         vp_text_sample_f32: "0.512,-1.250\n"  소수점 이하 decimals자리(0~6)로 반올림한다.
 */
vp_status_t vp_text_sample_i32(vp_t *vp, const int32_t *v, uint8_t nch);
vp_status_t vp_text_sample_i16(vp_t *vp, const int16_t *v, uint8_t nch);
vp_status_t vp_text_sample_f32(vp_t *vp, const float *v, uint8_t nch, uint8_t decimals);

/**
 * @brief  로그 줄을 보낸다. 뷰어의 로그 콘솔에 표시된다.
 *         msg는 ASCII(0x20~0x7E)만 쓴다. 다른 문자는 '?'로 바꾼다.
 *         msg가 숫자, '+', '-', '.', '#', '@'로 시작하면 앞에 "log: "를 붙인다.
 */
vp_status_t vp_text_log(vp_t *vp, const char *msg);

/**
 * @brief  텍스트 프레임 줄을 보낸다 (뷰어 M2부터 해석. M1은 건너뛴다):
 *         "@F,src,fid,kind,xunit,x0,dx,n,v0,v1,...\n"
 *         x0과 dx는 소수 6자리, 값은 decimals자리로 보낸다.
 *         한 줄이 VP_TEXT_MAX_LINE을 넘으면 VP_ERR_TOO_BIG이다. (점이 수십 개를 넘으면 바이너리를 쓴다.)
 */
vp_status_t vp_text_frame_f32(vp_t *vp, uint8_t src, uint16_t fid, vp_kind_t kind,
                              vp_xunit_t xunit, float x0, float dx,
                              const float *v, uint16_t n, uint8_t decimals);

/* ------------------------------------------------------------------------ */
/* 바이너리 형식 (뷰어 M2)                                                  */
/* ------------------------------------------------------------------------ */

/**
 * @brief  스트림 패킷 하나를 만들어 보낸다.
 * @param  src    소스 번호 (0 ~ VP_MAX_SRC-1). SEQ는 소스별로 자동으로 올라간다.
 * @param  nch    채널 수 (1 ~ VP_MAX_CH)
 * @param  dtype  data 배열의 값 형식. data는 이 형식의 배열이어야 한다.
 *                (int16_t, uint16_t, int32_t, float)
 * @param  ns     채널당 표본 수 (1 이상)
 * @param  fs     표본화율 [Hz]
 * @param  data   NS x NCH개 값. 채널을 번갈아 나열한다(인터리브).
 *                data[i*nch + c] = c번 채널의 i번째 표본.
 */
vp_status_t vp_send_stream(vp_t *vp, uint8_t src, uint8_t nch, vp_dtype_t dtype,
                           uint16_t ns, float fs, const void *data);

/**
 * @brief  다음 프레임 번호(FID)를 돌려준다. 프레임을 만들 때마다 한 번 부른다.
 *         같은 프레임에서 나온 시간 파형과 스펙트럼은 같은 FID로 보낸다.
 *         전송이 누락되어도 FID는 올라가므로 뷰어가 "누락 프레임"으로 센다.
 */
uint16_t vp_new_fid(vp_t *vp);

/**
 * @brief  프레임 패킷 하나(한 채널의 곡선)를 만들어 보낸다.
 * @param  fid    vp_new_fid()가 준 프레임 번호
 * @param  n      점 수 (1 ~ VP_FRAME_MAX_N)
 * @param  x0,dx  x[i] = x0 + i*dx
 * @param  data   n개 값 (dtype 형식의 배열)
 */
vp_status_t vp_send_frame(vp_t *vp, uint8_t src, uint16_t fid, vp_kind_t kind,
                          vp_dtype_t dtype, vp_xunit_t xunit,
                          uint16_t n, float x0, float dx, const void *data);

/**
 * @brief  패킷을 buf에 만들기만 하고 보내지는 않는다. (단위 시험과 직접 전송용)
 * @param  out_len  만든 패킷의 전체 길이 [byte]
 */
vp_status_t vp_build_stream(uint8_t *buf, size_t cap, uint8_t src, uint8_t nch,
                            vp_dtype_t dtype, uint16_t seq, uint16_t ns, float fs,
                            const void *data, size_t *out_len);
vp_status_t vp_build_frame(uint8_t *buf, size_t cap, uint8_t src, uint16_t fid,
                           vp_kind_t kind, vp_dtype_t dtype, vp_xunit_t xunit,
                           uint16_t n, float x0, float dx,
                           const void *data, size_t *out_len);

/* ------------------------------------------------------------------------ */
/* CRC와 숫자 변환 (공개: 단위 시험과 직접 사용)                            */
/* ------------------------------------------------------------------------ */

/** CRC-16/CCITT-FALSE. 한 번에 계산한다. (초기값 0xFFFF) */
uint16_t vp_crc16(const uint8_t *data, size_t len);

/** CRC-16/CCITT-FALSE. 나누어 계산한다. 처음에는 crc = 0xFFFF로 시작한다. */
uint16_t vp_crc16_update(uint16_t crc, const uint8_t *data, size_t len);

/** 부호 없는 정수를 10진 문자열로 쓴다. 쓴 글자 수를 돌려준다. dst는 11바이트 이상이어야 한다. NUL은 붙이지 않는다. */
size_t vp_fmt_u32(char *dst, uint32_t v);

/** 부호 있는 정수를 10진 문자열로 쓴다. dst는 12바이트 이상이어야 한다. NUL은 붙이지 않는다. */
size_t vp_fmt_i32(char *dst, int32_t v);

/**
 * float를 소수점 이하 decimals자리(0~6)의 10진 문자열로 쓴다. NUL은 붙이지 않는다.
 * dst는 20바이트 이상이어야 한다. 반올림 결과가 0이면 부호를 붙이지 않는다("-0.00" 방지).
 * @param anomaly  NULL이 아니면 이상 값 종류를 쓴다:
 *                 0 = 정상, 1 = NaN 또는 무한대(0으로 바꿈), 2 = 1e9 이상(+-999999999로 줄임)
 */
size_t vp_fmt_f32(char *dst, float v, uint8_t decimals, int *anomaly);

#ifdef __cplusplus
}
#endif

#endif /* VIEWER_PROTO_H */
