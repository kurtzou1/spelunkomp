// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Kurt. Part of spelunkomp.
//
// Ketsui's state header (games/ket/src/ketsui_state.h): every read path (players, shared counters, the round check,
// Clear Bonus, the 21 boss entries, per-boss part HP slots, the HUD bar match and the Special-flag / loop gates)
// checked on a made-up 128 KB work RAM. No game data. Built by hand:
//   c++ -std=c++20 -Wall -Wextra -Werror games/ket/tests/ketsui_state_test.cpp -o ketsui-state-test
#include "../src/ket.h"
#include "../src/ketsui_state.h"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

// The state header's addresses agree with ket.h where the two overlap.
static_assert(spelunk::ket::kStage == spelunk::ket::addr::kStage, "kStage");
static_assert(spelunk::ket::kLoop == spelunk::ket::addr::kLoop, "kLoop");
static_assert(spelunk::ket::kBossOn == spelunk::ket::addr::kBossOn, "kBossOn");
static_assert(spelunk::ket::kBullets == spelunk::ket::addr::kBullets, "kBullets");
static_assert(spelunk::ket::kBulletSize == spelunk::ket::addr::kBulletSize, "kBulletSize");
static_assert(spelunk::ket::kBulletRounds == spelunk::ket::addr::kBulletRounds, "kBulletRounds");
static_assert(spelunk::ket::kShots1 == spelunk::ket::addr::kShots1, "kShots1");
static_assert(spelunk::ket::kShots2 == spelunk::ket::addr::kShots2, "kShots2");
static_assert(spelunk::ket::kScore1 == spelunk::ket::addr::kScore1, "kScore1");
static_assert(spelunk::ket::kChipStock == spelunk::ket::addr::kChipStock1, "kChipStock");
static_assert(spelunk::ket::kChipTotal == spelunk::ket::addr::kChipTotal1, "kChipTotal");
static_assert(spelunk::ket::kChipStockMost == spelunk::ket::addr::kChipStockMost, "kChipStockMost");
static_assert(spelunk::ket::kChipTotalMost == spelunk::ket::addr::kChipTotalMost, "kChipTotalMost");
static_assert(spelunk::ket::kChipsByValue == spelunk::ket::addr::kChipsByValue1, "kChipsByValue");
static_assert(spelunk::ket::kShotSize == spelunk::ket::addr::kShotSize, "kShotSize");
static_assert(spelunk::ket::kShotPower == spelunk::ket::addr::kShotPower, "kShotPower");
static_assert(spelunk::ket::kShips == spelunk::ket::addr::kShips1 + 1, "kShips is the low byte of the ships word");
static_assert(spelunk::ket::kBombs == spelunk::ket::addr::kBombs1 + 1, "kBombs is the low byte of the bombs word");

namespace {

using namespace spelunk::ket;

int failed = 0, checks = 0;

void Expect(bool ok, const char *what) {
    checks++;
    if (!ok) {
        fprintf(stderr, "FAILED: %s\n", what);
        failed++;
    }
}

class Memory {
public:
    Memory() : ram_(addr::kRamSize, 0) {}

    uint8_t *data() { return ram_.data(); }
    const uint8_t *data() const { return ram_.data(); }

    void Word(uint32_t at, uint16_t value) {
        const std::size_t o = at - addr::kRamBase;
        ram_[o] = static_cast<uint8_t>(value >> 8);
        ram_[o + 1] = static_cast<uint8_t>(value);
    }
    void Long(uint32_t at, uint32_t value) {
        const std::size_t o = at - addr::kRamBase;
        ram_[o] = static_cast<uint8_t>(value >> 24);
        ram_[o + 1] = static_cast<uint8_t>(value >> 16);
        ram_[o + 2] = static_cast<uint8_t>(value >> 8);
        ram_[o + 3] = static_cast<uint8_t>(value);
    }
    void Zero(uint32_t at, std::size_t bytes) {
        const std::size_t o = at - addr::kRamBase;
        for (std::size_t i = 0; i < bytes; ++i) ram_[o + i] = 0;
    }

private:
    std::vector<uint8_t> ram_;
};

uint32_t SlotBase(int slot) {
    return addr::kBossPool + static_cast<uint32_t>(slot) * addr::kBossSlotSize;
}

void Occupy(Memory &m, int slot) {
    m.Word(SlotBase(slot) + addr::kBossSlotFlag, static_cast<uint16_t>(0x8000u | static_cast<unsigned>(slot)));
}

void SetContext(Memory &m, uint16_t stage, uint16_t loop, uint16_t special) {
    m.Word(addr::kStage, stage);
    m.Word(addr::kLoop, loop);
    m.Word(addr::kSpecialFlag, special);
}

// An active HUD bar entry pointing at `hp_address` with a width, as 0x103DA6 registers a boss's bar.
void AddBar(Memory &m, int entry, uint32_t hp_address, uint16_t width) {
    const uint32_t at = addr::kHudBars + static_cast<uint32_t>(entry) * addr::kHudBarSize;
    m.Word(at, 1);
    m.Long(at + addr::kHudBarPointer, hp_address);
    m.Word(at + addr::kHudBarWidth, width);
}

uint16_t BarWidth(uint32_t max_hp) {
    return static_cast<uint16_t>(max_hp / addr::kHudBarDivisor);
}

void TestRawAndPlayers() {
    Memory m;
    m.Word(0x800000, 0x1234);
    m.Long(0x800004, 0x55667788);
    Expect(ReadBe16(m.data(), 0x800000) == 0x1234, "a big-endian word reads");
    Expect(ReadBe32(m.data(), 0x800004) == 0x55667788, "a big-endian long reads");

    // Player 1
    m.Word(addr::kRecord1 + addr::kRecordActive, 1);
    m.Long(addr::kScore1, 12345678);
    m.Long(addr::kScore1Copy, 87654321);
    m.Word(addr::kRecord1 + addr::kRecordWord0A, 0);
    m.Word(addr::kShipType1, 2);
    m.Word(addr::kShipTypeMirror1, 2);
    m.Word(addr::kShips1, 2);
    m.Word(addr::kBombs1, 3);
    m.Word(addr::kChipStock1, 123);
    m.Word(addr::kChipTotal1, 456);
    const uint16_t chips1[addr::kChipsByValueCount] = {1, 2, 3, 4, 5};
    for (int i = 0; i < addr::kChipsByValueCount; ++i) m.Word(addr::kChipsByValue1 + 2u * i, chips1[i]);
    m.Word(addr::kShipsLost1, 1);
    m.Word(addr::kBombsFired1, 2);
    m.Word(addr::kBombFiredFlag1, 1);
    // Player 2 (not playing in a single-player game)
    m.Word(addr::kRecord2 + addr::kRecordActive, 0);
    m.Long(addr::kScore2, 0);
    m.Long(addr::kScore2Copy, 0xFFFFFFFF);
    m.Word(addr::kRecord2 + addr::kRecordWord0A, 0);
    m.Word(addr::kShipType2, 0xFFFF);
    m.Word(addr::kShipTypeMirror2, 0xFFFF);
    m.Word(addr::kShips2, 0xFFFF);
    m.Word(addr::kBombs2, 0);
    m.Word(addr::kChipStock2, 0);
    m.Word(addr::kChipTotal2, 0);
    for (int i = 0; i < addr::kChipsByValueCount; ++i) m.Word(addr::kChipsByValue2 + 2u * i, 0);
    m.Word(addr::kShipsLost2, 0);
    m.Word(addr::kBombsFired2, 0);
    m.Word(addr::kBombFiredFlag2, 0);
    // Shared values
    m.Word(addr::kChipRateCode, 16);
    m.Word(addr::kChipRateTimer, 47);
    m.Word(addr::kBulletCount, 38);
    m.Word(addr::kBulletRounds, 6);
    m.Word(addr::kLoop, 0);
    m.Word(addr::kSpecialFlag, 0);

    PlayerState p1;
    Expect(ReadPlayer(m.data(), Player::kP1, &p1), "P1 reads");
    Expect(p1.score == 12345678 && p1.score_copy == 87654321 && p1.record_active == 1, "P1 score record");
    Expect(p1.ship_type == ShipType::kTypeB && p1.ship_record_type == 2, "P1 ship type and mirror");
    Expect(p1.ships == 2 && p1.bombs == 3, "P1 ships and bombs");
    Expect(p1.chip_stock == 123 && p1.chip_total == 456, "P1 chip counters");
    Expect(p1.chip_rate_code == 16 && p1.chip_rate == 5 && p1.chip_rate_timer == 47, "P1 rate and countdown");
    for (int i = 0; i < addr::kChipsByValueCount; ++i) {
        Expect(p1.chips_by_value[i] == chips1[i], "P1 chips by value");
    }
    Expect(p1.ships_lost == 1 && p1.bombs_fired == 2 && p1.bomb_fired_flag == 1, "P1 first-loop counters");
    Expect(p1.bullet_count == 38 && p1.bullet_rounds == 6 && p1.loop == 0 && p1.special_flag == 0,
           "P1 shared values");
    Expect(p1.record_word_0a == 0, "P1 score record word at +0x0A");

    PlayerState p1_value = ReadPlayer(m.data(), Player::kP1);
    Expect(p1_value.score == p1.score && p1_value.chip_rate == p1.chip_rate, "P1 value overload matches");

    PlayerState p2;
    Expect(ReadPlayer(m.data(), Player::kP2, &p2), "P2 reads");
    Expect(p2.score == 0 && p2.score_copy == 0xFFFFFFFF && p2.record_active == 0, "P2 score record");
    Expect(p2.ship_type == ShipType::kNotPlaying && p2.ship_record_type == 0xFFFF, "P2 not playing");
    Expect(p2.ships == 0xFFFF && p2.bombs == 0, "P2 ships and bombs");
    Expect(p2.chip_stock == 0 && p2.chip_total == 0, "P2 chip counters");
    for (int i = 0; i < addr::kChipsByValueCount; ++i) Expect(p2.chips_by_value[i] == 0, "P2 chips by value");

    PlayerState z{};
    Expect(!ReadPlayer(nullptr, Player::kP1, &z), "a null RAM is refused");
    Expect(z.score == 0 && z.ships == 0, "a refused read leaves the output zeroed");
    Expect(!ReadPlayer(m.data(), Player::kP1, nullptr), "a null output is refused");
    PlayerState null_value = ReadPlayer(nullptr, Player::kP1);
    Expect(null_value.score == 0 && null_value.chip_rate == 0, "the value overload with null RAM returns zeroes");

    const uint16_t codes[] = {0, 4, 8, 12, 16};
    for (uint16_t i = 0; i < 5; ++i) {
        m.Word(addr::kChipRateCode, codes[i]);
        Expect(ReadChipRate(m.data()) == i + 1, "Chip Rate code -> rate");
    }

    m.Word(addr::kStage, 4);
    m.Word(addr::kLoop, 1);
    m.Word(addr::kSpecialFlag, 1);
    m.Word(addr::kBossOn, 0x85);
    m.Word(addr::kBulletCount, 9);
    m.Word(addr::kBulletRounds, 10);
    m.Word(addr::kChipRateCode, 12);
    m.Word(addr::kChipRateTimer, 15);
    const GameState g = ReadGameState(m.data());
    Expect(g.stage == 4 && g.loop == 1 && g.special_flag == 1 && g.boss_word == 0x85, "game state words");
    Expect(g.bullet_count == 9 && g.bullet_rounds == 10, "game state bullets");
    Expect(g.chip_rate_code == 12 && g.chip_rate == 4 && g.chip_rate_timer == 15, "game state rate");
    const GameState null_game = ReadGameState(nullptr);
    Expect(null_game.stage == 0 && null_game.chip_rate == 0, "game state with null RAM is zeroed");
}

void TestRoundCheck() {
    Memory m;
    m.Word(addr::kRoundMode, 1);
    m.Word(addr::kLoop, 0);
    m.Word(addr::kRecord1 + addr::kRecordWord0A, 0);
    m.Word(addr::kRecord2 + addr::kRecordWord0A, 0);

    auto set = [&](Player player, uint16_t ships_lost, uint16_t bombs_fired, uint32_t score) {
        if (player == Player::kP1) {
            m.Word(addr::kShipsLost1, ships_lost);
            m.Word(addr::kBombsFired1, bombs_fired);
            m.Long(addr::kScore1, score);
        } else {
            m.Word(addr::kShipsLost2, ships_lost);
            m.Word(addr::kBombsFired2, bombs_fired);
            m.Long(addr::kScore2, score);
        }
    };
    auto check = [&](Player player, uint16_t ships_lost, uint16_t bombs_fired, uint32_t score,
                     RoundOutcome want, const char *what) {
        set(player, ships_lost, bombs_fired, score);
        const RoundCheck r = EvaluateRound(m.data(), player);
        Expect(r.outcome == want, what);
    };

    set(Player::kP1, 0, 0, 0);
    const RoundCheck base = EvaluateRound(m.data(), Player::kP1);
    Expect(base.outcome == RoundOutcome::kSecondRound, "0 losses and 0 bombs make the 2nd Round");
    Expect(base.loop_ok && base.mode_ok && base.record_ok, "all guards pass at the base");
    Expect(base.ships_lost == 0 && base.bombs_fired == 0 && base.score == 0, "the check reports its inputs");

    check(Player::kP1, 5, 1, 0, RoundOutcome::kSecondRound, "5 + 1 = 6 still makes the 2nd Round");
    check(Player::kP1, 6, 0, 0, RoundOutcome::kSecondRound, "6 losses and no bombs pass (the table's last entry is 0)");
    check(Player::kP1, 6, 1, 0, RoundOutcome::kNone, "6 losses and 1 bomb fail");
    check(Player::kP1, 7, 0, 0, RoundOutcome::kNone, "7 losses fail");
    check(Player::kP1, 0, 6, 0, RoundOutcome::kSecondRound, "no losses and 6 bombs pass");
    check(Player::kP1, 0, 7, 0, RoundOutcome::kNone, "no losses and 7 bombs fail");
    check(Player::kP1, 0, 0, addr::kSpecialScore, RoundOutcome::kSpecialRound,
          "120,000,000 with 0 losses and 0 bombs is the Special Round");
    Expect(ReadBe16(m.data(), addr::kSpecialFlag) == 0, "EvaluateRound does not write the Special flag");
    check(Player::kP1, 0, 0, addr::kSpecialScore - 1, RoundOutcome::kSecondRound,
          "119,999,999 with 0/0 only makes the 2nd Round");
    check(Player::kP1, 1, 0, addr::kSpecialScore, RoundOutcome::kSecondRound,
          "120,000,000 with a ship lost only makes the 2nd Round");

    // P2 reads its own words
    check(Player::kP2, 0, 0, 0, RoundOutcome::kSecondRound, "P2 0/0 makes the 2nd Round");
    check(Player::kP2, 5, 1, 0, RoundOutcome::kSecondRound, "P2 5 + 1 makes the 2nd Round");
    check(Player::kP2, 6, 1, 0, RoundOutcome::kNone, "P2 6 + 1 fails");
    check(Player::kP2, 0, 0, addr::kSpecialScore, RoundOutcome::kSpecialRound, "P2 120M with 0/0 is Special");

    // The three guards
    set(Player::kP1, 0, 0, 0);
    m.Word(addr::kLoop, 1);
    Expect(EvaluateRound(m.data(), Player::kP1).outcome == RoundOutcome::kNone, "loop >= 1 fails the check");
    m.Word(addr::kLoop, 0);
    m.Word(addr::kRoundMode, 3);
    const RoundCheck mode = EvaluateRound(m.data(), Player::kP1);
    Expect(mode.outcome == RoundOutcome::kNone && !mode.mode_ok, "word 0x81243E == 3 fails the check");
    m.Word(addr::kRoundMode, 1);
    m.Word(addr::kRecord1 + addr::kRecordWord0A, 1);
    const RoundCheck record = EvaluateRound(m.data(), Player::kP1);
    Expect(record.outcome == RoundOutcome::kNone && !record.record_ok, "score record +0x0A != 0 fails the check");
    m.Word(addr::kRecord1 + addr::kRecordWord0A, 0);

    Expect(EvaluateRound(nullptr, Player::kP1).outcome == RoundOutcome::kNone, "a null RAM returns kNone");
}

void TestClearBonus() {
    Memory m;
    // P1: 47 chips * (500 * (2 + 1) + 50 * 3) = 77550
    m.Word(addr::kChipTotal1, 47);
    m.Word(addr::kShips1, 2);
    m.Word(addr::kBombs1, 3);
    m.Word(addr::kChipTotal2, 1);
    m.Word(addr::kShips2, 2);
    m.Word(addr::kBombs2, 0);
    m.Word(addr::kLoop, 0);
    m.Word(addr::kSpecialFlag, 0);
    Expect(ComputeClearBonus(m.data(), Player::kP1) == 77550u, "P1 Clear Bonus 47 * (500*3 + 50*3)");
    Expect(ComputeClearBonus(m.data(), Player::kP2) == 1500u, "P2 Clear Bonus 1 * (500*3 + 0)");
    m.Word(addr::kLoop, 1);
    m.Word(addr::kSpecialFlag, 1);
    Expect(ComputeClearBonus(m.data(), Player::kP1) == 155100u, "the second loop with Special doubles it");
    m.Word(addr::kSpecialFlag, 0);
    Expect(ComputeClearBonus(m.data(), Player::kP1) == 77550u, "the second loop alone does not double it");
    m.Word(addr::kLoop, 0);
    m.Word(addr::kSpecialFlag, 1);
    Expect(ComputeClearBonus(m.data(), Player::kP1) == 77550u, "Special alone does not double it");
    Expect(ComputeClearBonus(nullptr, Player::kP1) == 0u, "a null RAM has no Clear Bonus");

    m.Long(addr::kClearBonusPending1, 77550);
    m.Long(addr::kClearBonusPending2, 1500);
    Expect(ReadClearBonusPending(m.data(), Player::kP1) == 77550u, "P1 pending Clear Bonus");
    Expect(ReadClearBonusPending(m.data(), Player::kP2) == 1500u, "P2 pending Clear Bonus");
    Expect(ReadClearBonusPending(nullptr, Player::kP1) == 0u, "a null RAM has no pending Clear Bonus");
}

void TestBossTable() {
    Expect(kBossCount == 21, "21 boss entries");
    const uint32_t max_hp[kBossCount] = {
        60416, 139776, 209664, 232960, 28672, 242944, 206336, 515840, 242944, 482560,
        60416, 139776, 209664, 232960, 28672, 242944, 206336, 515840, 242944, 399360, 537472,
    };
    const char *names[kBossCount] = {
        "1-1A", "1-1B", "1-2A", "1-2B", "1-3A", "1-3B", "1-4A", "1-4B", "1-5A", "1-5B",
        "2-1A", "2-1B", "2-2A", "2-2B", "2-3A", "2-3B", "2-4A", "2-4B", "2-5A", "2-5B", "2-6",
    };
    const int parts[kBossCount] = {2, 6, 2, 5, 4, 8, 0, 0, 4, 1, 2, 6, 2, 5, 4, 8, 0, 0, 4, 1, 1};
    for (int i = 0; i < kBossCount; ++i) {
        const BossId id = static_cast<BossId>(i);
        Expect(BossMaxHp(id) == max_hp[i], "BossMaxHp matches the table");
        Expect(BossName(id) != nullptr && strcmp(BossName(id), names[i]) == 0, "BossName matches the table");
        Expect(BossPartCount(id) == parts[i], "BossPartCount matches the table");
        Expect(kBossSpec[i].max_hp == max_hp[i], "the spec carries the same maximum");
        Expect(kBossSpec[i].stage < 5, "a boss has a stage 0..4");
        Expect(kBossSpec[i].hp_offset < addr::kBossSlotSize, "the main HP offset fits the slot");
        Expect(kBossParts[i].count <= kBossMaxParts, "no more parts than fit");
        for (int p = 0; p < kBossParts[i].count; ++p) {
            Expect(kBossParts[i].items[p].offset < addr::kBossSlotSize, "a part offset fits the slot");
            Expect(kBossParts[i].items[p].max_hp > 0, "a part has a positive initial HP");
        }
    }
    Expect(BossMaxHp(BossId::kCount) == 0u && BossPartCount(BossId::kCount) == 0, "an invalid id has no entry");
    Expect(BossName(BossId::kCount) != nullptr && BossName(BossId::kCount)[0] == '\0', "an invalid id has no name");
    Expect(BossMaxHp(static_cast<BossId>(99)) == 0u && BossPartCount(static_cast<BossId>(-1)) == 0,
           "out-of-range ids return zeroes");
}

void TestBossHp() {
    // 1-1A: the recorded slot, two parts and the matching HUD bar
    {
        Memory m;
        SetContext(m, 0, 0, 0);
        const int slot = 7;
        const uint32_t base = SlotBase(slot);
        Occupy(m, slot);
        const uint32_t hp_address = base + addr::kBossSlotHp;
        m.Long(hp_address, 50000);
        m.Long(base + addr::kBossSlotHp2, 30208);
        m.Long(base + addr::kBossSlotOff1E, 30208);
        AddBar(m, 0, hp_address, BarWidth(60416));

        const BossHp b = ReadBossHp(m.data(), BossId::k1_1A);
        Expect(b.present, "1-1A is present");
        Expect(b.slot == slot && b.address == hp_address, "1-1A slot and address");
        Expect(b.hp == 50000 && b.max_hp == 60416 && !b.defeated, "1-1A HP");
        Expect(b.bar_registered && b.bar_width == 290, "1-1A HUD bar pointer and width");
        Expect(b.part_count == 2, "1-1A has two parts");
        Expect(b.parts[0].offset == addr::kBossSlotHp2 && b.parts[0].address == base + addr::kBossSlotHp2 &&
                   b.parts[0].hp == 30208 && b.parts[0].max_hp == 30208 && !b.parts[0].exhausted,
               "1-1A part 0");
        Expect(b.parts[1].offset == addr::kBossSlotOff1E && b.parts[1].address == base + addr::kBossSlotOff1E &&
                   b.parts[1].hp == 30208 && b.parts[1].max_hp == 30208 && !b.parts[1].exhausted,
               "1-1A part 1");
        Expect(ReadBossPartHp(m.data(), BossId::k1_1A, 0).hp == 30208, "ReadBossPartHp returns part 0");
        Expect(ReadBossPartHp(m.data(), BossId::k1_1A, 2).hp == 0, "ReadBossPartHp past the last part is zeroed");
        Expect(ReadBossPartHp(m.data(), BossId::k1_1A, -1).hp == 0, "ReadBossPartHp before part 0 is zeroed");

        m.Long(hp_address, 0xFFFFFFFF);
        m.Long(base + addr::kBossSlotHp2, 0xFFFFFFC5); // -59
        const BossHp dead = ReadBossHp(m.data(), BossId::k1_1A);
        Expect(dead.present && dead.defeated, "0xFFFFFFFF is the defeated main HP");
        Expect(dead.parts[0].exhausted && !dead.parts[1].exhausted, "a negative part is exhausted");
    }

    // A wrong HUD width or an implausible value makes present false but leaves the slot and raw values
    {
        Memory m;
        SetContext(m, 0, 0, 0);
        const uint32_t base = SlotBase(7);
        Occupy(m, 7);
        const uint32_t hp_address = base + addr::kBossSlotHp;
        m.Long(hp_address, 60000);
        AddBar(m, 0, hp_address, 289); // floor(60416 / 208) is 290
        BossHp b = ReadBossHp(m.data(), BossId::k1_1A);
        Expect(!b.present && b.bar_registered && b.bar_width == 289, "a wrong HUD width fails present");
        Expect(b.slot == 7 && b.hp == 60000, "the raw value is still reported");

        m.Zero(addr::kHudBars, 8 * addr::kHudBarSize);
        AddBar(m, 1, hp_address, 290);
        m.Long(hp_address, 60417); // one past the maximum
        b = ReadBossHp(m.data(), BossId::k1_1A);
        Expect(!b.present && b.bar_registered, "a value above the maximum fails present");
    }

    // Stage and loop gates: a wrong stage returns straight away; a second-loop boss needs kLoop == 1
    {
        Memory m;
        SetContext(m, 1, 0, 0);
        Occupy(m, 7);
        const uint32_t hp_address = SlotBase(7) + addr::kBossSlotHp;
        m.Long(hp_address, 60416);
        AddBar(m, 0, hp_address, 290);
        const BossHp wrong_stage = ReadBossHp(m.data(), BossId::k1_1A);
        Expect(!wrong_stage.present && wrong_stage.slot == -1 && wrong_stage.hp == 0 &&
                   wrong_stage.max_hp == 60416 && wrong_stage.part_count == 0,
               "a wrong stage returns no slot and no parts");

        SetContext(m, 0, 1, 0);
        Expect(!ReadBossHp(m.data(), BossId::k1_1A).present, "1-1A needs the first loop");

        m.Zero(addr::kHudBars, 8 * addr::kHudBarSize);
        m.Zero(addr::kBossPool, addr::kBossSlotCount * addr::kBossSlotSize);
        const int slot = 6;
        Occupy(m, slot);
        const uint32_t second_address = SlotBase(slot) + addr::kBossSlotHp;
        m.Long(second_address, 60000);
        AddBar(m, 0, second_address, 290);
        const BossHp second = ReadBossHp(m.data(), BossId::k2_1A);
        Expect(second.present && second.slot == slot && second.hp == 60000 && second.max_hp == 60416,
               "2-1A is present in the second loop");
    }

    // 1-2A: total HP at +0x24, parts at +0x16 and +0x1A, found by scanning when the recorded slot is empty
    {
        Memory m;
        SetContext(m, 1, 0, 0);
        const int slot = 3;
        const uint32_t base = SlotBase(slot);
        Occupy(m, slot);
        const uint32_t total_address = base + addr::kBossSlotHpTotal;
        m.Long(total_address, 209664);
        m.Long(base + addr::kBossSlotHp, 139776);
        m.Long(base + addr::kBossSlotHp2, 69888);
        AddBar(m, 0, total_address, BarWidth(209664));
        const BossHp b = ReadBossHp(m.data(), BossId::k1_2A);
        Expect(b.present && b.slot == slot && b.address == total_address, "1-2A is found in another slot");
        Expect(b.hp == 209664 && b.max_hp == 209664, "1-2A total HP");
        Expect(b.part_count == 2 && b.parts[0].hp == 139776 && b.parts[1].hp == 69888, "1-2A parts");
        Expect(b.parts[0].max_hp == 139776 && b.parts[1].max_hp == 69888, "1-2A part maxima");
    }

    // An occupied slot that does not match is reported as slot >= 0 with present false
    {
        Memory m;
        SetContext(m, 0, 0, 0);
        Occupy(m, 0);
        m.Long(SlotBase(0) + addr::kBossSlotHp, 123);
        const BossHp b = ReadBossHp(m.data(), BossId::k1_1A);
        Expect(!b.present && b.slot == 0 && b.hp == 123, "a wrong occupied slot is a candidate without present");
    }

    // 1-5B in either loop, and the Special flag's 2-5B / 2-6 gates
    {
        Memory m;
        SetContext(m, 4, 1, 0);
        const int slot = 2;
        const uint32_t base = SlotBase(slot);
        Occupy(m, slot);
        const uint32_t first = base + addr::kBossSlotHp;
        const uint32_t second = base + addr::kBossSlotHp2;
        m.Long(first, 482560);
        m.Long(second, 537472);
        AddBar(m, 0, first, BarWidth(482560));
        AddBar(m, 1, second, BarWidth(537472));

        const BossHp normal = ReadBossHp(m.data(), BossId::k1_5B);
        Expect(normal.present && normal.hp == 482560 && normal.max_hp == 482560, "1-5B is the normal stage-5 boss");
        Expect(normal.part_count == 1 && normal.parts[0].hp == 537472 && normal.parts[0].max_hp == 537472,
               "1-5B's second bar is its part");
        Expect(!ReadBossHp(m.data(), BossId::k2_5B).present, "2-5B needs the Special flag");
        Expect(!ReadBossHp(m.data(), BossId::k2_6).present, "2-6 needs the Special flag");

        // The Special flag is on: 2-5B writes 399360 to +0x16 and 2-6 takes over +0x1A
        SetContext(m, 4, 1, 1);
        m.Long(first, 399360);
        m.Zero(addr::kHudBars, 8 * addr::kHudBarSize);
        AddBar(m, 0, first, BarWidth(399360));
        AddBar(m, 1, second, BarWidth(537472));
        Expect(!ReadBossHp(m.data(), BossId::k1_5B).present, "1-5B is gated off while the Special flag is on");
        const BossHp special = ReadBossHp(m.data(), BossId::k2_5B);
        Expect(special.present && special.hp == 399360 && special.max_hp == 399360, "2-5B under the Special flag");
        Expect(special.part_count == 1 && special.parts[0].hp == 537472, "2-5B's second bar is its part");
        const BossHp second_phase = ReadBossHp(m.data(), BossId::k2_6);
        Expect(second_phase.present && second_phase.hp == 537472 && second_phase.max_hp == 537472,
               "2-6 takes over the second bar under the Special flag");
        Expect(second_phase.part_count == 1 && second_phase.parts[0].hp == 399360,
               "2-6 lists the previous phase bar as its part");
    }

    // Part exhaustion on the 1-3A table (-59, -37, -150 as seen in a run)
    {
        Memory m;
        SetContext(m, 2, 0, 0);
        const int slot = 2;
        const uint32_t base = SlotBase(slot);
        Occupy(m, slot);
        const uint32_t hp_address = base + addr::kBossSlotHp;
        m.Long(hp_address, 28672);
        m.Long(base + addr::kBossSlotHp2, 0xFFFFFFC5); // -59
        m.Long(base + addr::kBossSlotOff1E, 7168);
        m.Long(base + addr::kBossSlotOff22, 0xFFFFFFDB); // -37
        m.Long(base + addr::kBossSlotOff26, 0xFFFFFF6A); // -150
        AddBar(m, 0, hp_address, BarWidth(28672));
        const BossHp b = ReadBossHp(m.data(), BossId::k1_3A);
        Expect(b.present && b.slot == slot && b.part_count == 4, "1-3A has four parts");
        Expect(b.parts[0].exhausted && b.parts[0].hp == 0xFFFFFFC5, "1-3A part -59 is exhausted");
        Expect(!b.parts[1].exhausted, "1-3A part at its initial value is live");
        Expect(b.parts[2].exhausted && b.parts[3].exhausted, "1-3A parts -37 and -150 are exhausted");
    }

    Expect(!ReadBossHp(nullptr, BossId::k1_1A).present, "a null RAM has no boss");
    const BossHp invalid = ReadBossHp(nullptr, static_cast<BossId>(99));
    Expect(!invalid.present && invalid.slot == -1 && invalid.max_hp == 0, "an invalid id returns a zeroed reading");
}

void TestFrameState() {
    Memory m;
    SetContext(m, 0, 0, 0);
    m.Word(addr::kChipRateCode, 8);
    m.Word(addr::kChipRateTimer, 33);
    m.Word(addr::kRecord1 + addr::kRecordActive, 1);
    m.Long(addr::kScore1, 43140);
    m.Word(addr::kShipType1, 2);
    m.Word(addr::kShips1, 2);
    m.Word(addr::kBombs1, 3);
    const uint32_t base = SlotBase(7);
    Occupy(m, 7);
    m.Long(base + addr::kBossSlotHp, 50000);
    AddBar(m, 0, base + addr::kBossSlotHp, BarWidth(60416));

    const FrameState f = ReadFrame(m.data());
    Expect(f.game.stage == 0 && f.game.loop == 0 && f.game.chip_rate == 3 && f.game.chip_rate_timer == 33,
           "ReadFrame game state");
    Expect(f.players[0].score == 43140 && f.players[0].ship_type == ShipType::kTypeB &&
               f.players[0].ships == 2 && f.players[0].bombs == 3,
           "ReadFrame player 1");
    Expect(f.players[1].ship_type == ShipType::kTypeA && f.players[1].chips_by_value[0] == 0,
           "ReadFrame player 2 is zeroed");
    Expect(f.bosses[static_cast<int>(BossId::k1_1A)].present &&
               f.bosses[static_cast<int>(BossId::k1_1A)].hp == 50000,
           "ReadFrame finds 1-1A");
    Expect(!f.bosses[static_cast<int>(BossId::k1_1B)].present &&
               !f.bosses[static_cast<int>(BossId::k2_5B)].present,
           "ReadFrame's other bosses are not present");

    const FrameState empty = ReadFrame(nullptr);
    Expect(empty.game.stage == 0 && empty.players[0].score == 0 && empty.game.chip_rate == 0,
           "ReadFrame with null RAM is zeroed");
}

} // namespace

int main() {
    TestRawAndPlayers();
    TestRoundCheck();
    TestClearBonus();
    TestBossTable();
    TestBossHp();
    TestFrameState();
    if (failed != 0) {
        fprintf(stderr, "ketsui-state-test: %d of %d checks failed\n", failed, checks);
        return 1;
    }
    printf("ketsui-state-test: ok (%d checks)\n", checks);
    return 0;
}
