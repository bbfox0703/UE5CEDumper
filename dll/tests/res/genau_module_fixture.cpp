// genau_scan_test's stand-in for an engine module of a modular build: a DLL with a writable data section, an executable
// section the test writes instructions into, and the engine's own exported names.
//
// The exports are DECLARED as the engine declares them, so the names come from the compiler: a name typed wrong in
// Himmel.h is not found here.

#include <cstdint>

#include "../../src/Macht.h"   // kMinScannedModuleSize

#pragma section(".fxcode", read, execute)

// As large as the smallest module the multi-module walk looks into, so the image is larger.
extern "C" __declspec(dllexport) __declspec(allocate(".fxcode")) const uint8_t g_fixtureCode[Macht::kMinScannedModuleSize] = { 0xCC };
extern "C" __declspec(dllexport) uint64_t g_fixtureData[0x200] = { 1 };

class FString { public: void* data; int num, max; };
class UEngine;
enum EFindName { FNAME_Add };

class __declspec(dllexport) FUObjectArray { public: uint8_t bytes[0x40]; };
class __declspec(dllexport) UWorldProxy { public: void* world; };
class FName {
public:
    __declspec(dllexport) FName(const wchar_t* name, EFindName find);
    __declspec(dllexport) FName(const char* name, EFindName find);
    __declspec(dllexport) void ToString(FString& out) const;
    int index;
};

__declspec(dllexport) FUObjectArray GUObjectArray;
__declspec(dllexport) UWorldProxy   GWorld;
__declspec(dllexport) UEngine*      GEngine;

// ToString holds the pool's address itself; the constructors reach it through a call.
void FName::ToString(FString& out) const { out.data = &g_fixtureData[0]; }
__declspec(noinline) static void* Resolver(int salt) {
    static volatile int s_calls;
    s_calls = s_calls + salt;
    return &g_fixtureData[0];
}
FName::FName(const wchar_t* name, EFindName find) { index = static_cast<int>(reinterpret_cast<uintptr_t>(Resolver(find))) + static_cast<int>(name[0]); }
FName::FName(const char* name, EFindName find)    { index = static_cast<int>(reinterpret_cast<uintptr_t>(Resolver(find + 1))) + name[0]; }
