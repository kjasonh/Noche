#pragma once

#include "interpreter/value.h"
#include <unordered_map>
#include <string>
#include <optional>

// 변수 저장소 하나 = 스코프 하나.
// enclosing으로 바깥 스코프를 가리켜서 체인을 이룬다 (Symbol Table과 같은 구조).
//
// 중요한 설계 포인트: 함수를 호출할 때는 새 Environment의 enclosing을
// "호출 시점의 지역 환경"이 아니라 항상 "전역 환경(globals)"으로 잡는다.
// 이게 바로 우리가 정한 "1급 함수/클로저 없음" 규칙이 코드로 드러나는 지점 —
// 함수는 자신을 둘러싼 스코프의 변수를 "기억"하지 못하고, 전역 변수만 볼 수 있다.
class Environment {
public:
    explicit Environment(Environment* enclosing = nullptr);

    // 현재 스코프에 새 변수 정의 (재선언 검사는 TypeChecker가 이미 끝냈다고 가정)
    void define(const std::string& name, Value value);

    // 체인을 따라 올라가며 기존 변수를 찾아 값을 바꿈. 못 찾으면 false.
    bool assign(const std::string& name, const Value& value);

    // 체인을 따라 올라가며 값을 찾음.
    std::optional<Value> get(const std::string& name) const;

private:
    Environment* enclosing_;
    std::unordered_map<std::string, Value> values_;
};
