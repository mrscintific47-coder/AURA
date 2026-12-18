// ============================================================
//  interpreter.cpp  —  Phase 5: Tree-walking interpreter
// ============================================================

#include "interpreter.hpp"

#include <cassert>
#include <cmath>
#include <iostream>
#include <limits>
#include <sstream>
#include <stdexcept>

namespace aura {

// ── Value::to_string ─────────────────────────────────────────
std::string Value::to_string() const {
    if (is_int()) return std::to_string(ival);
    std::ostringstream os;
    // Print without trailing zeros where possible
    double v = fval;
    if (v == std::floor(v) && std::abs(v) < 1e15) {
        os << static_cast<std::int64_t>(v);
    } else {
        os << v;
    }
    return os.str();
}

// ── Constructor ─────────────────────────────────────────────
Interpreter::Interpreter(const SourceManager& sm, std::ostream& out,
                         InputFn input_fn, const SymbolTable* sym_tbl)
    : m_sm(sm), m_out(out), m_sym_table(sym_tbl),
      m_input_fn(input_fn ? std::move(input_fn) : [](double min, double max) {
          double v;
          std::cout << "input [" << min << ", " << max << "]: ";
          std::cin >> v;
          return v;
      }) {
    m_env.push_back({}); // global scope
}

// ── error helper ────────────────────────────────────────────
void Interpreter::error(SourceLocation loc, const std::string& msg) {
    m_errors.push_back({loc, msg});
}

// ── Scope helpers ────────────────────────────────────────────
void Interpreter::push_scope() { m_env.push_back({}); }
void Interpreter::pop_scope()  { if (m_env.size() > 1) m_env.pop_back(); }

void Interpreter::set_var(const std::string& name, Value v) {
    // Update existing variable in any scope, or create in top scope
    for (auto it = m_env.rbegin(); it != m_env.rend(); ++it) {
        if (it->count(name)) { (*it)[name] = v; return; }
    }
    m_env.back()[name] = v;
}

Value Interpreter::get_var(const std::string& name, SourceLocation loc) {
    for (auto it = m_env.rbegin(); it != m_env.rend(); ++it) {
        auto found = it->find(name);
        if (found != it->end()) return found->second;
    }
    error(loc, "undefined variable '" + name + "' at runtime");
    return Value::from_int(0);
}

// ── run ──────────────────────────────────────────────────────
bool Interpreter::run(const ProgramNode& prog) {
    exec_stmts(prog.stmts);
    return !has_errors();
}

// ── exec_stmts ───────────────────────────────────────────────
bool Interpreter::exec_stmts(const std::vector<Stmt>& stmts) {
    for (const auto& s : stmts) {
        if (!exec_stmt(s)) return false;
        if (has_errors()) return false;
    }
    return true;
}

// ── exec_stmt ────────────────────────────────────────────────
bool Interpreter::exec_stmt(const Stmt& s) {
    return std::visit([this](const auto& p) -> bool {
        using T = std::decay_t<decltype(*p)>;
        if constexpr (std::is_same_v<T, UnitDeclNode>)   return true; // no-op
        else if constexpr (std::is_same_v<T, AssignNode>) return exec_assign(*p);
        else if constexpr (std::is_same_v<T, IfNode>)     return exec_if(*p);
        else if constexpr (std::is_same_v<T, WhileNode>)  return exec_while(*p);
        else if constexpr (std::is_same_v<T, PrintNode>)  return exec_print(*p);
        else if constexpr (std::is_same_v<T, ExprStmtNode>) { eval(p->expr); return true; }
        // Phase 7
        else if constexpr (std::is_same_v<T, FnDeclNode>)      return exec_fn_decl(*p);
        else if constexpr (std::is_same_v<T, ReturnNode>)       return exec_return(*p);
        else if constexpr (std::is_same_v<T, ArrayDeclNode>)    return exec_array_decl(*p);
        else if constexpr (std::is_same_v<T, ArrayAssignNode>)  return exec_array_assign(*p);
        // Structs
        else if constexpr (std::is_same_v<T, StructDeclNode>)   return true; // type only
        else if constexpr (std::is_same_v<T, StructAssignNode>) {
            Value v = eval(p->value);
            std::string flat = p->instance + "." + p->field;
            set_var(flat, v);
            return !has_errors();
        }
        return true;
    }, s);
}

// ── exec_assign ──────────────────────────────────────────────
bool Interpreter::exec_assign(const AssignNode& node) {
    // Struct instance literal — desugar to flat field variables
    if (const auto* si = std::get_if<std::unique_ptr<StructInstanceExpr>>(&node.rhs)) {
        const StructInstanceExpr& sie = **si;
        for (const auto& fi : sie.inits) {
            Value v = eval(fi.value);
            std::string flat = node.lhs + "." + fi.field;
            set_var(flat, v);
        }
        return !has_errors();
    }
    Value v = eval(node.rhs);
    set_var(node.lhs, v);
    return !has_errors();
}

// ── exec_if ──────────────────────────────────────────────────
bool Interpreter::exec_if(const IfNode& node) {
    Value cond = eval(node.cond);
    if (cond.to_bool()) {
        return exec_block(node.then_block);
    } else if (node.else_block.has_value()) {
        return exec_block(*node.else_block);
    }
    return true;
}

// ── exec_while ───────────────────────────────────────────────
bool Interpreter::exec_while(const WhileNode& node) {
    while (true) {
        Value cond = eval(node.cond);
        if (!cond.to_bool()) break;
        if (!exec_block(node.body)) return false;
        if (has_errors()) return false;
    }
    return true;
}

// ── exec_print ───────────────────────────────────────────────
bool Interpreter::exec_print(const PrintNode& node) {
    Value v = eval(node.expr);
    m_out << v.to_string() << "\n";
    return true;
}

// ── exec_block ───────────────────────────────────────────────
bool Interpreter::exec_block(const BlockNode& block) {
    push_scope();
    bool ok = exec_stmts(block.stmts);
    pop_scope();
    return ok;
}

// ── eval ─────────────────────────────────────────────────────
Value Interpreter::eval(const Expr& e) {
    return std::visit([this](const auto& p) -> Value {
        using T = std::decay_t<decltype(*p)>;

        if constexpr (std::is_same_v<T, IntLitExpr>)
            return Value::from_int(p->value);

        else if constexpr (std::is_same_v<T, BoolLitExpr>)
            return Value::from_bool(p->value);

        else if constexpr (std::is_same_v<T, FloatLitExpr>)
            return Value::from_float(p->value);

        else if constexpr (std::is_same_v<T, PiExpr>)
            return Value::from_float(3.14159265358979323846);

        else if constexpr (std::is_same_v<T, IdentExpr>)
            return get_var(p->name, p->loc);

        else if constexpr (std::is_same_v<T, UnaryExpr>) {
            Value v = eval(p->operand);
            if (p->op == UnaryOp::Neg) {
                return v.is_float() ? Value::from_float(-v.fval)
                                    : Value::from_int(-v.ival);
            } else { // Not
                return Value::from_bool(!v.to_bool());
            }
        }

        else if constexpr (std::is_same_v<T, BinaryExpr>) {
            // Short-circuit for logical ops
            if (p->op == BinOp::And) {
                Value lv = eval(p->lhs);
                if (!lv.to_bool()) return Value::from_bool(false);
                return Value::from_bool(eval(p->rhs).to_bool());
            }
            if (p->op == BinOp::Or) {
                Value lv = eval(p->lhs);
                if (lv.to_bool()) return Value::from_bool(true);
                return Value::from_bool(eval(p->rhs).to_bool());
            }

            Value lv = eval(p->lhs);
            Value rv = eval(p->rhs);

            // Promote to float if either side is float
            bool use_float = lv.is_float() || rv.is_float();
            double ld = lv.to_double(), rd = rv.to_double();
            std::int64_t li = lv.ival,  ri = rv.ival;

            switch (p->op) {
            case BinOp::Add: return use_float ? Value::from_float(ld+rd) : Value::from_int(li+ri);
            case BinOp::Sub: return use_float ? Value::from_float(ld-rd) : Value::from_int(li-ri);
            case BinOp::Mul: return use_float ? Value::from_float(ld*rd) : Value::from_int(li*ri);
            case BinOp::Div:
                if (!use_float && ri == 0) {
                    error(p->loc, "division by zero");
                    return Value::from_int(0);
                }
                if (use_float && rd == 0.0) {
                    error(p->loc, "division by zero");
                    return Value::from_float(0.0);
                }
                return use_float ? Value::from_float(ld/rd)
                                 : Value::from_int(li/ri);
            case BinOp::Pow: {
                // Integer exponentiation
                std::int64_t exp = rv.is_int() ? rv.ival : static_cast<std::int64_t>(rv.fval);
                if (use_float) {
                    return Value::from_float(std::pow(ld, rd));
                }
                // Fast integer pow
                std::int64_t base = li, result = 1;
                for (std::int64_t i = 0; i < exp; ++i) result *= base;
                return Value::from_int(result);
            }
            case BinOp::Eq:  return Value::from_bool(use_float ? ld==rd : li==ri);
            case BinOp::NEq: return Value::from_bool(use_float ? ld!=rd : li!=ri);
            case BinOp::Lt:  return Value::from_bool(use_float ? ld< rd : li< ri);
            case BinOp::LtEq:return Value::from_bool(use_float ? ld<=rd : li<=ri);
            case BinOp::Gt:  return Value::from_bool(use_float ? ld> rd : li> ri);
            case BinOp::GtEq:return Value::from_bool(use_float ? ld>=rd : li>=ri);
            default: break;
            }
            return Value::from_int(0);
        }

        else if constexpr (std::is_same_v<T, CallExpr>) {
            Value arg = eval(p->arg);
            double x = arg.to_double();
            switch (p->fn) {
            case BuiltinFn::Sqrt:
                if (x < 0) { error(p->loc, "sqrt() of negative number"); return Value::from_float(0); }
                return Value::from_float(std::sqrt(x));
            case BuiltinFn::Sin:
                return Value::from_float(std::sin(x));
            case BuiltinFn::Cos:
                return Value::from_float(std::cos(x));
            }
            return Value::from_float(0);
        }

        else if constexpr (std::is_same_v<T, ConvertExpr>) {
            // Runtime: just return the value (unit scaling is a Phase 4 concern)
            return eval(p->expr);
        }

        else if constexpr (std::is_same_v<T, InputExpr>) {
            double v = m_input_fn(p->min_val, p->max_val);
            if (v < p->min_val) v = p->min_val;
            if (v > p->max_val) v = p->max_val;
            return Value::from_float(v);
        }

        // Phase 7
        else if constexpr (std::is_same_v<T, UserCallExpr>) {
            return eval_user_call(*p);
        }
        else if constexpr (std::is_same_v<T, ArrayIndexExpr>) {
            return eval_array_index(*p);
        }
        // Structs
        else if constexpr (std::is_same_v<T, FieldAccessExpr>) {
            std::string flat = p->instance + "." + p->field;
            return get_var(flat, p->loc);
        }
        else if constexpr (std::is_same_v<T, StructInstanceExpr>) {
            // Struct literals in expression context (unusual but legal)
            // just return 0.0 — the meaningful work is done by exec_assign
            return Value::from_float(0.0);
        }

        return Value::from_int(0);
    }, e);
}

// ── exec_fn_decl (Phase 7) ───────────────────────────────────
// No-op: functions are registered in the symbol table by the semantic pass.
bool Interpreter::exec_fn_decl(const FnDeclNode&) {
    return true; // body is visited when called
}

// ── exec_return (Phase 7) ────────────────────────────────────
// Throws ReturnSignal, caught by eval_user_call.
bool Interpreter::exec_return(const ReturnNode& node) {
    Value v = node.value.has_value() ? eval(*node.value) : Value::from_float(0.0);
    throw ReturnSignal{v};
}

// ── exec_array_decl (Phase 7) ────────────────────────────────
bool Interpreter::exec_array_decl(const ArrayDeclNode& node) {
    if (node.size < 1) {
        error(node.loc, "AURA-E-RUNTIME: array size must be >= 1");
        return false;
    }
    set_var(node.name, Value::from_array(static_cast<std::size_t>(node.size)));
    return true;
}

// ── exec_array_assign (Phase 7) ──────────────────────────────
bool Interpreter::exec_array_assign(const ArrayAssignNode& node) {
    Value arr = get_var(node.name, node.loc);
    if (!arr.is_array()) {
        error(node.loc, "AURA-E-RUNTIME: '" + node.name + "' is not an array");
        return false;
    }
    Value idx_v = eval(node.index);
    std::int64_t idx = idx_v.is_int() ? idx_v.ival
                                      : static_cast<std::int64_t>(idx_v.fval);
    if (idx < 0 || idx >= static_cast<std::int64_t>(arr.elements.size())) {
        error(node.loc,
              "AURA-E-RUNTIME: array index " + std::to_string(idx) +
              " out of bounds [0, " + std::to_string(arr.elements.size()) + ")");
        return false;
    }
    arr.elements[static_cast<std::size_t>(idx)] = eval(node.value);
    set_var(node.name, std::move(arr));
    return true;
}

// ── eval_user_call (Phase 7) ─────────────────────────────────
Value Interpreter::eval_user_call(const UserCallExpr& node) {
    if (!m_sym_table) {
        error(node.loc, "AURA-E-RUNTIME: no symbol table (internal error)");
        return Value::from_float(0.0);
    }
    const FunctionEntry* fe = m_sym_table->lookup_fn(node.fn_name);
    if (!fe || !fe->body_ptr) {
        error(node.loc,
              "AURA-E-RUNTIME: undefined function '" + node.fn_name + "'");
        return Value::from_float(0.0);
    }

    // Evaluate arguments in caller scope
    std::vector<Value> arg_vals;
    arg_vals.reserve(node.args.size());
    for (const auto& arg : node.args) {
        arg_vals.push_back(eval(arg));
    }

    // Push a fresh scope for the function
    push_scope();
    for (std::size_t i = 0; i < fe->params.size() && i < arg_vals.size(); ++i) {
        set_var(fe->params[i], arg_vals[i]);
    }

    Value ret = Value::from_float(0.0);
    try {
        exec_stmts(fe->body_ptr->stmts);
    } catch (ReturnSignal& sig) {
        ret = sig.val;
    }
    pop_scope();
    return ret;
}

// ── eval_array_index (Phase 7) ───────────────────────────────
Value Interpreter::eval_array_index(const ArrayIndexExpr& node) {
    Value arr = get_var(node.name, node.loc);
    if (!arr.is_array()) {
        error(node.loc, "AURA-E-RUNTIME: '" + node.name + "' is not an array");
        return Value::from_float(0.0);
    }
    Value idx_v = eval(node.index);
    std::int64_t idx = idx_v.is_int() ? idx_v.ival
                                      : static_cast<std::int64_t>(idx_v.fval);
    if (idx < 0 || idx >= static_cast<std::int64_t>(arr.elements.size())) {
        error(node.loc,
              "AURA-E-RUNTIME: array index " + std::to_string(idx) +
              " out of bounds [0, " + std::to_string(arr.elements.size()) + ")");
        return Value::from_float(0.0);
    }
    return arr.elements[static_cast<std::size_t>(idx)];
}

} // namespace aura
