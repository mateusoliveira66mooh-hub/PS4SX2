// Host-side mocked loader regression test (AI-assisted).
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <initializer_list>

extern "C" int sceKernelJitCreateSharedMemory(const char*, std::size_t, int, int*);
extern "C" int sceKernelJitCreateAliasOfSharedMemory(int, int, int*);
extern "C" int sceKernelJitMapSharedMemory(int, int, void**);
namespace {
enum Mode { Available, Missing, LoaderError, Denied, NullExport };
Mode mode = Available;
int called = 0;
int storage;
int Create(const char* name, std::size_t size, int prot, int* out)
{
    assert(name == nullptr && size == 16384 && prot == 7);
    ++called;
    if (mode == Denied) return -123;
    *out = 12;
    return 0;
}
int Alias(int handle, int prot, int* out)
{
    assert(handle == 12 && prot == 3);
    ++called;
    *out = 13;
    return 0;
}
int Map(int handle, int prot, void** out)
{
    assert(handle == 12 && prot == 7);
    ++called;
    *out = &storage;
    return 0;
}
}
extern "C" int sceKernelGetModuleList(std::uint32_t* handles, std::size_t capacity, std::size_t* count)
{
    assert(capacity == 256);
    if (mode == LoaderError) return -1;
    handles[0] = 8; handles[1] = 9; *count = 2;
    return 0;
}
extern "C" int sceKernelGetModuleInfo(std::uint32_t handle, void* info)
{
    assert(*static_cast<std::size_t*>(info) == 352);
    std::strcpy(static_cast<char*>(info) + sizeof(std::size_t), handle == 8 ? "eboot.bin" : "/system/common/lib/libkernel.sprx");
    return 0;
}
extern "C" int sceKernelDlsym(int handle, const char* name, void** out)
{
    assert(handle == 9);
    if (mode == Missing) return -1;
    if (mode == NullExport) { *out = nullptr; return 0; }
    if (!std::strcmp(name, "sceKernelJitCreateSharedMemory")) *out = reinterpret_cast<void*>(Create);
    else if (!std::strcmp(name, "sceKernelJitCreateAliasOfSharedMemory")) *out = reinterpret_cast<void*>(Alias);
    else if (!std::strcmp(name, "sceKernelJitMapSharedMemory")) *out = reinterpret_cast<void*>(Map);
    else return -1;
    return 0;
}
int main()
{
    int fd = 0, alias = 0;
    void* view = nullptr;
    assert(sceKernelJitCreateSharedMemory(nullptr, 16384, 7, &fd) == 0 && fd == 12);
    assert(sceKernelJitCreateAliasOfSharedMemory(fd, 3, &alias) == 0 && alias == 13);
    assert(sceKernelJitMapSharedMemory(fd, 7, &view) == 0 && view == &storage);
    assert(called == 3);
    for (const auto state : {Missing, LoaderError, NullExport}) {
        mode = state; fd = 99; alias = 99; view = &storage;
        assert(sceKernelJitCreateSharedMemory(nullptr, 16384, 7, &fd) != 0 && fd == -1);
        assert(sceKernelJitCreateAliasOfSharedMemory(12, 3, &alias) != 0 && alias == -1);
        assert(sceKernelJitMapSharedMemory(12, 7, &view) != 0 && view == nullptr);
    }
    assert(called == 3);
    mode = Denied;
    assert(sceKernelJitCreateSharedMemory(nullptr, 16384, 7, &fd) == -123 && fd == -1);
    assert(called == 4);
    assert(sceKernelJitCreateSharedMemory(nullptr, 16384, 7, nullptr) != 0);
    assert(sceKernelJitCreateAliasOfSharedMemory(12, 3, nullptr) != 0);
    assert(sceKernelJitMapSharedMemory(12, 7, nullptr) != 0);
}
