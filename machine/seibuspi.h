// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// Seibu's SPI board (1995 to 1998: Raiden Fighters, Raiden Fighters 2 and Jet, Senkyu, Viper Phase 1): an Intel 386DX
// at 25 MHz with 256 KB of RAM and the game's program in four EPROMs, Seibu's own video chips (a tile engine of three
// scrolling 16 x 16 layers and a text layer, and a sprite chip, SEI252, whose ROMs are scrambled), a Z80 at 7.16 MHz
// with a Yamaha YMF271 for sound, whose program the 386 sends it, and a DS2404 clock chip with battery-backed RAM that
// holds the game's settings and scores. The screen is 320 x 240 at 53.99 Hz (a 28.636 MHz pixel clock over 448 x 296).
//
//   0x00000000  RAM (256 KB); the chips' registers sit over its first 0x700 bytes:
//     0x400   the CRTC (16-bit registers: the layer enable at 0x41c, the layer bank at 0x41a, the scrolls at 0x420)
//     0x480   tile maps DMA, 0x484 palette DMA, 0x490 DMA length, 0x494 DMA address, 0x50e sprite DMA
//     0x600   status, 0x604 and 0x60c the controls, 0x680 the sound FIFOs, 0x68c the Z80's reset, 0x6d0 the DS2404
//   0x00200000  the program (2 MB; also at 0xffe00000 where the 386 starts)
//   0x00a00000  the PCM data of the cartridge (the game copies it into the sound chip's flash memory)
//
// This is the interpreter board: no translated code (there is no translator for the 386 yet), the CPU is machine/i386.h.
//
// The memory map, the controls, the DMAs, the layers' order and the blending are as MAME's seibuspi.cpp, seibuspi_v.cpp,
// seibu_crtc.cpp and sei25x_rise1x_spr.cpp describe them; the decryption of the tiles and sprites follows seibuspi_m.cpp
// and seibuspi_v.cpp closely (BSD-3-Clause; Ville Linde, Nicola Salmoria, hap, Olivier Galibert, Angelo Salese and
// others): see THIRD_PARTY_NOTICES.md.
#pragma once

#include "i386.h"
#include "inputs.h"
#include "scene_tap.h"
#include "seibuspi_sound.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace spelunk {

class Archive;

class SeibuSpi : public I386Bus {
public:
    SeibuSpi();
    ~SeibuSpi() override;

    I386 cpu;
    SeibuSpiSound sound;

    // The set (runtime/romset_seibuspi.cpp fills these, then Reset): the program as the 386 sees it, the graphics as the
    // chips read them (still scrambled: Decode unscrambles them and makes the pictures' tables)
    std::vector<uint8_t> program;   // 2 MB
    std::vector<uint8_t> pcm;       // 10 MB (the cartridge's sound ROMs as the 386's map has them, 0xa00000 bytes)
    std::vector<uint8_t> chars;     // 0x30000: the text layer, 24 bits to 4 pixels
    std::vector<uint8_t> tiles;     // 0x600000: the background layers
    std::vector<uint8_t> sprites;   // 0xc00000: three planes' ROMs of 0x400000
    uint32_t tileKeys[3] = {0x5a3845, 0x77cf5b, 0x1378df}; // the tiles' scrambling (the game's, written to the CRTC)
    // Scrambled graphics made into pixel tables, once after loading
    void Decode();

    void Reset();

    // What is held (machine/inputs.h): each player's stick and buttons, and the switches
    uint32_t inputs[2] = {0, 0};
    // Called when the game reads the controls (the port's: port/main.cpp reads the keys and pads then)
    void (*onInputRead)(void *context) = nullptr;
    void *onInputReadContext = nullptr;
    uint32_t system = 0;

    // One frame (53.99 Hz): the CPU's frame to the start of the vertical blank, where the picture is drawn from what the
    // game has sent the chips and the CPU's interrupt is raised, and the rest of the frame
    void RunFrame();
    static constexpr uint64_t kCpuHz = 25000000;
    static constexpr uint64_t kPixelHz = 28636363 / 4;
    static constexpr uint64_t kHTotal = 448, kVTotal = 296, kVisible = 240;
    static constexpr uint64_t kFrameCycles = kCpuHz * kHTotal * kVTotal / kPixelHz;
    static constexpr uint64_t kBlankCycles = kFrameCycles * kVisible / kVTotal;
    uint64_t frame = 0;
    static constexpr int kWidth = 320, kHeight = 240;
    // The picture on show: 320 x 240, 32 bits a pixel, red in the low byte
    void Picture(uint32_t *out) const;
    const std::vector<uint32_t> &Frame() const {
        return m_picture;
    }
    // The sound made since the last call: mono 16 bits at the chip's rate
    static constexpr uint32_t kSoundHz = 44100;
    std::vector<int16_t> soundOut;
    std::vector<int16_t> &SoundOut() {
        return soundOut;
    }

    uint16_t CrtcRegister(int byteAddress) const {
        return m_crtc[(byteAddress >> 1) & 31];
    }
    // (for the tools) sprite tiles `first` on as a sheet of 32 tiles across, 6-bit pixels as colours; 512 x 16 * rows pixels
    void SpriteSheet(uint32_t first, uint32_t rows, std::vector<uint32_t> &out) const;
    uint64_t StateHash() const;
    uint64_t StateHashPart(uint32_t part, uint32_t parts) const;
    void Serialize(Archive &ar);
    void Redraw() {
        Draw();
    }
    bool noPicture = false;
    SceneTap *tap = nullptr; // (a scene wanted: the picture is told to it as it is drawn; scene_tap.h)
    std::vector<uint32_t> &PictureKept() { return m_picture; } // (for the scene export's still, to leave it)
    // (for the tools: layers left out of the picture, as the layer enable register's bits: 1 back, 2 middle, 4 fore, 8 text, 0x10 sprites)
    uint32_t layersOff = 0;
    // The frames the game sent a new sprite list in (a sprite DMA): none in a frame is a late one
    uint32_t pictures = 0;
    bool oneFrameLess = false;

    static constexpr int kKept = 4;
    void KeepNow(bool exact = false, int which = 0);
    void PutBack(int which = 0, bool again = true);
    void Drop(int which) {
        m_kept[which].clear();
    }
    struct Aside {
        std::vector<uint8_t> state;
    };
    void SetAside(Aside &to);
    void Trade(Aside &with, bool hold);

    // The DS2404's battery-backed RAM (the game's settings and scores): 512 bytes, kept in a file by the port
    uint8_t *Nvram() {
        return m_ds.sram;
    }
    static constexpr size_t kNvramSize = 512;
    bool nvramChanged = false;
    // The board's first start writes the game's samples into the sound flash (the update JP1 asks for: "NOW UPDATING",
    // some 17,000 frames of the board's time). This runs it unseen and unheard on this board, then starts it again as
    // normal, with the flash done (and the battery RAM as it was). Does nothing when the flash is ready (put in, or done
    // before). False if the update did not finish.
    bool EnsureFlash();
    // The sound chip's flash memory (2 MB: the game's samples, written by the game's first start), kept too
    std::vector<uint8_t> FlashImage() const {
        return sound.FlashImage();
    }
    bool PutFlashImage(const std::vector<uint8_t> &image) {
        return sound.PutFlashImage(image);
    }

    // I386Bus
    uint8_t Read8(uint32_t address) override;
    void Write8(uint32_t address, uint8_t value) override;
    uint16_t Read16(uint32_t address) override;
    uint32_t Read32(uint32_t address) override;
    void Write16(uint32_t address, uint16_t value) override;
    void Write32(uint32_t address, uint32_t value) override;
    uint8_t IrqAcknowledge() override;

    // The video chips' state (for the picture, and the training tools' reading of the game's memory)
    std::vector<uint8_t> ram; // 256 KB, little-endian as the 386 has it

    // The region code of the program (the byte at 0x1ffffc)
    uint8_t Region() const {
        return program.size() > 0x1ffffc ? program[0x1ffffc] : 0;
    }

private:
    // the DS2404: an 8-bit parallel interface to its one-wire protocol (the SEI600 chip's)
    struct Ds2404 {
        enum State : uint8_t { Idle, Command, Address1, Address2, Offset, InitCommand, ReadMemory, ReadScratch, WriteScratch, CopyScratch };
        uint8_t state[5] = {Idle, 0, 0, 0, 0};
        uint8_t ptr = 0;
        uint8_t sram[512] = {};
        uint8_t scratch[32] = {};
        uint16_t address = 0;
        uint8_t offset = 0, endOffset = 0, a1 = 0, a2 = 0;
        uint8_t pad[3] = {};
    } m_ds;
    uint64_t m_rtcBase = 0;
    void DsReset();
    void DsDataWrite(uint8_t data);
    uint8_t DsDataRead();
    void DsClock();
    uint8_t DsReadMemory() const;
    void DsWriteMemory(uint8_t value);
    void DsCommand(uint8_t cmd);
    void DsRomCommand(uint8_t cmd);

    // CRTC and DMA
    uint16_t m_crtc[32] = {};
    uint32_t m_dmaLength = 0, m_dmaAddress = 0;
    uint8_t m_rf2Bank = 0;
    uint32_t m_layerBank = 0;
    uint32_t m_layerEnable = 0;
    // the DMA'd copies
    std::vector<uint32_t> m_tileRam;     // 0x1000 dwords
    std::vector<uint32_t> m_paletteRam;  // 0x0c00 dwords
    std::vector<uint32_t> m_spriteRam;   // 0x400 dwords (0x800 sprite words)
    std::vector<uint32_t> m_pens;        // 6144 colours, 0x00RRGGBB
    uint32_t m_fore13 = 0, m_fore14 = 0, m_midl14 = 0, m_back14 = 0;
    uint32_t m_foreOffset = 0, m_midlOffset = 0, m_textOffset = 0;
    bool m_rowScroll = false;
    bool m_spriteDma = false;
    void SetLayerOffsets();
    void TilemapDma();
    void PaletteDma();
    void SpriteDma();
    void CrtcWrite(unsigned wordIndex, uint16_t value);

    // register access
    uint8_t RegRead8(uint32_t address);
    void RegWrite(uint32_t address, uint32_t value, uint32_t mask); // a dword-aligned write: bytes of `mask` are written
    uint32_t RegRead32(uint32_t address);
    static bool IsRegisterArea(uint32_t address) {
        return address >= 0x400 && address < 0x700;
    }
    void SoundCatchUp();

    uint32_t m_irqPending = 0;
    std::vector<uint8_t> m_kept[kKept];

    // the picture (machine/seibuspi_video.cpp)
    std::vector<uint8_t> m_spritePix;   // 65536 sprites of 16 x 16, a pixel a byte (0 to 63)
    std::vector<uint8_t> m_tilePix;     // 32768 tiles of 16 x 16
    std::vector<uint8_t> m_textPix;     // 4096 characters of 8 x 8 (0 to 31)
    std::vector<uint32_t> m_picture;
    std::vector<uint16_t> m_spriteLine; // the sprite chip's output: pen and priority, 320 x 240
    void Draw();
    // (the picture's drawing is compiled twice: with and without telling `tap` of it, so that a game played runs none of
    // the scene export's code)
    template <bool kSplit> void Compose();
    static constexpr int kSplitFill = 0; // (the tap's number for the back layer's clear pen)
    int m_splitAs = 0;                   // (and for what is being drawn)
    template <bool kSplit> void DrawSprites();
    template <bool kSplit> void DrawLayer(int layer, bool opaque);
    template <bool kSplit> void BlendSprites(int priority);
    void Blend(uint32_t &dest, uint32_t pen) const;
    bool m_alpha[0x2000] = {};
};

} // namespace spelunk
