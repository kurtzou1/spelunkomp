// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// Seibu's board with the COP (seibucop.h): the memory map, the registers and the frame. The COP is seibucop_ops.cpp, the picture
// seibucop_video.cpp.
#include "seibucop.h"

#include "../runtime/state.h"

#include <algorithm>
#include <cstdio>

namespace spelunk {

SeibuCop::SeibuCop()
    : ram(0x20000, 0)
    , m_shown(0x1000, 0)
    , m_layers(0x2800, 0)
    , m_colours(0x1000, 0)
    , m_cop{}
    , m_bank{0, 1, 6, 0}
    , m_picture(static_cast<size_t>(kWidth) * kHeight, 0xFF000000u) {}

void SeibuCop::Reset() {
    std::fill(ram.begin(), ram.end(), 0);
    std::fill(m_shown.begin(), m_shown.end(), 0);
    std::fill(m_layers.begin(), m_layers.end(), 0);
    std::fill(m_colours.begin(), m_colours.end(), 0);
    m_cop = {};
    m_bank = {0, 1, 6, 0};
    m_lines = kHeight;
    cpu.Reset();
    cpu.cycles = 0;
    frame = 0;
    pictures = 0;
    unknownCommands = 0;
    sound.Reset();
}

void SeibuCop::BeamTo(uint64_t time) {
    const uint64_t start = FrameStart(frame) + kBlankCycles;
    DrawLinesTo(time < start ? 0 : static_cast<int>(std::min<uint64_t>((time - start) / kLineCycles + 1, kHeight)));
}

void SeibuCop::Store(uint32_t at, uint8_t value) {
    if (at <= watchHi && at >= watchLo) {
        fprintf(stderr, "write frame %llu clock %llu line %lld main pc %05X [%05X] = %02X\n", static_cast<unsigned long long>(frame),
                static_cast<unsigned long long>(cpu.AccessTime()),
                (static_cast<long long>(cpu.AccessTime()) - static_cast<long long>(FrameStart(frame))) / static_cast<long long>(kLineCycles),
                cpu.Pc(), at, value);
    }
    ram[at] = value;
}

// --- the CPU's side ---

uint8_t SeibuCop::Read8(uint32_t address) {
    if (address >= 0x20000) {
        return Rom(address);
    }
    if (address >= kRegisters && address < 0x800) {
        return static_cast<uint8_t>(Register(address & ~1u) >> (address & 1 ? 8 : 0));
    }
    return ram[address];
}
uint16_t SeibuCop::Read16(uint32_t address) {
    if (address >= kRegisters && address < 0x800 && !(address & 1)) {
        return Register(address);
    }
    return static_cast<uint16_t>(Read8(address) | Read8((address + 1) & 0xFFFFF) << 8);
}
void SeibuCop::Write8(uint32_t address, uint8_t value) {
    if (address >= 0x20000) {
        return;
    }
    if (address >= kRegisters && address < 0x800) {
        BeamTo(cpu.AccessTime());
        Store(address, value);
        Written(address & ~1u, !(address & 1), address & 1);
        return;
    }
    Store(address, value);
}
void SeibuCop::Write16(uint32_t address, uint16_t value) {
    if (address >= kRegisters && address < 0x800 && !(address & 1)) {
        BeamTo(cpu.AccessTime());
        Store(address, static_cast<uint8_t>(value));
        Store(address + 1, static_cast<uint8_t>(value >> 8));
        Written(address, true, true);
        return;
    }
    Write8(address, static_cast<uint8_t>(value));
    Write8((address + 1) & 0xFFFFF, static_cast<uint8_t>(value >> 8));
}
uint8_t SeibuCop::Fetch8(uint32_t address) {
    return address >= 0x20000 ? Rom(address) : ram[address];
}
uint8_t SeibuCop::InterruptAck() {
    cpu.SetIrq(false);
    return 0xC0 / 4;
}

// --- the registers ---

uint16_t SeibuCop::Controls() {
    if (onInputRead) {
        onInputRead(onInputReadContext);
    }
    uint32_t held = 0;
    for (int player = 0; player < 2; player++) {
        const uint32_t in = inputs[player];
        uint32_t bits = 0;
        bits |= in & kInUp ? 0x01 : 0;
        bits |= in & kInDown ? 0x02 : 0;
        bits |= in & kInLeft ? 0x04 : 0;
        bits |= in & kInRight ? 0x08 : 0;
        bits |= in & kInButton1 ? 0x10 : 0;
        bits |= in & kInButton2 ? 0x20 : 0;
        bits |= dx && in & kInButton3 ? 0x40 : 0;
        held |= bits << (player * 8);
    }
    return static_cast<uint16_t>(~held);
}

uint16_t SeibuCop::Register(uint32_t address) {
    if (address >= 0x700 && address < 0x720) {
        // (the link's registers on the low bytes, four bytes apart)
        sound.RunTo(cpu.AccessTime());
        return static_cast<uint16_t>(0xFF00 | sound.LinkRead((address >> 2) & 7));
    }
    switch (address) {
    case 0x580: return m_cop.miss;
    case 0x582:
    case 0x584:
    case 0x586: return m_cop.apart[(address - 0x582) / 2];
    case 0x588: return m_cop.miss;
    case 0x590:
    case 0x592:
    case 0x594:
    case 0x596:
    case 0x598: return static_cast<uint16_t>(Digit(address - 0x590) | Digit(address - 0x590 + 1) << 8);
    case 0x5A0:
    case 0x5A2:
    case 0x5A4:
    case 0x5A6: return static_cast<uint16_t>((randomByFrame ? frame & 0xFFFF : cpu.AccessTime()) % (Word(0x42C) + 1u)); // (random, up to the most the game set)
    case 0x5B0: return m_cop.status;
    case 0x5B2: return m_cop.distance;
    case 0x5B4: return m_cop.angle;
    case 0x740: return static_cast<uint16_t>(dips[0] & ~dipsOn[0]);
    case 0x744: return Controls();
    case 0x74C:
        if (onInputRead) {
            onInputRead(onInputReadContext);
        }
        return static_cast<uint16_t>(~((system & kSysStart1 ? 1 : 0) | (system & kSysStart2 ? 2 : 0) | (system & kSysService ? 8 : 0)));
    case 0x762: return m_cop.spriteTo;
    default: return Word(address);
    }
}

void SeibuCop::Written(uint32_t address, bool low, bool high) {
    const uint16_t value = Word(address);
    if (address >= 0x700 && address < 0x720) {
        if (low) {
            sound.RunTo(cpu.AccessTime());
            sound.LinkWrite((address >> 2) & 7, static_cast<uint8_t>(value));
        }
        return;
    }
    const unsigned mode = Word(0x47E) & 0x1FF;
    switch (address) {
    case 0x470:
        if (dx) {
            m_bank.front = static_cast<uint8_t>(4 | (value >> 4 & 3));
            m_bank.program = static_cast<uint8_t>(value >> 12);
        } else {
            m_bank.front = static_cast<uint8_t>(4 | value >> 14);
        }
        break;
    case 0x478: m_cop.dmaSource[mode] = value; break;
    case 0x47A: m_cop.dmaSize[mode] = value; break;
    case 0x47C: m_cop.dmaTo[mode] = value; break;
    case 0x500:
    case 0x502:
    case 0x504: Command((address - 0x500) / 2, value); break;
    case 0x68E: // the sprites, for the SEI252 to have
        std::copy_n(ram.begin() + kSprites, m_shown.size(), m_shown.begin());
        pictures++;
        break;
    case 0x6C6: m_cop.spriteTo = value; break;
    case 0x6CA:
        if (high && !dx) {
            m_bank.program = value >> 15; // (1: the ROM's first 128 KB at 20000)
        }
        break;
    case 0x6CC:
        if (low) {
            m_bank.back = static_cast<uint8_t>((value & 1) << 1);
            m_bank.middle = static_cast<uint8_t>(1 | (value & 2));
        }
        break;
    case 0x6DE: PutSprite((static_cast<uint32_t>(Word(0x6C2)) << 4) + value); break;
    case 0x6FC: Copy(); break;
    case 0x6FE: Sort(value); break;
    default: break;
    }
}

// --- the frame ---

void SeibuCop::RunFrame() {
    const uint64_t start = FrameStart(frame);
    m_lines = 0;
    cpu.SetIrq(true, start);
    sound.coins = static_cast<uint8_t>((system & kSysCoin1 ? 1 : 0) | (system & kSysCoin2 ? 2 : 0));
    for (unsigned step = 1; step <= kSoundSteps; step++) {
        const uint64_t to = start + kFrameCycles * step / kSoundSteps;
        cpu.RunTo(to);
        sound.RunTo(to);
    }
    DrawLinesTo(kHeight);
    frame++;
}

// --- what is kept ---

namespace {
    struct Mixer {
        uint64_t h = 0xCBF29CE484222325ull;
        void operator()(const void *p, size_t size) {
            const uint8_t *bytes = static_cast<const uint8_t *>(p);
            for (size_t i = 0; i < size; i++) {
                h = (h ^ bytes[i]) * 0x100000001B3ull;
            }
        }
    };
    void MixCpu(Mixer &mix, const V30 &cpu) {
        for (int r = 0; r < 8; r++) {
            const uint16_t v = cpu.Reg(r);
            mix(&v, 2);
        }
        for (int s = 0; s < 4; s++) {
            const uint16_t v = cpu.Seg(s);
            mix(&v, 2);
        }
        const uint16_t ip = cpu.Ip(), psw = cpu.Psw();
        mix(&ip, 2);
        mix(&psw, 2);
        mix(&cpu.cycles, sizeof cpu.cycles);
    }
} // namespace

uint64_t SeibuCop::StateHashPart(uint32_t part, uint32_t parts) const {
    Mixer mix;
    const size_t from = ram.size() * part / parts, to = ram.size() * (part + 1) / parts;
    mix(ram.data() + from, to - from);
    if (part == 0) {
        MixCpu(mix, cpu);
    }
    return mix.h;
}

uint64_t SeibuCop::StateHash() const {
    Mixer mix;
    mix(ram.data(), ram.size());
    mix(m_shown.data(), m_shown.size());
    mix(m_layers.data(), m_layers.size());
    mix(m_colours.data(), m_colours.size());
    mix(&m_cop, sizeof m_cop);
    mix(&m_bank, sizeof m_bank);
    MixCpu(mix, cpu);
    sound.Hash(mix);
    return mix.h;
}

void SeibuCop::Serialize(Archive &ar) {
    ar.Mark(0x53434F50);
    cpu.Serialize(ar);
    ar.Vec(ram);
    ar.Vec(m_shown);
    ar.Vec(m_layers);
    ar.Vec(m_colours);
    ar.Pod(m_cop);
    ar.Pod(m_bank);
    sound.Serialize(ar);
    ar.Pod(dips);
    ar.Pod(frame);
    ar.Pod(pictures);
    if (!ar.Saving()) {
        ram.resize(0x20000);
        m_shown.resize(0x1000);
        m_layers.resize(0x2800);
        m_colours.resize(0x1000);
    }
}

void SeibuCop::KeepNow(bool exact, int which) {
    m_kept[which].clear();
    Archive ar(m_kept[which], true);
    Serialize(ar);
    ar.Pod(inputs);
    ar.Pod(system);
    sound.held = !exact;
}
void SeibuCop::PutBack(int which) {
    sound.held = false;
    Archive ar(m_kept[which], false);
    Serialize(ar);
    ar.Pod(inputs);
    ar.Pod(system);
}
void SeibuCop::SetAside(Aside &to) {
    to.state.clear();
    Archive ar(to.state, true);
    Serialize(ar);
    ar.Pod(inputs);
    ar.Pod(system);
    to.picture = m_picture;
}
void SeibuCop::Trade(Aside &with, bool hold) {
    m_traded.clear();
    {
        Archive out(m_traded, true);
        Serialize(out);
        out.Pod(inputs);
        out.Pod(system);
    }
    Archive in(with.state, false);
    Serialize(in);
    in.Pod(inputs);
    in.Pod(system);
    with.state.swap(m_traded);
    m_picture.swap(with.picture);
    sound.held = hold;
}

} // namespace spelunk
