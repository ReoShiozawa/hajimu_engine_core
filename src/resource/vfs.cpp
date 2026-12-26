/**
 * src/resource/vfs.cpp — 仮想パスを登録済みのディレクトリ内で解決する。
 * このクラスは信頼済みのローカル資産用。実行時に第三者がディレクトリの
 * 内容を入れ替えられる環境では、OSのサンドボックスも併用すること。
 */
#include <engine/resource/vfs.hpp>
#include <engine/core/log.hpp>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <limits>

namespace fs = std::filesystem;
namespace engine::resource {
namespace {
using Candidate = Result<fs::path>;

// スキーム末尾の "/" は区切りも兼ねる。assets と assets-old は別名。
Candidate candidate(const MountPoint& mp, const std::string& vpath) {
    if (mp.type != MountType::Directory || mp.prefix.empty() ||
        !vpath.starts_with(mp.prefix)) return std::unexpected(Error::NotFound);
    std::string tail = vpath.substr(mp.prefix.size());
    if (!tail.empty() && mp.prefix.back() != '/') {
        if (tail.front() != '/') return std::unexpected(Error::NotFound);
        tail.erase(0, 1);
    }
    if (mp.real_path.empty() || mp.real_path.find('\0') != std::string::npos ||
        tail.find('\0') != std::string::npos || tail.find_first_of("\\:") != std::string::npos)
        return std::unexpected(Error::InvalidArgument);
    fs::path relative(tail);
    if (relative.has_root_path()) return std::unexpected(Error::InvalidArgument);
    std::error_code ec;
    fs::path target = fs::canonical(mp.real_path, ec);
    if (ec) return std::unexpected(Error::IOError);
    for (const auto& part : relative) {
        if (part == "..") return std::unexpected(Error::PermissionDenied);
        if (part.empty() || part == ".") continue;
        target /= part;
        // ダングリングリンクも拒否する。存在しない末尾は書込時に作成可能。
        auto status = fs::symlink_status(target, ec);
        if (ec && ec != std::errc::no_such_file_or_directory)
            return std::unexpected(Error::IOError);
        if (fs::is_symlink(status)) return std::unexpected(Error::PermissionDenied);
        ec.clear();
    }
    return target;
}
}

void VFS::mount(const MountPoint& mp) {
    mounts_.push_back(mp);
    std::stable_sort(mounts_.begin(), mounts_.end(),
        [](auto& a, auto& b) { return a.priority > b.priority; });
    ENG_INFO("VFS: mounted '%s' → '%s'", mp.prefix.c_str(), mp.real_path.c_str());
}
void VFS::unmount(const std::string& prefix) {
    std::erase_if(mounts_, [&](const auto& mp) { return mp.prefix == prefix; });
}
Result<std::string> VFS::resolve(const std::string& vpath) const {
    for (const auto& mp : mounts_) {
        auto target = candidate(mp,vpath);
        if (!target) {
            if (target.error()==Error::NotFound) continue;
            return std::unexpected(target.error());
        }
        std::error_code ec;
        if (fs::exists(*target, ec)) return target->string();
        if (ec) return std::unexpected(Error::IOError);
    }
    return std::unexpected(Error::NotFound);
}
Result<std::vector<u8>> VFS::read_file(const std::string& vpath) const {
    auto target = resolve(vpath);
    if (!target) return std::unexpected(target.error());
    std::error_code ec;
    if (!fs::is_regular_file(*target,ec)) return std::unexpected(Error::IOError);
    std::ifstream file(*target, std::ios::binary | std::ios::ate);
    if (!file) return std::unexpected(Error::IOError);
    std::streamoff size = file.tellg();
    std::vector<u8> data;
    if (size < 0 || static_cast<uintmax_t>(size) > data.max_size() ||
        size > std::numeric_limits<std::streamsize>::max() || !file.seekg(0))
        return std::unexpected(Error::IOError);
    try { data.resize(static_cast<usize>(size)); }
    catch (const std::bad_alloc&) { return std::unexpected(Error::OutOfMemory); }
    if (size && !file.read(reinterpret_cast<char*>(data.data()), size))
        return std::unexpected(Error::IOError);
    return data;
}
Result<std::string> VFS::read_text(const std::string& vpath) const {
    auto data = read_file(vpath);
    if (!data) return std::unexpected(data.error());
    return std::string(data->begin(), data->end());
}
Result<void> VFS::write_file(const std::string& vpath, std::span<const u8> data) {
    for (const auto& mp : mounts_) {
        auto path = candidate(mp,vpath);
        if (!path) {
            if (path.error()==Error::NotFound) continue;
            return std::unexpected(path.error());
        }
        std::error_code ec;
        fs::create_directories(path->parent_path(),ec);
        if (ec) return std::unexpected(Error::IOError);
        if (fs::exists(*path,ec) && !fs::is_regular_file(*path,ec))
            return std::unexpected(Error::IOError);
        if (ec || data.size() > static_cast<uintmax_t>(std::numeric_limits<std::streamsize>::max()))
            return std::unexpected(Error::IOError);
        std::ofstream out(*path,std::ios::binary);
        if (!out) return std::unexpected(Error::IOError);
        if (!data.empty()) out.write(reinterpret_cast<const char*>(data.data()),
                                     static_cast<std::streamsize>(data.size()));
        out.close();
        if (!out) return std::unexpected(Error::IOError);
        return {};
    }
    return std::unexpected(Error::NotFound);
}
bool VFS::exists(const std::string& vpath) const {
    return resolve(vpath).has_value();
}
std::vector<std::string> VFS::list_dir(const std::string& vpath) const {
    std::vector<std::string> result;
    auto resolved=resolve(vpath);
    if (!resolved) return result;
    std::error_code ec;
    for (auto it=fs::directory_iterator(*resolved,ec); !ec && it!=fs::directory_iterator{}; it.increment(ec)) {
        auto status = it->symlink_status(ec);
        if (!ec && !fs::is_symlink(status)) result.push_back(it->path().filename().string());
    }
    return result;
}
} // namespace engine::resource
