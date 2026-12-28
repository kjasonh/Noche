#pragma once

#include "parser/ast.h"
#include "interpreter/environment.h"
#include "interpreter/value.h"
#include <unordered_map>
#include <string>
#include <stdexcept>
#include <optional>

// 런타임 에러 (타입 체커를 통과했다면 이론상 거의 안 나야 하지만,
// 0으로 나누기 같은 건 컴파일 타임에 못 잡으므로 여기서 처리)
class RuntimeError : public std::runtime_error {
public:
    explicit RuntimeError(const std::string& msg) : std::runtime_error(msg) {}
};

// return문을 처리하기 위한 제어 흐름 신호.
// C++ 예외 메커니즘을 "값 하나 들고 여러 단계 함수 호출을 빠져나가는" 용도로 재사용.
// (Crafting Interpreters 등에서 흔히 쓰는 표준적인 트릭)
struct ReturnSignal {
    Value value;
};

class Interpreter : public ExprVisitor, public StmtVisitor {
public:
    Interpreter();

    // 프로그램 전체 실행. 런타임 에러는 RuntimeError 예외로 던져짐.
    void run(std::vector<StmtPtr>& statements);

    // 실행 후 전역 변수 값을 확인하고 싶을 때 사용 (디버깅/테스트용).
    // 내장 print 함수가 생기기 전까지 임시로 결과 확인하는 용도.
    std::optional<Value> getGlobal(const std::string& name) const;

    void visitBinaryExpr(BinaryExpr&) override;
    void visitUnaryExpr(UnaryExpr&) override;
    void visitLiteralExpr(LiteralExpr&) override;
    void visitVarExpr(VarExpr&) override;
    void visitAssignExpr(AssignExpr&) override;
    void visitCallExpr(CallExpr&) override;
    void visitLogicalExpr(LogicalExpr&) override;
    void visitGroupingExpr(GroupingExpr&) override;

    void visitExprStmt(ExprStmt&) override;
    void visitVarDeclStmt(VarDeclStmt&) override;
    void visitBlockStmt(BlockStmt&) override;
    void visitIfStmt(IfStmt&) override;
    void visitWhileStmt(WhileStmt&) override;
    void visitFuncDeclStmt(FuncDeclStmt&) override;
    void visitReturnStmt(ReturnStmt&) override;

private:
    // 재귀가 너무 깊어져 C++ 스택이 넘치기 전에 런타임 에러로 막는다.
    static constexpr int kMaxCallDepth = 1000;
    int callDepth_ = 0;

    Environment globals_;
    Environment* env_; // 현재 활성 스코프 (블록/함수 호출에 따라 바뀜)
    std::unordered_map<std::string, FuncDeclStmt*> functions_; // top-level 함수만 있으므로 이름->AST 매핑으로 충분

    Value currentValue_; // 표현식 평가 결과 임시 저장 (TypeChecker의 typeOf()와 동일한 패턴)

    Value evaluate(Expr& e);
    void execute(Stmt& s);
    void executeBlock(BlockStmt& block, Environment& blockEnv);

    static bool isTruthy(const Value& v);
    static bool valuesEqual(const Value& a, const Value& b);

    void collectFunctions(const std::vector<StmtPtr>& statements);

    [[noreturn]] void runtimeError(int line, const std::string& message);
    [[noreturn]] void runtimeError(const std::string& message); // 줄 번호를 모를 때용
};
