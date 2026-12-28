#include "interpreter/interpreter.h"
#include <iostream>
#include <limits>

namespace {
// 함수 호출 깊이를 1 올렸다가, 정상 종료든 예외든 빠져나갈 때 반드시 되돌린다.
struct CallDepthGuard {
    int& depth;
    explicit CallDepthGuard(int& d) : depth(d) { ++depth; }
    ~CallDepthGuard() { --depth; }
};
}

Interpreter::Interpreter() : globals_(nullptr), env_(&globals_) {}

void Interpreter::run(std::vector<StmtPtr>& statements) {
    env_ = &globals_;
    collectFunctions(statements);
    for (auto& stmt : statements) {
        // 함수 선언 자체는 이미 collectFunctions()에서 등록 끝났으므로 실행 스킵
        if (dynamic_cast<FuncDeclStmt*>(stmt.get())) continue;
        execute(*stmt);
    }
}

void Interpreter::collectFunctions(const std::vector<StmtPtr>& statements) {
    for (auto& stmt : statements) {
        if (auto* fn = dynamic_cast<FuncDeclStmt*>(stmt.get())) {
            functions_[fn->name.lexeme] = fn;
        }
    }
}

std::optional<Value> Interpreter::getGlobal(const std::string& name) const {
    return globals_.get(name);
}

Value Interpreter::evaluate(Expr& e) {
    e.accept(*this);
    return currentValue_;
}

void Interpreter::execute(Stmt& s) {
    s.accept(*this);
}

void Interpreter::executeBlock(BlockStmt& block, Environment& blockEnv) {
    Environment* previous = env_;
    env_ = &blockEnv;
    try {
        for (auto& stmt : block.statements) {
            execute(*stmt);
        }
    } catch (...) {
        env_ = previous; // return이나 에러로 빠져나가도 스코프는 반드시 복원
        throw;
    }
    env_ = previous;
}

void Interpreter::runtimeError(int line, const std::string& message) {
    throw RuntimeError("[line " + std::to_string(line) + "] runtime error: " + message);
}

void Interpreter::runtimeError(const std::string& message) {
    throw RuntimeError("runtime error: " + message);
}

bool Interpreter::isTruthy(const Value& v) {
    if (std::holds_alternative<bool>(v)) return std::get<bool>(v);
    if (std::holds_alternative<std::monostate>(v)) return false;
    return true; // 조건식 자리는 타입체커가 bool만 허용하므로 이론상 여기 안 옴
}

bool Interpreter::valuesEqual(const Value& a, const Value& b) {
    if (a.index() != b.index()) return false;
    if (std::holds_alternative<int64_t>(a)) return std::get<int64_t>(a) == std::get<int64_t>(b);
    if (std::holds_alternative<double>(a)) return std::get<double>(a) == std::get<double>(b);
    if (std::holds_alternative<bool>(a)) return std::get<bool>(a) == std::get<bool>(b);
    if (std::holds_alternative<std::string>(a)) return std::get<std::string>(a) == std::get<std::string>(b);
    return true; // 둘 다 monostate
}

// ============ 표현식 ============

void Interpreter::visitLiteralExpr(LiteralExpr& e) {
    if (std::holds_alternative<int64_t>(e.value)) currentValue_ = std::get<int64_t>(e.value);
    else if (std::holds_alternative<double>(e.value)) currentValue_ = std::get<double>(e.value);
    else if (std::holds_alternative<std::string>(e.value)) currentValue_ = std::get<std::string>(e.value);
    else if (std::holds_alternative<bool>(e.value)) currentValue_ = std::get<bool>(e.value);
    else currentValue_ = std::monostate{};
}

void Interpreter::visitVarExpr(VarExpr& e) {
    auto found = env_->get(e.name.lexeme);
    if (!found) {
        runtimeError(e.name.line, "undefined variable '" + e.name.lexeme + "'.");
    }
    currentValue_ = *found;
}

void Interpreter::visitAssignExpr(AssignExpr& e) {
    Value v = evaluate(*e.value);
    if (!env_->assign(e.name.lexeme, v)) {
        runtimeError(e.name.line, "cannot assign to undefined variable '" + e.name.lexeme + "'.");
    }
    currentValue_ = v;
}

void Interpreter::visitGroupingExpr(GroupingExpr& e) {
    currentValue_ = evaluate(*e.expression);
}

void Interpreter::visitLogicalExpr(LogicalExpr& e) {
    Value left = evaluate(*e.left);
    if (e.op.type == TokenType::OR_OR) {
        if (isTruthy(left)) { currentValue_ = left; return; } // short-circuit: 왼쪽이 true면 오른쪽 평가 안 함
        currentValue_ = evaluate(*e.right);
        return;
    }
    // AND_AND
    if (!isTruthy(left)) { currentValue_ = left; return; } // short-circuit: 왼쪽이 false면 오른쪽 평가 안 함
    currentValue_ = evaluate(*e.right);
}

void Interpreter::visitUnaryExpr(UnaryExpr& e) {
    Value right = evaluate(*e.right);

    if (e.op.type == TokenType::MINUS) {
        if (std::holds_alternative<int64_t>(right)) { currentValue_ = -std::get<int64_t>(right); return; }
        if (std::holds_alternative<double>(right)) { currentValue_ = -std::get<double>(right); return; }
        runtimeError(e.op.line, "unary '-' requires a number.");
    }

    if (e.op.type == TokenType::BANG) {
        currentValue_ = !isTruthy(right);
        return;
    }

    runtimeError(e.op.line, "unknown unary operator.");
}

void Interpreter::visitBinaryExpr(BinaryExpr& e) {
    Value left = evaluate(*e.left);
    Value right = evaluate(*e.right);
    TokenType op = e.op.type;

    bool bothInt = std::holds_alternative<int64_t>(left) && std::holds_alternative<int64_t>(right);
    bool bothFloat = std::holds_alternative<double>(left) && std::holds_alternative<double>(right);
    bool bothString = std::holds_alternative<std::string>(left) && std::holds_alternative<std::string>(right);

    switch (op) {
        case TokenType::PLUS:
            if (bothInt) { currentValue_ = std::get<int64_t>(left) + std::get<int64_t>(right); return; }
            if (bothFloat) { currentValue_ = std::get<double>(left) + std::get<double>(right); return; }
            if (bothString) { currentValue_ = std::get<std::string>(left) + std::get<std::string>(right); return; }
            runtimeError(e.op.line, "invalid operand types for '+'.");

        case TokenType::MINUS:
            if (bothInt) { currentValue_ = std::get<int64_t>(left) - std::get<int64_t>(right); return; }
            if (bothFloat) { currentValue_ = std::get<double>(left) - std::get<double>(right); return; }
            runtimeError(e.op.line, "invalid operand types for '-'.");

        case TokenType::STAR:
            if (bothInt) { currentValue_ = std::get<int64_t>(left) * std::get<int64_t>(right); return; }
            if (bothFloat) { currentValue_ = std::get<double>(left) * std::get<double>(right); return; }
            runtimeError(e.op.line, "invalid operand types for '*'.");

        case TokenType::SLASH:
            if (bothInt) {
                if (std::get<int64_t>(right) == 0) runtimeError(e.op.line, "integer division by zero.");
                // INT64_MIN / -1 은 결과가 int64 범위를 넘어 CPU 가 트랩(SIGFPE)을 일으킨다
                if (std::get<int64_t>(left) == std::numeric_limits<int64_t>::min() &&
                    std::get<int64_t>(right) == -1) runtimeError(e.op.line, "integer overflow.");
                currentValue_ = std::get<int64_t>(left) / std::get<int64_t>(right);
                return;
            }
            if (bothFloat) {
                currentValue_ = std::get<double>(left) / std::get<double>(right);
                return;
            }
            runtimeError(e.op.line, "invalid operand types for '/'.");

        case TokenType::PERCENT:
            if (bothInt) {
                if (std::get<int64_t>(right) == 0) runtimeError(e.op.line, "integer modulo by zero.");
                if (std::get<int64_t>(left) == std::numeric_limits<int64_t>::min() &&
                    std::get<int64_t>(right) == -1) runtimeError(e.op.line, "integer overflow.");
                currentValue_ = std::get<int64_t>(left) % std::get<int64_t>(right);
                return;
            }
            runtimeError(e.op.line, "'%' requires int operands.");

        case TokenType::LESS:
            if (bothInt) { currentValue_ = std::get<int64_t>(left) < std::get<int64_t>(right); return; }
            if (bothFloat) { currentValue_ = std::get<double>(left) < std::get<double>(right); return; }
            runtimeError(e.op.line, "invalid operand types for '<'.");

        case TokenType::LESS_EQUAL:
            if (bothInt) { currentValue_ = std::get<int64_t>(left) <= std::get<int64_t>(right); return; }
            if (bothFloat) { currentValue_ = std::get<double>(left) <= std::get<double>(right); return; }
            runtimeError(e.op.line, "invalid operand types for '<='.");

        case TokenType::GREATER:
            if (bothInt) { currentValue_ = std::get<int64_t>(left) > std::get<int64_t>(right); return; }
            if (bothFloat) { currentValue_ = std::get<double>(left) > std::get<double>(right); return; }
            runtimeError(e.op.line, "invalid operand types for '>'.");

        case TokenType::GREATER_EQUAL:
            if (bothInt) { currentValue_ = std::get<int64_t>(left) >= std::get<int64_t>(right); return; }
            if (bothFloat) { currentValue_ = std::get<double>(left) >= std::get<double>(right); return; }
            runtimeError(e.op.line, "invalid operand types for '>='.");

        case TokenType::EQUAL_EQUAL:
            currentValue_ = valuesEqual(left, right);
            return;

        case TokenType::BANG_EQUAL:
            currentValue_ = !valuesEqual(left, right);
            return;

        default:
            runtimeError(e.op.line, "unknown binary operator.");
    }
}

void Interpreter::visitCallExpr(CallExpr& e) {
    // print(a, b, c) : 인자들을 공백으로 이어붙여 출력하고 개행. 반환값 없음.
    if (e.callee.lexeme == "print") {
        std::string out;
        for (size_t i = 0; i < e.arguments.size(); i++) {
            if (i > 0) out += " ";
            out += valueToString(evaluate(*e.arguments[i]));
        }
        std::cout << out << std::endl;
        currentValue_ = std::monostate{};
        return;
    }

    auto it = functions_.find(e.callee.lexeme);
    if (it == functions_.end()) {
        runtimeError(e.callee.line, "undefined function '" + e.callee.lexeme + "'.");
    }
    FuncDeclStmt* fn = it->second;

    std::vector<Value> argVals;
    argVals.reserve(e.arguments.size());
    for (auto& argExpr : e.arguments) {
        argVals.push_back(evaluate(*argExpr));
    }

    if (callDepth_ >= kMaxCallDepth) {
        runtimeError(e.callee.line, "maximum call depth exceeded (" + std::to_string(kMaxCallDepth) + ").");
    }
    CallDepthGuard depthGuard(callDepth_);

    // 클로저 없음: 호출 시점의 지역 환경이 아니라 항상 전역(globals_)만 부모로 삼는다.
    Environment callEnv(&globals_);
    for (size_t i = 0; i < fn->params.size() && i < argVals.size(); i++) {
        callEnv.define(fn->params[i].name.lexeme, argVals[i]);
    }

    Environment* previous = env_;
    env_ = &callEnv;

    Value result = std::monostate{}; // return 없이 끝나면 void

    try {
        fn->body->accept(*this); // body는 항상 BlockStmt -> visitBlockStmt가 처리
    } catch (ReturnSignal& ret) {
        result = ret.value;
        env_ = previous;
        currentValue_ = result;
        return;
    }

    env_ = previous;
    currentValue_ = result;
}

// ============ 문장 ============

void Interpreter::visitExprStmt(ExprStmt& s) {
    evaluate(*s.expression); // 결과는 버림 (부작용 목적)
}

void Interpreter::visitVarDeclStmt(VarDeclStmt& s) {
    Value v = evaluate(*s.initializer);
    env_->define(s.name.lexeme, v);
}

void Interpreter::visitBlockStmt(BlockStmt& s) {
    Environment blockEnv(env_);
    executeBlock(s, blockEnv);
}

void Interpreter::visitIfStmt(IfStmt& s) {
    if (isTruthy(evaluate(*s.condition))) {
        execute(*s.thenBranch);
    } else if (s.elseBranch) {
        execute(*s.elseBranch);
    }
}

void Interpreter::visitWhileStmt(WhileStmt& s) {
    while (isTruthy(evaluate(*s.condition))) {
        execute(*s.body);
    }
}

void Interpreter::visitFuncDeclStmt(FuncDeclStmt&) {
    // 아무 것도 안 함: 함수 등록은 run() 이전에 collectFunctions()에서 이미 끝남
}

void Interpreter::visitReturnStmt(ReturnStmt& s) {
    Value v = std::monostate{};
    if (s.value) {
        v = evaluate(*s.value);
    }
    throw ReturnSignal{v}; // 예외로 여러 단계 함수 호출을 한 번에 빠져나감
}
