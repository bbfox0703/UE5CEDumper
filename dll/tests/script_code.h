// script_code.h
// Blueprint bytecode written by hand, byte by byte, in the order the engine's own SerializeExpr reads it.
#pragma once

#include <cstdint>
#include <cstring>
#include <vector>

#include "../src/Phrase.h"

// A script under construction.
struct Code {
    std::vector<uint8_t> b;
    int32_t at() const { return static_cast<int32_t>(b.size()); }
    Code& op(uint8_t o) { b.push_back(o); return *this; }
    template <class T> Code& raw(T v) {
        const size_t n = b.size();
        b.resize(n + sizeof(T));
        std::memcpy(b.data() + n, &v, sizeof(T));
        return *this;
    }
    Code& ptr(uint64_t p) { return raw<uint64_t>(p); }
    Code& i32(int32_t v) { return raw(v); }
    Code& name(uint32_t id, uint32_t number = 0) { return raw(id).raw(id).raw(number); }
    Code& str(const char* s) { op(Phrase::OpStringConst); while (*s) b.push_back(static_cast<uint8_t>(*s++)); b.push_back(0); return *this; }
    Code& wstr(const wchar_t* s) { op(Phrase::OpUnicodeStringConst); while (*s) raw(static_cast<uint16_t>(*s++)); raw<uint16_t>(0); return *this; }
    Code& var(uint8_t o, uint64_t p) { return op(o).ptr(p); }
    Code& self(uint64_t p) { return var(Phrase::OpInstanceVariable, p); }
    Code& local(uint64_t p) { return var(Phrase::OpLocalVariable, p); }
    Code& ctx(uint8_t o = Phrase::OpContext) { return op(o); }           // then the object, then mid(), then the member
    Code& mid(uint64_t p = 0) { return i32(99).ptr(p); }
    Code& intc(int32_t v) { return op(Phrase::OpIntConst).i32(v); }
    Code& fl(float v) { return op(Phrase::OpFloatConst).raw(v); }
    Code& dbl(double v) { return op(Phrase::OpDoubleConst).raw(v); }
    Code& done() { return op(Phrase::OpReturn).op(Phrase::OpNothing).op(Phrase::OpEndOfScript); }
};
