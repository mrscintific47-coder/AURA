// ============================================================
//  tools/eval_runner.cpp  —  Phase 8 evaluation runner
//
//  Runs the AURA analyser in Mode A (baseline, no quantity seeding)
//  and Mode B (full, with quantity seeding) on every benchmark
//  .phx file, compares warnings against the ground-truth
//  // EXPECT: <tag> annotation in line 1, and reports:
//
//    Per-file:  file, domain, expect, mode_a_warned, mode_b_warned,
//               mode_a_tp/fp/fn/tn, mode_b_tp/fp/fn/tn
//
//    Per-domain: aggregated TP/FP/FN/TN, precision, recall, F1 for A and B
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
#include <iomanip>
#include <iostream>
#include <map>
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
    size_t s = first_line.find("//");
    if (s == std::string::npos) return Expect::Unknown;
    std::string rest = first_line.substr(s + 2);
    size_t e = rest.find("EXPECT:");
    if (e == std::string::npos) return Expect::Unknown;
    std::string tag = rest.substr(e + 7);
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

// ── Run aura check --json (and optionally --mode-a) ──────────
std::vector<std::string> run_aura(const std::string& aura_bin,
                                   const std::string& phx_file,
                                   bool mode_a = false) {
    std::string flags = mode_a ? "--json --mode-a" : "--json";
    std::string cmd = aura_bin + " check " + flags + " \"" + phx_file + "\" 2>/dev/null";
    FILE* pipe = popen(cmd.c_str(), "r");
    if (!pipe) return {};
    std::string json;
    char buf[256];
    while (fgets(buf, sizeof(buf), pipe))
        json += buf;
    pclose(pipe);

    std::vector<std::string> codes;
    size_t pos = 0;
    while ((pos = json.find("\"code\":", pos)) != std::string::npos) {
        pos += 7;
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
struct Counts {
    int tp=0, fp=0, fn=0, tn=0;
    int total() const { return tp+fp+fn+tn; }
    int unsafe() const { return tp+fn; } // true positives expected
};

void update_counts(Counts& c, Expect expect, bool warned) {
    bool should_warn = (expect != Expect::Safe && expect != Expect::Unknown);
    if (should_warn && warned)       ++c.tp;
    else if (!should_warn && warned) ++c.fp;
    else if (should_warn && !warned) ++c.fn;
    else                             ++c.tn;
}

double precision_v(const Counts& c) {
    int denom = c.tp + c.fp;
    return denom > 0 ? static_cast<double>(c.tp) / denom : 1.0;
}
double recall_v(const Counts& c) {
    int denom = c.tp + c.fn;
    return denom > 0 ? static_cast<double>(c.tp) / denom : 1.0;
}
double f1_v(const Counts& c) {
    double p = precision_v(c), r = recall_v(c);
    return (p + r > 0) ? 2.0 * p * r / (p + r) : 0.0;
}

// ── Infer domain from file path ───────────────────────────────
// Directories directly under benchmarks/ are domain names.
std::string infer_domain(const fs::path& path, const std::string& bench_dir) {
    fs::path rel = fs::relative(path, bench_dir);
    if (rel.has_parent_path())
        return rel.parent_path().string();
    return "unknown";
}

// ── Print a counts row ────────────────────────────────────────
static void print_counts_row(std::ostream& os,
                              const std::string& label,
                              const Counts& a, const Counts& b,
                              int total_files) {
    os << std::left  << std::setw(18) << label
       << std::right << std::setw(6)  << total_files
       << std::setw(5) << a.tp << std::setw(5) << a.fp
       << std::setw(5) << a.fn << std::setw(5) << a.tn
       << std::setw(8) << std::fixed << std::setprecision(2) << f1_v(a)
       << "    "
       << std::setw(5) << b.tp << std::setw(5) << b.fp
       << std::setw(5) << b.fn << std::setw(5) << b.tn
       << std::setw(8) << std::fixed << std::setprecision(2) << f1_v(b)
       << "\n";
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
    std::cout << "file,domain,expect,"
              << "mode_a_warned,mode_a_tp,mode_a_fp,mode_a_fn,mode_a_tn,"
              << "mode_b_warned,mode_b_tp,mode_b_fp,mode_b_fn,mode_b_tn,"
              << "mode_a_warnings,mode_b_warnings\n";

    Counts mode_a_total, mode_b_total;
    std::map<std::string, std::pair<Counts,Counts>> domain_counts; // domain → {A, B}
    std::map<std::string, int> domain_files;
    int n_files = 0;

    for (const auto& path : files) {
        std::ifstream f(path);
        std::string first_line;
        std::getline(f, first_line);
        f.close();

        Expect expect = parse_expect(first_line);
        if (expect == Expect::Unknown) {
            std::cerr << "[SKIP] " << path << " — no valid EXPECT tag\n";
            continue;
        }

        std::string domain = infer_domain(path, bench_dir);

        // Mode A: baseline (no quantity seeding)
        std::vector<std::string> a_codes = run_aura(aura_bin, path.string(), true);
        bool a_warned = has_matching_warning(a_codes, expect);

        // Mode B: full quantity seeding (default)
        std::vector<std::string> b_codes = run_aura(aura_bin, path.string(), false);
        bool b_warned = has_matching_warning(b_codes, expect);

        // Per-file counts
        Counts a_local, b_local;
        update_counts(a_local, expect, a_warned);
        update_counts(b_local, expect, b_warned);

        update_counts(mode_a_total, expect, a_warned);
        update_counts(mode_b_total, expect, b_warned);
        update_counts(domain_counts[domain].first,  expect, a_warned);
        update_counts(domain_counts[domain].second, expect, b_warned);
        ++domain_files[domain];

        // Build warning strings
        auto codes_str = [](const std::vector<std::string>& c) {
            std::string s;
            for (const auto& code : c) {
                if (!s.empty()) s += "|";
                s += code;
            }
            return s;
        };

        // CSV row
        std::cout << path.filename().string() << ","
                  << domain << ","
                  << expect_name(expect) << ","
                  << (a_warned ? 1 : 0) << ","
                  << a_local.tp << "," << a_local.fp << ","
                  << a_local.fn << "," << a_local.tn << ","
                  << (b_warned ? 1 : 0) << ","
                  << b_local.tp << "," << b_local.fp << ","
                  << b_local.fn << "," << b_local.tn << ","
                  << "\"" << codes_str(a_codes) << "\","
                  << "\"" << codes_str(b_codes) << "\"\n";
        ++n_files;
    }

    // ── Summary ───────────────────────────────────────────────
    std::cerr << "\n=== AURA Phase 8 — Mode A vs Mode B Evaluation ===\n";
    std::cerr << "Files analyzed: " << n_files << "\n\n";

    // Per-domain table header
    std::cerr << std::left  << std::setw(18) << "Domain"
              << std::right << std::setw(6)  << "N"
              << "  ——— Mode A (baseline) ———         "
              << "——— Mode B (+quantity) ———\n";
    std::cerr << std::left  << std::setw(18) << ""
              << std::right << std::setw(6)  << ""
              << std::setw(5) << "TP" << std::setw(5) << "FP"
              << std::setw(5) << "FN" << std::setw(5) << "TN"
              << std::setw(8) << "F1    "
              << "    "
              << std::setw(5) << "TP" << std::setw(5) << "FP"
              << std::setw(5) << "FN" << std::setw(5) << "TN"
              << std::setw(8) << "F1\n";
    std::cerr << std::string(80, '-') << "\n";

    for (const auto& [domain, pair] : domain_counts) {
        const auto& [a, b] = pair;
        print_counts_row(std::cerr, domain, a, b, domain_files[domain]);
    }

    std::cerr << std::string(80, '-') << "\n";
    print_counts_row(std::cerr, "TOTAL", mode_a_total, mode_b_total, n_files);

    std::cerr << "\nMode A — Precision=" << precision_v(mode_a_total)
              << "  Recall=" << recall_v(mode_a_total)
              << "  F1=" << f1_v(mode_a_total) << "\n";
    std::cerr << "Mode B — Precision=" << precision_v(mode_b_total)
              << "  Recall=" << recall_v(mode_b_total)
              << "  F1=" << f1_v(mode_b_total) << "\n";

    // Delta analysis
    int fp_delta = mode_a_total.fp - mode_b_total.fp;
    std::cerr << "\nFalse-positive reduction (Mode B vs A): " << fp_delta
              << " fewer false alarms\n";
    if (mode_b_total.fn > mode_a_total.fn)
        std::cerr << "WARNING: Mode B introduces " << (mode_b_total.fn - mode_a_total.fn)
                  << " additional false negatives\n";

    return 0;
}
