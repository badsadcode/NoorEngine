#include "noor/foundation/file_io.h"

#include <algorithm>
#include <format>
#include <fstream>
#include <system_error>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <fcntl.h>
#include <unistd.h>
#endif

namespace noor::fs {

Result<std::string> read_file(const std::filesystem::path& path, std::uint64_t max_bytes) {
    std::error_code ec;
    const auto size = std::filesystem::file_size(path, ec);
    if (ec) {
        return fail(std::filesystem::exists(path) ? ErrorCode::IoError : ErrorCode::NotFound,
                    std::format("Cannot read '{}': {}", path.generic_string(), ec.message()));
    }
    if (size > max_bytes) {
        return fail(ErrorCode::InvalidArgument,
                    std::format("'{}' is {} bytes, above the {} byte limit", path.generic_string(), size, max_bytes));
    }
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        return fail(ErrorCode::IoError, std::format("Cannot open '{}'", path.generic_string()));
    }
    std::string data(static_cast<std::size_t>(size), '\0');
    in.read(data.data(), static_cast<std::streamsize>(size));
    if (!in) {
        return fail(ErrorCode::IoError, std::format("Short read on '{}'", path.generic_string()));
    }
    return data;
}

Status write_file_atomic(const std::filesystem::path& path, std::string_view data, bool keep_backup) {
    std::error_code ec;
    if (path.has_parent_path()) {
        std::filesystem::create_directories(path.parent_path(), ec);
        if (ec) {
            return fail(ErrorCode::IoError, std::format("Cannot create folder '{}': {}",
                                                        path.parent_path().generic_string(), ec.message()));
        }
    }

    std::filesystem::path tmp = path;
    tmp += ".tmp";
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        if (!out) {
            return fail(ErrorCode::IoError, std::format("Cannot write '{}'", tmp.generic_string()));
        }
        out.write(data.data(), static_cast<std::streamsize>(data.size()));
        out.flush();
        if (!out) {
            std::filesystem::remove(tmp, ec);
            return fail(ErrorCode::IoError, std::format("Write failed for '{}' (disk full?)", tmp.generic_string()));
        }
    }

    if (keep_backup && std::filesystem::exists(path)) {
        std::filesystem::path bak = path;
        bak += ".bak";
        std::filesystem::copy_file(path, bak, std::filesystem::copy_options::overwrite_existing, ec);
        if (ec) {
            std::filesystem::remove(tmp, ec);
            return fail(ErrorCode::IoError, std::format("Cannot keep backup '{}': {}", bak.generic_string(), ec.message()));
        }
    }

    std::filesystem::rename(tmp, path, ec);  // replaces the target atomically on NTFS and POSIX
    if (ec) {
        std::filesystem::remove(tmp, ec);
        return fail(ErrorCode::IoError, std::format("Cannot replace '{}': {}", path.generic_string(), ec.message()));
    }
    return {};
}

namespace {

// Writes `data` to `file` and waits until the disk has it (FlushFileBuffers / fsync), not only the OS's cache.
Status write_to_disk(const std::filesystem::path& file, std::string_view data) {
#ifdef _WIN32
    HANDLE h = CreateFileW(file.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return fail(ErrorCode::IoError, std::format("Cannot write '{}'", file.generic_string()));
    std::size_t done = 0;
    bool ok = true;
    while (ok && done < data.size()) {
        const DWORD chunk = static_cast<DWORD>(std::min<std::size_t>(data.size() - done, 1u << 30));
        DWORD wrote = 0;
        ok = WriteFile(h, data.data() + done, chunk, &wrote, nullptr) != 0 && wrote == chunk;
        done += wrote;
    }
    ok = ok && FlushFileBuffers(h) != 0;
    CloseHandle(h);
#else
    const int fd = ::open(file.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0) return fail(ErrorCode::IoError, std::format("Cannot write '{}'", file.generic_string()));
    std::size_t done = 0;
    bool ok = true;
    while (ok && done < data.size()) {
        const auto wrote = ::write(fd, data.data() + done, data.size() - done);
        ok = wrote > 0;
        if (ok) done += static_cast<std::size_t>(wrote);
    }
    ok = ok && ::fsync(fd) == 0;
    ::close(fd);
#endif
    if (!ok) return fail(ErrorCode::IoError, std::format("Write failed for '{}' (disk full?)", file.generic_string()));
    return {};
}

Status simulated_crash(std::string_view where) {
    return fail(ErrorCode::Cancelled, std::format("simulated crash {} (a test)", where));
}

} // namespace

Status write_file_safely(const std::filesystem::path& path, std::string_view data, const SafeWrite& options) {
    std::error_code ec;
    if (path.has_parent_path()) {
        std::filesystem::create_directories(path.parent_path(), ec);
        if (ec) {
            return fail(ErrorCode::IoError, std::format("Cannot create folder '{}': {}",
                                                        path.parent_path().generic_string(), ec.message()));
        }
    }
    std::filesystem::path tmp = path;
    tmp += ".tmp";
    using Crash = SafeWrite::Crash;
    if (options.crash == Crash::WhileWriting) {
        (void)write_to_disk(tmp, data.substr(0, data.size() / 2));
        return simulated_crash("while writing");
    }
    // 1. The new file, whole and on the disk, beside the old one.
    if (auto s = write_to_disk(tmp, data); !s) {
        std::filesystem::remove(tmp, ec);
        return s;
    }
    if (options.crash == Crash::AfterWriting) return simulated_crash("after writing");
    // 2. The old file kept (on the disk too: a copy that's only in the cache could be lost with the old one replaced).
    if (options.keep_backup && std::filesystem::exists(path)) {
        std::filesystem::path bak = path;
        bak += ".bak";
        auto old = read_file(path);
        if (old) {
            if (auto s = write_to_disk(bak, *old); !s) {
                std::filesystem::remove(tmp, ec);
                return s;
            }
        }
        // An unreadable old file (it may be what's being repaired) isn't worth keeping: go on.
    }
    if (options.crash == Crash::AfterBackup) return simulated_crash("after keeping the backup");
    // 3. One step from old to new: atomic, and written through to the disk.
#ifdef _WIN32
    if (!MoveFileExW(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        const auto why = std::system_category().message(static_cast<int>(GetLastError()));
        std::filesystem::remove(tmp, ec);
        return fail(ErrorCode::IoError, std::format("Cannot replace '{}': {}", path.generic_string(), why));
    }
#else
    std::filesystem::rename(tmp, path, ec);
    if (ec) {
        std::filesystem::remove(tmp, ec);
        return fail(ErrorCode::IoError, std::format("Cannot replace '{}': {}", path.generic_string(), ec.message()));
    }
    if (const int dir = ::open(path.parent_path().empty() ? "." : path.parent_path().c_str(), O_RDONLY); dir >= 0) {
        (void)::fsync(dir);  // the rename itself on the disk
        ::close(dir);
    }
#endif
    return {};
}

} // namespace noor::fs
