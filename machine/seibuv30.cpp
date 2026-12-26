// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// Seibu's two-V30 board (seibuv30.h): the two memory maps, the ports and the frame. The picture is seibuv30_video.cpp.
#include "seibuv30.h"

#include "../runtime/state.h"

#include <algorithm>
#include <cstdio>

namespace spelunk {

SeibuV30::SeibuV30()
    : ram(0x10000, 0)
    , m_shown(0x1000, 0)
    , m_picture(static_cast<size_t>(kWidth) * kHeight, 0xFF000000u) {}

void SeibuV30::Reset() {
    std::fill(ram.begin(), ram.end(), 0);
    std::fill(m_shown.begin(), m_shown.end(), 0);
    m_control = 0;
    m_spritesWritten = m_subRuns = false;
    m_lines = kHeight;
    cpu.Reset();
    cpu.cycles = 0;
    sub.Reset();
    sub.cycles = 0;
    frame = 0;
    pictures = 0;
    sound.Reset();
}

// --- the two CPUs in step ---

// The sub CPU runs when the main one looks at what they share: up to that moment, so that each sees the other's writes in
// their order
void SeibuV30::SubTo(uint64_t time) {
    if (!m_subRuns && sub.cycles < time) {
        m_subRuns = true;
        sub.RunTo(time);
        m_subRuns = false;
    }
}

void SeibuV30::BeamTo(uint64_t time) {
    const uint64_t start = FrameStart(frame);
    const uint64_t line = time > start ? (time - start) / kLineCycles : 0;
    DrawLinesTo(static_cast<int>(std::min<uint64_t>(line, kLines)) - static_cast<int>(kBlankLines) + 1);
}

void SeibuV30::Store(uint32_t at, uint8_t value, uint64_t time) {
    if (at <= watchHi && at >= watchLo) {
        fprintf(stderr, "write frame %llu clock %llu line %lld %s pc %05X [%04X] = %02X\n", static_cast<unsigned long long>(frame),
                static_cast<unsigned long long>(time),
                (static_cast<long long>(time) - static_cast<long long>(FrameStart(frame))) / static_cast<long long>(kLineCycles),
                m_subRuns ? "sub" : "main", m_subRuns ? sub.Pc() : cpu.Pc(), at, value);
    }
    if (ram[at] == value) {
        return;
    }
    if (at >= kBack) {
        BeamTo(time);
    }
    ram[at] = value;
}

// --- the main CPU ---

uint8_t SeibuV30::Controls(int player) {
    if (onInputRead) {
        onInputRead(onInputReadContext);
    }
    const uint32_t in = inputs[player];
    uint32_t held = 0;
    held |= in & kInUp ? 0x01 : 0;
    held |= in & kInDown ? 0x02 : 0;
    held |= in & kInLeft ? 0x04 : 0;
    held |= in & kInRight ? 0x08 : 0;
    held |= in & kInButton1 ? 0x10 : 0;
    held |= in & kInButton2 ? 0x20 : 0;
    held |= system & (player ? kSysStart2 : kSysStart1) ? 0x80 : 0;
    return static_cast<uint8_t>(~held);
}

uint8_t SeibuV30::MainRead(uint32_t address) {
    if (address >= 0xA0000) {
        return program[address - 0xA0000];
    }
    if (address < 0x9000) {
        if (address >= kShared) {
            SubTo(cpu.AccessTime());
        }
        return ram[address];
    }
    if (address >= 0xA000 && address < 0xA00E) {
        if (address & 1) {
            return 0xFF;
        }
        sound.RunTo(cpu.AccessTime());
        return sound.LinkRead((address >> 1) & 7);
    }
    const uint16_t switches = static_cast<uint16_t>(dips[0] & ~dipsOn[0]);
    switch (address) {
    case 0xE000: return Controls(0);
    case 0xE001: return Controls(1);
    case 0xE002: return static_cast<uint8_t>(switches);
    case 0xE003: return static_cast<uint8_t>(switches >> 8);
    default: return 0xFF;
    }
}

void SeibuV30::MainWrite(uint32_t address, uint8_t value) {
    const uint64_t time = cpu.AccessTime();
    if (address < 0x9000) {
        if (address >= kShared) {
            SubTo(time);
        } else if (address >= kSprites) {
            m_spritesWritten = true;
        }
        Store(address, value, time);
    } else if (address >= 0xC000 && address < 0xC800) {
        Store(address - 0xC000 + kText, value, time);
    } else if (address >= 0xF000 && address < 0xF040) {
        Store(address - 0xF000 + kPlaces, value, time);
    } else if (address >= 0xA000 && address < 0xA00E) {
        if (!(address & 1)) {
            sound.RunTo(time);
            sound.LinkWrite((address >> 1) & 7, value);
        }
    } else if (address == 0xE006 && value != m_control) {
        if ((value ^ m_control) & 0x4F) {
            BeamTo(time);
        }
        m_control = value;
    }
}

uint8_t SeibuV30::MainBus::Read8(uint32_t address) {
    return board.MainRead(address);
}
uint16_t SeibuV30::MainBus::Read16(uint32_t address) {
    const uint8_t low = board.MainRead(address);
    return static_cast<uint16_t>(low | board.MainRead(address + 1) << 8);
}
void SeibuV30::MainBus::Write8(uint32_t address, uint8_t value) {
    board.MainWrite(address, value);
}
void SeibuV30::MainBus::Write16(uint32_t address, uint16_t value) {
    board.MainWrite(address, static_cast<uint8_t>(value));
    board.MainWrite(address + 1, static_cast<uint8_t>(value >> 8));
}
uint8_t SeibuV30::MainBus::Fetch8(uint32_t address) {
    return address >= 0xA0000 ? board.program[address - 0xA0000] : address < 0x9000 ? board.ram[address] : 0xFF;
}
uint8_t SeibuV30::MainBus::InterruptAck() {
    board.cpu.SetIrq(false);
    return 0xC8 / 4;
}

// --- the sub CPU ---

uint8_t SeibuV30::SubBus::Read8(uint32_t address) {
    if (address >= 0xC0000) {
        return board.subProgram[address - 0xC0000];
    }
    return address < 0x4000 ? board.ram[kSub + address] : address < 0x5000 ? board.ram[kShared + address - 0x4000] : 0xFF;
}
uint16_t SeibuV30::SubBus::Read16(uint32_t address) {
    return static_cast<uint16_t>(Read8(address) | Read8(address + 1) << 8);
}
void SeibuV30::SubBus::Write8(uint32_t address, uint8_t value) {
    if (address < 0x5000) {
        board.Store(address < 0x4000 ? kSub + address : kShared + address - 0x4000, value, board.sub.AccessTime());
    }
}
void SeibuV30::SubBus::Write16(uint32_t address, uint16_t value) {
    Write8(address, static_cast<uint8_t>(value));
    Write8(address + 1, static_cast<uint8_t>(value >> 8));
}
uint8_t SeibuV30::SubBus::Fetch8(uint32_t address) {
    return Read8(address);
}
uint8_t SeibuV30::SubBus::InterruptAck() {
    board.sub.SetIrq(false);
    return 0xC8 / 4;
}

// --- the frame ---

void SeibuV30::RunFrame() {
    const uint64_t start = FrameStart(frame), end = FrameStart(frame + 1);
    // (the blank begins: the interrupts, and the sprites as the game has left them copied for the picture to come)
    pictures += m_spritesWritten;
    m_spritesWritten = false;
    std::copy_n(ram.begin() + kSprites, m_shown.size(), m_shown.begin());
    m_lines = 0;
    cpu.SetIrq(true, start);
    sub.SetIrq(true, start);
    sound.coins = static_cast<uint8_t>((system & kSysCoin1 ? 1 : 0) | (system & kSysCoin2 ? 2 : 0) | (system & kSysService ? 4 : 0));
    for (unsigned step = 1; step <= kSoundSteps; step++) {
        const uint64_t to = start + kFrameCycles * step / kSoundSteps;
        cpu.RunTo(to);
        SubTo(to);
        sound.RunTo(to);
    }
    BeamTo(end);
    if (oneFrameLess) {
        Redraw();
    }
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

uint64_t SeibuV30::StateHashPart(uint32_t part, uint32_t parts) const {
    Mixer mix;
    const size_t from = ram.size() * part / parts, to = ram.size() * (part + 1) / parts;
    mix(ram.data() + from, to - from);
    if (part == 0) {
        MixCpu(mix, cpu);
        MixCpu(mix, sub);
    }
    return mix.h;
}

uint64_t SeibuV30::StateHash() const {
    Mixer mix;
    mix(ram.data(), ram.size());
    mix(m_shown.data(), m_shown.size());
    mix(&m_control, 1);
    MixCpu(mix, cpu);
    MixCpu(mix, sub);
    sound.Hash(mix);
    return mix.h;
}

void SeibuV30::Serialize(Archive &ar) {
    ar.Mark(0x53563330);
    cpu.Serialize(ar);
    sub.Serialize(ar);
    ar.Vec(ram);
    ar.Vec(m_shown);
    ar.Pod(m_control);
    ar.Pod(m_spritesWritten);
    sound.Serialize(ar);
    ar.Pod(dips);
    ar.Pod(frame);
    ar.Pod(pictures);
    if (!ar.Saving()) {
        ram.resize(0x10000);
        m_shown.resize(0x1000);
    }
}

void SeibuV30::KeepNow(bool exact, int which) {
    m_kept[which].clear();
    Archive ar(m_kept[which], true);
    Serialize(ar);
    ar.Pod(inputs);
    ar.Pod(system);
    sound.held = !exact;
}
void SeibuV30::PutBack(int which) {
    sound.held = false;
    Archive ar(m_kept[which], false);
    Serialize(ar);
    ar.Pod(inputs);
    ar.Pod(system);
}
void SeibuV30::SetAside(Aside &to) {
    to.state.clear();
    Archive ar(to.state, true);
    Serialize(ar);
    ar.Pod(inputs);
    ar.Pod(system);
    to.picture = m_picture;
}
void SeibuV30::Trade(Aside &with, bool hold) {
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
