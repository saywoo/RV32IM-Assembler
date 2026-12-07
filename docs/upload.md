# GitHub 업로드

ZIP의 RV32IM-Assembler 폴더 안에 있는 파일들을 저장소 루트에 올린다. ZIP 자체만 올리면 GitHub에서 소스와 문서를 바로 읽기 어렵다.

## GitHub 웹에서 새 저장소로 올리기

1. GitHub에서 새 저장소를 만든다.
2. Add file → Upload files를 선택한다.
3. 압축을 푼 폴더의 내용물을 올린다.
4. README와 assembler.cpp가 루트에 있는지 확인하고 커밋한다.

이미 README가 있는 저장소에 올린다면 해당 파일을 교체하게 되므로 변경 내용을 먼저 확인한다.

## 빈 새 저장소에 Git으로 올리기

새로 만든 빈 저장소의 URL을 사용한다. 아래 URL은 설명용이므로 본인 주소로 바꾼다.

```sh
git init
git add .
git commit -m "Implement RV32IM assembler"
git branch -M main
git remote add origin https://github.com/YOUR_ID/YOUR_REPO.git
git push -u origin main
```

기존 저장소를 갱신할 때는 기존 저장소를 clone한 다음 파일을 복사하고 diff를 확인한다. 기존 저장소에 새 .git 폴더를 덮어쓰거나 force push할 필요는 없다.

실행 파일과 빌드 중간물은 gitignore로 제외했다. 과제 검증용 예제 bin/lst는 output에 포함했다. 제출 전에 docs/demo.md의 실제 영상 링크를 등록한다.
