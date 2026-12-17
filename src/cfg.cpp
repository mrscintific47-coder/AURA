// ============================================================
//  cfg.cpp  —  Phase 5: CFG data structures + Graphviz export
// ============================================================

#include "cfg.hpp"

#include <sstream>
#include <cassert>

namespace aura {

// ── Operand::to_string ──────────────────────────────────────
std::string Operand::to_string() const {
    switch (kind) {
    case Kind::Var:        return name;
    case Kind::IntConst:   return std::to_string(ival);
    case Kind::FloatConst: { std::ostringstream os; os << fval; return os.str(); }
    }
    return "?";
}

// ── BasicBlock::successors ───────────────────────────────────
std::vector<std::uint32_t> BasicBlock::successors() const {
    return std::visit([](const auto& t) -> std::vector<std::uint32_t> {
        using T = std::decay_t<decltype(t)>;
        if constexpr (std::is_same_v<T, TermJump>)
            return {t.target};
        else if constexpr (std::is_same_v<T, TermCondBranch>)
            return {t.true_bb, t.false_bb};
        else
            return {};
    }, term);
}

// ── CFG::new_block ───────────────────────────────────────────
std::uint32_t CFG::new_block(std::string label) {
    std::uint32_t id = static_cast<std::uint32_t>(blocks.size());
    BasicBlock bb;
    bb.id    = id;
    bb.label = label.empty() ? ("bb" + std::to_string(id)) : label;
    blocks.push_back(std::move(bb));
    return id;
}

// ── CFG::fresh_tmp ───────────────────────────────────────────
std::string CFG::fresh_tmp() {
    return "t" + std::to_string(next_tmp++);
}

// ── Instr formatting helper ──────────────────────────────────
static std::string instr_to_string(const Instr& ins) {
    return std::visit([](const auto& i) -> std::string {
        using T = std::decay_t<decltype(i)>;
        if constexpr (std::is_same_v<T, InstrAssign>)
            return i.dest + " = " + i.src.to_string();
        else if constexpr (std::is_same_v<T, InstrBinOp>)
            return i.dest + " = " + i.lhs.to_string() +
                   " " + binop_symbol(i.op) + " " + i.rhs.to_string();
        else if constexpr (std::is_same_v<T, InstrUnaryOp>)
            return i.dest + " = " + unaryop_symbol(i.op) + i.src.to_string();
        else if constexpr (std::is_same_v<T, InstrInput>)
            return i.dest + " = input(" + std::to_string(i.min_val) +
                   ", " + std::to_string(i.max_val) + ")";
        else if constexpr (std::is_same_v<T, InstrCall>)
            return i.dest + " = " + builtin_fn_name(i.fn) +
                   "(" + i.arg.to_string() + ")";
        else if constexpr (std::is_same_v<T, InstrConvert>)
            return i.dest + " = convert(" + i.src.to_string() +
                   ", " + i.unit + ")";
        else if constexpr (std::is_same_v<T, InstrPrint>)
            return "print(" + i.src.to_string() + ")";
        // Phase 7
        else if constexpr (std::is_same_v<T, InstrArrayDecl>)
            return i.name + " = arr[" + std::to_string(i.size) + "]";
        else if constexpr (std::is_same_v<T, InstrArrayRead>)
            return i.dest + " = " + i.arr + "[" + i.idx.to_string() + "]";
        else if constexpr (std::is_same_v<T, InstrArrayWrite>)
            return i.arr + "[" + i.idx.to_string() + "] = " + i.val.to_string();
        return "?";
    }, ins);
}

// ── cfg_to_dot ───────────────────────────────────────────────
std::string cfg_to_dot(const CFG& cfg, const std::string& graph_name) {
    std::ostringstream os;
    os << "digraph " << graph_name << " {\n";
    os << "    node [shape=record fontname=\"Courier\" fontsize=10];\n";
    os << "    rankdir=TB;\n\n";

    for (const auto& bb : cfg.blocks) {
        // Build label: block id + each instruction on its own line
        os << "    bb" << bb.id << " [label=\"{" << bb.label;
        for (const auto& ins : bb.instrs) {
            std::string s = instr_to_string(ins);
            // Escape special dot characters
            std::string escaped;
            for (char c : s) {
                if (c == '"')       escaped += "\\\"";
                else if (c == '<')  escaped += "\\<";
                else if (c == '>')  escaped += "\\>";
                else if (c == '{')  escaped += "\\{";
                else if (c == '}')  escaped += "\\}";
                else if (c == '|')  escaped += "\\|";
                else                escaped += c;
            }
            os << " | " << escaped;
        }
        // Terminator
        std::string term_str = std::visit([](const auto& t) -> std::string {
            using T = std::decay_t<decltype(t)>;
            if constexpr (std::is_same_v<T, TermJump>)
                return "jump bb" + std::to_string(t.target);
            else if constexpr (std::is_same_v<T, TermCondBranch>)
                return "if cond → bb" + std::to_string(t.true_bb) +
                       " / bb" + std::to_string(t.false_bb);
            else
                return "exit";
        }, bb.term);
        os << " | " << term_str;
        os << "}\"];\n";
    }

    os << "\n";

    // Edges
    for (const auto& bb : cfg.blocks) {
        auto succs = bb.successors();
        if (std::holds_alternative<TermCondBranch>(bb.term)) {
            const auto& cb = std::get<TermCondBranch>(bb.term);
            os << "    bb" << bb.id << " -> bb" << cb.true_bb
               << " [label=\"T\"];\n";
            os << "    bb" << bb.id << " -> bb" << cb.false_bb
               << " [label=\"F\"];\n";
        } else {
            for (auto s : succs)
                os << "    bb" << bb.id << " -> bb" << s << ";\n";
        }
    }

    os << "}\n";
    return os.str();
}

} // namespace aura
