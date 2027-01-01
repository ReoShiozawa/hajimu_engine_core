#include <engine/resource/resource_manager.hpp>
#include <atomic>
#include <condition_variable>
#include <cstdlib>
#include <iostream>
#include <thread>

using namespace engine;
using namespace engine::resource;
struct Text { std::string text; };
struct Wrong { int sentinel; };
#define REQUIRE(expr) do { if (!(expr)) { std::cerr << "line " << __LINE__ << ": " #expr << '\n'; std::exit(1); } } while(false)

int main(int argc, char** argv) {
    REQUIRE(argc == 2);
    VFS vfs;
    vfs.mount({"res://", argv[1]});
    const char* path = "res://resource_asset.fixture";
    std::atomic<int> allocations=0, frees=0, wrong_frees=0;
    auto decode = [&](const std::vector<u8>& bytes) -> Result<void*> {
        ++allocations;
        return new Text{std::string(bytes.begin(), bytes.end())};
    };
    auto dispose = [&](void* x) { ++frees; delete static_cast<Text*>(x); };
    std::shared_ptr<const Text> survivor;
    AssetHandle<Text> old;
    {
        ResourceManager rm(vfs);
        rm.register_loader(type_id<Text>(), decode, [&](void* x) {
            // 再入できること。登録変更後も、この資産を作った codec が片付ける。
            (void)rm.loaded_count(); dispose(x);
        });
        auto canceled = rm.load<Text>(path);
        rm.unload(canceled.id()); rm.update();
        REQUIRE(allocations==0 && !rm.pin(canceled) && !rm.retain_ref(canceled.id()));
        auto live = rm.load<Text>(path);
        REQUIRE(!rm.get(live) && !rm.pin(live) && rm.pending_count()==1);
        rm.update();
        REQUIRE(allocations==1 && rm.pending_count()==0 && rm.loaded_count()==1);
        auto a=rm.pin(live), b=rm.pin(live);
        REQUIRE(a && a==b && a.get()==rm.get(live) && a->text=="blue lantern\n");
        REQUIRE(!rm.get(AssetHandle<Wrong>{live.id()}) && !rm.pin(AssetHandle<Wrong>{live.id()}));
        REQUIRE(rm.retain_ref(live.id()) && rm.release_ref(live.id()));
        rm.gc(); REQUIRE(rm.pin(live));
        REQUIRE(rm.release_ref(live.id()) && !rm.release_ref(live.id()));
        rm.gc(); REQUIRE(!rm.pin(live) && rm.loaded_count()==0 && frees==0);
        rm.register_loader(type_id<Text>(), decode, [&](void* x) { ++wrong_frees; dispose(x); });
        a.reset(); REQUIRE(frees==0); b.reset(); REQUIRE(frees==1 && wrong_frees==0);

        // 遅い処理 A の完了が取消済みの ID を再公開せず、後発 B と混ざらない。
        std::mutex mutex; std::condition_variable cv; bool started=false, finish=false;
        rm.register_loader(type_id<Text>(), [&](const std::vector<u8>& bytes) -> Result<void*> {
            { std::unique_lock lock(mutex); started=true; cv.notify_one(); cv.wait(lock,[&]{return finish;}); }
            return decode(bytes);
        }, dispose);
        auto slow=rm.load<Text>(path);
        std::thread loader([&]{rm.update();});
        { std::unique_lock lock(mutex); cv.wait(lock,[&]{return started;}); }
        rm.unload(slow.id());
        rm.register_loader(type_id<Text>(),decode,dispose);
        auto next=rm.load_sync<Text>(path);
        REQUIRE(next.valid() && next!=slow && rm.pin(next));
        { std::lock_guard lock(mutex); finish=true; } cv.notify_one(); loader.join();
        REQUIRE(!rm.pin(slow) && !rm.retain_ref(slow.id()) && rm.loaded_count()==1);
        REQUIRE(allocations==3 && frees==2);
        old=next; survivor=rm.pin(next);
        auto bad=rm.load_sync<Text>("res://missing.asset");
        REQUIRE(bad.valid() && !rm.pin(bad));
        REQUIRE(rm.release_ref(bad.id())); rm.gc(); REQUIRE(!rm.retain_ref(bad.id()));
        rm.register_loader(type_id<Text>(), [&](const std::vector<u8>&) -> Result<void*> {throw 1;},dispose);
        auto thrown=rm.load<Text>(path); rm.update();
        REQUIRE(!rm.pin(thrown)); rm.unload(thrown.id()); rm.unload(thrown.id());
    }
    REQUIRE(survivor && survivor->text=="blue lantern\n" && allocations==3 && frees==2);
    ResourceManager next(vfs);
    next.register_loader(type_id<Text>(),decode,dispose);
    auto fresh=next.load_sync<Text>(path);
    REQUIRE(fresh!=old && !next.pin(old) && next.pin(fresh));
    survivor.reset(); next.unload(fresh.id());
    REQUIRE(allocations==frees && frees==4 && wrong_frees==0);
    std::cout<<"PASS typed shared lifetime, callback pairing/reentry, queued + in-flight cancel, cross-manager stale IDs, GC; exactly 4 creates/4 frees\n";
}
