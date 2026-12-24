#include "parser/ast_printer.h"
#include <sstream>

std::string AstPrinter::print(const std::vector<StmtPtr>& statements) {
    out_.clear();
    indent_ = 0;
    for (const auto& stmt : statements) {
        stmt->accept(*this);
    }
    return out_;
}

void AstPrinter::writeLine(const std::string& text) {
    out_ += std::string(indent_ * 2, ' ') + text + "\n";
}

std::string AstPrinter::literalToString(const LiteralValue& lit) {
    if (std::holds_alternative<int64_t>(lit)) {
        return std::to_string(std::get<int64_t>(lit));
    } else if (std::holds_alternative<double>(lit)) {
        return std::to_string(std::get<double>(lit));
    } else if (std::holds_alternative<std::string>(lit)) {
        return "\"" + std::get<std::string>(lit) + "\"";
    } else if (std::holds_alternative<bool>(lit)) {
        return std::get<bool>(lit) ? "true" : "false";
    }
    return "<none>";
}

std::string AstPrinter::typeToString(const TypeAnnotation& t) {
    if (!t.present) return "<no-type>";
    switch (t.type) {
        case TokenType::TYPE_INT: return "int";
        case TokenType::TYPE_FLOAT: return "float";
        case TokenType::TYPE_BOOL: return "bool";
        case TokenType::TYPE_STRING: return "string";
        default: return "?";
    }
}

// ---- 표현식: 한 줄짜리 Lisp 스타일 S-expr로 렌더링 ----
// (임시로 out_에 쓰지 않고, 재귀 호출 결과를 문자열로 조립하기 위해
//  각 visit 함수가 아래 exprToString() 안에서 재귀적으로 호출되는 구조)

// accept()가 void라서 반환값을 못 받는 대신, 매번 새 AstPrinter를 만들어
// 그 안의 out_에 결과를 쓰게 하고 꺼내오는 방식. 재귀 중첩되어도
// 각자 독립된 인스턴스라 서로 간섭하지 않는다.
std::string AstPrinter::exprToString(Expr& e) {
    AstPrinter sub;
    e.accept(sub);
    return sub.out_;
}

void AstPrinter::visitBinaryExpr(BinaryExpr& e) {
    out_ = "(" + e.op.lexeme + " " + exprToString(*e.left) + " " + exprToString(*e.right) + ")";
}

void AstPrinter::visitLogicalExpr(LogicalExpr& e) {
    out_ = "(" + e.op.lexeme + " " + exprToString(*e.left) + " " + exprToString(*e.right) + ")";
}

void AstPrinter::visitUnaryExpr(UnaryExpr& e) {
    out_ = "(" + e.op.lexeme + " " + exprToString(*e.right) + ")";
}

void AstPrinter::visitLiteralExpr(LiteralExpr& e) {
    out_ = literalToString(e.value);
}

void AstPrinter::visitVarExpr(VarExpr& e) {
    out_ = e.name.lexeme;
}

void AstPrinter::visitAssignExpr(AssignExpr& e) {
    out_ = "(= " + e.name.lexeme + " " + exprToString(*e.value) + ")";
}

void AstPrinter::visitCallExpr(CallExpr& e) {
    std::string s = "(" + e.callee.lexeme;
    for (auto& arg : e.arguments) {
        s += " " + exprToString(*arg);
    }
    s += ")";
    out_ = s;
}

void AstPrinter::visitGroupingExpr(GroupingExpr& e) {
    out_ = "(group " + exprToString(*e.expression) + ")";
}

// ---- 문장: 들여쓰기 트리로 렌더링 ----

void AstPrinter::visitExprStmt(ExprStmt& s) {
    writeLine(exprToString(*s.expression) + ";");
}

void AstPrinter::visitVarDeclStmt(VarDeclStmt& s) {
    writeLine("let " + s.name.lexeme + ": " + typeToString(s.type) +
              " = " + exprToString(*s.initializer) + ";");
}

void AstPrinter::visitBlockStmt(BlockStmt& s) {
    writeLine("{");
    indentIn();
    for (auto& stmt : s.statements) {
        stmt->accept(*this);
    }
    indentOut();
    writeLine("}");
}

void AstPrinter::visitIfStmt(IfStmt& s) {
    writeLine("if " + exprToString(*s.condition));
    s.thenBranch->accept(*this);
    if (s.elseBranch) {
        writeLine("else");
        s.elseBranch->accept(*this);
    }
}

void AstPrinter::visitWhileStmt(WhileStmt& s) {
    writeLine("while " + exprToString(*s.condition));
    s.body->accept(*this);
}

void AstPrinter::visitFuncDeclStmt(FuncDeclStmt& s) {
    std::string sig = "fn " + s.name.lexeme + "(";
    for (size_t i = 0; i < s.params.size(); i++) {
        if (i > 0) sig += ", ";
        sig += s.params[i].name.lexeme + ": " + typeToString(s.params[i].type);
    }
    sig += ") -> " + typeToString(s.returnType);
    writeLine(sig);
    s.body->accept(*this);
}

void AstPrinter::visitReturnStmt(ReturnStmt& s) {
    if (s.value) {
        writeLine("return " + exprToString(*s.value) + ";");
    } else {
        writeLine("return;");
    }
}
