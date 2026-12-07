# 검증 결과

검증일: 2026-12-07 (KST)

## 환경과 명령

Windows, MinGW-w64 GCC 15.2.0, Python 3.14.8에서 실행했다.

```powershell
g++ -std=c++17 -O2 -static -Wall -Wextra -Wpedantic assembler.cpp -o assembler.exe
python tests/test_assembler.py ./assembler.exe
python scripts/build_examples.py ./assembler.exe
```

컴파일 경고는 없었다. 자동 테스트는 16개 모두 통과했다. 실제 출력은 [test-log.txt](test-log.txt), [examples-log.txt](examples-log.txt)에 있다.

## 테스트 범위

| 항목 | 검사 내용 | 결과 |
|---|---|---|
| 실제 명령 56개 | opcode, 레지스터, funct3/funct7, 즉시값 역해석 및 고정 기계어 | 통과 |
| 알려진 기계어 | sw, beq, nop, ret | 통과 |
| li | 경계 15개와 seed 고정 난수 300개를 간단 실행기로 실행 | 통과 |
| la | 양수/음수 PC 상대 주소와 lo 부호 보정 | 통과 |
| 분기/점프 | 각 경계 2개 및 난수 40개씩을 인코딩 후 역해석 | 통과 |
| 가상 명령 | 25가지 치환을 실제 명령 결과와 비교 | 통과 |
| 통합 실행 | la, li, call/ret, 반복 분기, mul, load/store | 통과 |
| 섹션 | 섹션 재진입, 16바이트 배치, 큰 align, bss 제외 | 통과 |
| 데이터·문자열 | signed/unsigned 경계, little-endian, 이스케이프, 문자열 속 구분자 | 통과 |
| 심볼 | equ 전방 상수 참조, forward li, 중복·순환·미정의 | 통과 |
| 오류 입력 | 47가지 잘못된 입력, 종료 코드·줄 번호·파일 미생성 | 통과 |
| CLI | 기본 출력 이름, no-listing, 입력 덮어쓰기 거부 | 통과 |
| 제공 예제 | 수정 없이 4개 어셈블 | 통과 |

테스트 내 간단 실행기는 통합 테스트에 쓰는 일부 명령만 실행한다. CPUlator나 완전한 RV32IM 에뮬레이터를 대신하지 않는다. 인코딩 역해석과 가상 명령 치환 비교 역시 독립 툴체인 검증을 대신하지 않는다.

## 예제 결과

| 예제 | 내용 | bin 크기 | 참고 저장소와 비교 |
|---|---|---:|---|
| 1 | 스톱워치 | 716 bytes | 바이너리 전체 일치 |
| 2 | 반응 속도 측정기 | 796 bytes | 바이너리 전체 일치 |
| 3 | VGA 공 튀기기 | 884 bytes | 이번 작업에서는 비교하지 않음 |
| 4 | 명령 해석기 | 2380 bytes | 이번 작업에서는 비교하지 않음 |

참고 대상은 [locket0115/RV32IM-Assembler](https://github.com/locket0115/RV32IM-Assembler)의 output 디렉터리이며, 해당 출력의 파일 커밋은 `6ee1a3e90afeb223b3cbe85702bc8ac8e50547f8`로 표시되었다. [reference-check.json](reference-check.json)에 SHA-256과 실제 비교 결과를 기록했다.

제공 소스의 파일 크기는 순서대로 8581, 8441, 9544, 18665 bytes로 첨부 원본 메타데이터와 같다. 파일 해시는 [manifest.json](manifest.json)에 있다. 주석과 로직을 수정하지 않고 파일 이름의 (1)만 제거했다.

## 별도 LLVM 검증

```sh
python tests/verify_llvm.py ./assembler
```

clang의 RISC-V 타깃과 llvm-objcopy가 있으면 tests/real.s의 56개 명령을 독립적으로 어셈블해 224바이트 전체를 비교한다. 이 스크립트는 제공 예제 전체를 LLVM과 비교하는 도구가 아니다. 이번 환경에는 필요한 도구가 없어 SKIP 처리되었으며 LLVM 비교 통과를 주장하지 않는다. GitHub Actions의 별도 작업에서 실행하도록 설정했다.

## 남은 제출 확인

CPUlator의 raw binary 로드 및 실제 장치 동작은 아직 확인하지 않았다. 예제 2개를 직접 빌드하고, 생성한 bin을 0x10000에 로드하여 PC를 설정한 뒤 실행하는 시연 영상과 링크가 필요하다. [demo.md](demo.md)에 절차와 확인 항목을 정리했다.

바이너리가 생성된 것과 장치 프로그램이 의도대로 실행되는 것은 다른 검증 단계다. 위 결과는 실제 수행한 범위까지만 기록했다.
