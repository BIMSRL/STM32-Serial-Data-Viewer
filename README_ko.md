# STM32 시리얼 데이터 뷰어 (Serial Data Viewer)

[English](README.md)

STM32 마이크로컨트롤러가 시리얼(UART)로 보내는 신호를 그래프로 보여 주는 **웹 뷰어**(설치 없는 단일 HTML 파일)와, 펌웨어 쪽에서 데이터를 만들어 보내는 **C 라이브러리**(`viewer_proto`)이다. KKU-BME의 의공종합설계및실습(STM32, VS Code 기반 교육) 교과목을 위해 개발하였다.

- **뷰어:** HTML 파일 하나, 순수 JavaScript, 외부 라이브러리 없음, 오프라인 동작. 웹 시리얼(Web Serial API, 데스크톱 Chrome 또는 Edge)을 쓴다. 한국어/영어 전환을 지원한다. 스트립 패널(롤, 스윕), 프레임 보기 패널, 채널별 배율·오프셋·단위, ADC 코드의 전압 변환, CSV 기록(원시값 또는 변환값), 시리얼 포트 표시, 보드로 문자열을 보내는 명령 입력 기능을 갖추었다.
- **펌웨어 라이브러리:** 표준 C99 핵심부(하드웨어 무관, PC에서 시험 가능)와 STM32 HAL UART 계층(DMA 또는 차단 전송)으로 이루어진다.
- **프로토콜:** 사람이 읽을 수 있는 텍스트 줄, 또는 CRC-16과 누락 계수를 갖춘 바이너리 패킷. 한 연결에서 섞어 보낼 수 있다.

![ECG, PPG, 가속도 모의 신호를 롤과 스윕 스트립 패널로 표시하는 시리얼 데이터 뷰어](images/viewer_ko.png)

*뷰어 M2 v15에서 내장 ECG / PPG / 가속도 시뮬레이터를 실행한 화면이다. 위는 채널별 개별 창의 롤(Roll) 패널, 아래는 한 창에 겹친 스윕(Sweep) 패널이다.*

> **상태.** 내장 시뮬레이터, 모의 시리얼 포트, PC에서 만든 패킷, 실제 STM32 보드로 검증하였다. 뷰어 v15부터 프레임(시간 파형, 스펙트럼)을 프레임 보기 패널에 그린다. 자세한 내용은 [`docs/ko/revision_history.md`](docs/ko/revision_history.md)를 본다.

## 저장소 구성

```text
.
├── viewer/
│   ├── serial_data_viewer_M2_v15.html      # 뷰어 (시뮬레이터, 텍스트 + 바이너리 파서, 프레임 보기)
│   └── serial_connection_test_v06.html     # 최소 Web Serial 연결 시험 페이지
├── firmware/
│   ├── viewer_proto/                       # C 라이브러리, 영문 주석
│   └── ko/viewer_proto/                    # 같은 코드, 한국어 주석
├── docs/
│   ├── en/   protocol_user_guide.md, detailed_spec.md, revision_history.md
│   └── ko/   (같은 문서의 한국어 원본)
└── LICENSE
```

## 빠른 시작

### 1. 하드웨어 없이 뷰어 써 보기

1. 최신 브라우저에서 `viewer/serial_data_viewer_M2_v15.html`을 연다.
2. 내장 시뮬레이터(정현파 + 잡음 또는 ECG/PPG 유사 파형)를 시작하고 스트립 차트를 확인한다.
3. 화면 구석의 **EN/KO** 버튼으로 언어를 바꾼다. 주소 뒤에 `?lang=en` 또는 `?lang=ko`를 붙여 지정할 수도 있다.

### 2. 실제 보드 연결

1. `firmware/ko/viewer_proto/`의 `viewer_proto.{h,c}`와 `viewer_proto_hal.{h,c}`를 STM32 프로젝트에 복사한다.
2. 3채널 500 Hz를 텍스트로 보낸다.

   ```c
   #include "viewer_proto_hal.h"
   extern UART_HandleTypeDef huart2;
   static vp_t g_vp;

   static const char *const names[3] = { "ECG", "PPG", "ACC" };
   vp_hal_init(&g_vp, &huart2, NULL, 0);
   vp_text_header(&g_vp, names, 3, 500);          /* 시작할 때 한 번 */

   int16_t v[3] = { ecg, ppg, acc };
   vp_text_sample_i16(&g_vp, v, 3);               /* 샘플마다, 예: "123,-456,789\n" */
   ```

3. Chrome 또는 Edge에서 뷰어를 열고 연결 버튼으로 ST-LINK 포트를 고른 뒤 같은 보레이트(Baud rate)로 맞춘다. 채널 이름과 fs가 자동으로 나타난다.

자세한 사용법, 대역폭 계산, 바이너리 패킷, 문제 해결은 [`docs/ko/protocol_user_guide.md`](docs/ko/protocol_user_guide.md)에 있다.

### 3. PC에서 라이브러리 시험

```bash
cd firmware/ko/viewer_proto
gcc -std=c99 -Wall -Wextra -Wpedantic -fsanitize=address,undefined \
    viewer_proto.c viewer_proto_test.c -lm -o vp_test
./vp_test            # "ALL OK: 61/61 passed"가 나오면 정상이다.
```

## 프로토콜 요약

| 종류 | 형식 | 예 |
|---|---|---|
| 샘플 줄 | 쉼표로 구분한 숫자 | `123,-456,789` |
| 채널 이름 | `#names,...` | `#names,ECG,PPG,ACC` |
| 표본화율 | `#fs,Hz` (1~1000) | `#fs,500` |
| 로그 줄 | 그 밖의 ASCII 줄 | `boot ok` |
| 바이너리 패킷 | `A5 5A`, VER, TYPE, LEN, BODY, CRC-16/CCITT-FALSE | 스트림(`0x01`) 또는 프레임(`0x02`) |

헤더 줄은 생략해도 된다. 쉼표로 구분한 숫자만 샘플마다 한 줄씩 보내도 표시된다(채널 이름은 `CH1`, `CH2`, ..., fs는 툴바의 수동 입력값). 사용설명서 3.5절을 본다.

115200 baud의 UART는 약 11.5 kB/s를 전송하므로, 텍스트 3채널 500 Hz(사용률 약 65 %)가 실용적인 한계에 가깝다. 더 많은 데이터는 바이너리 패킷이나 더 높은 보레이트를 쓴다. 사용설명서 4절을 본다.

## 문서

| 문서 | 영문 | 한국어 |
|---|---|---|
| 프로토콜 사용설명서 | [docs/en/protocol_user_guide.md](docs/en/protocol_user_guide.md) | [docs/ko/protocol_user_guide.md](docs/ko/protocol_user_guide.md) |
| 상세 스펙 (초기 설계, v0) | [docs/en/detailed_spec.md](docs/en/detailed_spec.md) | [docs/ko/detailed_spec.md](docs/ko/detailed_spec.md) |
| 개정 이력과 현재 상태 | [docs/en/revision_history.md](docs/en/revision_history.md) | [docs/ko/revision_history.md](docs/ko/revision_history.md) |

## 알려진 한계

- `file://`로 연 페이지에서 Web Serial이 동작하는지는 사용할 PC에서 확인해야 한다. 동작하지 않으면 `localhost` 또는 HTTPS로 제공한다.
- 프레임 보기는 소스(SRC)마다 가장 최근 프레임 하나만 그린다. 프레임 이력과 커서 측정은 아직 없다.
- 누락된 바이너리 패킷은 세기만 하고 시간축을 메우지 않으며, 처음 SRC만 표시한다.
- Chromium에서만 시험하였다.

## 저자

이정환 (JeongWhan Lee, KKU-BME)

## 라이선스

MIT 라이선스이다. [LICENSE](LICENSE)를 본다.
