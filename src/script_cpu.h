// A processor of 1994 in small (8086 with the additions of the 80186), for games whose enemies and stage scripts come as the
// programs of the original: ENEMYn.COM and STORYn.COM of Totsugeki! Mix (docs/TOTSUGEKI.md). They only count: what they ask of the
// machine (a picture, a tune) goes to `on` and is answered by the engine. One megabyte, no time of its own, some thousand steps a tick.
#pragma once
#include <cstdint>
#include <cstring>
#include <functional>
#include <vector>

struct ScriptCpu {
    enum { AX, CX, DX, BX, SP, BP, SI, DI };
    enum { ES, CS, SS, DS };
    std::vector<uint8_t> mem = std::vector<uint8_t>(0x110000);
    uint16_t r[8] = {}, s[4] = {}, ip = 0;
    bool cf = false, zf = false, sf = false, of = false, pf = false, af = false, df = false;
    std::function<void(int n)> interrupt;                      // int n
    std::function<bool(uint16_t seg, uint16_t at)> farCall;    // true: done by the engine, goes on behind the call
    const char* stopped = nullptr;                             // why it gave up; the script is not run again
    uint16_t stopCs = 0, stopIp = 0;
    long steps = 0;

    static uint32_t lin(uint16_t g, uint16_t o) { return ((uint32_t)g << 4) + o; }
    uint8_t rb(uint16_t g, uint16_t o) const { return mem[lin(g, o)]; }
    uint16_t rw(uint16_t g, uint16_t o) const { return (uint16_t)(rb(g, o) | rb(g, (uint16_t)(o + 1)) << 8); }
    void wb(uint16_t g, uint16_t o, uint8_t v) { mem[lin(g, o)] = v; }
    void ww(uint16_t g, uint16_t o, uint16_t v) { wb(g, o, (uint8_t)v); wb(g, (uint16_t)(o + 1), (uint8_t)(v >> 8)); }
    void push(uint16_t v) { r[SP] = (uint16_t)(r[SP] - 2); ww(s[SS], r[SP], v); }
    uint16_t pop() { const uint16_t v = rw(s[SS], r[SP]); r[SP] = (uint16_t)(r[SP] + 2); return v; }
    uint8_t r8(int i) const { return (uint8_t)(i < 4 ? r[i] : r[i - 4] >> 8); }
    void r8(int i, uint8_t v) { if (i < 4) r[i] = (uint16_t)((r[i] & 0xff00) | v); else r[i - 4] = (uint16_t)((r[i - 4] & 0xff) | v << 8); }

    // a near procedure; false: it did not come back
    bool call(uint16_t seg, uint16_t at, long limit = 400000) {
        if (stopped) return false;
        const uint16_t sp = r[SP];
        push(kBack); s[CS] = seg; ip = at;
        for (long n = 0; n < limit; ++n) {
            if (ip == kBack && s[CS] == seg && r[SP] == sp) { steps += n; return true; }
            step();
            if (stopped) return false;
        }
        return halt("does not end");
    }

private:
    static constexpr uint16_t kBack = 0xfff3;
    int seg_ = -1, mod_ = 0, reg_ = 0, rm_ = 0;
    uint16_t ea_ = 0, es_ = 0;

    bool halt(const char* why) { if (!stopped) { stopped = why; stopCs = s[CS]; stopIp = ip; } return false; }
    uint8_t f8() { return rb(s[CS], ip++); }
    uint16_t f16() { const uint16_t v = rw(s[CS], ip); ip = (uint16_t)(ip + 2); return v; }
    uint16_t dataSeg(int usual) const { return s[seg_ >= 0 ? seg_ : usual]; }
    void modrm() {
        const uint8_t m = f8(); mod_ = m >> 6; reg_ = m >> 3 & 7; rm_ = m & 7;
        if (mod_ == 3) return;
        int g = DS; uint16_t a = 0;
        switch (rm_) {
            case 0: a = (uint16_t)(r[BX] + r[SI]); break;
            case 1: a = (uint16_t)(r[BX] + r[DI]); break;
            case 2: a = (uint16_t)(r[BP] + r[SI]); g = SS; break;
            case 3: a = (uint16_t)(r[BP] + r[DI]); g = SS; break;
            case 4: a = r[SI]; break;
            case 5: a = r[DI]; break;
            case 6: if (mod_) { a = r[BP]; g = SS; } else a = f16(); break;
            default: a = r[BX]; break;
        }
        if (mod_ == 1) a = (uint16_t)(a + (int8_t)f8()); else if (mod_ == 2) a = (uint16_t)(a + f16());
        ea_ = a; es_ = dataSeg(g);
    }
    uint16_t get(bool w) { return mod_ == 3 ? (w ? r[rm_] : r8(rm_)) : w ? rw(es_, ea_) : rb(es_, ea_); }
    void set(bool w, uint16_t v) { if (mod_ == 3) { if (w) r[rm_] = v; else r8(rm_, (uint8_t)v); } else if (w) ww(es_, ea_, v); else wb(es_, ea_, (uint8_t)v); }
    uint16_t reg(bool w, int i) const { return w ? r[i] : r8(i); }
    void reg(bool w, int i, uint16_t v) { if (w) r[i] = v; else r8(i, (uint8_t)v); }
    void szp(bool w, uint32_t v) {
        v &= w ? 0xffff : 0xff; zf = v == 0; sf = (v >> (w ? 15 : 7)) & 1;
        uint8_t p = (uint8_t)v; p ^= p >> 4; p ^= p >> 2; p ^= p >> 1; pf = !(p & 1);
    }
    uint16_t alu(int op, bool w, uint32_t a, uint32_t b) {
        const uint32_t top = w ? 0x8000 : 0x80, all = w ? 0xffff : 0xff; uint32_t v;
        switch (op) {
            case 0: case 2: { const uint32_t c = op == 2 && cf; v = a + b + c; cf = v > all; of = (~(a ^ b) & (a ^ v) & top) != 0; af = ((a ^ b ^ v) & 16) != 0; break; }
            case 3: case 5: case 7: { const uint32_t c = op == 3 && cf; v = a - b - c; cf = a < b + c; of = ((a ^ b) & (a ^ v) & top) != 0; af = ((a ^ b ^ v) & 16) != 0; break; }
            case 1: v = a | b; cf = of = af = false; break;
            case 4: v = a & b; cf = of = af = false; break;
            default: v = a ^ b; cf = of = af = false; break;
        }
        szp(w, v); return (uint16_t)(v & all);
    }
    uint16_t shift(int op, bool w, uint32_t v, int n) {
        const int bits = w ? 16 : 8; const uint32_t top = 1u << (bits - 1), all = w ? 0xffff : 0xff;
        for (n &= 31; n > 0; --n) {
            const uint32_t was = v;
            switch (op) {
                case 0: cf = v & top; v = (v << 1 | (cf ? 1 : 0)) & all; of = ((v & top) != 0) != cf; break;
                case 1: cf = v & 1; v = v >> 1 | (cf ? top : 0); of = ((v ^ was) & top) != 0; break;
                case 2: { const bool c = cf; cf = v & top; v = (v << 1 | (c ? 1 : 0)) & all; of = ((v & top) != 0) != cf; break; }
                case 3: { const bool c = cf; cf = v & 1; v = v >> 1 | (c ? top : 0); of = ((v ^ was) & top) != 0; break; }
                case 5: cf = v & 1; v >>= 1; of = (was & top) != 0; szp(w, v); break;
                case 7: cf = v & 1; v = v >> 1 | (v & top); of = false; szp(w, v); break;
                default: cf = v & top; v = (v << 1) & all; of = ((v & top) != 0) != cf; szp(w, v); break;
            }
        }
        return (uint16_t)v;
    }
    bool cond(int c) const {
        bool v;
        switch (c >> 1) { case 0: v = of; break; case 1: v = cf; break; case 2: v = zf; break; case 3: v = cf || zf; break;
                          case 4: v = sf; break; case 5: v = pf; break; case 6: v = sf != of; break; default: v = zf || sf != of; break; }
        return v != ((c & 1) != 0);
    }
    uint16_t flags() const { return (uint16_t)(0xf002 | cf | pf << 2 | af << 4 | zf << 6 | sf << 7 | df << 10 | of << 11); }
    void flags(uint16_t v) { cf = v & 1; pf = v >> 2 & 1; af = v >> 4 & 1; zf = v >> 6 & 1; sf = v >> 7 & 1; df = v >> 10 & 1; of = v >> 11 & 1; }
    void far(uint16_t g, uint16_t o) { if (farCall && farCall(g, o)) return; push(s[CS]); push(ip); s[CS] = g; ip = o; }
    void text(uint8_t op, int rep) {                          // movs cmps stos lods scas
        const bool w = op & 1; const int d = df ? -(1 + w) : 1 + w; const int what = op >> 1;
        while (!rep || r[CX]) {
            const uint16_t g = dataSeg(DS);
            if (what == 0x52) { if (w) ww(s[ES], r[DI], rw(g, r[SI])); else wb(s[ES], r[DI], rb(g, r[SI])); }
            else if (what == 0x53) alu(7, w, w ? rw(g, r[SI]) : rb(g, r[SI]), w ? rw(s[ES], r[DI]) : rb(s[ES], r[DI]));
            else if (what == 0x55) { if (w) ww(s[ES], r[DI], r[AX]); else wb(s[ES], r[DI], r8(0)); }
            else if (what == 0x56) reg(w, AX, w ? rw(g, r[SI]) : rb(g, r[SI]));
            else alu(7, w, reg(w, AX), w ? rw(s[ES], r[DI]) : rb(s[ES], r[DI]));
            if (what != 0x55 && what != 0x57) r[SI] = (uint16_t)(r[SI] + d);
            if (what != 0x56) r[DI] = (uint16_t)(r[DI] + d);
            if (!rep) return;
            --r[CX];
            if ((what == 0x53 || what == 0x57) && zf != (rep == 2)) return;
        }
    }
    void step() {
        seg_ = -1; int rep = 0; uint8_t op;
        for (;;) {
            op = f8();
            if ((op & 0xe7) == 0x26) seg_ = op >> 3 & 3; else if (op == 0xf2) rep = 1; else if (op == 0xf3) rep = 2; else break;
        }
        const bool w = op & 1;
        if (op < 0x40) {
            const int k = op >> 3, lo = op & 7;
            if (lo < 4) { modrm(); const uint16_t a = lo & 2 ? reg(w, reg_) : get(w), b = lo & 2 ? get(w) : reg(w, reg_), v = alu(k, w, a, b); if (k != 7) { if (lo & 2) reg(w, reg_, v); else set(w, v); } return; }
            if (lo < 6) { const uint16_t b = w ? f16() : f8(), v = alu(k, w, reg(w, AX), b); if (k != 7) reg(w, AX, v); return; }
            if (op < 0x20 && op != 0x0f) { if (lo == 6) push(s[k]); else s[k] = pop(); return; }
            if (op == 0x27) { uint8_t a = r8(0); const uint8_t was = a; const bool c = cf; if ((a & 15) > 9 || af) { a = (uint8_t)(a + 6); af = true; } else af = false;
                              if (was > 0x99 || c) { a = (uint8_t)(a + 0x60); cf = true; } else cf = false; r8(0, a); szp(false, a); return; }
            halt("unknown instruction"); return;
        }
        if (op < 0x50) { const bool c = cf; uint16_t& v = r[op & 7]; v = alu(op < 0x48 ? 0 : 5, true, v, 1); cf = c; return; }
        if (op < 0x58) { push(r[op & 7]); return; }
        if (op < 0x60) { r[op & 7] = pop(); return; }
        if (op >= 0x70 && op < 0x80) { const int8_t d = (int8_t)f8(); if (cond(op & 15)) ip = (uint16_t)(ip + d); return; }
        if (op >= 0x90 && op < 0x98) { std::swap(r[AX], r[op & 7]); return; }
        if (op >= 0xa4 && op <= 0xaf && op != 0xa8 && op != 0xa9) { text(op, rep); return; }
        if (op >= 0xb0 && op < 0xb8) { r8(op & 7, f8()); return; }
        if (op >= 0xb8 && op < 0xc0) { r[op & 7] = f16(); return; }
        switch (op) {
            case 0x60: { const uint16_t sp = r[SP]; for (int i = 0; i < 8; ++i) push(i == SP ? sp : r[i]); return; }
            case 0x61: for (int i = 7; i >= 0; --i) { const uint16_t v = pop(); if (i != SP) r[i] = v; } return;
            case 0x68: push(f16()); return;
            case 0x6a: push((uint16_t)(int8_t)f8()); return;
            case 0x69: case 0x6b: { modrm(); const int32_t a = (int16_t)get(true), b = op == 0x69 ? (int16_t)f16() : (int8_t)f8(), v = a * b; r[reg_] = (uint16_t)v; cf = of = v != (int16_t)v; return; }
            case 0x80: case 0x81: case 0x82: case 0x83: { modrm(); const uint16_t a = get(w), b = op == 0x81 ? f16() : op == 0x83 ? (uint16_t)(int8_t)f8() : f8(), v = alu(reg_, w, a, b); if (reg_ != 7) set(w, v); return; }
            case 0x84: case 0x85: modrm(); alu(4, w, get(w), reg(w, reg_)); return;
            case 0x86: case 0x87: { modrm(); const uint16_t a = get(w); set(w, reg(w, reg_)); reg(w, reg_, a); return; }
            case 0x88: case 0x89: modrm(); set(w, reg(w, reg_)); return;
            case 0x8a: case 0x8b: modrm(); reg(w, reg_, get(w)); return;
            case 0x8c: modrm(); set(true, s[reg_ & 3]); return;
            case 0x8d: modrm(); r[reg_] = ea_; return;
            case 0x8e: modrm(); s[reg_ & 3] = get(true); return;
            case 0x8f: modrm(); set(true, pop()); return;
            case 0x98: r[AX] = (uint16_t)(int8_t)r[AX]; return;
            case 0x99: r[DX] = r[AX] & 0x8000 ? 0xffff : 0; return;
            case 0x9a: { const uint16_t o = f16(), g = f16(); far(g, o); return; }
            case 0x9c: push(flags()); return;
            case 0x9d: flags(pop()); return;
            case 0xa0: case 0xa1: { const uint16_t o = f16(), g = dataSeg(DS); reg(w, AX, w ? rw(g, o) : rb(g, o)); return; }
            case 0xa2: case 0xa3: { const uint16_t o = f16(), g = dataSeg(DS); if (w) ww(g, o, r[AX]); else wb(g, o, r8(0)); return; }
            case 0xa8: case 0xa9: alu(4, w, reg(w, AX), w ? f16() : f8()); return;
            case 0xc0: case 0xc1: { modrm(); const uint16_t v = get(w); set(w, shift(reg_, w, v, f8())); return; }
            case 0xd0: case 0xd1: modrm(); set(w, shift(reg_, w, get(w), 1)); return;
            case 0xd2: case 0xd3: modrm(); set(w, shift(reg_, w, get(w), r8(1))); return;
            case 0xc2: { const uint16_t n = f16(); ip = pop(); r[SP] = (uint16_t)(r[SP] + n); return; }
            case 0xc3: ip = pop(); return;
            case 0xca: { const uint16_t n = f16(); ip = pop(); s[CS] = pop(); r[SP] = (uint16_t)(r[SP] + n); return; }
            case 0xcb: ip = pop(); s[CS] = pop(); return;
            case 0xc4: case 0xc5: modrm(); r[reg_] = rw(es_, ea_); s[op == 0xc4 ? ES : DS] = rw(es_, (uint16_t)(ea_ + 2)); return;
            case 0xc6: case 0xc7: modrm(); set(w, w ? f16() : f8()); return;
            case 0xcd: { const int n = f8(); if (interrupt) interrupt(n); return; }
            case 0xd7: r8(0, rb(dataSeg(DS), (uint16_t)(r[BX] + r8(0)))); return;
            case 0xe0: case 0xe1: case 0xe2: { const int8_t d = (int8_t)f8(); if (--r[CX] && (op == 0xe2 || zf == (op == 0xe1))) ip = (uint16_t)(ip + d); return; }
            case 0xe3: { const int8_t d = (int8_t)f8(); if (!r[CX]) ip = (uint16_t)(ip + d); return; }
            case 0xe4: case 0xe5: f8(); reg(w, AX, 0); return;                                      // the ports of the machine: nothing there
            case 0xe6: case 0xe7: f8(); return;
            case 0xec: case 0xed: reg(w, AX, 0); return;
            case 0xee: case 0xef: return;
            case 0xe8: { const uint16_t d = f16(); push(ip); ip = (uint16_t)(ip + d); return; }
            case 0xe9: { const uint16_t d = f16(); ip = (uint16_t)(ip + d); return; }
            case 0xea: { const uint16_t o = f16(); s[CS] = f16(); ip = o; return; }
            case 0xeb: { const int8_t d = (int8_t)f8(); ip = (uint16_t)(ip + d); return; }
            case 0xf5: cf = !cf; return;
            case 0xf8: cf = false; return;
            case 0xf9: cf = true; return;
            case 0xfa: case 0xfb: return;
            case 0xfc: df = false; return;
            case 0xfd: df = true; return;
            case 0xf6: case 0xf7: {
                modrm(); const uint16_t a = get(w);
                switch (reg_) {
                    case 0: case 1: alu(4, w, a, w ? f16() : f8()); return;
                    case 2: set(w, (uint16_t)~a); return;
                    case 3: set(w, alu(5, w, 0, a)); return;
                    case 4: { const uint32_t v = (uint32_t)reg(w, AX) * a; if (w) { r[AX] = (uint16_t)v; r[DX] = (uint16_t)(v >> 16); cf = of = r[DX] != 0; } else { r[AX] = (uint16_t)v; cf = of = v > 0xff; } return; }
                    case 5: { if (w) { const int32_t v = (int32_t)(int16_t)r[AX] * (int16_t)a; r[AX] = (uint16_t)v; r[DX] = (uint16_t)((uint32_t)v >> 16); cf = of = v != (int16_t)v; }
                              else { const int32_t v = (int8_t)r8(0) * (int8_t)a; r[AX] = (uint16_t)v; cf = of = v != (int8_t)v; } return; }
                    case 6: { if (!a) { halt("divided by nothing"); return; }
                              if (w) { const uint32_t n = (uint32_t)r[DX] << 16 | r[AX]; if (n / a > 0xffff) { halt("quotient too large"); return; } r[AX] = (uint16_t)(n / a); r[DX] = (uint16_t)(n % a); }
                              else { const uint32_t n = r[AX]; if (n / a > 0xff) { halt("quotient too large"); return; } r[AX] = (uint16_t)(n / a | (n % a) << 8); } return; }
                    default: { const int64_t b = w ? (int16_t)a : (int8_t)a; if (!b) { halt("divided by nothing"); return; }
                               const int64_t n = w ? (int32_t)((uint32_t)r[DX] << 16 | r[AX]) : (int16_t)r[AX], q = n / b, m = n % b;
                               if (w ? q != (int16_t)q : q != (int8_t)q) { halt("quotient too large"); return; }
                               if (w) { r[AX] = (uint16_t)q; r[DX] = (uint16_t)m; } else r[AX] = (uint16_t)((q & 0xff) | (m & 0xff) << 8); return; }
                }
            }
            case 0xfe: case 0xff: {
                modrm(); const uint16_t a = get(w);
                switch (reg_) {
                    case 0: case 1: { const bool c = cf; set(w, alu(reg_ ? 5 : 0, w, a, 1)); cf = c; return; }
                    case 2: push(ip); ip = a; return;
                    case 3: far(rw(es_, (uint16_t)(ea_ + 2)), a); return;
                    case 4: ip = a; return;
                    case 5: s[CS] = rw(es_, (uint16_t)(ea_ + 2)); ip = a; return;
                    case 6: push(a); return;
                    default: break;
                }
                halt("unknown instruction"); return;
            }
            default: halt("unknown instruction"); return;
        }
    }
};
