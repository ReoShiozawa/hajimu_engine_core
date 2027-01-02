#include <engine/resource/resource_manager.hpp>
#include <engine/core/log.hpp>
#include <algorithm>
#include <atomic>
#include <limits>

namespace engine::resource {
namespace {
// 同じプロセス内でマネージャを破棄して作り直しても古い ID は復活しない。
// UINT64_MAX は枯渇の目印。周回して過去の ID を再発行しない。
u64 allocate_id() {
    static std::atomic<u64> next{1};
    auto id = next.load(std::memory_order_relaxed);
    while (id != std::numeric_limits<u64>::max()) {
        if (next.compare_exchange_weak(id, id + 1, std::memory_order_relaxed)) return id;
    }
    return 0;
}
} // namespace

ResourceManager::ResourceManager(VFS& vfs) : vfs_(vfs) {
    ENG_INFO("ResourceManager initialized");
}

ResourceManager::~ResourceManager() {
    // 呼出側が update を完了してから破棄する。既存の pin 自体は長生きできる。
    decltype(assets_) retired;
    { std::lock_guard lock(mutex_); retired.swap(assets_); pending_.clear(); }
}

void ResourceManager::register_loader(TypeID type, LoaderFn loader, UnloaderFn unloader) {
    auto replacement = std::make_shared<const Codec>(Codec{std::move(loader), std::move(unloader)});
    std::lock_guard lock(mutex_);
    codecs_[type].swap(replacement); // 古い callable の破棄も lock 解放後
}

u64 ResourceManager::start(const std::string& path, TypeID type, bool queue) {
    auto id = allocate_id();
    if (!id) return 0;
    Record record{};
    record.asset.path = path;
    record.asset.type_id = type;
    record.asset.state = AssetState::Loading;
    record.asset.ref_count = 1;
    std::lock_guard lock(mutex_);
    assets_.emplace(id, std::move(record));
    if (queue) {
        try { pending_.push_back(id); }
        catch (...) { assets_.erase(id); throw; }
    }
    return id;
}

u64 ResourceManager::load_raw(const std::string& path, TypeID type) {
    return start(path, type, true);
}

u64 ResourceManager::load_raw_sync(const std::string& path, TypeID type) {
    auto id = start(path, type, false);
    if (id) complete(id);
    return id;
}

void ResourceManager::complete(u64 id) {
    std::shared_ptr<const Codec> codec;
    std::shared_ptr<void> owner;
    usize bytes = 0;
    try {
        std::string path;
        {
            std::lock_guard lock(mutex_);
            auto record = assets_.find(id);
            if (record == assets_.end() || record->second.asset.state != AssetState::Loading) return;
            path = record->second.asset.path;
            auto found = codecs_.find(record->second.asset.type_id);
            if (found != codecs_.end()) codec = found->second;
        }
        // I/O と登録された関数は管理表のロック外。処理中も cancel/pin 可能。
        if (codec && codec->load) {
            auto raw = vfs_.read_file(path);
            if (raw) {
                auto loaded = codec->load(*raw);
                if (loaded && *loaded) {
                    bytes = raw->size();
                    owner = std::shared_ptr<void>(*loaded, [codec](void* ptr) noexcept {
                        if (!codec->unload) return; // 静的資産の非所有ローダー
                        try { codec->unload(ptr); }
                        catch (...) { ENG_ERROR("Asset unloader threw"); }
                    });
                }
            }
        }
    } catch (...) { ENG_ERROR("Asset load failed"); }

    // 失効した ID には書き戻さない。公開できない結果の後片付けは lock 解放後。
    std::lock_guard lock(mutex_);
    auto found = assets_.find(id);
    if (found == assets_.end() || found->second.asset.state != AssetState::Loading) return;
    auto& record = found->second;
    record.asset.state = owner ? AssetState::Loaded : AssetState::Failed;
    record.asset.data_size = owner ? bytes : 0;
    record.asset.data = owner.get();
    record.owner = std::move(owner);
}

void ResourceManager::unload(u64 id) {
    decltype(assets_)::node_type retired;
    {
        std::lock_guard lock(mutex_);
        retired = assets_.extract(id);
        if (!retired.empty()) std::erase(pending_, id);
    }
}

bool ResourceManager::retain_ref(u64 id) {
    std::lock_guard lock(mutex_);
    auto it = assets_.find(id);
    if (it == assets_.end() || it->second.asset.ref_count == std::numeric_limits<u32>::max()) return false;
    ++it->second.asset.ref_count;
    return true;
}

bool ResourceManager::release_ref(u64 id) {
    std::lock_guard lock(mutex_);
    auto it = assets_.find(id);
    if (it == assets_.end() || !it->second.asset.ref_count) return false;
    --it->second.asset.ref_count;
    return true;
}

void ResourceManager::gc() {
    std::vector<decltype(assets_)::node_type> retired;
    {
        std::lock_guard lock(mutex_);
        for (auto it = assets_.begin(); it != assets_.end();) {
            if (it->second.asset.ref_count) { ++it; continue; }
            // 先に空き枠を確保。途中で確保失敗してもロック下で deleter を呼ばない。
            retired.emplace_back();
            retired.back() = assets_.extract(it++);
        }
        std::erase_if(pending_, [&](u64 id) { return !assets_.contains(id); });
    }
}

void ResourceManager::update() {
    std::vector<u64> work;
    { std::lock_guard lock(mutex_); work.swap(pending_); }
    for (auto id : work) complete(id);
}

std::shared_ptr<void> ResourceManager::pin_raw(u64 id, TypeID type) const {
    std::lock_guard lock(mutex_);
    auto it = assets_.find(id);
    if (it == assets_.end() || it->second.asset.type_id != type ||
        it->second.asset.state != AssetState::Loaded) return {};
    return it->second.owner;
}

u32 ResourceManager::loaded_count() const {
    std::lock_guard lock(mutex_);
    return static_cast<u32>(std::count_if(assets_.begin(), assets_.end(),
        [](const auto& p) { return p.second.asset.state == AssetState::Loaded; }));
}

u32 ResourceManager::pending_count() const {
    std::lock_guard lock(mutex_);
    return static_cast<u32>(pending_.size());
}
} // namespace engine::resource
