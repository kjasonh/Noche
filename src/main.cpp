#include "lexer/lexer.h"
#include "parser/parser.h"
#include "semantic/type_checker.h"
#include "interpreter/interpreter.h"
#include <iostream>
#include <fstream>
#include <sstream>

int main(int argc, char* argv[]) {
    std::string source;

    if (argc >= 2) {
        std::ifstream file(argv[1]);
        if (!file) {
            std::cerr << "cannot open file: " << argv[1] << std::endl;
            return 1;
        }
        std::stringstream buf;
        buf << file.rdbuf();
        source = buf.str();
    } 
    else {
        std::cerr << "usage: noche <file.nch>" << std::endl;
        return 1;
    }

    // 1. Lexing
    Lexer lexer(source);
    std::vector<Token> tokens = lexer.scanTokens();
    if (!lexer.getErrors().empty()) {
        std::cerr << "--- Lexer errors ---\n";
        for (const auto& [line, msg] : lexer.getErrors()) {
            std::cerr << "line " << line << ": " << msg << std::endl;
        }
        return 1;
    }

    // 2. Parsing
    Parser parser(tokens);
    std::vector<StmtPtr> statements = parser.parse();
    if (!parser.getErrors().empty()) {
        std::cerr << "--- Parser errors ---\n";
        for (const auto& msg : parser.getErrors()) {
            std::cerr << msg << std::endl;
        }
        return 1;
    }

    // 3. Semantic Analysis
    TypeChecker typeChecker;
    if (!typeChecker.check(statements)) {
        std::cerr << "--- Type errors ---\n";
        for (const auto& msg : typeChecker.getErrors()) {
            std::cerr << msg << std::endl;
        }
        return 1;
    }

    // 4. Interpreting
    Interpreter interpreter;
    try {
        interpreter.run(statements);
    } catch (const RuntimeError& e) {
        std::cerr << "--- Runtime error ---\n" << e.what() << std::endl;
        return 1;
    }

    return 0;
}
