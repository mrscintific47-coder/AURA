#pragma once
// ============================================================
//  source_manager.hpp  —  Phase 1: Source Manager
//
//  Responsibilities:
//    - Load a .phx source file into memory.
//    - Map any byte offset to a (line, column) span.
//    - Provide a SourceLocation type used by the Lexer and
//      all subsequent passes for diagnostics.
// ============================================================

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace aura {

// ── SourceLocation ──────────────────────────────────────────
// A half-open byte range [start, end) in the source buffer,
// together with the resolved line and column of `start`.
// Lines and columns are 1-based to match editor conventions.
struct SourceLocation {
    std::uint32_t offset = 0;   // byte offset of token start
    std::uint32_t length = 0;   // byte length of token text
    std::uint32_t line   = 1;   // 1-based line number
    std::uint32_t col    = 1;   // 1-based column number

    bool operator==(const SourceLocation&) const = default;
};

// ── SourceManager ───────────────────────────────────────────
class SourceManager {
public:
    // Load source from a file on disk.
    // Returns false and sets error_msg if the file cannot be opened.
    bool load_file(const std::string& path);

    // Load source directly from a string (useful for unit tests).
    void load_string(std::string source, std::string filename = "<string>");

    // Resolve a byte offset to a SourceLocation (line + col filled in).
    SourceLocation locate(std::uint32_t offset) const;

    // Accessors
    std::string_view source()   const { return m_source; }
    const std::string& filename() const { return m_filename; }
    bool   is_loaded()          const { return !m_source.empty() || m_loaded_empty; }

    // Return the source text of a given location span.
    std::string_view text_of(const SourceLocation& loc) const;

private:
    std::string              m_source;
    std::string              m_filename;
    std::vector<std::uint32_t> m_line_starts; // byte offset of each line's first char
    bool                     m_loaded_empty = false;

    void build_line_table();
};

} // namespace aura
