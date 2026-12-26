// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Kurt. Part of spelunkomp.
// ketsui_state.h - read-only, per-frame view of Ketsui's (ket) 128 KB work RAM for a graphical replay.
//
// Self-contained C++20 header: only <cstddef> and <cstdint> are included. Every field read below uses
// an address that was found and independently verified; games/ket/STATE.md summarises the verified
// addresses, the negative results and how each was found.
//
// What is deliberately NOT here (see games/ket/STATE.md for the negative results):
//   * Chip Radar ("default 448")        - no persistent radar word was found; 0x80B362 / 0x80B266
//                                          are task-table data, not a radar. The distance -> rate rule
//                                          (0xFD1C2 / 0xFD4D8) is verified by runtime trace: smaller
//                                          distance -> larger rate; thresholds 96/136/176/216/256 px
//                                          (>= 256 px drops no chip). There is no stored radar value.
//   * Shot Chips 1x-5x vs Lock Chips 1x-5x - negative: only one 5-word pick-up counter per player exists
//                                          (chips_by_value); the pick-up routines do not split by source.
//                                          Source is only a transient bit 8 (0x0100) on the chip object's
//                                          first word (pool 0x816AA4), used by the attraction check; the
//                                          five pick-up routines all add to the same by-value counter.
//   * Air-Lock counters 5A / 5B         - open: no RAM counter was found (lock records exist; see
//                                          addr::kLock*). Under the engine timing, lock shots cannot hit
//                                          an HP < 0 enemy (see games/ket/STATE.md).
//   * "DMG Effect" (default 0, max 552) - negative: no single word was found. 552 is the one-tick drop of
//                                          the 1-2A total HP long (0x812A88 = 2 x 276; the two part HP longs
//                                          0x812A7A / 0x812A7E each lose 276). 276 itself is not a raw
//                                          word/long anywhere either: it is stored only inverted in the
//                                          0x7FFF-based damage accumulators (0x814A34 / 0x814A5E; e.g. at frame
//                                          4477 they hold 0x7F83 = 124 and 0x7F67 = 152 (sum 276), at frame
//                                          4509/4575 0x814A5E holds 0x7EEB = 0x7FFF - 276) and transient d2.
//                                          0x7FFF - value is the actual damage the boss took in that tick (see
//                                          the damage accumulators block below; verified on 1-5A main HP).
//                                          The other damage fields are in addr::kShot* / addr::kDamageScaleWord.
// Doing so is on purpose: an unverified address is never placed on a definite read path.
//
// RAM model: `ram` points at a copy of the 128 KB work RAM (CPU 0x800000..0x81FFFF), so the byte for
// CPU address A is ram[A - 0x800000]. All 16-bit words and 32-bit longs in the RAM are big-endian
// (68000). Every function is pure and only reads addresses inside 0x800000..0x81FFFF.
//
// Address constants live in `spelunk::ket::addr` so this header can be included next to ket.h,
// which defines some of the same k-names directly in `spelunk::ket`.
#pragma once

#include <cstddef>
#include <cstdint>

namespace spelunk::ket {

// ---------------------------------------------------------------------------
// Addresses and constants (all confirmed unless the comment says otherwise)
// ---------------------------------------------------------------------------
namespace addr {

constexpr uint32_t kRamBase = 0x800000;
constexpr std::size_t kRamSize = 0x20000; // 128 KiB

// --- Score records (0x1A bytes each: P1 at 0x81A63C, P2 at 0x81A656) ---
// Record layout: +0x00 word active, +0x02 long score, +0x06 long copy (what the HUD draws),
// +0x0A word (see kRecordWord0A), +0x0C word 0xFFFF, +0x0E word 0x0900 (P1) / 0x1A00 (P2).
constexpr uint32_t kScore1 = 0x81A63E;     // long BE, P1 score (record +2)
constexpr uint32_t kScore1Copy = 0x81A642; // long BE, P1 score copy (record +6)
constexpr uint32_t kScore2 = 0x81A658;     // long BE, P2 score (record +2)
constexpr uint32_t kScore2Copy = 0x81A65C; // long BE, P2 score copy (record +6)
constexpr uint32_t kRecord1 = 0x81A63C;
constexpr uint32_t kRecord2 = 0x81A656;
constexpr int kRecordStride = 0x1A;
constexpr int kRecordActive = 0x00;        // record +0x00 word: 0/1, record in use while 1
constexpr int kRecordWord0A = 0x0A;        // 0x81A646 / 0x81A660; meaning hypothesis, Special requires 0

// --- Player info ---
// Ship type (word): 0 = Type-A, 2 = Type-B, 0xFFFF = this player is not playing (seen for P2 in 1P).
// The ship record (P1 0x80FEA2, P2 0x80FF12) keeps a mirror at +0x4A.
constexpr uint32_t kShipType1 = 0x81242E;
constexpr uint32_t kShipType2 = 0x812430;
constexpr uint32_t kShipTypeMirror1 = 0x80FEEC; // word, ship record +0x4A
constexpr uint32_t kShipTypeMirror2 = 0x80FF5C;
// Reserve ships (word): 2 for a new game, 0xFFFF while no game is played; low byte is ket.h kShips.
constexpr uint32_t kShips1 = 0x812472; // low byte 0x812473 = ket.h kShips
constexpr uint32_t kShips2 = 0x812474; // low byte 0x812475
// Bombs left (word): 3 for a new game, not refilled when a ship is lost; low byte is ket.h kBombs.
constexpr uint32_t kBombs1 = 0x80FEC6; // low byte 0x80FEC7 = kShip1 + 0x25 = ket.h kBombs
constexpr uint32_t kBombs2 = 0x80FF36; // low byte 0x80FF37 = kShip2 + 0x25

// --- Chips, rate counters ---
// 3A "Stage Total" (the big HUD number; ket.h kChipTotal), word, cap 9999.
constexpr uint32_t kChipTotal1 = 0x811512;
constexpr uint32_t kChipTotal2 = 0x81151A;
// 3B "Rate Count" (the second HUD line; ket.h kChipStock), word, cap 999.
constexpr uint32_t kChipStock1 = 0x811510;
constexpr uint32_t kChipStock2 = 0x811518;
constexpr int kChipStockMost = 999;
constexpr int kChipTotalMost = 9999;
// Pick-up counts by chip face value 1..5 (5 words each; ket.h kChipsByValue). These are NOT split
// into Shot and Lock counters: each pick-up routine only picks by value and by player.
constexpr uint32_t kChipsByValue1 = 0x817186; // 0x817186, 88, 8A, 8C, 8E
constexpr uint32_t kChipsByValue2 = 0x817190; // 0x817190, 92, 94, 96, 98
constexpr int kChipsByValueCount = 5;
// 3C Chip Rate: one shared word, code in {0, 4, 8, 0xC, 0x10}, rate = code / 4 + 1 (1..5).
// 3D countdown: kChipRateTimer (shared word) is drawn in the HUD to the right of the 3C icon as a
// decimal number (hidden at 0; red at <= 15, green at >= 16). The drawn number is the value at draw
// time, so a frame-end RAM dump can be 1 lower on decrement frames.
// kChipRateTimer counts the window down to 0, when the game clears both words (rate back to 1).
constexpr uint32_t kChipRateCode = 0x81BB96;
constexpr uint32_t kChipRateTimer = 0x81BB90;
constexpr int kChipRateMax = 5;

// --- 1st-loop counters and flags used by the stage-end check (0x1056FA) ---
constexpr uint32_t kShipsLost1 = 0x81139E;    // word, P1
constexpr uint32_t kShipsLost2 = 0x8113A0;    // word, P2
constexpr uint32_t kBombsFired1 = 0x8113A6;   // word, P1, cap 99 (static)
constexpr uint32_t kBombsFired2 = 0x8113A8;   // word, P2
constexpr uint32_t kBombFiredFlag1 = 0x8113AA; // word, set to 1 when P1 fires a bomb
constexpr uint32_t kBombFiredFlag2 = 0x8113AC; // word, set to 1 when P2 fires a bomb
constexpr int kBombsFiredMost = 0x63;
constexpr int kSecondRoundMaxLoss = 6;        // ShipsLost + BombsFired <= 6 (table 0x10579C = 6..0)
constexpr uint32_t kSpecialScore = 0x07270E00; // 120,000,000
constexpr uint32_t kLoop = 0x812446;          // word, ket.h kLoop: 0 first loop, 1 second
constexpr uint32_t kSpecialFlag = 0x81244E;   // word: only write is 0x105772 (move.w #1); Special Round mark
constexpr uint32_t kRoundMode = 0x81243E;     // word: guard in 0x1056FA (== 3 fails); meaning open
constexpr uint32_t kStage = 0x812440;         // word, ket.h kStage: 0..4 for stages 1..5
constexpr uint32_t kBossOn = 0x8124A6;        // word, ket.h kBossOn (0x85 in the high byte = beaten)

// --- Enemy bullets (screen-wide, shared by both players) ---
constexpr uint32_t kBullets = 0x81719E;       // ket.h kBullets, 0x40-byte records
constexpr int kBulletSize = 0x40;
constexpr uint32_t kBulletRounds = 0x81A626;  // word, ket.h kBulletRounds: (value + 1) * 10 slots scanned
constexpr uint32_t kBulletCount = 0x81A61E;   // word: active bullets, recomputed every frame

// --- Boss HP: object pool + HUD bar registry ---
// Pool: 48 slots of 0x50 bytes from 0x812A64. Slot n holds flag 0x8000|n at +0x00 (word) while
// occupied. HP longs are 32-bit BE at +0x16 (main bar), +0x1A (second bar or a part) and, for
// 1-2A/2-2A, +0x24 (total = part0 + part1). Many bosses have additional independent part HP longs
// at +0x1E, +0x22, +0x26, +0x2A, +0x2E, +0x32, +0x36; kBossParts below lists every boss's
// branch/part slots with their initial values. The pool is shared with other object kinds.
constexpr uint32_t kBossPool = 0x812A64;
constexpr int kBossSlotCount = 48;
constexpr int kBossSlotSize = 0x50;
constexpr int kBossSlotFlag = 0x00;
constexpr int kBossSlotHp = 0x16;
constexpr int kBossSlotHp2 = 0x1A;
constexpr int kBossSlotHpTotal = 0x24;
// Offsets of the additional branch/part HP longs inside a boss slot.
constexpr uint8_t kBossSlotOff1E = 0x1E;
constexpr uint8_t kBossSlotOff22 = 0x22;
constexpr uint8_t kBossSlotOff26 = 0x26;
constexpr uint8_t kBossSlotOff2A = 0x2A;
constexpr uint8_t kBossSlotOff2E = 0x2E;
constexpr uint8_t kBossSlotOff32 = 0x32;
constexpr uint8_t kBossSlotOff36 = 0x36;
// HUD health-bar registry filled by 0x103DA6: 0x18-byte entries from 0x81D16A (entries 0 and 1
// observed in use, 8 fit before 0x81D22A). +0 word active, +8 long = address of the HP long,
// +0x0E word = floor(initial HP / 0xD0) (208).
constexpr uint32_t kHudBars = 0x81D16A;
constexpr int kHudBarCount = 8;
constexpr int kHudBarSize = 0x18;
constexpr int kHudBarPointer = 0x08;
constexpr int kHudBarWidth = 0x0E;
constexpr uint32_t kHudBarDivisor = 0xD0;

// --- Clear Bonus (stage-end settlement) ---
constexpr uint32_t kClearBonusPending1 = 0x81D5BE; // long BE, P1; drained 0x2710 per frame
constexpr uint32_t kClearBonusPending2 = 0x81D5C2; // long BE, P2
constexpr uint32_t kClearBonusDrain = 0x2710;      // 10000 per frame into the score (0x106566)

// --- Confirmed structures for items not exposed as PlayerState fields ---
// Damage: shot power at shot+0x18 (signed word), enemy HP at enemy+0x18 (signed word).
// 0x81243A (word): 0 -> shot power is multiplied by 3/4, non-zero -> full power; it was 1 in all
// 121 dense snapshots of the study but the game code also writes it (0x0C99AE..0x0C9A06).
// Boss damage accumulators: the hit record's +0x18 word starts at 0x7FFF and is reduced by shot power
// as shots hit; 0x7FFF - value is the actual damage that hit box took in that tick. The boss tick
// subtracts it from the HP long and resets the word to 0x7FFF.
// 1-2A part accumulators (ground slots 0/1, +0x18 = 0x814A34 / 0x814A5E, word): reset to 0x7FFF each
// boss tick (0x131F24 / 0x131FF2), reduced by shot power (0x0B08A2); (0x7FFF - acc1) + (0x7FFF - acc2)
// is the 1-2A per-tick damage S (total HP 0x812A88 drops 2*S). S itself is never stored as a positive
// word/long: at frame 4477 the two accumulators hold 0x7F83 (124) and 0x7F67 (152), i.e. 124+152 = 276;
// at frame 4509/4575 0x814A5E holds 0x7EEB (0x7FFF - 276). The next boss tick subtracts S from the part
// HP longs (+0x16, +0x1A) and 2*S from the total (+0x24), then resets both accumulators to 0x7FFF.
// 1-5A main HP uses the same two accumulators: d2 = max(0x7FFF - acc1, 0x7FFF - acc2)
// (0x13CCCA..0x13CCE4); the only HP writer is 0x13CCEE sub.l d2,0x16(a5). A hit run took the main HP
// from 242944 to 64140 and old HP - new HP = d2 held 371/371 times. The 1-5B / 2-5B / 2-6 phase blocks
// (0x12777C..0x127E96) use the same scheme with shared accumulators 0x814A34, 0x814A5E, 0x814B30,
// 0x814B5A, 0x814B84, 0x814BAE, 0x814BD8, 0x814C02 and per-phase ones 0x814A88 (phase 2), 0x814AB2
// (phase 3), 0x814ADC (phase 4), 0x814B06 (phase 5); HP writers 0x1278CA / 0x127AD6 / 0x127C2A (+0x16),
// 0x127D20 / 0x127DBE / 0x127E5C (+0x1A).
constexpr uint32_t kShots1 = 0x8101C2; // ket.h kShots1, 42 records of 0x34 bytes
constexpr uint32_t kShots2 = 0x810A4A; // ket.h kShots2
constexpr int kShotSize = 0x34;
constexpr int kShotPower = 0x18;
constexpr uint32_t kDamageScaleWord = 0x81243A;
constexpr uint32_t kDmgAccumulator1 = 0x814A34; // ground hit record 0 +0x18 (1-2A, 1-5A), 16-bit BE, 0x7FFF-based
constexpr uint32_t kDmgAccumulator2 = 0x814A5E; // ground hit record 1 +0x18 (1-2A, 1-5A), 16-bit BE, 0x7FFF-based
// Lock records (P1 0x81151E, P2 0x81159E): 4 slots of 0x20 bytes; first word bit 15 set = active
// lock. This is the lock table, not a 5A/5B Air-Lock counter (none was found).
constexpr uint32_t kLockRecords1 = 0x81151E;
constexpr uint32_t kLockRecords2 = 0x81159E;
constexpr int kLockRecordSize = 0x20;
constexpr int kLockSlotCount = 4;

} // namespace addr

// ---------------------------------------------------------------------------
// Raw big-endian reads (CPU address in 0x800000..0x81FFFF)
// ---------------------------------------------------------------------------
inline uint16_t ReadBe16(const uint8_t* ram, uint32_t at) {
    const std::size_t o = static_cast<std::size_t>(at - addr::kRamBase);
    return static_cast<uint16_t>((static_cast<uint16_t>(ram[o]) << 8) |
                                 static_cast<uint16_t>(ram[o + 1]));
}

inline uint32_t ReadBe32(const uint8_t* ram, uint32_t at) {
    const std::size_t o = static_cast<std::size_t>(at - addr::kRamBase);
    return (static_cast<uint32_t>(ram[o]) << 24) |
           (static_cast<uint32_t>(ram[o + 1]) << 16) |
           (static_cast<uint32_t>(ram[o + 2]) << 8) |
           static_cast<uint32_t>(ram[o + 3]);
}

// ---------------------------------------------------------------------------
// Player state
// ---------------------------------------------------------------------------
enum class Player : uint8_t { kP1 = 0, kP2 = 1 };

// Word at 0x81242E (P1) / 0x812430 (P2). No other value than these three was observed.
enum class ShipType : uint16_t {
    kTypeA = 0,
    kTypeB = 2,
    kNotPlaying = 0xFFFF, // single play: the absent player's word is 0xFFFF
};

struct PlayerState {
    // Score (long BE). `score_copy` is the record +6 copy the HUD draws. While the record is
    // active (`record_active` != 0, always 1 when nonzero was observed) score_copy == score in
    // every dump scanned (1009/1009 records over 1030 dumps). When record_active == 0 score_copy
    // is indeterminate: it was 0xFFFFFFFF after the record was initialised but never played
    // (single-play P2: score 0, copy 0xFFFFFFFF), 0 in a 2P dump and after boot, or the stale
    // last value after a game over (score == copy == last score). record_active == 0 also occurs
    // with ship_type == Type-B in some 2P probe dumps (meaning open).
    uint32_t score;
    uint32_t score_copy;
    uint16_t record_active;    // 0x81A63C / 0x81A656 word (record +0x00): 0 or 1

    // Player info (see addr::kShipType* / kShips* / kBombs*).
    ShipType ship_type;        // 0x81242E / 0x812430 word
    uint16_t ship_record_type; // 0x80FEEC / 0x80FF5C word (ship record +0x4A mirror)
    uint16_t ships;            // 0x812472 / 0x812474 word: reserve ships; new game 2, none 0xFFFF;
                               // the ship in play is extra (Clear Bonus 2B = ships + 1)
    uint16_t bombs;            // 0x80FEC6 / 0x80FF36 word: bombs left; new game 3

    // Chips and rate counters.
    uint16_t chip_stock;       // 0x811510 / 0x811518 word: 3B Rate Count (HUD second line), cap 999
    uint16_t chip_total;       // 0x811512 / 0x81151A word: 3A Stage Total (HUD big number), cap 9999
    uint8_t chip_rate;         // 1..5: 3C, from the shared 0x81BB96 word (code / 4 + 1)
    uint16_t chip_rate_code;   // 0x81BB96 word (shared): 0, 4, 8, 0xC or 0x10
    uint16_t chip_rate_timer;  // 0x81BB90 word (shared): 3D countdown shown right of 3C (0=hidden)
    uint16_t chips_by_value[addr::kChipsByValueCount]; // 0x817186.. / 0x817190..: pick-ups of face
                                                       // value 1..5 (not split into Shot/Lock)

    // 1st-loop counters read by the stage-end check (0x1056FA).
    uint16_t ships_lost;       // 0x81139E / 0x8113A0 word
    uint16_t bombs_fired;      // 0x8113A6 / 0x8113A8 word (cap 99, static)
    uint16_t bomb_fired_flag;  // 0x8113AA / 0x8113AC word: set to 1 when a bomb is fired
    uint16_t record_word_0a;   // record +0xA (0x81A646 / 0x81A660) word; meaning hypothesis
                               // (restarts/continues); Special Round requires 0

    // Screen-wide and game-wide values repeated here for convenience (same for both players).
    uint16_t bullet_count;     // 0x81A61E word: enemy bullets on screen, recomputed each frame
    uint16_t bullet_rounds;    // 0x81A626 word (ket.h kBulletRounds): (value+1)*10 slots scanned
    uint16_t loop;             // 0x812446 word (ket.h kLoop)
    uint16_t special_flag;     // 0x81244E word: 1 after a qualifying Special Round (0x105772)
};

namespace detail {

struct PlayerAddrs {
    uint32_t score;
    uint32_t score_copy;
    uint32_t record_active;
    uint32_t ship_type;
    uint32_t ship_record_type;
    uint32_t ships;
    uint32_t bombs;
    uint32_t chip_stock;
    uint32_t chip_total;
    uint32_t chips_by_value;
    uint32_t ships_lost;
    uint32_t bombs_fired;
    uint32_t bomb_fired_flag;
    uint32_t record_word_0a;
};

constexpr PlayerAddrs kPlayerAddrs[2] = {
    {addr::kScore1, addr::kScore1Copy, addr::kRecord1 + addr::kRecordActive, addr::kShipType1,
     addr::kShipTypeMirror1, addr::kShips1, addr::kBombs1, addr::kChipStock1, addr::kChipTotal1,
     addr::kChipsByValue1, addr::kShipsLost1, addr::kBombsFired1, addr::kBombFiredFlag1,
     addr::kRecord1 + addr::kRecordWord0A},
    {addr::kScore2, addr::kScore2Copy, addr::kRecord2 + addr::kRecordActive, addr::kShipType2,
     addr::kShipTypeMirror2, addr::kShips2, addr::kBombs2, addr::kChipStock2, addr::kChipTotal2,
     addr::kChipsByValue2, addr::kShipsLost2, addr::kBombsFired2, addr::kBombFiredFlag2,
     addr::kRecord2 + addr::kRecordWord0A},
};

} // namespace detail

// Reads one player's state. Returns false only for a null pointer; the pointer overload fills a
// zeroed state when `ram` is null.
inline bool ReadPlayer(const uint8_t* ram, Player player, PlayerState* out) {
    if (ram == nullptr || out == nullptr) return false;
    const detail::PlayerAddrs& a = detail::kPlayerAddrs[static_cast<int>(player)];
    PlayerState s{};
    s.score = ReadBe32(ram, a.score);
    s.score_copy = ReadBe32(ram, a.score_copy);
    s.record_active = ReadBe16(ram, a.record_active);
    s.ship_type = static_cast<ShipType>(ReadBe16(ram, a.ship_type));
    s.ship_record_type = ReadBe16(ram, a.ship_record_type);
    s.ships = ReadBe16(ram, a.ships);
    s.bombs = ReadBe16(ram, a.bombs);
    s.chip_stock = ReadBe16(ram, a.chip_stock);
    s.chip_total = ReadBe16(ram, a.chip_total);
    s.chip_rate_code = ReadBe16(ram, addr::kChipRateCode);
    s.chip_rate = static_cast<uint8_t>(s.chip_rate_code / 4u + 1u);
    s.chip_rate_timer = ReadBe16(ram, addr::kChipRateTimer);
    for (int i = 0; i < addr::kChipsByValueCount; ++i) {
        s.chips_by_value[i] = ReadBe16(ram, a.chips_by_value + static_cast<uint32_t>(i) * 2u);
    }
    s.ships_lost = ReadBe16(ram, a.ships_lost);
    s.bombs_fired = ReadBe16(ram, a.bombs_fired);
    s.bomb_fired_flag = ReadBe16(ram, a.bomb_fired_flag);
    s.record_word_0a = ReadBe16(ram, a.record_word_0a);
    s.bullet_count = ReadBe16(ram, addr::kBulletCount);
    s.bullet_rounds = ReadBe16(ram, addr::kBulletRounds);
    s.loop = ReadBe16(ram, addr::kLoop);
    s.special_flag = ReadBe16(ram, addr::kSpecialFlag);
    *out = s;
    return true;
}

inline PlayerState ReadPlayer(const uint8_t* ram, Player player) {
    PlayerState s{};
    ReadPlayer(ram, player, &s);
    return s;
}

// "3C Chip Rate": shared word 0x81BB96 holds a code in {0, 4, 8, 0xC, 0x10}; rate = code / 4 + 1.
// Confirmed against HUD screenshots after pokes (4->2, 8->3, 12->4, 16->5) and natural frames
// (code 16 -> 5, code 0 -> 1). There is no per-player copy; both HUD panels use this one word.
inline uint8_t ReadChipRate(const uint8_t* ram) {
    return static_cast<uint8_t>(ReadBe16(ram, addr::kChipRateCode) / 4u + 1u);
}

// ---------------------------------------------------------------------------
// Game-wide state
// ---------------------------------------------------------------------------
struct GameState {
    uint16_t stage;            // 0x812440 (ket.h kStage): 0 = stage 1 ... 4 = stage 5; raw value
                               // is returned as-is (5 was seen only in a kLoop=1 poked run, meaning open)
    uint16_t loop;             // 0x812446 (ket.h kLoop): 0 first loop, 1 second
    uint16_t special_flag;     // 0x81244E: 1 after a Special Round qualified at stage end
    uint16_t boss_word;        // 0x8124A6 (ket.h kBossOn): high byte 0/1/5/0x85 (0x85 = beaten)
    uint16_t bullet_count;     // 0x81A61E: bullets on screen (shared)
    uint16_t bullet_rounds;    // 0x81A626 (ket.h kBulletRounds): (value+1)*10 slots scanned
    uint16_t chip_rate_code;   // 0x81BB96: 0, 4, 8, 0xC or 0x10
    uint16_t chip_rate_timer;  // 0x81BB90: 3D countdown shown right of 3C (0=hidden)
    uint8_t chip_rate;         // 1..5 = chip_rate_code / 4 + 1
};

inline GameState ReadGameState(const uint8_t* ram) {
    GameState g{};
    if (ram == nullptr) return g;
    g.stage = ReadBe16(ram, addr::kStage);
    g.loop = ReadBe16(ram, addr::kLoop);
    g.special_flag = ReadBe16(ram, addr::kSpecialFlag);
    g.boss_word = ReadBe16(ram, addr::kBossOn);
    g.bullet_count = ReadBe16(ram, addr::kBulletCount);
    g.bullet_rounds = ReadBe16(ram, addr::kBulletRounds);
    g.chip_rate_code = ReadBe16(ram, addr::kChipRateCode);
    g.chip_rate_timer = ReadBe16(ram, addr::kChipRateTimer);
    g.chip_rate = static_cast<uint8_t>(g.chip_rate_code / 4u + 1u);
    return g;
}

// ---------------------------------------------------------------------------
// 2nd Round / Special Round check (mirrors 0x1056FA)
// ---------------------------------------------------------------------------
// The stage-end routine at 0x1056FA (caller 0x105490) decides:
//   kLoop >= 1                      -> fail
//   word(0x81243E) == 3             -> fail
//   record +0xA != 0                -> fail
//   ShipsLost == 0 && BombsFired == 0 && score >= 120,000,000 -> Special Round (write 1 to 0x81244E)
//   ShipsLost >= 7 or BombsFired > table[ShipsLost], table 0x10579C = {6,5,4,3,2,1,0} -> fail
//   otherwise                       -> 2nd Round (kLoop++, stage := 0)
// Confirmed by disassembly and by poked runs: ShipsLost=7 fail, BombsFired=7 fail, BombsFired=6 pass,
// score=0x07270E00 -> 0x81244E 0->1, record+0xA=1 / kLoop=1 / 0x81243E=3 -> fail. End-to-end was run
// in single play only (2P end-to-end is open; 2P dumps had 0x81243E == 3, which fails the check).
enum class RoundOutcome : uint8_t {
    kNone = 0,         // the check fails
    kSecondRound = 1,  // ShipsLost + BombsFired <= 6
    kSpecialRound = 2, // ShipsLost == 0 && BombsFired == 0 && score >= 120,000,000
};

struct RoundCheck {
    RoundOutcome outcome;
    bool loop_ok;         // word 0x812446 < 1
    bool mode_ok;         // word 0x81243E != 3 (meaning of 0x81243E is open: 1 in 1P, 3 in 2P dumps)
    bool record_ok;       // score record +0xA == 0
    uint16_t ships_lost;  // 0x81139E / 0x8113A0
    uint16_t bombs_fired; // 0x8113A6 / 0x8113A8
    uint32_t score;       // 0x81A63E / 0x81A658
};

// Reports what 0x1056FA would decide for `player`'s data right now. In 1P the game itself uses P1
// (the player mask 0xAE408 has bit 0 set); in 2P the game reads the first player present, so the
// per-player call for P2 is a generalisation. This function does not write 0x81244E.
inline RoundCheck EvaluateRound(const uint8_t* ram, Player player) {
    RoundCheck r{};
    r.outcome = RoundOutcome::kNone;
    if (ram == nullptr) return r;
    const detail::PlayerAddrs& a = detail::kPlayerAddrs[static_cast<int>(player)];
    r.loop_ok = ReadBe16(ram, addr::kLoop) < 1u;
    r.mode_ok = ReadBe16(ram, addr::kRoundMode) != 3u;
    r.record_ok = ReadBe16(ram, a.record_word_0a) == 0u;
    r.ships_lost = ReadBe16(ram, a.ships_lost);
    r.bombs_fired = ReadBe16(ram, a.bombs_fired);
    r.score = ReadBe32(ram, a.score);
    if (!r.loop_ok || !r.mode_ok || !r.record_ok) return r;
    if (r.bombs_fired == 0u && r.ships_lost == 0u && r.score >= addr::kSpecialScore) {
        r.outcome = RoundOutcome::kSpecialRound;
        return r;
    }
    // 0x10577E: cmpi.w #$7,d3 / bge fail; 0x10578E: cmp.w table[ships_lost],bombs_fired / bgt fail,
    // table 0x10579C = {6,5,4,3,2,1,0}. table[6] == 0, so (ShipsLost=6, BombsFired=0) passes.
    if (r.ships_lost <= static_cast<uint16_t>(addr::kSecondRoundMaxLoss) &&
        r.bombs_fired <= static_cast<uint16_t>(addr::kSecondRoundMaxLoss - r.ships_lost)) {
        r.outcome = RoundOutcome::kSecondRound;
    }
    return r;
}

// ---------------------------------------------------------------------------
// Clear Bonus
// ---------------------------------------------------------------------------
// Stage-end routines 0x0FDED0 (P1) / 0x0FDF62 (P2) compute and store at 0x81D5BE / 0x81D5C2:
//   chip_total * (500 * (ships_word + 1) + 50 * bombs_word)
// i.e. 3A * (500 * 2B + 50 * 2C) with 2B = word(0x812472 / 0x812474) + 1 (the ship in play is
// included; the ket.h kShips byte alone is one less) and 2C = word(0x80FEC6 / 0x80FF36).
// The game also doubles the result when word 0x812446 != 0 && word 0x81244E != 0 (0x0FDF36..0x0FDF52);
// that x2 branch comes from the disassembly only and was never observed in a run.
// Runtime check (1P): 47 * (500*3 + 50*3) = 77550 = 0x81D5BE, later drained into the score (+77550);
// P2's computed 1500 was seen at 0x81D5C2 (1 * (500*3 + 0)), but P2's actual crediting was not run
// (open). The game computes this for both records even when ship type word == 0xFFFF (single-play
// P2 is 0xFFFF and still gets 1500 written to 0x81D5C2 at frame 10720), so no ship-type guard is
// applied: the return value is the formula's value for the player's words.
inline uint32_t ComputeClearBonus(const uint8_t* ram, Player player) {
    if (ram == nullptr) return 0u;
    const detail::PlayerAddrs& a = detail::kPlayerAddrs[static_cast<int>(player)];
    const uint32_t ships = ReadBe16(ram, a.ships);
    const uint32_t bombs = ReadBe16(ram, a.bombs);
    const uint32_t total = ReadBe16(ram, a.chip_total);
    uint32_t bonus = total * (500u * (ships + 1u) + 50u * bombs);
    if (ReadBe16(ram, addr::kLoop) != 0u && ReadBe16(ram, addr::kSpecialFlag) != 0u) bonus *= 2u;
    return bonus;
}

// Pending Clear Bonus long (0x81D5BE / 0x81D5C2). The stage-end task writes it (0x10530E / 0x10531A)
// and the game drains 0x2710 per frame into the score (0x106566); it is 0 outside a settlement.
inline uint32_t ReadClearBonusPending(const uint8_t* ram, Player player) {
    if (ram == nullptr) return 0u;
    const uint32_t at = (player == Player::kP1) ? addr::kClearBonusPending1 : addr::kClearBonusPending2;
    return ReadBe32(ram, at);
}

// ---------------------------------------------------------------------------
// Boss HP
// ---------------------------------------------------------------------------
enum class BossId : uint8_t {
    k1_1A = 0, // stage 1 mid-boss, 60416 (loop 0)
    k1_1B,     // stage 1 boss, 139776 (loop 0)
    k1_2A,     // stage 2 mid-boss, 209664 (total HP at slot +0x24, loop 0)
    k1_2B,     // stage 2 boss, 232960 (loop 0)
    k1_3A,     // stage 3 mid-boss, 28672 (loop 0)
    k1_3B,     // stage 3 boss, 242944 (loop 0)
    k1_4A,     // stage 4 mid-boss, 206336 (loop 0)
    k1_4B,     // stage 4 boss, 515840 (loop 0)
    k1_5A,     // stage 5 mid-boss, 242944 (main HP does drop; 0x7FFF-based accumulators, see above)
    k1_5B,     // stage 5 boss, 482560; also the normal loop-2 stage-5 boss (same table)
    k2_1A,     // second loop stage 1 mid-boss, 60416 (same init table as 1-1A)
    k2_1B,     // second loop stage 1 boss, 139776 (same init table as 1-1B)
    k2_2A,     // second loop stage 2 mid-boss, 209664 (total HP at +0x24)
    k2_2B,     // second loop stage 2 boss, 232960
    k2_3A,     // second loop stage 3 mid-boss, 28672
    k2_3B,     // second loop stage 3 boss, 242944
    k2_4A,     // second loop stage 4 mid-boss, 206336
    k2_4B,     // second loop stage 4 boss, 515840
    k2_5A,     // second loop stage 5 mid-boss, 242944
    k2_5B,     // Special Round stage 5 boss, 399360 (0x81244E != 0)
    k2_6,      // Special Round stage 6, 537472 (slot +0x1A; takes over after bar 0 is exhausted)
    kCount
};

constexpr int kBossCount = static_cast<int>(BossId::kCount); // 21

// 0x81244E gate: 1-5B is the boss while the Special Round flag is 0; 2-5B and 2-6 need it set
// (0x12560E: tst.w $81244E; beq; move.l #$61800,0x16(a5); kLoop=1 alone did not set 399360).
enum class SpecialGate : uint8_t {
    kAny = 0,
    kSpecialOff = 1,
    kSpecialOn = 2,
};

constexpr uint8_t kNoSlot = 0xFF;
constexpr uint8_t kAnyLoop = 0xFF;

// Per-boss placement. `loop` is the required kLoop word (0x812446): 0 for the first-loop bosses,
// 1 for 2-1A..2-5A. The second-loop bosses use the same init routines and HP tables as their
// first-loop counterparts; they differ only by loop, not by HP. 1-5B and 2-5B/2-6 use kAnyLoop
// because the same stage-5 table is used in both loops (the 0x81244E Special Round flag selects
// 399360 instead of 482560).
//
// `slot` / `alt_slot` are observed pool slots, used as search hints only. The pool allocator can
// hand a boss a different slot in another run (observed for most bosses, e.g. 2-1B in slots 5
// and 3, 1-3A in slots 3 and 2), so ReadBossHp also scans the remaining occupied pool slots and
// relies on the HUD bar entry (pointer + width) to identify the live boss. hp_offset is 0x16
// (main bar), 0x24 (1-2A / 2-2A total) or 0x1A (2-6 second bar).
struct BossSpec {
    const char* name;     // "1-1A" ... matches the names in games/ket/STATE.md
    uint32_t max_hp;      // initial / maximum HP
    uint8_t stage;        // 0-based stage word (0x812440)
    uint8_t loop;         // required kLoop (0x812446), or kAnyLoop
    uint8_t slot;         // pool slot first observed in a deterministic to-boss run
    uint8_t alt_slot;     // kNoSlot, or a second observed slot
    uint8_t hp_offset;    // offset inside the 0x50-byte slot
    SpecialGate special;  // required value of the 0x81244E word
};

constexpr BossSpec kBossSpec[kBossCount] = {
    {"1-1A", 60416,  0, 0, 7, kNoSlot, addr::kBossSlotHp,      SpecialGate::kAny},
    {"1-1B", 139776, 0, 0, 2, kNoSlot, addr::kBossSlotHp,      SpecialGate::kAny},
    {"1-2A", 209664, 1, 0, 0, kNoSlot, addr::kBossSlotHpTotal, SpecialGate::kAny},
    {"1-2B", 232960, 1, 0, 6, kNoSlot, addr::kBossSlotHp,      SpecialGate::kAny},
    {"1-3A", 28672,  2, 0, 3, 2,       addr::kBossSlotHp,      SpecialGate::kAny},
    {"1-3B", 242944, 2, 0, 2, kNoSlot, addr::kBossSlotHp,      SpecialGate::kAny},
    {"1-4A", 206336, 3, 0, 5, kNoSlot, addr::kBossSlotHp,      SpecialGate::kAny},
    {"1-4B", 515840, 3, 0, 0, kNoSlot, addr::kBossSlotHp,      SpecialGate::kAny},
    {"1-5A", 242944, 4, 0, 2, kNoSlot, addr::kBossSlotHp,      SpecialGate::kAny},
    {"1-5B", 482560, 4, kAnyLoop, 2, kNoSlot, addr::kBossSlotHp, SpecialGate::kSpecialOff},
    {"2-1A", 60416,  0, 1, 6, 7,       addr::kBossSlotHp,      SpecialGate::kAny},
    {"2-1B", 139776, 0, 1, 5, 3,       addr::kBossSlotHp,      SpecialGate::kAny},
    {"2-2A", 209664, 1, 1, 0, 1,       addr::kBossSlotHpTotal, SpecialGate::kAny},
    {"2-2B", 232960, 1, 1, 5, 2,       addr::kBossSlotHp,      SpecialGate::kAny},
    {"2-3A", 28672,  2, 1, 2, 1,       addr::kBossSlotHp,      SpecialGate::kAny},
    {"2-3B", 242944, 2, 1, 4, 0,       addr::kBossSlotHp,      SpecialGate::kAny},
    {"2-4A", 206336, 3, 1, 4, kNoSlot, addr::kBossSlotHp,      SpecialGate::kAny},
    {"2-4B", 515840, 3, 1, 0, kNoSlot, addr::kBossSlotHp,      SpecialGate::kAny},
    {"2-5A", 242944, 4, 1, 3, 2,       addr::kBossSlotHp,      SpecialGate::kAny},
    {"2-5B", 399360, 4, kAnyLoop, 2, kNoSlot, addr::kBossSlotHp, SpecialGate::kSpecialOn},
    {"2-6", 537472,  4, kAnyLoop, 2, kNoSlot, addr::kBossSlotHp2, SpecialGate::kSpecialOn},
};

// Branch/part HP slots. Each boss slot can hold several independent 32-bit BE HP longs besides
// the primary bar returned by ReadBossHp: destructible parts that have their own damage path
// (sub.l dX,offset(a5) with a per-part 0x7FFF-based accumulator) and their own destruction
// handler, or the second HUD bar / next phase bar of 1-5B/2-5B/2-6. `kBossParts` lists them per
// BossId with the initial max HP from each boss's CFADA init table. 1-4A and 1-4B only have the
// primary +0x16 long and no branch slots.
// Evidence (see games/ket/STATE.md):
//   1-1A  +0x1A 30208, +0x1E 30208          (1300C0 / 130184; both 0x130056/0x13011A thresholds)
//   1-1B  +0x1A/+0x1E/+0x22/+0x26 4992 each, +0x2A/+0x2E 4160 each
//   1-2A  +0x16 139776, +0x1A 69888         (the two part HP longs; +0x24 total is the primary)
//   1-2B  +0x1A 73216, +0x1E/+0x22 39936, +0x26/+0x2A 46592
//   1-3A  +0x1A/+0x1E 7168, +0x22 15360, +0x26 14848
//   1-3B  +0x1A/+0x1E 20480, +0x22/+0x26/+0x2A/+0x2E 12288, +0x32/+0x36 81920
//   1-5A  +0x1A/+0x1E 33280, +0x22/+0x26 13312
//   1-5B  +0x1A 537472                      (second HUD bar; only active as 2-6 in Special Round)
//   2-x   same table as the corresponding 1-x boss (2-5B: +0x1A 537472; 2-6: +0x16 399360)
struct BossPartSpec {
    uint8_t offset;   // offset inside the 0x50-byte boss slot
    uint32_t max_hp;  // initial HP
};

constexpr int kBossMaxParts = 8;

struct BossPartList {
    uint8_t count;
    BossPartSpec items[kBossMaxParts];
};

constexpr BossPartList kBossParts[kBossCount] = {
    {2, {{addr::kBossSlotHp2, 30208}, {addr::kBossSlotOff1E, 30208}}},                    // 1-1A
    {6, {{addr::kBossSlotHp2, 4992}, {addr::kBossSlotOff1E, 4992},
         {addr::kBossSlotOff22, 4992}, {addr::kBossSlotOff26, 4992},
         {addr::kBossSlotOff2A, 4160}, {addr::kBossSlotOff2E, 4160}}},                     // 1-1B
    {2, {{addr::kBossSlotHp, 139776}, {addr::kBossSlotHp2, 69888}}},                       // 1-2A
    {5, {{addr::kBossSlotHp2, 73216}, {addr::kBossSlotOff1E, 39936},
         {addr::kBossSlotOff22, 39936}, {addr::kBossSlotOff26, 46592},
         {addr::kBossSlotOff2A, 46592}}},                                                  // 1-2B
    {4, {{addr::kBossSlotHp2, 7168}, {addr::kBossSlotOff1E, 7168},
         {addr::kBossSlotOff22, 15360}, {addr::kBossSlotOff26, 14848}}},                   // 1-3A
    {8, {{addr::kBossSlotHp2, 20480}, {addr::kBossSlotOff1E, 20480},
         {addr::kBossSlotOff22, 12288}, {addr::kBossSlotOff26, 12288},
         {addr::kBossSlotOff2A, 12288}, {addr::kBossSlotOff2E, 12288},
         {addr::kBossSlotOff32, 81920}, {addr::kBossSlotOff36, 81920}}},                   // 1-3B
    {0, {{0, 0}}},                                                                          // 1-4A
    {0, {{0, 0}}},                                                                          // 1-4B
    {4, {{addr::kBossSlotHp2, 33280}, {addr::kBossSlotOff1E, 33280},
         {addr::kBossSlotOff22, 13312}, {addr::kBossSlotOff26, 13312}}},                   // 1-5A
    {1, {{addr::kBossSlotHp2, 537472}}},                                                   // 1-5B
    {2, {{addr::kBossSlotHp2, 30208}, {addr::kBossSlotOff1E, 30208}}},                    // 2-1A
    {6, {{addr::kBossSlotHp2, 4992}, {addr::kBossSlotOff1E, 4992},
         {addr::kBossSlotOff22, 4992}, {addr::kBossSlotOff26, 4992},
         {addr::kBossSlotOff2A, 4160}, {addr::kBossSlotOff2E, 4160}}},                     // 2-1B
    {2, {{addr::kBossSlotHp, 139776}, {addr::kBossSlotHp2, 69888}}},                       // 2-2A
    {5, {{addr::kBossSlotHp2, 73216}, {addr::kBossSlotOff1E, 39936},
         {addr::kBossSlotOff22, 39936}, {addr::kBossSlotOff26, 46592},
         {addr::kBossSlotOff2A, 46592}}},                                                  // 2-2B
    {4, {{addr::kBossSlotHp2, 7168}, {addr::kBossSlotOff1E, 7168},
         {addr::kBossSlotOff22, 15360}, {addr::kBossSlotOff26, 14848}}},                   // 2-3A
    {8, {{addr::kBossSlotHp2, 20480}, {addr::kBossSlotOff1E, 20480},
         {addr::kBossSlotOff22, 12288}, {addr::kBossSlotOff26, 12288},
         {addr::kBossSlotOff2A, 12288}, {addr::kBossSlotOff2E, 12288},
         {addr::kBossSlotOff32, 81920}, {addr::kBossSlotOff36, 81920}}},                   // 2-3B
    {0, {{0, 0}}},                                                                          // 2-4A
    {0, {{0, 0}}},                                                                          // 2-4B
    {4, {{addr::kBossSlotHp2, 33280}, {addr::kBossSlotOff1E, 33280},
         {addr::kBossSlotOff22, 13312}, {addr::kBossSlotOff26, 13312}}},                   // 2-5A
    {1, {{addr::kBossSlotHp2, 537472}}},                                                   // 2-5B
    {1, {{addr::kBossSlotHp, 399360}}},                                                    // 2-6 (previous 2-5B bar)
};

constexpr int BossPartCount(BossId id) {
    const int i = static_cast<int>(id);
    return (i >= 0 && i < kBossCount) ? static_cast<int>(kBossParts[i].count) : 0;
}

constexpr uint32_t BossMaxHp(BossId id) {
    const int i = static_cast<int>(id);
    return (i >= 0 && i < kBossCount) ? kBossSpec[i].max_hp : 0u;
}

constexpr const char* BossName(BossId id) {
    const int i = static_cast<int>(id);
    return (i >= 0 && i < kBossCount) ? kBossSpec[i].name : "";
}

// The reading for one boss. `present` is a conservative combination of the verified ingredients:
//   * the stage word equals the boss's stage, the kLoop word equals the boss's loop (0 for
//     1-1A..1-5A, 1 for 2-1A..2-5A, any for the stage-5 / Special Round entries), and the
//     0x81244E gate applies where one is listed,
//   * the pool slot is occupied (flag word == 0x8000 | slot); the recorded slot and alt slot are
//     tried first, then every other occupied slot (the allocator does not keep slots stable),
//   * an active HUD bar registry entry (0x81D16A) points at the HP long and its width equals
//     max_hp / 0xD0 (this also tells 1-5A, 1-5B and 2-5B apart, which share addresses and slots),
//   * the raw value is plausible: 0xFFFFFFFF or <= max_hp as a signed 32-bit value.
// `present == false` with slot >= 0 means some occupied slot was seen but did not pass those
// checks (the pool is shared with other object kinds). The values are always the raw RAM
// contents; no clamping is done.
struct BossPartHp {
    uint32_t hp;        // raw 32-bit BE value; negative (0xFFFFFFFF, -1, -59, ...) = exhausted
    uint32_t max_hp;    // initial HP from kBossParts
    uint32_t address;   // CPU address of the part HP long
    uint8_t offset;     // offset inside the 0x50-byte boss slot
    bool exhausted;     // signed hp < 0 (the game stops at <0; dead values vary: -1, 0xFFFFFFFF, -59)
};

struct BossHp {
    uint32_t hp;              // raw 32-bit BE value at `address` (0 if no candidate slot is occupied)
    uint32_t max_hp;          // kBossSpec[id].max_hp
    uint32_t address;         // CPU address the value was read from (0 if none)
    uint16_t bar_width;       // width of the matching HUD bar entry (max_hp / 0xD0), or 0
    int8_t slot;              // pool slot 0..47, or -1
    bool bar_registered;      // an active HUD bar entry points at `address`
    bool present;             // see above
    bool defeated;            // hp == 0xFFFFFFFF (dead value written to a main/second bar;
                              // 1-2A's total field was seen at -247 instead)
    uint8_t part_count;       // kBossParts[id].count (0 for 1-4A / 1-4B / 2-4A / 2-4B)
    BossPartHp parts[kBossMaxParts]; // branch/part HP longs of the same slot, in kBossParts order
};

// Reads the HP of one boss. 2-6's field is initialised (537472) whenever the Stage-5 boss starts
// and is gated here on 0x81244E != 0; under the Special Round flag it becomes the live bar after
// bar 0 is exhausted (observed; the exact dynamic branch is static-supported only).
// `parts` is filled from the same occupied slot whenever a candidate slot is found, regardless of
// whether the primary bar passed the HUD/present checks; it is never filled for a wrong stage/loop.
inline BossHp ReadBossHp(const uint8_t* ram, BossId id) {
    BossHp out{};
    out.slot = -1;
    const int i = static_cast<int>(id);
    if (ram == nullptr || i < 0 || i >= kBossCount) return out;
    const BossSpec& spec = kBossSpec[i];
    const BossPartList& part_list = kBossParts[i];
    out.max_hp = spec.max_hp;
    if (ReadBe16(ram, addr::kStage) != spec.stage) return out;
    if (spec.loop != kAnyLoop && ReadBe16(ram, addr::kLoop) != spec.loop) return out;
    const uint16_t special = ReadBe16(ram, addr::kSpecialFlag);
    if (spec.special == SpecialGate::kSpecialOff && special != 0u) return out;
    if (spec.special == SpecialGate::kSpecialOn && special == 0u) return out;

    BossHp first{};
    first.slot = -1;
    first.max_hp = spec.max_hp;
    bool tried[addr::kBossSlotCount] = {};
    for (int pass = 0; pass < addr::kBossSlotCount + 2; ++pass) {
        uint8_t slot;
        if (pass == 0) {
            slot = spec.slot;
        } else if (pass == 1) {
            slot = spec.alt_slot;
        } else {
            slot = static_cast<uint8_t>(pass - 2);
        }
        if (slot == kNoSlot || slot >= addr::kBossSlotCount || tried[slot]) continue;
        tried[slot] = true;
        const uint32_t base = addr::kBossPool + static_cast<uint32_t>(slot) * addr::kBossSlotSize;
        const uint16_t flag = ReadBe16(ram, base + addr::kBossSlotFlag);
        if (flag != static_cast<uint16_t>(0x8000u | slot)) continue;
        BossHp r{};
        r.slot = static_cast<int8_t>(slot);
        r.max_hp = spec.max_hp;
        r.address = base + spec.hp_offset;
        r.hp = ReadBe32(ram, r.address);
        r.part_count = part_list.count;
        for (int p = 0; p < static_cast<int>(part_list.count); ++p) {
            const BossPartSpec& ps = part_list.items[p];
            BossPartHp& ph = r.parts[p];
            ph.offset = ps.offset;
            ph.max_hp = ps.max_hp;
            ph.address = base + ps.offset;
            ph.hp = ReadBe32(ram, ph.address);
            ph.exhausted = static_cast<int32_t>(ph.hp) < 0;
        }
        for (int b = 0; b < addr::kHudBarCount; ++b) {
            const uint32_t e = addr::kHudBars + static_cast<uint32_t>(b) * addr::kHudBarSize;
            if (ReadBe16(ram, e) == 0u) continue;
            if (ReadBe32(ram, e + addr::kHudBarPointer) == r.address) {
                r.bar_registered = true;
                r.bar_width = ReadBe16(ram, e + addr::kHudBarWidth);
                break;
            }
        }
        const bool plausible = (r.hp == 0xFFFFFFFFu) ||
                               (static_cast<int32_t>(r.hp) <= static_cast<int32_t>(spec.max_hp));
        r.defeated = (r.hp == 0xFFFFFFFFu);
        r.present = r.bar_registered && plausible &&
                    (r.bar_width == static_cast<uint16_t>(spec.max_hp / addr::kHudBarDivisor));
        if (r.present) return r;
        if (first.slot == -1) first = r;
    }
    return first;
}

// Convenience accessor for one branch/part HP slot (0..BossPartCount(id)-1). Returns a zeroed
// BossPartHp for an invalid id/index or when no candidate slot is occupied.
inline BossPartHp ReadBossPartHp(const uint8_t* ram, BossId id, int part_index) {
    BossHp b = ReadBossHp(ram, id);
    if (part_index < 0 || part_index >= static_cast<int>(b.part_count)) return BossPartHp{};
    return b.parts[part_index];
}

// ---------------------------------------------------------------------------
// Whole-frame convenience view
// ---------------------------------------------------------------------------
struct FrameState {
    GameState game;
    PlayerState players[2]; // index 0 = P1, 1 = P2
    BossHp bosses[kBossCount];
};

inline FrameState ReadFrame(const uint8_t* ram) {
    FrameState f{};
    if (ram == nullptr) return f;
    f.game = ReadGameState(ram);
    ReadPlayer(ram, Player::kP1, &f.players[0]);
    ReadPlayer(ram, Player::kP2, &f.players[1]);
    for (int i = 0; i < kBossCount; ++i) {
        f.bosses[i] = ReadBossHp(ram, static_cast<BossId>(i));
    }
    return f;
}

} // namespace spelunk::ket
