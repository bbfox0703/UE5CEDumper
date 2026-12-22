#pragma once
// land_handoff_test's stand-in for another copy of the dumper (landcopy_fixture.cpp): what the test hangs on its
// exports. Each hook gets the handle of the copy it was called in; an empty one gives the answer beside it.
#include <cstdint>
#include <windows.h>

struct LandCopyHooks {
    int32_t (*yield)(HMODULE self, HMODULE successor);              // 1: this call handed the process over
    void (*shutdown)(HMODULE self);
    int32_t (*hidden)(HMODULE self, uint64_t* out, int32_t cap);    // 0: no actor was left hidden
    int32_t (*forwarded)(HMODULE self, int32_t value);              // 0: UE5_LandTestForwarded, a C ABI call to forward
};
