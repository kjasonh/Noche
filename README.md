# noche

정적 타입 → 동적 타입 확장을 목표로 하는 토이 프로그래밍 언어.
C++로 만든 트리워킹 인터프리터.

## 진행 상황

- [x] Lexical Analysis (Lexer)
- [x] Syntax Analysis (Recursive Descent Parser, AST, AST Printer)
- [x] Semantic Analysis (Symbol Table, Type Checker)
- [x] Interpreter (Tree-walking Evaluator)
- [x] 마무리 (내장함수 `print`, 런타임 에러 line 번호)

**핵심 파이프라인 완성.** 이후는 전부 선택 확장 과제:
- [ ] (선택) 배열/딕셔너리 등 복합 타입
- [ ] (선택) REPL 모드
- [ ] (선택) LLVM 백엔드로 실제 기계어 생성 (컴파일러화)
- [ ] (선택) 모든 경로에서 return 보장하는지 control-flow 분석

## 디렉토리 구조

```
noche/
├── include/
│   ├── lexer/
│   │   ├── token.h
│   │   └── lexer.h
│   ├── parser/
│   │   ├── ast.h
│   │   ├── parser.h
│   │   └── ast_printer.h
│   ├── semantic/
│   │   ├── symbol_table.h
│   │   └── type_checker.h
│   └── interpreter/
│       ├── value.h
│       ├── environment.h
│       └── interpreter.h
├── src/
│   ├── lexer/
│   │   ├── token.cpp
│   │   └── lexer.cpp
│   ├── parser/
│   │   ├── parser.cpp
│   │   └── ast_printer.cpp
│   ├── semantic/
│   │   ├── symbol_table.cpp
│   │   └── type_checker.cpp
│   ├── interpreter/
│   │   ├── value.cpp
│   │   ├── environment.cpp
│   │   └── interpreter.cpp
│   └── main.cpp        # 진입점이라 최상위에 유지
├── examples/
│   └── factorial.nch
├── Makefile
└── README.md
```

각 폴더가 파이프라인 한 단계씩과 정확히 대응됩니다: `lexer/` → 어휘 분석, `parser/` → 구문 분석, `semantic/` → 의미 분석(타입체크), `interpreter/` → 실행.

## 빌드 & 실행

```bash
make            # build/noche 생성
make run        # 빌드 후 바로 실행
make clean      # build/ 삭제
```

`src/` 에 새 `.cpp` 파일을 추가하면 Makefile 수정 없이 자동으로 빌드에 포함됩니다.

## 언어 스펙 요약

- 타입: `int`, `float`, `bool`, `string` (명시적 타입 표기 필수, 추론 없음)
- 변수: `let name: type = value;`
- 함수: top-level만 지원 (1급 함수/클로저 없음)
- 블록: 중괄호 `{ }` 필수
- 조건문/반복문: 괄호 없음 (`if cond { }`, `while cond { }`)
- 세미콜론 항상 필수, 암시적 형변환 없음
- 내장 함수: `print(a, b, ...)` — 인자를 공백으로 이어붙여 출력 (개수/타입 제한 없음)
