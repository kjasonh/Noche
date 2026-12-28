#include "parser/parser.h"

Parser::Parser(std::vector<Token> tokens) : tokens_(std::move(tokens)) {}

// ============ 최상위 ============

std::vector<StmtPtr> Parser::parse() {
    std::vector<StmtPtr> statements;
    while (!isAtEnd()) {
        StmtPtr stmt = declaration(/*topLevel=*/true);
        if (stmt) statements.push_back(std::move(stmt));
    }
    return statements;
}

// declaration := varDecl | funDecl | statement   (funDecl은 topLevel일 때만 허용)
StmtPtr Parser::declaration(bool topLevel) {
    try {
        if (check(TokenType::LET)) {
            advance();
            return varDeclaration();
        }
        if (check(TokenType::FN)) {
            if (!topLevel) {
                throw error(peek(), "functions can only be declared at top level (nested functions are not supported).");
            }
            advance();
            return funDeclaration();
        }
        return statement();
    } catch (const ParseError& e) {
        errors_.push_back(e.what());
        synchronize();
        return nullptr; // 이 문장은 버리고 다음부터 계속 (parse()에서 null 필터링)
    }
}

// varDecl := "let" IDENT (":" type)? "=" expression ";"
StmtPtr Parser::varDeclaration() {
    Token name = consume(TokenType::IDENT, "expected variable name.");

    TypeAnnotation type; // 기본: present = false (타입 생략)
    if (match({TokenType::COLON})) {
        type = parseType();
    }

    consume(TokenType::EQUAL, "expected '=' (every variable must be initialized at declaration).");
    ExprPtr init = expression();
    consume(TokenType::SEMICOLON, "expected ';' after statement.");

    return std::make_unique<VarDeclStmt>(name, type, std::move(init));
}

// funDecl := "fn" IDENT "(" params? ")" ("->" type)? block
// params := param ("," param)*,  param := IDENT ":" type
StmtPtr Parser::funDeclaration() {
    Token name = consume(TokenType::IDENT, "expected function name.");
    consume(TokenType::LPAREN, "expected '(' after function name.");

    std::vector<Param> params;
    if (!check(TokenType::RPAREN)) {
        do {
            Token pname = consume(TokenType::IDENT, "expected parameter name.");
            consume(TokenType::COLON, "parameter requires a type annotation (e.g. x: int).");
            TypeAnnotation ptype = parseType();
            params.push_back(Param{pname, ptype});
        } while (match({TokenType::COMMA}));
    }
    consume(TokenType::RPAREN, "expected ')' after parameters.");

    TypeAnnotation returnType; // present=false 면 반환 타입 없음 (void 취급)
    if (match({TokenType::ARROW})) {
        returnType = parseType();
    }

    StmtPtr body = block();
    return std::make_unique<FuncDeclStmt>(name, std::move(params), returnType, std::move(body));
}

TypeAnnotation Parser::parseType() {
    TypeAnnotation t;
    t.present = true;
    if (check(TokenType::TYPE_INT) || check(TokenType::TYPE_FLOAT) ||
        check(TokenType::TYPE_BOOL) || check(TokenType::TYPE_STRING)) {
        t.type = advance().type;
    } else {
        throw error(peek(), "expected type name (int/float/bool/string).");
    }
    return t;
}

// ============ 문장 ============

// statement := exprStmt | ifStmt | whileStmt | returnStmt | block
StmtPtr Parser::statement() {
    if (check(TokenType::IF)) return ifStatement();
    if (check(TokenType::WHILE)) return whileStatement();
    if (check(TokenType::RETURN)) return returnStatement();
    if (check(TokenType::LBRACE)) return block();
    return exprStatement();
}

// ifStmt := "if" expression block ("else" (ifStmt | block))?   (괄호 없음이 우리 언어 규칙)
// else if 는 별도 문법이 아니라, else 의 갈래로 ifStmt 가 다시 오는 재귀 규칙이다.
StmtPtr Parser::ifStatement() {
    Token keyword = consume(TokenType::IF, "expected 'if'.");
    ExprPtr condition = expression();
    StmtPtr thenBranch = block(); // 단일 문장 생략형 금지 -> 항상 블록

    StmtPtr elseBranch = nullptr;
    if (match({TokenType::ELSE})) {
        if (check(TokenType::IF)) {
            elseBranch = ifStatement(); // else if: else 아래에 if 문이 중첩된 AST 가 된다
        } else if (check(TokenType::LBRACE)) {
            elseBranch = block();
        } else {
            throw error(peek(), "expected 'if' or '{' after 'else'.");
        }
    }

    return std::make_unique<IfStmt>(keyword, std::move(condition), std::move(thenBranch), std::move(elseBranch));
}

// whileStmt := "while" expression block
StmtPtr Parser::whileStatement() {
    Token keyword = consume(TokenType::WHILE, "expected 'while'.");
    ExprPtr condition = expression();
    StmtPtr body = block();
    return std::make_unique<WhileStmt>(keyword, std::move(condition), std::move(body));
}

// returnStmt := "return" expression? ";"
StmtPtr Parser::returnStatement() {
    Token keyword = consume(TokenType::RETURN, "expected 'return'.");
    ExprPtr value = nullptr;
    if (!check(TokenType::SEMICOLON)) {
        value = expression();
    }
    consume(TokenType::SEMICOLON, "expected ';' after return statement.");
    return std::make_unique<ReturnStmt>(keyword, std::move(value));
}

// exprStmt := expression ";"
StmtPtr Parser::exprStatement() {
    ExprPtr expr = expression();
    consume(TokenType::SEMICOLON, "expected ';' after statement.");
    return std::make_unique<ExprStmt>(std::move(expr));
}

// block := "{" (varDecl | statement)* "}"   (블록 내부는 funDecl 불가)
StmtPtr Parser::block() {
    consume(TokenType::LBRACE, "expected '{'.");
    std::vector<StmtPtr> statements;
    while (!check(TokenType::RBRACE) && !isAtEnd()) {
        StmtPtr stmt = declaration(/*topLevel=*/false);
        if (stmt) statements.push_back(std::move(stmt));
    }
    consume(TokenType::RBRACE, "expected '}'.");
    // unique_ptr<BlockStmt> -> StmtPtr(unique_ptr<Stmt>) 로 암묵적 변환됨
    return std::make_unique<BlockStmt>(std::move(statements));
}

// ============ 표현식 (우선순위 낮은 것부터) ============

ExprPtr Parser::expression() {
    return assignment();
}

// assignment := IDENT "=" assignment | logic_or
ExprPtr Parser::assignment() {
    ExprPtr expr = orExpr();

    if (match({TokenType::EQUAL})) {
        Token equals = previous();
        ExprPtr value = assignment(); // 우결합 (a = b = c)

        // 대입 대상은 반드시 변수여야 함 -> VarExpr인지 downcast로 확인
        // (Expression Problem 상 OOP에서 가끔 필요한 예외적인 downcast 케이스)
        if (auto* varExpr = dynamic_cast<VarExpr*>(expr.get())) {
            Token name = varExpr->name;
            return std::make_unique<AssignExpr>(name, std::move(value));
        }

        errors_.push_back("[line " + std::to_string(equals.line) + "] error: invalid assignment target.");
    }

    return expr;
}

// logic_or := logic_and ("||" logic_and)*
ExprPtr Parser::orExpr() {
    ExprPtr expr = andExpr();
    while (match({TokenType::OR_OR})) {
        Token op = previous();
        ExprPtr right = andExpr();
        expr = std::make_unique<LogicalExpr>(std::move(expr), op, std::move(right));
    }
    return expr;
}

// logic_and := equality ("&&" equality)*
ExprPtr Parser::andExpr() {
    ExprPtr expr = equality();
    while (match({TokenType::AND_AND})) {
        Token op = previous();
        ExprPtr right = equality();
        expr = std::make_unique<LogicalExpr>(std::move(expr), op, std::move(right));
    }
    return expr;
}

// equality := comparison (("==" | "!=") comparison)*
ExprPtr Parser::equality() {
    ExprPtr expr = comparison();
    while (match({TokenType::EQUAL_EQUAL, TokenType::BANG_EQUAL})) {
        Token op = previous();
        ExprPtr right = comparison();
        expr = std::make_unique<BinaryExpr>(std::move(expr), op, std::move(right));
    }
    return expr;
}

// comparison := term ((">" | ">=" | "<" | "<=") term)*
ExprPtr Parser::comparison() {
    ExprPtr expr = term();
    while (match({TokenType::GREATER, TokenType::GREATER_EQUAL,
                  TokenType::LESS, TokenType::LESS_EQUAL})) {
        Token op = previous();
        ExprPtr right = term();
        expr = std::make_unique<BinaryExpr>(std::move(expr), op, std::move(right));
    }
    return expr;
}

// term := factor (("+" | "-") factor)*
ExprPtr Parser::term() {
    ExprPtr expr = factor();
    while (match({TokenType::PLUS, TokenType::MINUS})) {
        Token op = previous();
        ExprPtr right = factor();
        expr = std::make_unique<BinaryExpr>(std::move(expr), op, std::move(right));
    }
    return expr;
}

// factor := unary (("*" | "/" | "%") unary)*
ExprPtr Parser::factor() {
    ExprPtr expr = unary();
    while (match({TokenType::STAR, TokenType::SLASH, TokenType::PERCENT})) {
        Token op = previous();
        ExprPtr right = unary();
        expr = std::make_unique<BinaryExpr>(std::move(expr), op, std::move(right));
    }
    return expr;
}

// unary := ("!" | "-") unary | call
ExprPtr Parser::unary() {
    if (match({TokenType::BANG, TokenType::MINUS})) {
        Token op = previous();
        ExprPtr right = unary();
        return std::make_unique<UnaryExpr>(op, std::move(right));
    }
    return call();
}

// call := primary ("(" arguments? ")")*
ExprPtr Parser::call() {
    ExprPtr expr = primary();

    while (match({TokenType::LPAREN})) {
        std::vector<ExprPtr> args;
        if (!check(TokenType::RPAREN)) {
            do {
                if (args.size() >= 255) {
                    error(peek(), "a function cannot have more than 255 arguments.");
                }
                args.push_back(expression());
            } while (match({TokenType::COMMA}));
        }
        Token closeParen = consume(TokenType::RPAREN, "expected ')' after arguments.");

        // top-level 함수만 지원하므로 callee는 반드시 식별자여야 함
        if (auto* varExpr = dynamic_cast<VarExpr*>(expr.get())) {
            Token callee = varExpr->name;
            expr = std::make_unique<CallExpr>(callee, std::move(args));
        } else {
            throw error(closeParen, "only function names can be called (first-class functions are not supported).");
        }
    }

    return expr;
}

// primary := INT | FLOAT | STRING | "true" | "false" | IDENT | "(" expression ")"
ExprPtr Parser::primary() {
    if (match({TokenType::TRUE_LIT, TokenType::FALSE_LIT,
               TokenType::LITERAL_INT, TokenType::LITERAL_FLOAT, TokenType::LITERAL_STRING})) {
        return std::make_unique<LiteralExpr>(previous().literal);
    }

    if (match({TokenType::IDENT})) {
        return std::make_unique<VarExpr>(previous());
    }

    if (match({TokenType::LPAREN})) {
        ExprPtr expr = expression();
        consume(TokenType::RPAREN, "expected ')'.");
        return std::make_unique<GroupingExpr>(std::move(expr));
    }

    throw error(peek(), "expected expression.");
}

// ============ 토큰 스트림 헬퍼 ============

bool Parser::match(std::initializer_list<TokenType> types) {
    for (TokenType type : types) {
        if (check(type)) {
            advance();
            return true;
        }
    }
    return false;
}

bool Parser::check(TokenType type) const {
    if (isAtEnd()) return false;
    return peek().type == type;
}

Token Parser::advance() {
    if (!isAtEnd()) current_++;
    return previous();
}

bool Parser::isAtEnd() const {
    return peek().type == TokenType::END_OF_FILE;
}

Token Parser::peek() const {
    return tokens_[current_];
}

Token Parser::previous() const {
    return tokens_[current_ - 1];
}

Token Parser::consume(TokenType type, const std::string& message) {
    if (check(type)) return advance();
    throw error(peek(), message);
}

ParseError Parser::error(const Token& token, const std::string& message) {
    std::string where = (token.type == TokenType::END_OF_FILE)
        ? "end of file"
        : "'" + token.lexeme + "'";
    std::string full = "[line " + std::to_string(token.line) + "] error: at "
                        + where + ": " + message;
    return ParseError(full);
}

// 에러 발생 후 다음 문장 경계까지 스킵 (여러 에러를 한 번에 모으기 위함)
void Parser::synchronize() {
    advance();
    while (!isAtEnd()) {
        if (previous().type == TokenType::SEMICOLON) return;

        switch (peek().type) {
            case TokenType::LET:
            case TokenType::FN:
            case TokenType::IF:
            case TokenType::WHILE:
            case TokenType::RETURN:
                return;
            default:
                break;
        }
        advance();
    }
}
