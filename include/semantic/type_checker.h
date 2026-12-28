#pragma once

#include "parser/ast.h"
#include "semantic/symbol_table.h"
#include <unordered_map>
#include <string>
#include <vector>

// 함수 시그니처 (매개변수 타입들 + 반환 타입).
// top-level 함수만 지원하므로 이름 하나당 시그니처 하나면 충분 (오버로딩 없음).
struct FunctionSignature {
    std::vector<ValueType> paramTypes;
    ValueType returnType;
};

// Semantic Analysis 담당:
//  1) 변수가 선언 전에 쓰였는지, 중복 선언인지 (SymbolTable로 처리)
//  2) 타입 불일치 (int + string 등, 암시적 형변환 없음)
//  3) 존재하지 않는 함수 호출, 인자 개수/타입 불일치
//  4) return 문의 타입이 함수 반환 타입과 맞는지
//
// ExprVisitor의 각 visit*Expr 함수는 결과를 리턴할 수 없어서(void),
// currentExprType_ 멤버에 결과를 써두고 typeOf()로 꺼내오는 방식을 쓴다.
class TypeChecker : public ExprVisitor, public StmtVisitor {
public:
    // 성공하면 true, 하나라도 에러 있으면 false. 에러 목록은 getErrors()로 확인.
    bool check(std::vector<StmtPtr>& statements);

    const std::vector<std::string>& getErrors() const { return errors_; }

    // ---- ExprVisitor ----
    void visitBinaryExpr(BinaryExpr&) override;
    void visitUnaryExpr(UnaryExpr&) override;
    void visitLiteralExpr(LiteralExpr&) override;
    void visitVarExpr(VarExpr&) override;
    void visitAssignExpr(AssignExpr&) override;
    void visitCallExpr(CallExpr&) override;
    void visitLogicalExpr(LogicalExpr&) override;
    void visitGroupingExpr(GroupingExpr&) override;

    // ---- StmtVisitor ----
    void visitExprStmt(ExprStmt&) override;
    void visitVarDeclStmt(VarDeclStmt&) override;
    void visitBlockStmt(BlockStmt&) override;
    void visitIfStmt(IfStmt&) override;
    void visitWhileStmt(WhileStmt&) override;
    void visitFuncDeclStmt(FuncDeclStmt&) override;
    void visitReturnStmt(ReturnStmt&) override;

private:
    SymbolTable symbols_;
    std::unordered_map<std::string, FunctionSignature> functions_;
    std::vector<std::string> errors_;

    ValueType currentExprType_ = ValueType::UNKNOWN;
    ValueType currentFunctionReturnType_ = ValueType::VOID;
    int functionDepth_ = 0; // return문이 함수 밖에서 쓰였는지 체크용

    // 표현식 타입 계산 헬퍼: e.accept(*this) 호출 후 currentExprType_ 반환
    ValueType typeOf(Expr& e);

    // 1차 패스: 모든 top-level 함수 시그니처를 먼저 수집
    // (함수가 자기보다 뒤에 선언된 함수를 호출할 수 있도록 forward reference 지원)
    void collectFunctionSignatures(const std::vector<StmtPtr>& statements);

    void error(int line, const std::string& message);

    static ValueType fromTypeAnnotation(const TypeAnnotation& t); // present=false는 VOID로 취급
    static bool isNumeric(ValueType t);

    // 문장을 실행하면 반드시 return 에 도달하는지 (모든 실행 경로가 반환하는지)
    static bool alwaysReturns(const Stmt& s);
};
