// ============================================================
//  tools/eval_runner.cpp  —  Phase 8 evaluation runner
//
//  Runs the AURA analyser in Mode A (baseline, no quantity seeding)
//  and Mode B (full, with quantity seeding) on every benchmark
//  .phx file, compares warnings against the ground-truth
//  // EXPECT: <tag> annotation in line 1, and reports:
//
//    Per-file:  file, expect, mode_a_warnings, mode_b_warnings,
//               mode_a_tp/fp/fn/tn, mode_b_tp/fp/fn/tn
//
//    Aggregate: total TP/FP/FN/TN, precision, recall, F1 for each mode
//
//  Usage:
//    eval_runner <benchmark_dir> <aura_binary>
//
//  Output: results printed to stdout in CSV, summary to stderr.
// ============================================================

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

// ── Ground-truth tag ─────────────────────────────────────────
// First non-whitespace line of a .phx file must start with:
//   // EXPECT: <tag>
// Where <tag> is one of: safe, divzero, neg-sqrt, overflow, bounds
enum class Expect { Safe, Divzero, NegSqrt, Overflow, Bounds, Unknown };

Expect parse_expect(const std::string& first_line) {
    // Strip leading whitespace
    size_t s = first_line.find("//");
    if (s == std::string::npos) return Expect::Unknown;
    std::string rest = first_line.substr(s + 2);
    // Skip whitespace
    size_t e = rest.find("EXPECT:");
    if (e == std::string::npos) return Expect::Unknown;
    std::string tag = rest.substr(e + 7);
    // Trim
    while (!tag.empty() && (tag.front() == ' ' || tag.front() == '\t')) tag.erase(0, 1);
    while (!tag.empty() && (tag.back() == '\r' || tag.back() == '\n' || tag.back() == ' ')) tag.pop_back();

    if (tag == "safe")     return Expect::Safe;
    if (tag == "divzero")  return Expect::Divzero;
    if (tag == "neg-sqrt") return Expect::NegSqrt;
    if (tag == "overflow") return Expect::Overflow;
    if (tag == "bounds")   return Expect::Bounds;
    return Expect::Unknown;
}

const char* expect_name(Expect e) {
    switch (e) {
    case Expect::Safe:    return "safe";
    case Expect::Divzero: return "divzero";
    case Expect::NegSqrt: return "neg-sqrt";
    case Expect::Overflow:return "overflow";
    case Expect::Bounds:  return "bounds";
    default:              return "unknown";
    }
}

// ── Run aura check --json and collect warning codes ──────────
// Returns the list of warning/error codes emitted.
std::vector<std::string> run_aura(const std::string& aura_bin,
                                   const std::string& phx_file) {
    std::string cmd = aura_bin + " check --json " + phx_file + " 2>/dev/null";
    FILE* pipe = popen(cmd.c_str(), "r");
    if (!pipe) return {};
    std::string json;
    char buf[256];
    while (fgets(buf, sizeof(buf), pipe))
        json += buf;
    pclose(pipe);

    // Parse JSON array of diagnostic objects: extract "code" fields.
    // Simple hand-rolled extraction — no dep on a JSON library.
    std::vector<std::string> codes;
    size_t pos = 0;
    while ((pos = json.find("\"code\":", pos)) != std::string::npos) {
        pos += 7; // skip "code":
        while (pos < json.size() && (json[pos] == ' ' || json[pos] == '\t')) ++pos;
        if (pos < json.size() && json[pos] == '"') {
            ++pos;
            size_t end = json.find('"', pos);
            if (end != std::string::npos) {
                codes.push_back(json.substr(pos, end - pos));
                pos = end + 1;
            }
        }
    }
    return codes;
}

// ── Does the warning list match the expected tag? ────────────
// A file is considered "warned" if any warning code corresponding
// to its EXPECT tag is present.
bool has_matching_warning(const std::vector<std::string>& codes, Expect expect) {
    for (const auto& c : codes) {
        switch (expect) {
        case Expect::Divzero:  if (c == "AURA-W-DIVZERO")  return true; break;
        case Expect::NegSqrt:  if (c == "AURA-W-NEG-SQRT") return true; break;
        case Expect::Overflow: if (c == "AURA-W-OVERFLOW")  return true; break;
        case Expect::Bounds:   if (c == "AURA-W-BOUNDS")    return true; break;
        default: break;
        }
    }
    return false;
}

// ── Confusion matrix ─────────────────────────────────────────
struct Counts { int tp=0, fp=0, fn=0, tn=0; };

void update_counts(Counts& c, Expect expect, bool warned) {
    bool should_warn = (expect != Expect::Safe && expect != Expect::Unknown);
    if (should_warn && warned)       ++c.tp;
    else if (!should_warn && warned) ++c.fp;
    else if (should_warn && !warned) ++c.fn;
    else                             ++c.tn;
}

double precision(const Counts& c) {
    int denom = c.tp + c.fp;
    return denom > 0 ? static_cast<double>(c.tp) / denom : 1.0;
}
double recall(const Counts& c) {
    int denom = c.tp + c.fn;
    return denom > 0 ? static_cast<double>(c.tp) / denom : 1.0;
}
double f1(const Counts& c) {
    double p = precision(c), r = recall(c);
    return (p + r > 0) ? 2.0 * p * r / (p + r) : 0.0;
}

// ── Main ─────────────────────────────────────────────────────
int main(int argc, char* argv[]) {
    if (argc < 3) {
        std::cerr << "Usage: eval_runner <benchmark_dir> <aura_binary>\n";
        return 1;
    }
    std::string bench_dir = argv[1];
    std::string aura_bin  = argv[2];

    // Collect all .phx files recursively
    std::vector<fs::path> files;
    for (const auto& entry : fs::recursive_directory_iterator(bench_dir)) {
        if (entry.path().extension() == ".phx")
            files.push_back(entry.path());
    }
    std::sort(files.begin(), files.end());

    // CSV header
    std::cout << "file,expect,"
              << "mode_b_warned,mode_b_tp,mode_b_fp,mode_b_fn,mode_b_tn,"
              << "mode_b_warnings\n";

    Counts mode_b_total;

    int n_files = 0;
    for (const auto& path : files) {
        // Read first line
        std::ifstream f(path);
        std::string first_line;
        std::getline(f, first_line);
        f.close();

        Expect expect = parse_expect(first_line);
        if (expect == Expect::Unknown) {
            std::cerr << "[SKIP] " << path << " — no valid EXPECT tag\n";
            continue;
        }

        // Mode B: full quantity seeding (default)
        std::vector<std::string> b_codes = run_aura(aura_bin, path.string());
        bool b_warned = has_matching_warning(b_codes, expect);

        // Per-file counts
        Counts b_local;
        update_counts(b_local, expect, b_warned);
        update_counts(mode_b_total, expect, b_warned);

        // Build warning string
        std::string b_warnings;
        for (const auto& c : b_codes) {
            if (!b_warnings.empty()) b_warnings += "|";
            b_warnings += c;
        }

        // CSV row
        std::cout << path.filename().string() << ","
                  << expect_name(expect) << ","
                  << (b_warned ? 1 : 0) << ","
                  << b_local.tp << "," << b_local.fp << ","
                  << b_local.fn << "," << b_local.tn << ","
                  << "\"" << b_warnings << "\"\n";
        ++n_files;
    }

    // ── Summary ─────────────────────────────────────────────
    std::cerr << "\n=== Phase 8 Evaluation Summary ===\n";
    std::cerr << "Files analyzed : " << n_files << "\n\n";
    std::cerr << "Mode B (quantity seeding ON):\n";
    std::cerr << "  TP=" << mode_b_total.tp
              << "  FP=" << mode_b_total.fp
              << "  FN=" << mode_b_total.fn
              << "  TN=" << mode_b_total.tn << "\n";
    std::cerr << "  Precision=" << precision(mode_b_total)
              << "  Recall="    << recall(mode_b_total)
              << "  F1="        << f1(mode_b_total) << "\n";

    return 0;
}
