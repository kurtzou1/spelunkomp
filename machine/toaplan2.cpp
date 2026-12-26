// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// The memory map, the clocks, the frame's timing and the interrupt are as MAME's raizing.cpp and gp9001.cpp describe
// them (BSD-3-Clause; Quench, Yochizo, David Haywood).
#include "toaplan2.h"

#include "../runtime/state.h"

#include <algorithm>

namespace spelunk {

namespace {
    constexpr uint64_t kNever = ~0ull;
}

Toaplan2::Toaplan2()
    : cpu(*this)
    , ram(0x10000, 0)
    , m_picture(Gp9001::kWidth * Gp9001::kHeight, 0xFF000000u) {
    cpu.ram = ram.data();
    cpu.ramBase = 0x100000;
    cpu.ramSize = 0x10000;
}

bool Toaplan2::SetBoard(const std::string &name) {
    if (name != "bgaregga" && name != "sstriker" && name != "kingdmgp" && name != "batrider" && name != "bbakraid" && name != "batsugun" && name != "vfive" && name != "truxton2" && name != "fixeight" && name != "dogyuun") {
        return false;
    }
    boardName = name;
    m_bakraid = name == "bbakraid";
    m_vfive = name == "vfive";
    m_dogyuun = name == "dogyuun";
    m_truxton2 = name == "truxton2";
    m_fixeight = name == "fixeight";
    m_batsugun = name == "batsugun" || m_vfive || m_dogyuun;
    lineCycles = m_vfive ? kLineCycles * 10 / 16 : m_dogyuun ? kLineCycles * 25 / 32 : kLineCycles;
    m_batrider = name == "batrider" || m_bakraid;
    eeprom.c66 = eeprom.eightBit = m_bakraid;
    cpu.ramBase = m_batrider ? 0x200000 : 0x100000;
    cpu.ramSize = m_fixeight || m_dogyuun ? 0x4000 : 0x10000;
    video.banked = m_batrider;
    video.hasText = video.hasText || m_batrider || m_truxton2 || m_fixeight;
    video.textDx = m_truxton2 || m_fixeight ? 0x1D5 : 0x1D4;
    cpu.accessWait = m_batrider ? &Toaplan2::BatriderWait : nullptr;
    cpu.accessWaitBoard = this;
    // (Sorcer Striker's board and Kingdom Grandprix's, Mahou Daisakusen's and Shippu Mahou Daisakusen's in MAME)
    m_sstriker = name == "sstriker" || name == "kingdmgp";
    m_kingdmgp = name == "kingdmgp";
    video.spritePriorityUp = name == "sstriker";
    return true;
}

void Toaplan2::Reset() {
    cpu.rom = program.data();
    cpu.romSize = static_cast<uint32_t>(program.size());
    cpu.cycles = 0;
    cpu.Reset(true);
    z80.oki.rom[0] = soundRom.data();
    z80.oki.romSize[0] = static_cast<uint32_t>(soundRom.size());
    z80.oki.rom[1] = nullptr;
    z80.oki.romSize[1] = 0;
    if (m_batrider) {
        // (two OKIs, each its own half of the samples)
        const uint32_t half = static_cast<uint32_t>(soundRom.size() / 2);
        z80.oki.romSize[0] = z80.oki.romSize[1] = half;
        z80.oki.rom[1] = soundRom.data() + half;
    }
    z80.ymz.rom = soundRom.data();
    z80.ymz.romSize = static_cast<uint32_t>(soundRom.size());
    z80.dips = dips;
    z80.inputs = inputs;
    z80.eeprom = &eeprom;
    z80.Reset(m_fixeight ? CaveZ80::Kind::Fixeight : m_truxton2 ? CaveZ80::Kind::Truxton2 : m_dogyuun ? CaveZ80::Kind::Dogyuun : m_vfive ? CaveZ80::Kind::Vfive : m_batsugun ? CaveZ80::Kind::Batsugun : m_bakraid ? CaveZ80::Kind::Bakraid : m_batrider ? CaveZ80::Kind::Batrider : m_sstriker ? CaveZ80::Kind::Mahoudai : CaveZ80::Kind::Garegga);
    video.Reset();
    video2.Reset();
    if (m_batrider) {
        std::memset(video.objectBank, 0, sizeof video.objectBank);
        video.textPixels.assign(0x8000 * 2, 0);
    }
    if (m_truxton2 || m_fixeight) {
        video.textGfxRam.assign(0x8000, 0);
        video.textPixels.assign(0x10000, 0);
    }
    m_irq = false;
    m_soundIrq = false;
    m_busRequest = 0;
    m_frameStart = 0;
    frame = 0;
    pictures = 0;
    UpdateIrq(0);
}

void Toaplan2::UpdateIrq(uint64_t at) {
    // (Batrider's: the blank's on IPL1, the Z80's on IPL2, so both at once are level 6)
    // (Bakraid's: the blank's on IPL0 and the Z80's on IPL1: levels 1 and 2, both at once 3)
    const uint8_t level = m_bakraid    ? (m_irq ? 1 : 0) | (m_soundIrq ? 2 : 0)
                          : m_batrider ? (m_irq ? 2 : 0) | (m_soundIrq ? 4 : 0)
                          : m_truxton2 ? (m_irq ? 2 : 0)
                                       : m_irq ? 4 : 0;
    if (level > cpu.InterruptLevel()) {
        cpu.budget = std::min(cpu.budget, cpu.cycles);
    }
    cpu.SetInterruptLevel(level, at);
}

// (Sorcer Striker's board and Kingdom Grandprix's, as the FPGA core has them: the interrupt is down once the 68000
// takes it)
void Toaplan2::InterruptAck(unsigned) {
    if (m_batrider) {
        // (jtframe_virq: any acknowledgement clears both)
        m_irq = m_soundIrq = false;
        cpu.SetInterruptLevel(0);
        return;
    }
    if (m_sstriker) {
        m_irq = false;
        cpu.SetInterruptLevel(0);
    }
}

void Toaplan2::RunFrame() {
    // The blank's start: the video chip copies the sprite list it will draw next
    spritesWritten = video.spriteWrites != 0 || video2.spriteWrites != 0;
    pictures += spritesWritten;
    video.spriteWrites = 0;
    video2.spriteWrites = 0;
    if (!oneFrameLess) {
        video.LatchSprites();
        if (m_batsugun) {
            video2.LatchSprites();
        }
    }
    // The interrupt now, at the blank's start; the picture as the next blank begins. Between, the Z80's side is
    // brought up to the 68000's time at fixed steps
    uint64_t irqAt = m_frameStart;
    const unsigned steps = m_batrider ? kZ80StepsBatrider : kZ80Steps;
    for (unsigned step = 1; step <= steps; step++) {
        const uint64_t to = m_frameStart + FrameCycles() * step / steps;
        if (irqAt <= to) {
            cpu.Run(irqAt, mode, true); // (exact to the interrupt: where the board raises it)
            RunSoundTo(irqAt);
            TakeSoundIrq();
            m_irq = true;
            UpdateIrq(irqAt);
            irqAt = kNever;
        }
        cpu.Run(to, mode, step == steps);
        RunSoundTo(to);
        TakeSoundIrq();
    }
    if (oneFrameLess) {
        video.LatchSprites();
        if (m_batsugun) {
            video2.LatchSprites();
        }
    }
    if (!noPicture) {
        Redraw();
    }
    m_frameStart += FrameCycles();
    frame++;
}

// The video's line counter as the game reads it at 21C03C, as the FPGA core has it: the line (FF from the 256th on),
// and the sync and blank signals (0: on)
uint16_t Toaplan2::LineCounter(uint64_t at) const {
    const unsigned vpos = Line(at);
    // (the Raizing FPGA core leaves the video module's sync window unconnected, so hsync is never set there; Toaplan's
    // own boards have hsync, which Batsugun's palette uploads and FixEight's boot check wait on per scanline)
    const bool hsync = (m_batsugun || m_truxton2 || m_fixeight) && Pixel(at) >= 320, vsync = vpos == 0;
    uint16_t value = 0xFF00;
    if (hsync) {
        value &= ~0x8000;
    }
    if (vsync) {
        value &= ~0x4000;
    }
    if (hsync || vsync) {
        value &= ~0x0100;
    }
    value |= vpos < 256 ? vpos : 0xFF;
    return value;
}

uint16_t Toaplan2::Fetch16(uint32_t address) {
    if (address + 1 < program.size()) {
        return static_cast<uint16_t>((program[address] << 8) | program[address + 1]);
    }
    return Read16(address);
}

uint16_t Toaplan2::Read16(uint32_t address) {
    address &= 0xFFFFFE;
    if (m_fixeight) {
        return FixeightRead16(address);
    }
    if (m_truxton2) {
        return Truxton2Read16(address);
    }
    if (m_batsugun) {
        return BatsugunRead16(address);
    }
    if (m_batrider) {
        return BatriderRead16(address);
    }
    auto word = [](const std::vector<uint8_t> &memory, uint32_t at) { return static_cast<uint16_t>((memory[at] << 8) | memory[at + 1]); };
    if (address < 0x100000) {
        return address + 1 < program.size() ? word(program, address) : 0;
    }
    if (address < 0x110000) {
        return word(ram, address & 0xFFFF);
    }
    if (address >= 0x218000 && address < 0x21C000) {
        // (the Z80's RAM on the low byte; as the Z80 had it at the last time its side was brought up: what the game reads
        // is then the same however its code is run)
        return 0xFF00 | z80.SharedRam()[((address - 0x218000) >> 1) & 0x1FFF];
    }
    if (address >= 0x21C000 && address < 0x21C040) {
        const uint32_t system = this->system | systemHeld;
        switch (address & 0x3F) {
        case 0x20:
            if (onInputRead && !sideRun) {
                onInputRead(onInputReadContext);
            }
            return static_cast<uint16_t>(inputs[0] & 0x7F);
        case 0x24: return static_cast<uint16_t>(inputs[1] & 0x7F);
        case 0x28: {
            uint16_t held = 0;
            held |= (system & kSysService) ? 0x01 : 0;
            held |= (system & kSysTest) ? 0x04 : 0;
            held |= (system & kSysCoin1) ? 0x08 : 0;
            held |= (system & kSysCoin2) ? 0x10 : 0;
            held |= (system & kSysStart1) ? 0x20 : 0;
            held |= (system & kSysStart2) ? 0x40 : 0;
            return held;
        }
        case 0x2C: return dips[0];
        case 0x30: return dips[1];
        case 0x34: return dips[2];
        case 0x3C: return LineCounter(cpu.ReadTime());
        default: return 0;
        }
    }
    if (address >= 0x300000 && address < 0x300010) {
        const uint32_t offset = address & 0xC;
        if (offset == 0xC) {
            if (m_sstriker) {
                // (Sorcer Striker's and Kingdom Grandprix's boards, as the FPGA core has them: the chip's answer to the last read of its memory;
                // the core's own status, 1 while the blank's interrupt waits, comes after it and is never seen)
                return video.lastRead;
            }
            // (the status: 1 from line 230 to 246)
            const unsigned line = Line(cpu.ReadTime());
            return line >= 230 && line <= 246 ? 1 : 0;
        }
        if (offset == 0x4 && sideRun) {
            // (the block checker's side run: the address moved on beside the chip's)
            if (m_side.run != sideRuns) {
                m_side = {sideRuns, video.address};
            }
            const uint16_t at = m_side.address++ & 0x1FFF;
            return video.vram[at >= 0x1C00 ? at - 0x400 : at];
        }
        return video.Read(offset, sideRun);
    }
    if (address >= 0x400000 && address < 0x401000) {
        return video.palette[(address >> 1) & 0x7FF];
    }
    if (address >= 0x500000 && address < 0x504000) {
        const uint32_t low = address & 0x3FFF;
        if (low < 0x2000) {
            return video.textRam[low >> 1];
        }
        if (low < 0x3000) {
            return video.lineSelect[(low - 0x2000) >> 1];
        }
        if (low < 0x3200) {
            return video.lineScroll[(low - 0x3000) >> 1];
        }
        return video.textExtra[(low - 0x3200) >> 1];
    }
    return 0;
}

uint8_t Toaplan2::Read8(uint32_t address) {
    address &= 0xFFFFFF;
    if (m_fixeight && address >= 0x104000) {
        const uint16_t word = FixeightRead16(address & 0xFFFFFE);
        return static_cast<uint8_t>((address & 1) ? word : word >> 8);
    }
    if (m_truxton2 && address >= 0x110000) {
        const uint16_t word = Truxton2Read16(address & 0xFFFFFE);
        return static_cast<uint8_t>((address & 1) ? word : word >> 8);
    }
    if (m_batsugun && address >= 0x110000) {
        const uint16_t word = BatsugunRead16(address & 0xFFFFFE);
        return static_cast<uint8_t>((address & 1) ? word : word >> 8);
    }
    if (m_batrider) {
        const uint16_t word = BatriderRead16(address & 0xFFFFFE);
        return static_cast<uint8_t>((address & 1) ? word : word >> 8);
    }
    if (address < 0x100000) {
        return address < program.size() ? program[address] : 0;
    }
    if (address < 0x110000) {
        return ram[address & 0xFFFF];
    }
    const uint16_t word = Read16(address);
    return static_cast<uint8_t>((address & 1) ? word : word >> 8);
}

void Toaplan2::WriteByteOrWord(uint32_t address, uint16_t value, uint16_t mask) {
    if (m_fixeight) {
        FixeightWrite(address, value, mask);
        return;
    }
    if (m_truxton2) {
        Truxton2Write(address, value, mask);
        return;
    }
    if (m_batsugun) {
        BatsugunWrite(address, value, mask);
        return;
    }
    if (m_batrider) {
        BatriderWrite(address, value, mask);
        return;
    }
    auto combine = [&](uint16_t &into) { into = static_cast<uint16_t>((into & ~mask) | (value & mask)); };
    if (address >= 0x100000 && address < 0x110000) {
        const uint32_t at = address & 0xFFFE;
        if (mask & 0xFF00) {
            ram[at] = static_cast<uint8_t>(value >> 8);
        }
        if (mask & 0x00FF) {
            ram[at + 1] = static_cast<uint8_t>(value);
        }
        return;
    }
    if (address >= 0x218000 && address < 0x21C000) {
        if (mask & 0x00FF) {
            // (the Z80's side brought up to now first: the write lands at its time)
            RunSoundTo(cpu.WriteTime());
            z80.SharedRam()[((address - 0x218000) >> 1) & 0x1FFF] = static_cast<uint8_t>(value);
        }
        return;
    }
    if (m_kingdmgp && address == 0x21C01C && (mask & 0x00FF)) {
        // (Kingdom Grandprix: the coin counters' byte, whose bit 4 picks which half of the OKI's 512 KB it sees)
        RunSoundTo(cpu.WriteTime());
        z80.SetOkiHalf((value >> 4) & 1);
        return;
    }
    if (address >= 0x300000 && address < 0x300010) {
        const uint32_t offset = address & 0xC;
        video.Write(offset, value, mask);
        if (!m_sstriker && offset == 0xC && ((video.reg & 0x7F) == 0x0E || (video.reg & 0x7F) == 0x0F)) {
            // (registers 0E and 0F answer the blank's interrupt)
            m_irq = false;
            UpdateIrq();
        }
        return;
    }
    if (address >= 0x400000 && address < 0x401000) {
        combine(video.palette[(address >> 1) & 0x7FF]);
        return;
    }
    if (address >= 0x500000 && address < 0x504000) {
        const uint32_t low = address & 0x3FFE;
        if (low < 0x2000) {
            combine(video.textRam[low >> 1]);
        } else if (low < 0x3000) {
            combine(video.lineSelect[(low - 0x2000) >> 1]);
        } else if (low < 0x3200) {
            combine(video.lineScroll[(low - 0x3000) >> 1]);
        } else {
            combine(video.textExtra[(low - 0x3200) >> 1]);
        }
        return;
    }
    if (address == 0x600000 && (mask & 0x00FF) && !m_sstriker) {
        // A byte for the Z80: its side brought up to now and the byte latched. The Raizing FPGA core then holds the
        // 68000's bus cycle until the Z80 acknowledges the byte (its write to E00C): the Z80 is run on to that, and
        // the 68000 waits as long (never more than a frame: a Z80 that does not answer leaves the board's 68000 held)
        const uint64_t at = cpu.WriteTime();
        RunSoundTo(at);
        z80.Command(value & 0xFF);
        uint64_t to = at;
        while (z80.CommandWaits() && to < at + FrameCycles()) {
            to += 64;
            RunSoundTo(to);
        }
        if (!z80.CommandWaits()) {
            const uint64_t answered = z80.AcknowledgedAt() * z80.CpuCyclesPerCycle() + kAcknowledgeCycles;
            const uint64_t held = answered > at ? answered - at : 0;
            cpu.cycles += held;
            cpu.boardHeld += held;
        }
        return;
    }
}

void Toaplan2::Write16(uint32_t address, uint16_t value) {
    WriteByteOrWord(address & 0xFFFFFE, value, 0xFFFF);
}

void Toaplan2::Write8(uint32_t address, uint8_t value) {
    address &= 0xFFFFFF;
    if (address & 1) {
        WriteByteOrWord(address & 0xFFFFFE, value, 0x00FF);
    } else {
        WriteByteOrWord(address, static_cast<uint16_t>(value << 8), 0xFF00);
    }
}

uint64_t Toaplan2::StateHashPart(uint32_t part, uint32_t parts) const {
    uint64_t h = 0xCBF29CE484222325ull;
    auto mix = [&](const void *p, size_t size) {
        const uint8_t *bytes = static_cast<const uint8_t *>(p);
        for (size_t i = 0; i < size; i++) {
            h = (h ^ bytes[i]) * 0x100000001B3ull;
        }
    };
    const size_t from = ram.size() * part / parts, to = ram.size() * (part + 1) / parts;
    mix(ram.data() + from, to - from);
    if (part == 0) {
        mix(cpu.d, sizeof cpu.d);
        mix(cpu.a, sizeof cpu.a);
        mix(&cpu.pc, sizeof cpu.pc);
        mix(&cpu.cycles, sizeof cpu.cycles);
    }
    return h;
}

uint64_t Toaplan2::StateHash() const {
    uint64_t h = 0xCBF29CE484222325ull;
    auto mix = [&](const void *p, size_t size) {
        const uint8_t *bytes = static_cast<const uint8_t *>(p);
        for (size_t i = 0; i < size; i++) {
            h = (h ^ bytes[i]) * 0x100000001B3ull;
        }
    };
    mix(ram.data(), ram.size());
    mix(cpu.d, sizeof cpu.d);
    mix(cpu.a, sizeof cpu.a);
    mix(&cpu.pc, sizeof cpu.pc);
    const uint16_t sr = cpu.SR();
    mix(&sr, sizeof sr);
    mix(&cpu.cycles, sizeof cpu.cycles);
    mix(video.vram.data(), video.vram.size() * 2);
    mix(video.palette.data(), video.palette.size() * 2);
    mix(video.textRam.data(), video.textRam.size() * 2);
    mix(video.lineSelect.data(), video.lineSelect.size() * 2);
    mix(video.lineScroll.data(), video.lineScroll.size() * 2);
    mix(&video.address, sizeof video.address);
    mix(video.scroll, sizeof video.scroll);
    if (!video.textGfxRam.empty()) {
        mix(video.textGfxRam.data(), video.textGfxRam.size() * 2);
    }
    if (m_batsugun) {
        mix(video2.vram.data(), video2.vram.size() * 2);
        mix(&video2.address, sizeof video2.address);
        mix(video2.scroll, sizeof video2.scroll);
    }
    z80.Hash(mix);
    return h;
}

void Toaplan2::Serialize(Archive &ar) {
    ar.Mark(0x54503241);
    cpu.Serialize(ar);
    ar.Vec(ram);
    video.Serialize(ar);
    if (m_batsugun) {
        video2.Serialize(ar);
    }
    z80.Serialize(ar);
    ar.Pod(dips);
    ar.Pod(m_irq);
    ar.Pod(m_frameStart);
    ar.Pod(frame);
    ar.Pod(pictures);
    ar.Pod(systemHeld);
    ar.Pod(featureWords);
    if (m_batrider) {
        ar.Pod(m_soundIrq);
        ar.Pod(m_busRequest);
    }
    if (HasEeprom()) {
        eeprom.Serialize(ar);
    }
    if (!ar.Saving()) {
        UpdateIrq();
    }
}

void Toaplan2::Redraw() {
    // (the scene export's tap is told the picture as it is drawn, so drawing stays on while one is attached)
    if (!rasterize && !tap) {
        return;
    }
    if (m_batsugun) {
        BatsugunDraw();
        return;
    }
    video.Draw(m_picture.data(), tap);
}

void Toaplan2::KeepNow(bool exact, int which) {
    m_kept[which].clear();
    Archive ar(m_kept[which], true);
    Serialize(ar);
    ar.Pod(inputs);
    ar.Pod(system);
    z80.held = !exact;
}

void Toaplan2::PutBack(int which) {
    z80.held = false;
    Archive ar(m_kept[which], false);
    Serialize(ar);
    ar.Pod(inputs);
    ar.Pod(system);
}

void Toaplan2::SetAside(Aside &to) {
    to.state.clear();
    Archive ar(to.state, true);
    Serialize(ar);
    ar.Pod(inputs);
    ar.Pod(system);
    to.picture = m_picture;
}

void Toaplan2::Trade(Aside &with, bool hold) {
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
    z80.held = hold;
}

} // namespace spelunk
