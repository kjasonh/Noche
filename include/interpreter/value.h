#pragma once

#include <variant>
#include <string>
#include <cstdint>

// 런타임에 실제로 돌아다니는 값.
// monostate는 "값 없음" (예: 반환 타입이 없는 함수를 호출한 결과) 표현용.
//
// 참고: 이건 AST 노드가 아니라 순수 데이터라서 std::variant를 써도
// Expression Problem(OOP vs ADT 트레이드오프)과는 무관함.
using Value = std::variant<std::monostate, int64_t, double, bool, std::string>;

std::string valueToString(const Value& v);
