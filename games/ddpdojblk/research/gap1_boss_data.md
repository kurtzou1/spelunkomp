# Boss 对象、HP/相位计时与脚本任务结构定位（group=gap1_boss_data）

工作区根：`<工作区>`；ROM：`<ROM目录>`；临时目录：`<临时目录>`（= `.tmp/s/4c70ce2f`），本组临时产物在 `<临时目录>/wf/gap1_boss_data/`。
所有 RAM 观测来自 `spelunk-headless --cpu interpreter`（new：`<临时目录>/build/spelunk-headless`（B 半）；old：`<临时目录>/build-old2/spelunk-headless` + old cfg）。
默认长跑配方（NEW）：`--frames 13010 --features free_play,out_of_harm --system 3000:6:4 --system 3100:6:0x10
--press 3300:6:0x10 --press 3400:6:0x10 --press 3500:6:0x10 --press 3600:29000:0x10`
（在 9800 / 11900 存 `--save-state`，续跑用 `--load-state` + `--ram-log` 得到 9800..9820 与 11900..13000 的**逐帧**128 KB RAM，帧号连续；
注意续跑必须再次传 `--features free_play,out_of_harm`，否则 out_of_harm 不生效）。
OLD 长跑配方：`--frames 13350 --features free_play,out_of_harm` 同上输入（在 11800 存 state，续跑逐帧 11800..13300）。
**核心结论：Boss 状态不在固定全局，而在波次/任务表 `0x81332C`（58×0x50）的条目 16（基址 0x81382C）里；Boss 主 HP 经指针 `0x81B62A` 发布为 `0x813842`（long）。**

## 0. 地址总表（old / new 两列）

| 名称 | old | new | 宽度 | 编码 | 语义 | 状态 |
| --- | --- | --- | --- | --- | --- | --- |
| bossOn | 同 new | 0x8130F8 | word（按字节位操作） | 位域 | Boss/事件阶段；新实测精确切换帧见 §1 | verified |
| bossTaskTable | 同 new | 0x81332C | 58 × 0x50 = 0x1220 字节 | 结构数组 | 波次/脚本任务上下文表；条目 k 基址 = 0x81332C+0x50·k | verified（表基址/步长/清零例程）；各条目语义大多 open |
| bossTaskCtx（a5） | 同 new | 0x81382C | 0x50（条目 16） | 结构 | Stage 0 Boss 任务上下文基址（旧称「Boss 任务记录」）；运行时 a5=0x81382C | verified |
| ctx.flags | 同 new | 0x81382C | word | 位域 | 任务活动/状态字：Boss 战 0x8006，击破瞬间（12506 / old 12891）清零；12912 起重新装入下一任务 | verified |
| ctx.enemyPtr | 同 new | 0x813832 | long | 指针 | `0x6(a5)` = 指向 Boss 本体记录（Stage 0：0x81523C）；12912 后改指 0x81465C（air 池） | verified |
| **bossHp（本阶段主 HP）** | 同 new | **0x813842** | long | 整数（减法计数） | `0x16(a5)`；Boss 主 HP：满值 0x16C00（9800..10000），受击下降，≤-1（0xFFFFFFFF）即转相位 0xD701；只被玩家攻击扣减 | **verified**（A/B、poke 双向、写者 watch、old 实跑） |
| bossHpPart2 | 同 new | 0x813846 | long | 整数 | `0x1A(a5)`；第 2 部件 HP（静态：0x294BFC / old 0x193654 `sub.l d2,0x1a(a5)`）；Stage 0 全程 0xFFFFFFFF | hypothesis |
| bossHpPart3 | 同 new | 0x81384A | long | 整数 | `0x1E(a5)`；第 3 部件 HP（静态：0x294CE0 / old 0x193738 `sub.l d2,0x1e(a5)`）；Stage 0 全程 0xFFFFFFFF | hypothesis |
| ctx.counter1 | 同 new | 0x81384E | word | 递减 1/帧 | +0x22(a5)；0x21BB@11900 → 0x216D@12000（写者 0x294F3C；old 对应 0x193? 未定位） | hypothesis |
| ctx.counter2 | 同 new | 0x813850 | word | 0x14→0 递减 | +0x24(a5)；写者 0x29290E；11800..11806 观测 0x14,0x13,...,0x0F | hypothesis |
| bossHpUnit | 同 new | 0x81B626 | long | 整数 | Boss HP 槽单位/血条刻度：Stage 0 = 0x1A0（其他关 0x322/0x4A0/0x500/0x700/0x500，§3）；读于 0x284A3E/0x18369C 的 `d3=0x200+HP/unit` 循环 | verified（Stage 0 值/读法）；各关常量见 §3 |
| bossHpPtr | 同 new | 0x81B62A | long | 指针 | = a5+0x16 = 0x813842（Boss 战期间）；12911 清 0 | verified |
| bossDefeated | 同 new | 0x812972 | word | 0/1 | Boss 击破标志：击破例程写 1（new 12506 / old 12891），随关卡切换清 0（new 12913 / old 13172）；被失机/死亡例程读 | verified |
| moreBullets | 同 new | 0x81B414 / 0x81B416 / 0x81B418 | word ×3 | 0/1 | Boss 脚本置 1（敌弹槽扩容 70→110→160/190）；本配方 9800 起已全为 1/1/0 | verified（值）；首次置位帧在 9800 之前，未钉帧 |
| groundPool | 同 new | 0x81521C | 50 × 0x20 | 结构数组 | 地面/Boss 部件记录池；Boss 战活动槽 = 0..9（首字 bit15=1），其中 **slot1=0x81523C 为 Boss 本体** | verified（池/活动槽/记录偏移与碰撞例程） |
| groundEnemyCount | 同 new | 0x815EA0 | word | 整数 | 活动地面/Boss 槽数：10@9800 → 9@11900..12505 → 0@12506 | verified |
| airEnemyCount | 同 new | 0x815E9E | word | 整数 | 活动空中敌数：4@9800 → 0@11900..12505（Boss 期 0） | verified |
| bossBodyRecord | 同 new | 0x81523C | 0x20 | 结构 | Boss 本体记录（= ground slot 1 = `ctx.enemyPtr`）；见 §4 字段 | verified |
| waveTableInit | 同 new | 代码 0x26331E/0x263514；old 0x162398/0x16258E | — | — | 关卡开始清 58×0x50 表（`move.w #0,h0,d0=0x1C26` 清 0x81332C..0x81387B 等） | verified（静态） |

（表中 old 「同 new」项的 old 实跑证据见 §5：old 在同一地址观测到同一结构/同一行为。）

## 1. bossOn 0x8130F8 精确序列（复现）

NEW 长跑（上述配方）逐帧 `--ram-log`（11900..13000）与 `--dump-ram` 稀疏点：
- 稀疏点：9800=0x0501，10100=0x1701，12000=0xD701，12600=0xCF01，12700=0xCF19，12900=0xCF1F，13000=0x0000
  （与任务给定序列完全一致；命令 `ram.py get <临时目录>/wf/gap1_boss_data/new/s9800.bin 0x8130F8` 等）。
- 逐帧精确切换（11900..13000）：
  - 11979：0x1701 → 0xD701（与 0x813842 掉到 0xFFFFFFFF 同帧，见 §2）
  - 12506：0xD701 → 0xCF01（同时 0x812972: 0→1，0x81382C 首字 0x8006→0，0x815EA0 9→0）
  - 12615：0xCF01 → 0xCF19；12858：→0xCF1D；12877：→0xCF1F；12910：→0x0000
  - 12911：0x81B62A=0、0x81B626=0（任务上下文清空）；12912：0x81382C 起被新任务覆盖写入；12913：0x812972→0。
OLD 长跑（`build-old2` + old cfg，14500 帧配方，从 st11800 逐帧 ram-log 到 13300）：
- 11900=0x1701（与 new 一致），12390→0xD701，12891→0xCF01（同时 0x812972 0→1），13000→0xCF19，
  13117→0xCF1D，13136→0xCF1F，13169→0x0000，13172 0x81B62A=0 / 0x812972=0。
- 与已知 old 稀疏点（0xD701@12400、0xCF01@12900、0xCF19@13100）吻合，相位时刻比 new 晚 ~410 帧。

## 2. Boss HP 0x813842（核心，verified）

### 2.1 指针与写者
- Boss 起始脚本（Stage 0）NEW 0x292794（dis.py 实读）：
  ```
  292794: bset #0,$8130F8 ; 29279C: bset #2,$8130F8 ; 2927A4: bset #0,$8130F9
  2927AC: move.l #$1A0,$81B626
  2927B6: lea 0x16(a5),a0
  2927BA: move.l a0,$81B62A          ← 把 a5+0x16 发布到固定指针
  2927C0: jsr $294AD6 ; jsr $294EEA ; jsr $294F0A
  2927D2: move.w #1,$81B414 ; 2927DA: move.w #1,$81B416 ; (loop2: 2927EC move.w #1,$81B418)
  ```
- OLD 对应脚本 0x191188（dis.py 实读）：`bset #0/#2,$8130F8`（191188/191190）、`bset #0,$8130F9`（191198）、
  `move.l #$1A0,$81B626`（1911A0）、`lea 0x16(a5),a0; move.l a0,$81B62A`（1911AA/1911AE）、
  `jsr 19352E/193942/193962`、`move.w #1,$81B414/$81B416/$81B418`（1911C6/1911CE/1911E0）。与 NEW 逐条同构。
- 运行期 `0x81B62A` = 0x00813842（new 9800/11900/12000/12900，old 11900/12300）→ **a5 = 0x81382C**（0x813842 − 0x16）。
- 写者（`SPELUNK_WATCH=81382c-813850`，从 st11800 续跑 6 帧，new）：
  `watch: 294B3A writes 00003448 to 813842`（每 2 帧一次，值 0x3448→0x33B0→0x3318…）。
  NEW 0x294AD8 起（0x294AD6 为 rts 占位）反汇编：
  ```
  294B2A: move.l #$7FFF,d2
  294B30: sub.w 0x18(a6),d2            ; d2 = 0x7FFF − 部件记录 +0x18 的受击量
  294B34: tst.w 0xE8(a6); bne 294B3E
  294B3A: sub.l d2,0x16(a5)            ; ← bossHp -= 伤害
  294B3E: move.w #$7FFF,d0; move.w d0,0x18(a6)   ; 复位部件 +0x18
  ...
  294B56: move.l #$48CC,d2; 294B5C: cmp.l 0x16(a5),d2  ; 低于阈值换形态/动画
  294B7A: tst.l 0x16(a5); bpl 294BA8   ; HP<0 → jsr 0x2428A6；d0==0 则 294B8E: move.l #$200,0x16(a5)（下一形态）
                                       ;        否则 294B9A: move.l #$30000,$81B61A; bra 294DD4（击破演出）
  ```
  OLD 0x193530 起为同一例程：`193592: sub.l d2,0x16(a5)`、`1935AE: move.l #$6D33,d2`（与 new 阈值 0x48CC 不同），old 脚本 0x1911B4 的 `jsr 0x19352E`（rts）后紧跟 0x193530 例程，与 new 的 0x294AD6/0x294AD8 结构完全一致。
- 读取者（血量条/演出）：NEW 0x284A3E `movea.l $81B62A,a0; move.l (a0),d7; bmi skip; ... 284A9C: move.l $81B626,d0; 循环 sub.l d0,d7; d3++`（d3 = 0x200 + HP/unit，调 0x23FA96）；OLD 0x18369C 同构（`1836FA: move.l $81B626,d0`）。
  注意：读法把 (a0) 当**有符号** long，HP<0 时 `bmi` 直接跳过 → 0xFFFFFFFF 是“阶段结束”哨兵。

### 2.2 实跑数值（NEW，默认长跑）
- 0x813842：9800..10000 = 0x00016C00（满，93184）；10100 = 0x151E0；10200 = 0x13430；10300 = 0x12980；10400 = 0x12980（暂停，未命中）；
  10500 = 0x11BD8；…；11900 = 0x1730；11977 = 0x08；11979 = 0xFFFFFFFF 且 bossOn 0x1701→0xD701；
  11979..12505 恒 0xFFFFFFFF；12506 起（CF01）恒 0xFFFFFFFF；12911 指针清 0；12912 上下文重写后 0x813842 = 0（新任务），
  12932 起为 0x010008（新任务别的含义，非本 Boss）。
- 受击时每 2 帧减 0x98（152），即 76/帧：11800 0x3448 → 11802 0x33B0 → …（见 §2.3 逐帧）。
- OLD：11700=11800=0x6A30（这段时间未命中）、11900=0x589C、12000=0x4F3C、12100=0x3286、12200=0x26CE、12300=0x1A80、
  12390=0xFFFFFFFF（同时 D701）。每 2 帧减 0x96（150）≈75/帧（old shot 逐帧日志：11817 0x699A → 11819 0x6904 …）。

### 2.3 对照实验（A=按住 Shot 激光 / B=无输入；均从 st11800 续跑到 12010，逐帧 ram-log）
- NEW A（`--press 3600:29000:0x10`）：0x813842 11800=0x34E0 → 11900=0x1730 → 11977=0x08 → 11979=0xFFFFFFFF（bossOn→D701）。
  逐帧：偶数帧 0x3448/0x33B0/…（每 2 帧 −0x98）；Boss 本体 0x81523C 的 +0 在 0xA001/0xB401 间交替、+0x18 在 0x7FFF/0x7F67 间交替（0x7FFF−0x98）。
- NEW B（不传 --press）：11800..12009 0x813842 恒 0x34E0，**从未** ≤0；0x81523C 恒 A001/+0x18=0x7FFF；bossOn 恒 0x1701（到 12009）。
  → HP 只在受击时下降，非固定倒计时。
- OLD A：11800=0x6A30 → 12390=0xFFFFFFFF（D701）；逐帧每 2 帧 −0x96（11817 0x699A → 11819 0x6904 …）。
- OLD B：11800..12009 恒 0x6A30，bossOn 恒 0x1701。→ old 同样只受击才掉。
- （对照补充）：`0xD701` 阶段（12000 起，Boss 已“死”）A 与 B 从 st12000 续跑 560 帧：全 128 KB RAM 仅 0x803971/0x803975 两字节不同，
  `0x813842` 恒 0xFFFFFFFF，两者都在 12506 进入 0xCF01、得分同为 0x776330 → 该阶段是固定演出，不受输入影响。

### 2.4 主动扰动（poke，因果验证）
NEW，load st11900 续跑到 12010，`--poke-at 11900:0x813842:VALUE:4`：
- VALUE=0x00000100：11900 0x100 → 11901 0x68 → **11903 0xFFFFFFFF 且 bossOn 0xD701**（基线为 11979；提前 76 帧）。
- VALUE=0x00100000：每 2 帧 −0x98 递减（11901 0xFFF68 … 12008 0xFDFF0），**直至 12008 bossOn 仍为 0x1701**（基线早已在 11979 转 D701）。
OLD，load st11800、`--poke-at 11900:0x813842:0x100:4` 续跑到 12010：11900=0x100 → 11969=0x6A（未命中空转）→ **11971=0xFFFFFFFF 且 D701**（基线 12390）。
→ 因果关系成立：读/写/指针/阶段转换全部由 0x813842 驱动。

## 3. 0x81B626 / 0x81B62A / 0x812972 / 0x81B414-418 线索结果（任务第 2 问）

- **0x81B626（long）**：每关 Boss 起始脚本写入的血量刻度：
  NEW 脚本地址与立即数：0x2927AC=0x1A0（Stage 0）、0x2971F8=0x322、0x29BCCC=0x4A0、0x29ED6E=0x500、0x2A59AC=0x700（同处 0x2A59A4 还 `move.l #$62000,0x16(a5)` 初始化 HP）、0x2A6396=0x500。
  OLD：0x1911A0=0x1A0（Stage 0）、0x195C36=0x322、0x19A7AE=0x4A0、0x19D86C=0x500、0x1A44B4=0x780、0x1A4E32=0x580。
  实测 NEW/OLD Stage 0 全程 0x1A0；12911 清 0。读者：NEW 0x284A3E/0x284A9C、OLD 0x18369C/0x1836FA（§2.1）。
- **0x81B62A（long）**：= 0x813842（a5+0x16）整个 Boss 战期间不变；12911 清 0。读于 0x284A3E / 0x18369C。→ 已追到 a5 基址 0x81382C。
- **0x812972（word）**：Boss 击破标志。
  - 写 1：NEW 0x242968、0x2429E0（`move.w #$1,$812972`，紧接 0x242958 bset #3 / 0x242960 bclr #4 $8130F8）；OLD 0x142CA8、0x142D30（前置 0x142C98 bset #3 / 0x142CA0 bclr #4）。
  - 清 0：NEW 0x2492D8、0x28D682（`clr.w $812972`，分别位于失机例程与 stage 状态机 0x28D6xx 关卡切换）；OLD 0x1489AA、0x18C19C。
  - 读：NEW 0x249508 `tst.w $812972; bne $24A3A2; bclr #5,(a6)…`；OLD 0x148BBC 同构。
  - 实测：NEW 0→1 在 12506（与 CF01 同帧），1→0 在 12913（12910→0000、12911 任务清空后第 3 帧）；OLD 0→1 在 12891，1→0 在 13172。
- **0x81B414 / 0x81B416 / 0x81B418（word ×3）**：NEW 脚本 0x2927D2/DA/E2（loop2 才写 0x81B418）；OLD 0x1911C6/CE/E0。
  实测本配方 9800 起 = 1/1/0（9800..9820 及 11900..13000 逐帧不变；0x81B418 全程 0）。首次置 1 在 9800 之前（本配方未钉帧）。
  读者例（A 半）：0x144FEA、0x1450D4 `tst.w $81B414; beq …; move.w #$6D/$A,d6; tst.w $81B416 …`（按 70/110/160 选槽数）。
- 任务结构偏移：a5 = 0x81382C（上下文），a6 = `0x6(a5)` = 0x81523C（Boss 本体记录）。a6 偏移 0x7F/0xE6/0xE8/0x11A 等：
  0x294C30 `tst.b 0x7F(a6)`、0x294AD8 `tst.w 0xE6(a6)`、0x294B34 `tst.w 0xE8(a6)`（=0 才扣 HP 的开关）均以 a6=0x81523C 为基（0x8152BB/0x815322/0x815324）。
  上下文 0x50 字节即波次表条目：`0x81332C + 0x50*16 = 0x81382C`（条目 16）。

## 4. Boss 期地面槽 0x81521C 与波次表 0x81332C（任务第 3 问）

- 0x81521C 池：50 槽 × 0x20（步长 0x20，由碰撞例程 `move.w (a5)+` 后 `lea 0x1E(a5)` 证实：NEW 0x244F68/0x24507A；OLD 对应 A 半 0x144xxx 未逐条反汇编）。
- 活动槽判定：首字 bit15=1（`bpl skip`）；活动槽数 = 0x815EA0。NEW 11900..12505：0x815EA0=9，活动槽 = 0..9（9 个槽首字 0x8000/0xB401/A001…；
  **slot1=0x81523C 为 Boss 本体**，由 0x813832→0x81523C 与 0x294B3A 的 a6 使用证实；slot2=0x81525C、slot4=0x81529C 是部件 2/3（a6+0x20、a6+0x60））。
- 记录字段（NEW 0x81523C 实测 + 碰撞例程 0x244F8C/0x2450B4 反汇编）：
  +0x00 word flags（bit15 活动，bit13 0x2000=可被击中，本 Boss 战 0xB401 命中帧/0xA001 非命中帧；12506 起 0x8000）、
  +0x02 word x（11900=0x745F → 12000=0x7064 → 12500=0x5464 移动）、+0x04 word y（0x1B46→0x142F）、
  +0x10..+0x16 四个 word 命中盒扩展、**+0x18 word 受击量/伤害缓冲（0x7FFF 基准；命中帧 0x7F67 = 0x7FFF−0x98）**、
  +0x1A word（动画/计时：0x0333→0x0334 等）、+0x1C word、+0x1E word（0@11900..11978，1@11979）。
  12506 起 flags→0，槽内容保留到 12911 被清/重写。
- 0x815EA0 序列：10@9800（同时 0x815E9E=4→1@9820）→ 9@11900..12505 → 0@12506..12911 → 12932 起 0 且 0x815E9E=10（下一波空中敌，0x813832→0x81465C = 0x81459C+0xC0，air 池 slot 6）。
- 0x81332C 波次表（58×0x50，NEW `0x26331E` 清 0x1C26 字；OLD `0x162398` 同）：NEW 12000 时 40/58 条目非零；
  **条目 16 = 0x81382C 为 Stage 0 Boss 任务上下文**（+0=0x8006，+6 long=0x81523C，+0x16 long=HP，与 §2 一致）。
  其余条目（12..15、17..47）形如 `+6 long → 0x81459C/0x81521C 敌记录`、+0x2A 附近含 0x23d762/0x23dece 等代码指针，语义未逐条验证 → hypothesis/open。
  注：本任务的「0x81332C 58×0x50 波次表对应项」即条目 16（0x81382C）—— 与 Boss 任务记录是同一结构，不是两个表。

## 5. OLD（白版）证据汇总

- 运行时（build-old2 + old cfg，13350 帧，`--features free_play,out_of_harm`）：
  `o11900.bin`：ver=0、bossOn=0x1701、0x81B626=0x1A0、0x81B62A=0x00813842、0x813842=0x589C、0x815EA0=9、0x815E9E=0；
  0x81382C 起字：`8006 0001 0008 0081 523c 0000 0e80 0000 0000 0013 23fa 0000 589c ffff ffff ffff ffff 21c2 …`
  （与 NEW 同构：flags 8006、0x813832=0x0081523C、HP 0x813842、part2/3=0xFFFFFFFF、counter 0x81384E=0x21C2）；
  0x81523C 记录：`a001 748b 2156 0000 0000 0000 0000 0000 0e00 1780 0800 0800 7fff 0515 0013 0000`（同 NEW 布局）。
- 稀疏点（`o*.bin`）：11700..12300 bossOn=0x1701 且 HP 递减（0x6A30→0x1A80）；12400..12800 D701 + HP=0xFFFFFFFF；12900/13000 CF01 + 0x812972=1；
  13100 CF19；13200 0x0000、0x81B62A=0、0x81B626=0、0x812972=0。
- A/B/poke 见 §2.3/§2.4。
- 静态：old 脚本 0x191188、例程 0x193530（写 0x193592/0x193654/0x193738）、读 0x18369C、0x812972（0x142CA8/0x142D30/0x1489AA/0x18C19C/0x148BBC）、
  表清零 0x162398、0x81332C 扫描循环 0x16258E/0x162776。
- 已知 old 差异：Stage 0 的 HP 阈值 0x6D33（new 0x48CC）；每击伤害 0x96（new 0x98）；旧 Boss 战比 new 晚约 410 帧进入各相位。

## 6. 0x800000-0x8007FF 与 0x809000 12 字节记录（任务第 4 问后半，negative）

- NEW 11900..13000（逐帧/每 10 帧采样）：
  - 0x800000-0x8007FF：12000 非零 1553 字节；11900..13000 期间变化范围仅 0x800000-0x8002E3（+0x800200 单字节）。内容像渲染/工作队列（3900 等值），
    与 HP 无单调关系（HP 是 0x813842，已证实）→ 语义 open，非 Boss HP。
  - 0x809000-0x80907F（12 字节记录，末 4 字节为 B 半代码指针）：12000..12900 内容完全冻结（如首条 `02080002 80dc809d 0022c7ac`）；
    仅在 11900 与 12000 之间不同（末条指针 0x22C710→0x22C7AC）。全段与 Boss HP 无相关，不承载 Boss 状态 → 排除。
- 0xD701 阶段 A/B 全 RAM diff 仅 2 字节（§2.3），说明没有隐蔽的受击计数器。

## 7. open / 未解决

1. `0x813846`/`0x81384A`（part2/part3 HP）与 `0x81384E`/`0x813850`（计数器）只是静态+单次观测（Stage 0 为 -1 / 递减），未在其它关或其它 Boss 形态上实测 → hypothesis。
2. 其它关卡 Boss（脚本 0x2971F8、0x29BCCC、0x29ED6E、0x2A59AC、0x2A6396 / old 对应）是否也使用波次表条目 16（0x81382C）还是别条目（表项 12..47 里哪些是 Boss 上下文）未实跑（未用 start_stage 逐关到 Boss）→ open。
3. 0x813850 写者 0x29290E 与 0x81384E 写者 0x294F3C 的语义（Boss 动画/攻击模式节拍）未验证；old 对应地址未定位。
4. 0x294B56 阈值 0x48CC（new）/0x6D33（old）触发的“形态切换”在实跑中只见动画/口部变化，未量化（HP 在 0x48CC 附近的行为：10100..10500 HP 下降不均，疑与 0x48CC 及 0x8130CA 条件有关）→ hypothesis。
5. 0x81521C 中 slot 3、5、7、8、9（0x81527C/0x8152BC/0x8152FC/0x81531C/0x81533C）在 Boss 期的具体角色（弹幕/炮台/僚机？）未逐个验证；记录 +0x0A..+0x0F 字段语义 open。
6. 本配方 0x81B414/416 首次置 1 的帧（<9800）未钉；0x81B418 是否仅在二周目置 1 已由静态（0x2927E2 `tst.w $813098`）证实，未实跑二周目。
7. 0x800000-0x8002E3 变动区、0x81332C 其余条目（含 0x23d762/0x23dece 等）语义 open。

## 8. 复现命令要点

```
# NEW 长跑 + 稀疏 dump/state（§1）
timeout 120 "<临时目录>/build/spelunk-headless" --game "<临时目录>/repo/games/ddpdojblk/game.cfg" --roms <ROM目录> \
  --frames 13010 --cpu interpreter --features free_play,out_of_harm \
  --system 3000:6:4 --system 3100:6:0x10 --press 3300:6:0x10 --press 3400:6:0x10 --press 3500:6:0x10 --press 3600:29000:0x10 \
  --dump-ram 9800:…/s9800.bin … --save-state 9800:…/st9800.st --save-state 11900:…/st11900.st
# 逐帧日志（§1/§2）
… --frames 13001 --features free_play,out_of_harm --press 3600:29000:0x10 --load-state …/st11900.st --ram-log …/ram11900.log
# A/B（§2.3）：同命令 load st11800，A 加 --press 3600:29000:0x10，B 不加
# poke（§2.4）：load st11900 + --poke-at 11900:0x813842:0x100:4
# 写者 watch：SPELUNK_WATCH=81382c-813850 … --load-state …/st11800.st --frames 11806
# OLD：把二进制换成 "<临时目录>/build-old2/spelunk-headless"，--game 换成 "<临时目录>/cfg/ddpdojblk-old.cfg"
# 反汇编：python3 -I "<临时目录>/tools/dis.py" "<临时目录>/program.bin" 292794 80
```
所有数值均可用 `<临时目录>/wf/gap1_boss_data/{rd.py,block.py,changed.py,scan_ea.py}` 与 `tools/ram.py` 从上述 dump/log 复算。
