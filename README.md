# Noche

정적 타입 토이 프로그래밍 언어. C++17로 만든 트리워킹 인터프리터입니다.

Python처럼 읽기 쉬운 문법에, C처럼 엄격한 규칙(명시적 타입, 암시적 형변환 없음, 중괄호와 세미콜론 필수)을 얹었습니다.

## 목표

1. Python 스타일의 읽기 쉬운 문법
2. C의 엄격함 (정적 타입, 암시적 형변환 없음)
3. 기본 타입 (`int`, `float`, `bool`, `string`)
4. 인터프리터로 실행

## 예제

```
fn fib(n: int) -> int {
    if n <= 1 {
        return n;
    }
    return fib(n - 1) + fib(n - 2);
}

let i = 0;
while i < 5 {
    print("fib", i, "=", fib(i));
    i = i + 1;
}
```

더 많은 예제는 `examples/`와 `tests/ok/`에 있습니다. 소스 파일 확장자는 `.nch`입니다.

## 빌드 & 실행

**Linux / macOS / Git Bash (g++ 7 이상, make)**

```bash
make                                     # build/noche 생성
make run                                 # examples/factorial.nch 실행
make run FILE=path/to/program.nch        # 다른 파일 실행
make test                                # 회귀 테스트
make clean                               # build/ 삭제
```

**Windows (Visual Studio + CMake)**

1. Visual Studio에서 `파일 → 열기 → 폴더`로 이 저장소를 엽니다.
2. `빌드 → 모두 빌드`를 실행하면 `out/build/x64-Debug/noche.exe`가 생깁니다.
3. 실행: `noche.exe examples/factorial.nch`
4. Git Bash에서 테스트: `bash tests/run_tests.sh out/build/x64-Debug/noche.exe`

콘솔에서 한글 문자열이 깨지면 실행 전에 `chcp 65001`을 입력하세요.

C++17이 필요합니다. MinGW GCC 6.x처럼 오래된 컴파일러는 지원하지 않습니다.

## 언어 스펙

### 타입과 리터럴

| 타입 | 리터럴 | 비고 |
|---|---|---|
| `int` | `42`, `0` | 64비트 부호 있는 정수. 범위를 넘는 리터럴은 에러 |
| `float` | `3.14`, `0.5` | 소수점 필수 (`1e5`, `.5`, `1.`는 사용 불가) |
| `bool` | `true`, `false` | |
| `string` | `"hello"` | 이스케이프: `\n` `\t` `\"` `\\` |

암시적 형변환은 없습니다. `1 + 2.0`, `let x: float = 1;`은 타입 에러입니다.

### 변수

```
let a = 10;          // 타입은 초기값으로 추론 (int)
let b: float = 2.5;  // 타입을 명시할 수도 있음
a = a + 1;           // 대입은 같은 타입이어야 함
```

- 선언과 동시에 초기화해야 합니다.
- 같은 스코프에서 같은 이름을 다시 선언하면 에러이고, 안쪽 블록 `{ }`에서는 같은 이름을 가릴 수 있습니다(shadowing).
- 대입은 식입니다 (`a = b = 5;`).

### 연산자

높은 것부터 낮은 순서입니다.

| 우선순위 | 연산자 | 결합 | 피연산자 |
|---|---|---|---|
| 1 | `!` `-` (단항) | 오른쪽 | `bool` / 숫자 |
| 2 | `*` `/` `%` | 왼쪽 | 같은 숫자 타입 (`%`는 `int`만) |
| 3 | `+` `-` | 왼쪽 | 같은 숫자 타입 (`+`는 `string`끼리도 가능) |
| 4 | `<` `<=` `>` `>=` | 왼쪽 | 같은 숫자 타입 |
| 5 | `==` `!=` | 왼쪽 | 같은 타입 |
| 6 | `&&` | 왼쪽 | `bool` (단락 평가) |
| 7 | `\|\|` | 왼쪽 | `bool` (단락 평가) |
| 8 | `=` | 오른쪽 | |

정수 나눗셈은 0 방향으로 버립니다 (`-7 / 2 == -3`, `-7 % 3 == -1`).

### 제어문

```
if x < 0 {
    print("negative");
} else if x == 0 {
    print("zero");
} else {
    print("positive");
}

while i < 10 {
    i = i + 1;
}
```

- 조건식에 괄호를 쓰지 않습니다. 조건은 반드시 `bool`입니다.
- 본문은 항상 `{ }` 블록이어야 합니다 (한 줄 생략형 없음).

### 함수

```
fn add(a: int, b: int) -> int {
    return a + b;
}

fn greet(name: string) {       // 반환 타입을 생략하면 void
    print("hello", name);
}
```

- 함수는 최상위에서만 선언할 수 있습니다 (중첩 함수, 1급 함수, 클로저 없음).
- 매개변수 타입은 필수입니다. 반환 타입은 `->`로 씁니다.
- 선언 순서와 상관없이 호출할 수 있습니다 (상호 재귀 가능).
- 반환 타입이 있는 함수는 모든 실행 경로가 `return`으로 끝나야 합니다. `while`은 반환하지 않는 것으로 계산하고, `if`는 `else`까지 모두 반환할 때만 반환하는 것으로 봅니다.
- 함수 안에서는 자기 매개변수, 지역 변수, 그리고 함수 선언보다 **앞에서 선언된** 전역 변수를 쓸 수 있습니다.
- 호출 깊이는 최대 1000입니다. 넘으면 런타임 에러입니다.

### 내장 함수

`print(a, b, ...)`는 인자를 공백으로 이어 붙여 한 줄로 출력합니다. 인자 개수와 타입에는 제한이 없지만, `void` 값은 출력할 수 없습니다. `float`는 최대 6자리 유효숫자로 출력됩니다 (`1000000.0` → `1e+06`, `100.0` → `100`).

### 주석

```
// 한 줄 주석
/* 블록 주석 (중첩 불가) */
```

### 문법 (EBNF)

```
program     := declaration* EOF
declaration := varDecl | funDecl | statement        // funDecl은 최상위에서만
varDecl     := "let" IDENT (":" type)? "=" expression ";"
funDecl     := "fn" IDENT "(" params? ")" ("->" type)? block
params      := param ("," param)*
param       := IDENT ":" type
type        := "int" | "float" | "bool" | "string"

statement   := exprStmt | ifStmt | whileStmt | returnStmt | block
exprStmt    := expression ";"
ifStmt      := "if" expression block ("else" (ifStmt | block))?
whileStmt   := "while" expression block
returnStmt  := "return" expression? ";"
block       := "{" (varDecl | statement)* "}"

expression  := assignment
assignment  := IDENT "=" assignment | logic_or
logic_or    := logic_and ("||" logic_and)*
logic_and   := equality ("&&" equality)*
equality    := comparison (("==" | "!=") comparison)*
comparison  := term ((">" | ">=" | "<" | "<=") term)*
term        := factor (("+" | "-") factor)*
factor      := unary (("*" | "/" | "%") unary)*
unary       := ("!" | "-") unary | call
call        := primary ("(" arguments? ")")*        // 호출 대상은 함수 이름만
arguments   := expression ("," expression)*
primary     := INT | FLOAT | STRING | "true" | "false" | IDENT | "(" expression ")"
```

## 에러

실행 전에 어휘 → 구문 → 타입 단계를 차례로 검사하고, 한 단계에서 에러가 나면 그 단계의 에러를 모두 모아서 출력한 뒤 종료 코드 1로 끝납니다. 런타임 에러도 종료 코드 1입니다.

```
--- Type errors ---
[line 3] type error: variable 'a' is declared as int but its initializer is float.

--- Runtime error ---
[line 2] runtime error: integer division by zero.
```

| 단계 | 형식 | 예 |
|---|---|---|
| Lexer | `line N: error: ...` | 닫히지 않은 문자열, 범위를 넘는 리터럴 |
| Parser | `[line N] error: at 'x': ...` | 빠진 `;`, 잘못된 문법 |
| Type checker | `[line N] type error: ...` | 타입 불일치, 정의되지 않은 변수, return 누락 |
| Runtime | `[line N] runtime error: ...` | 0으로 나누기, 호출 깊이 초과 |

## 알려진 제약

- `int`의 덧셈, 곱셈, 단항 `-` 오버플로는 조용히 값이 돌아갑니다 (wraparound). `INT64_MIN / -1`만 런타임 에러입니다.
- 식별자는 ASCII 영문, 숫자, `_`만 쓸 수 있습니다. 문자열 리터럴 안의 한글은 정상 동작합니다.
- 매우 깊게 중첩된 식이나 아주 긴 `else if` 체인은 C++ 스택을 넘길 수 있습니다 (예: `1+1+...` 항 수천 개).
- `for` 문, 배열, 사용자 정의 타입은 아직 없습니다.

## 디렉토리 구조

```
Noche/
├── include/
│   ├── lexer/         token.h, lexer.h
│   ├── parser/        ast.h, parser.h, ast_printer.h
│   ├── semantic/      symbol_table.h, type_checker.h
│   └── interpreter/   value.h, environment.h, interpreter.h
├── src/
│   ├── lexer/         token.cpp, lexer.cpp
│   ├── parser/        parser.cpp, ast_printer.cpp
│   ├── semantic/      symbol_table.cpp, type_checker.cpp
│   ├── interpreter/   value.cpp, environment.cpp, interpreter.cpp
│   └── main.cpp       진입점
├── examples/          예제 프로그램 (.nch)
├── tests/
│   ├── run_tests.sh   회귀 테스트 러너
│   ├── ok/            정상 실행 케이스 (+ .expected)
│   └── err/           에러 케이스 (+ .expected)
├── CMakeLists.txt     Visual Studio / CMake 빌드
└── Makefile           make 빌드
```

각 폴더는 파이프라인 한 단계와 대응합니다. `lexer/` → 어휘 분석, `parser/` → 구문 분석과 AST, `semantic/` → 타입 검사, `interpreter/` → 실행.

`src/`에 새 `.cpp`를 추가하면 Makefile과 CMakeLists.txt를 수정하지 않아도 자동으로 빌드에 포함됩니다.

## 테스트

`tests/ok/*.nch`는 종료 코드 0과 `.expected`와 같은 출력을, `tests/err/*.nch`는 종료 코드 1과 `.expected`와 같은 에러 출력을 내야 통과합니다. 새 기능이나 버그 수정에는 케이스를 함께 추가합니다.

```bash
bash tests/run_tests.sh [path/to/noche]    # 실행 파일 경로는 생략하면 build/noche
```

## 로드맵

- [x] Lexer, Parser, AST, Type checker, Interpreter
- [x] 안정화: 회귀 테스트, 타입 검사 보완, `else if`, 크래시 방지
- [ ] 배열
- [ ] 바이트코드 VM과 인터프리터 성능 비교
- [ ] 문법 제약 디코딩 실험 (LLM이 Noche 문법에 맞는 코드만 생성하도록)
