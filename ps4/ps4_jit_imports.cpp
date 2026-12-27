// PS4-Kit compatibility (AI-assisted). OpenOrbis declares these JIT APIs
// but its public link stubs may not export them. Resolve only real exports
// through the normal module loader. No kernel patches or fabricated handles.
// Needs proper testing on the console.
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace {
// Public OpenOrbis OrbisKernelModuleInfo ABI (also used by ps4-kit).
struct ModuleSegment {
    void* address;
    std::uint32_t size;
    std::int32_t prot;
};
struct ModuleInfo {
    std::size_t size;
    char name[256];
    ModuleSegment segments[4];
    std::uint32_t segmentCount;
    std::uint8_t fingerprint[20];
};
static_assert(sizeof(ModuleInfo) == 352);
constexpr auto kNotImplemented = static_cast<std::int32_t>(0x8002004eU); // ENOSYS
constexpr auto kInvalid = static_cast<std::int32_t>(0x80020016U); // EINVAL

extern "C" std::int32_t sceKernelGetModuleList(std::uint32_t*, std::size_t, std::size_t*);
extern "C" std::int32_t sceKernelGetModuleInfo(std::uint32_t, ModuleInfo*);
extern "C" std::int32_t sceKernelDlsym(std::int32_t, const char*, void**);

bool IsKernelModule(const char* name)
{
    const char* base = std::strrchr(name, '/');
    base = base ? base + 1 : name;
    return std::strcmp(base, "libkernel.sprx") == 0 ||
           std::strcmp(base, "libkernel_sys.sprx") == 0 ||
           std::strcmp(base, "libkernel_web.sprx") == 0 ||
           std::strcmp(base, "libkernel") == 0 ||
           std::strcmp(base, "libkernel_sys") == 0 ||
           std::strcmp(base, "libkernel_web") == 0;
}

template <typename Function>
Function Resolve(const char* name)
{
    std::uint32_t handles[256]{};
    std::size_t count = 0;
    if (sceKernelGetModuleList(handles, 256, &count) != 0)
        return nullptr;
    for (std::size_t i = 0; i < count && i < 256; ++i)
    {
        ModuleInfo info{};
        info.size = sizeof(info);
        if (sceKernelGetModuleInfo(handles[i], &info) != 0)
            continue;
        info.name[sizeof(info.name) - 1] = '\0';
        if (!IsKernelModule(info.name))
            continue;
        void* address = nullptr;
        if (sceKernelDlsym(static_cast<std::int32_t>(handles[i]), name, &address) == 0 && address)
            return reinterpret_cast<Function>(address);
    }
    return nullptr;
}
} // namespace

// Match ps4-kit's PS4 ABI (name is a pointer); legacy PS5 call sites pass 0.
extern "C" std::int32_t __wrap_sceKernelJitCreateSharedMemory(
    const char* name, std::size_t size, std::int32_t protection, std::int32_t* destination)
{
    if (!destination)
        return kInvalid;
    *destination = -1;
    using Function = std::int32_t (*)(const char*, std::size_t, std::int32_t, std::int32_t*);
    const auto fn = Resolve<Function>("sceKernelJitCreateSharedMemory");
    return fn ? fn(name, size, protection, destination) : kNotImplemented;
}

extern "C" std::int32_t __wrap_sceKernelJitCreateAliasOfSharedMemory(
    std::int32_t handle, std::int32_t protection, std::int32_t* destination)
{
    if (!destination)
        return kInvalid;
    *destination = -1;
    using Function = std::int32_t (*)(std::int32_t, std::int32_t, std::int32_t*);
    const auto fn = Resolve<Function>("sceKernelJitCreateAliasOfSharedMemory");
    return fn ? fn(handle, protection, destination) : kNotImplemented;
}

extern "C" std::int32_t __wrap_sceKernelJitMapSharedMemory(
    std::int32_t handle, std::int32_t protection, void** destination)
{
    if (!destination)
        return kInvalid;
    *destination = nullptr;
    using Function = std::int32_t (*)(std::int32_t, std::int32_t, void**);
    const auto fn = Resolve<Function>("sceKernelJitMapSharedMemory");
    return fn ? fn(handle, protection, destination) : kNotImplemented;
}
