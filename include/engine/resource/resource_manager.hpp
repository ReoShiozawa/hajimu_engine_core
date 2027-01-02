/**
 * engine/resource/resource_manager.hpp — 非同期リソースマネージャ
 *
 * VFS + 非同期ロード + 依存グラフ + 参照カウント。
 */
#pragma once

#include "vfs.hpp"
#include "asset_handle.hpp"
#include <engine/core/types.hpp>
#include <functional>
#include <vector>
#include <unordered_map>
#include <mutex>
#include <memory>

namespace engine::resource {

// ── ローダーコールバック ────────────────────────────────
using LoaderFn = std::function<Result<void*>(const std::vector<u8>& raw_data)>;
using UnloaderFn = std::function<void(void* data)>;

// ── ResourceManager ─────────────────────────────────────
class ResourceManager {
public:
    explicit ResourceManager(VFS& vfs);
    ~ResourceManager();

    /// ローダー登録 (型ごと)
    void register_loader(TypeID type, LoaderFn loader, UnloaderFn unloader);

    /// アセット読み込み要求 (非同期)
    template <typename T>
    AssetHandle<T> load(const std::string& path) {
        auto id = load_raw(path, type_id<T>());
        return AssetHandle<T>{id};
    }

    /// 同期読み込み
    template <typename T>
    AssetHandle<T> load_sync(const std::string& path) {
        auto id = load_raw_sync(path, type_id<T>());
        return AssetHandle<T>{id};
    }

    /// 既存の非所有 API。別スレッドの unload/gc と同時に使う場合は pin を使う。
    template <typename T>
    [[nodiscard]] T* get(AssetHandle<T> handle) {
        return static_cast<T*>(pin_raw(handle.id(), type_id<T>()).get());
    }

    /// 取得時に型とロード状態を検証する。解除された ID から新たな pin は作れないが、
    /// 既存の読取り参照は、最後の利用者が手放すまで有効（再読込みやコピーは不要）。
    template <typename T>
    [[nodiscard]] std::shared_ptr<const T> pin(AssetHandle<T> handle) const {
        return std::static_pointer_cast<const T>(pin_raw(handle.id(), type_id<T>()));
    }

    // 明示的な利用者数。handle の値コピー自体は参照数を変更しない。
    bool retain_ref(u64 asset_id);
    bool release_ref(u64 asset_id);

    /// アセット解放
    void unload(u64 asset_id);

    /// 全未使用アセットを解放
    void gc();

    /// 非同期ロード処理を進める (毎フレーム呼ぶ)
    void update();

    [[nodiscard]] u32 loaded_count() const;
    [[nodiscard]] u32 pending_count() const;

private:
    u64  load_raw(const std::string& path, TypeID type);
    u64  load_raw_sync(const std::string& path, TypeID type);
    struct Record {
        AssetEntry asset;
        std::shared_ptr<void> owner;
    };
    struct Codec { LoaderFn load; UnloaderFn unload; };
    u64 start(const std::string&, TypeID, bool queue);
    void complete(u64 id);
    std::shared_ptr<void> pin_raw(u64 id, TypeID type) const;

    VFS&                                    vfs_;
    std::unordered_map<u64, Record>     assets_;
    std::unordered_map<TypeID, std::shared_ptr<const Codec>> codecs_;
    std::vector<u64>                        pending_;
    mutable std::mutex                      mutex_;
};

} // namespace engine::resource
