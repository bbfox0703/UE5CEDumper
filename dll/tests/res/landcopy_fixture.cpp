// [CPP-TEST-TARGET-GAP-2026-11-23] land_handoff_test's stand-in for another copy of the dumper mapped beside this one.
//
// One DLL, linked /NOENTRY (no CRT), with the exports Land reads and calls, each going to a hook of the test's. The test
// loads it several times under different file names: the loader maps each file as a module of its own, so the order of
// the copies, their exports and their VERSIONINFO (landcopy_fixture.rc) are the real thing. A copy of an older build is
// made by renaming an export in the mapped image.
//
// The mailbox and the contract block each have a section, so the test can take one's pages away and leave the other's.

#include "landcopy_fixture.h"
#include "../../src/Mimic.h"

extern "C" IMAGE_DOS_HEADER __ImageBase;
static HMODULE Self() { return reinterpret_cast<HMODULE>(&__ImageBase); }

#pragma section(".lcbox", read, write)
#pragma section(".lccon", read, write)

extern "C" __declspec(dllexport) __declspec(allocate(".lcbox")) Mimic::MailboxData g_invokeMailbox = {};
extern "C" __declspec(dllexport) __declspec(allocate(".lccon")) Mimic::MailboxContract g_mailboxContract = {
    Mimic::MAILBOX_CONTRACT_MAGIC, Mimic::MAILBOX_CONTRACT, Mimic::MAILBOX_CONTRACT_MIN,
};
extern "C" __declspec(dllexport) LandCopyHooks g_landCopyHooks = {};

extern "C" __declspec(dllexport) bool UE5_Init() { return false; }

extern "C" __declspec(dllexport) int32_t UE5_YieldToLaterCopy(HMODULE successor) {
    return g_landCopyHooks.yield ? g_landCopyHooks.yield(Self(), successor) : 1;
}
extern "C" __declspec(dllexport) void UE5_Shutdown() {
    if (g_landCopyHooks.shutdown) g_landCopyHooks.shutdown(Self());
}
extern "C" __declspec(dllexport) int32_t UE5_HandOverHiddenActors(uint64_t* out, int32_t cap) {
    return g_landCopyHooks.hidden ? g_landCopyHooks.hidden(Self(), out, cap) : 0;
}
extern "C" __declspec(dllexport) int32_t UE5_LandTestForwarded(int32_t value) {
    return g_landCopyHooks.forwarded ? g_landCopyHooks.forwarded(Self(), value) : 0;
}
