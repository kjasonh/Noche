#pragma once

#include "parser/ast.h"
#include <string>
#include <vector>

// AST를 사람이 읽을 수 있는 들여쓰기 트리 형태로 출력하는 디버깅 도구.
// ExprVisitor와 StmtVisitor를 둘 다 구현하는 것 자체가
// "Visitor 패턴이 새 연산(여기서는 출력) 추가에 강하다"는 걸 보여주는 예시.
class AstPrinter : public ExprVisitor, public StmtVisitor {
public:
    std::string print(const std::vector<StmtPtr>& statements);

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
    std::string out_;
    int indent_ = 0;

    void writeLine(const std::string& text);
    void indentIn() { indent_++; }
    void indentOut() { indent_--; }

    std::string exprToString(Expr& e); // 표현식은 한 줄짜리 S-expr로
    std::string literalToString(const LiteralValue& lit);
    std::string typeToString(const TypeAnnotation& t);
};
