#include "semantic/type_checker.h"

bool TypeChecker::check(std::vector<StmtPtr>& statements) {
    errors_.clear();
    collectFunctionSignatures(statements);
    for (auto& stmt : statements) {
        stmt->accept(*this);
    }
    return errors_.empty();
}

// 함수는 top-level에서만 선언 가능하므로, 본문을 훑기 전에
// 모든 함수 시그니처를 먼저 모아둔다 -> 뒤에 선언된 함수를 앞에서 호출 가능(forward reference)
void TypeChecker::collectFunctionSignatures(const std::vector<StmtPtr>& statements) {
    for (auto& stmt : statements) {
        if (auto* fn = dynamic_cast<FuncDeclStmt*>(stmt.get())) {
            if (fn->name.lexeme == "print") {
                error(fn->name.line, "'print' 는 내장 함수 이름이라 재정의할 수 없습니다.");
                continue;
            }
            if (functions_.find(fn->name.lexeme) != functions_.end()) {
                error(fn->name.line, "함수 '" + fn->name.lexeme + "' 가 이미 정의되어 있습니다.");
                continue;
            }
            FunctionSignature sig;
            for (auto& p : fn->params) {
                sig.paramTypes.push_back(fromTypeAnnotation(p.type));
            }
            sig.returnType = fromTypeAnnotation(fn->returnType);
            functions_[fn->name.lexeme] = sig;
        }
    }
}

void TypeChecker::error(int line, const std::string& message) {
    errors_.push_back("[line " + std::to_string(line) + "] 타입 에러: " + message);
}

ValueType TypeChecker::typeOf(Expr& e) {
    e.accept(*this);
    return currentExprType_;
}

ValueType TypeChecker::fromTypeAnnotation(const TypeAnnotation& t) {
    if (!t.present) return ValueType::VOID; // 함수 반환 타입 생략 = void
    switch (t.type) {
        case TokenType::TYPE_INT: return ValueType::INT;
        case TokenType::TYPE_FLOAT: return ValueType::FLOAT;
        case TokenType::TYPE_BOOL: return ValueType::BOOL;
        case TokenType::TYPE_STRING: return ValueType::STRING;
        default: return ValueType::UNKNOWN;
    }
}

bool TypeChecker::isNumeric(ValueType t) {
    return t == ValueType::INT || t == ValueType::FLOAT;
}

// ============ 표현식 ============

void TypeChecker::visitLiteralExpr(LiteralExpr& e) {
    if (std::holds_alternative<int64_t>(e.value)) currentExprType_ = ValueType::INT;
    else if (std::holds_alternative<double>(e.value)) currentExprType_ = ValueType::FLOAT;
    else if (std::holds_alternative<bool>(e.value)) currentExprType_ = ValueType::BOOL;
    else if (std::holds_alternative<std::string>(e.value)) currentExprType_ = ValueType::STRING;
    else currentExprType_ = ValueType::UNKNOWN;
}

void TypeChecker::visitVarExpr(VarExpr& e) {
    auto found = symbols_.lookup(e.name.lexeme);
    if (!found) {
        error(e.name.line, "정의되지 않은 변수 '" + e.name.lexeme + "' 입니다.");
        currentExprType_ = ValueType::UNKNOWN;
        return;
    }
    currentExprType_ = *found;
}

void TypeChecker::visitAssignExpr(AssignExpr& e) {
    ValueType valueType = typeOf(*e.value);
    auto found = symbols_.lookup(e.name.lexeme);
    if (!found) {
        error(e.name.line, "정의되지 않은 변수 '" + e.name.lexeme + "' 에 대입할 수 없습니다.");
        currentExprType_ = ValueType::UNKNOWN;
        return;
    }
    if (*found != valueType && valueType != ValueType::UNKNOWN) {
        error(e.name.line, "변수 '" + e.name.lexeme + "' 는 " + valueTypeToString(*found) +
              " 타입인데 " + valueTypeToString(valueType) + " 값을 대입하려 합니다.");
    }
    currentExprType_ = *found;
}

void TypeChecker::visitBinaryExpr(BinaryExpr& e) {
    ValueType lt = typeOf(*e.left);
    ValueType rt = typeOf(*e.right);
    TokenType op = e.op.type;

    bool eitherUnknown = (lt == ValueType::UNKNOWN || rt == ValueType::UNKNOWN);

    switch (op) {
        case TokenType::PLUS:
            if (lt == ValueType::STRING && rt == ValueType::STRING) {
                currentExprType_ = ValueType::STRING;
                return;
            }
            if (isNumeric(lt) && lt == rt) {
                currentExprType_ = lt;
                return;
            }
            if (!eitherUnknown) {
                error(e.op.line, "'+' 는 같은 타입의 숫자끼리, 혹은 문자열끼리만 사용할 수 있습니다 (" +
                      valueTypeToString(lt) + " + " + valueTypeToString(rt) + ").");
            }
            currentExprType_ = ValueType::UNKNOWN;
            return;

        case TokenType::MINUS:
        case TokenType::STAR:
        case TokenType::SLASH:
        case TokenType::PERCENT:
            if (isNumeric(lt) && lt == rt) {
                currentExprType_ = lt;
                return;
            }
            if (!eitherUnknown) {
                error(e.op.line, "'" + e.op.lexeme + "' 는 같은 숫자 타입끼리만 사용할 수 있습니다 (" +
                      valueTypeToString(lt) + " " + e.op.lexeme + " " + valueTypeToString(rt) + "). 암시적 형변환은 없습니다.");
            }
            currentExprType_ = ValueType::UNKNOWN;
            return;

        case TokenType::LESS:
        case TokenType::LESS_EQUAL:
        case TokenType::GREATER:
        case TokenType::GREATER_EQUAL:
            if (isNumeric(lt) && lt == rt) {
                currentExprType_ = ValueType::BOOL;
                return;
            }
            if (!eitherUnknown) {
                error(e.op.line, "'" + e.op.lexeme + "' 비교는 같은 숫자 타입끼리만 가능합니다.");
            }
            currentExprType_ = ValueType::BOOL;
            return;

        case TokenType::EQUAL_EQUAL:
        case TokenType::BANG_EQUAL:
            if (lt != rt && !eitherUnknown) {
                error(e.op.line, "서로 다른 타입은 비교할 수 없습니다 (" +
                      valueTypeToString(lt) + " vs " + valueTypeToString(rt) + ").");
            }
            currentExprType_ = ValueType::BOOL;
            return;

        default:
            currentExprType_ = ValueType::UNKNOWN;
            return;
    }
}

void TypeChecker::visitLogicalExpr(LogicalExpr& e) {
    ValueType lt = typeOf(*e.left);
    ValueType rt = typeOf(*e.right);
    if ((lt != ValueType::BOOL && lt != ValueType::UNKNOWN) ||
        (rt != ValueType::BOOL && rt != ValueType::UNKNOWN)) {
        error(e.op.line, "'" + e.op.lexeme + "' 는 bool 값끼리만 사용할 수 있습니다.");
    }
    currentExprType_ = ValueType::BOOL;
}

void TypeChecker::visitUnaryExpr(UnaryExpr& e) {
    ValueType rt = typeOf(*e.right);

    if (e.op.type == TokenType::MINUS) {
        if (!isNumeric(rt) && rt != ValueType::UNKNOWN) {
            error(e.op.line, "단항 '-' 는 숫자 타입에만 사용할 수 있습니다.");
            currentExprType_ = ValueType::UNKNOWN;
            return;
        }
        currentExprType_ = rt;
        return;
    }

    if (e.op.type == TokenType::BANG) {
        if (rt != ValueType::BOOL && rt != ValueType::UNKNOWN) {
            error(e.op.line, "'!' 는 bool 타입에만 사용할 수 있습니다.");
            currentExprType_ = ValueType::UNKNOWN;
            return;
        }
        currentExprType_ = ValueType::BOOL;
        return;
    }

    currentExprType_ = ValueType::UNKNOWN;
}

void TypeChecker::visitCallExpr(CallExpr& e) {
    // print는 내장 함수: 인자 개수/타입 제한 없음, 반환값 없음(void)
    if (e.callee.lexeme == "print") {
        for (auto& arg : e.arguments) {
            typeOf(*arg); // 각 인자는 타입만 계산해두고(에러 있으면 잡힘) 제약은 없음
        }
        currentExprType_ = ValueType::VOID;
        return;
    }

    auto it = functions_.find(e.callee.lexeme);
    if (it == functions_.end()) {
        error(e.callee.line, "정의되지 않은 함수 '" + e.callee.lexeme + "' 입니다.");
        currentExprType_ = ValueType::UNKNOWN;
        return;
    }

    const FunctionSignature& sig = it->second;
    if (sig.paramTypes.size() != e.arguments.size()) {
        error(e.callee.line, "함수 '" + e.callee.lexeme + "' 는 인자 " +
              std::to_string(sig.paramTypes.size()) + "개가 필요한데 " +
              std::to_string(e.arguments.size()) + "개를 전달했습니다.");
    } else {
        for (size_t i = 0; i < e.arguments.size(); i++) {
            ValueType argType = typeOf(*e.arguments[i]);
            if (argType != sig.paramTypes[i] && argType != ValueType::UNKNOWN) {
                error(e.callee.line, "함수 '" + e.callee.lexeme + "' 의 " + std::to_string(i + 1) +
                      "번째 인자는 " + valueTypeToString(sig.paramTypes[i]) + " 타입이어야 하는데 " +
                      valueTypeToString(argType) + " 를 전달했습니다.");
            }
        }
    }

    currentExprType_ = sig.returnType;
}

void TypeChecker::visitGroupingExpr(GroupingExpr& e) {
    currentExprType_ = typeOf(*e.expression);
}

// ============ 문장 ============

void TypeChecker::visitExprStmt(ExprStmt& s) {
    typeOf(*s.expression); // 결과는 버림 (부작용, 예: 함수 호출 자체가 문장인 경우)
}

void TypeChecker::visitVarDeclStmt(VarDeclStmt& s) {
    ValueType initType = typeOf(*s.initializer);
    ValueType declaredType;

    if (s.type.present) {
        declaredType = fromTypeAnnotation(s.type);
        if (declaredType != initType && initType != ValueType::UNKNOWN) {
            error(s.name.line, "변수 '" + s.name.lexeme + "' 의 타입은 " +
                  valueTypeToString(declaredType) + " 인데 초기값은 " +
                  valueTypeToString(initType) + " 입니다.");
        }
    } else {
        declaredType = initType; // 타입 생략 시 초기값으로부터 추론
    }

    if (!symbols_.declare(s.name.lexeme, declaredType)) {
        error(s.name.line, "변수 '" + s.name.lexeme + "' 가 이미 이 스코프에 선언되어 있습니다.");
    }
}

void TypeChecker::visitBlockStmt(BlockStmt& s) {
    symbols_.pushScope();
    for (auto& stmt : s.statements) {
        stmt->accept(*this);
    }
    symbols_.popScope();
}

void TypeChecker::visitIfStmt(IfStmt& s) {
    ValueType condType = typeOf(*s.condition);
    if (condType != ValueType::BOOL && condType != ValueType::UNKNOWN) {
        error(s.keyword.line, "if 조건은 bool 타입이어야 하는데 " + valueTypeToString(condType) + " 입니다.");
    }
    s.thenBranch->accept(*this);
    if (s.elseBranch) {
        s.elseBranch->accept(*this);
    }
}

void TypeChecker::visitWhileStmt(WhileStmt& s) {
    ValueType condType = typeOf(*s.condition);
    if (condType != ValueType::BOOL && condType != ValueType::UNKNOWN) {
        error(s.keyword.line, "while 조건은 bool 타입이어야 하는데 " + valueTypeToString(condType) + " 입니다.");
    }
    s.body->accept(*this);
}

void TypeChecker::visitFuncDeclStmt(FuncDeclStmt& s) {
    ValueType previousReturnType = currentFunctionReturnType_;
    currentFunctionReturnType_ = fromTypeAnnotation(s.returnType);
    functionDepth_++;

    symbols_.pushScope();
    for (auto& param : s.params) {
        symbols_.declare(param.name.lexeme, fromTypeAnnotation(param.type));
    }
    s.body->accept(*this); // BlockStmt라 내부에서 스코프를 한 번 더 열지만 문제 없음
    symbols_.popScope();

    functionDepth_--;
    currentFunctionReturnType_ = previousReturnType;
}

void TypeChecker::visitReturnStmt(ReturnStmt& s) {
    if (functionDepth_ == 0) {
        error(s.keyword.line, "함수 밖에서 'return' 을 사용할 수 없습니다.");
    }

    if (s.value) {
        ValueType t = typeOf(*s.value);
        if (currentFunctionReturnType_ == ValueType::VOID) {
            error(s.keyword.line, "이 함수는 반환 타입이 없는데 값을 반환하려 합니다.");
        } else if (t != currentFunctionReturnType_ && t != ValueType::UNKNOWN) {
            error(s.keyword.line, "반환 타입 불일치: " + valueTypeToString(currentFunctionReturnType_) +
                  " 를 반환해야 하는데 " + valueTypeToString(t) + " 를 반환하려 합니다.");
        }
    } else if (currentFunctionReturnType_ != ValueType::VOID) {
        error(s.keyword.line, "이 함수는 " + valueTypeToString(currentFunctionReturnType_) +
              " 값을 반환해야 합니다.");
    }
}
