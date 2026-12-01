// The real dll/src/Falsch.cpp for harness.c, linked with the candidate's hde64.
#include "Falsch.h"

#include <cstdio>

extern "C" int falsch_check(const uint8_t* code, size_t len, uint64_t address, char* why, size_t whysz) {
    const Falsch::Report r = Falsch::CheckTrampoline(code, len, address);
    std::snprintf(why, whysz, "%s", r.why.c_str());
    switch (r.verdict) {
    case Falsch::Verdict::Safe:           return 0;
    case Falsch::Verdict::MinHookRefuses: return 1;
    case Falsch::Verdict::Unsafe:         return 2;
    }
    return 2;
}
