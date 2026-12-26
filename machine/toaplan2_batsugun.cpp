// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// Batsugun's board (machine/toaplan2.h, board = batsugun: Toaplan's TP-030, 1993): two GP9001s, their pictures mixed,
// and for sound and the DIP switches a NEC V25 that runs a program the 68000 copies into the RAM they share (the V25's
// side: machine/cave_z80.h, its Batsugun kind). The memory map, the mix and the V25's wiring are as MAME's batsugun.cpp
// describes them (BSD-3-Clause; Quench, Yochizo, David Haywood): see THIRD_PARTY_NOTICES.md.
//
//   000000  the program (512 KB)              100000  work RAM (64 KB)
//   200010  player 1   200014  player 2   200018  coins, starts, test (1: on)
//   20001D  the coin counters, and bit 5 the V25's reset line (0: held in reset; V-Five's bit 4)
//   210000  the RAM shared with the V25 (32 KB, on the odd bytes)
//   300000  the first GP9001   400000  the palette (4 KB, the two chips' one)   500000  the second GP9001
//   700000  the video's line counter (the first chip's)
//   Interrupt: level 4, the first chip's, at the blank; answered by writing its register 0E or 0F.
//
// V-Five's board (board = vfive: Toaplan's TP-027, 1992-93) is this with one GP9001 (nothing at 500000), the 68000 and
// the V25 at 10 MHz, the V25's opcodes scrambled and a YM2151 alone for sound, as MAME's vfive.cpp describes it.
#include "toaplan2.h"

namespace spelunk {

namespace {
    uint16_t Word(const std::vector<uint8_t> &memory, uint32_t at) {
        return static_cast<uint16_t>((memory[at] << 8) | memory[at + 1]);
    }
} // namespace

uint16_t Toaplan2::BatsugunRead16(uint32_t address) {
    if (address < 0x100000) {
        return address + 1 < program.size() ? Word(program, address) : 0;
    }
    if (address < 0x110000) {
        return Word(ram, address & (m_dogyuun ? 0x3FFF : 0xFFFF));
    }
    if (address >= 0x200000 && address < 0x200020) {
        const uint32_t system = this->system | systemHeld;
        switch (address & 0x1E) {
        case 0x10:
            if (onInputRead && !sideRun) {
                onInputRead(onInputReadContext);
            }
            return static_cast<uint16_t>(inputs[0] & 0x7F);
        case 0x14: return static_cast<uint16_t>(inputs[1] & 0x7F);
        case 0x18: {
            uint16_t held = 0;
            held |= (system & kSysService) ? 0x01 : 0;
            held |= (system & kSysTest) ? 0x04 : 0;
            held |= (system & kSysCoin1) ? 0x08 : 0;
            held |= (system & kSysCoin2) ? 0x10 : 0;
            held |= (system & kSysStart1) ? 0x20 : 0;
            held |= (system & kSysStart2) ? 0x40 : 0;
            return held;
        }
        default: return 0;
        }
    }
    if (address >= 0x210000 && address < 0x220000) {
        // (the V25's RAM on the low byte; as it was when its side was last brought up, so that what the game reads is
        // the same however its code is run)
        return 0xFF00 | z80.SharedRam()[(address >> 1) & 0x7FFF];
    }
    if ((address >= 0x300000 && address < 0x300010) || (address >= 0x500000 && address < 0x500010)) {
        Gp9001 &chip = address < 0x400000 ? video : video2;
        const uint32_t offset = address & 0xC;
        if (offset == 0xC) {
            // (the status: 1 from line 230 to 246)
            const unsigned line = Line(cpu.ReadTime());
            return line >= 230 && line <= 246 ? 1 : 0;
        }
        if (offset == 0x4 && sideRun) {
            Side &side = address < 0x400000 ? m_side : m_side2;
            if (side.run != sideRuns) {
                side = {sideRuns, chip.address};
            }
            const uint16_t at = side.address++ & 0x1FFF;
            return chip.vram[at >= 0x1C00 ? at - 0x400 : at];
        }
        return chip.Read(offset, sideRun);
    }
    if (address >= 0x400000 && address < 0x401000) {
        return video.palette[(address >> 1) & 0x7FF];
    }
    if (address == 0x700000) {
        return LineCounter(cpu.ReadTime());
    }
    return 0;
}

void Toaplan2::BatsugunWrite(uint32_t address, uint16_t value, uint16_t mask) {
    if (address >= 0x100000 && address < 0x110000) {
        const uint32_t at = address & (m_dogyuun ? 0x3FFE : 0xFFFE);
        if (mask & 0xFF00) {
            ram[at] = static_cast<uint8_t>(value >> 8);
        }
        if (mask & 0x00FF) {
            ram[at + 1] = static_cast<uint8_t>(value);
        }
        return;
    }
    if (address == 0x20001C && (mask & 0x00FF)) {
        // The coin counters, and the V25's reset line: its side brought up to now, then held or let go
        RunSoundTo(cpu.WriteTime());
        z80.HoldV25(!(value & (m_vfive ? 0x10 : 0x20)), cpu.WriteTime()); // (V-Five's: bit 4)
        return;
    }
    if (address >= 0x210000 && address < 0x220000) {
        if (mask & 0x00FF) {
            // (the V25's side brought up to now first: the write lands at its time)
            RunSoundTo(cpu.WriteTime());
            z80.SharedRam()[(address >> 1) & 0x7FFF] = static_cast<uint8_t>(value);
        }
        return;
    }
    if ((address >= 0x300000 && address < 0x300010) || (address >= 0x500000 && address < 0x500010)) {
        const bool first = address < 0x400000;
        Gp9001 &chip = first ? video : video2;
        const uint32_t offset = address & 0xC;
        chip.Write(offset, value, mask);
        if (first && offset == 0xC && ((chip.reg & 0x7F) == 0x0E || (chip.reg & 0x7F) == 0x0F)) {
            // (the first chip's registers 0E and 0F answer the blank's interrupt: the second's is not wired)
            m_irq = false;
            UpdateIrq();
        }
        return;
    }
    if (address >= 0x400000 && address < 0x401000) {
        uint16_t &into = video.palette[(address >> 1) & 0x7FF];
        into = static_cast<uint16_t>((into & ~mask) | (value & mask));
        return;
    }
}

// The picture: each chip's drawn on its own as palette entries, then the two mixed as the board's GAL (TP-030 U19) does
// it, as MAME has it: where the second chip has nothing (its pixel's low four bits 0) the first's shows; where the first
// has nothing the second's; where both have something, the second's only if the first's priority bits (7 to 10 of the
// entry: its colour's upper half) are greater than the second's
void Toaplan2::BatsugunDraw() {
    static thread_local std::vector<uint16_t> first, second;
    first.resize(Gp9001::kWidth * Gp9001::kHeight);
    if (tap) {
        // (the scene export's: each chip's layers by their own numbers, the colours from the first chip's palette)
        tap->Begin(Gp9001::kWidth, Gp9001::kHeight);
        tap->palette = video.palette;
    }
    if (m_vfive) {
        // (V-Five's board: the one chip)
        video.DrawPens(first.data(), tap);
        Gp9001::Colours(first.data(), video.palette.data(), m_picture.data(), video.bulletTint);
        return;
    }
    second.resize(first.size());
    // (the numbers: Dogyuun's first chip all above its second; Batsugun's two in turns at each priority, and which one
    // is seen said at each pixel, as the mixing below has it)
    const int step = m_dogyuun ? 1 : 2, base = m_dogyuun ? 64 : 1;
    static thread_local std::vector<int16_t> frontFirst, frontSecond;
    if (tap) {
        frontFirst.assign(first.size(), -1);
        frontSecond.assign(first.size(), -1);
    }
    video.DrawPens(first.data(), tap, base, step, tap ? frontFirst.data() : nullptr);
    video2.DrawPens(second.data(), tap, 0, step, tap ? frontSecond.data() : nullptr);
    if (m_dogyuun) {
        // (Dogyuun's board: the first chip drawn over the second, as MAME's dogyuun.cpp has it)
        for (size_t n = 0; n < first.size(); n++) {
            if (!(first[n] & 0x000F)) {
                first[n] = second[n];
            }
        }
        Gp9001::Colours(first.data(), video.palette.data(), m_picture.data(), video.bulletTint);
        return;
    }
    // (the mixing's choice, for a scene: before the mixing puts the second's pens among the first's)
    for (size_t n = 0; tap && n < first.size(); n++) {
        const uint16_t a = first[n], b = second[n];
        const bool other = (b & 0x000F) && (!(a & 0x000F) || (a & 0x0780) > (b & 0x0780));
        tap->Shown(n, other ? frontSecond[n] : frontFirst[n]);
    }
    for (size_t n = 0; n < first.size(); n++) {
        const uint16_t a = first[n], b = second[n];
        if (!(b & 0x000F)) {
            continue;
        }
        if (!(a & 0x000F) || (a & 0x0780) > (b & 0x0780)) {
            first[n] = b;
        }
    }
    Gp9001::Colours(first.data(), video.palette.data(), m_picture.data(), video.bulletTint);
}

} // namespace spelunk
