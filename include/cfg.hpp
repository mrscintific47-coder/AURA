#pragma once
// ============================================================
//  cfg.hpp  —  Phase 5: Control Flow Graph (basic-block IR)
//
//  AURA lowers the AST to a basic-block CFG for interval
//  analysis (Phase 6).  No SSA or phi-nodes (spec §IR).
//
//  Each BasicBlock holds a linear sequence of Instructions
//  ending with exactly one Terminator.
//
//  Instruction forms (3-address-like):
//    Assign     t  = src                 (copy / constant)
//    BinOp      t  = l op r
//    UnaryOp    t  = op src
//    InputInstr t  = input(min, max)
//    CallInstr  t  = fn(arg)             (sqrt/sin/cos)
//    ConvertInstr t = convert(src, unit)
//    PrintInstr       print(src)
//
//  Terminators:
//    Jump        → target_bb
//    CondBranch  cond → true_bb / false_bb
//    Exit
// ============================================================

#include "source_manager.hpp"
#include "ast.hpp"

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace aura {

// ── Operand ──────────────────────────────────────────────────
// A temporary variable name or a literal constant.
struct Operand {
    enum class Kind { Var, IntConst, FloatConst };
    Kind        kind  = Kind::Var;
    std::string name;        // for Var
    double      fval  = 0.0; // for FloatConst
    std::int64_t ival = 0;   // for IntConst

    static Operand var(std::string n)     { Operand o; o.kind=Kind::Var;        o.name=std::move(n); return o; }
    static Operand iconst(std::int64_t v) { Operand o; o.kind=Kind::IntConst;   o.ival=v;            return o; }
    static Operand fconst(double v)       { Operand o; o.kind=Kind::FloatConst; o.fval=v;            return o; }

    bool is_var()   const { return kind == Kind::Var; }
    bool is_const() const { return kind != Kind::Var; }
    std::string to_string() const;
};

// ── Instructions ─────────────────────────────────────────────
struct InstrAssign   { std::string dest; Operand src;
                       SourceLocation loc;             // source location (for diagnostics)
                     };
struct InstrBinOp    { std::string dest; BinOp op; Operand lhs; Operand rhs;
                       bool is_int = false; // true when result type is int (overflow check)
                       SourceLocation loc;  // location of the operator in source
                     };
struct InstrUnaryOp  { std::string dest; UnaryOp op; Operand src; };
struct InstrInput    { std::string dest; double min_val; double max_val;
                       std::optional<TokenKind> quantity; // nullopt = no annotation
                       SourceLocation loc;               // location of input() call
                     };
struct InstrCall     { std::string dest; BuiltinFn fn; Operand arg;
                       SourceLocation loc;               // location of call in source
                     };
struct InstrConvert  { std::string dest; Operand src; std::string unit; };
struct InstrPrint    { Operand src; };
// Phase 7: array instructions
struct InstrArrayDecl  { std::string name; std::int64_t size; };
struct InstrArrayRead  { std::string dest; std::string arr; Operand idx; SourceLocation loc; };
struct InstrArrayWrite { std::string arr;  Operand idx;  Operand val;  SourceLocation loc; };

using Instr = std::variant<
    InstrAssign,
    InstrBinOp,
    InstrUnaryOp,
    InstrInput,
    InstrCall,
    InstrConvert,
    InstrPrint,
    // Phase 7
    InstrArrayDecl,
    InstrArrayRead,
    InstrArrayWrite
>;

// ── Terminators ──────────────────────────────────────────────
struct TermJump       { std::uint32_t target; };
struct TermCondBranch { Operand cond; std::uint32_t true_bb; std::uint32_t false_bb; };
struct TermExit       {};

using Terminator = std::variant<TermJump, TermCondBranch, TermExit>;

// ── BasicBlock ───────────────────────────────────────────────
struct BasicBlock {
    std::uint32_t         id;
    std::string           label;        // e.g. "entry", "bb1", "loop_body"
    std::vector<Instr>    instrs;
    Terminator            term = TermExit{};

    // Successor IDs (derived from term for convenience)
    std::vector<std::uint32_t> successors() const;
};

// ── CFG ──────────────────────────────────────────────────────
struct CFG {
    std::vector<BasicBlock> blocks;   // blocks[0] is always entry
    std::uint32_t           next_tmp = 0; // counter for temp variable names

    std::uint32_t  entry_id()  const { return 0; }
    BasicBlock&    entry()           { return blocks[0]; }

    // Allocate a new block; returns its id
    std::uint32_t  new_block(std::string label = "");

    // Current (last) block being built
    BasicBlock&    current()         { return blocks.back(); }

    // Fresh temporary variable name
    std::string    fresh_tmp();
};

// ── Graphviz export ──────────────────────────────────────────
std::string cfg_to_dot(const CFG& cfg, const std::string& graph_name = "cfg");

} // namespace aura
