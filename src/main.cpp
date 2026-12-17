// ============================================================
//  main.cpp  —  AURA CLI entry point (stub for Phase 1)
//  Full command dispatch added in Phase 5 (aura run / check / cfg).
// ============================================================

#include <iostream>
#include "source_manager.hpp"
#include "lexer.hpp"
#include "token.hpp"

int main(int argc, char* argv[]) {
    if (argc < 2) {
        std::cerr << "Usage: aura <file.phx>\n";
        return 1;
    }

    aura::SourceManager sm;
    if (!sm.load_file(argv[1])) {
        std::cerr << "aura: cannot open '" << argv[1] << "'\n";
        return 1;
    }

    aura::Lexer lexer(sm);
    auto tokens = lexer.tokenise();

    for (const auto& tok : tokens) {
        std::cout << sm.filename() << ':'
                  << tok.loc.line << ':'
                  << tok.loc.col  << "  "
                  << token_kind_name(tok.kind)
                  << "  '" << tok.lexeme << "'\n";
    }

    return 0;
}
