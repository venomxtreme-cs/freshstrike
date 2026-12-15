#include <nitro_utils/platform.h>
#include <cstring>
#include <cstdio>
#include <unistd.h>
#include <dlfcn.h>
#include <link.h>
#include <sys/mman.h>

namespace nitro_utils
{
    SysModule GetSysModule(const char *name)
    {
        void* handle = dlopen(name, RTLD_NOW | RTLD_NOLOAD);
        if (handle == nullptr)
            return nullptr;

        return handle;
    }

    namespace
    {
        struct ModuleSearch
        {
            const char* wanted;
            uintptr_t base;
            uintptr_t end;
            bool found;
        };

        int FindModuleCallback(dl_phdr_info* info, size_t, void* data)
        {
            auto* search = static_cast<ModuleSearch*>(data);
            if (!info->dlpi_name || !*info->dlpi_name)
                return 0;

            const char* slash = strrchr(info->dlpi_name, '/');
            const char* base_name = slash ? slash + 1 : info->dlpi_name;
            if (strcmp(info->dlpi_name, search->wanted) != 0 &&
                strcmp(base_name, search->wanted) != 0)
            {
                return 0;
            }

            uintptr_t lo = UINTPTR_MAX;
            uintptr_t hi = 0;
            for (int i = 0; i < info->dlpi_phnum; ++i)
            {
                const ElfW(Phdr)& ph = info->dlpi_phdr[i];
                if (ph.p_type != PT_LOAD)
                    continue;
                uintptr_t start = info->dlpi_addr + ph.p_vaddr;
                uintptr_t finish = start + ph.p_memsz;
                if (start < lo)
                    lo = start;
                if (finish > hi)
                    hi = finish;
            }

            if (lo != UINTPTR_MAX && hi > lo)
            {
                search->base = lo;
                search->end = hi;
                search->found = true;
                return 1;
            }
            return 0;
        }
    }

    bool GetSysModuleInfo(SysModule module, uint32_t* start_address, uint32_t* size)
    {
        if (!module || !start_address || !size)
            return false;

        Dl_info info;
        if (!dladdr(module, &info) || !info.dli_fname)
            return false;

        ModuleSearch search{};
        search.wanted = info.dli_fname;
        dl_iterate_phdr(FindModuleCallback, &search);
        if (!search.found)
            return false;

        *start_address = static_cast<uint32_t>(search.base);
        *size = static_cast<uint32_t>(search.end - search.base);
        return true;
    }

    SysModule LoadSysModule(const char* name)
    {
        if (!name || !*name)
            return nullptr;

        // Bionic does not provide RTLD_DEEPBIND/glibc's loader features and
        // Android modules are always loaded by absolute path or soname.
        void* module = dlopen(name, RTLD_NOW | RTLD_LOCAL);
        if (!module)
        {
            char with_ext[1024];
            snprintf(with_ext, sizeof(with_ext), "%s.so", name);
            module = dlopen(with_ext, RTLD_NOW | RTLD_LOCAL);
        }
        return module;
    }

    void UnloadSysModule(SysModule module)
    {
        if (!module)
            return;
        if (dlopen(nullptr, RTLD_LAZY) == module)
            return;
        dlclose(module);
    }

    void* GetProcAddress(SysModule module, const char* func_name)
    {
        if (!module || !func_name)
            return nullptr;
        return dlsym(module, func_name);
    }

    bool SetProtect(const void *addr, size_t size, ProtectMode protectMode)
    {
        int mode;
        switch (protectMode)
        {
            case ProtectMode::PROTECT_RW:
                mode = PROT_READ | PROT_WRITE;
                break;

            case ProtectMode::PROTECT_RWE:
                mode = PROT_READ | PROT_WRITE | PROT_EXEC;
                break;

            case ProtectMode::PROTECT_RE:
                mode = PROT_READ | PROT_EXEC;
                break;

            default:
                return false;
        }

        size_t pageSize = sysconf(_SC_PAGESIZE);
        size_t iaddr = reinterpret_cast<size_t>(addr);
        size_t roundAddr = iaddr & ~(pageSize - static_cast<size_t>(1));
        return mprotect(reinterpret_cast<void*>(roundAddr), size + (iaddr - roundAddr), mode) == 0;
    }
}
