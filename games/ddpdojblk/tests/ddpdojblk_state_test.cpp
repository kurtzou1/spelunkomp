// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Kurt. Part of spelunkomp.
// ddpdojblk_state_test.cpp - ddpdojblk_state.h 的确定性单元测试。
//
// 合成一份 128 KB 工作 RAM（CPU 0x800000..0x81FFFF），按大端写入样例字节，再断言只读访问器与辅助函数的行为。
// 不依赖 ROM、仿真器、外部文件或真实 dump；样例数值全部来自 research/*.verify.md 里记录的实测帧
// （帧号写在注释里）。main 返回 0 表示全部通过，非 0 表示有失败。
#include "../src/ddpdojblk_state.h"

#include <cstdint>
#include <cstdio>
#include <initializer_list>
#include <vector>

namespace {

using namespace spelunk::dojblk;

int g_checks = 0;
int g_failures = 0;

void Report(bool ok, const char* expr, int line) {
    ++g_checks;
    if (!ok) {
        ++g_failures;
        std::printf("FAIL line %d: %s\n", line, expr);
    }
}

} // namespace

#define CHECK(cond) Report(static_cast<bool>(cond), #cond, __LINE__)

namespace {

// 合成工作 RAM：全零初始化，W* 按 68000 大端写入。
struct TestRam {
    std::vector<uint8_t> bytes;

    TestRam() : bytes(addr::kRamSize, 0u) {}

    uint8_t* data() { return bytes.data(); }
    const uint8_t* data() const { return bytes.data(); }

    void W8(uint32_t at, uint8_t v) {
        bytes[static_cast<std::size_t>(at - addr::kRamBase)] = v;
    }
    void W16(uint32_t at, uint16_t v) {
        W8(at, static_cast<uint8_t>(v >> 8));
        W8(at + 1u, static_cast<uint8_t>(v & 0xFFu));
    }
    void W32(uint32_t at, uint32_t v) {
        W16(at, static_cast<uint16_t>(v >> 16));
        W16(at + 2u, static_cast<uint16_t>(v & 0xFFFFu));
    }
    void WBytes(uint32_t at, std::initializer_list<uint8_t> bs) {
        uint32_t p = at;
        for (uint8_t b : bs) W8(p++, b);
    }
};

// 把 HighScoreTable 按内存布局写回 RAM（姓名 long 的低字节 = 字符码；pending 时首 long 写 0xFF）。
void WriteHighScoreTable(TestRam& r, const HighScoreTable& t) {
    for (int i = 0; i < addr::kHighScoreCount; ++i) {
        r.W32(addr::kHighScores + static_cast<uint32_t>(i) * 4u, t.score[i]);
        for (int j = 0; j < addr::kHighScoreNameLongs; ++j) {
            uint32_t v = static_cast<uint32_t>(t.name[i][j]);
            if (j == 0 && t.name_pending[i]) v = addr::kHighScorePendingMark;
            r.W32(addr::kHighScoreNames + static_cast<uint32_t>(i * 12 + j * 4), v);
        }
    }
    for (int row = 0; row < addr::kHighScoreAttrRows; ++row) {
        for (int i = 0; i < addr::kHighScoreCount; ++i) {
            r.W16(addr::kHighScoreAttrs +
                      static_cast<uint32_t>(row * addr::kHighScoreAttrStride + i * 2),
                  t.attr[row][i]);
        }
    }
}

// 写一份自机 ship 记录（仅含测试关心的字段）。
void WriteShip(TestRam& r, Player p, uint16_t flags, uint16_t x, uint16_t y, uint16_t box_right,
               uint16_t box_left, uint16_t box_down, uint16_t box_up, uint8_t bombs,
               uint8_t bomb_stock, uint8_t safe_frames, uint16_t select_ship_raw,
               uint16_t select_shot_raw) {
    const uint32_t s = (p == Player::kP1) ? addr::kShip1 : addr::kShip2;
    r.W16(s + addr::kShipOffFlags, flags);
    r.W16(s + addr::kShipOffX, x);
    r.W16(s + addr::kShipOffY, y);
    r.W16(s + addr::kShipOffBoxRight, box_right);
    r.W16(s + addr::kShipOffBoxLeft, box_left);
    r.W16(s + addr::kShipOffBoxDown, box_down);
    r.W16(s + addr::kShipOffBoxUp, box_up);
    r.W8(s + addr::kShipOffBombs, bombs);
    r.W8(s + addr::kShipOffBombStock, bomb_stock);
    r.W8(s + addr::kShipOffSafeFrames, safe_frames);
    r.W16(s + addr::kShipOffSelectShipRaw, select_ship_raw);
    r.W16(s + addr::kShipOffSelectShotRaw, select_shot_raw);
}

// ---------------------------------------------------------------------------
// 1. 地址常量与 verified 数字一致（编译期断言）
// ---------------------------------------------------------------------------
void TestAddressConstants() {
    static_assert(addr::kRamBase == 0x800000u);
    static_assert(addr::kRamSize == 0x20000u);
    static_assert(addr::kVersionWord == 0x803810u);
    static_assert(addr::kVersionByte == 0x803811u);
    static_assert(addr::kBatteryMark1 == 0x803800u);
    static_assert(addr::kBatteryMark2 == 0x803804u);
    static_assert(addr::kBatteryMark1Value == 0x36982136u);
    static_assert(addr::kBatteryMark2Value == 0x76349621u);
    static_assert(addr::kSettingCoinage == 0x803808u);
    static_assert(addr::kSettingContinue == 0x803809u);
    static_assert(addr::kSettingDemoSound == 0x80380Au);
    static_assert(addr::kSettingChute == 0x80380Bu);
    static_assert(addr::kSettingDifficulty == 0x80380Cu);
    static_assert(addr::kSettingExtend == 0x80380Du);
    static_assert(addr::kSettingShipStock == 0x80380Eu);
    static_assert(addr::kSettingRapidFire == 0x80380Fu);
    static_assert(addr::kCredits == 0x80395Au);
    static_assert(addr::kMode == 0x80E3CAu);
    static_assert(addr::kAttractIndex == 0x803928u);
    static_assert(addr::kDemoScriptFlag == 0x812E90u);
    static_assert(addr::kDemoInputBits == 0x812E92u);
    static_assert(addr::kDemoRemaining == 0x812E94u);
    static_assert(addr::kDemoScriptOffset == 0x812E96u);
    static_assert(addr::kDemoScriptPtr == 0x812E98u);
    static_assert(addr::kDemoRecordPtr == 0x812E9Cu);
    static_assert(addr::kHighScores == 0x803824u);
    static_assert(addr::kHighScoreNames == 0x803838u);
    static_assert(addr::kHighScoreAttrs == 0x803874u);
    static_assert(addr::kHighScoreEnd == 0x8038BAu);
    static_assert(addr::kHighScoreAttrLoop == 0x803874u);
    static_assert(addr::kHighScoreAttrStage == 0x80387Eu);
    static_assert(addr::kHighScoreAttrShip == 0x803888u);
    static_assert(addr::kHighScoreAttrShot == 0x803892u);
    static_assert(addr::kHighScoreAttrChainBest == 0x80389Cu);
    static_assert(addr::kHighScoreAttrContinued == 0x8038A6u);
    static_assert(addr::kHighScoreAttrSort == 0x8038B0u);
    static_assert(addr::kExtendThreshold1 == 0x81B4ACu);
    static_assert(addr::kExtendTableOffset == 0x81B4B4u);
    static_assert(addr::kStage == 0x813092u);
    static_assert(addr::kStageX2 == 0x813094u);
    static_assert(addr::kStageX4 == 0x813096u);
    static_assert(addr::kLoop2Flag == 0x813098u);
    static_assert(addr::kBossOn == 0x8130F8u);
    static_assert(addr::kBossDefeated == 0x812972u);
    static_assert(addr::kGameRank == 0x81309Eu);
    static_assert(addr::kBulletSpeed == 0x812950u);
    static_assert(addr::kFramesPlayed == 0x8130C6u);
    static_assert(addr::kRankTablePtr == 0x81315Cu);
    static_assert(addr::kRankTableSel == 0x813160u);
    static_assert(addr::kBossHp == 0x813842u);
    static_assert(addr::kBossPart2Hp == 0x813846u);
    static_assert(addr::kBossPart3Hp == 0x81384Au);
    static_assert(addr::kBossHpPointer == 0x81B62Au);
    static_assert(addr::kBossHpUnit == 0x81B626u);
    static_assert(addr::kBossContext == 0x81382Cu);
    static_assert(addr::kWaveTable == 0x81332Cu);
    static_assert(addr::kBossHpPointerValue == addr::kBossHp);
    static_assert(addr::kBossHpMax == 0x16C00u);
    static_assert(addr::kMoreBullets == 0x81B414u);
    static_assert(addr::kMoreBullets1 == 0x81B414u);
    static_assert(addr::kMoreBullets2 == 0x81B416u);
    static_assert(addr::kMoreBullets3 == 0x81B418u);
    static_assert(addr::kMoreBullets4 == 0x81B41Au);
    static_assert(addr::kBulletPool == 0x817F8Cu);
    static_assert(addr::kBulletActiveCount == 0x81B40Cu);
    static_assert(addr::kBulletHitFlag == 0x80FA7Eu);
    static_assert(addr::kEnemyPool == 0x81459Cu);
    static_assert(addr::kGroundEnemyPool == 0x81521Cu);
    static_assert(addr::kEnemyCountAir == 0x815E9Eu);
    static_assert(addr::kEnemyCountGround == 0x815EA0u);
    static_assert(addr::kBossBodySlot == 0x81523Cu);
    static_assert(addr::kShots1 == 0x810572u);
    static_assert(addr::kShots2 == 0x810C32u);
    static_assert(addr::kBeam1 == 0x811EF2u);
    static_assert(addr::kBeam2 == 0x811F12u);
    static_assert(addr::kLaserOther1 == 0x811802u);
    static_assert(addr::kLaserOther2 == 0x811E02u);
    static_assert(addr::kLaserAura1 == 0x811892u);
    static_assert(addr::kLaserAura2 == 0x811E92u);
    static_assert(addr::kLaserExtraA1 == 0x811F32u);
    static_assert(addr::kLaserExtraA2 == 0x811F52u);
    static_assert(addr::kLaserSegment1 == 0x8112F2u);
    static_assert(addr::kLaserSegment2 == 0x8118F2u);
    static_assert(addr::kLaserSegmentCount == 0x81295Eu);
    static_assert(addr::kShip1 == 0x8103E6u);
    static_assert(addr::kShip2 == 0x810448u);
    static_assert(addr::kAttack1 == 0x8104AAu);
    static_assert(addr::kAttack2 == 0x81050Eu);
    static_assert(addr::kSelectShip1 == 0x813084u);
    static_assert(addr::kSelectShip2 == 0x813086u);
    static_assert(addr::kSelectShot1 == 0x813088u);
    static_assert(addr::kSelectShot2 == 0x81308Au);
    static_assert(addr::kSelectIndex1 == 0x813008u);
    static_assert(addr::kSelectIndex2 == 0x813018u);
    static_assert(addr::kShips1 == 0x8130BEu);
    static_assert(addr::kShips2 == 0x8130C0u);
    static_assert(addr::kShipsLost1 == 0x812938u);
    static_assert(addr::kShipsLost2 == 0x81293Au);
    static_assert(addr::kBombsUsed1 == 0x812940u);
    static_assert(addr::kBombsUsed2 == 0x812942u);
    static_assert(addr::kContinued1 == 0x81B49Au);
    static_assert(addr::kContinued2 == 0x81B49Eu);
    static_assert(addr::kScore1 == 0x81B440u);
    static_assert(addr::kScore2 == 0x81B444u);
    static_assert(addr::kScoreBest == 0x81B448u);
    static_assert(addr::kChain1 == 0x81B5DAu);
    static_assert(addr::kChain2 == 0x81B604u);
    static_assert(addr::kChainBest1 == 0x81B632u);
    static_assert(addr::kChainBest2 == 0x81B634u);
    static_assert(addr::kChainGauge1 == 0x81B5C0u);
    static_assert(addr::kHyperActive1 == 0x81B63Eu);
    static_assert(addr::kHyperTimer1 == 0x81B642u);
    static_assert(addr::kHyperRank1 == 0x81B646u);
    static_assert(addr::kHyperGauge1 == 0x81B64Au);
    static_assert(addr::kHyperLevel1 == 0x81B654u);
    static_assert(addr::kHyperOn1 == 0x81B658u);
    static_assert(addr::kHyperStock1 == 0x81B65Cu);
    static_assert(addr::kHyperActive2 == 0x81B640u);
    static_assert(addr::kHyperTimer2 == 0x81B644u);
    static_assert(addr::kHyperRank2 == 0x81B648u);
    static_assert(addr::kHyperGauge2 == 0x81B64Cu);
    static_assert(addr::kHyperLevel2 == 0x81B656u);
    static_assert(addr::kHyperOn2 == 0x81B65Au);
    static_assert(addr::kHyperStock2 == 0x81B65Eu);
    static_assert(addr::kContinueAccepted == 0x813142u);
    static_assert(addr::kAliveWord == 0x81308Eu);
    static_assert(addr::kContinueRequest == 0x8130D2u);
    static_assert(addr::kTaskMode1 == 0x8130FAu);
    static_assert(addr::kTaskMode2 == 0x81311Eu);
    static_assert(addr::kContinueShipsPtr1 == 0x813102u);
    static_assert(addr::kContinueShipsPtr2 == 0x813126u);
    static_assert(addr::kContinueWord10E == 0x81310Eu);
    static_assert(addr::kContinueOverlay1 == 0x81B706u);
    static_assert(addr::kContinueSeconds1 == 0x81B710u);
    static_assert(addr::kTaskPool == 0x80E240u);
    static_assert(addr::kContinueTask == 0x80E330u);
    static_assert(addr::kBees == 0x817F80u);
    static_assert(addr::kBeeStages == 0x817F82u);
    static_assert(addr::kBeeRewardA1 == 0x817F84u);
    static_assert(addr::kBeeRewardB1 == 0x817F86u);
    static_assert(addr::kBeeActiveDrops == 0x817F7Eu);
    static_assert(addr::kDropPoolA == 0x8171BEu);
    static_assert(addr::kDropPoolB == 0x817DC6u);
    static_assert(sizeof(MainMode) == 2u);
    static_assert(sizeof(Version) == 1u);
    static_assert(sizeof(Player) == 1u);
    CHECK(true);
}

// ---------------------------------------------------------------------------
// 2. 大端原始读取与边界
// ---------------------------------------------------------------------------
void TestRawReads() {
    TestRam r;
    r.WBytes(0x800000u, {0x12, 0x34, 0x56, 0x78});
    CHECK(ReadBe8(r.data(), 0x800000u) == 0x12);
    CHECK(ReadBe16(r.data(), 0x800000u) == 0x1234);
    CHECK(ReadBe32(r.data(), 0x800000u) == 0x12345678u);
    CHECK(ReadBe16(r.data(), 0x800001u) == 0x3456);
    CHECK(ReadBe16Signed(r.data(), 0x800000u) == 0x1234);

    r.W16(0x810000u, 0xFFC0u);
    CHECK(ReadBe16(r.data(), 0x810000u) == 0xFFC0);
    CHECK(ReadBe16Signed(r.data(), 0x810000u) == -64);
    r.W16(0x810000u, 0xFFACu);
    CHECK(ReadBe16Signed(r.data(), 0x810000u) == -84);
    r.W16(0x810000u, 0x8000u);
    CHECK(ReadBe16Signed(r.data(), 0x810000u) == -32768);

    // 工作 RAM 最后一个 long（0x81FFFC..0x81FFFF）不得越界
    r.W32(0x81FFFCu, 0xDEADBEEFu);
    CHECK(ReadBe32(r.data(), 0x81FFFCu) == 0xDEADBEEFu);
    CHECK(ReadBe8(r.data(), 0x81FFFFu) == 0xEF);
    CHECK(r.bytes.size() == addr::kRamSize);
}

// ---------------------------------------------------------------------------
// 3. 版本判定（0x803810 / 0x803811）
// ---------------------------------------------------------------------------
void TestVersion() {
    TestRam r;
    CHECK(ReadVersionByte(r.data()) == 0);
    CHECK(ReadVersion(r.data()) == Version::Old);
    CHECK(!IsNewVersion(r.data()));

    r.W8(addr::kVersionByte, 1);
    CHECK(ReadVersionByte(r.data()) == 1);
    CHECK(ReadVersion(r.data()) == Version::New);
    CHECK(IsNewVersion(r.data()));
    CHECK(ReadBe16(r.data(), addr::kVersionWord) == 0x0001);

    r.W16(addr::kVersionWord, 0x0000);
    CHECK(ReadVersion(r.data()) == Version::Old);
    r.W16(addr::kVersionWord, 0x0001);
    CHECK(ReadVersion(r.data()) == Version::New);
    // 高字节非 0（0x0100）而低字节为 0：仍按低字节判 Old
    r.W16(addr::kVersionWord, 0x0100);
    CHECK(ReadVersion(r.data()) == Version::Old);
    // 未观测到的非 0 低字节：按“非 0 即 New”
    r.W16(addr::kVersionWord, 0x0102);
    CHECK(ReadVersionByte(r.data()) == 2);
    CHECK(ReadVersion(r.data()) == Version::New);

    CHECK(ReadVersionByte(nullptr) == 0);
    CHECK(ReadVersion(nullptr) == Version::Old);
    CHECK(!IsNewVersion(nullptr));
}

// ---------------------------------------------------------------------------
// 4. BCD 与分数显示
// ---------------------------------------------------------------------------
void TestBcd() {
    CHECK(BcdToUint(0x00014342u) == 14342u);
    CHECK(ScoreDisplay(0x00014342u) == 143420u);
    CHECK(BcdToUint(0x00012340u) == 12340u);
    CHECK(ScoreDisplay(0x00012340u) == 123400u);
    CHECK(BcdToUint(0x01182223u) == 1182223u);
    CHECK(ScoreDisplay(0x01182223u) == 11822230u);
    CHECK(BcdToUint(0x00775305u) == 775305u);
    CHECK(ScoreDisplay(0x00775305u) == 7753050u);
    CHECK(BcdToUint(0x00000022u) == 22u);
    CHECK(ScoreDisplay(0x00000022u) == 220u);
    CHECK(BcdToUint(0x00000000u) == 0u);
    CHECK(BcdToUint(0x99999999u) == 99999999u);
    CHECK(ScoreDisplay(0x99999999u) == 999999990u);
    CHECK(BcdToUint(0x02000000u) == 2000000u);
    CHECK(BcdToUint(0x05000000u) == 5000000u);
    CHECK(BcdToUint(0x0C000000u) == 12000000u);
    CHECK(ScoreDisplay(0x0C000000u) == 120000000u);
    CHECK(BcdToUint(0x00001523u) == 1523u);
    CHECK(ScoreDisplay(0x00001523u) == 15230u);
    CHECK(ScoreDisplay(0x00008413u) == 84130u);
    CHECK(BcdToUint(0x00000123u) == 123u);
    CHECK(BcdToUint(0x00000007u) == 7u);
}

// ---------------------------------------------------------------------------
// 5. 电池 RAM 标记
// ---------------------------------------------------------------------------
void TestBattery() {
    TestRam r;
    CHECK(!IsBatteryRamValid(r.data()));
    CHECK(ReadBe32(r.data(), addr::kBatteryMark1) == 0u);
    r.W32(addr::kBatteryMark1, addr::kBatteryMark1Value);
    CHECK(!IsBatteryRamValid(r.data()));
    r.W32(addr::kBatteryMark2, addr::kBatteryMark2Value);
    CHECK(IsBatteryRamValid(r.data()));
    CHECK(ReadBe32(r.data(), addr::kBatteryMark1) == 0x36982136u);
    CHECK(ReadBe32(r.data(), addr::kBatteryMark2) == 0x76349621u);
    r.W32(addr::kBatteryMark2, 0x76349622u);
    CHECK(!IsBatteryRamValid(r.data()));
    CHECK(!IsBatteryRamValid(nullptr));

    CHECK(ReadSystem(r.data()).battery_valid == false);
    r.W32(addr::kBatteryMark2, addr::kBatteryMark2Value);
    CHECK(ReadSystem(r.data()).battery_valid == true);
    CHECK(ReadSettings(r.data()).battery_valid == true);
}

// ---------------------------------------------------------------------------
// 6. 设置字节与机数表
// ---------------------------------------------------------------------------
void TestSettings() {
    TestRam r;
    // 默认字节（tables.verify #12）：00 01 01 02 01 00 00 01
    for (int i = 0; i < addr::kSettingCount; ++i) {
        r.W8(addr::kSettingCoinage + static_cast<uint32_t>(i), tables::kSettingDefaults[i]);
    }
    SettingsState s = ReadSettings(r.data());
    CHECK(s.coinage == 0);
    CHECK(s.continue_on == 1);
    CHECK(s.demo_sound == 1);
    CHECK(s.chute == 2);
    CHECK(s.difficulty == 1);
    CHECK(s.extend == 0);
    CHECK(s.ship_stock == 0);
    CHECK(s.rapid_fire == 1);
    CHECK(!s.battery_valid);

    CHECK(tables::kSettingDefaults[0] == 0x00);
    CHECK(tables::kSettingDefaults[1] == 0x01);
    CHECK(tables::kSettingDefaults[2] == 0x01);
    CHECK(tables::kSettingDefaults[3] == 0x02);
    CHECK(tables::kSettingDefaults[4] == 0x01);
    CHECK(tables::kSettingDefaults[5] == 0x00);
    CHECK(tables::kSettingDefaults[6] == 0x00);
    CHECK(tables::kSettingDefaults[7] == 0x01);

    // 逐字节改写并读回（settings 块 0x803808..0x80380F）
    r.W8(addr::kSettingCoinage, 0x12);    // FREE PLAY
    r.W8(addr::kSettingContinue, 0);
    r.W8(addr::kSettingDemoSound, 0);
    r.W8(addr::kSettingChute, 0);
    r.W8(addr::kSettingDifficulty, 3);
    r.W8(addr::kSettingExtend, 1);
    r.W8(addr::kSettingShipStock, 2);
    r.W8(addr::kSettingRapidFire, 0);
    s = ReadSettings(r.data());
    CHECK(s.coinage == 0x12);
    CHECK(s.continue_on == 0);
    CHECK(s.demo_sound == 0);
    CHECK(s.chute == 0);
    CHECK(s.difficulty == 3);
    CHECK(s.extend == 1);
    CHECK(s.ship_stock == 2);
    CHECK(s.rapid_fire == 0);
    r.W8(addr::kSettingChute, 1);
    CHECK(ReadSettings(r.data()).chute == 1);

    // 机数表 [2,3,4,0,1]（system.verify C8）
    CHECK(tables::kShipStockTable[0] == 2);
    CHECK(tables::kShipStockTable[1] == 3);
    CHECK(tables::kShipStockTable[2] == 4);
    CHECK(tables::kShipStockTable[3] == 0);
    CHECK(tables::kShipStockTable[4] == 1);
    CHECK(ShipStockFromSetting(0) == 2);
    CHECK(ShipStockFromSetting(1) == 3);
    CHECK(ShipStockFromSetting(2) == 4);
    CHECK(ShipStockFromSetting(3) == 0);
    CHECK(ShipStockFromSetting(4) == 1);
    CHECK(ShipStockFromSetting(5) == 0);
    CHECK(ShipStockFromSetting(255) == 0);

    SettingsState z = ReadSettings(nullptr);
    CHECK(z.coinage == 0 && z.continue_on == 0 && z.demo_sound == 0 && z.chute == 0);
    CHECK(z.difficulty == 0 && z.extend == 0 && z.ship_stock == 0 && z.rapid_fire == 0);
    CHECK(!z.battery_valid);
}

// ---------------------------------------------------------------------------
// 7. 主模式与 SystemState
// ---------------------------------------------------------------------------
void TestSystem() {
    TestRam r;
    SystemState s = ReadSystem(r.data());
    CHECK(s.version == Version::Old);
    CHECK(s.version_byte == 0);
    CHECK(s.mode_raw == 0);
    CHECK(s.mode == MainMode::kAttract);
    CHECK(s.credits == 0);
    CHECK(s.attract_index == 0);
    CHECK(!s.battery_valid);

    r.W16(addr::kMode, 0x0009);
    CHECK(ReadSystem(r.data()).mode == MainMode::kShipSelect);
    r.W16(addr::kMode, 0x000A);
    CHECK(ReadSystem(r.data()).mode == MainMode::kPlay);
    r.W16(addr::kMode, 0x0018);
    CHECK(ReadSystem(r.data()).mode == MainMode::kTwoPlayer);
    r.W16(addr::kMode, 0x000B);
    CHECK(ReadSystem(r.data()).mode == MainMode::kTwoPlayerP2Left);
    r.W16(addr::kMode, 0x0000);
    CHECK(ReadSystem(r.data()).mode == MainMode::kAttract);
    static_assert(static_cast<uint16_t>(MainMode::kAttract) == 0x0000);
    static_assert(static_cast<uint16_t>(MainMode::kShipSelect) == 0x0009);
    static_assert(static_cast<uint16_t>(MainMode::kPlay) == 0x000A);
    static_assert(static_cast<uint16_t>(MainMode::kTwoPlayer) == 0x0018);
    static_assert(static_cast<uint16_t>(MainMode::kTwoPlayerP2Left) == 0x000B);

    // 未在 verified 列表里的 mode 值原样保留
    r.W16(addr::kMode, 0x1234);
    s = ReadSystem(r.data());
    CHECK(s.mode_raw == 0x1234);
    CHECK(static_cast<uint16_t>(s.mode) == 0x1234);

    r.W8(addr::kCredits, 3);
    CHECK(ReadSystem(r.data()).credits == 3);
    r.W8(addr::kCredits, 0);
    CHECK(ReadSystem(r.data()).credits == 0);

    r.W16(addr::kAttractIndex, 2);
    r.W8(addr::kVersionByte, 1);
    s = ReadSystem(r.data());
    CHECK(s.attract_index == 2);
    CHECK(s.version == Version::New);
    CHECK(s.version_byte == 1);

    SystemState z = ReadSystem(nullptr);
    CHECK(z.version == Version::Old && z.version_byte == 0 && z.mode_raw == 0);
    CHECK(z.credits == 0 && z.attract_index == 0 && !z.battery_valid);
}

// ---------------------------------------------------------------------------
// 8. Attract 演示状态（new 实跑帧 3400 / 5000 / 11600）
// ---------------------------------------------------------------------------
void TestDemo() {
    TestRam r;
    // frame 3400：E90=1 E92=0 E94=53 E96=2 E98=0x239FB8 E9C=0x300000 928=0
    r.W16(addr::kDemoScriptFlag, 1);
    r.W8(addr::kDemoInputBits, 0);
    r.W16(addr::kDemoRemaining, 53);
    r.W16(addr::kDemoScriptOffset, 2);
    r.W32(addr::kDemoScriptPtr, 0x00239FB8u);
    r.W32(addr::kDemoRecordPtr, 0x00300000u);
    DemoState d = ReadDemo(r.data());
    CHECK(d.script_flag == 1);
    CHECK(d.input_bits == 0);
    CHECK(d.remaining == 53);
    CHECK(d.script_offset == 2);
    CHECK(d.script_ptr == 0x00239FB8u);
    CHECK(d.record_ptr == 0x00300000u);
    CHECK(ReadSystem(r.data()).attract_index == 0);

    // frame 3500：E92=5 E94=23 E96=6
    r.W8(addr::kDemoInputBits, 5);
    r.W16(addr::kDemoRemaining, 23);
    r.W16(addr::kDemoScriptOffset, 6);
    d = ReadDemo(r.data());
    CHECK(d.input_bits == 5 && d.remaining == 23 && d.script_offset == 6);

    // frame 5000：E92=0x10 E94=8 E96=410
    r.W8(addr::kDemoInputBits, 0x10);
    r.W16(addr::kDemoRemaining, 8);
    r.W16(addr::kDemoScriptOffset, 410);
    d = ReadDemo(r.data());
    CHECK(d.script_flag == 1);
    CHECK(d.input_bits == 0x10);
    CHECK(d.remaining == 8);
    CHECK(d.script_offset == 410);

    // frame 11600：E98=0x23AFB8 E9C=0x301000 E90=0，928=2；11650：E90=1 E94=25 E96=2
    r.W16(addr::kDemoScriptFlag, 0);
    r.W32(addr::kDemoScriptPtr, 0x0023AFB8u);
    r.W32(addr::kDemoRecordPtr, 0x00301000u);
    r.W16(addr::kAttractIndex, 2);
    d = ReadDemo(r.data());
    CHECK(d.script_flag == 0);
    CHECK(d.script_ptr == 0x0023AFB8u);
    CHECK(d.record_ptr == 0x00301000u);
    CHECK(ReadSystem(r.data()).attract_index == 2);
    r.W16(addr::kDemoScriptFlag, 1);
    r.W16(addr::kDemoRemaining, 25);
    r.W16(addr::kDemoScriptOffset, 2);
    d = ReadDemo(r.data());
    CHECK(d.script_flag == 1 && d.remaining == 25 && d.script_offset == 2);

    DemoState z = ReadDemo(nullptr);
    CHECK(z.script_flag == 0 && z.input_bits == 0 && z.remaining == 0 &&
          z.script_offset == 0 && z.script_ptr == 0 && z.record_ptr == 0);
}

// ---------------------------------------------------------------------------
// 9. 高分表（默认值 new/old、姓名 pending 标记、属性矩阵）
// ---------------------------------------------------------------------------
void TestHighScores() {
    {
        TestRam r;
        WriteHighScoreTable(r, tables::kHighScoreDefaultsNew);
        const HighScoreTable t = ReadHighScores(r.data());
        for (int i = 0; i < addr::kHighScoreCount; ++i) {
            CHECK(t.score[i] == tables::kHighScoreDefaultsNew.score[i]);
            CHECK(!t.name_pending[i]);
            for (int j = 0; j < addr::kHighScoreNameLongs; ++j) {
                CHECK(t.name[i][j] == tables::kHighScoreDefaultsNew.name[i][j]);
            }
            for (int row = 0; row < addr::kHighScoreAttrRows; ++row) {
                CHECK(t.attr[row][i] == tables::kHighScoreDefaultsNew.attr[row][i]);
            }
        }
        CHECK(t.score[0] == 0x01182223u);
        CHECK(t.score[1] == 0x00846001u);
        CHECK(t.score[2] == 0x00816579u);
        CHECK(t.score[3] == 0x00775305u);
        CHECK(t.score[4] == 0x00699653u);
        CHECK(t.name[0][0] == 0x38 && t.name[0][1] == 0x48 && t.name[0][2] == 0x0C);
        CHECK(t.name[4][0] == 0x28 && t.name[4][1] == 0x30 && t.name[4][2] == 0x4C);
        CHECK(t.attr[1][0] == 3 && t.attr[1][4] == 1);
        CHECK(t.attr[2][0] == 0 && t.attr[2][1] == 6);
        CHECK(t.attr[3][0] == 6 && t.attr[3][1] == 4);
        CHECK(t.attr[4][0] == 0x719 && t.attr[4][4] == 0x720);
        CHECK(t.attr[5][0] == 4 && t.attr[5][3] == 0);
        CHECK(t.attr[6][0] == 0 && t.attr[6][4] == 0);
        CHECK(ScoreDisplay(t.score[0]) == 11822230u);
    }
    {
        TestRam r;
        WriteHighScoreTable(r, tables::kHighScoreDefaultsOld);
        const HighScoreTable t = ReadHighScores(r.data());
        CHECK(t.score[0] == 0x00729671u);
        CHECK(t.score[1] == 0x00728094u);
        CHECK(t.score[2] == 0x00719354u);
        CHECK(t.score[3] == 0x00704468u);
        CHECK(t.score[4] == 0x00694352u);
        CHECK(t.name[0][0] == 0x60 && t.name[0][1] == 0x0C && t.name[0][2] == 0x5C);
        CHECK(t.name[2][0] == 0x34 && t.name[2][1] == 0x00 && t.name[2][2] == 0x20);
        CHECK(t.name[4][0] == 0x1C && t.name[4][1] == 0x00 && t.name[4][2] == 0x4C);
        CHECK(t.attr[1][0] == 3 && t.attr[1][4] == 1);
        CHECK(t.attr[2][2] == 4 && t.attr[2][4] == 2);
        CHECK(t.attr[3][0] == 4 && t.attr[3][3] == 4);
        CHECK(t.attr[4][0] == 0x57 && t.attr[4][4] == 0x38);
        CHECK(t.attr[5][0] == 4 && t.attr[5][2] == 7);
        CHECK(t.attr[6][0] == 0 && t.attr[6][4] == 0);
        for (int i = 0; i < addr::kHighScoreCount; ++i) CHECK(!t.name_pending[i]);
    }
    {
        // hs2 插入样例：名次 1 姓名首 long 为 0xFF（等待输入），属性 A3=2、A4=0x29
        TestRam r;
        const uint32_t scores[5] = {0x01182223u, 0x01006400u, 0x00846001u, 0x00816579u, 0x00775305u};
        for (int i = 0; i < 5; ++i) r.W32(addr::kHighScores + static_cast<uint32_t>(i) * 4u, scores[i]);
        // 名次 0 姓名（非 pending）
        r.W32(addr::kHighScoreNames + 0u, 0x00000038u);
        r.W32(addr::kHighScoreNames + 4u, 0x00000048u);
        r.W32(addr::kHighScoreNames + 8u, 0x0000000Cu);
        // 名次 1 姓名：000000ff 00000058 00000048
        r.W32(addr::kHighScoreNames + 12u, 0x000000FFu);
        r.W32(addr::kHighScoreNames + 16u, 0x00000058u);
        r.W32(addr::kHighScoreNames + 20u, 0x00000048u);
        // 名次 1 属性（A0..A6）：0, 0, 0, 2, 0x29, 0, 0
        const uint16_t attr1[7] = {0, 0, 0, 2, 0x29, 0, 0};
        for (int row = 0; row < 7; ++row) {
            r.W16(addr::kHighScoreAttrs +
                      static_cast<uint32_t>(row * addr::kHighScoreAttrStride + 1 * 2),
                  attr1[row]);
        }
        const HighScoreTable t = ReadHighScores(r.data());
        for (int i = 0; i < 5; ++i) CHECK(t.score[i] == scores[i]);
        CHECK(!t.name_pending[0]);
        CHECK(t.name_pending[1]);
        CHECK(!t.name_pending[2] && !t.name_pending[3] && !t.name_pending[4]);
        CHECK(t.name[1][0] == 0xFF && t.name[1][1] == 0x58 && t.name[1][2] == 0x48);
        CHECK(t.name[0][0] == 0x38 && t.name[0][1] == 0x48 && t.name[0][2] == 0x0C);
        for (int row = 0; row < 7; ++row) CHECK(t.attr[row][1] == attr1[row]);
        CHECK(t.attr[3][1] == 2);
        CHECK(t.attr[4][1] == 0x29);
        CHECK(ReadBe16(r.data(), 0x8038B8u) == t.attr[6][4]); // 表尾最后一 word 位于 0x8038B8
        // 0x8038BA 已越出高分表，不属于任何属性
        r.W16(addr::kHighScoreEnd, 0xFFFFu);
        CHECK(ReadHighScores(r.data()).attr[6][4] == t.attr[6][4]);
    }
    {
        const HighScoreTable z = ReadHighScores(nullptr);
        for (int i = 0; i < 5; ++i) {
            CHECK(z.score[i] == 0u);
            CHECK(!z.name_pending[i]);
            for (int j = 0; j < 3; ++j) CHECK(z.name[i][j] == 0);
            for (int row = 0; row < 7; ++row) CHECK(z.attr[row][i] == 0);
        }
    }
}

// ---------------------------------------------------------------------------
// 10. Extend 阈值与表
// ---------------------------------------------------------------------------
void TestExtend() {
    {
        TestRam r;
        r.W32(addr::kExtendThreshold1, 0x02000000u);
        r.W16(addr::kExtendTableOffset, 4);
        const ExtendState e = ReadExtend(r.data());
        CHECK(e.next_threshold == 0x02000000u);
        CHECK(e.table_offset == 4);
        CHECK(BcdToUint(e.next_threshold) == 2000000u);
        CHECK(ScoreDisplay(e.next_threshold) == 20000000u);

        // 跨过 1ST 后变成 2ND（new 默认 0x05000000）
        r.W32(addr::kExtendThreshold1, 0x05000000u);
        CHECK(ReadExtend(r.data()).next_threshold == 0x05000000u);
        CHECK(ScoreDisplay(ReadExtend(r.data()).next_threshold) == 50000000u);
    }
    {
        TestRam r;
        r.W32(addr::kExtendThreshold1, 0x01000000u);
        r.W16(addr::kExtendTableOffset, 0);
        ExtendState e = ReadExtend(r.data());
        CHECK(e.next_threshold == 0x01000000u);
        CHECK(e.table_offset == 0);
        CHECK(ScoreDisplay(e.next_threshold) == 10000000u);
        r.W32(addr::kExtendThreshold1, 0x03000000u);
        e = ReadExtend(r.data());
        CHECK(e.next_threshold == 0x03000000u);
        CHECK(ScoreDisplay(e.next_threshold) == 30000000u);
    }
    {
        // 表内容与两版差异（system.verify C7）
        CHECK(tables::kExtendInitNew[0] == 0x02000000u);
        CHECK(tables::kExtendInitNew[1] == 0x06000000u);
        CHECK(tables::kExtendInitNew[2] == 0x00700000u);
        CHECK(tables::kExtendInitNew[3] == 0xFFFFFFFFu);
        CHECK(tables::kExtendStepNew[0] == 0x03000000u);
        CHECK(tables::kExtendStepNew[1] == 0x06000000u);
        CHECK(tables::kExtendStepNew[2] == 0x01100000u);
        CHECK(tables::kExtendStepNew[3] == 0xFFFFFFFFu);
        CHECK(tables::kExtendInitOld[0] == 0x01000000u);
        CHECK(tables::kExtendInitOld[1] == 0x05000000u);
        CHECK(tables::kExtendInitOld[2] == 0x00500000u);
        CHECK(tables::kExtendInitOld[3] == 0xFFFFFFFFu);
        CHECK(tables::kExtendStepOld[0] == 0x02000000u);
        CHECK(tables::kExtendStepOld[1] == 0x05000000u);
        CHECK(tables::kExtendStepOld[2] == 0x01500000u);
        CHECK(tables::kExtendStepOld[3] == 0xFFFFFFFFu);

        uint32_t first = 0;
        uint32_t second = 0;
        // New 档 0：显示分 20,000,000 / 50,000,000（BCD 0x02000000 = 2,000,000，显示 = ×10）
        CHECK(ExtendThresholds(Version::New, 0, &first, &second));
        CHECK(first == 0x02000000u && second == 0x05000000u);
        CHECK(ScoreDisplay(first) == 20000000u && ScoreDisplay(second) == 50000000u);
        // New 档 1：显示分 60,000,000 / 120,000,000
        CHECK(ExtendThresholds(Version::New, 1, &first, &second));
        CHECK(first == 0x06000000u && second == 0x0C000000u);
        CHECK(ScoreDisplay(first) == 60000000u && ScoreDisplay(second) == 120000000u);
        // New 档 2（仅静态表）：显示分 7,000,000 / 18,000,000
        CHECK(ExtendThresholds(Version::New, 2, &first, &second));
        CHECK(first == 0x00700000u && second == 0x01800000u);
        CHECK(ScoreDisplay(first) == 7000000u && ScoreDisplay(second) == 18000000u);
        // New 档 3：哨兵
        CHECK(ExtendThresholds(Version::New, 3, &first, &second));
        CHECK(first == 0xFFFFFFFFu && second == 0xFFFFFFFFu);
        // Old 档 0：显示分 10,000,000 / 30,000,000
        CHECK(ExtendThresholds(Version::Old, 0, &first, &second));
        CHECK(first == 0x01000000u && second == 0x03000000u);
        CHECK(ScoreDisplay(first) == 10000000u && ScoreDisplay(second) == 30000000u);
        // Old 档 1：显示分 50,000,000 / 100,000,000
        CHECK(ExtendThresholds(Version::Old, 1, &first, &second));
        CHECK(first == 0x05000000u && second == 0x0A000000u);
        CHECK(ScoreDisplay(first) == 50000000u && ScoreDisplay(second) == 100000000u);
        // Old 档 2（仅静态表）：0x00500000 + 0x01500000 = 0x01A00000（含 nibble A）；
        // 按 nibble 累加得 2,000,000 = 500,000 + 1,500,000，显示分 5,000,000 / 20,000,000
        CHECK(ExtendThresholds(Version::Old, 2, &first, &second));
        CHECK(first == 0x00500000u && second == 0x01A00000u);
        CHECK(BcdToUint(first) == 500000u && BcdToUint(second) == 2000000u);
        CHECK(ScoreDisplay(first) == 5000000u && ScoreDisplay(second) == 20000000u);
        CHECK(ExtendThresholds(Version::Old, 3, &first, &second));
        CHECK(first == 0xFFFFFFFFu && second == 0xFFFFFFFFu);

        // setting > 3：返回 false，输出不被改写
        first = 0x11111111u;
        second = 0x22222222u;
        CHECK(!ExtendThresholds(Version::New, 4, &first, &second));
        CHECK(first == 0x11111111u && second == 0x22222222u);
        CHECK(!ExtendThresholds(Version::Old, 255, &first, &second));
        CHECK(first == 0x11111111u && second == 0x22222222u);
        // 空输出指针安全
        CHECK(ExtendThresholds(Version::New, 0, nullptr, nullptr));
        CHECK(ExtendThresholds(Version::Old, 0, nullptr, &second));
        CHECK(second == 0x03000000u);
    }
    {
        const ExtendState z = ReadExtend(nullptr);
        CHECK(z.next_threshold == 0u && z.table_offset == 0);
    }
}

// ---------------------------------------------------------------------------
// 11. 续关状态机（gap2.verify C1..C15：5250 / 5252 / 5253 / 复活 6600 / OFF 路径）
// ---------------------------------------------------------------------------
void TestContinue() {
    {
        // frame 5250：倒计时任务 0x800D，state 1，active 1，seconds 6，frames 0x16，overlay 3，显示秒 6
        TestRam r;
        r.W16(addr::kContinueAccepted, 0);
        r.W16(addr::kAliveWord, 0xFFFF);
        r.W16(addr::kContinueRequest, 1);
        r.W16(addr::kTaskMode1, 0);
        r.W32(addr::kContinueShipsPtr1, 0x008130BEu);
        r.W32(addr::kContinueShipsPtr2, 0x008130C0u);
        r.W16(addr::kContinueWord10E, 2);
        r.W16(addr::kContinueOverlay1, 3);
        r.W8(addr::kContinueSeconds1, 6);
        r.W16(addr::kContinueTask + addr::kTaskOffKind, 0x800D);
        r.W8(addr::kContinueTask + addr::kTaskOffState, 1);
        r.W8(addr::kContinueTask + addr::kTaskOffActive, 1);
        r.W8(addr::kContinueTask + addr::kTaskOffSeconds, 6);
        r.W8(addr::kContinueTask + addr::kTaskOffFrames, 0x16);
        r.W16(addr::kContinueTask + addr::kTaskOffWord14, 1); // 5250 实测 word_14=1（5253 复用后=4）

        const ContinueState c = ReadContinue(r.data());
        CHECK(c.accepted == 0);
        CHECK(c.alive_word == 0xFFFF);
        CHECK(c.request == 1);
        CHECK(c.task_mode_p1 == 0);
        CHECK(c.task_mode_p2 == 0);
        CHECK(c.ships_ptr_p1 == 0x008130BEu);
        CHECK(c.ships_ptr_p2 == 0x008130C0u);
        CHECK(c.word_10e == 2);
        CHECK(c.seconds_display_p1 == 6);
        CHECK(c.overlay_p1 == 3);
        CHECK(c.task.kind == 0x800D);
        CHECK(c.task.state == 1);
        CHECK(c.task.active == 1);
        CHECK(c.task.seconds == 6);
        CHECK(c.task.frames == 0x16);
        CHECK(c.task.word_14 == 1);
        CHECK(ContinueCanAccept(r.data()));

        // 5251：P1 任务 mode 记录瞬态 7，credits 被扣到 0，frames 0x15
        r.W16(addr::kTaskMode1, 7);
        r.W8(addr::kCredits, 0);
        r.W8(addr::kContinueTask + addr::kTaskOffFrames, 0x15);
        CHECK(ReadContinue(r.data()).task_mode_p1 == 7);
        CHECK(ReadContinue(r.data()).task.frames == 0x15);
        CHECK(ContinueCanAccept(r.data()));
        r.W16(addr::kTaskMode1, 0);

        // 5252：accepted=1，state 2，seconds 重装 9，frames 重装 0x3C，overlay 4，显示秒仍 6
        r.W16(addr::kContinueAccepted, 1);
        r.W8(addr::kContinueTask + addr::kTaskOffState, 2);
        r.W8(addr::kContinueTask + addr::kTaskOffSeconds, 9);
        r.W8(addr::kContinueTask + addr::kTaskOffFrames, 0x3C);
        r.W16(addr::kContinueOverlay1, 4);
        const ContinueState c2 = ReadContinue(r.data());
        CHECK(c2.accepted == 1);
        CHECK(c2.task.state == 2);
        CHECK(c2.task.seconds == 9);
        CHECK(c2.task.frames == 0x3C);
        CHECK(c2.overlay_p1 == 4);
        CHECK(c2.seconds_display_p1 == 6);
        CHECK(!ContinueCanAccept(r.data()));

        // 5253：任务变为 0x800B，word_14=4，state 1，active 0，overlay 0
        r.W16(addr::kContinueTask + addr::kTaskOffKind, 0x800B);
        r.W16(addr::kContinueTask + addr::kTaskOffWord14, 4);
        r.W8(addr::kContinueTask + addr::kTaskOffState, 1);
        r.W8(addr::kContinueTask + addr::kTaskOffActive, 0);
        r.W16(addr::kContinueOverlay1, 0);
        const ContinueState c3 = ReadContinue(r.data());
        CHECK(c3.task.kind == 0x800B);
        CHECK(c3.task.word_14 == 4);
        CHECK(c3.task.state == 1);
        CHECK(c3.task.active == 0);
        CHECK(c3.overlay_p1 == 0);
    }
    {
        // 复活后 frame 6600（r17b_6600）：accepted 0，alive 0，request 0，残机 2，bombs 3，continued 1，score 0x10
        TestRam r;
        r.W16(addr::kContinueAccepted, 0);
        r.W16(addr::kAliveWord, 0);
        r.W16(addr::kContinueRequest, 0);
        r.W16(addr::kShips1, 2);
        r.W8(addr::kShip1 + addr::kShipOffBombs, 3);
        r.W16(addr::kContinued1, 1);
        r.W32(addr::kScore1, 0x00000010u);
        const ContinueState c = ReadContinue(r.data());
        CHECK(c.accepted == 0 && c.alive_word == 0 && c.request == 0);
        CHECK(!ContinueCanAccept(r.data())); // alive != 0xFFFF
        const PlayerState p1 = ReadPlayer(r.data(), Player::kP1);
        CHECK(p1.ships == 2);
        CHECK(p1.ship.bombs == 3);
        CHECK(p1.continued == 1);
        CHECK(p1.score == 0x00000010u);
        CHECK(BcdToUint(p1.score) == 10u);
        // alive_word 只有 0xFFFF 才让判据成立
        r.W16(addr::kAliveWord, 1);
        r.W16(addr::kContinueAccepted, 0);
        CHECK(!ContinueCanAccept(r.data()));
        r.W16(addr::kAliveWord, 0xFFFF);
        CHECK(ContinueCanAccept(r.data()));
        r.W16(addr::kContinueAccepted, 1);
        CHECK(!ContinueCanAccept(r.data()));
    }
    {
        // 续关 OFF 路径：5250 mode 0 credits 1 ships 0xFFFF 显示秒 9；5300 mode 9 credits 0 task 0x8004 01 01
        TestRam r;
        r.W16(addr::kMode, 0x0000);
        r.W8(addr::kCredits, 1);
        r.W16(addr::kShips1, 0xFFFF);
        r.W8(addr::kContinueSeconds1, 9);
        CHECK(ReadSystem(r.data()).mode == MainMode::kAttract);
        CHECK(ReadSystem(r.data()).credits == 1);
        CHECK(ReadPlayer(r.data(), Player::kP1).ships == 0xFFFF);
        CHECK(ReadContinue(r.data()).seconds_display_p1 == 9);
        CHECK(!ReadPlayer(r.data(), Player::kP1).ship.in_flight);

        r.W16(addr::kMode, 0x0009);
        r.W8(addr::kCredits, 0);
        r.W16(addr::kContinueTask + addr::kTaskOffKind, 0x8004);
        r.W8(addr::kContinueTask + addr::kTaskOffState, 1);
        r.W8(addr::kContinueTask + addr::kTaskOffActive, 1);
        const ContinueState c = ReadContinue(r.data());
        CHECK(ReadSystem(r.data()).mode == MainMode::kShipSelect);
        CHECK(c.task.kind == 0x8004 && c.task.state == 1 && c.task.active == 1);
        CHECK(ReadBe16(r.data(), addr::kAliveWord) == 0);
        CHECK(!ContinueCanAccept(r.data())); // alive 字为 0（未写）→ 判据不成立
    }
    {
        // 判据的两个条件必须同时成立：accepted == 0 且 alive == 0xFFFF
        TestRam r;
        CHECK(ReadBe16(r.data(), addr::kAliveWord) == 0);
        CHECK(!ContinueCanAccept(r.data()));
        r.W16(addr::kAliveWord, 0xFFFF);
        CHECK(ContinueCanAccept(r.data()));
        r.W16(addr::kContinueAccepted, 2);
        CHECK(!ContinueCanAccept(r.data()));
        r.W16(addr::kContinueAccepted, 0);
        r.W16(addr::kAliveWord, 0xFFFE);
        CHECK(!ContinueCanAccept(r.data()));
    }
    {
        const ContinueState z = ReadContinue(nullptr);
        CHECK(z.accepted == 0 && z.alive_word == 0 && z.request == 0 && z.task_mode_p1 == 0);
        CHECK(z.ships_ptr_p1 == 0 && z.ships_ptr_p2 == 0 && z.word_10e == 0);
        CHECK(z.seconds_display_p1 == 0 && z.overlay_p1 == 0 && z.task.kind == 0);
        CHECK(!ContinueCanAccept(nullptr));
    }
}

// ---------------------------------------------------------------------------
// 12. 得分 / 连击 / 一局计数 / 蜜蜂状态
// ---------------------------------------------------------------------------
void TestScoresAndBees() {
    TestRam r;
    r.W32(addr::kScore1, 0x00014342u);
    r.W32(addr::kScore2, 0x00012340u);
    r.W32(addr::kScoreBest, 0x00014342u);
    r.W16(addr::kChain1, 0x0007);
    r.W16(addr::kChain2, 0x0012);
    r.W16(addr::kChainBest1, 0x0123);
    r.W16(addr::kChainBest2, 0x0045);
    r.W16(addr::kChainGauge1, 0x38);
    r.W16(addr::kShipsLost1, 1);
    r.W16(addr::kShipsLost2, 2);
    r.W16(addr::kBombsUsed1, 0x63);
    r.W16(addr::kBombsUsed2, 0x0A);
    r.W16(addr::kContinued1, 9);
    r.W16(addr::kContinued2, 3);
    const ScoreState s = ReadScores(r.data());
    CHECK(s.score[0] == 0x00014342u);
    CHECK(s.score[1] == 0x00012340u);
    CHECK(s.score_best == 0x00014342u);
    CHECK(s.chain[0] == 7);
    CHECK(s.chain[1] == 0x12);
    CHECK(s.chain_best[0] == 0x0123);
    CHECK(s.chain_best[1] == 0x0045);
    CHECK(s.chain_gauge_p1 == 0x38);
    CHECK(s.ships_lost[0] == 1 && s.ships_lost[1] == 2);
    CHECK(s.bombs_used[0] == 0x63 && s.bombs_used[1] == 0x0A);
    CHECK(s.continued[0] == 9 && s.continued[1] == 3);
    CHECK(BcdToUint(s.score[0]) == 14342u);
    CHECK(BcdToUint(s.score[1]) == 12340u);
    CHECK(BcdToUint(s.chain_best[0]) == 123u);

    // ReadPlayer 暴露的得分/连击字段与 ScoreState 同源
    PlayerState p1 = ReadPlayer(r.data(), Player::kP1);
    CHECK(p1.score == 0x00014342u);
    CHECK(p1.score_display == 143420u);
    CHECK(p1.chain == 7);
    CHECK(p1.chain_best == 0x0123);
    CHECK(p1.ships_lost == 1);
    CHECK(p1.continued == 9);
    PlayerState p2 = ReadPlayer(r.data(), Player::kP2);
    CHECK(p2.score == 0x00012340u);
    CHECK(p2.score_display == 123400u);
    CHECK(p2.chain == 0x12);
    CHECK(p2.chain_best == 0x0045);
    CHECK(p2.ships_lost == 2);
    CHECK(p2.continued == 3);

    // 蜜蜂全局（gap4.verify：collected/stages/reward_a/reward_b/active_drops）
    r.W16(addr::kBees, 4);
    r.W16(addr::kBeeStages, 4);
    r.W16(addr::kBeeRewardA1, 1);
    r.W16(addr::kBeeRewardB1, 0);
    r.W16(addr::kBeeActiveDrops, 12);
    const BeesState b = ReadBees(r.data());
    CHECK(b.collected == 4);
    CHECK(b.stages == 4);
    CHECK(b.reward_a_p1 == 1);
    CHECK(b.reward_b_p1 == 0);
    CHECK(b.active_drops == 12);

    // 计数上限/异常值原样读出
    r.W16(addr::kBees, 0x3E7);
    r.W16(addr::kBeeRewardA1, 0x3E7);
    r.W16(addr::kBeeRewardB1, 0x3E7);
    r.W16(addr::kBeeStages, 12);
    r.W16(addr::kBeeActiveDrops, 80);
    const BeesState b2 = ReadBees(r.data());
    CHECK(b2.collected == 0x3E7);
    CHECK(b2.reward_a_p1 == 0x3E7);
    CHECK(b2.reward_b_p1 == 0x3E7);
    CHECK(b2.stages == 12);
    CHECK(b2.active_drops == 80);
    CHECK(addr::kBeeRewardCap == 0x3E7);
    CHECK(addr::kBeeLoop2Gate == 12);

    const ScoreState zs = ReadScores(nullptr);
    CHECK(zs.score[0] == 0 && zs.score[1] == 0 && zs.score_best == 0);
    CHECK(zs.chain[0] == 0 && zs.chain_best[0] == 0 && zs.chain_gauge_p1 == 0);
    CHECK(zs.ships_lost[0] == 0 && zs.bombs_used[0] == 0 && zs.continued[0] == 0);
    const BeesState zb = ReadBees(nullptr);
    CHECK(zb.collected == 0 && zb.stages == 0 && zb.reward_a_p1 == 0 &&
          zb.reward_b_p1 == 0 && zb.active_drops == 0);
}

// ---------------------------------------------------------------------------
// 13. 自机：new P1（vn4000）与自机框命中边界（gap3.verify C4）
// ---------------------------------------------------------------------------
void TestPlayerNewP1() {
    TestRam r;
    WriteShip(r, Player::kP1, 0x8000, 0x1179, 0x14C0, 0x0080, 0x0100, 0x0080, 0x0080,
              3, 3, 0x32, 0, 2);
    r.W8(addr::kShip1 + addr::kShipOffLaserOn, 1); // 0x810425：laser 按住
    r.W8(addr::kShip2 + addr::kShipOffLaserOn, 1); // 0x810487 raw = 1：P2 镜像未 verified，不应暴露
    r.W16(addr::kAttack1, 0xF007);
    r.W16(addr::kAttack1 + addr::kAttackOffShipX, 0x1179);
    r.W16(addr::kAttack1 + addr::kAttackOffShipY, 0x14C0);
    r.W16(addr::kHyperGauge1, 0x34);
    r.W16(addr::kShips1, 2);
    r.W16(addr::kShips2, 0xFFFF);
    r.W16(addr::kSelectShip1, 0);
    r.W16(addr::kSelectShot1, 2);
    r.W16(addr::kSelectShip2, 0x00FF);
    r.W16(addr::kSelectShot2, 0x00FF);
    r.W16(addr::kSelectIndex1, 0x0000);
    r.W16(addr::kSelectIndex2, 0xFFFF);

    const PlayerState p = ReadPlayer(r.data(), Player::kP1);
    CHECK(p.ship.flags == 0x8000);
    CHECK(p.ship.in_flight);
    CHECK(p.ship.x == 0x1179);
    CHECK(p.ship.y == 0x14C0);
    CHECK(p.ship.box_right == 0x0080);
    CHECK(p.ship.box_left == 0x0100);
    CHECK(p.ship.box_down == 0x0080);
    CHECK(p.ship.box_up == 0x0080);
    CHECK(p.ship.bombs == 3);
    CHECK(p.ship.bomb_stock == 3);
    CHECK(p.ship.safe_frames == 0x32);
    CHECK(p.ship.laser_on == 1);
    CHECK(p.ship.ship_select_raw == 0);
    CHECK(p.ship.shot_select_raw == 2);
    CHECK(p.attack.word0 == 0xF007);
    CHECK(p.attack.ship_x == 0x1179);
    CHECK(p.attack.ship_y == 0x14C0);
    CHECK(p.hyper.gauge == 0x34);
    CHECK(p.hyper.active == 0);
    CHECK(p.hyper.timer == 0);
    CHECK(p.hyper.rank == 0);
    CHECK(p.hyper.level == 0);
    CHECK(p.hyper.on == 0);
    CHECK(p.hyper.stock == 0);
    CHECK(p.ships == 2);
    CHECK(p.ships_lost == 0);
    CHECK(p.continued == 0);
    CHECK(p.select_ship == 0);
    CHECK(p.select_shot == 2);
    CHECK(p.select_ship_index == 0);
    CHECK(p.select_shot_index == 0);
    CHECK(p.score == 0);
    CHECK(p.score_display == 0);
    CHECK(p.chain == 0);
    CHECK(p.chain_best == 0);

    // 自机判定框：new 闭区间 [x-0x100, x+0x80] = [0x1079, 0x11F9]
    CHECK(ShipBoxLeft(p.ship) == 0x1079);
    CHECK(ShipBoxRight(p.ship) == 0x11F9);
    CHECK(ShipBoxTop(p.ship) == 0x1440);   // y - up
    CHECK(ShipBoxBottom(p.ship) == 0x1540); // y + down
    CHECK(ShipBoxContainsX(p.ship, 0x1079));
    CHECK(!ShipBoxContainsX(p.ship, 0x1078));
    CHECK(ShipBoxContainsX(p.ship, 0x11F9));
    CHECK(!ShipBoxContainsX(p.ship, 0x11FA));
    CHECK(ShipBoxContainsX(p.ship, 0x1179));

    // P2：laser_on 恒 0（0x810487 未 verified）；1P 缺席标记原样读出
    const PlayerState p2 = ReadPlayer(r.data(), Player::kP2);
    CHECK(p2.ship.laser_on == 0);
    CHECK(p2.ships == 0xFFFF);
    CHECK(p2.select_ship == 0x00FF);
    CHECK(p2.select_shot == 0x00FF);
    CHECK(p2.select_ship_index == 0xFF);
    CHECK(p2.select_shot_index == 0xFF);
    CHECK(addr::kSelectAbsent == 0x00FF);
    CHECK(addr::kSelectIndexAbsent == 0xFFFF);

    // laser 未按住时 P1 laser_on = 0
    r.W8(addr::kShip1 + addr::kShipOffLaserOn, 0);
    CHECK(ReadPlayer(r.data(), Player::kP1).ship.laser_on == 0);
    // flags 0x0500（死亡瞬态，bit15 清）：in_flight 为 false；0x9000 仍带 bit15 → true；0x8001（hyper 中）→ true
    r.W16(addr::kShip1 + addr::kShipOffFlags, 0x0500);
    CHECK(!ReadPlayer(r.data(), Player::kP1).ship.in_flight);
    r.W16(addr::kShip1 + addr::kShipOffFlags, 0x9000);
    CHECK(ReadPlayer(r.data(), Player::kP1).ship.in_flight);
    r.W16(addr::kShip1 + addr::kShipOffFlags, 0x8001);
    CHECK(ReadPlayer(r.data(), Player::kP1).ship.in_flight);
}

// ---------------------------------------------------------------------------
// 14. 自机：new 换机（alt4000）与 old P1（vo4000）
// ---------------------------------------------------------------------------
void TestPlayerAltAndOld() {
    {
        // new alt4000（选机 Right）：x=0x1179 y=0x14C0；框 0x0100/0x0080/0x0080/0x0080；safe 0x96；
        // 选机 raw 2/2；索引 0x0100（机种 1、弹种 0）；attack word0 0x8003，+0x22 = 0x1179
        TestRam r;
        WriteShip(r, Player::kP1, 0x8000, 0x1179, 0x14C0, 0x0100, 0x0080, 0x0080, 0x0080,
                  3, 3, 0x96, 2, 2);
        r.W16(addr::kSelectShip1, 2);
        r.W16(addr::kSelectShot1, 2);
        r.W16(addr::kSelectIndex1, 0x0100);
        r.W16(addr::kAttack1, 0x8003);
        r.W16(addr::kAttack1 + addr::kAttackOffShipX, 0x1179);
        r.W16(addr::kShips1, 2);
        const PlayerState p = ReadPlayer(r.data(), Player::kP1);
        CHECK(p.ship.x == 0x1179);
        CHECK(p.ship.y == 0x14C0);
        CHECK(p.ship.box_right == 0x0100);
        CHECK(p.ship.box_left == 0x0080);
        CHECK(p.ship.box_down == 0x0080);
        CHECK(p.ship.box_up == 0x0080);
        CHECK(p.ship.safe_frames == 0x96);
        CHECK(p.ship.ship_select_raw == 2);
        CHECK(p.ship.shot_select_raw == 2);
        CHECK(p.select_ship == 2);
        CHECK(p.select_shot == 2);
        CHECK(p.select_ship_index == 1);
        CHECK(p.select_shot_index == 0);
        CHECK(p.attack.word0 == 0x8003);
        CHECK(p.attack.ship_x == 0x1179);
        // 换机后的判定框：闭区间 [x - 0x80, x + 0x100] = [0x10F9, 0x1279]
        CHECK(ShipBoxLeft(p.ship) == 0x10F9);
        CHECK(ShipBoxRight(p.ship) == 0x1279);
        CHECK(ShipBoxContainsX(p.ship, 0x10F9));
        CHECK(!ShipBoxContainsX(p.ship, 0x10F8));
        CHECK(ShipBoxContainsX(p.ship, 0x1279));
        CHECK(!ShipBoxContainsX(p.ship, 0x127A));
    }
    {
        // old P1 vo4000：框 0x0100/0x00C0/0x00C0/0x00C0；hyper 槽 0x1A；判定框 [0x10B9, 0x1279]
        TestRam r;
        WriteShip(r, Player::kP1, 0x8000, 0x1179, 0x14C0, 0x0100, 0x00C0, 0x00C0, 0x00C0,
                  3, 3, 0x32, 0, 2);
        r.W16(addr::kHyperGauge1, 0x1A);
        r.W16(addr::kShips1, 2);
        r.W16(addr::kAttack1, 0xF007);
        r.W16(addr::kAttack1 + addr::kAttackOffShipX, 0x1179);
        r.W16(addr::kAttack1 + addr::kAttackOffShipY, 0x14C0);
        const PlayerState p = ReadPlayer(r.data(), Player::kP1);
        CHECK(p.ship.x == 0x1179);
        CHECK(p.ship.y == 0x14C0);
        CHECK(p.ship.box_right == 0x0100);
        CHECK(p.ship.box_left == 0x00C0);
        CHECK(p.ship.box_down == 0x00C0);
        CHECK(p.ship.box_up == 0x00C0);
        CHECK(p.hyper.gauge == 0x1A);
        CHECK(ShipBoxLeft(p.ship) == 0x10B9);
        CHECK(ShipBoxRight(p.ship) == 0x1279);
        CHECK(ShipBoxTop(p.ship) == 0x1400);
        CHECK(ShipBoxBottom(p.ship) == 0x1580);
        CHECK(ShipBoxContainsX(p.ship, 0x10B9));
        CHECK(!ShipBoxContainsX(p.ship, 0x10B8));
        CHECK(ShipBoxContainsX(p.ship, 0x1279));
        CHECK(!ShipBoxContainsX(p.ship, 0x127A));
        CHECK(ShipBoxContainsX(p.ship, 0x1179));
    }
}

// ---------------------------------------------------------------------------
// 15. 2P 帧（two_new_5000）：P1/P2 字段、得分、选机索引与攻击记录
// ---------------------------------------------------------------------------
void TestPlayerTwoPlayer() {
    TestRam r;
    WriteShip(r, Player::kP1, 0x8000, 0x1000, 0x0E00, 0x0080, 0x0100, 0x0080, 0x0080,
              4, 4, 0x50, 0, 2);
    r.W16(addr::kAttack1, 0x8003);
    r.W16(addr::kAttack1 + addr::kAttackOffShipX, 0x1000);
    r.W16(addr::kAttack1 + addr::kAttackOffShipY, 0x0E00);
    WriteShip(r, Player::kP2, 0x8000, 0x1000, 0x2A00, 0x0100, 0x0080, 0x0080, 0x0080,
              2, 2, 0xC2, 2, 6);
    r.W8(addr::kShip2 + addr::kShipOffLaserOn, 1); // 0x810487 raw=1 → 不暴露
    r.W16(addr::kAttack2, 0xF007);
    r.W16(addr::kAttack2 + addr::kAttackOffShipX, 0x1000);
    r.W16(addr::kAttack2 + addr::kAttackOffShipY, 0x2A00);

    r.W16(addr::kSelectShip1, 0);
    r.W16(addr::kSelectShot1, 2);
    r.W16(addr::kSelectShip2, 2);
    r.W16(addr::kSelectShot2, 6);
    r.W16(addr::kSelectIndex1, 0x0000);
    r.W16(addr::kSelectIndex2, 0x0102);
    r.W16(addr::kShips1, 2);
    r.W16(addr::kShips2, 2);
    r.W16(addr::kShipsLost1, 1);
    r.W16(addr::kShipsLost2, 1);
    r.W32(addr::kScore1, 0x00001523u);
    r.W32(addr::kScore2, 0x00008413u);
    r.W32(addr::kScoreBest, 0x00008413u);
    r.W16(addr::kChain1, 0x0007);
    r.W16(addr::kChain2, 0x0000);

    const PlayerState p1 = ReadPlayer(r.data(), Player::kP1);
    CHECK(p1.ship.x == 0x1000);
    CHECK(p1.ship.y == 0x0E00);
    CHECK(p1.ship.bombs == 4);
    CHECK(p1.ship.bomb_stock == 4);
    CHECK(p1.ship.safe_frames == 0x50);
    CHECK(p1.ship.ship_select_raw == 0);
    CHECK(p1.ship.shot_select_raw == 2);
    CHECK(p1.attack.word0 == 0x8003);
    CHECK(p1.attack.ship_x == 0x1000);
    CHECK(p1.attack.ship_y == 0x0E00);
    CHECK(p1.select_ship == 0);
    CHECK(p1.select_shot == 2);
    CHECK(p1.select_ship_index == 0);
    CHECK(p1.select_shot_index == 0);
    CHECK(p1.ships == 2);
    CHECK(p1.ships_lost == 1);
    CHECK(p1.score == 0x00001523u);
    CHECK(p1.score_display == 15230u);
    CHECK(p1.chain == 7);
    CHECK(p1.ship.laser_on == 0);

    const PlayerState p2 = ReadPlayer(r.data(), Player::kP2);
    CHECK(p2.ship.x == 0x1000);
    CHECK(p2.ship.y == 0x2A00);
    CHECK(p2.ship.box_right == 0x0100);
    CHECK(p2.ship.box_left == 0x0080);
    CHECK(p2.ship.box_down == 0x0080);
    CHECK(p2.ship.box_up == 0x0080);
    CHECK(p2.ship.bombs == 2);
    CHECK(p2.ship.bomb_stock == 2);
    CHECK(p2.ship.safe_frames == 0xC2);
    CHECK(p2.ship.laser_on == 0); // 0x810487 未 verified，即使 raw=1 也报 0
    CHECK(p2.ship.ship_select_raw == 2);
    CHECK(p2.ship.shot_select_raw == 6);
    CHECK(p2.attack.word0 == 0xF007);
    CHECK(p2.attack.ship_x == 0x1000);
    CHECK(p2.attack.ship_y == 0x2A00);
    CHECK(p2.select_ship == 2);
    CHECK(p2.select_shot == 6);
    CHECK(p2.select_ship_index == 1);
    CHECK(p2.select_shot_index == 2);
    CHECK(p2.ships == 2);
    CHECK(p2.ships_lost == 1);
    CHECK(p2.score == 0x00008413u);
    CHECK(p2.score_display == 84130u);
    CHECK(p2.chain == 0);
    // 得分最高候选与 P2 得分相同（new 2P 5000）
    CHECK(ReadScores(r.data()).score_best == 0x00008413u);
    CHECK(ReadScores(r.data()).score[1] == 0x00008413u);
    CHECK(ShipBoxLeft(p2.ship) == 0x1000 - 0x80);
    CHECK(ShipBoxRight(p2.ship) == 0x1000 + 0x100);
    // P2 选机缺失标记（1P）字面值：0x00FF / 0xFFFF 单独在 TestPlayerNewP1 已测
}

// ---------------------------------------------------------------------------
// 16. Hyper（hn4510 的 P2 值、old 差异、P1 hyp2 4510）
// ---------------------------------------------------------------------------
void TestHyper() {
    {
        TestRam r;
        // hn4510：P2 hyper active 1，timer 0x951，rank 1，gauge 0xB2，level 1，on 1，stock 0；
        // P1 的 hyper 激活/计时/rank/level/on/stock 均为 0，只有自然积累的 gauge = 0x2C（不受 P2 影响）
        r.W16(addr::kHyperActive2, 1);
        r.W16(addr::kHyperTimer2, 0x951);
        r.W16(addr::kHyperRank2, 1);
        r.W16(addr::kHyperGauge2, 0xB2);
        r.W16(addr::kHyperLevel2, 1);
        r.W16(addr::kHyperOn2, 1);
        r.W16(addr::kHyperStock2, 0);
        r.W16(addr::kHyperGauge1, 0x2C);
        PlayerState p2 = ReadPlayer(r.data(), Player::kP2);
        CHECK(p2.hyper.active == 1);
        CHECK(p2.hyper.timer == 0x951);
        CHECK(p2.hyper.rank == 1);
        CHECK(p2.hyper.gauge == 0xB2);
        CHECK(p2.hyper.level == 1);
        CHECK(p2.hyper.on == 1);
        CHECK(p2.hyper.stock == 0);
        PlayerState p1 = ReadPlayer(r.data(), Player::kP1);
        CHECK(p1.hyper.active == 0 && p1.hyper.timer == 0 && p1.hyper.rank == 0);
        CHECK(p1.hyper.gauge == 0x2C);
        CHECK(p1.hyper.level == 0 && p1.hyper.on == 0 && p1.hyper.stock == 0);

        // old 2P（ho4510）：timer 0x94F，gauge 0x29E；P1 gauge 0x28C
        r.W16(addr::kHyperGauge1, 0x28C);
        r.W16(addr::kHyperTimer2, 0x94F);
        r.W16(addr::kHyperGauge2, 0x29E);
        p2 = ReadPlayer(r.data(), Player::kP2);
        CHECK(p2.hyper.timer == 0x94F);
        CHECK(p2.hyper.gauge == 0x29E);
        CHECK(p2.hyper.active == 1);
        CHECK(p2.hyper.rank == 1);
        CHECK(ReadPlayer(r.data(), Player::kP1).hyper.gauge == 0x28C);
    }
    {
        // P1 hyp2 4510：timer 0x951，rank 1，level 1，on 1，gauge 0x33F；P2 全 0
        TestRam r;
        r.W16(addr::kHyperActive1, 1);
        r.W16(addr::kHyperTimer1, 0x951);
        r.W16(addr::kHyperRank1, 1);
        r.W16(addr::kHyperGauge1, 0x33F);
        r.W16(addr::kHyperLevel1, 1);
        r.W16(addr::kHyperOn1, 1);
        r.W16(addr::kHyperStock1, 0);
        const PlayerState p1 = ReadPlayer(r.data(), Player::kP1);
        CHECK(p1.hyper.active == 1);
        CHECK(p1.hyper.timer == 0x951);
        CHECK(p1.hyper.rank == 1);
        CHECK(p1.hyper.gauge == 0x33F);
        CHECK(p1.hyper.level == 1);
        CHECK(p1.hyper.on == 1);
        CHECK(p1.hyper.stock == 0);
        const PlayerState p2 = ReadPlayer(r.data(), Player::kP2);
        CHECK(p2.hyper.active == 0 && p2.hyper.gauge == 0 && p2.hyper.timer == 0);
    }
    {
        // 常量核对
        CHECK(addr::kHyperGaugeFull == 0x95F);
        CHECK(addr::kHyperRankCapNew == 0x23);
        CHECK(addr::kHyperRankCapOld == 0x0F);
        CHECK(addr::kHyperStockMax == 5);
        // hyper 库存上限 5 与低字节同值（dump 中 word == 低字节）
        TestRam r;
        r.W16(addr::kHyperStock1, 5);
        r.W16(addr::kHyperLevel1, 1);
        r.W16(addr::kHyperOn1, 1);
        const PlayerState p1 = ReadPlayer(r.data(), Player::kP1);
        CHECK(p1.hyper.stock == 5);
        CHECK(ReadBe8(r.data(), addr::kHyperStock1 + 1u) == 5);
        CHECK(ReadBe8(r.data(), addr::kHyperLevel1 + 1u) == 1);
        CHECK(ReadBe8(r.data(), addr::kHyperOn1 + 1u) == 1);
    }
}

// ---------------------------------------------------------------------------
// 17. 自机弹槽（b3_4000 slot0、负威力、边界槽 35、P2 数组与过期槽）
// ---------------------------------------------------------------------------
void TestShots() {
    {
        // b3_4000 P1 slot0：w0=0x83CA x=0x226F y=0x16B9 +10=0x03C0 +12=0x0780 +14=0x0300 +16=0x0300 +18=0x001C
        TestRam r;
        const uint32_t s0 = addr::kShots1;
        r.W16(s0 + 0x00, 0x83CA);
        r.W16(s0 + 0x02, 0x226F);
        r.W16(s0 + 0x04, 0x16B9);
        r.W16(s0 + 0x10, 0x03C0);
        r.W16(s0 + 0x12, 0x0780);
        r.W16(s0 + 0x14, 0x0300);
        r.W16(s0 + 0x16, 0x0300);
        r.W16(s0 + 0x18, 0x001C);
        const ShotSlot s = ReadShotSlot(r.data(), Player::kP1, 0);
        CHECK(s.word0 == 0x83CA);
        CHECK(s.active);
        CHECK(s.x == 0x226F);
        CHECK(s.y == 0x16B9);
        CHECK(s.box_right == 0x03C0);
        CHECK(s.box_left_width == 0x0780);
        CHECK(s.box_down == 0x0300);
        CHECK(s.box_up_height == 0x0300);
        CHECK(s.power == 28);
        CHECK(ShotPowerUsable(s.power));
        CHECK(ShotBoxRight(s) == 0x262F);
        CHECK(ShotBoxLeft(s) == 0x1EAF);
        CHECK(ShotBoxBottom(s) == 0x19B9);
        CHECK(ShotBoxTop(s) == 0x13B9); // bottom - 2*0x300（伤害循环连减两次）

        // 负威力（0xFFC0 = -64）：ShotPowerUsable 为 false
        r.W16(addr::kShots1 + 0x30 + 0x18, 0xFFC0);
        r.W16(addr::kShots1 + 0x30 + 0x00, 0x8000);
        ShotSlot s1 = ReadShotSlot(r.data(), Player::kP1, 1);
        CHECK(s1.active);
        CHECK(s1.power == -64);
        CHECK(!ShotPowerUsable(s1.power));
        r.W16(addr::kShots1 + 0x30 + 0x18, 0xFFAC); // -84
        s1 = ReadShotSlot(r.data(), Player::kP1, 1);
        CHECK(s1.power == -84);
        CHECK(!ShotPowerUsable(s1.power));
        r.W16(addr::kShots1 + 0x30 + 0x18, 0x001E); // slot 2 常见 0x001E
        r.W16(addr::kShots1 + 2 * 0x30 + 0x18, 0x001E);
        CHECK(ReadShotSlot(r.data(), Player::kP1, 2).power == 30);
        CHECK(ShotPowerUsable(0)); // tst.w 0 → 非负，可用
    }
    {
        // 边界槽：P1 slot 35 基址 0x810C02；P2 slot 0 基址 0x810C32；P2 slot 35 基址 0x8112C2
        TestRam r;
        const uint32_t p1_last = addr::kShots1 + 35u * addr::kShotSize;
        CHECK(p1_last == 0x810C02u);
        CHECK(addr::kShots2 == 0x810C32u);
        CHECK(p1_last + addr::kShotSize == addr::kShots2);
        r.W16(p1_last + 0x00, 0x8000);
        r.W16(p1_last + 0x02, 0x1111);
        r.W16(p1_last + 0x04, 0x2222);
        r.W16(p1_last + 0x18, 0x001E);
        ShotSlot s = ReadShotSlot(r.data(), Player::kP1, 35);
        CHECK(s.active && s.x == 0x1111 && s.y == 0x2222 && s.power == 30);

        r.W16(addr::kShots2 + 0x00, 0x814A);
        r.W16(addr::kShots2 + 0x02, 0x0102);
        r.W16(addr::kShots2 + 0x04, 0x0304);
        r.W16(addr::kShots2 + 0x18, 0x0000);
        ShotSlot p2 = ReadShotSlot(r.data(), Player::kP2, 0);
        CHECK(p2.active); // 0x814A & 0x8000
        CHECK(p2.x == 0x0102);
        CHECK(p2.y == 0x0304);
        CHECK(p2.power == 0);
        CHECK(ShotPowerUsable(p2.power));
        // 写 P2 slot0 不影响 P1 slot0
        CHECK(ReadShotSlot(r.data(), Player::kP1, 0).x == 0);

        const uint32_t p2_last = addr::kShots2 + 35u * addr::kShotSize;
        CHECK(p2_last == 0x8112C2u);
        CHECK(p2_last + addr::kShotSize == addr::kLaserSegment1);
        r.W16(p2_last + 0x00, 0x8000);
        r.W16(p2_last + 0x02, 0x0BAD);
        ShotSlot s2 = ReadShotSlot(r.data(), Player::kP2, 35);
        CHECK(s2.active && s2.x == 0x0BAD);

        // 越界与空指针：零值
        const ShotSlot bad_lo = ReadShotSlot(r.data(), Player::kP1, -1);
        const ShotSlot bad_hi = ReadShotSlot(r.data(), Player::kP1, 36);
        const ShotSlot bad_null = ReadShotSlot(nullptr, Player::kP2, 0);
        CHECK(!bad_lo.active && bad_lo.word0 == 0);
        CHECK(!bad_hi.active && bad_hi.word0 == 0);
        CHECK(!bad_null.active && bad_null.word0 == 0 && bad_null.x == 0);
    }
    {
        // new2p_b40_5000：P2 slot0 过期数据（w0=0x0000，x=0x6DD2，y=0x08F0）→ 非活跃但坐标可读
        TestRam r;
        r.WBytes(addr::kShots2, {0x00, 0x00, 0x6D, 0xD2, 0x08, 0xF0});
        const ShotSlot s = ReadShotSlot(r.data(), Player::kP2, 0);
        CHECK(!s.active);
        CHECK(s.word0 == 0x0000);
        CHECK(s.x == 0x6DD2);
        CHECK(s.y == 0x08F0);
    }
}

// ---------------------------------------------------------------------------
// 18. 敌弹（new4000 slot0、命中/跳过位、空槽清理、边界槽 209、moreBullets 链）
// ---------------------------------------------------------------------------
void TestBullets() {
    {
        // new4000 slot0：word0=0x800D x=0x0AE9 y=0x1B5F（byte0=0x80：不满足 &0x51，可被测试；未命中）
        TestRam r;
        const uint32_t b0 = addr::kBulletPool;
        r.W16(b0 + 0x00, 0x800D);
        r.W16(b0 + 0x02, 0x0AE9);
        r.W16(b0 + 0x04, 0x1B5F);
        BulletSlot b = ReadBulletSlot(r.data(), 0);
        CHECK(b.word0 == 0x800D);
        CHECK(b.x == 0x0AE9);
        CHECK(b.y == 0x1B5F);
        CHECK(b.active);
        CHECK(b.testable);
        CHECK(!b.hit);
        CHECK(addr::kBulletSkipMask == 0x0051);
        CHECK(addr::kBulletHitBit == 0x0010);

        // 本帧命中：word0 0x8000→0x9000 → hit=true，testable=false（0x10 属于跳过掩码）
        r.W16(b0 + 0x00, 0x9000);
        b = ReadBulletSlot(r.data(), 0);
        CHECK(b.active);
        CHECK(b.hit);
        CHECK(!b.testable);

        // byte0 & 0x51 != 0 的其它情况：0xC000 → testable=false，hit=false
        r.W16(b0 + 0x00, 0xC000);
        b = ReadBulletSlot(r.data(), 0);
        CHECK(b.active && !b.testable && !b.hit);
        r.W16(b0 + 0x00, 0x8100); // byte0 0x81 & 0x51 = 0x01
        b = ReadBulletSlot(r.data(), 0);
        CHECK(b.active && !b.testable && !b.hit);
        // 活跃但 byte0 干净：0x8000，仍 testable
        r.W16(b0 + 0x00, 0x8000);
        b = ReadBulletSlot(r.data(), 0);
        CHECK(b.active && b.testable && !b.hit);
        // 非活跃但 byte0 带位：0x4000 → active=false，且 0x40 & 0x51 != 0 → testable=false
        r.W16(b0 + 0x00, 0x4000);
        b = ReadBulletSlot(r.data(), 0);
        CHECK(!b.active);
        CHECK(!b.testable);
        CHECK(!b.hit);
        // 全零槽 → active=false、testable=true
        TestRam r2;
        const BulletSlot zero_slot = ReadBulletSlot(r2.data(), 0);
        CHECK(!zero_slot.active && zero_slot.testable && !zero_slot.hit);

        // 空槽清理模式：00 00 FF FF（word0=0，x=0xFFFF）→ 非活跃
        r.WBytes(addr::kBulletPool + 5u * addr::kBulletSize, {0x00, 0x00, 0xFF, 0xFF});
        const BulletSlot empty = ReadBulletSlot(r.data(), 5);
        CHECK(!empty.active);
        CHECK(empty.word0 == 0);
        CHECK(empty.x == 0xFFFF);
    }
    {
        // 边界槽 209 基址 0x817F8C + 209*0x40 = 0x81B3CC；210 越界
        TestRam r;
        const uint32_t last = addr::kBulletPool + 209u * addr::kBulletSize;
        CHECK(last == 0x81B3CCu);
        CHECK(last + addr::kBulletSize == addr::kBulletActiveCount);
        r.W16(last + 0x00, 0x8000);
        r.W16(last + 0x02, 0x4321);
        r.W16(last + 0x04, 0x8765);
        const BulletSlot b = ReadBulletSlot(r.data(), 209);
        CHECK(b.active && b.x == 0x4321 && b.y == 0x8765);
        const BulletSlot bad_hi = ReadBulletSlot(r.data(), 210);
        const BulletSlot bad_lo = ReadBulletSlot(r.data(), -1);
        const BulletSlot bad_null = ReadBulletSlot(nullptr, 0);
        CHECK(!bad_hi.active && bad_hi.word0 == 0 && bad_hi.x == 0);
        CHECK(!bad_lo.active && bad_lo.word0 == 0);
        CHECK(!bad_null.active && bad_null.word0 == 0);
    }
    {
        // BulletScanSlots 累积链（2459F2 / old 1450D0）：每通过一级 +50 槽，前面任一字为 0 即提前停止。
        // 414 非 0 → 110；416 再非 0 → 160；418 再非 0 → 190；41A 再非 0 → 210。
        TestRam r;
        CHECK(BulletScanSlots(r.data()) == 70);
        r.W16(addr::kMoreBullets2, 1); // 414 仍为 0 → 提前结束，70
        CHECK(BulletScanSlots(r.data()) == 70);
        r.W16(addr::kMoreBullets1, 1);
        r.W16(addr::kMoreBullets2, 0); // 414=1, 416=0 → 110
        CHECK(BulletScanSlots(r.data()) == 110);
        r.W16(addr::kMoreBullets3, 1);
        r.W16(addr::kMoreBullets4, 1); // 416 为 0，后面的字不参与
        CHECK(BulletScanSlots(r.data()) == 110);
        r.W16(addr::kMoreBullets2, 1); // 414/416 非 0，418=1 → 190（41A=1 再到 210 前先测 41A）
        r.W16(addr::kMoreBullets4, 0);
        CHECK(BulletScanSlots(r.data()) == 190);
        r.W16(addr::kMoreBullets4, 1);
        CHECK(BulletScanSlots(r.data()) == 210);
        r.W16(addr::kMoreBullets3, 0); // 414,416 非 0, 418=0 → 160（即使 41A=1）
        CHECK(BulletScanSlots(r.data()) == 160);
        r.W16(addr::kMoreBullets1, 0); // 414=0 → 70（即使 416/41A 非 0）
        CHECK(BulletScanSlots(r.data()) == 70);
        // 414=1, 416=1, 418=1, 41A=0 → 190
        TestRam r3;
        r3.W16(addr::kMoreBullets1, 1);
        r3.W16(addr::kMoreBullets2, 1);
        r3.W16(addr::kMoreBullets3, 1);
        CHECK(BulletScanSlots(r3.data()) == 190);
        // 单独 418/41A 置位但 414=0：仍 70
        TestRam r2;
        r2.W16(addr::kMoreBullets3, 1);
        r2.W16(addr::kMoreBullets4, 1);
        CHECK(BulletScanSlots(r2.data()) == 70);
        CHECK(BulletScanSlots(nullptr) == 70);

        CHECK(tables::kBulletScanSlots[0] == 70);
        CHECK(tables::kBulletScanSlots[1] == 110);
        CHECK(tables::kBulletScanSlots[2] == 160);
        CHECK(tables::kBulletScanSlots[3] == 190);
        CHECK(tables::kBulletScanSlots[4] == 210);
    }
}

// ---------------------------------------------------------------------------
// 19. 敌机（空中槽 37、0xA200 槽、old 0xA041、Boss 本体槽、占位槽、边界与计数）
// ---------------------------------------------------------------------------
void TestEnemies() {
    {
        // 空中槽 37（0x814A3C）：A001 5EA4 15C0 EC00 EF00 001727C4 1488 0A00 0A00 0A00 0A00 0E00 0420 000C 0000
        TestRam r;
        const uint32_t e37 = addr::kEnemyPool + 37u * addr::kEnemySize;
        CHECK(e37 == 0x814A3Cu);
        r.W16(e37 + 0x00, 0xA001);
        r.W16(e37 + 0x02, 0x5EA4);
        r.W16(e37 + 0x04, 0x15C0);
        r.W16(e37 + 0x06, 0xEC00);
        r.W16(e37 + 0x08, 0xEF00);
        r.W32(e37 + 0x0A, 0x001727C4u);
        r.W16(e37 + 0x0E, 0x1488);
        r.W16(e37 + 0x10, 0x0A00);
        r.W16(e37 + 0x12, 0x0A00);
        r.W16(e37 + 0x14, 0x0A00);
        r.W16(e37 + 0x16, 0x0A00);
        r.W16(e37 + 0x18, 0x0E00);
        r.W16(e37 + 0x1A, 0x0420);
        r.W16(e37 + 0x1C, 0x000C);
        r.W16(e37 + 0x1E, 0x0000);
        const EnemySlot e = ReadEnemySlot(r.data(), EnemyPool::kAir, 37);
        CHECK(e.word0 == 0xA001);
        CHECK(e.active);
        CHECK(e.body_hits);
        CHECK(e.shootable); // 0xA001 & 0x2000
        CHECK(e.x == 0x5EA4);
        CHECK(e.y == 0x15C0);
        CHECK(e.pointer == 0x001727C4u);
        CHECK(e.box_right == 0x0A00);
        CHECK(e.box_left == 0x0A00);
        CHECK(e.box_down == 0x0A00);
        CHECK(e.box_up == 0x0A00);
        CHECK(e.hp == 0x0E00);
        CHECK(addr::kEnemyFlagActive == 0x8000);
        CHECK(addr::kEnemyFlagBodyHit == 0x0001);
        CHECK(addr::kEnemyFlagShootable == 0x2000);

        // 旧版槽 37 的 word0 0xA041：active/body_hits/shootable 均置位
        r.W16(e37 + 0x00, 0xA041);
        EnemySlot eo = ReadEnemySlot(r.data(), EnemyPool::kAir, 37);
        CHECK(eo.active && eo.body_hits && eo.shootable);

        // 槽 28：w0=0xA200（bit0=0），ptr=0，hp=0x0020，x=0x50C0，y=0x19C0
        const uint32_t e28 = addr::kEnemyPool + 28u * addr::kEnemySize;
        r.W16(e28 + 0x00, 0xA200);
        r.W32(e28 + 0x0A, 0);
        r.W16(e28 + 0x18, 0x0020);
        r.W16(e28 + 0x02, 0x50C0);
        r.W16(e28 + 0x04, 0x19C0);
        const EnemySlot a = ReadEnemySlot(r.data(), EnemyPool::kAir, 28);
        CHECK(a.word0 == 0xA200);
        CHECK(a.active);
        CHECK(!a.body_hits);
        CHECK(a.shootable);
        CHECK(a.pointer == 0);
        CHECK(a.hp == 0x0020);
        CHECK(a.x == 0x50C0);
        CHECK(a.y == 0x19C0);
    }
    {
        // 地面池 / Boss 本体槽 1（0x81523C）：w0=0xA001 x=0x7450 y=0x1B59 boxes 0x0E00/0x1780/0x0800/0x0800 hp 0x7FFF↔0x7F67
        TestRam r;
        CHECK(addr::kBossBodySlot == addr::kGroundEnemyPool + addr::kEnemySize);
        const uint32_t b = addr::kBossBodySlot;
        r.W16(b + 0x00, 0xA001);
        r.W16(b + 0x02, 0x7450);
        r.W16(b + 0x04, 0x1B59);
        r.W16(b + 0x10, 0x0E00);
        r.W16(b + 0x12, 0x1780);
        r.W16(b + 0x14, 0x0800);
        r.W16(b + 0x16, 0x0800);
        r.W16(b + 0x18, 0x7FFF);
        EnemySlot e = ReadEnemySlot(r.data(), EnemyPool::kGround, 1);
        CHECK(e.word0 == 0xA001);
        CHECK(e.active && e.body_hits && e.shootable);
        CHECK(e.x == 0x7450);
        CHECK(e.y == 0x1B59);
        CHECK(e.box_right == 0x0E00);
        CHECK(e.box_left == 0x1780);
        CHECK(e.box_down == 0x0800);
        CHECK(e.box_up == 0x0800);
        CHECK(e.hp == 0x7FFF);
        CHECK(e.pointer == 0);
        // 一次 hit 后 0x7FFF - 0x98 = 0x7F67（new）
        r.W16(b + 0x18, 0x7F67);
        CHECK(ReadEnemySlot(r.data(), EnemyPool::kGround, 1).hp == 0x7F67);
        CHECK(static_cast<uint16_t>(0x7FFF - 0x98) == 0x7F67);

        // 地面占位槽 2：w0=0x8000 → 占用但不对撞机/不自机弹命中
        const uint32_t g2 = addr::kGroundEnemyPool + 2u * addr::kEnemySize;
        r.W16(g2 + 0x00, 0x8000);
        const EnemySlot ph = ReadEnemySlot(r.data(), EnemyPool::kGround, 2);
        CHECK(ph.word0 == 0x8000);
        CHECK(ph.active);
        CHECK(!ph.body_hits);
        CHECK(!ph.shootable);
    }
    {
        // 边界槽：空中 99 基址 0x8151FC；地面 49 基址 0x815E5C；计数 0x815E9E / 0x815EA0
        TestRam r;
        const uint32_t air_last = addr::kEnemyPool + 99u * addr::kEnemySize;
        CHECK(air_last == 0x8151FCu);
        CHECK(air_last + addr::kEnemySize == addr::kGroundEnemyPool);
        r.W16(air_last + 0x00, 0x8000);
        r.W16(air_last + 0x02, 0x0101);
        const EnemySlot al = ReadEnemySlot(r.data(), EnemyPool::kAir, 99);
        CHECK(al.active && al.x == 0x0101);

        const uint32_t gnd_last = addr::kGroundEnemyPool + 49u * addr::kEnemySize;
        CHECK(gnd_last == 0x81583Cu);
        r.W16(gnd_last + 0x00, 0x8000);
        r.W16(gnd_last + 0x02, 0x0202);
        const EnemySlot gl = ReadEnemySlot(r.data(), EnemyPool::kGround, 49);
        CHECK(gl.active && gl.x == 0x0202);

        // 越界与空指针
        CHECK(ReadEnemySlot(r.data(), EnemyPool::kAir, 100).word0 == 0);
        CHECK(ReadEnemySlot(r.data(), EnemyPool::kAir, -1).word0 == 0);
        CHECK(ReadEnemySlot(r.data(), EnemyPool::kGround, 50).word0 == 0);
        CHECK(ReadEnemySlot(r.data(), EnemyPool::kGround, -1).word0 == 0);
        CHECK(ReadEnemySlot(nullptr, EnemyPool::kAir, 0).word0 == 0);
        CHECK(ReadEnemySlot(nullptr, EnemyPool::kGround, 1).word0 == 0);

        // 计数
        r.W16(addr::kEnemyCountAir, 34);
        r.W16(addr::kEnemyCountGround, 17);
        const EntitiesState es = ReadEntities(r.data());
        CHECK(es.enemy_count_air == 34);
        CHECK(es.enemy_count_ground == 17);
    }
}

// ---------------------------------------------------------------------------
// 20. 激光：beam1（new4000 0x0096）、beam2（old 0x0094）、段数组与同址重叠
// ---------------------------------------------------------------------------
void TestLasers() {
    {
        // new4000 beam1：8201 1979 14C0 4E82 0180 0180 0000 0096 7400 67FB 0000 0000 0000 0000 0096 0000
        TestRam r;
        const uint32_t b1 = addr::kBeam1;
        r.W16(b1 + 0x00, 0x8201);
        r.W16(b1 + 0x02, 0x1979);
        r.W16(b1 + 0x04, 0x14C0);
        r.W16(b1 + 0x06, 0x4E82);
        r.W16(b1 + 0x08, 0x0180);
        r.W16(b1 + 0x0A, 0x0180);
        r.W16(b1 + 0x0C, 0x0000);
        r.W16(b1 + 0x0E, 0x0096);
        r.W16(b1 + 0x10, 0x7400);
        r.W16(b1 + 0x12, 0x67FB);
        r.W16(b1 + 0x1A, 0x0096);
        LaserBeam bm = ReadLaserBeam(r.data(), Player::kP1);
        CHECK(bm.word0 == 0x8201);
        CHECK(bm.active);
        CHECK(bm.x == 0x1979);
        CHECK(bm.y == 0x14C0);
        CHECK(bm.param_0e == 0x0096);
        CHECK(ReadBe16(r.data(), addr::kBeam1 + 0x1Au) == 0x0096); // +0x1A 同值（未单独暴露）
        CHECK(addr::kLaserParamNew == 0x0096);

        // old 版同址 beam：+0x0E / +0x1A = 0x0094；同时验证 beam2 = 0x811F12
        const uint32_t b2 = addr::kBeam2;
        r.W16(b2 + 0x00, 0x8201);
        r.W16(b2 + 0x02, 0x1979);
        r.W16(b2 + 0x04, 0x14C0);
        r.W16(b2 + 0x0E, 0x0094);
        r.W16(b2 + 0x1A, 0x0094);
        const LaserBeam old_beam = ReadLaserBeam(r.data(), Player::kP2);
        CHECK(old_beam.word0 == 0x8201);
        CHECK(old_beam.active);
        CHECK(old_beam.x == 0x1979);
        CHECK(old_beam.y == 0x14C0);
        CHECK(old_beam.param_0e == 0x0094);
        CHECK(addr::kLaserParamOld == 0x0094);

        // beam 未激活（word0 = 0）
        TestRam r2;
        const LaserBeam zero = ReadLaserBeam(r2.data(), Player::kP1);
        CHECK(zero.word0 == 0);
        CHECK(!zero.active);
        CHECK(zero.x == 0 && zero.y == 0 && zero.param_0e == 0);
    }
    {
        // 激光段数组 P1 0x8112F2 / P2 0x8118F2，32 槽 × 0x30；槽 30 与 aura1 0x811892 同址
        TestRam r;
        CHECK(addr::kLaserSegment1 + 30u * addr::kLaserSegmentSize == addr::kLaserAura1);
        CHECK(addr::kLaserSegment2 + 32u * addr::kLaserSegmentSize == addr::kBeam1);

        // P1 slot0：w0=0x8000 x=0x1F0A y=0x14C0
        r.W16(addr::kLaserSegment1 + 0x00, 0x8000);
        r.W16(addr::kLaserSegment1 + 0x02, 0x1F0A);
        r.W16(addr::kLaserSegment1 + 0x04, 0x14C0);
        LaserSegmentSlot s = ReadLaserSegment(r.data(), Player::kP1, 0);
        CHECK(s.active);
        CHECK(s.word0 == 0x8000);
        CHECK(s.x == 0x1F0A);
        CHECK(s.y == 0x14C0);

        // P1 slot30 = 0x811892（aura1 同址）：写 0x8003，经段访问器可读回且与原始字一致
        const uint32_t slot30 = addr::kLaserSegment1 + 30u * addr::kLaserSegmentSize;
        r.W16(slot30 + 0x00, 0x8003);
        r.W16(slot30 + 0x02, 0x1111);
        s = ReadLaserSegment(r.data(), Player::kP1, 30);
        CHECK(s.word0 == 0x8003);
        CHECK(s.active);
        CHECK(s.x == 0x1111);
        CHECK(ReadBe16(r.data(), addr::kLaserAura1) == 0x8003);

        // P1 slot31 = 0x8118C2（最后一个）；slot32 越界
        const uint32_t slot31 = addr::kLaserSegment1 + 31u * addr::kLaserSegmentSize;
        CHECK(slot31 == 0x8118C2u);
        r.W16(slot31 + 0x00, 0x8004);
        r.W16(slot31 + 0x02, 0x2222);
        s = ReadLaserSegment(r.data(), Player::kP1, 31);
        CHECK(s.word0 == 0x8004 && s.active && s.x == 0x2222);
        CHECK(ReadLaserSegment(r.data(), Player::kP1, 32).word0 == 0);
        CHECK(ReadLaserSegment(r.data(), Player::kP1, -1).word0 == 0);

        // P2 slot0（0x8118F2）：0x800A；P2 slot31（0x811EC2，紧邻 beam1 0x811EF2）
        r.W16(addr::kLaserSegment2 + 0x00, 0x800A);
        r.W16(addr::kLaserSegment2 + 0x02, 0x3333);
        r.W16(addr::kLaserSegment2 + 0x04, 0x4444);
        LaserSegmentSlot p2 = ReadLaserSegment(r.data(), Player::kP2, 0);
        CHECK(p2.active && p2.word0 == 0x800A && p2.x == 0x3333 && p2.y == 0x4444);
        const uint32_t p2_last = addr::kLaserSegment2 + 31u * addr::kLaserSegmentSize;
        CHECK(p2_last == 0x811EC2u);
        r.W16(p2_last + 0x00, 0x800E);
        r.W16(p2_last + 0x02, 0x5555);
        LaserSegmentSlot p2l = ReadLaserSegment(r.data(), Player::kP2, 31);
        CHECK(p2l.active && p2l.word0 == 0x800E && p2l.x == 0x5555);
        CHECK(ReadLaserSegment(r.data(), Player::kP2, 32).word0 == 0);
        CHECK(ReadLaserSegment(nullptr, Player::kP1, 0).word0 == 0);
        CHECK(!ReadLaserSegment(nullptr, Player::kP1, 0).active);
        CHECK(!ReadLaserBeam(nullptr, Player::kP1).active);
        CHECK(ReadLaserBeam(nullptr, Player::kP1).param_0e == 0);
    }
    {
        // 段计数 0x81295E 只读原始字：即使数组实际只有 2 个非零槽也不按扫描修正
        TestRam r;
        r.W16(addr::kLaserSegmentCount, 0x000B);
        r.W16(addr::kLaserSegment1 + 0x00, 0x8000);
        r.W16(addr::kLaserSegment1 + 0x30, 0x8000);
        const EntitiesState es = ReadEntities(r.data());
        CHECK(es.laser_segment_count == 0x000B);
        r.W16(addr::kLaserSegmentCount, 0);
        CHECK(ReadEntities(r.data()).laser_segment_count == 0);
    }
}

// ---------------------------------------------------------------------------
// 21. 关卡 / 难度 / Boss（new4000、旧版差异、Boss 击破）
// ---------------------------------------------------------------------------
void TestStageAndBoss() {
    {
        // new4000 风格：stage 1 → x2=2 x4=4；rank 0x36；frames 541；rank 表 0x260874；boss_on 0xD701
        TestRam r;
        r.W16(addr::kStage, 1);
        r.W16(addr::kStageX2, 2);
        r.W16(addr::kStageX4, 4);
        r.W16(addr::kLoop2Flag, 0);
        r.W16(addr::kBossOn, 0xD701);
        r.W16(addr::kBossDefeated, 0);
        r.W16(addr::kGameRank, 0x36);
        r.W16(addr::kBulletSpeed, 8);
        r.W32(addr::kFramesPlayed, 541);
        r.W32(addr::kRankTablePtr, 0x00260874u);
        r.W16(addr::kRankTableSel, 0);
        r.W32(addr::kBossHp, 0x16C00u);
        r.W32(addr::kBossPart2Hp, 0xA000u);
        r.W32(addr::kBossPart3Hp, 0xA000u);
        r.W32(addr::kBossHpPointer, 0x00813842u);
        r.W32(addr::kBossHpUnit, 0x1A0u);

        const StageState s = ReadStage(r.data());
        CHECK(s.stage == 1);
        CHECK(s.stage_x2 == 2);
        CHECK(s.stage_x4 == 4);
        CHECK(s.loop2_flag == 0);
        CHECK(s.boss_on == 0xD701);
        CHECK(s.game_rank == 0x36);
        CHECK(s.bullet_speed == 8);
        CHECK(s.frames_played == 541);
        CHECK(s.rank_table_ptr == 0x00260874u);
        CHECK(s.rank_table_sel == 0);

        BossState b = ReadBoss(r.data());
        CHECK(b.boss_on == 0xD701);
        CHECK(b.defeated == 0);
        CHECK(b.hp == 0x16C00u);
        CHECK(b.part2_hp == 0xA000u);
        CHECK(b.part3_hp == 0xA000u);
        CHECK(b.hp_pointer == 0x00813842u);
        CHECK(b.hp_unit == 0x1A0u);
        CHECK(b.hp_present);
        CHECK(!b.hp_exhausted);

        // Boss 相位序列与 hp_pointer 指向的正是 0x813842（a5+0x16；编译期已断言 kBossHpPointerValue == kBossHp）
        CHECK(addr::kBossHpPointerValue == 0x00813842u);
        r.W16(addr::kBossOn, 0xCF19);
        CHECK(ReadBoss(r.data()).boss_on == 0xCF19);
        r.W16(addr::kBossOn, 0xCF1F);
        CHECK(ReadBoss(r.data()).boss_on == 0xCF1F);
        r.W16(addr::kBossOn, 0x0501);
        CHECK(ReadBoss(r.data()).boss_on == 0x0501);

        // 击破：defeated 1，hp_pointer 清 0，hp 落到 0xFFFFFFFF → hp_exhausted
        r.W16(addr::kBossDefeated, 1);
        r.W32(addr::kBossHpPointer, 0);
        r.W32(addr::kBossHp, 0xFFFFFFFFu);
        b = ReadBoss(r.data());
        CHECK(b.defeated == 1);
        CHECK(b.hp_pointer == 0);
        CHECK(!b.hp_present);
        CHECK(b.hp_exhausted);
        CHECK(b.hp == 0xFFFFFFFFu);

        // 阈值相关常量
        CHECK(addr::kBossHitNew == 0x98);
        CHECK(addr::kBossHitOld == 0x96);
        CHECK(addr::kBossPhaseThresholdNew == 0x48CC);
        CHECK(addr::kBossPhaseThresholdOld == 0x6D33);
        CHECK(addr::kBossPartHpInitNew == 0xA000u);
        CHECK(addr::kBossPartHpInitOld == 0x9000u);
        CHECK(addr::kBossHpUnitStage0 == 0x1A0u);
        CHECK(addr::kBossHpMax == 0x16C00u);
        static_assert(addr::kBossHpMax == 0x16C00u);
    }
    {
        // old 版：副部件初值 0x9000；rank 表 0x15FBC8；frames 4000 时 rank 同为 0x36
        TestRam r;
        r.W16(addr::kStage, 0);
        r.W16(addr::kGameRank, 0x36);
        r.W32(addr::kFramesPlayed, 541);
        r.W32(addr::kRankTablePtr, 0x0015FBC8u);
        r.W16(addr::kBossOn, 0xD701);
        r.W32(addr::kBossHp, 0x16C00u);
        r.W32(addr::kBossPart2Hp, 0x9000u);
        r.W32(addr::kBossPart3Hp, 0x9000u);
        r.W32(addr::kBossHpPointer, 0x00813842u);
        r.W32(addr::kBossHpUnit, 0x1A0u);
        const StageState s = ReadStage(r.data());
        CHECK(s.game_rank == 0x36);
        CHECK(s.frames_played == 541);
        CHECK(s.rank_table_ptr == 0x0015FBC8u);
        const BossState b = ReadBoss(r.data());
        CHECK(b.part2_hp == 0x9000u);
        CHECK(b.part3_hp == 0x9000u);
        CHECK(b.hp_unit == 0x1A0u);
        CHECK(b.hp_present);
    }
    {
        // Boss 本体 HP 就位于 Boss 上下文（波次表第 16 项 0x81382C）+0x16；+0x1A/+0x1E 为副部件 HP
        TestRam r;
        CHECK(addr::kWaveTable + 16u * addr::kWaveStride == addr::kBossContext);
        r.W32(addr::kBossContext + 0x16u, 0x00012345u);
        r.W32(addr::kBossContext + 0x1Au, 0x00023456u);
        r.W32(addr::kBossContext + 0x1Eu, 0x00034567u);
        const BossState b = ReadBoss(r.data());
        CHECK(b.hp == 0x00012345u);
        CHECK(b.part2_hp == 0x00023456u);
        CHECK(b.part3_hp == 0x00034567u);
        CHECK(addr::kWaveCount == 58);
        CHECK(addr::kWaveStride == 0x50);
        // rank 基础表与短表（两版表值相同）
        CHECK(tables::kRankTables[0][0] == 16 && tables::kRankTables[0][4] == 32);
        CHECK(tables::kRankTables[1][0] == 52 && tables::kRankTables[1][1] == 68 &&
              tables::kRankTables[1][2] == 84 && tables::kRankTables[1][3] == 100 &&
              tables::kRankTables[1][4] == 100);
        CHECK(tables::kRankTables[2][0] == 144 && tables::kRankTables[2][4] == 240);
        CHECK(tables::kRankTables[3][0] == 255 && tables::kRankTables[3][4] == 255);
        CHECK(tables::kRankShifts[0] == -1 && tables::kRankShifts[1] == 0 &&
              tables::kRankShifts[2] == 1 && tables::kRankShifts[3] == 2);
        CHECK(tables::kRankTablePtrsNew[0] == 0x26086E && tables::kRankTablePtrsNew[1] == 0x260874 &&
              tables::kRankTablePtrsNew[2] == 0x26087A && tables::kRankTablePtrsNew[3] == 0x260880);
        CHECK(tables::kRankTablePtrsOld[0] == 0x15FBC2 && tables::kRankTablePtrsOld[1] == 0x15FBC8 &&
              tables::kRankTablePtrsOld[2] == 0x15FBCE && tables::kRankTablePtrsOld[3] == 0x15FBD4);
    }
    {
        const StageState zs = ReadStage(nullptr);
        CHECK(zs.stage == 0 && zs.stage_x2 == 0 && zs.stage_x4 == 0 && zs.loop2_flag == 0);
        CHECK(zs.boss_on == 0 && zs.game_rank == 0 && zs.bullet_speed == 0);
        CHECK(zs.frames_played == 0 && zs.rank_table_ptr == 0 && zs.rank_table_sel == 0);
        const BossState zb = ReadBoss(nullptr);
        CHECK(zb.boss_on == 0 && zb.defeated == 0 && zb.hp == 0 && zb.part2_hp == 0 &&
              zb.part3_hp == 0 && zb.hp_pointer == 0 && zb.hp_unit == 0);
        CHECK(!zb.hp_present && !zb.hp_exhausted);
    }
}

// ---------------------------------------------------------------------------
// 22. 蜜蜂掉落池（old5000 poolA slot1 原始字节、new4800 poolB slot0、吃蜂标志、边界）
// ---------------------------------------------------------------------------
void TestDrops() {
    {
        // old5000 poolA slot1（0x8171EA）逐字节样例：
        // 80 04 45 00 f4 c0 fa 00 fd 00 00 1b ca 80 06 18 09 80 09 80 07 80 07 80 00 02 00 00 00 1c 96 01
        // 00 00 00 00 00 00 00 00 00 13 da b0
        TestRam r;
        const uint32_t a1 = addr::kDropPoolA + 1u * addr::kDropSize;
        CHECK(a1 == 0x8171EAu);
        r.WBytes(a1, {
            0x80, 0x04, 0x45, 0x00, 0xF4, 0xC0, 0xFA, 0x00, 0xFD, 0x00, 0x00, 0x1B, 0xCA, 0x80,
            0x06, 0x18, 0x09, 0x80, 0x09, 0x80, 0x07, 0x80, 0x07, 0x80, 0x00, 0x02, 0x00, 0x00,
            0x00, 0x1C, 0x96, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x13,
            0xDA, 0xB0});
        const DropSlot d = ReadDropSlot(r.data(), DropPool::kA, 1);
        CHECK(d.word0 == 0x8004);
        CHECK(d.active);
        CHECK(!d.eaten_p1);
        CHECK(!d.eaten_p2);
        CHECK(!d.no_dispatch);
        CHECK(d.x == 0x4500);
        CHECK(d.y == 0xF4C0);
        CHECK(d.picture == 0x001BCA80u);
        CHECK(d.flash == 2);
        CHECK(d.word_1e == 0x9601);
        CHECK(d.emitter == 0x0013DAB0u);
        // 未暴露但 verified 的偏移 +0x06/+0x08 的值也从原始字节可读：0xFA00 / 0xFD00
        CHECK(ReadBe16(r.data(), a1 + 0x06) == 0xFA00);
        CHECK(ReadBe16(r.data(), a1 + 0x08) == 0xFD00);
    }
    {
        // new4800 poolB slot0（0x817DC6）：0x8004，x=0x5E00 y=0x0400，图 0x001BCA80，flash 2，+1E 0x9601，发射 0x0023D762
        TestRam r;
        const uint32_t b0 = addr::kDropPoolB;
        r.W16(b0 + 0x00, 0x8004);
        r.W16(b0 + 0x02, 0x5E00);
        r.W16(b0 + 0x04, 0x0400);
        r.W32(b0 + 0x0A, 0x001BCA80u);
        r.W16(b0 + 0x18, 2);
        r.W16(b0 + 0x1E, 0x9601);
        r.W32(b0 + 0x28, 0x0023D762u);
        const DropSlot d = ReadDropSlot(r.data(), DropPool::kB, 0);
        CHECK(d.word0 == 0x8004);
        CHECK(d.active);
        CHECK(d.x == 0x5E00);
        CHECK(d.y == 0x0400);
        CHECK(d.picture == 0x001BCA80u);
        CHECK(d.flash == 2);
        CHECK(d.word_1e == 0x9601);
        CHECK(d.emitter == 0x0023D762u);
        // pool A slot0 未受影响
        CHECK(ReadDropSlot(r.data(), DropPool::kA, 0).word0 == 0);

        // 0x8004 闪烁另一相位：图 0x001BCA34，flash 0，发射 0x23D816
        r.W32(b0 + 0x0A, 0x001BCA34u);
        r.W16(b0 + 0x18, 0);
        r.W32(b0 + 0x28, 0x0023D816u);
        DropSlot d2 = ReadDropSlot(r.data(), DropPool::kB, 0);
        CHECK(d2.picture == 0x001BCA34u);
        CHECK(d2.flash == 0);
        CHECK(d2.emitter == 0x0023D816u);

        // 吃蜂标志：0x9005（P1 吃）、0x9084（P1 吃，且含 bit7 = 不派发）、0x8804（P2 吃）
        r.W16(b0 + 0x00, 0x9005);
        DropSlot e = ReadDropSlot(r.data(), DropPool::kB, 0);
        CHECK(e.active && e.eaten_p1 && !e.eaten_p2 && !e.no_dispatch);
        r.W16(b0 + 0x00, 0x9084);
        e = ReadDropSlot(r.data(), DropPool::kB, 0);
        CHECK(e.active && e.eaten_p1 && !e.eaten_p2 && e.no_dispatch);
        r.W16(b0 + 0x00, 0x8804);
        e = ReadDropSlot(r.data(), DropPool::kB, 0);
        CHECK(e.active && !e.eaten_p1 && e.eaten_p2 && !e.no_dispatch);
        // 0x8000：占用但无吃蜂位、低字节 0
        r.W16(b0 + 0x00, 0x8000);
        e = ReadDropSlot(r.data(), DropPool::kB, 0);
        CHECK(e.active && !e.eaten_p1 && !e.eaten_p2 && !e.no_dispatch);
        CHECK(addr::kDropFlagEatenP1 == 0x1000);
        CHECK(addr::kDropFlagEatenP2 == 0x0800);
        CHECK(addr::kDropFlagNoDispatch == 0x0080);
    }
    {
        // 边界：pool A 槽 69 基址 0x817D9A（紧邻 pool B 0x817DC6）；pool B 槽 9 基址 0x817F52（+0x2C = 0x817F7E）
        TestRam r;
        const uint32_t a_last = addr::kDropPoolA + 69u * addr::kDropSize;
        CHECK(a_last == 0x817D9Au);
        CHECK(a_last + addr::kDropSize == addr::kDropPoolB);
        r.W16(a_last + 0x00, 0x8000);
        r.W16(a_last + 0x02, 0x0069);
        const DropSlot da = ReadDropSlot(r.data(), DropPool::kA, 69);
        CHECK(da.active && da.x == 0x0069);
        CHECK(ReadDropSlot(r.data(), DropPool::kA, 70).word0 == 0);
        CHECK(ReadDropSlot(r.data(), DropPool::kA, -1).word0 == 0);

        const uint32_t b_last = addr::kDropPoolB + 9u * addr::kDropSize;
        CHECK(b_last == 0x817F52u);
        CHECK(b_last + addr::kDropSize == addr::kBeeActiveDrops);
        r.W16(b_last + 0x00, 0x8000);
        r.W16(b_last + 0x02, 0x0009);
        const DropSlot db = ReadDropSlot(r.data(), DropPool::kB, 9);
        CHECK(db.active && db.x == 0x0009);
        CHECK(ReadDropSlot(r.data(), DropPool::kB, 10).word0 == 0);
        CHECK(ReadDropSlot(r.data(), DropPool::kB, -1).word0 == 0);
        CHECK(ReadDropSlot(nullptr, DropPool::kA, 0).word0 == 0);
        CHECK(ReadDropSlot(nullptr, DropPool::kB, 0).word0 == 0);
        CHECK(addr::kDropPoolASlots == 70);
        CHECK(addr::kDropPoolBSlots == 10);
        CHECK(addr::kDropSize == 0x2C);
    }
}

// ---------------------------------------------------------------------------
// 23. EntitiesState 汇总与 ReadFrame 整帧视图（合成快照 + nullptr）
// ---------------------------------------------------------------------------
void TestEntitiesAndFrame() {
    TestRam r;
    r.W8(addr::kVersionByte, 1);
    r.W32(addr::kBatteryMark1, addr::kBatteryMark1Value);
    r.W32(addr::kBatteryMark2, addr::kBatteryMark2Value);
    for (int i = 0; i < addr::kSettingCount; ++i) {
        r.W8(addr::kSettingCoinage + static_cast<uint32_t>(i), tables::kSettingDefaults[i]);
    }
    r.W16(addr::kMode, 0x0018);
    r.W8(addr::kCredits, 2);
    r.W16(addr::kAttractIndex, 1);
    r.W16(addr::kDemoScriptFlag, 1);
    r.W8(addr::kDemoInputBits, 0x10);
    r.W16(addr::kDemoRemaining, 8);
    r.W16(addr::kDemoScriptOffset, 410);
    r.W32(addr::kDemoScriptPtr, 0x00239FB8u);
    r.W32(addr::kDemoRecordPtr, 0x00300000u);
    WriteHighScoreTable(r, tables::kHighScoreDefaultsNew);
    r.W32(addr::kExtendThreshold1, 0x05000000u);
    r.W16(addr::kExtendTableOffset, 0);
    r.W16(addr::kContinueAccepted, 1);
    r.W16(addr::kAliveWord, 0xFFFF);
    r.W16(addr::kContinueRequest, 1);
    r.W16(addr::kContinueOverlay1, 4);
    r.W8(addr::kContinueSeconds1, 6);
    r.W16(addr::kContinueTask + addr::kTaskOffKind, 0x800D);
    r.W8(addr::kContinueTask + addr::kTaskOffState, 2);
    r.W8(addr::kContinueTask + addr::kTaskOffActive, 1);
    r.W8(addr::kContinueTask + addr::kTaskOffSeconds, 9);
    r.W8(addr::kContinueTask + addr::kTaskOffFrames, 0x3C);
    r.W32(addr::kContinueShipsPtr1, 0x008130BEu);
    r.W32(addr::kContinueShipsPtr2, 0x008130C0u);
    r.W16(addr::kStage, 1);
    r.W16(addr::kStageX2, 2);
    r.W16(addr::kStageX4, 4);
    r.W16(addr::kLoop2Flag, 0);
    r.W16(addr::kBossOn, 0xD701);
    r.W16(addr::kBossDefeated, 0);
    r.W16(addr::kGameRank, 0x36);
    r.W16(addr::kBulletSpeed, 8);
    r.W32(addr::kFramesPlayed, 541);
    r.W32(addr::kRankTablePtr, 0x00260874u);
    r.W16(addr::kRankTableSel, 0);
    r.W32(addr::kBossHp, 0x16C00u);
    r.W32(addr::kBossPart2Hp, 0xA000u);
    r.W32(addr::kBossPart3Hp, 0xA000u);
    r.W32(addr::kBossHpPointer, 0x00813842u);
    r.W32(addr::kBossHpUnit, 0x1A0u);
    r.W32(addr::kScore1, 0x00014342u);
    r.W32(addr::kScore2, 0x00000000u);
    r.W32(addr::kScoreBest, 0x00014342u);
    r.W16(addr::kChain1, 0x0007);
    r.W16(addr::kChainBest1, 0x0123);
    r.W16(addr::kChainGauge1, 0x38);
    r.W16(addr::kBees, 4);
    r.W16(addr::kBeeStages, 4);
    r.W16(addr::kBeeRewardA1, 1);
    r.W16(addr::kBeeRewardB1, 0);
    r.W16(addr::kBeeActiveDrops, 12);
    WriteShip(r, Player::kP1, 0x8000, 0x1179, 0x14C0, 0x0080, 0x0100, 0x0080, 0x0080,
              3, 3, 0x32, 0, 2);
    WriteShip(r, Player::kP2, 0x8000, 0x1000, 0x2A00, 0x0100, 0x0080, 0x0080, 0x0080,
              2, 2, 0xC2, 2, 6);
    r.W16(addr::kShips1, 2);
    r.W16(addr::kShips2, 2);
    r.W16(addr::kSelectShip1, 0);
    r.W16(addr::kSelectShot1, 2);
    r.W16(addr::kSelectShip2, 2);
    r.W16(addr::kSelectShot2, 6);
    r.W16(addr::kSelectIndex1, 0x0000);
    r.W16(addr::kSelectIndex2, 0x0102);
    r.W16(addr::kMoreBullets1, 1);
    r.W16(addr::kMoreBullets2, 1);
    r.W16(addr::kMoreBullets3, 0);
    r.W16(addr::kMoreBullets4, 0);
    r.W16(addr::kBulletActiveCount, 0x0012);
    r.W16(addr::kEnemyCountAir, 34);
    r.W16(addr::kEnemyCountGround, 17);
    r.W16(addr::kLaserSegmentCount, 0x000B);
    r.W16(addr::kBulletHitFlag, 0);

    const FrameState f = ReadFrame(r.data());
    CHECK(f.version == Version::New);
    CHECK(f.system.version == Version::New);
    CHECK(f.system.version_byte == 1);
    CHECK(f.system.mode == MainMode::kTwoPlayer);
    CHECK(f.system.mode_raw == 0x0018);
    CHECK(f.system.credits == 2);
    CHECK(f.system.attract_index == 1);
    CHECK(f.system.battery_valid);
    CHECK(f.settings.battery_valid);
    CHECK(f.settings.coinage == 0);
    CHECK(f.settings.continue_on == 1);
    CHECK(f.settings.chute == 2);
    CHECK(f.settings.difficulty == 1);
    CHECK(f.settings.rapid_fire == 1);
    CHECK(f.demo.script_flag == 1);
    CHECK(f.demo.input_bits == 0x10);
    CHECK(f.demo.remaining == 8);
    CHECK(f.demo.script_offset == 410);
    CHECK(f.demo.script_ptr == 0x00239FB8u);
    CHECK(f.demo.record_ptr == 0x00300000u);
    CHECK(f.high_scores.score[0] == 0x01182223u);
    CHECK(f.high_scores.score[4] == 0x00699653u);
    CHECK(f.high_scores.name[0][0] == 0x38);
    CHECK(f.high_scores.attr[4][4] == 0x720);
    CHECK(!f.high_scores.name_pending[0]);
    CHECK(f.extend.next_threshold == 0x05000000u);
    CHECK(f.extend.table_offset == 0);
    CHECK(f.continue_state.accepted == 1);
    CHECK(f.continue_state.alive_word == 0xFFFF);
    CHECK(f.continue_state.request == 1);
    CHECK(f.continue_state.overlay_p1 == 4);
    CHECK(f.continue_state.seconds_display_p1 == 6);
    CHECK(f.continue_state.task.kind == 0x800D);
    CHECK(f.continue_state.task.state == 2);
    CHECK(f.continue_state.task.seconds == 9);
    CHECK(f.continue_state.task.frames == 0x3C);
    CHECK(f.continue_state.ships_ptr_p1 == 0x008130BEu);
    CHECK(f.continue_state.ships_ptr_p2 == 0x008130C0u);
    CHECK(f.stage.stage == 1);
    CHECK(f.stage.stage_x2 == 2);
    CHECK(f.stage.stage_x4 == 4);
    CHECK(f.stage.game_rank == 0x36);
    CHECK(f.stage.frames_played == 541);
    CHECK(f.stage.rank_table_ptr == 0x00260874u);
    CHECK(f.boss.boss_on == 0xD701);
    CHECK(f.boss.defeated == 0);
    CHECK(f.boss.hp == 0x16C00u);
    CHECK(f.boss.part2_hp == 0xA000u);
    CHECK(f.boss.part3_hp == 0xA000u);
    CHECK(f.boss.hp_present);
    CHECK(!f.boss.hp_exhausted);
    CHECK(f.scores.score[0] == 0x00014342u);
    CHECK(f.scores.score_best == 0x00014342u);
    CHECK(f.scores.chain[0] == 7);
    CHECK(f.scores.chain_best[0] == 0x0123);
    CHECK(f.scores.chain_gauge_p1 == 0x38);
    CHECK(f.bees.collected == 4);
    CHECK(f.bees.stages == 4);
    CHECK(f.bees.reward_a_p1 == 1);
    CHECK(f.bees.reward_b_p1 == 0);
    CHECK(f.bees.active_drops == 12);
    CHECK(f.entities.bullet_slots == 160);
    CHECK(f.entities.bullet_active_count == 0x0012);
    CHECK(f.entities.enemy_count_air == 34);
    CHECK(f.entities.enemy_count_ground == 17);
    CHECK(f.entities.laser_segment_count == 0x000B);
    CHECK(f.entities.bullet_hit_flag == 0);
    CHECK(f.players[0].ship.x == 0x1179);
    CHECK(f.players[0].ship.y == 0x14C0);
    CHECK(f.players[0].ship.bombs == 3);
    CHECK(f.players[0].ship.safe_frames == 0x32);
    CHECK(f.players[0].score == 0x00014342u);
    CHECK(f.players[0].score_display == 143420u);
    CHECK(f.players[0].ships == 2);
    CHECK(f.players[0].select_ship == 0);
    CHECK(f.players[0].select_shot == 2);
    CHECK(f.players[0].select_ship_index == 0);
    CHECK(f.players[0].select_shot_index == 0);
    CHECK(f.players[1].ship.x == 0x1000);
    CHECK(f.players[1].ship.y == 0x2A00);
    CHECK(f.players[1].ship.bombs == 2);
    CHECK(f.players[1].ship.safe_frames == 0xC2);
    CHECK(f.players[1].attack.word0 == 0);
    CHECK(f.players[1].select_ship == 2);
    CHECK(f.players[1].select_shot == 6);
    CHECK(f.players[1].select_ship_index == 1);
    CHECK(f.players[1].select_shot_index == 2);
    CHECK(f.players[1].ships == 2);
    CHECK(f.players[1].hyper.active == 0);

    // 整帧与各单项访问器一致
    CHECK(f.high_scores.score[2] == ReadHighScores(r.data()).score[2]);
    CHECK(f.boss.hp == ReadBoss(r.data()).hp);
    CHECK(f.continue_state.task.kind == ReadContinue(r.data()).task.kind);
    CHECK(f.players[1].ship.safe_frames == ReadPlayer(r.data(), Player::kP2).ship.safe_frames);

    // nullptr：整帧零值（version 为 Old）
    const FrameState z = ReadFrame(nullptr);
    CHECK(z.version == Version::Old);
    CHECK(z.system.version == Version::Old && z.system.mode_raw == 0 && z.system.credits == 0);
    CHECK(z.system.attract_index == 0 && !z.system.battery_valid);
    CHECK(z.settings.coinage == 0 && z.settings.continue_on == 0 && !z.settings.battery_valid);
    CHECK(z.demo.script_ptr == 0 && z.demo.remaining == 0);
    CHECK(z.high_scores.score[0] == 0 && !z.high_scores.name_pending[0]);
    CHECK(z.extend.next_threshold == 0 && z.extend.table_offset == 0);
    CHECK(z.continue_state.accepted == 0 && z.continue_state.alive_word == 0);
    CHECK(z.continue_state.task.kind == 0);
    CHECK(z.stage.stage == 0 && z.stage.frames_played == 0);
    CHECK(z.boss.hp == 0 && z.boss.hp_pointer == 0 && !z.boss.hp_present && !z.boss.hp_exhausted);
    CHECK(z.scores.score[0] == 0 && z.scores.chain[0] == 0);
    CHECK(z.bees.collected == 0 && z.bees.active_drops == 0);
    CHECK(z.entities.bullet_slots == 0 && z.entities.bullet_active_count == 0);
    CHECK(z.players[0].ship.x == 0 && z.players[0].score == 0 && z.players[0].ships == 0);
    CHECK(z.players[1].ship.x == 0 && z.players[1].attack.word0 == 0);
}

// ---------------------------------------------------------------------------
// 24. nullptr / 失效指针 / 指针型 ReadPlayer 的返回值语义
// ---------------------------------------------------------------------------
void TestNullSafety() {
    TestRam r;
    PlayerState out;
    out.ships = 0x1234;
    out.ship.x = 0x5678;
    CHECK(!ReadPlayer(nullptr, Player::kP1, &out));
    CHECK(out.ships == 0x1234); // 失败时不改写输出
    CHECK(out.ship.x == 0x5678);
    CHECK(!ReadPlayer(r.data(), Player::kP1, nullptr));
    CHECK(!ReadPlayer(nullptr, Player::kP2, nullptr));
    CHECK(ReadPlayer(r.data(), Player::kP1, &out));
    CHECK(out.ships == 0); // 空 RAM 全 0
    CHECK(out.ship.x == 0);

    const PlayerState z1 = ReadPlayer(nullptr, Player::kP1);
    const PlayerState z2 = ReadPlayer(nullptr, Player::kP2);
    CHECK(z1.ship.x == 0 && z1.ship.y == 0 && z1.ships == 0 && z1.score == 0);
    CHECK(z2.ship.laser_on == 0 && z2.attack.word0 == 0 && z2.hyper.gauge == 0);

    // 指针重载与 bool 重载一致
    r.W16(addr::kShip1 + addr::kShipOffX, 0x0042);
    r.W16(addr::kShips1, 3);
    const PlayerState p = ReadPlayer(r.data(), Player::kP1);
    PlayerState q;
    CHECK(ReadPlayer(r.data(), Player::kP1, &q));
    CHECK(p.ship.x == q.ship.x && p.ship.x == 0x0042);
    CHECK(p.ships == q.ships && p.ships == 3);

    CHECK(!IsBatteryRamValid(nullptr));
    CHECK(ReadVersion(nullptr) == Version::Old);
    CHECK(!ContinueCanAccept(nullptr));
    CHECK(BulletScanSlots(nullptr) == 70);
}

// ---------------------------------------------------------------------------
// 24b. 确认项：SELECT 名称枚举、二周目标记/分支、每击伤害、双池状态位扫描、主/副 HP
// ---------------------------------------------------------------------------
void TestConfirmedItems() {
    static_assert(addr::kLoop2FlagP1 == 0x812948u);
    static_assert(addr::kLoop2FlagP2 == 0x81294Au);
    static_assert(addr::kGameScene == 0x813090u);
    static_assert(addr::kLoop2Gate == 0x80393Au);
    static_assert(addr::kScoreBest == 0x81B448u);
    static_assert(addr::kHyperTimer1 == 0x81B642u);
    static_assert(addr::kHyperTimer2 == 0x81B644u);
    static_assert(static_cast<uint8_t>(ShipType::kTypeA) == 0);
    static_assert(static_cast<uint8_t>(ShipType::kTypeB) == 1);
    static_assert(static_cast<uint8_t>(DollType::kShotia) == 0);
    static_assert(static_cast<uint8_t>(DollType::kLeinyan) == 1);
    static_assert(static_cast<uint8_t>(DollType::kExy) == 2);

    // SELECT 名称映射：raw 0/2 → TYPE-A/B；raw 2/4/6 → Shotia/Leinyan/Exy；索引字 = (ship<<8)|doll。
    CHECK(ShipTypeFromRaw(0) == ShipType::kTypeA);
    CHECK(ShipTypeFromRaw(2) == ShipType::kTypeB);
    CHECK(ShipTypeFromRaw(0x00FF) == ShipType::kUnknown);
    CHECK(DollTypeFromRaw(2) == DollType::kShotia);
    CHECK(DollTypeFromRaw(4) == DollType::kLeinyan);
    CHECK(DollTypeFromRaw(6) == DollType::kExy);
    CHECK(DollTypeFromRaw(0) == DollType::kUnknown);
    {
        TestRam r;
        r.W16(addr::kSelectShip1, 0);
        r.W16(addr::kSelectShot1, 6);
        r.W16(addr::kSelectIndex1, 0x0002);
        PlayerState p = ReadPlayer(r.data(), Player::kP1);
        CHECK(p.ship_type == ShipType::kTypeA);
        CHECK(p.doll_type == DollType::kExy);
        CHECK(p.select_word == 0x0002);
        CHECK(p.select_ship_index == 0 && p.select_shot_index == 2);

        r.W16(addr::kSelectShip1, 2);
        r.W16(addr::kSelectShot1, 4);
        r.W16(addr::kSelectIndex1, 0x0101);
        p = ReadPlayer(r.data(), Player::kP1);
        CHECK(p.ship_type == ShipType::kTypeB);
        CHECK(p.doll_type == DollType::kLeinyan);
        CHECK(p.select_word == 0x0101);
        CHECK(p.select_ship_index == 1 && p.select_shot_index == 1);

        r.W16(addr::kSelectShip2, 0x00FF);
        r.W16(addr::kSelectShot2, 0x00FF);
        r.W16(addr::kSelectIndex2, 0xFFFF);
        const PlayerState p2 = ReadPlayer(r.data(), Player::kP2);
        CHECK(p2.ship_type == ShipType::kUnknown);
        CHECK(p2.doll_type == DollType::kUnknown);
        CHECK(p2.select_word == 0xFFFF);
    }

    // 二周目：guard + 只评估一侧 + 置位/晋级两套条件。
    {
        TestRam r;
        // P1 有残机 → 只评估 P1；P1 无伤无爆（continued=0）→ 置位且晋级。
        r.W16(addr::kLoop2FlagP1, 1);
        r.W16(addr::kLoop2FlagP2, 0);
        r.W16(addr::kGameScene, 1);
        r.W16(addr::kLoop2Flag, 0);
        r.W16(addr::kLoop2Gate, 0);
        r.W16(addr::kShips1, 2);
        r.W16(addr::kShips2, 0xFFFF);
        r.W16(addr::kContinued1, 0);
        r.W16(addr::kContinued2, 0);
        r.W16(addr::kShipsLost1, 0);
        r.W16(addr::kShipsLost2, 3);
        r.W16(addr::kBombsUsed1, 0);
        r.W16(addr::kBombsUsed2, 4);
        r.W16(addr::kBeeStages, 0);
        Loop2State l = ReadLoop2(r.data());
        CHECK(l.flag[0] == 1 && l.flag[1] == 0);
        CHECK(l.scene == 1 && l.loop2_flag == 0 && l.gate == 0);
        CHECK(l.guard_ok && l.evaluated_player == 0);
        CHECK(l.flag_set_branch_ok[0] && !l.flag_set_branch_ok[1]);
        CHECK(l.carry_branch_ok[0] && !l.carry_branch_ok[1]);
        CHECK(l.flag_set_expected[0] && !l.flag_set_expected[1]);
        CHECK(l.carry_expected[0] && !l.carry_expected[1]);

        // P1 无残机 → 评估 P2；P2 shipsLost=3/bombsUsed=4/beeStages=12：不置位但晋级。
        r.W16(addr::kShips1, 0xFFFF);
        r.W16(addr::kShips2, 2);
        r.W16(addr::kBeeStages, 12);
        l = ReadLoop2(r.data());
        CHECK(l.evaluated_player == 1);
        CHECK(!l.flag_set_branch_ok[1]);
        CHECK(l.carry_branch_ok[1]);
        CHECK(!l.flag_set_expected[0] && !l.flag_set_expected[1]);
        CHECK(!l.carry_expected[0] && l.carry_expected[1]);

        // 晋级条件三选一：shipsLost<=2 即可，即使 bombsUsed/beeStages 不满足；continued!=0 直接失败。
        r.W16(addr::kContinued2, 1);
        l = ReadLoop2(r.data());
        CHECK(!l.flag_set_branch_ok[1] && !l.carry_branch_ok[1]);
        CHECK(!l.carry_expected[1]);
        r.W16(addr::kContinued2, 0);
        r.W16(addr::kShipsLost2, 2);
        r.W16(addr::kBeeStages, 0);
        l = ReadLoop2(r.data());
        CHECK(l.carry_branch_ok[1] && l.carry_expected[1]);
        r.W16(addr::kBombsUsed2, 3);
        l = ReadLoop2(r.data());
        CHECK(l.carry_branch_ok[1]); // bombsUsed<=3

        // 前置门：scene==3 / loop2_flag!=0 / gate!=0 任一成立 → expected 全 false。
        r.W16(addr::kGameScene, 3);
        CHECK(!ReadLoop2(r.data()).guard_ok);
        CHECK(!ReadLoop2(r.data()).flag_set_expected[0] && !ReadLoop2(r.data()).flag_set_expected[1]);
        CHECK(!ReadLoop2(r.data()).carry_expected[0] && !ReadLoop2(r.data()).carry_expected[1]);
        r.W16(addr::kGameScene, 1);
        r.W16(addr::kLoop2Flag, 1);
        CHECK(!ReadLoop2(r.data()).guard_ok);
        r.W16(addr::kLoop2Flag, 0);
        r.W16(addr::kLoop2Gate, 1);
        CHECK(!ReadLoop2(r.data()).guard_ok);
        const Loop2State zl = ReadLoop2(nullptr);
        CHECK(zl.flag[0] == 0 && zl.flag[1] == 0 && !zl.guard_ok && zl.evaluated_player == 0);
    }

    // 每击伤害：beam +0x0E / beam 基础 +0x1C / aura +0x18 / other +0x18，分别读取并汇总。
    {
        TestRam r;
        r.W16(addr::kBeam1 + 0x00, 0x8201);
        r.W16(addr::kBeam1 + addr::kBeamOffDamage, 0x0096);
        r.W16(addr::kBeam1 + addr::kBeamOffFlag1A, 0x0096);
        r.W16(addr::kBeam1 + addr::kBeamOffBaseDamage, 0x0098);
        r.W16(addr::kLaserAura1 + 0x00, 0x8003);
        r.W16(addr::kLaserAura1 + addr::kAuraOffDamage, 0x0096);
        r.W16(addr::kLaserOther1 + addr::kOtherOffDamage, 0x0096);
        const LaserDamageState d = ReadLaserDamage(r.data(), Player::kP1);
        CHECK(d.beam_per_hit == 0x96);
        CHECK(d.beam_base == 0x98);
        CHECK(d.aura_per_hit == 0x96);
        CHECK(d.other_per_hit == 0x96);
        CHECK(d.total_per_hit == 0x1C2); // 3 × 150（三路重叠的名义总值）
        CHECK(d.beam_active && d.aura_active && !d.other_active);
        const LaserBeam bm = ReadLaserBeam(r.data(), Player::kP1);
        CHECK(bm.damage == 0x96 && bm.param_0e == 0x96 && bm.base_damage == 0x98);
        CHECK(ReadLaserAura(r.data(), Player::kP1).damage == 0x96);
        CHECK(ReadLaserOther(r.data(), Player::kP1).damage == 0x96);

        // old 默认 0x94：三路总值 3 × 148 = 444。
        TestRam ro;
        ro.W16(addr::kBeam1 + addr::kBeamOffDamage, 0x0094);
        ro.W16(addr::kBeam1 + addr::kBeamOffBaseDamage, 0x0094);
        ro.W16(addr::kLaserAura1 + addr::kAuraOffDamage, 0x0094);
        ro.W16(addr::kLaserOther1 + addr::kOtherOffDamage, 0x0094);
        const LaserDamageState od = ReadLaserDamage(ro.data(), Player::kP1);
        CHECK(od.beam_per_hit == 0x94 && od.aura_per_hit == 0x94 && od.other_per_hit == 0x94);
        CHECK(od.total_per_hit == 444);

        // P2 镜像地址
        TestRam r2;
        r2.W16(addr::kBeam2 + addr::kBeamOffDamage, 0x012C);
        r2.W16(addr::kLaserAura2 + addr::kAuraOffDamage, 0x00C8);
        r2.W16(addr::kLaserOther2 + addr::kOtherOffDamage, 0x0064);
        const LaserDamageState d2 = ReadLaserDamage(r2.data(), Player::kP2);
        CHECK(d2.beam_per_hit == 300 && d2.aura_per_hit == 200 && d2.other_per_hit == 100);
        CHECK(d2.total_per_hit == 600);
        const LaserDamageState zn = ReadLaserDamage(nullptr, Player::kP1);
        CHECK(zn.beam_per_hit == 0 && zn.aura_per_hit == 0 && zn.total_per_hit == 0);
    }

    // 双池扫描：只在活跃槽上统计状态位，同时保留全部槽的原始字段。
    {
        TestRam r;
        r.W16(addr::kDropPoolA + 1u * addr::kDropSize + 0x00, 0x8004);
        r.W16(addr::kDropPoolA + 2u * addr::kDropSize + 0x00, 0x9005);
        r.W16(addr::kDropPoolA + 3u * addr::kDropSize + 0x00, 0x7000); // 非活跃：不计入状态位统计
        r.W16(addr::kDropPoolB + 0u * addr::kDropSize + 0x00, 0x8804);
        r.W16(addr::kDropPoolB + 1u * addr::kDropSize + 0x00, 0x9084);
        r.W16(addr::kDropPoolB + 9u * addr::kDropSize + 0x00, 0x8000);
        const DropPoolsState d = ReadDropPools(r.data());
        CHECK(d.pool_a.slot_count == 70 && d.pool_b.slot_count == 10);
        CHECK(d.pool_a.active_count == 2 && d.pool_a.eaten_p1_count == 1);
        CHECK(d.pool_a.eaten_p2_count == 0 && d.pool_a.no_dispatch_count == 0);
        CHECK(d.pool_b.active_count == 3 && d.pool_b.eaten_p1_count == 1);
        CHECK(d.pool_b.eaten_p2_count == 1 && d.pool_b.no_dispatch_count == 1);
        CHECK(d.active_total == 5 && d.eaten_p1_total == 2);
        CHECK(d.eaten_p2_total == 1 && d.no_dispatch_total == 1);
        CHECK(d.pool_b.slots[0].word0 == 0x8804 && d.pool_b.slots[9].active);
        CHECK(d.pool_a.slots[3].word0 == 0x7000 && !d.pool_a.slots[3].active);
        const DropPoolsState zd = ReadDropPools(nullptr);
        CHECK(zd.active_total == 0 && zd.pool_a.active_count == 0 && zd.pool_b.active_count == 0);
        const DropPoolScan zs = ScanDropPool(nullptr, DropPool::kB);
        CHECK(zs.slot_count == 10 && zs.active_count == 0);
    }

    // 主/副 HP 便捷读取（只要主 HP 与两个副 HP）。
    {
        TestRam r;
        r.W32(addr::kBossHp, 0x00016C00u);
        r.W32(addr::kBossPart2Hp, 0x0000A000u);
        r.W32(addr::kBossPart3Hp, 0x00009000u);
        BossHp h = ReadBossHp(r.data());
        CHECK(h.main_hp == 0x16C00 && h.sub_hp[0] == 0xA000 && h.sub_hp[1] == 0x9000);
        CHECK(!h.main_exhausted);
        r.W32(addr::kBossHp, 0xFFFFFFFFu);
        h = ReadBossHp(r.data());
        CHECK(h.main_exhausted);
        const BossHp zh = ReadBossHp(nullptr);
        CHECK(zh.main_hp == 0 && zh.sub_hp[0] == 0 && zh.sub_hp[1] == 0 && !zh.main_exhausted);
    }

    // Time Remain = hyper timer；HIT 未重置前总分峰值 = 0x81B448。
    {
        TestRam r;
        r.W16(addr::kHyperTimer1, 0x095F);
        r.W16(addr::kHyperTimer2, 0x0800);
        r.W32(addr::kScoreBest, 0x00012340u);
        const PlayerState p1 = ReadPlayer(r.data(), Player::kP1);
        const PlayerState p2 = ReadPlayer(r.data(), Player::kP2);
        CHECK(p1.hyper.timer == 0x095F && p2.hyper.timer == 0x0800);
        const ScoreState s = ReadScores(r.data());
        CHECK(s.score_best == 0x00012340u);
        CHECK(ScoreDisplay(s.score_best) == 123400u);
    }
}

// ---------------------------------------------------------------------------
// 25. 数据表核对（选机表、炸弹初值表、弹速表）
// ---------------------------------------------------------------------------
void TestTables() {
    CHECK(tables::kShipSelectTable[0] == 0 && tables::kShipSelectTable[1] == 2);
    CHECK(tables::kShotSelectTable[0] == 2 && tables::kShotSelectTable[1] == 4 &&
          tables::kShotSelectTable[2] == 6);
    CHECK(tables::kBombStockTable[0] == 3 && tables::kBombStockTable[1] == 3);
    CHECK(tables::kBombStockTable[2] == 2 && tables::kBombStockTable[3] == 2);
    CHECK(tables::kBombStockTable[4] == 1 && tables::kBombStockTable[5] == 1);
    // P1 默认 shot raw 2 → 索引 0 → 3/3；P2 默认 shot raw 6 → 索引 4 → 1/1
    CHECK(tables::kBombStockTable[2 - 2] == 3);
    CHECK(tables::kBombStockTable[6 - 2] == 1);
    CHECK(addr::kBombTableNew == 0x2551FAu);
    CHECK(addr::kBombTableOld == 0x1547B6u);

    const uint16_t exp_new[34] = {
        1, 1, 1, 1, 1, 2, 2, 2, 2, 2, 3, 3, 3, 3, 3, 4, 4, 4, 4, 4,
        5, 5, 5, 5, 6, 6, 6, 6, 7, 7, 7, 7, 8, 8};
    const uint16_t exp_new_loop2[34] = {
        1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7,
        8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13, 14, 14};
    const uint16_t exp_old[34] = {
        1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 7, 8, 9, 10, 10, 10, 10, 10, 10,
        10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10};
    for (int i = 0; i < 34; ++i) {
        CHECK(tables::kBulletSpeedTableNew[i] == exp_new[i]);
        CHECK(tables::kBulletSpeedTableNewLoop2[i] == exp_new_loop2[i]);
        CHECK(tables::kBulletSpeedTableOld[i] == exp_old[i]);
    }
    // 单调不减；old 第 16 项起封顶 10
    for (int i = 1; i < 34; ++i) {
        CHECK(tables::kBulletSpeedTableNew[i] >= tables::kBulletSpeedTableNew[i - 1]);
        CHECK(tables::kBulletSpeedTableNewLoop2[i] >= tables::kBulletSpeedTableNewLoop2[i - 1]);
        CHECK(tables::kBulletSpeedTableOld[i] >= tables::kBulletSpeedTableOld[i - 1]);
    }
    for (int i = 15; i < 34; ++i) CHECK(tables::kBulletSpeedTableOld[i] == 10);
    CHECK(tables::kBulletSpeedTableNew[0] == 1);
    CHECK(tables::kBulletSpeedTableNew[33] == 8);
    CHECK(tables::kBulletSpeedTableNewLoop2[33] == 14);
    CHECK(tables::kBulletSpeedTableOld[14] == 10);
    // 表内最大/最小（boss.verify R1：new clamp 8/0xF，old 上限 10）
    CHECK(addr::kBulletSpeed == 0x812950u);

    // 版本枚举字面值
    static_assert(static_cast<uint8_t>(Version::Old) == 0);
    static_assert(static_cast<uint8_t>(Version::New) == 1);
    static_assert(static_cast<uint8_t>(Player::kP1) == 0);
    static_assert(static_cast<uint8_t>(Player::kP2) == 1);
    // 注：ReadBe8/16/32 不做空指针防护（文档已注明），因此 nullptr 测试只覆盖各状态访问器，不直接调用 ReadBe*。
}

} // namespace

int main() {
    TestAddressConstants();
    TestRawReads();
    TestVersion();
    TestBcd();
    TestBattery();
    TestSettings();
    TestSystem();
    TestDemo();
    TestHighScores();
    TestExtend();
    TestContinue();
    TestScoresAndBees();
    TestPlayerNewP1();
    TestPlayerAltAndOld();
    TestPlayerTwoPlayer();
    TestHyper();
    TestShots();
    TestBullets();
    TestEnemies();
    TestLasers();
    TestStageAndBoss();
    TestDrops();
    TestEntitiesAndFrame();
    TestNullSafety();
    TestConfirmedItems();
    TestTables();

    if (g_failures == 0) {
        std::printf("ddpdojblk_state_test: OK (%d checks)\n", g_checks);
        return 0;
    }
    std::printf("ddpdojblk_state_test: %d of %d checks FAILED\n", g_failures, g_checks);
    return 1;
}
