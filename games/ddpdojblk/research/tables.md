# 2P、数据表与未归类 RAM 区域（key=tables）

所有实验在 `<工作区>` 根执行，临时 dump/脚本在 `<临时目录>/wf/tables/`（下文简写 `$W`），`$T=<临时目录>`。
ROM 目录为 `<ROM目录>`。new = `$T/build/spelunk-headless` + `$T/repo/games/ddpdojblk/game.cfg`；
old 带特性 = `$T/build-old2/spelunk-headless` + `$T/cfg/ddpdojblk-old.cfg`。全部 `--cpu interpreter`、`timeout 120`。
RAM 大端；本文数值均为原始十六进制（BCD 字段另注）。

## 0. 实验清单（可复现）

- 2P 基线（new/old 各一）：`--system 3000:6:0x4 --system 3100:6:0x10 --system 3150:6:0x8 --system 3200:6:0x20 --press 3300:6:0x10 --press 3400:6:0x10 --press 3500:6:0x10 --press 3300:6:0x8:2 --press 3400:6:0x10:2 --press 3500:6:0x10:2 --press 3600:1200:0x10 --press 3600:1200:0x10:2`
  产出 `two_new_{5000,6500}.bin`、`two_old_{5000,6500}.bin`。
- 2P + `free_play,out_of_harm,start_stage=0`（new & old build-old2）：`two_new_{4000,4500}.bin`、`two_new_ooh_{5000,5500,6000}.bin`、`two_old_{4000,4500}.bin`、`two_old_ooh_{5000,5500,6000}.bin`。
- 2P 仅 P2 开火（P1 选完机不再按 Shot，P2 从 3600 按住 Shot）：`p2f_*`（new）与 `p2f_old_*`（old）；加密采样 `p2f2_{4100..4400}.bin`。
- 2P 仅 P1 开火：`p1f_{4700,5200,5700}.bin`。
- 仅 P2 单打（Coin2/Start2，不投 P1）：`--system 3000:6:0x8 --system 3100:6:0x20 --press 3300:6:0x8:2 --press 3400:6:0x10:2 --press 3500:6:0x10:2 --press 3600:1200:0x10:2` → `p2only_*`(new)、`p2b_*`(new, 4000 帧 P2 按 Bomb)、`p2b_old_*`(old)、`p2b2_*`(new, 4300 帧 P2 按 Bomb)。
- 2P P1 4000 帧 Bomb / P2 4200 帧 Bomb：`two_bomb_*`；2P P2 4700 帧 Bomb：`tb2_*`。
- 1P 死亡时间线：`dthA_*`（3600-4800 按住 Shot，采样 4000..7600）、`dthB_*`（不按 Shot，采样 4000..7600）、`one_new_*`、`one_old_5000.bin`。
- 1P 带 `free_play,out_of_harm,start_stage=N`：`st2_new_5500.bin`、`st2_old_5500.bin`（old build-old2）、`st3_new_5500.bin`、`st4_new_5500.bin`、`st5_new_5500.bin`。
- 标题：`title_new_2800.bin`、`title_old_2900.bin`。
- 难度/设置扰动：`--poke-at 3000:0x80380C:3:1` → `pk_new_diff3.bin`、`pk_old_80C.bin`；`--poke-at 3000:0x803804:3:1` → `pk_new_804.bin`、`pk_old_804.bin`；无扰动 `van_new_4490.bin`、`van_old_4490.bin`。

辅助脚本（均在 `$W`）：`fields.py`（关键字段一览）、`regions.py`（区间 diff）、`pages.py`（页级非零/变化统计）、`words.py`（按 word 对齐比较）、`hexd.py`、`rg.py`（非零区间压缩）、`rec.py`。

## 1. 双打（2P）

### 1.1 模式字 0x80E3CA 的 2P 取值
| 名称 | old | new | 宽度 | 编码 | 语义 | 状态 |
| --- | --- | --- | --- | --- | --- | --- |
| mode 2P 游戏 | 同 new | 0x80E3CA | word | — | `0x0018` = 双打游戏中（与 1P `0x000A` 不同） | verified |
| mode P2 退场 | 同 new | 0x80E3CA | word | — | `0x000B`：2P 中 P2 失尽（`0x8130C0=0xFFFF`）而 P1 仍存活时出现；`0x0000` = GAME OVER/排名/标题 | verified |

证据：`two_new_5000.bin`、`two_old_5000.bin` 的 0x80E3CA=0x0018；`two_old_ooh_5500.bin` mode=0x000B（0x8130C0=0xFFFF、0x8130BE=0x0002）；`p1f_5200.bin` mode=0x000B（0x8130BE=0x0000、0x8130C0=0xFFFF）；`p2f_5700.bin`/`p2f_old_5200.bin` mode=0x000B；`dthA_5800.bin` mode=0x0000（1P 结束）；`c2_5720.bin` mode=0x0009（船选择）；`dthB_7600.bin` mode=0x000A 且 0x812E98=0x239FB8（attract demo）。

### 1.2 P2 自机记录 0x810448
与 P1 记录 0x8103E6 同构，步长 0x62（0x810448-0x8103E6=0x62），长 0x62 字节（`two_new_ooh_5500.bin` 逐偏移对照）。

| 名称 | old | new | 宽度 | 语义 | 状态 |
| --- | --- | --- | --- | --- | --- |
| P2 ship 基址 | 同 new | 0x810448 | 0x62 字节记录 | 记录同 P1（0x8103E6） | verified |
| P2 标志字 (+0x00) | 同 new | 0x810448 | word | 0x8000 在飞；0xC0C0 Bomb 发动；0x9000 复归/无敌帧；0x0500 死亡过渡；0x0100 亦见（死亡过程） | verified（0x8000/0xC0C0/0x0500）|
| P2 x/y (+0x02/+0x04) | 同 new | 0x81044A/0x81044C | word | 64 分之一的像素坐标 | verified |
| P2 机种图像 (+0x0C) | 同 new | 0x810454 | word | P1=0x1520，P2=0x1BC4（`two_new_ooh_5500.bin`） | verified |
| P2 判定框 (+0x10..+0x17) | 同 new | 0x810458..0x81045F | 4×word | +0x10 right/+0x12 left/+0x14 down/+0x16 up（同 P1） | verified（数值随 P2 移动变化）|
| P2 bombs (+0x24) | 同 new | 0x81046C | byte | 当前可用 Bomb 数（3600 判定） | verified |
| P2 bomb 容量 (+0x25) | 同 new | 0x81046D | byte | Bomb 容量（初始/复位值） | verified |
| P2 safeFrames (+0x3E) | 同 new | 0x810486 | byte | 同 P1 的 0x810424（+0x3E）：`two_new_ooh_5500.bin` 为 0x16，P1 的 0x810424=0xEF（out_of_harm 写 0xF0 被逐帧减 1） | verified |
| P2 laserOn (+0x3F) | 同 new | 0x810487 | byte | 同 P1 +0x3F | hypothesis（未单独扰动） |

Bomb 证据：`tb2_4650.bin`（0x81046C=01、0x81046D=01、ship2=0x8000）→ 4700 帧 P2 按 Bomb → `tb2_4710.bin` ship2=0xC0C0、0x81046C=00、0x81046D=01；`two_bomb_4010.bin` P1 Bomb：0x81040A 03→02、0x81040B 不变（对照）。`p2b_4010`/`p2b_old_4010`（old 复验）：ship2=0xC0C0、0x81046C=00。
**注意**：2P 与仅 P2 单打中 P2 初始 0x81046C/0x81046D = 01/01（`two_new_4000.bin`：P1=03/03，P2=01/01），P2 死一次后 `two_new_4500.bin`=01/01 → `two_new_ooh_5000.bin`=02/02（0x8130C0 2→1）；P1 每死一次容量 3→4→5→6（`dthA_4000/4400/4800/5100`：0x81040A/0x81040B = 03/03, 04/04, 05/05, 00/06）。P2 起始值为 1 的原因未定 → open。

### 1.3 P2 分数
| 名称 | old | new | 宽度 | 编码 | 语义 | 状态 |
| --- | --- | --- | --- | --- | --- | --- |
| score2 | 同 new | 0x81B444 | long | BCD×10 | P2 得分 | verified |
| 分数镜像 | 同 new | 0x81B448 | long | BCD | = 最近一次得分更新的玩家分数：1P 时 = score1，2P/仅 P2 时 = score2（`one_new_5000`=0x8013、`two_new_5000`=0x8413、`p2only_4500`=0x5776） | verified（观测一致；具体“谁在写”未反汇编确认）|

证据：`two_new_5000.bin` 0x81B440=0x00001523、0x81B444=0x00008413（BCD 8413→84130）、0x81B448=0x00008413；`two_old_5000.bin` 0x81B440=0x3719、0x81B444=0x8476、0x81B448=0x8476（old 复验）；`p2only_4500.bin` 0x81B440=0、0x81B444=0x00005776；`two_new_ooh_5500.bin` 0x81B444=0x00008311。1P 对照 `one_new_5000.bin`：0x81B448=0x00008013=score1。

### 1.4 两队剩余机数
| 名称 | old | new | 宽度 | 编码 | 语义 | 状态 |
| --- | --- | --- | --- | --- | --- | --- |
| P1 ships | 同 new | 0x8130BE | word | 0002→0001→0000→FFFF（无游戏/游戏结束）；低字节 0x8130BF 即 ddpdojblk.h 的 kShips（值相同，高字节仅在 FFFF 时为 FF） | verified |
| P2 ships | 同 new | 0x8130C0 | word | 同上，P2 专用；无 P2 时（含 1P 游戏、标题）为 0xFFFF | verified |

证据：`two_new_4000/4500/5000/ooh_5500/ooh_6000`：0x8130BE 恒 0002，0x8130C0 = 0002,0002,0001,0000,0000；`two_old_ooh_4000/4500/5000/5500`：0x8130C0=0002,0002,0001,FFFF；`p2f_4700/5200/5700`：C0=0001,0000,FFFF；`p2only_4500/5600`：C0=0001,FFFF 且 0x8130BE=FFFF；`one_new_5000`/`title_new_2800`：C0=FFFF。`dthA` 4000→4400→4800→5100：0x8130BE=0002,0001,0000,FFFF。反汇编佐证：`284F72: tst.w $8130BE / 6b26 bmi`（为负即无游戏）。

### 1.5 P2 连击 / chainBest / hyper gauge 镜像
| 名称 | old | new | 宽度 | 编码 | 语义 | 状态 |
| --- | --- | --- | --- | --- | --- | --- |
| P2 chain | 同 new | 0x81B604 | word | BCD | P2 当前连击数 | verified |
| P2 chain 副本 | 同 new | 0x81B606 | word | BCD | 与 0x81B604 同值（观测；与 P1 的 0x81B5DA/0x81B5DC 对应） | verified（观测一致）|
| P1 chainBest | 同 new | 0x81B632 | word | BCD | P1 本局最大连击 | verified |
| P2 chainBest | 同 new | 0x81B634 | word | BCD | P2 本局最大连击 | verified |
| P2 hyperGauge | 同 new | 0x81B64C | word | 线性（满 0x95F） | P2 的 hyper 槽（P1 为 0x81B64A） | verified |

证据：`p2f2_4150.bin`（P2 开火、P1 未开火）：0x81B5DA=0、0x81B604=0x19、0x81B606=0x19、0x81B632=0、0x81B634=0x19；`p2f2_4200.bin`：0x81B604=0x24、0x81B634=0x24、0x81B5DA=0、0x81B632=0。`two_new_4500.bin`：0x81B5DA=5、0x81B604=0x17、0x81B632=0x14、0x81B634=0x38。`p2only_4500.bin`（1P 流程但只 P2）：0x81B5DA=0、0x81B604=0x23、0x81B634=0x27、0x81B64A=0、0x81B64C=0x300。`two_new_ooh_5500.bin`：0x81B64A=0x80、0x81B64C=0x5D0。
反汇编（A 半 old；B 半 new 有对应命中）：`184F68: cmp.w $81B5DA,d0 / 184F70: move.w $81B5DA,$81B632`（P1 chainBest 取 max）；`185548/185550` 同；`18500C: move.w $81B5DA,$81B5DC; move.l $81B5D2,$81B5D6`。B 半对 0x81B5DC/0x81B632/0x81B634/0x81B64C 的命中：`286322, 286384, 2863B6, 2863B8, 2863C4, 2863C8`、`27FB5A`(0x81B64C)、`27FBE0`(0x81B64A)。

P1/P2 对称字段块（0x81B5BE 起 P1，+0x2A = 0x81B5E8 起 P2，各约 0x22 字节）：
- 0x81B5B2 = 0x38（所有 dump 恒为 56，可能为 chain 槽满值常量）。
- P1：0x81B5BE=8、0x81B5C2=240、0x81B5C6=56、0x81B5CC、0x81B5D4/0x81B5D8（`dthA_4000`=0x1216/0x1216，`st2_new_5500`=0x5703）、0x81B5DA/DC chain、0x81B5DE=30、0x81B5E0=20。
- P2（`p2f2_4150/4200`）：0x81B5E8=8、0x81B5EA=0x2D/0x2F、0x81B5EC=240、0x81B5F0=56、0x81B5F2=0xE5/0xE7、0x81B5F4=0x2D/0x2F、0x81B5F6=0x27→0x6B→0x9D（递增）、0x81B5FA=0x170→0x214、0x81B5FE/0x81B602 同值、0x81B604/06 chain、0x81B608=30。其中链槽/计时器具体含义未逐一确认 → 部分 open。
- 0x81B5C0（ddpdojblk.h 的 kChainGauge）实测：`dthA_4000`=0x30（chain=0x16）、`dthA_4600`=0x1A（chain=0x28）、`st2_new_5500`=0（chain=0x32）、`two_new_4500`=0x2A。存在 chain 活跃而该字为 0 的情况（st2_new），故“0x81B5C0 = chain 槽”不能单靠现象定论；0x81B5B2 恒 56 更像满值 → open（未扰动）。

### 1.6 1P 专用 / P2 镜像的“一局计数”
| 名称 | old | new | 宽度 | 语义 | 状态 |
| --- | --- | --- | --- | --- | --- |
| P1 shipsLost | 同 new | 0x812938 | word | P1 失机数（P2 失机不影响：`two_new_ooh_5500` P2 死 2 次该字=0） | verified |
| P2 shipsLost | 同 new | 0x81293A | word | P2 失机数（`two_new_ooh_5500`=2，同时 0x812938=0） | verified（1 例对照）|
| P1 bombsUsed | 同 new | 0x812940 | word | P1 用弹数（P2 在 p2b 用弹后仍为 0） | verified |
| P2 bombsUsed | 同 new | 0x812942 | word | P2 用弹数（`p2b_4010.bin` 与 `p2b_old_4010.bin` 均为 1，0x812940=0） | verified |
| 0x81293C / 0x81293E | 同 new | 0x81293C / 0x81293E | word | `dthA_4400`：0x812938=1 时 0x81293C=2；`two_new_ooh_5500`：0x81293A=2 时 0x81293E=4。疑似 ×2 派生计数 | hypothesis |
| 0x812946 | 同 new | 0x812946 | word | P2 Bomb 后=1（`p2b_4010`、`p2b_old_4010`），与 0x812942 同变；含义未定 | open |

异常记录：`dthB_4400.bin`（1P 不射击）0x8130BE=0001 而 0x812938=0002；`dthB_4800.bin`（0x8130BE=FFFF）0x812938=0000。可能“失机数”在死亡动画/重开时被提前写或清零 → open。

### 1.7 old 与 new 的 2P 对照
- 地址布局在 old 完全成立：`two_old_5000.bin` mode=0x0018、ship1=ship2=0x8000、0x81B444=0x8476、0x81B448=0x8476；`p2f_old_*`、`p2b_old_*`、`two_old_ooh_*` 均复验（0x81B604/0x81B634、0x8130C0、0x812942、0x81046C/D）。
- 2P 下 old/new 的**玩法进程会分歧**：同输入 5000 帧 `two_new_5000` chain=0x07 / chainBest=0x14、score1=0x1523、score2=0x8413；`two_old_5000` chain=0x23 / chainBest=0x23、score1=0x3719、score2=0x8476（P2 死亡时刻不同，`two_old_ooh_5500` 已 0x0B 而 `two_new_ooh_5500` 仍 0x18）。布局相同、数值不必相同。

## 2. 电池 / 设置 / 高分表（old vs new）

### 2.1 设置区：old 与 new 实际共用 0x803800-0x80380F
标题画面两版默认字节完全一致：
```
803800: 36 98 21 36 76 34 96 21 00 01 01 02 01 00 00 01   (title_new_2800.bin)
803800: 36 98 21 36 76 34 96 21 00 01 01 02 01 00 00 01   (title_old_2900.bin)
```
（唯一差异在 0x803811 版本字节：new=0x01、old=0x00；0x803810 两版均为 0x00。）
| 名称 | old | new | 宽度 | 语义 | 状态 |
| --- | --- | --- | --- | --- | --- |
| version | 0x803811 | 0x803811 | byte | 0x803811：0=old，1=new（复验） | verified |
| difficulty | 0x80380C | 0x80380C | byte | 1=Normal（默认）；old 也读这一字节 | verified |
| continue | 0x803809 | 0x803809 | byte | 默认 1 | verified（默认值 + cfg） |
| demo_sound | 0x80380A | 0x80380A | byte | 默认 1 | verified（默认值）|
| extend / ships / rapid | 0x80380D/E/F | 0x80380D/E/F | byte | 默认 00/00/01 | verified（默认值；未逐项扰动）|
| 0x80380B | 0x80380B | 同 new | byte | 默认 02，含义未明（coinage 相关候选） | open |

**扰动证据（关键）**：`--poke-at 3000:0x80380C:3:1`（difficulty=3 Very hard）后 4490 帧 gameRank 0x81309E 由 0x38 变为 0xF0：
- new：`van_new_4490.bin` 0x81309E=0x38 → `pk_new_diff3.bin` 0x81309E=0xF0（同时 0x80380C 读回 0x0300 的高字节 03）。
- old：`van_old_4490.bin` 0x81309E=0x38 → `pk_old_80C.bin` 0x81309E=0xF0。
- 对照 `--poke-at 3000:0x803804:3:1`：`pk_old_804.bin`、`pk_new_804.bin` 的 0x81309E 均仍为 0x38（无影响）。因此 **old 并不从 0x803804 读难度**，ddpdoj 风格假设不适用。

### 2.2 高分表 0x803824-0x8038BA
| 名称 | old | new | 宽度 | 语义 | 状态 |
| --- | --- | --- | --- | --- | --- |
| 排名表总分范围 | 同 new | 0x803824-0x8038BA | 0x97 字节 | game.cfg `score_table` 范围；old/new 默认内容不同 | verified |
| 前 5 名分数 | 0x803824..0x803837 | 0x803824..0x803837 | 5×long BCD | new: 0x01182223, 0x00846001, 0x00816579, 0x00775305, 0x00699653；old: 0x00729671, 0x00728094, 0x00719354, 0x00704468, 0x00694352 | verified（数值对照标题/排名画面）|
| 其余数组 0x803838-0x8038BA | 同 new | 0x803838-0x8038BA | 未完全解码 | 含 maxhit/stage/机种等默认值（old/new 亦不同） | open |

证据：`title_new_2800.bin` / `title_old_2900.bin` 0x803824-0x803837 如上；`dthA_6000.bin`（GAME OVER 之后的 SCORE RANKING 画面，`--shot dthA_6000.png` 实拍：1ST OSD 11822234 MAXHIT 719 STAGE 4 EXPERT … 5TH KMT）与 `title_new_2800.bin` 在 0x803824-0x8038BA **无任何字节差异**（`regions.py dthA_6000.bin title_new_2800.bin 0x3800 0x3A00` 仅有 0x803816-0x80381B、0x803823 及 0x80390A+ 的变化）；说明本局低分（0x59）未改写排名表。

### 2.3 0x803900-0x803FFF
该区在运行中有大量非零且 old/new 不同（`old_feat.bin` vs `new_feat.bin` 在 0x80397C-0x803FB7 有数百字节差异；`st2_new_5500` vs `st2_old_5500` 页变化：803800=69、803C00=354）。疑似运行期显示/工作缓冲借用电池区上段 → 具体结构 open。

## 3. 全 RAM 扫描：未归类但随游戏状态变化的区域

页级统计（`pages.py`，标题/1P 游戏中/attract/2P 中/2P 结束）主要非零页：
- 0x800000-0x8007FF（工作区）、0x801400-0x8037FF（静态数据，5 个 dump 全同）、0x803800-0x803FFF（电池+缓冲）、0x805000-0x80B800（游戏对象/显示缓冲，见下）、0x80C800-0x8107FF（全局/自机）、0x811000-0x811FFF（弹/激光 1P 侧）、0x812400-0x8133FF（全局与敌计数）、0x813400-0x8171FF（敌/地面敌/蜜蜂，1P 游戏中非零、attract 为 0）、0x817C00-0x81B3FF（弹 + 大记录池）、0x81B400-0x81BFFF（分数/chain/hyper + 记录池）、0x81C800-0x81CFFF（记录池）、0x81FC00-0x81FFFF（栈）。

以下区域尚未归类（证据为 dump 数值 + 非零统计；除注明外未做扰动）：

1. **0x800000-0x8007FF 工作/任务区**（hypothesis）
   - 0x800000 起为含 B 半程序指针的定长记录，如 `dthA_4000.bin`：`800000: 80 F7 80 39 3E 22 A2 38 06 20 81 21 80 2F 1E 22 A1 D4 06 20 81 38 80 48 1E 22 9F 7C ...`（指针 0x22A238、0x22A1D4、0x229F7C 均在 new B 半）。
   - 0x800400-0x8007FF 仅在游戏进行中出现（标题 0；1P 19 字节；2P 40 字节；2P 结束 82 字节）：`two_new_ooh_5000.bin` `800400: 00 00 00 00 02 01 81 6F 80 D0 49 1C C4 A0 08 10 ...`（8/16 字节记录含 0x49,0x1C 等）。old/new 在同帧亦不同（`st2_new` vs `st2_old` 该页 401 字节变化）。→ 具体语义 open。

2. **0x809000-0x80907B（另 attract 时 0x809274-0x8092A3）**（open，疑似 12 字节任务记录）
   - 12 字节周期明显：`st2_new_5500.bin` `809000: 02 08 20 02 80 8C 83 CE 00 22 C7 94 | 02 08 20 02 80 8F 83 DB 00 22 C7 7C | 02 08 20 02 80 44 83 B0 00 22 C8 54 ...`（每记录末为 B 半代码指针 0x22C794/0x22C77C/0x22C854）。
   - 仅在 1P 流程（`dthA_4000` 0x809000-0x80906F；`st2_new`/`st3_new` 0x809000-0x80907B）与 attract（`one_new_7500` 0x809000-0x80907B 及 0x809274-0x8092A3）非零；2P 游戏中与 2P 结束（`two_new_ooh_5500`、`two_new_6500`）为 0。
   - `xref.py program.bin 809000`：命中 0x118929、0x118931（A 半）与 0x218929、0x218931（B 半）；周边反汇编是数据表样式（`218920: 0000814B 00000A3A 00008090 ...`），更可能是表项而非代码寻址 → 语义 open。

3. **0x80B400-0x80B800**（hypothesis：画面描述/列表缓冲）
   - `one_new_7500.bin`（attract demo）0x80B401-0x80B443 呈 8 字节记录：`00 90 48 84 C7 EB 00 18 | 00 90 49 84 C7 EC 00 18 | 00 90 4A 84 C7 ED 00 18 ...`（中间字逐条 +1）。
   - `two_new_6500.bin`（2P 结束/排名）`00 90 47 DC C6 34 00 0C | 00 90 48 DC C6 35 00 0C | ... 00 90 42 D8 C6 39 00 0C ...`（数百字节，字段逐条变化）。
   - 1P 游戏中（`dthA_4000`）、2P 仅 P2 开火（`p2f2_4200`）、标题（`title_new_2800`）为 0；`two_new_ooh_5500` 仅 0x80B401-0x80B443 52 字节。old 对应情况未单独采样 → open。

4. **0x818C00-0x81B3FF：160 × 0x40 记录池**（open；与 0x817F8C 弹池网格错开 0x0C，别混）
   - 网格固定为 0x818C00 + 0x40·n（n=0..159），页内非零均落在同一偏移。`dthA_4000.bin` 每条仅 +0x0E 为 FFFF：`818C00: 00 00 00 00 00 00 00 00 00 00 00 00 00 00 FF FF`，共 160 条（0x818C0E..0x81B3CE 步长 0x40）。
   - 2P/特效多时被填满：`two_new_ooh_5500.bin` `818C00: 00 00 00 00 00 00 12 D9 00 00 00 00 82 07 46 75 35 4C FC 00 FE 00 00 1B FC FC 04 10 00 1B FD 20 ...`（含 0x82074675 类指针、坐标）。old/new 同帧差异大（818400/818800/818C00 页各 ~330-390 字节）→ 疑似特效/粒子/弹出物记录池，语义 open。`xref 818C00` 无绝对长字面量命中（基址+偏移间接访问）。

5. **0x81B800-0x81BA05 记录池**（open）
   - `dthA_4000.bin`：`81B800: FE 00 00 00 00 22 1A 1A 00 22 1A 4A FF FF 00 00 00 00 C0 07 6F B2 15 4A F2 00 F6 00 00 20 2C B0 0E 50 00 01 FF FF 00 00 1E 00 ...`，0x81B838 起第二条同构（0x40 步长，含 0x221A1A/0x221F1E 类代码指针与坐标 0x6FB2、0x154A）。2P 时延伸到 0x81BA05。

6. **0x81C8EB-0x81CB2D（1P；2P 到 0x81CB4D）**（open，含代码指针 0x22B3F0）
   - `dthA_4000.bin` `81C8E8: 00 00 00 06 80 00 36 6C 2A 86 FE 00 FE 00 00 22 B3 F0 02 10 00 34 00 7C 00 28 99 D0 00 0E 05 54 00 1E 00 00 00 70 ...`，约 0x1E-0x20 步长的多条记录（0x81C8EB、0x81C92E、0x81C96C、0x81C9AC、0x81C9EC、0x81CA2E、0x81CA6C）。
   - `xref.py program.bin 81C8EC`：0x159A7C、0x187BC2、0x187BE8、0x187C78（A 半）、0x25A630、0x289086、0x2890AC、0x28913C（B 半）→ 两版均有真实代码引用，值得后续深挖。

7. **0x81CDEE-0x81CFF0（1P 8 条；2P 到 0x81CFF0+）**（open）
   - `dthA_4000.bin` `81CDE0: ... 00 05 80 04 43 E5 12 41 FA 00 FC 00 00 22 A2 38 06 20 00 0C 00 0C 00 28 9E BA 00 01 00 00 20 1E 00 00 F4 00 ...`，0x20 步长同构记录（0x81CDEE、0x81CE0E、0x81CE2E…），含 0x22A238 代码指针。2P 时约多 2 条。

8. **0x81FC00-0x81FFFF 栈区**（verified 结构，内容随运行变化）
   - 非零从约 0x81FE35-0x81FED9 一直延伸到 0x81FFFF（grows down from 0x820000）：`title_new_2800` 0x81FED9 起、`dthA_4000` 0x81FE61 起、`st2_new_5500` 0x81FE61 起、`two_new_ooh_5500` 0x81FE35 起。
   - old/new 同帧差异 316 字节（`psum.py st2_new_5500 st2_old_5500` 的 81FC00 页）。

## 4. open / 未解决
- P2 初始 Bomb 为何是 01/01 而 P1 是 03/03（`two_new_4000`、`p2b2_4000` 复现），是否 2P 规则/初始化差异：未定。
- 0x81B5C0 作为 chainGauge 与 0x81B5B2 恒 0x38 的关系：`st2_new_5500` chain=0x32 而 0x81B5C0=0，未做 poke 扰动，机制未定。
- P2 的 hyperStock/hyperOn/hyperLevel/hyperLeft/hyperRank 具体地址未定位（0x81B5E8-0x81B608 块中 0x81B5EC=240、0x81B5F0=56、0x81B5F2/F4/F6 递增，未确认哪一个对应）。
- Continue 流程未触发成功：`0x81B49A`（continued）在所有 dump 均为 0；1P 不射击时 GAME OVER 画面（`c1_5520.png` 实拍）在 5500 帧按 Start 无效（`c1_5520.bin` mode=0），5700 帧按 Start 进入船选择（`c2_5720.png`/`c2_5720.bin` mode=9、分数清零）；old 同（`c2o_5720` mode=9）。真正 continue 的时机/条件（是否要投币、窗口帧）未找到。
- 高分表 0x803838-0x8038BA 各数组（maxhit/stage 等）逐字段结构未完全解码。
- 0x803900-0x803FFF 运行期缓冲结构与用途未定。
- 0x809000、0x80B400、0x818C00-0x81B3FF、0x81B800、0x81C8EB、0x81CDEE 各记录池的语义仅给出数值/状态相关性证据，均未做主动 poke 扰动。
- `dthB_4400` 0x812938=2 与 0x8130BE=1 不一致、`dthB_4800` 归零的计数语义未定。
- `two_old_ooh_5500` 0x81293E=4 时 0x81293A=2（疑似 ×2 派生）未验证。
