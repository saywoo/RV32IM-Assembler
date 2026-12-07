# CPUlator 실행과 영상

현재 상태: **미촬영 / 영상 링크 미등록**

과제는 예제 4개 중 2개를 직접 어셈블한 뒤 로드하고 실행하는 영상을 요구한다. 예제 1과 4를 선택하면 인터럽트·HEX·UART 동작을 함께 보여 주기 좋다.

## 실행 순서

1. 터미널에서 예제를 빌드하는 장면을 보여 준다.
2. [CPUlator RISC-V DE10-Lite](https://cpulator.01xz.net/?sys=rv32-de10-lite)를 연다.
3. Memory 창의 Load/Save Memory 기능에서 생성한 raw .bin을 로드한다. 시작 주소는 `0x00010000`이다.
4. PC를 `0x00010000`으로 설정한다.
5. Disassembly의 첫 명령과 output의 lst를 비교한다.
6. 실행하고 아래 장치 동작을 보여 준다.

CPUlator의 Compile and Load만 사용하면 CPUlator 자체 어셈블러를 실행한 것이므로, 직접 만든 bin의 검증 장면으로 사용할 수 없다. 인터페이스에서 raw memory 로드 기능의 위치가 다르면 [공식 문서](https://cpulator.01xz.net/doc/)를 확인한다. 새 예제를 시험하기 전 CPU와 장치를 초기화한다.

## 예제별 확인

| 예제 | 확인할 동작 |
|---|---|
| 1 | KEY0 눌렀다 떼기: 스톱워치 시작/정지. KEY1: 초기화. HEX의 시간 변화 |
| 2 | KEY0로 시작. LEDR9가 켜진 뒤 KEY0 입력. HEX/UART 반응 시간 및 조기 입력 FAIL |
| 3 | VGA 공 이동과 벽 반사. SW2-0 속도 변경. KEY0 색 변경. KEY1 카운터 초기화 |
| 4 | UART에서 HELP, LED 0x155, HEX 1234, SW, TIMER 500, TIMER 0 입력 |

## 촬영할 명령

```powershell
./assembler.exe examples/asm_example1.s -o output/asm_example1.bin
./assembler.exe examples/asm_example4.s -o output/asm_example4.bin
```

## 영상 링크

| 예제 | 링크 |
|---|---|
| 예제 1: 스톱워치 | 촬영 후 등록 |
| 예제 4: 명령 해석기 | 촬영 후 등록 |

촬영 후 실제 확인한 동작과 영상 URL을 이 표와 README에 추가한다. 공동 제출이라면 과제 명세의 개인별 영상 조건도 확인한다.
