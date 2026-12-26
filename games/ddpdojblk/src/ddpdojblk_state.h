// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Kurt. Part of spelunkomp.
// ddpdojblk_state.h - 只读、按帧读取 DoDonPachi Dai-Ou-Jou Black Label（ddpdojblk）128 KB 工作 RAM 的状态视图。
//
// 自包含 C++20 头文件：只包含 <cstddef> 与 <cstdint>。下面每个字段的地址都来自地址地图研究并经独立复核
// （research/<key>.verify.md）；本文件只暴露复核状态为 confirmed 的地址与语义。证据缩写：
//   system.verify  = research/system.verify.md
//   tables.verify  = research/tables.verify.md
//   player.verify  = research/player.verify.md
//   scoring.verify = research/scoring.verify.md
//   entities.verify= research/entities.verify.md
//   boss.verify    = research/boss.verify.md
//   gap1..gap4.verify = research/gap1_boss_data.verify.md .. research/gap4_bee_pool.verify.md
// 帧号均为 RAM dump 帧号（headless 口径）；代码地址为 68000 程序地址（new = B 半 0x20xxxx 起，old = A 半 0x10xxxx 起）。
//
// 版本：
//   * old（白版）与 new（黑版）共用同一份工作 RAM 布局；运行时读版本字节 0x803811（0 = old，1 = new）。
//     版本字 0x803810（word）的低字节就是 0x803811；两版观测值分别为 0x0000 / 0x0001（system.verify C1）。
//   * 两版差异只在注释里逐条标注：扩展阈值默认值与表、高分表默认值、自机判定框数值、Hyper 等级上限、
//     激光默认每击伤害 0x0094/0x0096、Boss 扣血步长/阶段阈值/副部件初值、弹速表与公式、蜜蜂第二掉落池 0x817DC6、
//     以及数据表所在 ROM 地址（old/new 不同）。
//
// 故意不放进 API 的内容（rejected 或 inconclusive；详见 research/*.verify.md 与 ADDRESSES.md）：
//   * 0x80395B / 0x80395C：verified 为 credits 的影子缓存，不是 P2/P3 币数（system.verify R1，未暴露）。
//   * 0x81B4B0 / 0x81B4B6：P2 侧 2ND 表入口 0x286FB4 写入的槽；运行时恒 0，用途未解明（system.verify 未决 #10）。
//   * 0x8130D4（续关计时器）、0x81B57C/0x81B586（旁随计数）、0x8130CA/0x8130CE（stageCycle?/stageScroll?）、
//     0x81309C（语义 hypothesis）、0x81384E/0x813850（写者/取值 verified 但语义未命名）、
//     ship+0x06/+0x08/+0x0C/+0x18/+0x1A/+0x1E/+0x2E/+0x30/+0x38/+0x50..+0x60、attack+0x02/+0x04/+0x0A..
//     （数值 or 读写点 verified，语义 open/hypothesis）。
//   * 0x81293C / 0x81293E（“+2 计数”）：代码 addq.w #2 与取值 verified，但额外增量事件未定位（player.verify 未决）。
//   * 0x81308C：地址/写者（25FD94，old 15F102）/运行值与静态“==0 时自机弹威力按 3/4 折减（245162，old 144728）”verified；
//     但完整条件与 0x81308E 的区别未核实（STATE §10 标“不要依赖”）、两个输入 0x813112/0x813136 的含义 open（gap3.verify I7），
//     因此不作为具名字段暴露（相关静态事实只写在 kShotOffPower / ShotSlot::power 的注释里）。
//   * 0x81B64E/0x81B64F/0x81B6E0（hyper 杂项字节与 item 计数）：仅数值/代码，语义未定论（player.verify 未决）。
//   * 0x817F88 / 0x817F8A（P2 两个蜜蜂子计数）：仅静态路径，P2 吃蜂场景未实跑（gap4.verify 未决 I3）。
//   * 0x81B5EA 等 P2 连锁块字段：数值 verified 但字段语义 open（tables.verify 未决 #4、gap3.verify C13）。
//   * 0x812950 的完整公式：本文件只给已验证的原始字与数据表；old 版公式与 new 不同（boss.verify R1）。
//   * 0x813846 / 0x81384A 的“部件 2/3 HP”实体归属仍属 hypothesis，但地址/初值/递减本身已 verified（gap1.verify R1/I10）；
//     本文件按“副部件 HP”给出原始 long 并标注该保留意见。
//   * 0x8130FA 的 mode 7 瞬态之后是否还有其它瞬态、0x81B710 重装 9 后未刷新（gap2.verify 未决 I1）等机制解释：不写进 API。
//   * 0x81295E（激光段计数）与数组非零槽数在 omt 帧可能差 1（entities.verify C10），因此只给原始计数，不提供扫描相等断言。
//   * 敌弹计数 0x81B40C 在 4100 帧曾比 bit15 槽数大 1（new/old 皆然，entities.verify C5）：只给原始字。
//
// RAM 模型：`ram` 指向一份 128 KB 工作 RAM 的副本（CPU 0x800000..0x81FFFF），CPU 地址 A 的字节是
// ram[A - 0x800000]。68000 为大端：16 位 word / 32 位 long 都是高字节在前。所有函数纯只读，只在
// 0x800000..0x81FFFF 内取址。各状态读取函数（Read*、Is* 等）在 ram == nullptr 时返回零值 / false（不崩溃）；
// 底层 ReadBe8 / ReadBe16 / ReadBe32 / ReadBe16Signed 是裸指针读取，不做空指针检查（调用方须先确认 ram 非空）。
//
// 地址常量放在 `spelunk::dojblk::addr`，便于与 games/ddpdojblk 里的旧头文件（spelunk::ddpdojblk 命名空间，
// 直接定义 kShips / kShip1 等 k-名）同处包含而不冲突。
#pragma once

#include <cstddef>
#include <cstdint>

namespace spelunk::dojblk {

// ---------------------------------------------------------------------------
// 地址常量与常量值（全部 confirmed；注释给出证据）
// ---------------------------------------------------------------------------
namespace addr {

constexpr uint32_t kRamBase = 0x800000;
constexpr std::size_t kRamSize = 0x20000; // 128 KiB

// --- 版本（system.verify C1）---
constexpr uint32_t kVersionWord = 0x803810; // word: 0 = old，1 = new（new5000=0001，old5000=0000）
constexpr uint32_t kVersionByte = 0x803811; // byte: 0 = old，1 = new；= kVersionWord 低字节；无长字面量引用

// --- 电池 RAM 有效标记（system.verify C2；两版 dump 同为这两个值，代码 13C330/13C33E 比较）---
constexpr uint32_t kBatteryMark1 = 0x803800; // long
constexpr uint32_t kBatteryMark2 = 0x803804; // long
constexpr uint32_t kBatteryMark1Value = 0x36982136;
constexpr uint32_t kBatteryMark2Value = 0x76349621;

// --- 设置字节 0x803808..0x80380F（tables.verify #12：vtitle_new_2800 / vtitle_old_2900 默认 00 01 01 02 01 00 00 01）---
constexpr uint32_t kSettingCoinage = 0x803808;    // byte 0x00..0x12（0x12 = FREE PLAY），默认 0（菜单串 + 代码 23C76A 静态 verified；未逐档运行）
constexpr uint32_t kSettingContinue = 0x803809;   // byte 0 OFF / 1 ON，默认 1；两版 poke 0/1 行为 verified（system.verify C6）
constexpr uint32_t kSettingDemoSound = 0x80380A;   // byte 0/1，默认 1（仅静态 verified：菜单串 0x25842A + 2585B8 取串；静音行为未运行）
constexpr uint32_t kSettingChute = 0x80380B;      // byte 0 = 2 CHUTES SINGLE / 1 = 2 CHUTES MULTI / 2 = 1 CHUTE SINGLE，默认 2（仅静态 verified：菜单串 0x25846A + 2585DA 取串 + cmpi.b #$1；未逐档运行）
constexpr uint32_t kSettingDifficulty = 0x80380C; // byte 0 EASY / 1 NORMAL / 2 HARD / 3 VERY HARD，默认 1；poke 3 两版 verified（system.verify C8）
constexpr uint32_t kSettingExtend = 0x80380D;     // byte 0..3，默认 0；poke 1 两版 verified（system.verify C7）
constexpr uint32_t kSettingShipStock = 0x80380E;  // byte 0→2 机 / 1→3 / 2→4，默认 0；poke 2 两版 → 0x8130BE=4（system.verify C8）
constexpr uint32_t kSettingRapidFire = 0x80380F;  // byte 0 OFF / 1 FULL-AUTO，默认 1；poke 0 两版 verified（system.verify C8）
constexpr int kSettingCount = 8;

// 机数设置表（system.verify C8）：[2,3,4,0,1]；3/4 为表内未用项（原样返回，不解释为机数）
constexpr uint32_t kShipStockTableNew = 0x2600CE; // new 程序内表地址
constexpr uint32_t kShipStockTableOld = 0x15F43C; // old 程序内表地址

// --- 信用币（system.verify C5：new/old 投币序列逐帧相同 0→1→2→3→Start→2→投币→3）---
constexpr uint32_t kCredits = 0x80395A; // byte；Start 扣币代码 23D060（subq.b #1）

// --- 主模式（system.verify C3；2P 值见 tables.verify #1）---
constexpr uint32_t kMode = 0x80E3CA; // word，见 MainMode

// --- Attract 自动演示（system.verify C4；new 运行 verified，old 仅静态同构 15B94A/15BA1A/15BAC4）---
constexpr uint32_t kAttractIndex = 0x803928;   // word：演示序号 0→1→2（5900=1，11600=2）
constexpr uint32_t kDemoScriptFlag = 0x812E90; // word：0 = 记录/停止，1 = 播放脚本（3400..5000=1，11600=0）
constexpr uint32_t kDemoInputBits = 0x812E92;  // byte：脚本输入位（3500=0x05，4200=0x10）
constexpr uint32_t kDemoRemaining = 0x812E94;  // word：脚本剩余帧（3400=53，4200=5，5000=8，11650=25）
constexpr uint32_t kDemoScriptOffset = 0x812E96; // word：脚本字节偏移（+2/帧：3400=2，3500=6，4200=236，5000=410）
constexpr uint32_t kDemoScriptPtr = 0x812E98;  // long：脚本指针（3400/5000=0x00239FB8；11600/11650=0x0023AFB8）
constexpr uint32_t kDemoRecordPtr = 0x812E9C;  // long：演示记录指针（3400/5000=0x00300000；11600=0x00301000）

// --- 续关状态机（gap2.verify C1..C15；两版同址同时序）---
constexpr uint32_t kContinueAccepted = 0x813142; // word：mode 7 时 addq #1（26035A），mode 3 时 subq #1（260112）；1 = 已扣币受理
constexpr uint32_t kAliveWord = 0x81308E;       // word：存活玩家记录数 − 1；0xFFFF = 全员死亡（25FD94..25FD9E）；0 = 尚未统计/复活后
constexpr uint32_t kContinueRequest = 0x8130D2; // word：1 = 有续关请求（25FD82），0 = 无（25FD8C）；无输入耗尽后仍 1（5650 帧）
constexpr uint32_t kTaskMode1 = 0x8130FA;       // word：P1 任务 mode 记录首字；瞬态 7（5251，两版）与 8（Shot 触发，new）实跑；常态 0
constexpr uint32_t kTaskMode2 = 0x81311E;       // word：P2 任务 mode 记录首字（25FF38 在 d0!=0 时写 0x81311E）
constexpr uint32_t kContinueShipsPtr1 = 0x813102; // long：P1 记录 +8，实跑 0x008130BE
constexpr uint32_t kContinueShipsPtr2 = 0x813126; // long：P2 记录 +8，实跑 0x008130C0（笔记旧写的 0x813100 有误，gap2.verify R4）
constexpr uint32_t kContinueWord10E = 0x81310E; // word：全程 0x0002（gap2.verify C13 记为“A3/机型”，语义 hypothesis，仅常量值 verified）
constexpr uint32_t kContinueOverlay1 = 0x81B706; // word：文本/覆盖层状态机 3→4→0（5250=3，5252=4，5253=0；P1）
constexpr uint32_t kContinueSeconds1 = 0x81B710; // byte：续关屏显示秒 0..9（5250=6，r7 序列 5→3→2→0）；P1
constexpr uint32_t kTaskPool = 0x80E240;        // 任务池基址（241298 按 0x50 步长扫 +0x4C）
constexpr int kTaskStride = 0x50;
constexpr uint32_t kContinueTask = 0x80E330;    // 续关任务记录 = kTaskPool + 3 * kTaskStride（与 241298 扫描对应）
constexpr int kTaskOffKind = 0x00;    // word：0x800D 续关倒计时任务 / 0x800B 复用后的新任务 / 0x8004 关闭续关时任务
constexpr int kTaskOffState = 0x02;   // byte：0x01 → 0x02
constexpr int kTaskOffActive = 0x03;  // byte：0x01 活动 / 0x00 结束
constexpr int kTaskOffSeconds = 0x04; // byte：倒计时秒（5250=6，5252 重装 9）
constexpr int kTaskOffFrames = 0x05;  // byte：倒计时帧（5250=0x16，5251=0x15，5252 重装 0x3C）
constexpr int kTaskOffWord14 = 0x14;  // word：仅记值（5250=0x0001，5253 复用后=0x0004；gap2.verify 实跑）

// --- 高分表（system.verify C9/C10；布局 0x803824..0x8038B9，总分 0x8038BA）---
constexpr uint32_t kHighScores = 0x803824;       // 5 × long，BCD×10
constexpr uint32_t kHighScoreNames = 0x803838;   // 5 × 12 字节（3 × long，低字节为字符码）
constexpr uint32_t kHighScoreAttrs = 0x803874;   // 7 行 × 5 word，行距 0x0A
constexpr int kHighScoreCount = 5;
constexpr int kHighScoreNameLongs = 3;
constexpr int kHighScoreAttrRows = 7;
constexpr int kHighScoreAttrStride = 0x0A;
constexpr uint32_t kHighScoreAttrLoop = 0x803874;      // A0：0x813098（两玩家同）
constexpr uint32_t kHighScoreAttrStage = 0x80387E;     // A1：0x813092（两玩家同）
constexpr uint32_t kHighScoreAttrShip = 0x803888;      // A2：P1 0x813084 / P2 0x813086+4（值域 0..2 P1、4..6 P2，解释 hypothesis）
constexpr uint32_t kHighScoreAttrShot = 0x803892;      // A3：P1 0x813088 / P2 0x81308A（值 2/4/6，解释 hypothesis）
constexpr uint32_t kHighScoreAttrChainBest = 0x80389C; // A4：0x81B632 / 0x81B634
constexpr uint32_t kHighScoreAttrContinued = 0x8038A6; // A5：0x81B49A / 0x81B49E（0..9 饱和计数）
constexpr uint32_t kHighScoreAttrSort = 0x8038B0;      // A6：排序键（写者 287D0E，含义 open）
constexpr uint32_t kHighScorePendingMark = 0x000000FF; // 新上榜姓名首 long：0xFF（P1）/ 0xFE（P2，记录构造 287C7E）
constexpr uint32_t kHighScoreEnd = 0x8038BA;           // = kHighScoreAttrs + 7 * 0x0A（高分表尾，game.cfg score_table 终点）

// --- Extend 阈值（system.verify C7/R4/R5；scoring.verify C5）---
constexpr uint32_t kExtendThreshold1 = 0x81B4AC; // long BCD：P1 本局下一次 1UP 阈值（1ST→2ND 后更新；默认 new 02000000 / old 01000000）
constexpr uint32_t kExtendTableOffset = 0x81B4B4; // word：= 4 × 0x80380D（P1 所选表内 long 偏移；poke 1 → 4）
constexpr uint32_t kExtendInitTableNew = 0x2883FE; // new 1ST 表（4 long）
constexpr uint32_t kExtendStepTableNew = 0x28840E; // new 2ND 增量表（4 long）
constexpr uint32_t kExtendInitTableOld = 0x186F3C; // old 1ST 表（4 long）
constexpr uint32_t kExtendStepTableOld = 0x186F4C; // old 2ND 增量表（4 long）
constexpr uint32_t kExtendNoMore = 0xFFFFFFFF;     // 档 3 哨兵

// --- 关卡 / 难度 / Boss 全局（boss.verify C1..C12；gap1.verify C1..C14）---
constexpr uint32_t kStage = 0x813092;      // word：0..4（kSetStage 25FD0C new / 15F07A old；new 13000=1、25600=2；old start_stage=2 → 2）
constexpr uint32_t kStageX2 = 0x813094;    // word：= stage × 2（派生）
constexpr uint32_t kStageX4 = 0x813096;    // word：= stage × 4（派生）
constexpr uint32_t kLoop2Flag = 0x813098;  // word：二周目标记（poke=1：rank 上限 0xFF/0xF8、弹速改用二周目表、Boss 脚本写 0x81B418；语义名为 hypothesis）
constexpr uint32_t kGameScene = 0x813090;  // word：游戏场景/状态，实跑游戏内=1；0x290232 cmpi.w #$3 为二周目判定跳过条件（语义名保留 hypothesis，数值 verified）
constexpr uint32_t kLoop2FlagP1 = 0x812948; // word：P1 二周目激活标记（0x29029C move.w #$1；实跑 stage5 清关置 1 verified）
constexpr uint32_t kLoop2FlagP2 = 0x81294A; // word：P2 二周目激活标记（同上；P1 有残机时只评估 P1）
constexpr uint32_t kLoop2Gate = 0x80393A;   // word：二周目判定前置门，非 0 跳过（静态 verified；语义 open）
constexpr uint16_t kLoop2BeeStagesMin = 0x0C; // word：beeStages >= 12 条件（0x2902A0 cmpi.w #$C）
constexpr uint16_t kLoop2ShipsLostMax = 2;    // shipsLost <= 2
constexpr uint16_t kLoop2BombsUsedMax = 3;    // bombsUsed <= 3
constexpr uint32_t kBossOn = 0x8130F8;     // word：Boss 相位位图；new 9800=0x0501→10100=0x1701→11980=0xD701→12507=0xCF01→12616=0xCF19→12859=0xCF1D→12878=0xCF1F→12911=0x0000；old 11900=0x1701→…→13137=0xCF1F→13170=0x0000（stage 1 另有 20600=0x0500→21100=0x0501；gap1/boss.verify C4/C3）
constexpr uint32_t kBossDefeated = 0x812972; // word：击破置 1（new 12507 / old 12892），下一阶段清 0（new 12914 / old 13173）
constexpr uint32_t kGameRank = 0x81309E;   // word：动态难度（2608D2 new / 15FC26 old；base(stage,difficulty) + frames>>8 + max(hyperRank)<<4，封顶 0xF0 / 0xFF）
constexpr uint32_t kBulletSpeed = 0x812950; // word：敌弹速度档（new 0x252BD0 例程；old 0x15222A 例程，公式/表/上限均不同，见 boss.verify R1）
constexpr uint32_t kFramesPlayed = 0x8130C6; // long：本局帧计数（Boss 击破演出期间暂停；3600=141，4000=541）
constexpr uint32_t kRankTablePtr = 0x81315C; // long：当前 rank 基础表指针（new 默认 0x260874；old 默认 0x15FBC8）
constexpr uint32_t kRankTableSel = 0x813160; // word：短表差值（0 / 1 / 2；EASY 为 -1 的 0xFFFF）
constexpr uint32_t kRankTableNew = 0x260886; // new 4 个 long 基础表指针
constexpr uint32_t kRankTableOld = 0x15FBDA; // old 4 个 long 基础表指针
constexpr uint32_t kRankShiftNew = 0x260896; // new 4 个 word：ffff,0000,0001,0002
constexpr uint32_t kRankShiftOld = 0x15FBEA; // old 同内容短表
constexpr uint32_t kBossHp = 0x813842;         // long：Boss 本体 HP（a5+0x16，a5 = 0x81382C；满值 0x16C00；≤ -1 → 0xD701）
constexpr uint32_t kBossPart2Hp = 0x813846;    // long：副部件 HP（a5+0x1A；初值 new 0xA000 / old 0x9000；递减至 0xFFFFFFFF）
constexpr uint32_t kBossPart3Hp = 0x81384A;    // long：副部件 HP（a5+0x1E；初值 new 0xA000 / old 0x9000）
constexpr uint32_t kBossHpPointer = 0x81B62A;  // long：Boss 战期间 = 0x00813842，击破后清 0（new 12912 / old 13171）
constexpr uint32_t kBossHpUnit = 0x81B626;     // long：阶段阈值（stage 0 = 0x1A0 两版；各关 init 常量 old/new 不同，静态表见 gap1.verify C6）
constexpr uint32_t kBossContext = 0x81382C;    // 波次表第 16 项（= kWaveTable + 16 * kWaveStride）；Boss HP 位于 +0x16
constexpr uint32_t kWaveTable = 0x81332C;      // 波次表 58 × 0x50（0x81332C..0x81454C；清零例程 26331E 清 0x81332C..0x816B79）
constexpr int kWaveCount = 58;
constexpr int kWaveStride = 0x50;
constexpr uint32_t kBossHpMax = 0x16C00;
constexpr uint32_t kBossHpPointerValue = 0x00813842;
constexpr uint32_t kBossHpUnitStage0 = 0x1A0;
constexpr uint32_t kBossHitNew = 0x98;      // 每次 hit 扣 0x98（new，294B3A）
constexpr uint32_t kBossHitOld = 0x96;      // old 扣 0x96（193592 区）
constexpr uint16_t kBossPhaseThresholdNew = 0x48CC; // 阶段阈值（new 294B56）
constexpr uint16_t kBossPhaseThresholdOld = 0x6D33; // 阶段阈值（old 1935AE）
constexpr uint32_t kBossPartHpInitNew = 0xA000;     // 5848 脚本数据 2927F6
constexpr uint32_t kBossPartHpInitOld = 0x9000;     // old 1911EA

// --- 敌弹（entities.verify C2..C5）---
constexpr uint32_t kMoreBullets = 0x81B414;     // 4 个 word（414/416/418/41A）：按链递增 70/110/160/190/210 槽
constexpr uint32_t kMoreBullets1 = 0x81B414;    // 非 0 → 110 槽
constexpr uint32_t kMoreBullets2 = 0x81B416;    // 且在 414 非 0 的前提下非 0 → 160 槽
constexpr uint32_t kMoreBullets3 = 0x81B418;    // 且 414/416 均非 0 时非 0 → 190 槽（Boss 脚本仅二周目写）
constexpr uint32_t kMoreBullets4 = 0x81B41A;    // 四个均非 0 → 210 槽
constexpr uint32_t kBulletPool = 0x817F8C;      // 敌弹数组基址，记录 0x40 字节
constexpr int kBulletSize = 0x40;
constexpr int kBulletBaseSlots = 70;
constexpr int kBulletMaxSlots = 210;            // kBulletPool + 210 * 0x40 == kBulletActiveCount（数组恰好顶到计数字）
constexpr uint32_t kBulletActiveCount = 0x81B40C; // word：本帧处理的活跃子弹数；4100 帧 new/old 均曾比 bit15 槽数大 1
constexpr uint32_t kBulletHitFlag = 0x80FA7E;   // word：本帧自机弹命中任一子弹 → 1（245A4A）；未命中 0
constexpr uint16_t kBulletSkipMask = 0x0051;    // 记录 byte0 的跳过掩码（245A3A moveq #$51）；byte0 & 0x51 != 0 不测试
constexpr uint16_t kBulletHitBit = 0x0010;      // 记录 byte0 的“本帧已命中”位（245A44 or.b #$10）；word0 0x8000→0x9000

// --- 敌机（entities.verify C6..C8；gap1.verify C7..C9）---
constexpr uint32_t kEnemyPool = 0x81459C;       // 空中敌池：100 槽 × 0x20（0x81459C..0x81521B）
constexpr int kEnemySlots = 100;
constexpr int kEnemySize = 0x20;
constexpr uint32_t kGroundEnemyPool = 0x81521C; // 地面/Boss 池：50 槽 × 0x20（= kEnemyPool + 100 * 0x20）
constexpr int kGroundEnemySlots = 50;
constexpr uint32_t kEnemyCountAir = 0x815E9E;   // word：空中活跃敌数（28/28 dump 与 100 槽 bit15 槽数恒等）
constexpr uint32_t kEnemyCountGround = 0x815EA0; // word：地面活跃敌数（28/28 dump 与 50 槽 bit15 槽数恒等）
constexpr int kEnemyOffWord0 = 0x00;     // word：bit15 = 槽占用；bit0 = 撞机判定；bit13 (0x2000) = 可被自机弹命中
constexpr int kEnemyOffX = 0x02;         // word（1/64 px）
constexpr int kEnemyOffY = 0x04;         // word
constexpr int kEnemyOffPointer = 0x0A;   // long（图/数据指针，如 0x001BCA34 / 0x001727C4；可非对齐）
constexpr int kEnemyOffBoxRight = 0x10;  // word：右边界 = x + [+0x10]
constexpr int kEnemyOffBoxLeft = 0x12;   // word：左边界 = x - [+0x12]
constexpr int kEnemyOffBoxDown = 0x14;   // word：下边界 = y + [+0x14]
constexpr int kEnemyOffBoxUp = 0x16;     // word：上边界 = y - [+0x16]
constexpr int kEnemyOffHp = 0x18;        // word（有符号）：扣到 <0 即死；Boss 本体该字为受击量（0x7FFF 基准）
constexpr uint16_t kEnemyFlagBodyHit = 0x0001;
constexpr uint16_t kEnemyFlagShootable = 0x2000;
constexpr uint16_t kEnemyFlagActive = 0x8000;
constexpr uint32_t kBossBodySlot = 0x81523C; // 地面池槽 1（0x81521C + 0x20）；Boss 本体记录（gap1.verify C9）

// --- 自机弹（player.verify §3；entities.verify C9；gap3.verify C7）---
constexpr uint32_t kShots1 = 0x810572; // P1：36 槽 × 0x30
constexpr uint32_t kShots2 = 0x810C32; // P2：36 槽 × 0x30（= kShots1 + 36 * 0x30）
constexpr int kShotSlots = 36;
constexpr int kShotSize = 0x30;
constexpr int kShotOffWord0 = 0x00;     // word：bit15 活跃（0x8000）
constexpr int kShotOffX = 0x02;         // word
constexpr int kShotOffY = 0x04;         // word
constexpr int kShotOffBoxRight = 0x10;  // word：右边界 = x + [+0x10]
constexpr int kShotOffBoxLeftWidth = 0x12; // word：左边界 = 右边界 - [+0x12]（244F22）
constexpr int kShotOffBoxDown = 0x14;   // word：下边界 = y + [+0x14]
constexpr int kShotOffBoxUpHeight = 0x16; // word：伤害循环上边界 = 下边界 - 2 × [+0x16]（24512C/24512F 连减两次；old 144702/144706 同）
constexpr int kShotOffPower = 0x18;     // word（有符号）：威力/穿透；<0 跳过（245140 bmi）；0x81308C==0 时 ×3/4（静态 verified）
constexpr uint16_t kShotFlagActive = 0x8000;

// --- 激光（player.verify §4；entities.verify C1/C10/C11）---
constexpr uint32_t kBeam1 = 0x811EF2;   // P1 beam 记录，0x20 字节（P2 beam2 = 0x811F12 = kBeam1 + 0x20）
constexpr uint32_t kBeam2 = 0x811F12;
constexpr int kBeamSize = 0x20;
constexpr uint32_t kLaserOther1 = 0x811802; // P1 other 记录（P2 0x811E02）
constexpr uint32_t kLaserOther2 = 0x811E02;
constexpr uint32_t kLaserAura1 = 0x811892;  // P1 aura 记录（与 0x8112F2 槽 30 同址；P2 0x811E92）
constexpr uint32_t kLaserAura2 = 0x811E92;
constexpr uint32_t kLaserExtraA1 = 0x811F32; // P1 附加 A 记录（= kBeam2 + 0x20；P2 0x811F52）
constexpr uint32_t kLaserExtraA2 = 0x811F52;
constexpr uint32_t kLaserSegment1 = 0x8112F2; // P1 附加 B 数组：32 槽 × 0x30（= kShots2 + 36 * 0x30）
constexpr uint32_t kLaserSegment2 = 0x8118F2; // P2 附加 B 数组（= kLaserSegment1 + 32 * 0x30 = kBeam1）
constexpr int kLaserSegmentSlots = 32;
constexpr int kLaserSegmentSize = 0x30;
constexpr uint32_t kLaserSegmentCount = 0x81295E; // word：0x8112F2 / 0x8118F2 中 word0 != 0 的槽数（分派前累加）
constexpr uint16_t kLaserParamOld = 0x0094; // old：生成公式写入 beam +0x0E/+0x1C 与 aura/other +0x18 的默认每击伤害 0x0094
constexpr uint16_t kLaserParamNew = 0x0096; // new：同位置默认 0x0096（实跑 5000 可升到 0x0098）
constexpr int kBeamOffDamage = 0x0E;      // word：beam 每击伤害（本帧由 +0x1C 经 hyper/0x81309C 计算，2453FA 写回；碰撞用 2454EE sub.w d5）
constexpr int kBeamOffFlag1A = 0x1A;      // word：非 0 时允许 hyper 对带 bit1 的敌人翻倍（静态 verified）
constexpr int kBeamOffBaseDamage = 0x1C;  // word：beam 基础每击伤害（254D06 由 0x24A824 表写入；每帧 24CE26 复制到 +0x0E）
constexpr int kAuraOffDamage = 0x18;      // word：aura 每击伤害（245300 sub.w d5；hyper 时 ×2，0x81308C==0 时折半）
constexpr int kOtherOffDamage = 0x18;     // word：other 每击伤害（245250 sub.w d5；0x81308C==0 时折半）

// --- 自机记录（player.verify §1/§2；gap3.verify C4/C5/C9/C11/C12）---
constexpr uint32_t kShip1 = 0x8103E6;   // P1 ship 记录基址，长 0x62
constexpr uint32_t kShip2 = 0x810448;   // P2 ship 记录基址（= kShip1 + 0x62）
constexpr int kShipStride = 0x62;
constexpr uint32_t kAttack1 = 0x8104AA; // P1 attack 记录（= kShip1 + 2 * 0x62），长 0x64
constexpr uint32_t kAttack2 = 0x81050E; // P2 attack 记录（= kAttack1 + 0x64），长 0x64
constexpr int kAttackSize = 0x64;
constexpr int kShipOffFlags = 0x00;     // word：0x8000 飞行中；0x8001 hyper 中；0x9000 命中标记/爆弹后；0xC0C0/0xC000 爆弹；0x0500 死亡瞬态
constexpr int kShipOffX = 0x02;         // word（1/64 px）
constexpr int kShipOffY = 0x04;         // word
constexpr int kShipOffBoxRight = 0x10;  // word：右边界 = x + [+0x10]
constexpr int kShipOffBoxLeft = 0x12;   // word：左边界 = x - [+0x12]
constexpr int kShipOffBoxDown = 0x14;   // word：下边界 = y + [+0x14]
constexpr int kShipOffBoxUp = 0x16;     // word：上边界 = y - [+0x16]
constexpr int kShipOffBombs = 0x24;     // byte：剩余炸弹
constexpr int kShipOffBombStock = 0x25; // byte：炸弹上限（bomb 时不变；由 +0x5A 查表 0x2551FA/old 0x1547B6；获取时递增）
constexpr int kShipOffSafeFrames = 0x3E; // byte：safeFrames（25325E/253278 写 0x50，btst #2 0x8130F8 时写 0x78；实跑 vn4000=0x32，two_new5000 P2=0xC2）
constexpr int kShipOffLaserOn = 0x3F;   // byte：laser 按住 1 / 未按 0（仅 P1 0x810425 verified；P2 0x810487 未独立验证）
constexpr int kShipOffSelectShipRaw = 0x58; // word：出生时写入 0x813084 / 0x813086（0 或 2）
constexpr int kShipOffSelectShotRaw = 0x5A; // word：出生时写入 0x813088 / 0x81308A（2/4/6）
constexpr uint16_t kShipFlagInFlight = 0x8000;
constexpr int kAttackOffWord0 = 0x00;   // word：0xF007（laser）/ 0x8003（Shot）/ 0x0000（死亡）；位义 open，仅记值
constexpr int kAttackOffShipX = 0x22;   // word：与 ship x 同步（P1 实跑 verified）
constexpr int kAttackOffShipY = 0x24;   // word：与 ship y 同步
// 选机全局（gap3.verify C9/C12）
constexpr uint32_t kSelectShip1 = 0x813084; // word：P1 机种 raw {0, 2}
constexpr uint32_t kSelectShip2 = 0x813086; // word：P2 机种 raw {0, 2}；1P 时为 0x00FF
constexpr uint32_t kSelectShot1 = 0x813088; // word：P1 弹种 raw {2, 4, 6}
constexpr uint32_t kSelectShot2 = 0x81308A; // word：P2 弹种 raw {2, 4, 6}；1P 时为 0x00FF
constexpr uint32_t kSelectIndex1 = 0x813008; // word：字节 0 = 机种索引（0x813008），字节 1 = 弹种索引（0x813009）
constexpr uint32_t kSelectIndex2 = 0x813018; // word：字节 0 = 机种索引（0x813018），字节 1 = 弹种索引（0x813019）；1P 时 0xFFFF
constexpr uint32_t kSelectShipTable = 0x25D986; // 字节表 {0x00,0x00,0x00,0x02}（ship {0,2}）
constexpr uint32_t kSelectShotTable = 0x25D98A; // 字节表 {0x00,0x02,0x00,0x04,0x00,0x06}（shot {2,4,6}）
constexpr uint16_t kSelectAbsent = 0x00FF;  // 1P 时 P2 选机 raw 字
constexpr uint16_t kSelectIndexAbsent = 0xFFFF; // 1P 时 P2 选机索引字
// 炸弹初值表（gap3.verify C12）：按 (shot raw - 2) 索引，[3,3,2,2,1,1] → P1 shot2 = 3/3，P2 shot6 = 1/1
constexpr uint32_t kBombTableNew = 0x2551FA;
constexpr uint32_t kBombTableOld = 0x1547B6;
// 残机 / 计数
constexpr uint32_t kShips1 = 0x8130BE; // word：P1 残机；新局 2；无游戏 0xFFFF；上限 0x14（25310E）；低字节 0x8130BF = 原 ddpdojblk.h kShips
constexpr uint32_t kShips2 = 0x8130C0; // word：P2 残机；1P 时 0xFFFF
constexpr uint16_t kShipsNone = 0xFFFF;
constexpr uint16_t kShipsMax = 0x14;
constexpr uint32_t kShipsLost1 = 0x812938; // word：P1 失机数（clear 25FFE6 / old 15F354）
constexpr uint32_t kShipsLost2 = 0x81293A; // word：P2
constexpr uint32_t kBombsUsed1 = 0x812940; // word：P1 放炸弹次数，上限 0x63（24993E cmpi.w #$63）；bomb 后 +1（24994A）
constexpr uint32_t kBombsUsed2 = 0x812942; // word：P2（上限 0x63，24998E）
constexpr uint16_t kBombsUsedMax = 0x63;
constexpr uint32_t kContinued1 = 0x81B49A; // word：P1 续关次数 0..9 饱和（287238 cmpi #$9；复活实跑 6600 0→1）
constexpr uint32_t kContinued2 = 0x81B49E; // word：P2（28725E）
constexpr uint16_t kContinuedMax = 9;

// --- 得分 / 连击（scoring.verify C1..C11）---
constexpr uint32_t kScore1 = 0x81B440;     // long BCD×10（HUD 显示 = BcdToUint(值) × 10）
constexpr uint32_t kScore2 = 0x81B444;     // long BCD×10
constexpr uint32_t kScoreBest = 0x81B448;  // long BCD×10：HIT 未重置前的总分峰值（链断前最高总分；跨 P1/P2 取大、只增不减；new 2P 5000=0x8413 = P2）
constexpr uint32_t kChain1 = 0x81B5DA;     // word BCD：P1 当前连击（new/old 同址）
constexpr uint32_t kChain2 = 0x81B604;     // word BCD：P2 当前连击（tables.verify #7）
constexpr uint32_t kChainBest1 = 0x81B632; // word BCD：P1 最大连击（2863B4..2863C2 取 max）
constexpr uint32_t kChainBest2 = 0x81B634; // word BCD：P2 最大连击（185112..185120）
constexpr uint32_t kChainGauge1 = 0x81B5C0; // word 二进制：P1 连击槽，满 0x38，每帧 -1（scoring.verify C7）
constexpr uint16_t kChainGaugeFull = 0x38;

// --- Hyper（player.verify §5；gap3.verify C11；boss.verify C6/R1）---
constexpr uint32_t kHyperActive1 = 0x81B63E; // word 0/1：P1 hyper 激活（285A30 写 1；hyp2 4510/4550/4700=1）
constexpr uint32_t kHyperTimer1 = 0x81B642;  // word：P1 Time Remain（hyper timer；拾取装入 0x95F，每帧 -2：285AEA）
constexpr uint32_t kHyperRank1 = 0x81B646;   // word：P1 hyper rank（每次激活 +stock；上限 new 0x23 / old 0x0F；失机 >>2；×16 计入 gameRank）
constexpr uint32_t kHyperGauge1 = 0x81B64A;  // word：P1 hyper 槽，满 0x95F（new4000=0x34，old4000=0x1A）
constexpr uint32_t kHyperLevel1 = 0x81B654;  // word，低字节 0x81B655 有效（与 word 同值于全部 dump）
constexpr uint32_t kHyperOn1 = 0x81B658;     // word，低字节 0x81B659 有效
constexpr uint32_t kHyperStock1 = 0x81B65C;  // word，低字节 0x81B65D 有效：hyper 库存，最大 5
constexpr uint32_t kHyperActive2 = 0x81B640; // P2 镜像（new + old 2P hyper 实跑 verified）
constexpr uint32_t kHyperTimer2 = 0x81B644;
constexpr uint32_t kHyperRank2 = 0x81B648;
constexpr uint32_t kHyperGauge2 = 0x81B64C;
constexpr uint32_t kHyperLevel2 = 0x81B656;
constexpr uint32_t kHyperOn2 = 0x81B65A;
constexpr uint32_t kHyperStock2 = 0x81B65E;
constexpr uint16_t kHyperGaugeFull = 0x95F;
constexpr uint16_t kHyperRankCapNew = 0x23; // new 285A68 cmpi.w #$23
constexpr uint16_t kHyperRankCapOld = 0x0F; // old 1846C2 cmpi.w #$F
constexpr uint16_t kHyperStockMax = 5;      // 28768C cmpi.w #$5

// --- 蜜蜂 / 掉落池（gap4.verify C1..C16；110 份 new/old dump 实测）---
constexpr uint32_t kBees = 0x817F80;         // word：已吃蜂数（+1 写者 27FBF4；new 4800→9000 序列 1,2,3,4）
constexpr uint32_t kBeeStages = 0x817F82;    // word：+4 门控（27FC0C：Bees 恰为 10 且 d3==0；poke 9→吃 1 → 4）；0x2902A0 cmpi #$C 为二周目门槛（静态）
constexpr uint32_t kBeeRewardA1 = 0x817F84;  // word：P1 奖励计数 A（吃 0x8008/0x800C 递增，上限 0x3E7，结算 ×20；P2 镜像 0x817F88 仅静态，未暴露）
constexpr uint32_t kBeeRewardB1 = 0x817F86;  // word：P1 奖励计数 B（state 0 边吃 +1 静态 verified，上限 0x3E7，结算 ×10；实跑 110 dump 恒 0）
constexpr uint32_t kBeeActiveDrops = 0x817F7E; // word：两池活动记录计数（= 0x8171BE 70 槽 + 0x817DC6 10 槽 word0 != 0；110 dump 0 失配）
constexpr uint16_t kBeeRewardCap = 0x3E7;    // 27FE30 / 27F9EE cmpi.w #$3E8 → 写 0x3E7
constexpr uint16_t kBeeLoop2Gate = 12;       // 0x2902A0 cmpi.w #$C（仅静态；未动态触发）
constexpr uint32_t kDropPoolA = 0x8171BE;    // 掉落池 A：70 槽 × 0x2C（two/new and old 共用；old 的 0x8004 记录也在此池）
constexpr int kDropPoolASlots = 70;
constexpr uint32_t kDropPoolB = 0x817DC6;    // 掉落池 B：10 槽 × 0x2C（= kDropPoolA + 70 * 0x2C）；仅 new 有（old 无字面量、恒 0）
constexpr int kDropPoolBSlots = 10;
constexpr int kDropSize = 0x2C;
constexpr int kDropOffWord0 = 0x00;     // word：bit15 占用；bit12 (0x1000) = P1 吃；bit11 (0x0800) = P2 吃；bit7 (0x0080) = 不派发
constexpr int kDropOffX = 0x02;         // word：位置 long +0x02 的高字（1/64 px）
constexpr int kDropOffY = 0x04;         // word：位置 long +0x02 的低字
constexpr int kDropOffPicture = 0x0A;   // long：图号（0x8004 闪烁 0x001BCA34 / 0x001BCA80；0x8008 0x001BE2CC+0x24k）
constexpr int kDropOffFlash = 0x18;     // word：闪烁计数 0/1/2 循环（27FC94..27FCA0：1→0→2）
constexpr int kDropOffWord1E = 0x1E;    // word：类型初始化值（0x8004 为 0x9601，写者 280CEE / old 17FD72）
constexpr int kDropOffEmitter = 0x28;   // long：精灵发射例程指针（new 0x23D762/0x23D816；old 0x13DAB0/0x13DB64）
constexpr uint16_t kDropFlagEatenP1 = 0x1000;
constexpr uint16_t kDropFlagEatenP2 = 0x0800;
constexpr uint16_t kDropFlagNoDispatch = 0x0080;

// 编译期布局自检（这些等式全部来自 verified 地址；测试里也会再断言一次）
static_assert(kVersionByte == kVersionWord + 1, "version byte is the low byte of the version word");
static_assert(kSettingRapidFire == kSettingCoinage + 7, "settings block 0x803808..0x80380F");
static_assert(kHighScores + kHighScoreCount * 4 == kHighScoreNames, "score table then name blocks");
static_assert(kHighScoreNames + kHighScoreCount * 12 == kHighScoreAttrs, "name blocks then attr arrays");
static_assert(kHighScoreAttrs + kHighScoreAttrRows * kHighScoreAttrStride == kHighScoreEnd, "high score table end 0x8038BA");
static_assert(kHighScoreAttrStage == kHighScoreAttrLoop + kHighScoreAttrStride, "A1");
static_assert(kHighScoreAttrShip == kHighScoreAttrStage + kHighScoreAttrStride, "A2");
static_assert(kHighScoreAttrShot == kHighScoreAttrShip + kHighScoreAttrStride, "A3");
static_assert(kHighScoreAttrChainBest == kHighScoreAttrShot + kHighScoreAttrStride, "A4");
static_assert(kHighScoreAttrContinued == kHighScoreAttrChainBest + kHighScoreAttrStride, "A5");
static_assert(kHighScoreAttrSort == kHighScoreAttrContinued + kHighScoreAttrStride, "A6");
static_assert(kShip2 == kShip1 + kShipStride, "ship records are 0x62 apart");
static_assert(kAttack1 == kShip1 + 2 * kShipStride, "attack1 follows P2 ship");
static_assert(kAttack2 == kAttack1 + kAttackSize, "attack records are 0x64 apart");
static_assert(kShots1 == kAttack2 + kAttackSize, "shots1 follows attack2");
static_assert(kShots2 == kShots1 + kShotSlots * kShotSize, "shots2 follows 36 P1 shots");
static_assert(kLaserSegment1 == kShots2 + kShotSlots * kShotSize, "laser segment P1 array follows shots2");
static_assert(kLaserSegment2 == kLaserSegment1 + kLaserSegmentSlots * kLaserSegmentSize, "laser segment P2 follows P1 array");
static_assert(kBeam1 == kLaserSegment2 + kLaserSegmentSlots * kLaserSegmentSize, "beam1 follows P2 segment array");
static_assert(kBeam2 == kBeam1 + kBeamSize, "beam2 follows beam1");
static_assert(kLaserExtraA1 == kBeam2 + kBeamSize, "extra A P1 follows beam2");
static_assert(kLaserExtraA2 == kLaserExtraA1 + kBeamSize, "extra A P2 follows extra A P1");
static_assert(kEnemyPool + kEnemySlots * kEnemySize == kGroundEnemyPool, "ground pool follows 100 air slots");
static_assert(kBossBodySlot == kGroundEnemyPool + kEnemySize, "boss body is ground slot 1");
static_assert(kBulletPool + kBulletMaxSlots * kBulletSize == kBulletActiveCount, "210 bullet slots end at 0x81B40C");
static_assert(kDropPoolA + kDropPoolASlots * kDropSize == kDropPoolB, "pool B follows 70 pool A slots");
static_assert(kDropPoolB + kDropPoolBSlots * kDropSize == kBeeActiveDrops, "10 pool B slots end at 0x817F7E");
static_assert(kTaskPool + 3 * kTaskStride == kContinueTask, "continue task is pool slot 3");
static_assert(kWaveTable + 16 * kWaveStride == kBossContext, "boss context is wave entry 16");
static_assert(kBossContext + 0x16 == kBossHp, "boss HP is a5+0x16");
static_assert(kBossContext + 0x1A == kBossPart2Hp, "part2 HP is a5+0x1A");
static_assert(kBossContext + 0x1E == kBossPart3Hp, "part3 HP is a5+0x1E");

} // namespace addr

// ---------------------------------------------------------------------------
// 大端原始读取（CPU 地址 0x800000..0x81FFFF；ram 为 128 KiB 工作 RAM 副本）
// ---------------------------------------------------------------------------
inline uint8_t ReadBe8(const uint8_t* ram, uint32_t at) {
    return ram[static_cast<std::size_t>(at - addr::kRamBase)];
}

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

inline int16_t ReadBe16Signed(const uint8_t* ram, uint32_t at) {
    return static_cast<int16_t>(ReadBe16(ram, at));
}

// ---------------------------------------------------------------------------
// 版本判定（0x803810 word / 0x803811 byte；system.verify C1）
// ---------------------------------------------------------------------------
enum class Version : uint8_t {
    Old = 0, // 白版（A 半 0x10xxxx 起）：0x803811 = 0x00
    New = 1, // 黑版（B 半 0x20xxxx 起）：0x803811 = 0x01
};

inline uint8_t ReadVersionByte(const uint8_t* ram) {
    if (ram == nullptr) return 0;
    return ReadBe8(ram, addr::kVersionByte);
}

// 只观测到 0 与 1；其它值按“非 0 即 New”处理。
inline Version ReadVersion(const uint8_t* ram) {
    return ReadVersionByte(ram) == 0 ? Version::Old : Version::New;
}

inline bool IsNewVersion(const uint8_t* ram) {
    return ReadVersion(ram) == Version::New;
}

// ---------------------------------------------------------------------------
// BCD 与分数显示值
// ---------------------------------------------------------------------------
// 游戏内 BCD 字段（分数 long、连击/最大连击 word、高分表 long、Extend 阈值 long）都是每 nibble 一个十进制位。
// 8 位 BCD 0x00014342 → 14342。非十进制 nibble（A..F）在 verified 数据中从未出现；本函数按 nibble 数值直接累加。
inline uint32_t BcdToUint(uint32_t bcd) {
    uint32_t v = 0;
    for (int shift = 28; shift >= 0; shift -= 4) {
        v = v * 10u + ((bcd >> shift) & 0x0Fu);
    }
    return v;
}

// 分数显示值 = BCD 值 × 10（scoring.verify C1：0x00014342 → HUD 143420；高分表同样 ×10）。
inline uint32_t ScoreDisplay(uint32_t bcd_score) {
    return BcdToUint(bcd_score) * 10u;
}

// ---------------------------------------------------------------------------
// 玩家 / 主模式枚举
// ---------------------------------------------------------------------------
enum class Player : uint8_t { kP1 = 0, kP2 = 1 };

// 选机名称映射（SELECT 界面 old/new 实跑 verified）：raw 船型 {0,2} → TYPE-A/TYPE-B；raw 弹种 {2,4,6} → Shotia/Leinyan/Exy。
enum class ShipType : uint8_t { kUnknown = 0xFF, kTypeA = 0, kTypeB = 1 };
enum class DollType : uint8_t { kUnknown = 0xFF, kShotia = 0, kLeinyan = 1, kExy = 2 };

inline ShipType ShipTypeFromRaw(uint16_t raw) {
    if (raw == 0u) return ShipType::kTypeA;
    if (raw == 2u) return ShipType::kTypeB;
    return ShipType::kUnknown;
}
inline DollType DollTypeFromRaw(uint16_t raw) {
    if (raw == 2u) return DollType::kShotia;
    if (raw == 4u) return DollType::kLeinyan;
    if (raw == 6u) return DollType::kExy;
    return DollType::kUnknown;
}

// 0x80E3CA word。verified 取值只有以下 5 个；其它值原样保存在 SystemState::mode_raw 里。
enum class MainMode : uint16_t {
    kAttract = 0x0000,          // 标题/商标/GAME OVER；无输入演示回到 0（5900=0，续关 OFF 5100=0，5650=0）
    kShipSelect = 0x0009,       // 选机界面；亦用于坠落瞬间（11600=9）、续关 OFF 后的选机（5260=9）、2P 终局 c2_5720=9
    kPlay = 0x000A,             // 游戏进行（含 attract 自动演示 3400..5000、续关倒计时屏 5250..5260 仍为 0x0A）
    kTwoPlayer = 0x0018,        // 2P 游戏进行（two_new_5000=0x18，two_old_5000=0x18）
    kTwoPlayerP2Left = 0x000B,  // 2P 开局后 P2 退出（0x8130C0=0xFFFF，P1 仍有 2 机；两版均有）
};

// ---------------------------------------------------------------------------
// 高分表视图与默认数据表
// ---------------------------------------------------------------------------
struct HighScoreTable {
    uint32_t score[addr::kHighScoreCount];                              // 0x803824+4i，long BCD×10
    uint8_t name[addr::kHighScoreCount][addr::kHighScoreNameLongs];      // 0x803838+12i，每 long 低字节 = 字符码
    bool name_pending[addr::kHighScoreCount];                            // 首 long == 0xFF：等待输入的新上榜姓名
    uint16_t attr[addr::kHighScoreAttrRows][addr::kHighScoreCount];      // A0..A6，各 5 word
};

// ---------------------------------------------------------------------------
// 数据表（verified 静态常量；old/new 程序内地址与内容差异见注释）
// ---------------------------------------------------------------------------
namespace tables {

// 设置默认字节（tables.verify #12：vtitle_new_2800 / vtitle_old_2900 0x803808 起 8 字节）
inline constexpr uint8_t kSettingDefaults[addr::kSettingCount] = {
    0x00, 0x01, 0x01, 0x02, 0x01, 0x00, 0x00, 0x01};
// 机数设置表（system.verify C8；new 0x2600CE / old 0x15F43C 同为 [2,3,4,0,1]）
inline constexpr uint8_t kShipStockTable[5] = {2, 3, 4, 0, 1};

// 高分表默认值（system.verify C9：new/old 5000 dump 读回；old 与 new 内容不同）
inline constexpr HighScoreTable kHighScoreDefaultsNew = {
    {0x01182223u, 0x00846001u, 0x00816579u, 0x00775305u, 0x00699653u},
    {{0x38, 0x48, 0x0C}, {0x28, 0x58, 0x48}, {0x20, 0x48, 0x38}, {0x20, 0x30, 0x28}, {0x28, 0x30, 0x4C}},
    {false, false, false, false, false},
    {{0, 0, 0, 0, 0},
     {3, 2, 2, 1, 1},
     {0, 6, 2, 2, 2},
     {6, 4, 6, 4, 4},
     {0x719, 0x719, 0x719, 0x719, 0x720},
     {4, 4, 2, 0, 6},
     {0, 0, 0, 0, 0}},
};
inline constexpr HighScoreTable kHighScoreDefaultsOld = {
    {0x00729671u, 0x00728094u, 0x00719354u, 0x00704468u, 0x00694352u},
    {{0x60, 0x0C, 0x5C}, {0x58, 0x4C, 0x34}, {0x34, 0x00, 0x20}, {0x34, 0x00, 0x2C}, {0x1C, 0x00, 0x4C}},
    {false, false, false, false, false},
    {{0, 0, 0, 0, 0},
     {3, 3, 2, 2, 1},
     {0, 0, 4, 2, 2},
     {4, 4, 2, 4, 2},
     {0x57, 0x53, 0x24, 0x44, 0x38},
     {4, 5, 7, 3, 2},
     {0, 0, 0, 0, 0}},
};

// Extend 阈值表（system.verify C7 自读 program.bin；2ND = 1ST 表 + 步长表；哨兵 0xFFFFFFFF）
inline constexpr uint32_t kExtendInitNew[4] = {0x02000000u, 0x06000000u, 0x00700000u, 0xFFFFFFFFu};
inline constexpr uint32_t kExtendStepNew[4] = {0x03000000u, 0x06000000u, 0x01100000u, 0xFFFFFFFFu};
inline constexpr uint32_t kExtendInitOld[4] = {0x01000000u, 0x05000000u, 0x00500000u, 0xFFFFFFFFu};
inline constexpr uint32_t kExtendStepOld[4] = {0x02000000u, 0x05000000u, 0x01500000u, 0xFFFFFFFFu};

// rank 基础表与短表（boss.verify C6）：索引 = difficulty（0..3）；new 指针表 0x260886，old 0x15FBDA；两版表值相同
inline constexpr uint32_t kRankTables[4][5] = {
    {16u, 16u, 24u, 32u, 32u},      // [0x26086E]
    {52u, 68u, 84u, 100u, 100u},    // [0x260874]（默认 difficulty=1）
    {144u, 168u, 192u, 216u, 240u}, // [0x26087A]
    {255u, 255u, 255u, 255u, 255u}, // [0x260880]
};
inline constexpr int16_t kRankShifts[4] = {-1, 0, 1, 2}; // 0x260896 短表：ffff,0000,0001,0002
inline constexpr uint32_t kRankTablePtrsNew[4] = {0x26086Eu, 0x260874u, 0x26087Au, 0x260880u};
inline constexpr uint32_t kRankTablePtrsOld[4] = {0x15FBC2u, 0x15FBC8u, 0x15FBCEu, 0x15FBD4u};

// 弹速表（boss.verify C7/R1/R2；34 个 word；index = (max(hyperRank) - 1) * 2，取表后才 clamp）
// new 一周目 0x252B44（5,5,5,5,4,4,4,2 分块）；new 二周目 0x252B8A；old 单表 0x1521F8（第 16 项起为 10）
inline constexpr uint16_t kBulletSpeedTableNew[34] = {
    1, 1, 1, 1, 1, 2, 2, 2, 2, 2, 3, 3, 3, 3, 3, 4, 4, 4, 4, 4,
    5, 5, 5, 5, 6, 6, 6, 6, 7, 7, 7, 7, 8, 8};
inline constexpr uint16_t kBulletSpeedTableNewLoop2[34] = {
    1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7,
    8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13, 14, 14};
inline constexpr uint16_t kBulletSpeedTableOld[34] = {
    1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 7, 8, 9, 10, 10, 10, 10, 10, 10,
    10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10};

// 选机表与炸弹初值表（gap3.verify C9/C12）
inline constexpr uint16_t kShipSelectTable[2] = {0, 2};         // 0x25D986（字节 00 00 00 02）
inline constexpr uint16_t kShotSelectTable[3] = {2, 4, 6};      // 0x25D98A（字节 00 02 00 04 00 06）
inline constexpr uint8_t kBombStockTable[6] = {3, 3, 2, 2, 1, 1}; // 0x2551FA new / 0x1547B6 old；按 shot raw - 2 索引

// 敌弹容量（entities.verify C3）：moreBullets 链每前进一级 +50 槽（d6 = 6/0xA/0xF/0x12/0x14 → (d6+1)×10）
inline constexpr int kBulletScanSlots[5] = {70, 110, 160, 190, 210};

} // namespace tables

// ---------------------------------------------------------------------------
// 系统状态 / 设置 / 演示
// ---------------------------------------------------------------------------
struct SystemState {
    Version version;       // 由 0x803811 判定
    uint8_t version_byte;  // 0x803811（0 old / 1 new）
    uint16_t mode_raw;     // 0x80E3CA word
    MainMode mode;         // mode_raw 的枚举视图
    uint8_t credits;       // 0x80395A byte
    uint16_t attract_index; // 0x803928 word：attract 演示索引 0→1→2
    bool battery_valid;    // 0x803800/0x803804 两 long 等于 0x36982136 / 0x76349621
};

inline bool IsBatteryRamValid(const uint8_t* ram) {
    if (ram == nullptr) return false;
    return ReadBe32(ram, addr::kBatteryMark1) == addr::kBatteryMark1Value &&
           ReadBe32(ram, addr::kBatteryMark2) == addr::kBatteryMark2Value;
}

inline SystemState ReadSystem(const uint8_t* ram) {
    SystemState s{};
    if (ram == nullptr) return s;
    s.version_byte = ReadBe8(ram, addr::kVersionByte);
    s.version = (s.version_byte == 0) ? Version::Old : Version::New;
    s.mode_raw = ReadBe16(ram, addr::kMode);
    s.mode = static_cast<MainMode>(s.mode_raw);
    s.credits = ReadBe8(ram, addr::kCredits);
    s.attract_index = ReadBe16(ram, addr::kAttractIndex);
    s.battery_valid = IsBatteryRamValid(ram);
    return s;
}

struct SettingsState {
    uint8_t coinage;     // 0x803808 byte：0x00..0x12（0x12 FREE PLAY）
    uint8_t continue_on; // 0x803809 byte：0 OFF / 1 ON
    uint8_t demo_sound;  // 0x80380A byte：0/1（DEMO SOUND；仅静态 verified 的标签/默认值）
    uint8_t chute;       // 0x80380B byte：0 = 2 CHUTES SINGLE / 1 = 2 CHUTES MULTI / 2 = 1 CHUTE SINGLE（仅静态 verified）
    uint8_t difficulty;  // 0x80380C byte：0 EASY / 1 NORMAL / 2 HARD / 3 VERY HARD
    uint8_t extend;      // 0x80380D byte：0..3
    uint8_t ship_stock;  // 0x80380E byte：0→2 机 / 1→3 机 / 2→4 机
    uint8_t rapid_fire;  // 0x80380F byte：0 OFF / 1 FULL-AUTO
    bool battery_valid;  // 电池 RAM 有效标记
};

inline SettingsState ReadSettings(const uint8_t* ram) {
    SettingsState s{};
    if (ram == nullptr) return s;
    s.coinage = ReadBe8(ram, addr::kSettingCoinage);
    s.continue_on = ReadBe8(ram, addr::kSettingContinue);
    s.demo_sound = ReadBe8(ram, addr::kSettingDemoSound);
    s.chute = ReadBe8(ram, addr::kSettingChute);
    s.difficulty = ReadBe8(ram, addr::kSettingDifficulty);
    s.extend = ReadBe8(ram, addr::kSettingExtend);
    s.ship_stock = ReadBe8(ram, addr::kSettingShipStock);
    s.rapid_fire = ReadBe8(ram, addr::kSettingRapidFire);
    s.battery_valid = IsBatteryRamValid(ram);
    return s;
}

// 0x80380E → 新局残机数（表 [2,3,4,0,1]；3/4 为表内未用项，原样返回；≥5 返回 0）。
// 运行 verified：0 → 2；2 → 4（system.verify C8）；1 未单独跑（表静态）。
inline uint8_t ShipStockFromSetting(uint8_t setting) {
    if (setting >= 5u) return 0u;
    return tables::kShipStockTable[setting];
}

struct DemoState {
    uint16_t script_flag;   // 0x812E90 word：1 = 播放脚本；0 = 非脚本（记录/停止）
    uint8_t input_bits;     // 0x812E92 byte：脚本输入位
    uint16_t remaining;     // 0x812E94 word：脚本剩余帧
    uint16_t script_offset; // 0x812E96 word：脚本字节偏移（每次 +2）
    uint32_t script_ptr;    // 0x812E98 long：脚本指针（0x239FB8 / 0x23AFB8）
    uint32_t record_ptr;    // 0x812E9C long：演示记录指针（0x300000 / 0x301000）
};

// new 运行 verified（system.verify C4：3350..11650 全表）；old 仅静态同构（15B94A/15BA1A/15BAC4），未做 old 无输入实跑。
inline DemoState ReadDemo(const uint8_t* ram) {
    DemoState d{};
    if (ram == nullptr) return d;
    d.script_flag = ReadBe16(ram, addr::kDemoScriptFlag);
    d.input_bits = ReadBe8(ram, addr::kDemoInputBits);
    d.remaining = ReadBe16(ram, addr::kDemoRemaining);
    d.script_offset = ReadBe16(ram, addr::kDemoScriptOffset);
    d.script_ptr = ReadBe32(ram, addr::kDemoScriptPtr);
    d.record_ptr = ReadBe32(ram, addr::kDemoRecordPtr);
    return d;
}

inline HighScoreTable ReadHighScores(const uint8_t* ram) {
    HighScoreTable t{};
    if (ram == nullptr) return t;
    for (int i = 0; i < addr::kHighScoreCount; ++i) {
        t.score[i] = ReadBe32(ram, addr::kHighScores + static_cast<uint32_t>(i) * 4u);
        uint32_t first = 0;
        for (int j = 0; j < addr::kHighScoreNameLongs; ++j) {
            const uint32_t at = addr::kHighScoreNames +
                                static_cast<uint32_t>(i * 12 + j * 4);
            const uint32_t v = ReadBe32(ram, at);
            if (j == 0) first = v;
            t.name[i][j] = static_cast<uint8_t>(v & 0xFFu);
        }
        t.name_pending[i] = (first == addr::kHighScorePendingMark);
    }
    for (int r = 0; r < addr::kHighScoreAttrRows; ++r) {
        for (int i = 0; i < addr::kHighScoreCount; ++i) {
            const uint32_t at = addr::kHighScoreAttrs +
                                static_cast<uint32_t>(r * addr::kHighScoreAttrStride + i * 2);
            t.attr[r][i] = ReadBe16(ram, at);
        }
    }
    return t;
}

// ---------------------------------------------------------------------------
// Extend 阈值
// ---------------------------------------------------------------------------
struct ExtendState {
    uint32_t next_threshold; // 0x81B4AC long BCD：P1 本局下一次 1UP 阈值（跨过 1ST 后变成 2ND：new 02000000→05000000，old 01000000→03000000）
    uint16_t table_offset;   // 0x81B4B4 word：= 4 × 0x80380D（P1）
};

inline ExtendState ReadExtend(const uint8_t* ram) {
    ExtendState e{};
    if (ram == nullptr) return e;
    e.next_threshold = ReadBe32(ram, addr::kExtendThreshold1);
    e.table_offset = ReadBe16(ram, addr::kExtendTableOffset);
    return e;
}

// 由两张表计算 1ST / 2ND 阈值（BCD long 数值 = init[setting] 与 init[setting] + step[setting]）。
// 注意这是 BCD 字段原值（如 new 档 0 为 0x02000000 = 2,000,000），界面显示分要再经 ScoreDisplay() ×10（20,000,000）。
// 运行 verified：两版默认档（0）与档 1 由标题截图/内存值证实（显示分：new 默认 20M/50M、档 1 60M/120M；
// old 默认 10M/30M、档 1 50M/100M，system.verify C7）；档 2/3 只有静态表（system.verify 未决 #4；档 3 为 0xFFFFFFFF 哨兵）。
// setting > 3 返回 false（输出指针不被改写）；first / second 可为 nullptr。
// 档 2 old 的 2ND = 0x00500000 + 0x01500000 = 0x01A00000（含非十进制 nibble A）；BcdToUint 按 nibble 累加得
// 2,000,000，恰等于 500,000（0x00500000）+ 1,500,000（0x01500000），因此仍可用于显示值换算（仅静态表，未实跑）。
inline bool ExtendThresholds(Version version, uint8_t setting, uint32_t* first, uint32_t* second) {
    if (setting >= 4u) return false;
    const uint32_t* init = (version == Version::New) ? tables::kExtendInitNew : tables::kExtendInitOld;
    const uint32_t* step = (version == Version::New) ? tables::kExtendStepNew : tables::kExtendStepOld;
    const uint32_t a = init[setting];
    const uint32_t b = step[setting];
    uint32_t second_value = addr::kExtendNoMore;
    if (a != addr::kExtendNoMore && b != addr::kExtendNoMore) {
        second_value = a + b; // 已核对：这些 BCD 值相加不会产生 nibble 进位歧义
    }
    if (first != nullptr) *first = a;
    if (second != nullptr) *second = second_value;
    return true;
}

// ---------------------------------------------------------------------------
// 续关（Continue）状态
// ---------------------------------------------------------------------------
struct ContinueTask {
    uint16_t kind;    // +0x00 word：0x800D = 续关倒计时任务；0x800B = 5253 复用的新任务；0x8004 = 关闭续关时的任务
    uint8_t state;    // +0x02 byte：0x01 → 0x02
    uint8_t active;   // +0x03 byte：0x01 活动 / 0x00 结束
    uint8_t seconds;  // +0x04 byte：倒计时秒（5250=6，5252 重装 9）
    uint8_t frames;   // +0x05 byte：倒计时帧（5250=0x16，5251=0x15，5252 重装 0x3C）
    uint16_t word_14; // +0x14 word：仅记值（5250=0x0001，5253 复用后=0x0004；语义 open）
};

struct ContinueState {
    uint16_t accepted;           // 0x813142 word：1 = 已扣币受理续关（复活动作后清 0）
    uint16_t alive_word;         // 0x81308E word：0xFFFF = 全员死亡（可续关）；0 = 未统计/复活后；1 = 两人都在场
    uint16_t request;            // 0x8130D2 word：1 = 有续关请求；0 = 无
    uint16_t task_mode_p1;       // 0x8130FA word：P1 任务 mode 记录首字（瞬态 7 / 8；常态 0）
    uint16_t task_mode_p2;       // 0x81311E word：P2 任务 mode 记录首字
    uint32_t ships_ptr_p1;       // 0x813102 long：0x008130BE
    uint32_t ships_ptr_p2;       // 0x813126 long：0x008130C0
    uint16_t word_10e;           // 0x81310E word：全程 0x0002（gap2.verify C13 记作 A3/机型，语义 hypothesis）
    uint8_t seconds_display_p1;  // 0x81B710 byte：续关屏显示秒 0..9（P1；重装 9 后未刷新为 9 的观测见 gap2.verify 未决 I1）
    uint16_t overlay_p1;         // 0x81B706 word：覆盖层状态机 3→4→0
    ContinueTask task;           // 0x80E330 续关任务记录
};

inline ContinueState ReadContinue(const uint8_t* ram) {
    ContinueState c{};
    if (ram == nullptr) return c;
    c.accepted = ReadBe16(ram, addr::kContinueAccepted);
    c.alive_word = ReadBe16(ram, addr::kAliveWord);
    c.request = ReadBe16(ram, addr::kContinueRequest);
    c.task_mode_p1 = ReadBe16(ram, addr::kTaskMode1);
    c.task_mode_p2 = ReadBe16(ram, addr::kTaskMode2);
    c.ships_ptr_p1 = ReadBe32(ram, addr::kContinueShipsPtr1);
    c.ships_ptr_p2 = ReadBe32(ram, addr::kContinueShipsPtr2);
    c.word_10e = ReadBe16(ram, addr::kContinueWord10E);
    c.seconds_display_p1 = ReadBe8(ram, addr::kContinueSeconds1);
    c.overlay_p1 = ReadBe16(ram, addr::kContinueOverlay1);
    const uint32_t t = addr::kContinueTask;
    c.task.kind = ReadBe16(ram, t + addr::kTaskOffKind);
    c.task.state = ReadBe8(ram, t + addr::kTaskOffState);
    c.task.active = ReadBe8(ram, t + addr::kTaskOffActive);
    c.task.seconds = ReadBe8(ram, t + addr::kTaskOffSeconds);
    c.task.frames = ReadBe8(ram, t + addr::kTaskOffFrames);
    c.task.word_14 = ReadBe16(ram, t + addr::kTaskOffWord14);
    return c;
}

// 可续关判据（25FE00 new / 15F16E old）：carry 置位当且仅当 0x813142 == 0 且 0x81308E == 0xFFFF。
inline bool ContinueCanAccept(const uint8_t* ram) {
    if (ram == nullptr) return false;
    return ReadBe16(ram, addr::kContinueAccepted) == 0u &&
           ReadBe16(ram, addr::kAliveWord) == 0xFFFFu;
}

// ---------------------------------------------------------------------------
// 关卡 / Boss
// ---------------------------------------------------------------------------
struct StageState {
    uint16_t stage;          // 0x813092 word：0..4
    uint16_t stage_x2;       // 0x813094 word：= stage × 2
    uint16_t stage_x4;       // 0x813096 word：= stage × 4
    uint16_t loop2_flag;     // 0x813098 word：二周目标记（poke verified 的效应见站内注释）
    uint16_t boss_on;        // 0x8130F8 word：Boss 相位位图（原样）
    uint16_t game_rank;      // 0x81309E word：动态难度
    uint16_t bullet_speed;   // 0x812950 word：敌弹速度档（原样；old/new 公式不同）
    uint32_t frames_played;  // 0x8130C6 long：本局帧计数
    uint32_t rank_table_ptr; // 0x81315C long：当前 rank 基础表指针
    uint16_t rank_table_sel; // 0x813160 word：短表差值
};

inline StageState ReadStage(const uint8_t* ram) {
    StageState s{};
    if (ram == nullptr) return s;
    s.stage = ReadBe16(ram, addr::kStage);
    s.stage_x2 = ReadBe16(ram, addr::kStageX2);
    s.stage_x4 = ReadBe16(ram, addr::kStageX4);
    s.loop2_flag = ReadBe16(ram, addr::kLoop2Flag);
    s.boss_on = ReadBe16(ram, addr::kBossOn);
    s.game_rank = ReadBe16(ram, addr::kGameRank);
    s.bullet_speed = ReadBe16(ram, addr::kBulletSpeed);
    s.frames_played = ReadBe32(ram, addr::kFramesPlayed);
    s.rank_table_ptr = ReadBe32(ram, addr::kRankTablePtr);
    s.rank_table_sel = ReadBe16(ram, addr::kRankTableSel);
    return s;
}

// 二周目激活/晋级判定（0x2901E0..0x2902C0 new；old 0x18ECEA..0x18ED8E 同构）：
//   前置门：0x813098==0 && 0x80393A==0 && 0x813090!=3。
//   选侧：S16(0x8130BE) >= 0 → 只评估 P1，否则只评估 P2（写 0x812948 或 0x81294A）。
//   置位条件：continued==0 && (shipsLost==0 || bombsUsed==0) → flag[p]=1（0x29029C）。
//   晋级成功（carry）：continued==0 && (beeStages>=12 || shipsLost<=2 || bombsUsed<=3)；
//     old 成功分支额外按 shot 表重装炸弹（0x1547B6），new 不重装。
//   实跑（new stage5）：清关后 0x812948=1，0x81294A=0，0x813090=1。
struct Loop2State {
    uint16_t flag[2];            // 0x812948 / 0x81294A word：二周目激活标记（由判定块写 1）
    uint16_t scene;              // 0x813090 word：游戏场景/状态（实跑游戏内=1；==3 跳过判定）
    uint16_t loop2_flag;         // 0x813098 word：loop2 标记（非 0 跳过判定；写者未完全定位）
    uint16_t gate;               // 0x80393A word：判定前置门（非 0 跳过；语义 open）
    uint16_t ships_lost[2];      // 0x812938 / 0x81293A
    uint16_t bombs_used[2];      // 0x812940 / 0x812942
    uint16_t continued[2];       // 0x81B49A / 0x81B49E
    uint16_t bee_stages;         // 0x817F82（×4；>=12 为分支条件）
    uint16_t ships_p1_raw;       // 0x8130BE：选侧用（S16>=0 选 P1，<0 选 P2）
    bool guard_loop2_flag_zero;  // 0x813098 == 0
    bool guard_gate_zero;        // 0x80393A == 0
    bool guard_scene_not_3;      // 0x813090 != 3
    bool guard_ok;               // 以上三者同时成立
    uint8_t evaluated_player;    // 0 = P1，1 = P2（只评估这一侧）
    bool flag_set_branch_ok[2];  // continued==0 && (shipsLost==0 || bombsUsed==0)（逐玩家）
    bool carry_branch_ok[2];     // continued==0 && (beeStages>=12 || shipsLost<=2 || bombsUsed<=3)（逐玩家）
    bool flag_set_expected[2];   // guard_ok && evaluated_player==p && flag_set_branch_ok[p]
    bool carry_expected[2];      // guard_ok && evaluated_player==p && carry_branch_ok[p]
};

inline Loop2State ReadLoop2(const uint8_t* ram) {
    Loop2State l{};
    if (ram == nullptr) return l;
    l.flag[0] = ReadBe16(ram, addr::kLoop2FlagP1);
    l.flag[1] = ReadBe16(ram, addr::kLoop2FlagP2);
    l.scene = ReadBe16(ram, addr::kGameScene);
    l.loop2_flag = ReadBe16(ram, addr::kLoop2Flag);
    l.gate = ReadBe16(ram, addr::kLoop2Gate);
    l.ships_lost[0] = ReadBe16(ram, addr::kShipsLost1);
    l.ships_lost[1] = ReadBe16(ram, addr::kShipsLost2);
    l.bombs_used[0] = ReadBe16(ram, addr::kBombsUsed1);
    l.bombs_used[1] = ReadBe16(ram, addr::kBombsUsed2);
    l.continued[0] = ReadBe16(ram, addr::kContinued1);
    l.continued[1] = ReadBe16(ram, addr::kContinued2);
    l.bee_stages = ReadBe16(ram, addr::kBeeStages);
    l.ships_p1_raw = ReadBe16(ram, addr::kShips1);
    l.guard_loop2_flag_zero = (l.loop2_flag == 0u);
    l.guard_gate_zero = (l.gate == 0u);
    l.guard_scene_not_3 = (l.scene != 3u);
    l.guard_ok = l.guard_loop2_flag_zero && l.guard_gate_zero && l.guard_scene_not_3;
    l.evaluated_player = (ReadBe16Signed(ram, addr::kShips1) >= 0) ? 0u : 1u;
    for (int p = 0; p < 2; ++p) {
        l.flag_set_branch_ok[p] = (l.continued[p] == 0u) &&
            (l.ships_lost[p] == 0u || l.bombs_used[p] == 0u);
        l.carry_branch_ok[p] = (l.continued[p] == 0u) &&
            (l.bee_stages >= addr::kLoop2BeeStagesMin ||
             l.ships_lost[p] <= addr::kLoop2ShipsLostMax ||
             l.bombs_used[p] <= addr::kLoop2BombsUsedMax);
        l.flag_set_expected[p] = l.guard_ok && (l.evaluated_player == p) && l.flag_set_branch_ok[p];
        l.carry_expected[p] = l.guard_ok && (l.evaluated_player == p) && l.carry_branch_ok[p];
    }
    return l;
}

struct BossState {
    uint16_t boss_on;     // 0x8130F8 word：new 0x0501→0x1701→0xD701→0xCF01→0xCF19→0xCF1D→0xCF1F→0x0000（9800..12911）；old 0x1701→…→0xCF1F→0x0000（11900..13170）；击破（defeated=1，new 12507）时已到 0xCF01
    uint16_t defeated;    // 0x812972 word：0/1
    uint32_t hp;          // 0x813842 long：本体 HP（满 0x16C00；≤ -1 后写 0xFFFFFFFF）
    uint32_t part2_hp;    // 0x813846 long：副部件 HP（初值 new 0xA000 / old 0x9000；递减到 0xFFFFFFFF）
    uint32_t part3_hp;    // 0x81384A long：副部件 HP
    uint32_t hp_pointer;  // 0x81B62A long：Boss 战期间 0x00813842，击破后 0
    uint32_t hp_unit;     // 0x81B626 long：阶段阈值（stage 0 = 0x1A0）
    bool hp_present;      // hp_pointer == 0x00813842
    bool hp_exhausted;    // hp == 0xFFFFFFFF（游戏按有符号 <0 判）
};

inline BossState ReadBoss(const uint8_t* ram) {
    BossState b{};
    if (ram == nullptr) return b;
    b.boss_on = ReadBe16(ram, addr::kBossOn);
    b.defeated = ReadBe16(ram, addr::kBossDefeated);
    b.hp = ReadBe32(ram, addr::kBossHp);
    b.part2_hp = ReadBe32(ram, addr::kBossPart2Hp);
    b.part3_hp = ReadBe32(ram, addr::kBossPart3Hp);
    b.hp_pointer = ReadBe32(ram, addr::kBossHpPointer);
    b.hp_unit = ReadBe32(ram, addr::kBossHpUnit);
    b.hp_present = (b.hp_pointer == addr::kBossHpPointerValue);
    b.hp_exhausted = (b.hp == 0xFFFFFFFFu);
    return b;
}

// 用户口径只需主/副 HP：主 HP 0x813842，副 HP 0x813846 / 0x81384A（仅地址与递减 verified；部件归属仍 hypothesis）。
struct BossHp {
    uint32_t main_hp;     // 0x813842 long
    uint32_t sub_hp[2];   // 0x813846 / 0x81384A long
    bool main_exhausted;  // 0x813842 == 0xFFFFFFFF
};

inline BossHp ReadBossHp(const uint8_t* ram) {
    BossHp h{};
    if (ram == nullptr) return h;
    h.main_hp = ReadBe32(ram, addr::kBossHp);
    h.sub_hp[0] = ReadBe32(ram, addr::kBossPart2Hp);
    h.sub_hp[1] = ReadBe32(ram, addr::kBossPart3Hp);
    h.main_exhausted = (h.main_hp == 0xFFFFFFFFu);
    return h;
}

// ---------------------------------------------------------------------------
// 得分 / 连击 / 一局计数 / 蜜蜂
// ---------------------------------------------------------------------------
struct ScoreState {
    uint32_t score[2];       // 0x81B440 / 0x81B444：long BCD×10
    uint32_t score_best;     // 0x81B448：long BCD×10，HIT 未重置前的总分峰值（链断前最高总分；跨 P1/P2 取大、只增不减）
    uint16_t chain[2];       // 0x81B5DA / 0x81B604：word BCD 当前连击
    uint16_t chain_best[2];  // 0x81B632 / 0x81B634：word BCD 最大连击
    uint16_t chain_gauge_p1; // 0x81B5C0：word 二进制，上限 0x38（P2 侧 0x81B5EA 语义 open，不暴露）
    uint16_t ships_lost[2];  // 0x812938 / 0x81293A word
    uint16_t bombs_used[2];  // 0x812940 / 0x812942 word，上限 0x63
    uint16_t continued[2];   // 0x81B49A / 0x81B49E word，0..9 饱和
};

inline ScoreState ReadScores(const uint8_t* ram) {
    ScoreState s{};
    if (ram == nullptr) return s;
    s.score[0] = ReadBe32(ram, addr::kScore1);
    s.score[1] = ReadBe32(ram, addr::kScore2);
    s.score_best = ReadBe32(ram, addr::kScoreBest);
    s.chain[0] = ReadBe16(ram, addr::kChain1);
    s.chain[1] = ReadBe16(ram, addr::kChain2);
    s.chain_best[0] = ReadBe16(ram, addr::kChainBest1);
    s.chain_best[1] = ReadBe16(ram, addr::kChainBest2);
    s.chain_gauge_p1 = ReadBe16(ram, addr::kChainGauge1);
    s.ships_lost[0] = ReadBe16(ram, addr::kShipsLost1);
    s.ships_lost[1] = ReadBe16(ram, addr::kShipsLost2);
    s.bombs_used[0] = ReadBe16(ram, addr::kBombsUsed1);
    s.bombs_used[1] = ReadBe16(ram, addr::kBombsUsed2);
    s.continued[0] = ReadBe16(ram, addr::kContinued1);
    s.continued[1] = ReadBe16(ram, addr::kContinued2);
    return s;
}

struct BeesState {
    uint16_t collected;     // 0x817F80 word：吃到的蜂数（+1）
    uint16_t stages;        // 0x817F82 word：蜂阶段（每满 10 只且 d3==0 +4）
    uint16_t reward_a_p1;   // 0x817F84 word：P1 奖励 A（吃 0x8008/0x800C 递增，上限 0x3E7，结算 ×20）
    uint16_t reward_b_p1;   // 0x817F86 word：P1 奖励 B（吃 0x8000 递增，上限 0x3E7，结算 ×10；实跑 110 dump 恒 0）
    uint16_t active_drops;  // 0x817F7E word：两池活动记录计数（new：A 70 槽 + B 10 槽；old：仅 A 池）
};

inline BeesState ReadBees(const uint8_t* ram) {
    BeesState b{};
    if (ram == nullptr) return b;
    b.collected = ReadBe16(ram, addr::kBees);
    b.stages = ReadBe16(ram, addr::kBeeStages);
    b.reward_a_p1 = ReadBe16(ram, addr::kBeeRewardA1);
    b.reward_b_p1 = ReadBe16(ram, addr::kBeeRewardB1);
    b.active_drops = ReadBe16(ram, addr::kBeeActiveDrops);
    return b;
}

// ---------------------------------------------------------------------------
// 玩家 P1/P2
// ---------------------------------------------------------------------------
struct ShipState {
    uint16_t flags;           // +0x00 word：0x8000 飞行；0x8001 hyper 中；0xC0C0/0xC000 爆弹；0x0500 死亡瞬态；0x9000 命中标记
    uint16_t x;               // +0x02 word（1/64 px）
    uint16_t y;               // +0x04 word（1/64 px）
    uint16_t box_right;       // +0x10 word：右边界 = x + box_right
    uint16_t box_left;        // +0x12 word：左边界 = x - box_left
    uint16_t box_down;        // +0x14 word：下边界 = y + box_down
    uint16_t box_up;          // +0x16 word：上边界 = y - box_up
    uint8_t bombs;            // +0x24 byte：剩余炸弹
    uint8_t bomb_stock;       // +0x25 byte：炸弹上限（bomb 时不变；由 +0x5A 查表；获取时递增）
    uint8_t safe_frames;      // +0x3E byte：safeFrames（写入 0x50；0x8130F8 bit2 时 0x78）
    uint8_t laser_on;         // +0x3F byte：仅 P1 已验证（0x810425）；P2 字段恒 0（P2 镜像 0x810487 未达 verified）
    uint16_t ship_select_raw; // +0x58 word：出生时写入 0x813084 / 0x813086
    uint16_t shot_select_raw; // +0x5A word：出生时写入 0x813088 / 0x81308A
    bool in_flight;           // flags & 0x8000
};

// 自机判定框：x 方向闭区间 [x - box_left, x + box_right] 已由 gap3.verify C4 逐点实测（new 0x1079..0x11F9，old 0x10B9..0x1279）；
// y 方向的上下边界来自同一段代码（2459D0 / old 1450AE：top = y - up，bottom = y + down），未做 y 边界探测。
inline int32_t ShipBoxRight(const ShipState& s) { return static_cast<int32_t>(s.x) + static_cast<int32_t>(s.box_right); }
inline int32_t ShipBoxLeft(const ShipState& s) { return static_cast<int32_t>(s.x) - static_cast<int32_t>(s.box_left); }
inline int32_t ShipBoxBottom(const ShipState& s) { return static_cast<int32_t>(s.y) + static_cast<int32_t>(s.box_down); }
inline int32_t ShipBoxTop(const ShipState& s) { return static_cast<int32_t>(s.y) - static_cast<int32_t>(s.box_up); }
inline bool ShipBoxContainsX(const ShipState& s, int32_t px) {
    return px >= ShipBoxLeft(s) && px <= ShipBoxRight(s);
}

struct AttackState {
    uint16_t word0;  // +0x00 word：0xF007（laser）/ 0x8003（Shot）/ 0x0000（死亡）；位义 open，仅记值
    uint16_t ship_x; // +0x22 word：与 ship x 同步（P1 实跑 verified；P2 同记录同偏移）
    uint16_t ship_y; // +0x24 word：与 ship y 同步
};

struct HyperState {
    uint16_t gauge;  // 0x81B64A / 0x81B64C word：hyper 槽，满 0x95F（new4000=0x34，old4000=0x1A）
    uint16_t active; // 0x81B63E / 0x81B640 word：0/1 hyper 激活
    uint16_t timer;  // 0x81B642 / 0x81B644 word：Time Remain（hyper timer）；拾取装入 0x95F，每帧 -2
    uint16_t rank;   // 0x81B646 / 0x81B648 word：hyper rank（上限 new 0x23 / old 0x0F；失机 >>2；×16 计入 gameRank）
    uint16_t level;  // 0x81B654 / 0x81B656 word（低字节 0x81B655 / 0x81B657 有效）
    uint16_t on;     // 0x81B658 / 0x81B65A word（低字节 0x81B659 / 0x81B65B 有效）
    uint16_t stock;  // 0x81B65C / 0x81B65E word（低字节 0x81B65D / 0x81B65F 有效；最大 5）
};

struct PlayerState {
    ShipState ship;
    AttackState attack;
    HyperState hyper;
    uint16_t ships;               // 0x8130BE / 0x8130C0 word：残机；新局 2；无游戏 0xFFFF；上限 0x14
    uint16_t ships_lost;          // 0x812938 / 0x81293A word
    uint16_t continued;           // 0x81B49A / 0x81B49E word（0..9）
    uint16_t select_ship;         // 0x813084 / 0x813086 word：选机 raw {0=TYPE-A, 2=TYPE-B}（P2 1P 时 0x00FF）
    uint16_t select_shot;         // 0x813088 / 0x81308A word：弹种 raw {2=Shotia, 4=Leinyan, 6=Exy}（P2 1P 时 0x00FF）
    ShipType ship_type;           // select_ship 的命名视图
    DollType doll_type;           // select_shot 的命名视图
    uint8_t select_ship_index;    // 0x813008 / 0x813018 高字节：0=TYPE-A, 1=TYPE-B
    uint8_t select_shot_index;    // 0x813009 / 0x813019 低字节：0=Shotia, 1=Leinyan, 2=Exy
    uint16_t select_word;         // 0x813008 / 0x813018 word：(ship_index<<8)|doll_index；1P 时 P2=0xFFFF
    uint32_t score;               // 0x81B440 / 0x81B444 long BCD
    uint32_t score_display;       // = BcdToUint(score) × 10
    uint16_t chain;               // 0x81B5DA / 0x81B604 word BCD
    uint16_t chain_best;          // 0x81B632 / 0x81B634 word BCD
};

namespace detail {

struct PlayerAddrs {
    uint32_t ship;
    uint32_t attack;
    uint32_t shots;
    uint32_t beam;
    uint32_t laser_segments;
    uint32_t ships;
    uint32_t ships_lost;
    uint32_t continued;
    uint32_t score;
    uint32_t chain;
    uint32_t chain_best;
    uint32_t select_ship; // 全局选机 raw
    uint32_t select_shot; // 全局弹种 raw
    uint32_t select_index; // word：字节 0 机种索引，字节 1 弹种索引
    uint32_t hyper_active;
    uint32_t hyper_timer;
    uint32_t hyper_rank;
    uint32_t hyper_gauge;
    uint32_t hyper_level;
    uint32_t hyper_on;
    uint32_t hyper_stock;
};

inline constexpr PlayerAddrs kPlayerAddrs[2] = {
    // P1
    {addr::kShip1, addr::kAttack1, addr::kShots1, addr::kBeam1, addr::kLaserSegment1,
     addr::kShips1, addr::kShipsLost1, addr::kContinued1, addr::kScore1, addr::kChain1,
     addr::kChainBest1, addr::kSelectShip1, addr::kSelectShot1, addr::kSelectIndex1,
     addr::kHyperActive1, addr::kHyperTimer1, addr::kHyperRank1, addr::kHyperGauge1,
     addr::kHyperLevel1, addr::kHyperOn1, addr::kHyperStock1},
    // P2
    {addr::kShip2, addr::kAttack2, addr::kShots2, addr::kBeam2, addr::kLaserSegment2,
     addr::kShips2, addr::kShipsLost2, addr::kContinued2, addr::kScore2, addr::kChain2,
     addr::kChainBest2, addr::kSelectShip2, addr::kSelectShot2, addr::kSelectIndex2,
     addr::kHyperActive2, addr::kHyperTimer2, addr::kHyperRank2, addr::kHyperGauge2,
     addr::kHyperLevel2, addr::kHyperOn2, addr::kHyperStock2},
};

} // namespace detail

// 读一名玩家的完整状态。nullptr（ram 或 out）返回 false；指针重载在 ram 为 nullptr 时返回零值。
// P2 的 laser_on 恒为 0：P2 镜像 0x810487 只在 new 2P dump 中见过 1，语义未独立复核（tables.verify 未决 #2）。
// P2 的 shots2 0x810C32：new 2P 实跑有数据写入（entities.verify C9）；old 2P 仅静态同构。
inline bool ReadPlayer(const uint8_t* ram, Player player, PlayerState* out) {
    if (ram == nullptr || out == nullptr) return false;
    const detail::PlayerAddrs& a = detail::kPlayerAddrs[static_cast<int>(player)];
    const uint32_t sh = a.ship;
    PlayerState s{};
    s.ship.flags = ReadBe16(ram, sh + addr::kShipOffFlags);
    s.ship.x = ReadBe16(ram, sh + addr::kShipOffX);
    s.ship.y = ReadBe16(ram, sh + addr::kShipOffY);
    s.ship.box_right = ReadBe16(ram, sh + addr::kShipOffBoxRight);
    s.ship.box_left = ReadBe16(ram, sh + addr::kShipOffBoxLeft);
    s.ship.box_down = ReadBe16(ram, sh + addr::kShipOffBoxDown);
    s.ship.box_up = ReadBe16(ram, sh + addr::kShipOffBoxUp);
    s.ship.bombs = ReadBe8(ram, sh + addr::kShipOffBombs);
    s.ship.bomb_stock = ReadBe8(ram, sh + addr::kShipOffBombStock);
    s.ship.safe_frames = ReadBe8(ram, sh + addr::kShipOffSafeFrames);
    s.ship.laser_on = (player == Player::kP1) ? ReadBe8(ram, sh + addr::kShipOffLaserOn) : 0u;
    s.ship.ship_select_raw = ReadBe16(ram, sh + addr::kShipOffSelectShipRaw);
    s.ship.shot_select_raw = ReadBe16(ram, sh + addr::kShipOffSelectShotRaw);
    s.ship.in_flight = (s.ship.flags & addr::kShipFlagInFlight) != 0;

    s.attack.word0 = ReadBe16(ram, a.attack + addr::kAttackOffWord0);
    s.attack.ship_x = ReadBe16(ram, a.attack + addr::kAttackOffShipX);
    s.attack.ship_y = ReadBe16(ram, a.attack + addr::kAttackOffShipY);

    s.hyper.gauge = ReadBe16(ram, a.hyper_gauge);
    s.hyper.active = ReadBe16(ram, a.hyper_active);
    s.hyper.timer = ReadBe16(ram, a.hyper_timer);
    s.hyper.rank = ReadBe16(ram, a.hyper_rank);
    s.hyper.level = ReadBe16(ram, a.hyper_level);
    s.hyper.on = ReadBe16(ram, a.hyper_on);
    s.hyper.stock = ReadBe16(ram, a.hyper_stock);

    s.ships = ReadBe16(ram, a.ships);
    s.ships_lost = ReadBe16(ram, a.ships_lost);
    s.continued = ReadBe16(ram, a.continued);
    s.select_ship = ReadBe16(ram, a.select_ship);
    s.select_shot = ReadBe16(ram, a.select_shot);
    s.ship_type = ShipTypeFromRaw(s.select_ship);
    s.doll_type = DollTypeFromRaw(s.select_shot);
    s.select_ship_index = ReadBe8(ram, a.select_index);
    s.select_shot_index = ReadBe8(ram, a.select_index + 1u);
    s.select_word = ReadBe16(ram, a.select_index);
    s.score = ReadBe32(ram, a.score);
    s.score_display = ScoreDisplay(s.score);
    s.chain = ReadBe16(ram, a.chain);
    s.chain_best = ReadBe16(ram, a.chain_best);
    *out = s;
    return true;
}

inline PlayerState ReadPlayer(const uint8_t* ram, Player player) {
    PlayerState s{};
    ReadPlayer(ram, player, &s);
    return s;
}

// ---------------------------------------------------------------------------
// 实体：自机弹 / 敌弹 / 敌机 / 激光 / 蜜蜂掉落
// ---------------------------------------------------------------------------
struct ShotSlot {
    uint16_t word0;          // +0x00 word：bit15 = 活跃
    uint16_t x;              // +0x02 word
    uint16_t y;              // +0x04 word
    uint16_t box_right;      // +0x10 word：右边界 = x + box_right
    uint16_t box_left_width; // +0x12 word：左边界 = x + box_right - box_left_width
    uint16_t box_down;       // +0x14 word：下边界 = y + box_down
    uint16_t box_up_height;  // +0x16 word：伤害循环上边界 = 下边界 - 2 × box_up_height（24512C/24512F 连减两次；old 144702/144706 同）
    int16_t power;           // +0x18 word（有符号）：威力/穿透；<0 跳过；0x81308C==0 时 ×3/4（静态 verified）
    bool active;             // word0 & 0x8000
};

// 自机弹威力是否会被伤害循环采用：tst.w <power>; bmi skip（245140 / old 14470E）。
inline bool ShotPowerUsable(int16_t power) { return power >= 0; }

inline int32_t ShotBoxRight(const ShotSlot& s) { return static_cast<int32_t>(s.x) + static_cast<int32_t>(s.box_right); }
inline int32_t ShotBoxLeft(const ShotSlot& s) {
    return static_cast<int32_t>(s.x) + static_cast<int32_t>(s.box_right) - static_cast<int32_t>(s.box_left_width);
}
inline int32_t ShotBoxBottom(const ShotSlot& s) { return static_cast<int32_t>(s.y) + static_cast<int32_t>(s.box_down); }
inline int32_t ShotBoxTop(const ShotSlot& s) {
    return static_cast<int32_t>(s.y) + static_cast<int32_t>(s.box_down) - 2 * static_cast<int32_t>(s.box_up_height);
}

// 自机弹槽（0..35）。越界 / null 返回零值；P2 数组 0x810C32 的 old 2P 证据只到静态同构。
inline ShotSlot ReadShotSlot(const uint8_t* ram, Player player, int slot) {
    ShotSlot s{};
    if (ram == nullptr || slot < 0 || slot >= addr::kShotSlots) return s;
    const uint32_t base = ((player == Player::kP1) ? addr::kShots1 : addr::kShots2) +
                          static_cast<uint32_t>(slot) * addr::kShotSize;
    s.word0 = ReadBe16(ram, base + addr::kShotOffWord0);
    s.x = ReadBe16(ram, base + addr::kShotOffX);
    s.y = ReadBe16(ram, base + addr::kShotOffY);
    s.box_right = ReadBe16(ram, base + addr::kShotOffBoxRight);
    s.box_left_width = ReadBe16(ram, base + addr::kShotOffBoxLeftWidth);
    s.box_down = ReadBe16(ram, base + addr::kShotOffBoxDown);
    s.box_up_height = ReadBe16(ram, base + addr::kShotOffBoxUpHeight);
    s.power = static_cast<int16_t>(ReadBe16(ram, base + addr::kShotOffPower));
    s.active = (s.word0 & addr::kShotFlagActive) != 0;
    return s;
}

struct BulletSlot {
    uint16_t word0; // +0x00 word：bit15 活跃；高字节（byte0）&0x51 != 0 不测试；byte0 0x10 = 本帧已命中
    uint16_t x;     // +0x02 word
    uint16_t y;     // +0x04 word
    bool active;    // word0 & 0x8000
    bool testable;  // (byte0 & 0x51) == 0
    bool hit;       // byte0 & 0x10（word0 0x8000→0x9000）
};

// 敌弹槽（0..209）。空槽由 0x281D22 / old 0x180CC2 清成 word0=0、+0x02=0xFFFF。
inline BulletSlot ReadBulletSlot(const uint8_t* ram, int slot) {
    BulletSlot b{};
    if (ram == nullptr || slot < 0 || slot >= addr::kBulletMaxSlots) return b;
    const uint32_t base = addr::kBulletPool + static_cast<uint32_t>(slot) * addr::kBulletSize;
    b.word0 = ReadBe16(ram, base);
    b.x = ReadBe16(ram, base + 0x02);
    b.y = ReadBe16(ram, base + 0x04);
    const uint8_t byte0 = static_cast<uint8_t>(b.word0 >> 8);
    b.active = (b.word0 & 0x8000u) != 0;
    b.testable = (byte0 & static_cast<uint8_t>(addr::kBulletSkipMask)) == 0;
    b.hit = (byte0 & static_cast<uint8_t>(addr::kBulletHitBit)) != 0;
    return b;
}

// 敌弹扫描槽数（2459F2..245A26 / old 1450D0..145104）：70；0x81B414 非 0 才看 0x81B416，依次到 0x81B41A；
// 每通过一级 +50 槽（70/110/160/190/210）。因此 0x81B416 单独为 1 时仍是 70（前置 0x81B414 为 0 会提前结束）。
inline int BulletScanSlots(const uint8_t* ram) {
    if (ram == nullptr) return tables::kBulletScanSlots[0];
    if (ReadBe16(ram, addr::kMoreBullets1) == 0u) return tables::kBulletScanSlots[0];
    if (ReadBe16(ram, addr::kMoreBullets2) == 0u) return tables::kBulletScanSlots[1];
    if (ReadBe16(ram, addr::kMoreBullets3) == 0u) return tables::kBulletScanSlots[2];
    if (ReadBe16(ram, addr::kMoreBullets4) == 0u) return tables::kBulletScanSlots[3];
    return tables::kBulletScanSlots[4];
}

enum class EnemyPool : uint8_t {
    kAir = 0,    // 0x81459C：100 槽 × 0x20
    kGround = 1, // 0x81521C：50 槽 × 0x20（含 Boss 本体槽 1 = 0x81523C）
};

struct EnemySlot {
    uint16_t word0;     // +0x00 word：bit15 槽占用；bit0 撞机；bit13 (0x2000) 可被自机弹命中
    uint16_t x;         // +0x02 word
    uint16_t y;         // +0x04 word
    uint16_t box_right; // +0x10 word：右边界 = x + box_right
    uint16_t box_left;  // +0x12 word：左边界 = x - box_left
    uint16_t box_down;  // +0x14 word：下边界 = y + box_down
    uint16_t box_up;    // +0x16 word：上边界 = y - box_up
    uint16_t hp;        // +0x18 word（有符号）：扣到 <0 即死
    uint32_t pointer;   // +0x0A long：图/数据指针（如 0x001BCA34 / 0x001727C4）
    bool active;        // word0 & 0x8000（0x8000 占位也置 bit15）
    bool body_hits;     // word0 & 0x0001
    bool shootable;     // word0 & 0x2000
};

inline EnemySlot ReadEnemySlot(const uint8_t* ram, EnemyPool pool, int slot) {
    EnemySlot e{};
    if (ram == nullptr) return e;
    const bool ground = (pool == EnemyPool::kGround);
    const int limit = ground ? addr::kGroundEnemySlots : addr::kEnemySlots;
    if (slot < 0 || slot >= limit) return e;
    const uint32_t base = (ground ? addr::kGroundEnemyPool : addr::kEnemyPool) +
                          static_cast<uint32_t>(slot) * addr::kEnemySize;
    e.word0 = ReadBe16(ram, base + addr::kEnemyOffWord0);
    e.x = ReadBe16(ram, base + addr::kEnemyOffX);
    e.y = ReadBe16(ram, base + addr::kEnemyOffY);
    e.pointer = ReadBe32(ram, base + addr::kEnemyOffPointer);
    e.box_right = ReadBe16(ram, base + addr::kEnemyOffBoxRight);
    e.box_left = ReadBe16(ram, base + addr::kEnemyOffBoxLeft);
    e.box_down = ReadBe16(ram, base + addr::kEnemyOffBoxDown);
    e.box_up = ReadBe16(ram, base + addr::kEnemyOffBoxUp);
    e.hp = ReadBe16(ram, base + addr::kEnemyOffHp);
    e.active = (e.word0 & addr::kEnemyFlagActive) != 0;
    e.body_hits = (e.word0 & addr::kEnemyFlagBodyHit) != 0;
    e.shootable = (e.word0 & addr::kEnemyFlagShootable) != 0;
    return e;
}

struct LaserBeam {
    uint16_t word0;        // +0x00 word：0x8201（word0 = 0x8201 时 active；b40 全 0）
    uint16_t x;            // +0x02 word
    uint16_t y;            // +0x04 word
    uint16_t param_0e;     // +0x0E word：同 damage（保留旧字段名）
    uint16_t damage;       // +0x0E word：beam 每击伤害（本帧值；2454EE sub.w d5 扣敌 HP）
    uint16_t flag_1a;      // +0x1A word：非 0 允许 hyper 对带 bit1 的敌人翻倍
    uint16_t base_damage;  // +0x1C word：beam 基础每击伤害（254D06 表写入；24CE26 复制到 +0x0E）
    bool active;           // word0 & 0x8000
};

inline LaserBeam ReadLaserBeam(const uint8_t* ram, Player player) {
    LaserBeam b{};
    if (ram == nullptr) return b;
    const uint32_t base = (player == Player::kP1) ? addr::kBeam1 : addr::kBeam2;
    b.word0 = ReadBe16(ram, base);
    b.x = ReadBe16(ram, base + 0x02);
    b.y = ReadBe16(ram, base + 0x04);
    b.param_0e = ReadBe16(ram, base + addr::kBeamOffDamage);
    b.damage = b.param_0e;
    b.flag_1a = ReadBe16(ram, base + addr::kBeamOffFlag1A);
    b.base_damage = ReadBe16(ram, base + addr::kBeamOffBaseDamage);
    b.active = (b.word0 & 0x8000u) != 0;
    return b;
}

struct LaserAura {
    uint16_t word0;   // +0x00 word：0x8003（活跃）
    uint16_t x;       // +0x02 word
    uint16_t y;       // +0x04 word
    uint16_t damage;  // +0x18 word：aura 每击伤害（245300）
    bool active;      // word0 & 0x8000
};

inline LaserAura ReadLaserAura(const uint8_t* ram, Player player) {
    LaserAura a{};
    if (ram == nullptr) return a;
    const uint32_t base = (player == Player::kP1) ? addr::kLaserAura1 : addr::kLaserAura2;
    a.word0 = ReadBe16(ram, base);
    a.x = ReadBe16(ram, base + 0x02);
    a.y = ReadBe16(ram, base + 0x04);
    a.damage = ReadBe16(ram, base + addr::kAuraOffDamage);
    a.active = (a.word0 & 0x8000u) != 0;
    return a;
}

struct LaserOther {
    uint16_t word0;   // +0x00 word：帧内活跃为 0x8001，帧末清零（post-frame dump 常为 0）
    uint16_t x;       // +0x02 word
    uint16_t y;       // +0x04 word
    uint16_t damage;  // +0x18 word：other 每击伤害（245250）
    bool active;      // word0 & 0x8000
};

inline LaserOther ReadLaserOther(const uint8_t* ram, Player player) {
    LaserOther o{};
    if (ram == nullptr) return o;
    const uint32_t base = (player == Player::kP1) ? addr::kLaserOther1 : addr::kLaserOther2;
    o.word0 = ReadBe16(ram, base);
    o.x = ReadBe16(ram, base + 0x02);
    o.y = ReadBe16(ram, base + 0x04);
    o.damage = ReadBe16(ram, base + addr::kOtherOffDamage);
    o.active = (o.word0 & 0x8000u) != 0;
    return o;
}

// 每击伤害汇总：beam 与 aura 可分别读取；other 为第三路。total_per_hit 为三路之和
// （仅当同一敌人同帧被三路同时命中时的名义总值，射束碰撞前的记录值；不含对特定敌人的 hyper/0x81308C 修正）。
struct LaserDamageState {
    uint16_t beam_per_hit;   // beam +0x0E
    uint16_t beam_base;      // beam +0x1C
    uint16_t aura_per_hit;   // aura +0x18
    uint16_t other_per_hit;  // other +0x18
    uint16_t total_per_hit;  // beam + aura + other（记录值之和）
    bool beam_active;
    bool aura_active;
    bool other_active;
};

inline LaserDamageState ReadLaserDamage(const uint8_t* ram, Player player) {
    LaserDamageState d{};
    if (ram == nullptr) return d;
    const LaserBeam b = ReadLaserBeam(ram, player);
    const LaserAura a = ReadLaserAura(ram, player);
    const LaserOther o = ReadLaserOther(ram, player);
    d.beam_per_hit = b.damage;
    d.beam_base = b.base_damage;
    d.aura_per_hit = a.damage;
    d.other_per_hit = o.damage;
    d.total_per_hit = static_cast<uint16_t>(d.beam_per_hit + d.aura_per_hit + d.other_per_hit);
    d.beam_active = b.active;
    d.aura_active = a.active;
    d.other_active = o.active;
    return d;
}

struct LaserSegmentSlot {
    uint16_t word0; // +0x00 word：bit15 活跃（激光按住时活跃槽 w0 均 bit15=1）
    uint16_t x;     // +0x02 word
    uint16_t y;     // +0x04 word
    bool active;    // word0 & 0x8000
};

// 激光附加 B 数组（0x8112F2 / 0x8118F2，32 槽 × 0x30）。槽 30/31 的地址 0x811892/0x8118C2 与 aura1 0x811892 同址。
inline LaserSegmentSlot ReadLaserSegment(const uint8_t* ram, Player player, int slot) {
    LaserSegmentSlot s{};
    if (ram == nullptr || slot < 0 || slot >= addr::kLaserSegmentSlots) return s;
    const uint32_t base = ((player == Player::kP1) ? addr::kLaserSegment1 : addr::kLaserSegment2) +
                          static_cast<uint32_t>(slot) * addr::kLaserSegmentSize;
    s.word0 = ReadBe16(ram, base);
    s.x = ReadBe16(ram, base + 0x02);
    s.y = ReadBe16(ram, base + 0x04);
    s.active = (s.word0 & 0x8000u) != 0;
    return s;
}

enum class DropPool : uint8_t {
    kA = 0, // 0x8171BE：70 槽 × 0x2C（两版共用；old 的 0x8004 记录在此池）
    kB = 1, // 0x817DC6：10 槽 × 0x2C（仅 new；old 无字面量、恒 0）
};

struct DropSlot {
    uint16_t word0;     // +0x00 word：bit15 占用；bit12 = P1 吃；bit11 = P2 吃；bit7 = 不派发
    uint16_t x;         // +0x02 word：位置 long 的高字（1/64 px）
    uint16_t y;         // +0x04 word：位置 long 的低字
    uint32_t picture;   // +0x0A long：图号
    uint16_t flash;     // +0x18 word：闪烁计数 0/1/2 循环
    uint16_t word_1e;   // +0x1E word：类型初始化值（0x8004 = 0x9601）
    uint32_t emitter;   // +0x28 long：精灵发射例程（new 0x23D762/0x23D816；old 0x13DAB0/0x13DB64）
    bool active;        // word0 & 0x8000
    bool eaten_p1;      // word0 & 0x1000
    bool eaten_p2;      // word0 & 0x0800
    bool no_dispatch;   // word0 & 0x0080
};

inline DropSlot ReadDropSlot(const uint8_t* ram, DropPool pool, int slot) {
    DropSlot d{};
    if (ram == nullptr) return d;
    const bool b = (pool == DropPool::kB);
    const int limit = b ? addr::kDropPoolBSlots : addr::kDropPoolASlots;
    if (slot < 0 || slot >= limit) return d;
    const uint32_t base = (b ? addr::kDropPoolB : addr::kDropPoolA) +
                          static_cast<uint32_t>(slot) * addr::kDropSize;
    d.word0 = ReadBe16(ram, base + addr::kDropOffWord0);
    d.x = ReadBe16(ram, base + addr::kDropOffX);
    d.y = ReadBe16(ram, base + addr::kDropOffY);
    d.picture = ReadBe32(ram, base + addr::kDropOffPicture);
    d.flash = ReadBe16(ram, base + addr::kDropOffFlash);
    d.word_1e = ReadBe16(ram, base + addr::kDropOffWord1E);
    d.emitter = ReadBe32(ram, base + addr::kDropOffEmitter);
    d.active = (d.word0 & 0x8000u) != 0;
    d.eaten_p1 = (d.word0 & addr::kDropFlagEatenP1) != 0;
    d.eaten_p2 = (d.word0 & addr::kDropFlagEatenP2) != 0;
    d.no_dispatch = (d.word0 & addr::kDropFlagNoDispatch) != 0;
    return d;
}

// 同时扫描蜜蜂掉落两池（A：70 槽；B：10 槽）并汇总状态位。计数只统计活跃槽（word0 bit15=1）。
struct DropPoolScan {
    int slot_count;
    int active_count;
    int eaten_p1_count;
    int eaten_p2_count;
    int no_dispatch_count;
    DropSlot slots[addr::kDropPoolASlots]; // pool B 只用前 kDropPoolBSlots 个
};

struct DropPoolsState {
    DropPoolScan pool_a;  // 0x8171BE
    DropPoolScan pool_b;  // 0x817DC6（old 恒 0）
    int active_total;
    int eaten_p1_total;
    int eaten_p2_total;
    int no_dispatch_total;
};

inline DropPoolScan ScanDropPool(const uint8_t* ram, DropPool pool) {
    DropPoolScan out{};
    out.slot_count = (pool == DropPool::kB) ? addr::kDropPoolBSlots : addr::kDropPoolASlots;
    if (ram == nullptr) return out;
    for (int i = 0; i < out.slot_count; ++i) {
        out.slots[i] = ReadDropSlot(ram, pool, i);
        if (!out.slots[i].active) continue;
        ++out.active_count;
        if (out.slots[i].eaten_p1) ++out.eaten_p1_count;
        if (out.slots[i].eaten_p2) ++out.eaten_p2_count;
        if (out.slots[i].no_dispatch) ++out.no_dispatch_count;
    }
    return out;
}

inline DropPoolsState ReadDropPools(const uint8_t* ram) {
    DropPoolsState d{};
    d.pool_a = ScanDropPool(ram, DropPool::kA);
    d.pool_b = ScanDropPool(ram, DropPool::kB);
    d.active_total = d.pool_a.active_count + d.pool_b.active_count;
    d.eaten_p1_total = d.pool_a.eaten_p1_count + d.pool_b.eaten_p1_count;
    d.eaten_p2_total = d.pool_a.eaten_p2_count + d.pool_b.eaten_p2_count;
    d.no_dispatch_total = d.pool_a.no_dispatch_count + d.pool_b.no_dispatch_count;
    return d;
}

// ---------------------------------------------------------------------------
// 实体计数汇总
// ---------------------------------------------------------------------------
struct EntitiesState {
    int bullet_slots;              // 由 moreBullets 链推导：70 / 110 / 160 / 190 / 210（BulletScanSlots）
    uint16_t bullet_active_count;  // 0x81B40C word：本帧处理的活跃子弹数
    uint16_t enemy_count_air;      // 0x815E9E word
    uint16_t enemy_count_ground;   // 0x815EA0 word
    uint16_t laser_segment_count;  // 0x81295E word（只读原始计数；与数组非零槽数在 omt 帧可能差 1）
    uint16_t bullet_hit_flag;      // 0x80FA7E word：本帧自机弹命中任一子弹 → 1
};

inline EntitiesState ReadEntities(const uint8_t* ram) {
    EntitiesState e{};
    if (ram == nullptr) return e;
    e.bullet_slots = BulletScanSlots(ram);
    e.bullet_active_count = ReadBe16(ram, addr::kBulletActiveCount);
    e.enemy_count_air = ReadBe16(ram, addr::kEnemyCountAir);
    e.enemy_count_ground = ReadBe16(ram, addr::kEnemyCountGround);
    e.laser_segment_count = ReadBe16(ram, addr::kLaserSegmentCount);
    e.bullet_hit_flag = ReadBe16(ram, addr::kBulletHitFlag);
    return e;
}

// ---------------------------------------------------------------------------
// 整帧便捷视图
// ---------------------------------------------------------------------------
struct FrameState {
    Version version;
    SystemState system;
    SettingsState settings;
    DemoState demo;
    HighScoreTable high_scores;
    ExtendState extend;
    ContinueState continue_state;
    StageState stage;
    Loop2State loop2;
    BossState boss;
    ScoreState scores;
    BeesState bees;
    EntitiesState entities;
    PlayerState players[2]; // 索引 0 = P1，1 = P2
};

inline FrameState ReadFrame(const uint8_t* ram) {
    FrameState f{};
    if (ram == nullptr) return f;
    f.version = ReadVersion(ram);
    f.system = ReadSystem(ram);
    f.settings = ReadSettings(ram);
    f.demo = ReadDemo(ram);
    f.high_scores = ReadHighScores(ram);
    f.extend = ReadExtend(ram);
    f.continue_state = ReadContinue(ram);
    f.stage = ReadStage(ram);
    f.loop2 = ReadLoop2(ram);
    f.boss = ReadBoss(ram);
    f.scores = ReadScores(ram);
    f.bees = ReadBees(ram);
    f.entities = ReadEntities(ram);
    ReadPlayer(ram, Player::kP1, &f.players[0]);
    ReadPlayer(ram, Player::kP2, &f.players[1]);
    return f;
}

} // namespace spelunk::dojblk
