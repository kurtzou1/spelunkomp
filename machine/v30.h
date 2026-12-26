// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
//
// A NEC V30 (uPD70116): the V20's instruction set (8086 + 80186 + NEC's own) on a 16-bit bus, with its queue of six
// instruction bytes filled whenever the bus is free. An interpreter: Step runs one instruction or takes the interrupt, and
// RunTo runs until `cycles` reaches a time.
//
// The clocks are the chip's: machine/v30_times.h has, for each form of instruction, the clocks from one event (a byte taken
// from the queue, a bus cycle begun) to the next, measured on a uPD70116C-8; the queue and the bus are worked out here,
// so an instruction waits for its bytes, and its reads and writes for a fetch under way, as on the chip. How near it comes
// is measured by tools/v30test, against recordings of the chip.
//
// Not done: the 8080 mode (BRKEM), the POLL pin, bus lock.
#pragma once

#include <cstdint>
#include <initializer_list>
#include <vector>

namespace spelunk {

class Archive;

class V30Bus {
public:
    virtual ~V30Bus() = default;
    // 20-bit addresses; a word's is even (a word at an odd one is two byte accesses, as on the bus)
    virtual uint8_t Read8(uint32_t address) = 0;
    virtual uint16_t Read16(uint32_t address) = 0;
    virtual void Write8(uint32_t address, uint8_t value) = 0;
    virtual void Write16(uint32_t address, uint16_t value) = 0;
    // A byte of the program (read when the CPU takes it from its queue)
    virtual uint8_t Fetch8(uint32_t address) = 0;
    virtual uint8_t In8(uint16_t port) {
        return 0xFF;
    }
    virtual void Out8(uint16_t port, uint8_t value) {}
    // The interrupt acknowledged: its vector's number
    virtual uint8_t InterruptAck() = 0;
};

class V30 {
public:
    explicit V30(V30Bus &bus);

    // Whether an opcode (0F's second byte + 100) has the chip's clocks: one without takes 4 for each step (tests/v30_times_test.cpp)
    static bool Timed(unsigned opcode);

    void Reset();
    // CPU clocks run so far: when the next instruction's first byte can be taken, at the soonest
    uint64_t cycles = 0;
    // When the bus cycle of the read or write being made began (for the board, in its Read and Write)
    uint64_t AccessTime() const {
        return m_t.at;
    }
    unsigned Step();
    void RunTo(uint64_t until) {
        m_until = until;
        while (cycles < until) {
            if (m_s.halted && !m_s.irq) {
                Idle(until);
                break;
            }
            Step();
        }
        m_until = ~uint64_t{0};
    }
    // The INT pin (held until the board lets it go: at the acknowledge, on most)
    void SetIrq(bool on) {
        SetIrq(on, cycles);
    }
    // (`at`: when it changed, on this CPU's clock)
    void SetIrq(bool on, uint64_t at) {
        m_s.irq = on;
        m_s.irqAt = at;
    }
    // Stopped part of the way through a repeated string instruction (RunTo)
    bool InRepeat() const {
        return m_s.repOp != 0;
    }
    bool Halted() const {
        return m_s.halted != 0;
    }

    // For a game's training features: `fn` is called just before the instruction at `pc` (20 bits) is run; it may move the
    // program on (the instruction there is then not run)
    using Hook = void (*)(V30 &cpu, void *context);
    void SetHook(uint32_t pc, Hook fn, void *context) {
        m_hooks.push_back({pc, fn, context});
        m_hookBits |= uint64_t{1} << (pc & 63);
    }
    void ClearHooks() {
        m_hooks.clear();
        m_hookBits = 0;
    }
    // (in a hook) The program goes on at `pc` (20 bits; within 64 KB of its segment's start), as after a jump
    void GoTo(uint32_t pc);

    void Serialize(Archive &ar);

    enum Reg16 { AW, CW, DW, BW, SP, BP, IX, IY }; // (the order of the 8086's AX, CX, DX, BX, SP, BP, SI, DI)
    enum SegReg { DS1, PS, SS, DS0 };              // (ES, CS, SS, DS)
    uint16_t Reg(int r) const {
        return m_s.w[r];
    }
    void SetReg(int r, uint16_t value) {
        m_s.w[r] = value;
    }
    uint16_t Seg(int s) const {
        return m_s.seg[s];
    }
    void SetSeg(int s, uint16_t value) {
        m_s.seg[s] = value;
    }
    uint16_t Ip() const {
        return m_s.ip;
    }
    void SetIp(uint16_t value) {
        m_s.ip = value;
    }
    uint16_t Psw() const;
    void SetPsw(uint16_t value);
    // Where the instruction being run began (for the tools)
    uint32_t Pc() const {
        return ((static_cast<uint32_t>(m_s.seg[PS]) << 4) + m_startIp) & 0xFFFFF;
    }
    // For the tests: the queue as it is at `cycles`: this many bytes in it, and the bus free from `busFree`
    void SetQueue(unsigned bytes, uint64_t busFree);
    uint64_t NextOpcode(); // when the next instruction's first byte is taken

private:
    struct State {
        uint16_t w[8], seg[4];
        uint16_t ip;
        uint8_t cf, pf, af, zf, sf, of, ie, df, tf;
        uint8_t halted, shadow; // (shadow: the interrupt is held off for this many more instructions)
        uint8_t irq;
        // A repeated string instruction stopped part of the way (RunTo's time reached): its opcode (0: none), its prefixes
        // and where it began
        uint8_t repOp, repKind, repSeg; // (repSeg: the segment prefix's register and 1; 0 none)
        uint16_t repIp;
        uint8_t pad[4];
        uint64_t irqAt;
    } m_s;

    // The bus and the queue. Times are CPU clocks
    struct Timing {
        uint64_t at;        // the last event's time
        uint64_t busFree;   // when the bus can begin another cycle
        uint64_t space;     // when the queue last came to have room for a word
        uint64_t ready[8];  // when each byte in the queue can be taken (a ring, from `head`)
        uint32_t fetch;     // the next address to fetch
        uint8_t head, count;
        uint8_t pad[2];
    } m_t;

    struct Rm {
        uint8_t modrm;
        bool isReg;
        uint8_t reg, rm;
        uint32_t addr, base;
        uint16_t off;
    };

    void Idle(uint64_t until);
    bool Asked(uint64_t at) const;
    // --- time ---
    void FillQueue(uint64_t to);
    void TakeByte(uint64_t soonest, bool poll = false);
    void Bus(uint32_t address, bool word);
    void StartFetchAt(uint64_t soonest);
    void Form(unsigned opcode, unsigned group, unsigned mode);
    void Clk(unsigned n) {
        m_more += n;
    }
    unsigned Gap();
    uint64_t BusFrom();
    uint64_t NextFetch() const;
    uint64_t BusAt(uint64_t ask) const;
    void SetGaps(std::initializer_list<uint8_t> gaps);
    void TakeJump();
    void Flush();
    uint8_t Byte();
    int32_t SignedClocks(uint16_t a, uint16_t b);
    void Vector(unsigned vector);

    uint8_t Rd8(uint32_t a);
    void Wr8(uint32_t a, uint8_t v);
    uint16_t Rd16S(uint32_t base, uint16_t off);
    void Wr16S(uint32_t base, uint16_t off, uint16_t v);
    uint8_t In8(uint16_t port);
    uint16_t In16(uint16_t port);
    void Out8(uint16_t port, uint8_t v);
    void Out16(uint16_t port, uint16_t v);
    uint32_t Lin(int seg, uint16_t off) const;
    uint8_t Fetch8();
    uint16_t Fetch16();
    void Push(uint16_t v);
    uint16_t Pop();
    void Jump(uint16_t ip) {
        m_s.ip = ip;
        m_jumped = true;
    }

    uint16_t W(int i) const {
        return m_s.w[i];
    }
    void SetW(int i, uint16_t v) {
        m_s.w[i] = v;
    }
    uint8_t B(int i) const {
        return static_cast<uint8_t>(m_s.w[i & 3] >> (i & 4 ? 8 : 0));
    }
    void SetB(int i, uint8_t v) {
        uint16_t &w = m_s.w[i & 3];
        w = static_cast<uint16_t>(i & 4 ? (w & 0x00FF) | (v << 8) : (w & 0xFF00) | v);
    }
    uint16_t Sg(int i) const {
        return m_s.seg[i];
    }
    void SetSg(int i, uint16_t v) {
        m_s.seg[i] = v;
    }

    Rm DecodeRm(unsigned opcode, bool address = true);
    uint8_t GetRm8(const Rm &m);
    uint16_t GetRm16(const Rm &m);
    void PutRm8(const Rm &m, uint8_t v);
    void PutRm16(const Rm &m, uint16_t v);
    uint16_t GetRmNext16(const Rm &m);

    void SetSzp8(uint32_t r);
    void SetSzp16(uint32_t r);
    uint32_t Alu8(int op, uint32_t d, uint32_t s);
    uint32_t Alu16(int op, uint32_t d, uint32_t s);
    uint32_t ShiftRotate(int op, uint32_t v, unsigned count, bool word);
    bool Condition(int cc) const;

    void Execute();
    void Finish(bool trap);
    void ExecuteGroup0F();
    void Group80(uint8_t opcode);
    void GroupF6(bool word);
    void GroupFE();
    void GroupFF();
    void StringOp(uint8_t op, int repKind, bool resumed = false);
    void StringStep(uint8_t op, bool repeated);
    void DivideError();
    void Div8(const Rm &m, bool isSigned);
    void Div16(const Rm &m, bool isSigned);
    bool SignedDivide(int64_t a, int64_t d, unsigned bits, uint32_t &q, uint32_t &r);
    void Bcd4s(int kind);
    void BitField(bool insert, bool immediate);
    void Interrupt(unsigned vector);

    struct HookEntry {
        uint32_t pc;
        Hook fn;
        void *context;
    };
    std::vector<HookEntry> m_hooks;
    uint64_t m_hookBits = 0; // (bit n: some hook's address has n in its low six bits: a quick test before the list)
    void RunHooks();

    V30Bus &m_bus;
    // For the instruction being run (not saved: an instruction runs in one step)
    const uint8_t *m_gaps = nullptr; // its clocks (machine/v30_times.h), and how many are used and there
    unsigned m_gap = 0, m_gapCount = 0, m_more = 0;
    const uint8_t *m_busGaps = nullptr;
    uint8_t m_own[8] = {}, m_ownBus[8] = {};
    uint32_t m_form = 0;
    bool m_jumped = false, m_oddWord = false;
    int m_segOverride = -1;
    uint16_t m_startIp = 0;
    bool m_irqStop = false;
    uint64_t m_until = ~uint64_t{0}; // (RunTo's: a repeat stops there, for the other CPU to come up to it)
};

} // namespace spelunk
