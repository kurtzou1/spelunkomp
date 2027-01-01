# Third-party notices

spelunkomp is GPL-3.0-only. Parts of it follow or are adapted from other projects:

## dr_mp3 (MIT No Attribution)

[dr_mp3.h](https://github.com/mackron/dr_libs/blob/dfbebc36e7a1/dr_mp3.h)
by David Reid decodes player-supplied music. Its licence and minimp3's public domain dedication are in
`third_party/dr_mp3.h`.

## MAME (BSD-3-Clause)

The CV1000's memory map and ports (machine/cv1000.*), the blitter's operations, blending and timing (machine/blitter.*),
the RTC-9701's serial protocol (machine/rtc9701.h) and the NAND flash's commands (machine/nand.h) were written with MAME's drivers as the reference: `src/mame/cave/cv1k.cpp` and
`cv1k_v.cpp` (David Haywood, Luca Elia, MetalliC), `src/devices/machine/rtc9701.cpp` (Angelo Salese, David Haywood),
`src/devices/machine/nandflash.cpp` (Raphael Nabet). The sound chip (machine/ymz770.*) follows `src/devices/sound/ymz770.cpp`
(R. Belmont, MetalliC, Olivier Galibert). Its AMM decoder (machine/amm_decoder.*) is this project's own, written from the MPEG
audio standards (ISO/IEC 11172-3 Layer II, and 13818-3's tables for the half rates) and from what MAME's ymz770.cpp and
`src/devices/sound/mpeg_audio.cpp` (Olivier Galibert) do with AMM (its header, frame lengths and table choice), by
someone who had read MAME's decoder: it is not a clean-room work. It replaces MAME's decoder, which this project carried
until then, and makes the same samples but for about one in 9,000, one step apart (the standard's window coefficients,
where MAME's had some rounded otherwise). The blitter's timing in MAME is from buffi's "CV1000 Blitter
Research" (https://cave.buffis.com/docs/CV1000_Blitter_Research_by_buffi.pdf).

    Copyright (c) the MAME contributors named above (each file's copyright-holders).

    Redistribution and use in source and binary forms, with or without modification, are permitted provided that the
    following conditions are met:

    1. Redistributions of source code must retain the above copyright notice, this list of conditions and the
       following disclaimer.
    2. Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the
       following disclaimer in the documentation and/or other materials provided with the distribution.
    3. Neither the name of the copyright holder nor the names of its contributors may be used to endorse or promote
       products derived from this software without specific prior written permission.

    THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES,
    INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
    DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
    SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
    SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
    WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
    OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

## cps2recomp and the author's other ports (GPL-3.0-only, the same author)

The SH-3 core, the block dispatcher and the translator are adapted from the same author's SH-4 ones (a port not yet
published); the save-state archive, the
zip reader and the PNG writer are from cps2recomp. The 68000 (machine/m68k.*), its translator (tools/m68k/), the
translated code's runtime and block checker (runtime/native68k.h, runtime/recomp68k.cpp) and the 93C46 EEPROM
(machine/eeprom93c46.*) are cps2recomp's, with what is CPS-2's own taken out. The SH-2's own parts in the SH-2 build
of the CPU core (machine/sh2_onchip.cpp: its exceptions, interrupt controller, free-running timer, divider and DMA
controller) are the SH7604's of satrecomp.

## MAME: Cave's 68000 boards (BSD-3-Clause, as above)

The memory maps, interrupts and frame timing of Cave's 68000 boards (machine/cave68k.*) and what is in the sprite
chip's and the tile layer chips' registers and memories, with the order things are drawn in (machine/cave_video.*),
were written with MAME's `src/mame/atlus/cave.cpp`, `cave_v.cpp` and `sprite013.cpp` (Luca Elia) and
`src/devices/video/tmap038.cpp` (Luca Elia, Paul Priest, David Haywood) as the reference. machine/ymz280b.* follows
`src/devices/sound/ymz280b.cpp` (Aaron Giles): its registers, its ADPCM decoding and its mixing.
machine/okim6295.* (DonPachi's sound) follows `src/devices/sound/okim6295.cpp` and `okiadpcm.cpp` (Mirko Buffoni,
Aaron Giles; okiadpcm.cpp: Andrew Gardner, Aaron Giles) and `src/devices/machine/nmk112.cpp` (Alex W. Jackson): the commands, the decoding, the volumes and the
paging of the sample ROMs. The sound side of Mazinger Z's and Air Gallet's boards (machine/cave_z80.*: the Z80's
memory and ports, the latches between the two CPUs, the chips' clocks and their shares of the mix) and the rule that
unscrambles Mazinger Z's sprite ROM (runtime/romset.cpp) are from `cave.cpp` too.

## MAME: Toaplan's second board (BSD-3-Clause, as above)

The memory map, interrupts, inputs and frame timing of Toaplan's second board as Raizing's Battle Garegga has it
(machine/toaplan2.*), the GP9001 video chip's registers, memory, sprites, layers and priorities (machine/gp9001.*), the
text layer and its line select and line scroll, and the sound side's memory, latches and chip clocks (machine/cave_z80.*)
were written with MAME's `src/mame/toaplan/raizing.cpp` (Quench, Yochizo, David Haywood), `gp9001.cpp` (Quench, David
Haywood) and `toaplan_txtilemap.cpp` (Quench, Yochizo, David Haywood) as the reference; the OKI's paging with
`src/devices/machine/nmk112.cpp` (Alex W. Jackson), as for DonPachi. Armed Police Batrider's and Battle Bakraid's boards (machine/toaplan2_batrider.cpp, the tile banks
and RAM text tiles in machine/gp9001.*, its sound side in machine/cave_z80.*) was written with MAME's
`src/mame/toaplan/raizing_batrider.cpp` (the same authors) beside psomashekar's Raizing FPGA core (GPL-3.0), whose
behaviour it copies where the two differ; no code of either is copied. Batsugun's board (machine/toaplan2_batsugun.cpp,
its V25 side in machine/cave_z80.*: the memory map, the mix of the two GP9001s, the V25's wiring) was written with
MAME's `src/mame/toaplan/batsugun.cpp` (Quench, Yochizo, David Haywood). The NEC V25 (machine/v25.*) was written from
the hardware's own recordings (SingleStepTests' V20 suite, MIT) with MAME's `src/devices/cpu/nec` (Bryan McPhail and
others) read as documentation for the V25's own parts and the source of its instructions' clock counts, and of its secure mode (the scrambled opcodes). V-Five's board (machine/toaplan2_batsugun.cpp, as
Batsugun's with one GP9001) was written with MAME's `src/mame/toaplan/vfive.cpp` (the same authors); its V25's opcode
table is MAME's `src/mame/toaplan/toaplan_v25_tables.h` (BSD-3-Clause; Quench, Yochizo, David Haywood), kept as MAME
publishes it in `third_party/toaplan_v25_tables.h` (machine/toaplan_v25.h reads it). Truxton II's board
(machine/toaplan2_truxton2.cpp, direct YM2151 and OKI in machine/cave_z80.*, RAM text tile graphics in
machine/gp9001.*) was written with MAME's `src/mame/toaplan/truxton2.cpp` (the same authors) read as documentation.
FixEight's board (machine/toaplan2_fixeight.cpp, V25 `ts001turbo` decryption and 93C46 EEPROM on P0 in
machine/cave_z80.*) was written with MAME's `src/mame/toaplan/fixeight.cpp` (the same authors) read as documentation.
Dogyuun's board (machine/toaplan2_batsugun.cpp, 12.5 MHz V25 with `nitro` decryption and swapped DIP ports in
machine/cave_z80.*) was written with MAME's `src/mame/toaplan/dogyuun.cpp` (the same authors) read as documentation.

## MAME: Psikyo's 68EC020 boards (BSD-3-Clause, as above)

The memory map, inputs, interrupts, frame and sound ports of Psikyo's SH201B, SH302C and SH404 boards (machine/psikyo.*,
machine/psikyo_sound.*), what SH404's PIC answers the games (its commands, and Strikers 1945's table in
games/s1945/game.cfg: MAME worked these out, no dump of it is used), and the two tile layers and the sprites
(machine/psikyo_video.cpp) were written with MAME's `src/mame/psikyo/psikyo.cpp` and `psikyo_v.cpp` (Luca Elia, Olivier
Galibert, Paul Priest) as the reference.

## MAME: Psikyo's SH-2 boards (BSD-3-Clause, as above)

The memory map, interrupts, inputs, EEPROM wiring and frame of Psikyo's PS5 and PS5V2 boards (machine/psikyosh.*), and
the PS6406B video chip's memory, registers, sprites, zoom, layers, line effects, alpha and order of drawing
(machine/psikyosh_video.cpp), were written with MAME's `src/mame/psikyo/psikyosh.cpp` and `psikyosh_v.cpp` (David
Haywood, Paul Priest) as the reference.

## MAME: Seibu's SPI board (BSD-3-Clause, as above)

The memory map, interrupts, inputs, the DS2404 clock and battery RAM, the CRTC and DMA registers, the sound side (the Z80's
program uploaded by the CPU, the two FIFOs, the chip's flash memory) and the frame of Seibu's SPI board (machine/seibuspi.*,
machine/seibuspi_sound.*), and the three tile layers, the text layer, the sprites, the colour RAM and the order and blending of
the layers (machine/seibuspi_video.cpp), were written with MAME's `src/mame/seibu/seibuspi.cpp`, `seibuspi_v.cpp` and
`seibuspi_m.cpp` (Ville Linde, hap, Nicola Salmoria), `seibu_crtc.cpp` (Angelo Salese), `sei25x_rise1x_spr.cpp` (Olivier Galibert,
Angelo Salese, David Haywood, Tomasz Slanina, Nicola Salmoria, Ville Linde, hap) and the DS2404 (`src/devices/machine/ds2404.cpp`)
and Intel flash (`intelfsh.cpp`) devices (both Aaron Giles) as the reference. The tile and text decryption (the key words of each game in its game.cfg, a 24-bit permutation and a
partial-carry sum) and the sprite decryption (SEI252: a 256-entry key table and sixteen 16-entry bit-swap tables, and two
partial-carry sums; RISE10 and RISE11: bit swaps and partial-carry sums) follow MAME's closely: the two tables in machine/seibuspi_video.cpp are MAME's data, copied (BSD-3-Clause, the
copyright line and licence text above, MAME's contributors). The YMF271 (machine/ymf271.*) follows MAME's `src/devices/sound/ymf271.cpp`
(superctr and others) as its own header says. The 386 (machine/i386.*) is the project's own.

## MAME: Seibu's two-V30 board (BSD-3-Clause, as above)

The memory maps, switches, layer, text and sprite formats of Raiden's board (machine/seibuv30.*, machine/seibuv30_video.cpp), the
sound link, the coins and the mix (machine/seibuv30_sound.*, which has Raiden II's sound side too), the scrambling of the two V30s' programs
(runtime/romset_seibuv30.cpp) and that of the Z80's (SEI80BU) were written with
MAME's `src/mame/seibu/raiden.cpp` (Oliver Bergmann, Bryan McPhail, Randy Mongenel), `seibusound.cpp` and `sei80bu.cpp` as the
reference. The YM3812 is ymfm's (Aaron Giles, BSD-3-Clause).

The V30 (machine/v30.*) is the project's own. Its clocks (machine/v30_times.h) are times measured in the recordings of a real
uPD70116C-8 that Martin Donlon's nuV30 publishes (github.com/wickerwaka/nuV30); the frame's times are facts from rmonic79's
Arcade-Raiden_MiSTer. No code of either is here.

## MAME: Seibu's board with the COP (BSD-3-Clause, as above, and LGPL-2.1-or-later)

The memory map, registers, switches, layers, colours and order of drawing of Raiden II's and Raiden DX's boards, and the list of its colours that are
seen through (machine/seibucop.cpp, machine/seibucop.h, machine/seibucop_video.cpp), were written with MAME's
`src/mame/seibu/raiden2.cpp` and `raiden2_v.cpp` (Olivier Galibert, Angelo Salese, David Haywood, Tomasz Slanina), `seibu_crtc.cpp`
(Angelo Salese) and `sei25x_rise1x_spr.cpp` as the reference, and what each command, copy and sort of the COP does
(machine/seibucop_ops.cpp) with `seibucop.cpp`, `seibucop_cmd.ipp` and `seibucop_dma.ipp` (Olivier Galibert, Angelo Salese,
David Haywood, Tomasz Slanina). raiden2.cpp, raiden2_v.cpp and the seibucop files are under the GNU Lesser General Public License,
version 2.1 or later, whose terms allow their use under the GPL's version 3 (this project's LICENSE); the others are BSD-3-Clause.
The sprites' unscrambling (runtime/romset_seibucop.cpp) and its three tables, copied (third_party/seibu_sprite_tables.h), are
those of MAME's `r2crypt.cpp` (Andreas Naive,
Olivier Galibert; BSD-3-Clause). The YM2151 is ymfm's (Aaron Giles, BSD-3-Clause).

## MAME: Seta's SSV board, by way of Japhei's Storm Blade port (BSD-3-Clause, as above)

The NEC V60 (`third_party/v60/`: `v60_core.*`, `optable.hxx`, `am.*`, `am1.*`, `am2.*`, `am3.*`, `op12.*`,
`op2.*`, `op3.*`, `op4.*`, `op5.*`, `op6.*`, `op7a.*`; MAME's `src/devices/cpu/v60/`, Farfetch'd and R. Belmont), the Ensoniq
ES5506 (`third_party/es5506.cpp` and `.h`: `src/devices/sound/es5506.cpp`, Aaron Giles) and the ST010, an NEC uPD96050
(`third_party/upd96050.cpp` and `.h`: `src/devices/cpu/upd7725/upd7725.cpp`, R. Belmont and byuu), are MAME's, as
Japhei's Storm Blade and Twin Eagle II PC ports made them stand alone, with one change each here: the cores' state is
public (it was private), for the save states. What the translated code does with a value and its flags
(`runtime/native_v60.h` and `recomp_v60.cpp`, `runtime/native_dsp.h`) and how its operands are read (`tools/v60/v60.py`,
`tools/upd96050/recompdsp.py`) follow those same cores. The board's memory map, interrupts and frame (machine/ssv.*) and its
picture (machine/ssv_video.cpp: the tiles, the sprite list's sprites and tile-layer rows, the shadows, the clipping) are
ported from Japhei's port's board and renderer, which follow MAME's `src/mame/seta/ssv.cpp` and `ssv_v.cpp` (Luca Elia,
David Haywood and others). Storm Blade's continue in the final stage is Japhei's.

## MAME: Kaneko Super Nova (BSD-3-Clause, as above)

The memory map, interrupts, inputs, HIT collision/region-protection chip and frame of Kaneko's Super Kaneko Nova
System (machine/skns.*), and its VIEWIII-A tilemaps (ROZ, row/column scroll, palette brightness and alpha) and
SPCII-A/B RLE-compressed scaling sprites (machine/skns_video.cpp), were written with MAME's
`src/mame/kaneko/suprnova.cpp`, `suprnova_v.cpp` and `kaneko_rlespr.cpp` (David Haywood, Sylvain Glaize, Paul Priest,
Olivier Galibert) as the reference.

## MAME: Taito's F2 system (BSD-3-Clause, as above)

The memory map, inputs, switches and sound ports of Gun Frontier's board (machine/taitof2.*, machine/taitof2_sound.*)
and its layers', sprites' and priorities' formats (machine/taitof2_video.cpp) were written with MAME's
`src/mame/taito/taito_f2.cpp`, `taito_f2_v.cpp`, `tc0100scn.cpp`, `tc0360pri.cpp`, `taitoio.cpp` and `taitosnd.cpp`
(David Graves, Bryan McPhail, Brad Oliver, Andrew Prime, Brian Troha, Nicola Salmoria) as the reference.

## MAME: Seta's 68000 board (BSD-3-Clause, as above)

The memory maps, inputs, switches and interrupts of Daioh's and Mad Shark's boards (machine/seta.*), their layers', sprites'
and colours' formats (machine/seta_video.cpp) and the X1-010's registers (machine/seta_sound.*) were written with MAME's
`src/mame/seta/seta.cpp`, `seta_v.cpp`, `x1_001.cpp`, `x1_012.cpp` and `src/devices/sound/x1_010.cpp` (Luca Elia, David
Haywood, Manbow-J and others) as the reference.

## MAME: Face's LINDA board (BSD-3-Clause, as above)

The memory map, inputs, switches, interrupt and watchdog of Nostradamus's board (machine/linda.*, machine/linda_sound.*) and its
layers', sprites' and colours' formats (machine/linda_video.cpp) were written with MAME's `src/mame/misc/mcatadv.cpp` and
`src/devices/video/tmap038.cpp` (Paul Priest, David Haywood, Luca Elia and others) as the reference.

## ymfm (BSD-3-Clause)

Yamaha FM synthesis by Aaron Giles, [ymfm](https://github.com/aaronsgiles/ymfm) revision 81aec25, copyright (c) 2021
Aaron Giles: the YM2203 of Mazinger Z's board, the YM2151 of Air Gallet's, the YM2610 and YMF278B of Psikyo's boards, and the YM2610 of Taito's. Its
sources are kept as published: `third_party/ymfm.h`, `ymfm_fm.h`, `ymfm_fm.ipp`, `ymfm_opn.*`, `ymfm_ssg.*`,
`ymfm_adpcm.*` (the YM2203's file includes them), `ymfm_opm.*`, `ymfm_opl.*` and `ymfm_pcm.*`. The licence's text is the one above, with its own copyright line, at the top of each file.

## MAME: IGS's PGM board (BSD-3-Clause, as above)

The PGM board (machine/pgm.*: its memory map, frame, interrupts, sound latches and the IGS027A's answers to Cave's
games) was written with MAME's `src/mame/igs/pgm.cpp` and `pgmprot_igs027a_type1.cpp` (David Haywood, ElSemi) as the
reference. The program's decipher (machine/pgm_crypt.cpp) takes from `src/mame/igs/pgmcrypt.cpp` (David Haywood,
ElSemi) facts only, written here in a form of its own: which bit of each word's low byte flips at which addresses for
each game, and that the high byte is exclusive-ored with a 256-byte table by the address's low byte. MAME's tables are
not here: each game's is worked out from the player's own program ROM when the set is loaded, and checked against its
SHA-1 in game.cfg. The video chip (machine/igs023.*) follows `src/mame/igs/igs023_video.cpp` (David Haywood),
the synthesizer (machine/ics2115.*) `src/devices/sound/ics2115.cpp` (Alex Marshall, nimitz, austere), and the clock
`src/devices/machine/v3021.cpp` (Angelo Salese, cam900). The Z80 (machine/z80.*) is cps2recomp's.

DoDonPachi II's IGS027A, an ARM7 that is run: its memory map, the latches, the fast interrupt and the table its
cartridge's ROM is read through (machine/pgm.*) are as MAME's `src/mame/igs/pgmprot_igs027a_type2.cpp` (David Haywood,
ElSemi, Xing Xing) describes them, and the bits that ROM's fixed decipher flips (machine/pgm_crypt.cpp, `ddp2`; it has
no table) are those of `pgmcrypt.cpp`'s `pgm_ddp2_decrypt`. The ARM7TDMI interpreter (machine/arm7.*) was written here, from the processor's behaviour as
ARM documents it (the ARM7TDMI data sheet, ARM DDI 0029); MAME's ARM7 core was not used for it.

## HyperSquid3 (BSD-2-Clause): the SH7709S's timing

machine/bus_timing.h (the CPU's cache, bus and pipeline timing: the CV1000's "Slowdown as the board") is the
project's own code, written from the SH7709S hardware manual (Renesas, REJ09B0081) and the SH-3 software manual,
with the cycles each case takes measured on [HyperSquid3](https://github.com/ika-musume/HS3) (HS3), ika-musume's
SH7709S in SystemVerilog, run under Verilator on a CV1000 board around it (docs/SLOWDOWN.md, "Checked against HS3").
No HS3 source is in this repository. The file's author had read MAME's `src/devices/cpu/sh/sh7709s.cpp` (Jesus Ramos), which
the file followed before; it was written afresh and none of MAME's model is left in it.

    Copyright (c) 2024, Raki

    Redistribution and use in source and binary forms, with or without modification, are permitted provided that the
    following conditions are met:

    1. Redistributions of source code must retain the above copyright notice, this list of conditions and the
       following disclaimer.
    2. Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the
       following disclaimer in the documentation and/or other materials provided with the distribution.

    THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES,
    INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
    DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
    SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
    SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
    WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE
    USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

## Country flags (MIT)

`recomp-common/launcher/flags.png` (compiled into the launcher) holds every ISO country's flag from
[flag-icons](https://github.com/lipis/flag-icons) 7.2.3, Copyright (c) 2013 Panayiotis Lipiridis, MIT License;
`recomp-common/launcher/src/countries.h` has their names from it. The app and the Linux release carry the license as
`licenses/flag-icons-MIT.txt`.

## librashader and RetroArch's shaders

The Graphics page's Shader (port/shading.*, adapted from cps2recomp's) draws the picture through
[librashader](https://github.com/SnowflakePowered/librashader) 0.12.1, MPL-2.0 or GPL-3.0 (used here under GPL-3.0),
copyright (c) chyyran and its contributors. Its C header, `third_party/librashader.h`, is in this repository (MIT).
`librashader.dylib` in the macOS app is built from its source (`tools/librashader.sh`) with the Rust crates its
`Cargo.lock` names; its licences are in the app's `Resources/licenses`.

The presets are RetroArch's [slang-shaders](https://github.com/libretro/slang-shaders) (commit `2b0530b`), with the
files they use, in the app's `Resources/shaders` (`tools/shaders.py`). Each file's licence is its own, stated at its
top: crt-geom-mini (after cgwg's crt-geom), CRT Royale (TroggleMonkey), CRT Guest (guest(r), Dr. Venom) and zfast-crt,
CRT Light (Greg Hogan) GPL-2.0-or-later; CRT Lottes (Timothy Lottes), scanline-fract (hunterk) and
sharp-bilinear-scanlines (rsn8887) public domain; CRT Newpixie (Mattias Gustavsson, adapted by hunterk) MIT or public
domain (the Unlicense), whichever one chooses; xBRZ (Hyllian, Zenju) and ScaleFX (Sp00kyFox) and the blur and gamma
includes MIT; the stock pass (libretro), ossc (DariusG), integer-scaling-scanlines and CRT Newpixie's frame picture
(`crtframe.png`, not drawn unless its Use Frame Image parameter is turned on) with no notice, and crt-geom-mini's
linearize pass none either.

The CRT DOS presets (`shaders/retro-crisis/`) are by Retro Crisis, from the
[GDV-NTSC pack](https://github.com/RetroCrisis/Retro-Crisis-GDV-NTSC) (2026.09.27), GPL-3.0, with their names and paths
changed. They draw with guest(r) and Dr. Venom's NTSC version of CRT Guest from slang-shaders, GPL-2.0-or-later, whose
three NTSC passes say only that they are based on Themaister's NTSC shader.

Cathode (`shaders/cathode/`) is the CRT of Jeffrey Wilbur's [nativeshvc](https://github.com/jeff-strutb/nativeshvc) 6.43.1 (commit
`4bd8899`), made into a slang preset (`cathode.slangp` says what changed). **AGPL-3.0**, copyright (C) 2026 Jeffrey Wilbur; its
license and notice are beside it (`LICENSE`, `NOTICE`) and go with every build. It is shader files read as the game runs, not
compiled into any program; the GPL-3.0's section 13 allows the two together.

## FPGA cores for MiSTer: the 68000 boards' bus (read, not copied)

What docs/SLOWDOWN.md says of the 68000 boards' waits was read from the descriptions of the boards in two FPGA cores;
no code of either is in this repository. Both cores were also run, in simulations kept outside this repository, to
measure the port against them (docs/SLOWDOWN.md):

- [Arcade-IGSPGM_MiSTer](https://github.com/wickerwaka/Arcade-IGSPGM_MiSTer) (wickerwaka and contributors,
  GPL-2.0): `rtl/PGM.sv`, `rtl/igs023.sv`, `rtl/igs023_fg.sv`, `rtl/igs023_sprite.sv`: how the IGS023 acknowledges the
  68000 at its video memory, palette and registers and holds it there while the text and background layers are
  fetched (machine/pgm.cpp, `Pgm::AccessWait`), when it starts the sprite DMA and the level-4 interrupt, and its sound
  clock; the rules were measured on the core running and written fresh.
  Also read (docs/PGM.md, "How others do it"; now at
  [MiSTer-devel/Arcade-IGSPGM_MiSTer](https://github.com/MiSTer-devel/Arcade-IGSPGM_MiSTer)): `rtl/PGM.sv`,
  `rtl/igs027a.sv`, `rtl/exrom_decrypt.sv`, `rtl/share_cache.sv` and the game's MRA, for how that core runs
  DoDonPachi II's IGS027A (a real ARM7 on the dumped ROMs, at 20 MHz, the fast interrupt at a write to the latch).
  The port's ARM and its place beside the 68000 are its own.
- [Arcade-Cave_MiSTer](https://github.com/MiSTer-devel/Arcade-Cave_MiSTer) (Josh Bassett and contributors, from Rick
  Wertenbroek's work; GPL-3.0): `rtl/cave/Main.sv`, `rtl/cave/CaveCpuWrappers.sv`: the 68000's acknowledge on Cave's
  boards (none to add: see docs/SLOWDOWN.md). Run (DoDonPachi, its work RAM at every blank and its bus cycles
  compared with the port's), with the 68000 inside it, **fx68k** (Jorge Cwik, GPL-3.0), also run alone over the games'
  instruction forms: the instruction times, the interrupt's recognition and the E clock's wait in machine/m68k.cpp
  were measured so (docs/SLOWDOWN.md, "The 68000 against the Cave core running"), written fresh. The divide times
  follow Jorge Cwik's published rules for the 68000's DIVU and DIVS (2005), written fresh.

- [Arcade-TaitoF2_MiSTer](https://github.com/MiSTer-devel/Arcade-TaitoF2_MiSTer) (Martin Donlon and contributors,
  GPL-2.0): `rtl/F2.sv`, `rtl/tc0200obj.sv`, `rtl/tc0100scn.sv`, `rtl/tc0360pri.sv`, `rtl/tc0260dar.sv` and
  `rtl/video_timing.sv`: the frame, when the two interrupts come, when the sprite chip reads its list and how its zoom
  counts, how each chip acknowledges the 68000, and the priority chip's blending (machine/taitof2.*,
  machine/taitof2_video.cpp), written fresh. Run (Gun Frontier, its work RAM at every blank compared with the port's:
  docs/TAITOF2.md).
- [Arcade-Seta_MiSTer](https://github.com/ppriest/Arcade-Seta_MiSTer) (Paul Priest and contributors, GPL-3.0): `rtl/video`,
  `docs/MAME_DIVERGENCE.md` and its README: the frame, and when the X1-012's and X1-001's memory is taken for the picture
  (machine/seta.*), written fresh. Not run.

## recomp-common (GPL-3.0-only, the same author)

`recomp-common/` is a copy of [recomp-common](https://github.com/tmcleroy/recomp-common) (the in-game menu, the
settings, the launcher), kept by tools/sync-common.sh. Its own notices apply and are summed up here:

- The launcher descends from the launcher of **wiiparty-recomp** by **arelkair**
  (https://github.com/arelkair/wiiparty-recomp), **GPL-3.0-or-later**: `recomp-common/launcher/src/ui.cpp`, `ui.h`
  and `embedded.h` are that project's nearly unchanged; `layout.h`, `main.cpp`, `game_process.cpp` and
  `embed_fonts.cmake` carry parts of it, as each file says.
- Downloaded when the launcher is built and inside the built launcher: **SDL 3.4.16** (zlib License, Copyright (C)
  1997-2026 Sam Lantinga; altered in the macOS, Linux and Android releases: `tools/release/patch_sdl.py`), **Dear ImGui 1.92.9b** (MIT License, Copyright (c) 2014-2026 Omar Cornut), **Inter 4.1**
  (SIL Open Font License 1.1, Copyright (c) 2016 The Inter Project Authors), **stb_image 2.34**, its JPEG reader alone
  (public domain or MIT License, Copyright (c) 2017 Sean Barrett).
- `recomp-common/launcher/flags.png`: the flags of **flag-icons 7.2.3** (MIT License, Copyright (c) 2013 Panayiotis
  Lipiridis), its licence in `recomp-common/launcher/flags-LICENSE.txt`.
- `recomp-common/lzma/`: the 7z decoder of Igor Pavlov's **LZMA SDK 26.06** (https://www.7-zip.org/sdk.html),
  **public domain**, its files unchanged; it reads the ROM sets kept as .7z (`recomp-common/archive.h`).
- `recomp-common/text.h`: a generic 5x7 dot-matrix font, typed in for that project.
- Downloaded when a game program is built and inside it: **stb_image 2.34** (https://github.com/nothings/stb, public domain or
  **MIT**, Copyright (c) 2017 Sean Barrett), its JPEG, BMP and GIF readers, for the player's own side art
  (`recomp-common/own_pictures.cmake`); and **stb_truetype 1.28**, from the same download, which draws the text over the game.
- The letters of the text over the game (`recomp-common/overlay_letters.h`): the Latin ones of
  [Inter](https://github.com/rsms/inter) SemiBold (Copyright 2020 The Inter Project Authors) and of
  [Jersey 10](https://github.com/scfried/soft-type-jersey) (Copyright 2023 The Soft Type Project Authors), both SIL Open Font
  License 1.1 (`recomp-common/Inter-OFL.txt`, `recomp-common/Jersey10-OFL.txt`).
- Downloaded when a Windows or Linux game program is built and inside it: **Switchres 2.2.2**
  (https://github.com/antonioginer/switchres, **GPL-2.0-or-later**, used here under GPL-3.0; Copyright 2010-2021
  Chris Kennedy, Antonio Giner, Alexandre Wodarczyk, Gil Delescluse): its common sources and that system's, as published
  (checked against their SHA-256: `recomp-common/switchres.cmake`), compiled into the program for the Arcade monitor
  page's modes made at the board's exact rate (`recomp-common/arcade_screen.h`). Its sources state their licence
  (it ships no licence file); the downloads' programs are under the GPL-3.0 in its `LICENSE.txt`.

### The Japhei Label's lettering

`games/pinkswts/src/japhei_label.inc` is a small picture of two words, drawn by Japhei with the **Great Vibes** font (TypeSETit;
SIL Open Font License 1.1). The font itself is not included.

### The touch controls' large words

`third_party/anybody_letters.inc` is the capital letters of [Anybody](https://github.com/Etcetera-Type-Co/Anybody)
(Copyright 2020 The Anybody Project Authors), under the SIL Open Font License 1.1 (`third_party/Anybody-OFL.txt`).

### Korean fonts

The launcher uses [Gowun Dodum](https://github.com/yangheeryu/Gowun-Dodum), copyright 2021 The Gowun Dodum Project Authors.
The in-game menu uses the Hangul syllables from [Galmuri7](https://github.com/quiple/galmuri), copyright 2019–2025 Lee Minseo.
Both fonts use the SIL Open Font License 1.1. See `recomp-common/launcher/GowunDodum-OFL.txt` and `recomp-common/Galmuri-OFL.txt`.
