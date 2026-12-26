// Test only inside the dedicated empty directory supplied by the caller.
#include <engine/resource/vfs.hpp>
#include <array>
#include <filesystem>
#include <string>
using namespace engine::resource;
namespace fs = std::filesystem;
int main(int argc, char** argv) {
    if (argc!=2 || !fs::is_directory(argv[1]) || !fs::is_empty(argv[1])) return 2;
    VFS v;
    v.mount({"res://lesson",argv[1]});
    std::array<engine::u8,2> data{65,66};
    if (!v.write_file("res://lesson/nested/example.txt",data)) return 1;
    auto result = v.read_text("res://lesson/nested/example.txt");
    if (!result || *result!="AB" || v.list_dir("res://lesson/nested").size()!=1) return 1;
    if (v.exists("res://lessons/nested/example.txt") || v.read_file("res://lesson/nested") ||
        v.list_dir("res://lesson/nested/example.txt").size()!=0) return 1;
    return 0;
}
