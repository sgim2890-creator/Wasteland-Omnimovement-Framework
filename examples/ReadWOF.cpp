#include <windows.h>
#include "../include/WOF_RC1.h"

// Call after F4SE startup from your own plugin. Optional dependency.
bool ReadWOF(WOF_StateV1& state) {
    state = {};
    HMODULE module = GetModuleHandleW(L"WastelandOmnimovement.dll");
    if (!module) return false;
    auto version = reinterpret_cast<decltype(&WOF_GetAPIVersion)>(
        GetProcAddress(module,"WOF_GetAPIVersion"));
    auto readState = reinterpret_cast<decltype(&WOF_ReadState)>(
        GetProcAddress(module,"WOF_ReadState"));
    return version && readState && version()==1 &&
           readState(&state,sizeof state) && state.version==1 && state.size==sizeof state;
}
