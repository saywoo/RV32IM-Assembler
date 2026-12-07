# RV32IM Assembler

시스템소프트웨어 과제용 C++ 어셈블러. `.s` 파일 하나를 읽어 CPUlator RISC-V DE10-Lite에서 사용할 raw binary와 리스팅을 만듭니다.

## 빌드와 실행

C++17 환경에서 작성했습니다.

```sh
g++ -std=c++17 -O2 -Wall -Wextra -Wpedantic assembler.cpp -o assembler
./assembler examples/asm_example1.s -o output/asm_example1.bin
python tests/test_assembler.py ./assembler
```

Windows PowerShell:

```powershell
g++ -std=c++17 -O2 -static -Wall -Wextra -Wpedantic assembler.cpp -o assembler.exe
./assembler.exe examples/asm_example1.s -o output/asm_example1.bin
python tests/test_assembler.py ./assembler.exe
```

테스트와 예제 일괄 실행에 Python을 사용했습니다.

예제 전체 재생성:

```sh
python scripts/build_examples.py ./assembler
```

## 파일 구성

| 경로                                               | 내용                                               |
| -------------------------------------------------- | -------------------------------------------------- |
| [assembler.cpp](assembler.cpp)                     | 파싱, 주소 계산, 가상 명령 확장, 인코딩, 파일 출력 |
| [examples](examples)                               | 과제에서 제공한 어셈블리 예제 4개                  |
| [output](output)                                   | 이 구현으로 생성한 예제별 `.bin`과 `.lst`          |
| [tests/test_assembler.py](tests/test_assembler.py) | 인코딩·경계값·실행·오류 처리 테스트                |
| [tests/real.s](tests/real.s)                       | 실제 명령 56개를 한 번씩 사용하는 테스트 입력      |
| [tests/verify_llvm.py](tests/verify_llvm.py)       | 선택적 LLVM 교차 검증                              |
| [docs/design.md](docs/design.md)                   | 자료구조, 함수 역할, 인코딩과 메모리 배치          |
| [docs/process.md](docs/process.md)                 | 구현 과정과 테스트에서 발견한 문제                 |
| [docs/validation.md](docs/validation.md)           | 실제 검증 결과와 남은 확인 항목                    |
| [docs/prompts.md](docs/prompts.md)                 | AI 사용 및 생성·검증 지시 기록                     |
| [docs/demo.md](docs/demo.md)                       | CPUlator 실행·촬영 절차와 영상 링크 등록 위치      |
| [docs/upload.md](docs/upload.md)                   | GitHub에 올리는 방법                               |

## 구현 범위

- RV32I + M + Zicsr 및 `mret`, `wfi`: 실제 명령 56개.
- 과제의 가상 명령과 예제에 필요한 `csrs`, `bltz`, `bgtz` 등.
- `.text`, `.data`, `.bss`, `.globl/.global`, `.equ`, `.byte`, `.half`, `.word`, `.ascii`, `.asciz`, `.space`, `.align`.
- 10진수·16진수·2진수·문자 상수, 괄호와 정수 수식.
- 레지스터·즉시값·피연산자 수·미정의/중복 심볼 검사.

`jal label`은 `jal ra, label`로 처리한다. 제공 예제의 함수 호출 및 `ret`에 맞춘 동작이다. `call`은 과제 조건대로 단일 `jal`이며 장거리 호출로 확장하지 않습니다.

## 메모리와 출력

| 항목          | 값                                  |
| ------------- | ----------------------------------- |
| `TEXT_START`  | `0x00010000`                        |
| `_data_start` | text 끝을 16바이트 경계로 올린 주소 |
| `_bss_start`  | data 끝을 16바이트 경계로 올린 주소 |
| `_bss_end`    | bss 마지막 다음 주소                |
| `_stack_top`  | `0x00040000`                        |

`.bin`은 text + 0 패딩 + data를 리틀엔디안으로 기록한다. bss는 크기와 주소만 계산한다. bss 초기화는 실행 프로그램의 책임이다. `.lst`에는 주소, 기계어/데이터, 원본 소스, 확장 명령과 심볼 테이블을 적는다.

문법·인코딩 오류가 있으면 종료 코드 1을 반환하며 새 결과를 쓰지 않는다. 이전 실행의 출력 파일은 남아 있을 수 있으므로, 실패한 실행 뒤에는 기존 출력을 사용하지 않는다.

## 검증 상태

- 자동 테스트 16개 통과. 실제 명령 56개, 가상 명령 대응, `li` 경계·난수 315개, 분기/점프 경계와 난수, 섹션·bss, 오류 입력 검사 포함.
- 제공 예제 4개 어셈블 성공: 716 / 796 / 884 / 2380바이트.
- 참고 저장소에서 내려받은 예제 1·2의 바이너리와 바이트 단위 일치.

정확한 실행 로그는 [test-log.txt](docs/test-log.txt), [예제 결과](docs/examples-log.txt), [검증 문서](docs/validation.md)에 있다.

## 참고 자료

이 작업에서 AI를 사용했으며 지시는 [기록](docs/prompts.md)에 남겼습니다.
