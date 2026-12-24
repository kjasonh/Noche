#pragma once

#include <string>
#include <vector>
#include <unordered_map>
#include <optional>

// 우리 언어가 지원하는 값의 종류.
// VOID는 "반환값 없는 함수"를 표현하는 용도로만 쓰임 (변수 타입으로는 안 씀).
enum class ValueType {
    INT, FLOAT, BOOL, STRING, VOID, UNKNOWN
};

std::string valueTypeToString(ValueType type);

// 스코프 체인(중첩 블록)을 관리하는 심볼 테이블.
// { } 블록에 들어갈 때 pushScope(), 나올 때 popScope() 호출.
// 변수 조회는 안쪽 스코프부터 바깥쪽으로 순서대로 찾는다 (lexical scoping).
class SymbolTable {
public:
    SymbolTable();

    void pushScope();
    void popScope();

    // 현재(가장 안쪽) 스코프에 새 변수 선언.
    // 같은 스코프에 이미 있으면 false 반환 (중복 선언 에러 용도).
    bool declare(const std::string& name, ValueType type);

    // 안쪽 스코프부터 바깥쪽까지 순서대로 검색.
    std::optional<ValueType> lookup(const std::string& name) const;

private:
    std::vector<std::unordered_map<std::string, ValueType>> scopes_;
};
