// ============================================================
//  source_manager.cpp  —  Phase 1
// ============================================================

#include "source_manager.hpp"

#include <fstream>
#include <sstream>
#include <stdexcept>

namespace aura {

// ── load_file ───────────────────────────────────────────────
bool SourceManager::load_file(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;

    std::ostringstream buf;
    buf << f.rdbuf();
    m_source   = buf.str();
    m_filename = path;
    m_loaded_empty = m_source.empty();
    build_line_table();
    return true;
}

// ── load_string ─────────────────────────────────────────────
void SourceManager::load_string(std::string source, std::string filename) {
    m_source   = std::move(source);
    m_filename = std::move(filename);
    m_loaded_empty = m_source.empty();
    build_line_table();
}

// ── build_line_table ────────────────────────────────────────
// Record the byte offset of the first character of each line.
// Line 1 always starts at offset 0.
void SourceManager::build_line_table() {
    m_line_starts.clear();
    m_line_starts.push_back(0); // line 1 starts at offset 0

    for (std::uint32_t i = 0; i < m_source.size(); ++i) {
        if (m_source[i] == '\n') {
            m_line_starts.push_back(i + 1); // next line starts after \n
        }
    }
}

// ── locate ──────────────────────────────────────────────────
// Binary-search the line table to map offset → (line, col).
SourceLocation SourceManager::locate(std::uint32_t offset) const {
    // Upper-bound search: find first entry > offset, then step back one.
    std::uint32_t lo = 0;
    std::uint32_t hi = static_cast<std::uint32_t>(m_line_starts.size());

    while (lo < hi) {
        std::uint32_t mid = lo + (hi - lo) / 2;
        if (m_line_starts[mid] <= offset) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    // lo is now the index one past the line that contains `offset`
    std::uint32_t line_idx = lo - 1;              // 0-based line index
    std::uint32_t line_start = m_line_starts[line_idx];

    SourceLocation sl;
    sl.offset = offset;
    sl.length = 0;
    sl.line   = line_idx + 1;                     // 1-based
    sl.col    = offset - line_start + 1;           // 1-based
    return sl;
}

// ── text_of ─────────────────────────────────────────────────
std::string_view SourceManager::text_of(const SourceLocation& loc) const {
    if (loc.offset >= m_source.size()) return {};
    std::uint32_t len = loc.length;
    if (loc.offset + len > m_source.size()) {
        len = static_cast<std::uint32_t>(m_source.size()) - loc.offset;
    }
    return std::string_view(m_source).substr(loc.offset, len);
}

} // namespace aura
