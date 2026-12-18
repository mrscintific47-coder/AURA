// ============================================================
//  main.cpp  —  AURA CLI
//
//  Commands:
//    aura check [--json] [--mode-a] <file.phx>
//    aura run   <file.phx>
//    aura cfg   <file.phx>
//
//  Exit codes:
//    0  — no errors, no warnings
//    1  — one or more errors (parse / semantic / dim)
//    2  — no errors, but interval warnings emitted
// ============================================================

#include <cstring>
#include <fstream>
#include <iostream>
#include <string>

#include "source_manager.hpp"
#include "lexer.hpp"
#include "parser.hpp"
#include "semantic.hpp"
#include "dim_checker.hpp"
#include "cfg_builder.hpp"
#include "cfg.hpp"
#include "interpreter.hpp"
#include "interval_engine.hpp"
#include "token.hpp"

// ── JSON helpers ─────────────────────────────────────────────
static std::string json_escape(const std::string& s) {
    std::string out;
    for (char c : s) {
        if (c == '"')       out += "\\\"";
        else if (c == '\\') out += "\\\\";
        else if (c == '\n') out += "\\n";
        else                out += c;
    }
    return out;
}

static void print_json_errors(
    const std::string& file,
    const std::vector<aura::ParseError>& pe,
    const std::vector<aura::SemanticError>& se,
    const std::vector<aura::DimError>& de,
    const std::vector<aura::IntervalWarning>& iw)
{
    std::cout << "[\n";
    bool first = true;
    auto emit = [&](const aura::SourceLocation& loc,
                    const std::string& code,
                    const std::string& msg) {
        if (!first) std::cout << ",\n";
        first = false;
        std::cout << "  {\"file\":\"" << json_escape(file) << "\","
                  << "\"line\":"      << loc.line           << ","
                  << "\"col\":"       << loc.col            << ","
                  << "\"code\":\""    << json_escape(code)  << "\","
                  << "\"message\":\"" << json_escape(msg)   << "\"}";
    };
    for (auto& e : pe) emit(e.loc, "AURA-E-PARSE",    e.message);
    for (auto& e : se) emit(e.loc, "AURA-E-SEMANTIC",  e.message);
    for (auto& e : de) emit(e.loc, e.code,             e.message);
    for (auto& e : iw) emit(e.loc, e.code,             e.message);
    std::cout << "\n]\n";
}

static void print_cli_errors(
    const std::string& file,
    const std::vector<aura::ParseError>& pe,
    const std::vector<aura::SemanticError>& se,
    const std::vector<aura::DimError>& de,
    const std::vector<aura::IntervalWarning>& iw)
{
    for (auto& e : pe)
        std::cerr << file << ":" << e.loc.line << ":" << e.loc.col
                  << ": AURA-E-PARSE: " << e.message << "\n";
    for (auto& e : se)
        std::cerr << file << ":" << e.loc.line << ":" << e.loc.col
                  << ": AURA-E-SEMANTIC: " << e.message << "\n";
    for (auto& e : de)
        std::cerr << file << ":" << e.loc.line << ":" << e.loc.col
                  << ": " << e.code << ": " << e.message << "\n";
    for (auto& w : iw)
        std::cerr << file << ":" << w.loc.line << ":" << w.loc.col
                  << ": " << w.code << ": " << w.message << "\n";
}

// ── Full analysis pipeline ───────────────────────────────────
struct AnalysisState {
    aura::SourceManager sm;
    aura::ProgramNode   prog;
    aura::SemanticPass  sem;
    bool ok = false;

    AnalysisState(const aura::SourceManager& s,
                  aura::ProgramNode p,
                  aura::SemanticPass sp,
                  bool ok_)
        : sm(s), prog(std::move(p)), sem(std::move(sp)), ok(ok_) {}
};

// ── usage ────────────────────────────────────────────────────
static void usage(const char* argv0) {
    std::cerr
        << "Usage:\n"
        << "  " << argv0 << " check [--json] [--mode-a] <file.phx>\n"
        << "  " << argv0 << " run   <file.phx>\n"
        << "  " << argv0 << " cfg   <file.phx>\n"
        << "\nOptions (check):\n"
        << "  --json    emit diagnostics as a JSON array to stdout\n"
        << "  --mode-a  disable quantity-seeding (baseline; more false positives)\n"
        << "\nExit codes: 0=clean  1=errors  2=warnings-only\n";
}

int main(int argc, char* argv[]) {
    if (argc < 3) { usage(argv[0]); return 1; }

    std::string cmd   = argv[1];
    bool json_mode    = false;
    bool mode_a       = false;
    std::string file;

    if (cmd == "check") {
        int arg_idx = 2;
        while (arg_idx < argc && argv[arg_idx][0] == '-') {
            if (std::strcmp(argv[arg_idx], "--json") == 0)   json_mode = true;
            else if (std::strcmp(argv[arg_idx], "--mode-a") == 0) mode_a = true;
            else { usage(argv[0]); return 1; }
            ++arg_idx;
        }
        if (arg_idx >= argc) { usage(argv[0]); return 1; }
        file = argv[arg_idx];
    } else if (cmd == "run" || cmd == "cfg") {
        file = argv[2];
    } else {
        usage(argv[0]); return 1;
    }

    // ── Load source ──────────────────────────────────────────
    aura::SourceManager sm;
    if (!sm.load_file(file)) {
        std::cerr << "aura: cannot open '" << file << "'\n";
        return 1;
    }

    // ── Lex ──────────────────────────────────────────────────
    aura::Lexer lx(sm);
    auto tokens = lx.tokenise();

    // ── Parse ─────────────────────────────────────────────────
    aura::Parser parser(std::move(tokens), sm);
    auto prog = parser.parse();

    // ── Semantic ─────────────────────────────────────────────
    aura::SemanticPass sem(sm);
    sem.analyse(prog);

    // ── Dimension check ───────────────────────────────────────
    aura::DimChecker dim(sm, sem.symbol_table());
    dim.check(prog);

    // ── Interval analysis ─────────────────────────────────────
    // Mode B (default): quantity seeding ON — fewer false positives.
    // Mode A (--mode-a flag): baseline, no quantity seeding.
    bool use_mode_b = !mode_a;
    aura::CfgBuilder cfg_builder(sm, use_mode_b ? &sem.symbol_table() : nullptr);
    aura::CFG cfg = cfg_builder.build(prog);
    aura::IntervalEngine ie(sm, sem.symbol_table(), use_mode_b);
    ie.analyse(cfg);

    bool any_errors = parser.has_errors() || sem.has_errors() || dim.has_errors();

    if (cmd == "check") {
        if (json_mode) {
            print_json_errors(file, parser.errors(), sem.errors(),
                              dim.errors(), ie.warnings());
        } else {
            print_cli_errors(file, parser.errors(), sem.errors(),
                             dim.errors(), ie.warnings());
            if (!any_errors && !ie.has_warnings())
                std::cout << file << ": OK\n";
            else if (!any_errors && ie.has_warnings())
                std::cout << file << ": OK (with warnings)\n";
        }
        // Exit 0 = clean, 1 = errors, 2 = warnings-only
        if (any_errors)         return 1;
        if (ie.has_warnings())  return 2;
        return 0;
    }

    if (any_errors) {
        print_cli_errors(file, parser.errors(), sem.errors(),
                         dim.errors(), ie.warnings());
        return 1;
    }

    if (cmd == "cfg") {
        aura::CfgBuilder builder(sm, &sem.symbol_table());
        aura::CFG cfg = builder.build(prog);
        std::cout << aura::cfg_to_dot(cfg);
        return 0;
    }

    if (cmd == "run") {
        aura::Interpreter interp(sm, std::cout, nullptr, &sem.symbol_table());
        bool ok = interp.run(prog);
        if (!ok) {
            for (auto& e : interp.errors())
                std::cerr << file << ":" << e.loc.line << ":" << e.loc.col
                          << ": AURA-E-RUNTIME: " << e.message << "\n";
            return 1;
        }
        return 0;
    }

    return 0;
}
