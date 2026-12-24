#include "semantic/symbol_table.h"

std::string valueTypeToString(ValueType type) {
    switch (type) {
        case ValueType::INT: return "int";
        case ValueType::FLOAT: return "float";
        case ValueType::BOOL: return "bool";
        case ValueType::STRING: return "string";
        case ValueType::VOID: return "void";
        case ValueType::UNKNOWN: return "<unknown>";
    }
    return "<unknown>";
}

SymbolTable::SymbolTable() {
    pushScope(); // 최상위(전역) 스코프 하나는 항상 존재
}

void SymbolTable::pushScope() {
    scopes_.emplace_back();
}

void SymbolTable::popScope() {
    if (!scopes_.empty()) scopes_.pop_back();
}

bool SymbolTable::declare(const std::string& name, ValueType type) {
    auto& current = scopes_.back();
    if (current.find(name) != current.end()) {
        return false; // 같은 스코프에 이미 선언됨
    }
    current[name] = type;
    return true;
}

std::optional<ValueType> SymbolTable::lookup(const std::string& name) const {
    // 안쪽 스코프(벡터 뒤쪽)부터 바깥쪽(앞쪽)으로 검색
    for (auto it = scopes_.rbegin(); it != scopes_.rend(); ++it) {
        auto found = it->find(name);
        if (found != it->end()) {
            return found->second;
        }
    }
    return std::nullopt;
}
