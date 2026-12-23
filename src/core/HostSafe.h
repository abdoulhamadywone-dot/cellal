// Diagnostic Music — leaving the host cleanly.
//
// When the last instance of an effect is removed, some hosts (Cubase 5) unload its file at once, while
// Windows may still have something to finish in it (a network answer, a display clean-up): the host then
// crashes or stays blocked. Keeping the file loaded until the host itself closes avoids all of these.
#pragma once
#if defined(_WIN32)
// (declared here rather than with windows.h, whose macros disturb the code that follows)
struct HINSTANCE__;
extern "C" __declspec(dllimport) int __stdcall GetModuleHandleExW(unsigned long, const wchar_t*, struct HINSTANCE__**);
#else
 #include <dlfcn.h>
#endif

namespace dm {
inline void keepModuleLoaded() {
    static const bool done = [] {
#if defined(_WIN32)
        struct HINSTANCE__* m = nullptr;
        GetModuleHandleExW(0x4ul | 0x1ul /* from an address, pinned */, reinterpret_cast<const wchar_t*>(&keepModuleLoaded), &m);
        return m != nullptr;
#else
        Dl_info i {};
        if (dladdr(reinterpret_cast<void*>(&keepModuleLoaded), &i) == 0 || i.dli_fname == nullptr) return false;
        return dlopen(i.dli_fname, RTLD_LAZY | RTLD_NOLOAD | RTLD_NODELETE) != nullptr;
#endif
    }();
    (void) done;
}
} // namespace dm
