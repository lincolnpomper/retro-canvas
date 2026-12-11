#pragma once
#include <windows.h>
#include <appmodel.h>

extern "C" HRESULT __stdcall MddBootstrapInitialize2(UINT32, PCWSTR, PACKAGE_VERSION,
                                                     UINT32) noexcept;
extern "C" void __stdcall MddBootstrapShutdown() noexcept;

inline HRESULT initializeWindowsAppRuntime() {
    PACKAGE_VERSION minimum{};
    minimum.Version = 0x1F4002A304760000u;
    return MddBootstrapInitialize2(0x00010008, L"", minimum, 0x0010);
}
