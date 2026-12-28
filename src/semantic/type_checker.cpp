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
                error(fn->name.line, "'print' is a built-in function and cannot be redefined.");
                continue;
            }
            if (functions_.find(fn->name.lexeme) != functions_.end()) {
                error(fn->name.line, "function '" + fn->name.lexeme + "' is already defined.");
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
    errors_.push_back("[line " + std::to_string(line) + "] type error: " + message);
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

// 문장 s 를 실행하면 반드시 return 에 도달하는지 판정한다 (return 누락 검사용).
//  - return : 예
//  - 블록   : 문장 중 하나라도 항상 반환하면 예
//  - if     : else 가 있고 두 갈래가 모두 항상 반환할 때만 예
//  - while 과 그 외 문장 : 아니오 (조건을 계산하지 않는 보수적 판정, while true 도 아니오)
bool TypeChecker::alwaysReturns(const Stmt& s) {
    if (dynamic_cast<const ReturnStmt*>(&s)) return true;
    if (auto* block = dynamic_cast<const BlockStmt*>(&s)) {
        for (auto& stmt : block->statements) {
            if (alwaysReturns(*stmt)) return true;
        }
        return false;
    }
    if (auto* ifStmt = dynamic_cast<const IfStmt*>(&s)) {
        return ifStmt->elseBranch &&
               alwaysReturns(*ifStmt->thenBranch) &&
               alwaysReturns(*ifStmt->elseBranch);
    }
    return false;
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
        error(e.name.line, "undefined variable '" + e.name.lexeme + "'.");
        currentExprType_ = ValueType::UNKNOWN;
        return;
    }
    currentExprType_ = *found;
}

void TypeChecker::visitAssignExpr(AssignExpr& e) {
    ValueType valueType = typeOf(*e.value);
    auto found = symbols_.lookup(e.name.lexeme);
    if (!found) {
        error(e.name.line, "cannot assign to undefined variable '" + e.name.lexeme + "'.");
        currentExprType_ = ValueType::UNKNOWN;
        return;
    }
    if (*found != valueType && valueType != ValueType::UNKNOWN) {
        error(e.name.line, "variable '" + e.name.lexeme + "' has type " + valueTypeToString(*found) +
              " but is assigned a " + valueTypeToString(valueType) + " value.");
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
                error(e.op.line, "'+' requires two numbers of the same type or two strings (" +
                      valueTypeToString(lt) + " + " + valueTypeToString(rt) + ").");
            }
            currentExprType_ = ValueType::UNKNOWN;
            return;

        case TokenType::MINUS:
        case TokenType::STAR:
        case TokenType::SLASH:
            if (isNumeric(lt) && lt == rt) {
                currentExprType_ = lt;
                return;
            }
            if (!eitherUnknown) {
                error(e.op.line, "'" + e.op.lexeme + "' requires two numbers of the same type (" +
                      valueTypeToString(lt) + " " + e.op.lexeme + " " + valueTypeToString(rt) + "). There are no implicit conversions.");
            }
            currentExprType_ = ValueType::UNKNOWN;
            return;

        // % 는 int 끼리만 허용한다 (float % float 를 런타임이 아니라 여기서 막는다)
        case TokenType::PERCENT:
            if (lt == ValueType::INT && rt == ValueType::INT) {
                currentExprType_ = ValueType::INT;
                return;
            }
            if (!eitherUnknown) {
                error(e.op.line, "'%' requires int operands (" +
                      valueTypeToString(lt) + " % " + valueTypeToString(rt) + ").");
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
                error(e.op.line, "'" + e.op.lexeme + "' comparison requires two numbers of the same type.");
            }
            currentExprType_ = ValueType::BOOL;
            return;

        case TokenType::EQUAL_EQUAL:
        case TokenType::BANG_EQUAL:
            if (lt != rt && !eitherUnknown) {
                error(e.op.line, "cannot compare values of different types (" +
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
        error(e.op.line, "'" + e.op.lexeme + "' requires bool operands.");
    }
    currentExprType_ = ValueType::BOOL;
}

void TypeChecker::visitUnaryExpr(UnaryExpr& e) {
    ValueType rt = typeOf(*e.right);

    if (e.op.type == TokenType::MINUS) {
        if (!isNumeric(rt) && rt != ValueType::UNKNOWN) {
            error(e.op.line, "unary '-' requires a numeric type.");
            currentExprType_ = ValueType::UNKNOWN;
            return;
        }
        currentExprType_ = rt;
        return;
    }

    if (e.op.type == TokenType::BANG) {
        if (rt != ValueType::BOOL && rt != ValueType::UNKNOWN) {
            error(e.op.line, "'!' requires a bool.");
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
            // 인자 개수/타입 제약은 없지만, 값이 없는 void 호출 결과는 출력할 수 없다
            if (typeOf(*arg) == ValueType::VOID) {
                error(e.callee.line, "cannot print a void value.");
            }
        }
        currentExprType_ = ValueType::VOID;
        return;
    }

    auto it = functions_.find(e.callee.lexeme);
    if (it == functions_.end()) {
        error(e.callee.line, "undefined function '" + e.callee.lexeme + "'.");
        currentExprType_ = ValueType::UNKNOWN;
        return;
    }

    const FunctionSignature& sig = it->second;
    if (sig.paramTypes.size() != e.arguments.size()) {
        error(e.callee.line, "function '" + e.callee.lexeme + "' expects " +
              std::to_string(sig.paramTypes.size()) + " argument(s) but got " +
              std::to_string(e.arguments.size()) + ".");
    } else {
        for (size_t i = 0; i < e.arguments.size(); i++) {
            ValueType argType = typeOf(*e.arguments[i]);
            if (argType != sig.paramTypes[i] && argType != ValueType::UNKNOWN) {
                error(e.callee.line, "function '" + e.callee.lexeme + "' argument " + std::to_string(i + 1) +
                      " must be " + valueTypeToString(sig.paramTypes[i]) + " but got " +
                      valueTypeToString(argType) + ".");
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

    if (initType == ValueType::VOID) {
        error(s.name.line, "cannot initialize variable '" + s.name.lexeme + "' with a void value.");
        initType = ValueType::UNKNOWN; // 연쇄 에러 방지: 이후 비교/추론에서는 UNKNOWN 으로 취급
    }

    if (s.type.present) {
        declaredType = fromTypeAnnotation(s.type);
        if (declaredType != initType && initType != ValueType::UNKNOWN) {
            error(s.name.line, "variable '" + s.name.lexeme + "' is declared as " +
                  valueTypeToString(declaredType) + " but its initializer is " +
                  valueTypeToString(initType) + ".");
        }
    } else {
        declaredType = initType; // 타입 생략 시 초기값으로부터 추론
    }

    if (!symbols_.declare(s.name.lexeme, declaredType)) {
        error(s.name.line, "variable '" + s.name.lexeme + "' is already declared in this scope.");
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
        error(s.keyword.line, "if condition must be bool but got " + valueTypeToString(condType) + ".");
    }
    s.thenBranch->accept(*this);
    if (s.elseBranch) {
        s.elseBranch->accept(*this);
    }
}

void TypeChecker::visitWhileStmt(WhileStmt& s) {
    ValueType condType = typeOf(*s.condition);
    if (condType != ValueType::BOOL && condType != ValueType::UNKNOWN) {
        error(s.keyword.line, "while condition must be bool but got " + valueTypeToString(condType) + ".");
    }
    s.body->accept(*this);
}

void TypeChecker::visitFuncDeclStmt(FuncDeclStmt& s) {
    ValueType previousReturnType = currentFunctionReturnType_;
    currentFunctionReturnType_ = fromTypeAnnotation(s.returnType);
    functionDepth_++;

    symbols_.pushScope();
    for (auto& param : s.params) {
        if (!symbols_.declare(param.name.lexeme, fromTypeAnnotation(param.type))) {
            error(param.name.line, "duplicate parameter '" + param.name.lexeme +
                  "' in function '" + s.name.lexeme + "'.");
        }
    }
    s.body->accept(*this); // BlockStmt라 내부에서 스코프를 한 번 더 열지만 문제 없음
    symbols_.popScope();

    // 반환 타입이 있는 함수는 모든 실행 경로가 값을 반환해야 한다
    if (currentFunctionReturnType_ != ValueType::VOID && !alwaysReturns(*s.body)) {
        error(s.name.line, "function '" + s.name.lexeme + "' does not return a value on all paths.");
    }

    functionDepth_--;
    currentFunctionReturnType_ = previousReturnType;
}

void TypeChecker::visitReturnStmt(ReturnStmt& s) {
    if (functionDepth_ == 0) {
        error(s.keyword.line, "'return' outside of a function.");
        if (s.value) typeOf(*s.value); // 반환식 안의 에러는 계속 잡되, 반환 타입 검사는 하지 않는다
        return;
    }

    if (s.value) {
        ValueType t = typeOf(*s.value);
        if (currentFunctionReturnType_ == ValueType::VOID) {
            error(s.keyword.line, "this function has no return type but returns a value.");
        } else if (t != currentFunctionReturnType_ && t != ValueType::UNKNOWN) {
            error(s.keyword.line, "return type mismatch: expected " + valueTypeToString(currentFunctionReturnType_) +
                  " but got " + valueTypeToString(t) + ".");
        }
    } else if (currentFunctionReturnType_ != ValueType::VOID) {
        error(s.keyword.line, "return with no value in a function returning " + valueTypeToString(currentFunctionReturnType_) +
              ".");
    }
}
