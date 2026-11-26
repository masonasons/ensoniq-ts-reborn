// DECISION A141: Windows 7 stand-ins for the newer functions the libraries TS Reborn links call and YY-Thunks (linked in
// too) does not cover. Each calls the real function when Windows has it. Compiled into each Windows binary, ahead of
// the system's import libraries, so these definitions take the place of the imports, as YY-Thunks' own do. After the
// user's FastChat (src/core/platform/win7_compat.cpp).
#ifdef _WIN32

#include <windows.h>

namespace {

FARPROC systemFunction(const wchar_t* dll, const char* name) {
    HMODULE module = GetModuleHandleW(dll);
    if (module == nullptr) module = LoadLibraryW(dll);
    return module != nullptr ? GetProcAddress(module, name) : nullptr;
}

}  // namespace

// UIAutomationCore, Windows 8 and later (JUCE's accessibility, Prism's UIA backend). Declared here rather than from
// the SDK header, which would make it an import.
extern "C" HRESULT WINAPI UiaDisconnectProvider(void* provider) {
    using Fn = HRESULT(WINAPI*)(void*);
    static const Fn real = reinterpret_cast<Fn>(systemFunction(L"uiautomationcore.dll", "UiaDisconnectProvider"));
    return real != nullptr ? real(provider) : S_OK;  // Windows 7: nothing is connected to disconnect
}
extern "C" const void* __imp_UiaDisconnectProvider = reinterpret_cast<const void*>(&UiaDisconnectProvider);

// user32, Windows 10 1607 and later. windows.h declares it as an import, so the stand-in has a name of its own and
// fills the import's slot. Windows 7 has no per-thread DPI awareness: null, the call's failure value, which callers
// take as "unchanged".
namespace {
DPI_AWARENESS_CONTEXT WINAPI setThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT context) {
    using Fn = DPI_AWARENESS_CONTEXT(WINAPI*)(DPI_AWARENESS_CONTEXT);
    static const Fn real = reinterpret_cast<Fn>(systemFunction(L"user32.dll", "SetThreadDpiAwarenessContext"));
    return real != nullptr ? real(context) : nullptr;
}
}  // namespace
extern "C" const void* __imp_SetThreadDpiAwarenessContext =
    reinterpret_cast<const void*>(&setThreadDpiAwarenessContext);

#endif
