#pragma once
// ============================================================
//  interpreter.hpp  —  Phase 5: Tree-walking interpreter
//
//  Executes a type-checked PHYSIX program by directly
//  evaluating the AST.  Used by `aura run`.
//
//  Built-ins: print, sqrt, sin, cos, pi, input(min,max)
//  Arithmetic: +, -, *, /, ^, unary -, !
//  Control:    if/else, while
// ============================================================

#include "ast.hpp"
#include "source_manager.hpp"

#include <functional>
#include <iostream>
#include <string>
#include <unordered_map>
#include <variant>
#include <vector>

namespace aura {

// ── RuntimeError ────────────────────────────────────────────
struct RuntimeError {
    SourceLocation loc;
    std::string    message;
};

// ── Value (runtime value) ───────────────────────────────────
struct Value {
    enum class Kind { Int, Float };
    Kind         kind  = Kind::Int;
    std::int64_t ival  = 0;
    double       fval  = 0.0;

    static Value from_int  (std::int64_t v) { Value r; r.kind=Kind::Int;   r.ival=v;            return r; }
    static Value from_float(double v)       { Value r; r.kind=Kind::Float; r.fval=v;            return r; }
    static Value from_bool (bool b)         { return from_int(b ? 1 : 0); }

    bool   is_int()   const { return kind == Kind::Int; }
    bool   is_float() const { return kind == Kind::Float; }
    double to_double()const { return is_float() ? fval : static_cast<double>(ival); }
    bool   to_bool()  const { return is_int() ? (ival != 0) : (fval != 0.0); }
    std::string to_string() const;
};

// ── Interpreter ─────────────────────────────────────────────
class Interpreter {
public:
    // input_fn: called when input(min,max) is encountered.
    // Default reads from stdin.  Tests can inject a custom supplier.
    using InputFn = std::function<double(double min, double max)>;

    explicit Interpreter(
        const SourceManager& sm,
        std::ostream& out    = std::cout,
        InputFn input_fn     = nullptr);

    // Execute the program.  Returns false if a runtime error occurred.
    bool run(const ProgramNode& prog);

    bool                              has_errors() const { return !m_errors.empty(); }
    const std::vector<RuntimeError>&  errors()     const { return m_errors; }

private:
    const SourceManager& m_sm;
    std::ostream&        m_out;
    InputFn              m_input_fn;
    std::vector<RuntimeError> m_errors;

    // Runtime environment: stack of scopes (innermost last)
    std::vector<std::unordered_map<std::string, Value>> m_env;

    void  error(SourceLocation loc, const std::string& msg);

    void  push_scope();
    void  pop_scope();
    void  set_var(const std::string& name, Value v);
    Value get_var(const std::string& name, SourceLocation loc);

    // Statement executors
    bool exec_stmts(const std::vector<Stmt>& stmts);
    bool exec_stmt(const Stmt& s);
    bool exec_assign(const AssignNode& node);
    bool exec_if(const IfNode& node);
    bool exec_while(const WhileNode& node);
    bool exec_print(const PrintNode& node);
    bool exec_block(const BlockNode& block);

    // Expression evaluator
    Value eval(const Expr& e);
};

} // namespace aura
