#pragma once
// File helpers with the safety rules of ADR-005: atomic replacement and a backup.

#include "noor/foundation/error.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>

namespace noor::fs {

// Reads a whole file. Fails with NotFound / IoError; refuses files above `max_bytes`
// (imported files are untrusted input, spec 28.2).
[[nodiscard]] Result<std::string> read_file(const std::filesystem::path& path,
                                            std::uint64_t max_bytes = 1ull << 30);

// Writes `data` so that a crash leaves either the old or the new file, never a half-written one:
// write <path>.tmp, flush, (optionally) keep the old file as <path>.bak, then replace.
[[nodiscard]] Status write_file_atomic(const std::filesystem::path& path, std::string_view data,
                                       bool keep_backup = true);

// The same, for files a person can't make again (saved games, gameplay foundations part 7): the new file is flushed to
// the disk itself before it replaces the old one, and the replacement is written through, so a power cut (not only a
// crash) leaves the old file or the new one. Slower than write_file_atomic (it waits for the disk).
struct SafeWrite {
    bool keep_backup = true;  // the previous file kept as <path>.bak
    // Tests only: stop where a crash would (the steps' order is what keeps the old file whole). An error is returned
    // and the files are left as the crash would leave them.
    enum class Crash : std::uint8_t {
        None,
        WhileWriting,  // half of <path>.tmp written
        AfterWriting,  // <path>.tmp whole, nothing replaced
        AfterBackup,   // <path>.bak written, <path> not yet replaced
    } crash = Crash::None;
};
[[nodiscard]] Status write_file_safely(const std::filesystem::path& path, std::string_view data, const SafeWrite& options = {});

} // namespace noor::fs
