---
title: STM32 시리얼 데이터 뷰어 전송 프로토콜 사용설명서
author: Lee, JeongWhan
date: 2026-12-08
version: 1.3
---

# STM32 시리얼 데이터 뷰어 전송 프로토콜 사용설명서

영문판: [`../en/protocol_user_guide.md`](../en/protocol_user_guide.md)

[TOC]

## 1. 개요

이 문서는 STM32 펌웨어(Firmware)에서 시리얼 데이터 뷰어(Serial Data Viewer)로 측정 데이터를 보내는 C 라이브러리 `viewer_proto`의 사용법을 설명한다. 규격 자체는 `viewer_proto.h`의 머리말 주석과 상세 스펙([상세 스펙](detailed_spec.md))에 있고, 이 문서는 실습에서 바로 따라 할 수 있도록 절차 중심으로 정리한 것이다.

### 1.1 파일 구성

| 파일 | 역할 | 수정 여부 |
|---|---|---|
| `viewer_proto.h` | 규격 설명 주석, 상수, 자료형, 함수 선언 | 수정하지 않는다. |
| `viewer_proto.c` | 패킷 생성 본체(표준 C99, 하드웨어 무관) | 수정하지 않는다. |
| `viewer_proto_hal.h` / `.c` | STM32 HAL(Hardware Abstraction Layer) UART 연결 계층 | 사용하는 MCU 계열에 맞게 설정만 바꾼다. |
| `viewer_proto_example.c` | 사용 예제(복사해서 쓴다) | 참고용이다. |
| `viewer_proto_test.c` | PC에서 실행하는 자체 시험 | 빌드 대상이 아니다. |

### 1.2 두 가지 전송 방식

| 항목 | 텍스트(Text) | 바이너리(Binary) |
|---|---|---|
| 형식 | 쉼표로 구분한 숫자 한 줄 | 동기 바이트 + 길이 + 본문 + CRC |
| 읽기 쉬움 | 터미널 프로그램으로도 읽힌다. | 읽을 수 없다. |
| 대역폭(Bandwidth) | 크다. | 텍스트의 약 1/2 이하이다. |
| 오류 검출 | 없다. | CRC16과 순번(SEQ)으로 검출한다. |
| 뷰어 지원 | M1 v09 이후 | M2 v11 이후 |

> 바이너리 패킷은 뷰어 M2 v11 이상에서만 해석된다. M1 v09 이하에 보내면 깨진 문자로 보인다. 두 방식은 한 연결에서 섞어 보내도 된다. 예를 들어 `#names`, `#fs`는 텍스트로, 파형은 바이너리로 보낸다.

## 2. 빠른 시작 (텍스트 3채널 500 Hz)

### 2.1 프로젝트에 파일 넣기

1. `viewer_proto.h`, `viewer_proto.c`, `viewer_proto_hal.h`, `viewer_proto_hal.c`를 프로젝트의 `Core/Inc`, `Core/Src`에 복사한다.
2. VS Code(PlatformIO 또는 CMake) 빌드 목록에 `.c` 두 개가 포함되는지 확인한다.

### 2.2 CubeMX 설정

1. 사용할 UART(예: ST-LINK 가상 COM 포트에 연결된 USART2)를 비동기 모드(Asynchronous)로 켠다.
2. 전송 속도(Baud rate)를 115200 이상으로 정한다. 대역폭은 4절의 식으로 확인한다.
3. DMA 전송을 쓰려면 해당 UART의 TX에 DMA를 추가하고 모드를 Normal로 둔다.
4. DMA 전송을 쓰려면 NVIC에서 해당 UART의 global interrupt(예: USART2 global interrupt)를 켠다.
5. 코드를 생성한다. DMA를 쓰지 않으면 `VP_HAL_USE_DMA=0`을 정의한다(7절).

### 2.3 코드 작성

```c
#include "viewer_proto_hal.h"

extern UART_HandleTypeDef huart2;   /* CubeMX가 만든 핸들 */
static vp_t g_vp;

void app_init(void)
{
    static const char *const names[3] = { "ECG", "PPG", "ACC" };

    vp_hal_init(&g_vp, &huart2, NULL, 0);    /* 내장 버퍼 사용 */
    HAL_Delay(100);                          /* 뷰어가 연결될 시간 */
    vp_text_header(&g_vp, names, 3, 500);    /* 이름과 fs를 한 번만 보낸다 */
}

/* 500 Hz 타이머가 만든 샘플을 메인 루프에서 보낸다. */
void app_loop(int16_t ecg, int16_t ppg, int16_t acc)
{
    int16_t v[3] = { ecg, ppg, acc };
    vp_text_sample_i16(&g_vp, v, 3);         /* 예: "123,-456,789\n" */
}
```

### 2.4 뷰어 연결

1. 보드를 PC에 연결하고 뷰어 M2(`viewer/serial_data_viewer_M2_v14.html`)을 크롬(Chrome) 또는 엣지(Edge)에서 연다.
2. 연결 버튼으로 ST-LINK 포트를 선택하고, 보레이트를 펌웨어 설정과 같게 한다.
3. 채널 이름(ECG, PPG, ACC)과 fs(500 Hz)가 자동으로 나타나면 정상이다.

## 3. 텍스트 프로토콜

### 3.1 줄 종류

뷰어는 줄의 첫 글자로 종류를 판단한다. 줄 끝은 `\n`이고 최대 1024자(이 모듈은 1000자)이며 ASCII만 쓴다.

| 첫 글자 | 종류 | 예 |
|---|---|---|
| 숫자, `+`, `-`, `.` | 샘플 줄 | `123,-456,789` |
| `#names,` | 채널 이름 | `#names,ECG,PPG,ACC` |
| `#fs,` | 표본화율(Sampling frequency) | `#fs,500` |
| `@F,` | 프레임(Frame) 줄 | 뷰어 v11부터 수신·검사한다(화면 표시는 다음 단계). |
| 그 밖의 글자 | 로그 줄 | `boot ok` |

### 3.2 보내는 순서

1. 시작할 때 `#names`와 `#fs`를 한 번 보낸다(`vp_text_header`).
2. 이후 샘플 줄을 계속 보낸다.
3. 뷰어는 같은 채널 수의 줄이 연속 3번 오면 채널 수를 확정한다.
4. 샘플이 들어온 뒤 `#fs`가 바뀌면 화면 버퍼를 비운다.

> 헤더를 1초마다 다시 보내지 않는다. 뷰어 v09 이하는 `#names`를 받을 때마다 왼쪽 설정 창을 다시 만들어 입력 포커스를 빼앗을 수 있다. v10 이상은 이름이 같으면 무시하므로 안전하지만, 연결 직후와 사용자가 요청할 때만 보내는 것을 권장한다.

### 3.3 함수

| 함수 | 설명 |
|---|---|
| `vp_text_names(vp, names, nch)` | `#names,...` 줄을 보낸다. 이름은 ASCII 0x20~0x7E, 쉼표와 앞뒤 공백 금지, 빈 이름 금지이다. 어기면 `VP_ERR_FORMAT`이다. |
| `vp_text_fs(vp, fs_hz)` | `#fs,값` 줄을 보낸다. 1~1000 Hz이고 밖이면 `VP_ERR_ARG`이다. |
| `vp_text_header(vp, names, nch, fs_hz)` | 위 두 줄을 한 번의 전송으로 보낸다. 실패하면 아무것도 보내지 않는다. |
| `vp_text_sample_i16(vp, v, nch)` | `int16_t` 배열을 한 줄로 보낸다. |
| `vp_text_sample_i32(vp, v, nch)` | `int32_t` 배열을 한 줄로 보낸다. |
| `vp_text_sample_f32(vp, v, nch, decimals)` | `float` 배열을 소수 `decimals`자리(0~6)로 보낸다. |
| `vp_text_log(vp, msg)` | 로그 문자열을 보낸다. 숫자, `+ - . # @`로 시작하면 앞에 `log: `를 붙인다. ASCII가 아닌 글자는 `?`로 바꾼다. |
| `vp_text_frame_f32(...)` | `@F,` 프레임 줄을 보낸다(M2용). |

### 3.4 실수형 변환의 특징

- `printf("%f")`를 쓰지 않는다. newlib-nano 설정에서 실수 출력이 꺼져 있어도 동작하도록 정수 연산으로 직접 변환한다.
- NaN 또는 무한대는 0으로 바꾸고 `vp.nonfinite`를 올린다.
- 절댓값이 10⁹ 이상이면 ±999999999로 줄이고 `vp.clipped`를 올린다.
- 반올림 후 0이 되는 음수는 `-0.00`이 아니라 `0.00`으로 쓴다.
- 32비트 `float`은 유효 숫자가 약 7자리이므로, 정수부가 큰 값에 소수 자리를 많이 주어도 뒤 자리는 의미가 없다.

### 3.5 헤더 없이 숫자만 보내기

헤더 줄 `#names`와 `#fs`는 생략해도 된다. 샘플마다 쉼표로 구분한 숫자만 한 줄씩 보내는 펌웨어도 화면에 표시된다. 일반 `printf`로 빠르게 시험할 때 유용하다.

```c
printf("%d,%d,%d\r\n", ecg, ppg, acc);   /* #names, #fs 없음 */
```

**표 4A.** 헤더가 없을 때의 동작

| 항목 | 동작 |
|---|---|
| 채널 수 | 한 줄의 값 개수로 정한다. 같은 개수의 줄이 연속 3번 들어오면 확정한다. |
| 채널 이름 | `CH1`, `CH2`, `CH3`, ...이 자동으로 붙는다. |
| 표본화율(Sampling rate, fs) | 툴바의 "표본화율(fs)" 칸의 **수동 입력값**을 쓴다(기본 500 Hz). |
| 시간축 | 줄이 도착한 시각이 아니라 표본 순서와 fs로 계산한다. |

> 수동 fs는 장치가 실제로 보내는 속도에 맞춘다. 장치가 250 Hz로 보내는데 칸이 500 Hz이면 화면의 주파수가 2배로 읽힌다. 수동 입력값도 1~1000 Hz 제한을 받는다.
>
> 줄마다 항상 같은 개수의 값을 보낸다. 개수가 바뀌면 뷰어는 새 개수의 줄이 연속 3번 올 때까지 기다린 뒤 채널 설정을 다시 한다. 줄은 숫자, `+`, `-`, `.`로 시작해야 하며, 그렇지 않으면 로그 줄로 처리한다. 채널 이름을 표시하려면 시작할 때 `#names,...`와 `#fs,값`을 한 번 보낸다.
>
> `printf("%f")`로 실수를 보내면 newlib-nano 설정에서 실수 출력이 꺼져 있을 때 동작하지 않을 수 있다. 정수(예: 밀리 단위)로 바꾸거나 `vp_text_sample_f32`를 쓴다.

### 3.6 ADC 원시값을 전압으로 변환하기 (뷰어 v13 이상)

펌웨어는 보통 ADC 원시 코드(raw ADC code, 정수, 단위 **LSB**: Least Significant Bit)를 그대로 보낸다. 뷰어는 펌웨어를 고치지 않고도 화면에서 이 값을 전압으로 변환할 수 있다. 도구 모음의 "ADC→전압 변환(ADC to Voltage)" 묶음에 분해능(resolution), Vref, 이득(gain), 단위를 입력하고 [변환 적용]을 누르면 모든 패널의 모든 채널에 배율(scale), 오프셋(offset), 단위(unit)가 한 번에 설정된다. 이후에도 채널 설정 표에서 채널별로 고칠 수 있다.

$$\text{배율} = \frac{V_{ref}}{2^{N}-1}\cdot\frac{1}{G}\qquad(\text{mV이면 }\times 1000),\qquad \text{표시값} = \text{원시값}\times\text{배율}+\text{오프셋}$$

**표 4B.** ADC 변환 입력값

| 입력 | 의미 | 예 |
|---|---|---|
| 분해능 $N$ | ADC 분해능(bit): 8, 10, 12, 14, 16, 24 | 12 |
| Vref | ADC 기준 전압(보드의 VDDA) | 3.3 V |
| 이득 $G$ | ADC 앞단 증폭기의 이득. 없으면 1. $G\neq1$이면 표시값은 센서 쪽 전압이다. | 1 |
| 단위 | V 또는 mV | V |

12 bit, 3.3 V이면 1 LSB는 약 0.806 mV이다. 마지막 코드 $2^{N}-1$이 Vref/$G$에 대응한다(ST의 LL 매크로 `__LL_ADC_CALC_DATA_TO_VOLTAGE`와 같은 관례이며, $2^{N}$으로 나누면 12 bit에서 약 0.02 % 차이가 난다). 고정 Y 범위 패널은 0 ~ Vref/$G$로 맞춘다. [LSB로 복귀]는 배율 1, 오프셋 0, 단위 LSB로 되돌린다. 변환을 적용하지 않은 채널의 기본 단위는 **LSB**이다.

**CSV 기록의 저장 값.** 기록기는 항상 원시값을 보관한다. [기록 저장(CSV)] 옆의 "저장 값" 선택으로 파일에 쓸 값을 고른다.

| 선택 | CSV 내용 | 열 이름 |
|---|---|---|
| 원시값(LSB) | 수신한 정수 코드 그대로 | `SINE [LSB]` |
| 변환값 | 저장 시점의 ADC 변환 설정으로 계산한 원시값 × 배율. 파일 이름에 `_V` 또는 `_mV`가 붙는다. | `SINE [V]` |

> 변환값 선택은 변환을 적용한 동안에만 활성화된다. 채널 설정 표에 입력한 배율과 오프셋은 화면 표시용이며 CSV에는 반영되지 않는다. CSV는 모든 채널에 도구 모음의 ADC 변환 설정을 사용한다.

### 3.7 포트 표시와 명령 전송 (뷰어 v14 이상)

연결하면 도구 모음의 "시리얼(Web Serial)" 카드에 연결된 포트가 `연결됨 · USB 0483:374B (STMicroelectronics) · 115200 baud`처럼 표시된다. Web Serial은 운영체제의 포트 이름(`COM3`, `/dev/cu.usbmodem...` 등)을 제공하지 않으므로 USB 제조사·제품 식별자(VID:PID)로 표시한다. 알려진 제조사는 이름을 덧붙인다(ST, FTDI, Silicon Labs, WCH, Arduino 등). 장치를 뽑으면 뷰어가 스스로 연결을 닫고 로그에 알린다.

"명령(Command)" 줄은 보드로 문자열을 보낸다. 문자열을 입력하고 **Enter**를 누르거나 [전송] 버튼을 누른다. 시리얼이 연결된 동안에만 입력할 수 있다.

**표 4C.** 명령 전송

| 항목 | 동작 |
|---|---|
| 줄 끝 문자 | LF(`\n`, 기본), CR+LF(`\r\n`), CR(`\r`), 없음 중에서 고른다. 입력한 문자열 뒤에 붙는다. |
| 빈 줄 | 줄 끝 문자를 고른 상태에서 Enter만 누르면 줄 끝 문자만 보낸다. |
| 기록(History) | 위·아래 방향키로 이전 명령을 불러온다. |
| 로그 | 전송할 때마다 `TX> 문자열 [LF] (n B)`로 기록한다. 보드의 응답이나 에코는 일반 수신 경로로 들어온다. |
| 인코딩 | UTF-8 문자열. 이진 명령은 지원하지 않는다. |

> 명령을 읽으려면 펌웨어에 UART 수신 처리(예: 인터럽트 또는 DMA 수신과 줄 버퍼)가 있어야 하며, 같은 줄 끝 문자를 사용해야 한다. 보드가 숫자 줄이 아닌 문자열을 보내면 로그 줄로 표시된다.

## 4. 대역폭 계산

UART는 1바이트를 10비트(시작 1 + 데이터 8 + 정지 1)로 보내므로 초당 전송 가능 바이트는 보레이트의 1/10이다. 안정적인 운용을 위해 사용률을 50 % 이하로 설계한다.

$$
R_{\text{byte}} = \frac{\text{baud}}{10}, \qquad
\text{load} = \frac{N_{\text{ch}} \cdot f_s \cdot B_{\text{sample}}}{R_{\text{byte}}} \tag{1}
$$

**표 1.** 구성별 대역폭 예

| 구성 | 데이터율 | 115200 baud 사용률 | 921600 baud 사용률 |
|---|---:|---:|---:|
| 텍스트 3채널, 4자리, 500 Hz | 7.5 kB/s | 65 % | 8 % |
| 바이너리 3채널 int16, 500 Hz, NS=50 | 약 3.2 kB/s | 28 % | 3.5 % |
| 텍스트 8채널, 4자리, 1 kHz | 약 40 kB/s | 불가능 | 43 % |
| 바이너리 8채널 int16, 1 kHz | 약 16 kB/s | 불가능 | 17 % |

> 표의 값은 샘플 줄 평균 길이를 가정한 추정치이다. 실제 값은 자릿수와 부호에 따라 달라지므로 `vp.sent_bytes`로 확인한다.

## 5. 바이너리 프로토콜 (뷰어 M2 v11 이상)

### 5.1 패킷 구조

모든 다중 바이트 값은 리틀 엔디언(Little-endian, 낮은 바이트 먼저)이다.

| 오프셋 | 크기 | 필드 | 값 |
|---:|---:|---|---|
| 0 | 1 | SYNC0 | 0xA5 |
| 1 | 1 | SYNC1 | 0x5A |
| 2 | 1 | VER | 0x01 |
| 3 | 1 | TYPE | 0x01 스트림, 0x02 프레임 |
| 4 | 2 | LEN | 본문(BODY) 길이 |
| 6 | LEN | BODY | 아래 표 |
| 6+LEN | 2 | CRC16 | VER부터 BODY 끝까지 |

CRC는 CRC-16/CCITT-FALSE(다항식 0x1021, 초기값 0xFFFF, 비트 반전 없음, 최종 XOR 없음)이다. 검사값은 문자열 `"123456789"`에 대해 0x29B1이다.

### 5.2 스트림(Stream) 패킷

연속 파형을 묶음(Block)으로 보낸다.

| 오프셋 | 크기 | 필드 | 설명 |
|---:|---:|---|---|
| 6 | 1 | SRC | 소스 번호 0~7 |
| 7 | 1 | NCH | 채널 수 1~16 |
| 8 | 1 | DTYPE | 0 int16, 1 uint16, 2 int32, 3 float32 |
| 9 | 1 | RSV | 0 |
| 10 | 2 | SEQ | 소스별 패킷 순번 |
| 12 | 2 | NS | 묶음의 샘플 수 |
| 14 | 4 | FS | 표본화율 [Hz], float32 |
| 18 | ... | DATA | 인터리브(Interleave): s0c0, s0c1, ..., s1c0, ... |

패킷 전체 크기는 `6 + 12 + NCH·NS·크기 + 2` 바이트이다. 3채널, NS=50, int16이면 320 바이트이다.

### 5.3 프레임(Frame) 패킷

스펙트럼처럼 한 번에 하나의 곡선을 보낸다. x[i] = X0 + i·DX이다.

| 오프셋 | 크기 | 필드 | 설명 |
|---:|---:|---|---|
| 6 | 1 | SRC | 소스 번호 |
| 7 | 2 | FID | 프레임 번호 |
| 9 | 1 | KIND | 0 시간, 1 크기, 2 전력, 3 기타 |
| 10 | 1 | DTYPE | 스트림과 같다. |
| 11 | 1 | XUNIT | 0 인덱스, 1 초, 2 Hz |
| 12 | 2 | N | 점 수 (최대 4096) |
| 14 | 4 | X0 | 시작 x값, float32 |
| 18 | 4 | DX | x 간격, float32 |
| 22 | ... | DATA | N개의 값 |

### 5.4 보내기 함수

```c
/* 스트림: 50샘플씩 묶어서 보낸다. */
static int16_t block[50 * 3];
static uint8_t txbin[VP_PACKET_SIZE_STREAM(3u, 50u, 2u)];   /* 320 byte */

vp_hal_init(&g_vp, &huart2, txbin, sizeof txbin);
vp_send_stream(&g_vp, 0 /*src*/, 3 /*nch*/, VP_DT_INT16, 50 /*ns*/, 500.0f, block);

/* 프레임: 스펙트럼 256점 */
uint16_t fid = vp_new_fid(&g_vp);
vp_send_frame(&g_vp, 0, fid, VP_KIND_MAG, VP_DT_FLOAT32, VP_XUNIT_HZ,
              256, 0.0f, 0.9765625f, mag);
```

> 바이너리를 쓸 때는 `vp_hal_init`에 최대 패킷 크기 이상의 버퍼를 직접 넘겨야 한다. 내장 버퍼(1100 바이트)는 텍스트 한 줄과 작은 패킷용이다. 크기 계산에는 `VP_PACKET_SIZE_STREAM`, `VP_PACKET_SIZE_FRAME` 매크로를 쓴다.

### 5.5 뷰어의 처리 규칙

| 상황 | 뷰어의 동작 |
|---|---|
| 줄 시작에서 0xA5를 만남 | 바이너리 패킷으로 조립한다. 본문에 0x0A가 있어도 길이로 끝을 판단한다. |
| 머리 이상(VER, TYPE, LEN) | 오류로 세고 다음 동기 바이트(A5 5A) 또는 줄 끝까지 건너뛴 뒤 복구한다. LEN 상한은 20000 바이트이다. |
| CRC 불일치 | 패킷을 버리고 CRC 오류로 센 뒤 다음 패킷에서 복구한다. |
| SEQ가 건너뜀 | 빠진 개수를 누락(Lost)으로 세고 로그에 경고한다. 시간축에 빈 구간을 넣지는 않는다. |
| 여러 SRC | 처음 받은 SRC만 표시하고 나머지는 무시한다(뷰어가 한 번에 한 소스만 표시). |
| 스트림의 FS | 값이 바뀌면 `#fs`와 같이 처리한다(1000 Hz 초과는 패킷을 버린다). |
| 프레임(바이너리, `@F` 줄) | 검사 후 저장하고 프레임 수와 FID 누락을 센다. 스펙트럼 화면 표시는 다음 단계이다. |

## 6. 반환값과 오류 처리

| 반환값 | 의미 | 대응 |
|---|---|---|
| `VP_OK` (0) | 성공 | - |
| `VP_ERR_ARG` (-1) | NULL, 범위 밖 값, 지원하지 않는 형식 | 인자를 점검한다. |
| `VP_ERR_TOO_BIG` (-2) | 버퍼가 작거나 한계를 넘음 | 버퍼 크기 또는 NS, N을 줄인다. |
| `VP_ERR_BUSY` (-3) | 이전 전송 중이라 이번 패킷을 버림 | 정상 동작이다. 자주 나면 보레이트를 올리거나 데이터율을 줄인다. |
| `VP_ERR_WRITE` (-4) | 쓰기 함수 실패 | UART 상태를 점검한다. |
| `VP_ERR_FORMAT` (-5) | 채널 이름에 쓸 수 없는 문자 | 이름을 고친다. |

`vp_t`의 통계 필드는 다음과 같다.

| 필드 | 의미 |
|---|---|
| `sent_packets`, `sent_bytes` | 보낸 패킷 수, 바이트 수 |
| `dropped` | 전송 중이라 버린 횟수 |
| `errors` | 쓰기 실패 횟수 |
| `nonfinite`, `clipped` | NaN/무한대를 0으로 바꾼 횟수, 범위를 줄인 횟수 |

누락이 생기면 스트림은 SEQ를 올리고 프레임은 `vp_new_fid()`로 번호를 올리므로, 뷰어가 빠진 패킷을 셀 수 있다.

## 7. 포팅 설정

`viewer_proto_hal.h`의 매크로는 컴파일 옵션이나 파일 앞부분에서 바꾼다.

| 매크로 | 기본값 | 설명 |
|---|---|---|
| `VP_HAL_HEADER` | `"main.h"` | MCU 계열 HAL 헤더. CubeMX의 `main.h`가 보통 포함한다. |
| `VP_HAL_USE_DMA` | 1 | 1이면 DMA, 0이면 차단(Blocking) 전송이다. |
| `VP_HAL_TX_TIMEOUT_MS` | 100 | 차단 전송의 제한 시간이다. |
| `VP_HAL_TXBUF_SIZE` | 1100 | 내장 송신 버퍼 크기이다. |

### 7.1 DMA 사용 시 규칙

- 전송 중인지는 `huart->gState != HAL_UART_STATE_READY`로 판단한다.
- UART global interrupt를 반드시 켠다. HAL은 DMA 전송 뒤 이 인터럽트에서 `gState`를 READY로 되돌리므로, 끄면 첫 전송 이후의 줄이 모두 버려진다.
- 한 줄을 보낸 직후에 다음 줄이나 헤더를 보내면 `VP_ERR_BUSY`이다. 샘플 중간에 헤더를 다시 보낼 때는 이전 전송이 끝난 뒤에 부른다.

```c
while (huart2.gState != HAL_UART_STATE_READY) { }   /* 이전 전송 완료 대기 */
vp_text_header(&g_vp, names, 3, 500);
```

- 전송 중에는 `txbuf`를 건드리지 않고 그 패킷을 버린다. 이 규칙은 라이브러리가 지킨다.
- Cortex-M7(STM32F7, H7)은 데이터 캐시 때문에 DMA 전에 캐시를 비워야 한다(`SCB_CleanDCache_by_Addr`). 또는 버퍼를 비캐시 영역에 둔다.
- 라이브러리는 스레드 안전(Thread-safe)하지 않고 인터럽트 서비스 루틴(ISR)에서 호출할 수 없다. 인터럽트에서는 플래그나 링 버퍼(Ring buffer)에 값을 넣고 메인 루프에서 보낸다.

## 8. PC 자체 시험

STM32 없이 라이브러리 동작을 확인한다.

```bash
gcc -std=c99 -Wall -Wextra -Wpedantic -fsanitize=address,undefined \
    viewer_proto.c viewer_proto_test.c -lm -o vp_test
./vp_test            # "ALL OK: 61/61 passed"가 나오면 정상이다.
./vp_test out        # out_text.txt, out_stream.bin, out_frame.bin을 만든다.
```

## 9. 문제 해결

| 증상 | 원인 | 조치 |
|---|---|---|
| 뷰어에 아무것도 안 나온다. | 보레이트 불일치, 포트 선택 오류 | 양쪽 보레이트를 같게 하고 ST-LINK 포트를 다시 선택한다. |
| DMA 전송에서 첫 줄만 들어오고 멈춘다. | UART global interrupt가 꺼져 있다. | CubeMX의 NVIC에서 켜고 코드를 다시 생성한다. |
| 글자가 깨져 보인다. | 보레이트 불일치 또는 바이너리 패킷을 M1에 전송 | 보레이트를 확인하고 텍스트 방식으로 보낸다. |
| 채널 수가 계속 바뀐다. | 줄마다 값의 개수가 다름 | 항상 같은 개수의 값을 보낸다. |
| `#fs`가 무시된다. | 1000 Hz 초과 | 1000 Hz 이하로 한다. |
| 그래프가 끊기거나 늦다. | 대역폭 초과(`dropped`가 증가) | 4절의 식으로 계산하여 보레이트를 올리거나 채널, fs를 줄인다. |
| 로그가 숫자처럼 처리된다. | 로그가 숫자로 시작 | `vp_text_log`가 `log: `를 자동으로 붙이므로 직접 `printf`를 쓰지 않는다. |
| 입력창이 자꾸 풀린다(v09 이하). | 헤더를 반복 전송 | 뷰어를 v10 이상으로 올리거나 헤더를 시작 시 한 번만 보낸다. |
| 상태줄의 CRC 오류가 늘어난다. | 보레이트 오차, 배선 잡음, 버퍼 덮어쓰기 | 보레이트와 클럭 설정을 점검하고 DMA 전송 중 버퍼를 건드리지 않는지 확인한다. |
| 상태줄의 누락이 늘어난다. | 대역폭 초과로 패킷을 버림(`dropped`) | 4절의 식으로 계산하여 보레이트를 올리거나 데이터율을 줄인다. |

## 10. 알려진 한계

- 뷰어는 바이너리 스트림 누락 구간을 시간축에 빈 구간으로 채우지 않는다. 프레임(스펙트럼)의 화면 표시는 다음 단계이다.
- 텍스트 실수 변환은 `float` 정밀도(유효 숫자 약 7자리)를 넘지 못한다.

## 부록 A. 용어표

| 한글 | 영문 |
|---|---|
| 표본화율 | Sampling frequency |
| 보레이트 | Baud rate |
| 대역폭 | Bandwidth |
| 리틀 엔디언 | Little-endian |
| 직접 메모리 접근 | DMA (Direct Memory Access) |
| 순환 중복 검사 | CRC (Cyclic Redundancy Check) |
| 인터리브 | Interleave |
| 링 버퍼 | Ring buffer |
| 인터럽트 서비스 루틴 | ISR (Interrupt Service Routine) |
| 하드웨어 추상화 계층 | HAL (Hardware Abstraction Layer) |
| 펌웨어 | Firmware |
