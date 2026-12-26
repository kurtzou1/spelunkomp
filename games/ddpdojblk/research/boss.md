# 关卡、Boss 与流程进度（group=boss）研究笔记

工作区根：`<工作区>`；ROM：`<ROM目录>`；临时目录：`<临时目录>`（=.tmp/s/4c70ce2f/wf/boss）。
所有观测来自 `spelunk-headless --cpu interpreter` 的 RAM dump（128 KB 工作 RAM，大端，文件偏移 0 = 0x800000）。
默认输入配方（除注明外）：3000 投币、3100 Start、3300/3400/3500 确认、3600 起按住 Shot；
带训练特性时用 `--features free_play,out_of_harm`（new 用 `<临时目录>/../build/spelunk-headless`（B 半），
old 用 `../build-old2/spelunk-headless` + old cfg；old 的 vanilla 用 build 二进制 + old cfg 亦可）。

## 0. 地址总表

| 名称 | old | new | 宽度 | 编码 | 语义 | 状态 |
| --- | --- | --- | --- | --- | --- | --- |
| stage | 同 new | 0x813092 | word | 0..4 | 当前关卡（0 起） | verified |
| stageTimes2 | 同 new | 0x813094 | word | =stage*2 | kSetStage 派生 | verified |
| stageTimes4 | 同 new | 0x813096 | word | =stage*4 | kSetStage 派生 | verified |
| bossOn | 同 new | 0x8130F8 | word（按字节位操作） | 位域 | Boss/事件阶段位图（见 §2） | verified（高位/低位若干位语义见下） |
| gameRank | 同 new | 0x81309E | word | 十进制 0..255 | 游戏 rank（公式见 §3） | verified |
| bulletSpeed | 同 new | 0x812950 | word | 0..8（二周目 0..15） | 敌弹速度档（公式见 §4） | verified |
| shipsLost | 同 new | 0x812938 | word | 整数 | P1 已损失机体数（二周目判定项） | verified（地址/写者/变化）；二周目判定见 §6 |
| bombsUsed | 同 new | 0x812940 | word | 整数 | P1 已用炸弹数 | verified（地址/写者） |
| continued | 同 new | 0x81B49A | word | 整数（非 0=续关过） | 续关标志 | verified（地址/写者/读法）；续关流程实测 open |
| beeStages | 同 new | 0x817F82 | word | ×4（每关全蜂 +4） | 拿齐 10 蜂的关数×4 | verified（地址/写者/读法） |
| loop2Flag | 同 new | 0x813098 | word | 0/非0 | 二周目标志（rank/bulletSpeed 直接分支） | verified（静态+扰动） |
| stageClearFlag? | 同 new | 0x81309C | word | 0/1/其它 | bulletSpeed 分支用；语义未定 | hypothesis |
| gameModeWord? | 同 new | 0x813090 | word | 观测=1 | 循环判定 290232 用（==3 跳过） | hypothesis |
| framesPlayed | 同 new | 0x8130C6 | long | 帧数 | 游戏内计时帧（rank 用 >>8；Boss 死亡演出/机体死亡期间暂停） | verified |
| stageScroll? | 同 new | 0x8130CE | word | 累计值 | 关卡进度/卷轴累计（每关起始清 0；Boss 期冻结；关末约 836/612） | verified（数值/清零/冻结）；语义 hypothesis |
| stageCycle? | 同 new | 0x8130CA | word | 0..15 循环 | 每 ~25 帧 +1 的循环值（语义未定） | hypothesis |
| rankTablePtr | 同 new | 0x81315C | long | 程序指针 | 当前难度 rank 基础表指针（new 0x260874；old 0x15FBC8） | verified |
| rankTableSel | 同 new | 0x813160 | word | 字表值 | 由难度选出的表项（默认 0） | verified（静态） |

## 1. 关卡（stage）与 kSetStage

- 程序地址（读/写 0x813092）：new `0x25FD0C: move.w d0,$813092`；old `0x15F07A: move.w d0,$813092`
  （反汇编 `dis.py program.bin 25FD0C` / `160F...` 实测）。
- kSetStage 同时写派生量（new 0x25FD12..0x25FD22）：
  `add.w d0,d0; move.w d0,$813094; add.w d0,d0; move.w d0,$813096` → 0x813094 = stage*2，0x813096 = stage*4。
- new 长跑（`--features free_play,out_of_harm`，30000 帧，每 100 帧 dump，目录 `<临时目录>/wf/boss/fine`）：
  0x813092：8000..12900 = 0；13000..25500 = 1；25600..30000 = 2。
  0x813094/0x813096 同步为 0/0、2/4（13000）、4/8（25600）。
- old vanilla（5000 帧配方，dump 3200..5000）：stage=0，0x813094/96=0（o3200..o5000.bin）。
  old 带特性长跑见 §8（待补）。
- kSetStage 之前的清场：new `0x25FD24` 用 22 个 word 清 0x8130CE..0x8130F9（含 bossOn 0x8130F8），
  由 `0x25FD38`（stage 开始例程）调用；`0x25FD38` 还调用 0x26331E/0x288E0C/0x289084/0x289AE0/0x28AC3A/
  0x289F3A/0x27E98A/0x28131E，并 `move.w #1,d0; jsr $241182; move.l d0,$813144`（建任务）与 `move.w #0,6(a0)`。
- 阶段推进时（new）0x8130F8 在 stage 改变同帧被清 0：12900→13000（stage 0→1）、25500→25600（1→2），
  `clr.w $8130F8` 在 0x28D616 / 0x28D722（stage 任务状态机，0x28D6A2 调 kSetStage）。

## 2. bossOn 0x8130F8（位域）

按字节操作（0x8130F8=高字节，0x8130F9=低字节）。new 中所有引用（`program.bin` 指令级扫描，见 §7 工具法）：

高字节 0x8130F8 的设置者（B 半）：
- `bset #0`：0x292794, 0x2971E8, 0x29BCB4, 0x29ED32, 0x2A598C, 0x2A63AA（5 关 + 额外一组）
- `bset #1`：0x2932DE, 0x297AB2, 0x29C852, 0x29F6D4, 0x2A59EA, 0x2A632A
- `bset #2`：0x29279C, 0x2971F0, 0x29BCBC, 0x29ED3A, 0x2A5994, 0x2A63B2
- `bset #3`：0x242958, 0x2429D0（Boss 击破时；同处 `bclr #4`），以及 0x2847FE, 0x284B5E, 0x285CD6, 0x285E50
- `bset #4`：0x2932D6, 0x297AAA, 0x29C84A, 0x29F6CC, 0x2A59E2, 0x2A6322（与 bset #1 成对）
- `bset #6`/`bset #7`：0x294DD4/0x294DDC, 0x298962/0x29896A, 0x29CA96/0x29CA9E, 0x29FE8A/0x29FE92, 0x2A6DAC/0x2A6DB4, 0x2A722E/0x2A7236（成对）
- `clr.w`：0x28D616, 0x28D722（关卡切换）
- 读取：`btst #0`（0x24552A, 0x249EF0, 0x25298A, 0x252A16 等）、`btst #1`（0x243D42..0x244030）、
  `btst #2`（0x252C16 = bulletSpeed 计算；0x284AB6, 0x28609E, 0x286876, 0x286B9C）、
  `btst #3`（0x2847FE 邻域、0x285CD6..）、`btst #4`（0x259656）、`btst #6`（0x25964C, 0x27EAE8, 0x27EC98, 0x27EE54,
  0x284AD8, 0x285AD4, 0x285BFE, 0x289C60, 0x296A9C..）、`tst.w/tst.b` + `bmi`（测试 bit7=0x80=word 0x8000：0x276702,
  0x27687E, 0x27FE0E, 0x27FED2, 0x281E2E, 0x289126, 0x28AD9C）、`or.w $8130F8,d0` (0x281E64, 0x29EC28)、
  `move.w $8130F8,d3` (0x259EF4，调试读)。
低字节 0x8130F9 的设置者：
- `bset #0`：0x2927A4, 0x297A60, 0x29BCC4, 0x29ED42, 0x2A599C, 0x2A63BA
- `bset #1`：0x285496；`bset #2`：0x28DE16；`bset #3`：0x28DB52；`bset #4`：0x2853DC
- 读取：`btst #0` 多处（0x2844A6..0x287B64）、`btst #1` 0x28540C/0x28DE1E、`btst #2` 0x285400、`btst #3` 0x2853D2。

实测序列（new，fine 每 100 帧；old 见 §8）：
- Stage 0：9800 0x0000→0x0501；10100 →0x1701；12000 →0xD701；12600 →0xCF01；12700 →0xCF19；12900 →0xCF1F；13000 →0x0000（同时 stage 0→1）。
- Stage 1：20600 0→0x0500；21100 →0x0501；21200 →0x1701；24800 →0xD701；25300 →0xCF01；25400 →0xCF19；25500 →0xCF1F；25600 →0（stage 1→2）。
- 位含义（综合静态与序列）：
  - 高字节 bit7（word 0x8000）：主 Boss 阶段（0xD701/0xCF01 时=1；0x0501/0x1701 时=0）。由 bset #6/#7 成对设置中的 `bset #7` 打开；
    所有 `tst.? $8130F8; bmi` 读它。verified（位与阶段对应；设置点静态）。
  - 高字节 bit6（word 0x4000）：与 bit7 同对设置（0x294DD4/DC 等），0xD701/0xCF01 时=1，0x1701 时=0。verified（静态+观测）。
  - 高字节 bit4（word 0x1000）：0xD701 时=1、击破后 0xCF01 时=0（`bclr #4` 0x242960/0x2429D8）。verified。
  - 高字节 bit3（word 0x0800）：击破时置 1（`bset #3` 0x242958/0x2429D0），0xCF01/CF19/CF1F 时=1。verified。
  - 高字节 bit2（word 0x0400）：0x0501/0x1701/0xD701/0xCFxx 全为 1；被 0x252C16（bulletSpeed）测试，为真时 +1 档。
    0x0501 由 bset #0/#2 打出。verified（静态+观测）。
  - 高字节 bit1（word 0x0200）：0x1701 起为 1（bset #1 与 #4 成对 0x2932D6/DE）。verified（静态+观测）。
  - 高字节 bit0（word 0x0100）：0x0501 起为 1（bset #0/#2 成对 0x292794/9C）。verified（静态+观测）。
  - 高字节 bit5（word 0x2000）：扫描中无任何 bset/bclr/btst，实测也未见 → open。
  - 低字节 bit0（word 0x0001）：0x0501/0x1701/0xD701/0xCF01/0xCF19/0xCF1F=1；0x0500 时=0（bset #0 后于高字节）。verified。
  - 低字节 bit1/bit2（0x0002/0x0004）：0xCF1F（12900、25500）时=1（bset #2 0x28DE16，bit1 0x285496 相关）。verified（观测）。
  - 低字节 bit3/bit4（0x0008/0x0010）：0xCF19 起=1（bset #3 0x28DB52、bset #4 0x2853DC）。verified（观测）。
- 阶段脚本示例（Stage 0 Boss 起始例程 0x292794）：`bset #0,#2,$8130F8; bset #0,$8130F9; move.l #$1A0,$81B626;
  lea 0x16(a5),a0; move.l a0,$81B62A; jsr 294AD6/294EEA/294F0A; move.w #1,$81B414; move.w #1,$81B416;
  if loop2: move.w #1,$81B418`（0x2927D2..0x2927F4）——即 Boss 开始会把敌弹槽扩到 110/160 条（0x81B414/416，§5）。
- Boss 击破例程 0x242952：`jsr 28CB60; bset #3,$8130F8; bclr #4,$8130F8; move.w #1,$812972;
  若 P1 机体记录 0x8103E6 非在飞则 bset #5,$8103E6；同理 P2 0x810448`（0x242958..0x2429B0）。
- 0x2429C4 另有一份相同动作（bset #3/bclr #4 在 0x2429D0/D8）。

## 3. gameRank 0x81309E

程序：new 每帧例程 `0x2608D2` 起（old 对应 `0x15FC2C` 附近，old rank 表指针 0x15FBC8，见 §8）：
```
2608D2: movea.l $81315C,a0
2608D8: move.w $813092,d2
2608DE: moveq #0,d1
2608E0: move.b 0(a0,d2.w),d1        ; 难度/关卡基础表
2608E4: move.l $8130C6,d2
2608EA: moveq #8,d3
2608EC: lsr.l d3,d2
2608EE: add.w d2,d1                 ; + framesPlayed>>8
2608F4: move.w $81B63E,d0 / or.w $81B640,d0 ; 任一超频激活?
260900: beq 26091A
260902..: d0=max(0x81B646,0x81B648); lsl.w #4,d0; add.w d0,d1  ; + 16*hyperRank
26091A: tst.w $813098; beq 260944
260924: move.w #$FF,$81309E ; 若两超频字皆0 → 0xF8 (26093A), bra 260984
260944: move.w d1,$81309E
26094A: 若超频未开且 >0xF0 → 0xF0 (260964)；若超频开且 >0xFF → 0xFF (26097C)
```
- 0x81315C ← 难度表指针（`0x2608CA` 在 0x2608A0..0x2608D0 例程中按 `byte 0x80380C`（若 word 0x803926≠0 则用 1）
  选表 0x260886+4*diff）。表（new，program.bin @0x260886 起 4 个 long 指针）：
  - diff 0 → 0x26086E: [16,16,24,32,32]
  - diff 1 → 0x260874: [52,68,84,100,100]  ← 默认 (0x80380C=1，实测 n5000 dump)
  - diff 2 → 0x26087A: [144,168,192,216,240]
  - diff 3 → 0x260880: [255,255,255,255,255]
  0x813160 ← word 表 0x260896+2*diff 的对应项（默认 diff1 → 0，dump 实测 0）。
- 实测（new fine）：3600 52（C6=141→0），4000 54（C6=541→2），4500 56，5000 58（C6=1541→6），
  8000 69（C6=4510→17），9400 75（5910→23），12000 85（8506→33; 52+33=85），13000 103（9047→35; 68+35=103），
  14000 107（10047→39; 68+39=107），25600 166（21143>>8=82; 84+82=166），26000 168，30000 183。
- old vanilla 3600 52 / 4000 54 / 4500 56 / 5000 58，C6 141/541/1041/1541，0x81315C=0x15FBC8（old 表）。
- 说明：旧文档说“每 256 帧 +1”，实为 (0x8130C6 帧计数器 >>8)；C6 在演出/死亡时暂停（见 §1/§5），所以按实际帧数与计数不同步。
- 扰动：见 §5b（A/B/C/D/E 实测全部吻合公式）。

## 4. bulletSpeed 0x812950

程序：new `0x252BD0`（old 对应 `0x15229C` 的写者，old 例程在 0x152xxx；指针引用 A 半 0x15229E）：
```
252BD0: d0=max(0x81B646,0x81B648)     ; 最大超频 rank
252BE4: beq 252C30                     ; 0 → 0
252BEE: d2 = 0x81B63E|0x81B640; bne 252BFA
252BF6: lsr.w #2,d0; beq 252C30        ; 非超频：d0/=4
252BFA: d2=d0-1; add.w d2,d2
252C00: a0=0x252B44 (if loop2 0x813098≠0 → a0=0x252B8A)
252C12: d0=word[a0+d2]
252C16: btst #2,$8130F8; beq 252C30    ; Boss 位
252C20: addq.w #1,d0
252C22: cmpi.w #1,$813092; bls 252C30
252C2E: addq.w #1,d0                   ; stage>1 再 +1
252C30: 若 loop2(0x813098)≠0: bra 252C5C
        （一周目）若 0x80393A≠0 且 0x81309C∉{0,1} → d0+=5
252C5C: （二周目）d0+=1; 若 stage==4 且 0x81309C≠0 → d0+=4
252C74: d1=8 (if loop2 → 0xF); if d0>d1 d0=d1
252C8E: move.w d0,$812950
```
- 速度表（program.bin 字节读出）：
  - 一周目 0x252B44（34 项）：[1,1,1,1,1,2,2,2,2,2,3,3,3,3,3,4,4,4,4,4,5,5,5,5,5,6,6,6,6,6,7,7,7,7]（= 每 5 项 +1，1..8 封顶）
  - 二周目 0x252B8A（34 项）：[1,1,1,1,2,2,2,2,3,3,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13,14,14]
- 实测：默认无超频（hyperRank=0）时全程 0x812950=0（new/old 全部 dump；即使 Boss 0xD701 也是 0），
  因为 d0=max(hyperRank)=0 直接为 0。→ 0 不代表“未算”，是正常值。
- 扰动结果见 §5b（A: bs=4；B: bs=2；C: bit2+stage>1 → 4→6；D: 二周目 5→6；E: clamp/表 3）。

## 5. 流程/计数字段与其它观测

- framesPlayed 0x8130C6（long）：new 3600=141, 4000=541, 4500=1041, 5000=1541, 8000=4510, 12000=8506,
  12200=8694, 12300=8778, 12400=8863, 12500=8954, 12600=8962, 12700=8962, 12800=8962, 12900=8962,
  13000=9047（Boss 击破演出期间 12600..12900 停表），14000=10047, 25600=21143, 30000=?
  old vanilla 3600=141, 4000=541, 4500=1041, 5000=1541（与 new 完全一致）。
  死亡停顿：new vanilla 无 out_of_harm，4000=541→5000=1541（这 1000 帧正常 +1000；死亡 4500/5000 的停顿在 5000 之后），
  说明表中 0x8130C6 也用于 rank、是“实际计时帧”。
- stageScroll? 0x8130CE：new 3600=52, 4000=124, 4500=169, 5000=200, 8000=377, 9000=440, 9400=465, 9700=483,
  9800=504, 9900=544, 10000=594, 10100=644, 10200=694, 11000=836, 11900=836, 12900=836（Boss 期间冻结在 836），
  13000=5（关卡切换清零后重新累计）, 13100=11, 13200=17, 14000=67, 20600=477, 21100=527, 21200=551,
  24800=612, 25500=612（冻结）, 25600=5, 26000=28。
  行为：每关开始被 `0x25FD24` 清零（0x8130CE..0x8130F9 22 words）；正常推进时增长（增速随段变化，非固定/帧），
  Boss 出现后冻结并保持到下一关；stage 0 冻结值 836，stage 1 冻结值 612。语义疑为“关卡卷轴/进度累计值”，未定论。
- stageCycle? 0x8130CA：值 0..15 循环（8000=12, 9000=4, 9400=4, 9700=0, 9800=4, 9900=8, 10000=12, 10100=0,
  10200=4, 11000=2?, 12000=8, 12100=12, 12200=4, 12300=8, 12400=14?, 12500=8, 12600=12, 12700=0,
  13000=10?, 13100=14, 13200=2 …）每 100 帧约 +4（模 16），即约每 25 帧 +1；语义未定（hypothesis/open）。
- 0x813090：new/old 实测游戏内恒为 1（n4000..n5000, fine 全程）；仅见 `290232: cmpi.w #3,$813090; beq 2902B6`
  （==3 时跳过二周目条件判定）；写者未定位 → hypothesis/open。
- 0x813098（loop2Flag）：实测全部 0；被 26091A/260924/26093A、252C04/252C30/252C78、2927E2 读。见 §5 扰动用例。
- 0x81309C：实测全部 0；被 252C44/4E、252C6A 读（bulletSpeed 分支）。语义未定。
- shipsLost 0x812938：写者 `lea $812938,a3` @0x24A04C（P1 失机例程）；`clr.w $812938` @0x25FFE6（新游戏）；
  `move.w $812938,d3` @0x290250（二周目判定 290232）。实测 new vanilla：4000=0, 4500=1, 5000=2（两次失机，与
  0x8130BE 机体数 2→1→0 同步）；old vanilla 同（4000=0, 4500=1, 5000=2）。带 out_of_harm 的长跑全程 0。
- bombsUsed 0x812940：`addq.w #1,$812940` @0x24994A（用炸弹处）；读 @0x290244。实测默认流程全程 0。
- continued 0x81B49A：`addq.w #1,$81B49A` @0x287242；`move.w d0,$81B49A` @0x2870D8（清?）；读 @0x253846、
  @0x2843B6、@0x29024A。实测全程 0。
- beeStages 0x817F82：`clr.w $817F82` @0x27F8E6（新游戏/失机重置）；`addq.w #4,$817F82` @0x27FC0C（十蜂奖）；
  读 @0x27FBEE、@0x29023E。实测全程 0（未刻意吃蜂）。
- 二周目判定（new 0x290232..0x2902C0，反汇编）：
  ```
  290232: cmpi.w #3,$813090; beq 2902B6 (落旗)
  29023E: d0=word 817F82 (beeStages); d1=word 812940 (bombsUsed); d2=word 81B49A (continued); d3=word 812938 (shipsLost)
  ; 若 0x8130BE 为负（P1 非活动? 2P 用 812942/81B49E/81293A），改用 P2 字段
  29028A: tst.w d2; bne 2902B6  ; continued != 0 → 落旗（不满足）
  290290: tst.w d3; beq 29029C ; shipsLost == 0 → 立旗（满足）
  290296: tst.w d1; bne 2902A0 ; 若 bombsUsed != 0 继续判断，否则立旗
  29029C: move.w #1,(a0)        ; a0=0x812948/0x81294A 写 1（满足标记）
  2902A0: cmpi.w #$C,d0; bcc 2902BC ; beeStages>=12 直接（跳过失机/炸弹判定，立旗）
  2902A8: cmpi.w #2,d3; bls 2902BC ; shipsLost<=2 → 立旗
  2902B0: cmpi.w #3,d1; bls 2902BC ; bombsUsed<=3 → 立旗
  2902B6: andi #$FFFE,sr; rts  ; 落旗
  2902BC: ori #$1,sr; rts       ; 立旗
  ```
  即二周目条件（P1）：0x813090≠3 且 continued==0 且（shipsLost==0 或 beeStages>=12 或 shipsLost<=2 或 bombsUsed<=3）。
  注意 290296/29029C 处：若 shipsLost!=0 且 bombsUsed==0 → 写 1 到 a0（0x812948/4A）并继续；该处写的是“条件之一满足”标记，不是最终返回。
  该判定仅在 stage<5 且 Playing 时由 UI/逻辑调用（game.cpp 的 LOOP2 readout 同式）。
- 0x812948（word）：由 29029C 写 1，判定的中间标记（new；old 同址? 待证）。状态 hypothesis。

## 6. 弹幕/敌弹槽与 Boss 关联（发现）
- Stage 0 Boss 脚本 0x2927D2 把 `0x81B414=1, 0x81B416=1`（二周目再加 0x81B418=1）→ 敌弹测试槽数
  70→110→160（二周目 190）。与 header 的 moreBullets 轮转一致，属于 Boss 期弹幕扩容的静态证据。
- 实测：Boss 期（12000..12500）active air enemies=0（0x815E9E=0），ground 槽 9 个 active（0x815EA0=9）；
  Boss 对象不在 0x81459C pool 的 0x8000 标记记录中 → Boss 数据结构未定位（见 open）。

## 7. 方法记录（可复现命令要点）
- 关键地址扫描：用 `program.bin` 搜 4 字节大端字面量，再用 repo/tools/m68k 以“指令末尾对齐字面量末尾”过滤，
  得 A 半/B 半全部指令级引用（结果即 §2 列表；脚本要点见 `<临时目录>/wf/boss`，仅临时）。
- 反汇编：`python3 -I <临时目录>/tools/dis.py <临时目录>/program.bin HEX START COUNT`。
- RAM 读取：`python3 -I <临时目录>/tools/ram.py get FILE 0xADDR ... --width 2`。
- 长跑（new）：`--frames 30000 --cpu interpreter --features free_play,out_of_harm --system 3000:6:4 --system 3100:6:0x10
  --press 3300:6:0x10 --press 3400:6:0x10 --press 3500:6:0x10 --press 3600:29000:0x10 --dump-ram ...`（每 100 帧 dump 见 fine/）。

## 5b（续）. 扰动（poke）实测（new，`--features free_play,out_of_harm`，4200 起 poke，5000/5100 dump）

- A `--poke 4200:0x81B646:0x0040`（hyperRank=64，超频字 0x81B63E=0）：rank=58（=52+6，未加 hyper 项，符合
  “hyper 未开不加”），bulletSpeed=4（=表1[16-1]=表1[15]=4，d0=64>>2=16）。与公式一致。
- B `--poke 4200:0x81B63E:0x0001 --poke 4200:0x81B646:0x000A`：超频字=1、hyperRank=10 → rank=218
  (=52+6+16*10=218)，bulletSpeed=2（=表1[10-1]=表1[9]=2，超频时不 /4）。与公式一致。
- C `--features ...start_stage=2`（stage=2）+ `--poke 4200:0x81B646:0x0040` + `--poke-at 5000:0x8130F8:0x0400`：
  4999/5000 dump：bossOn=0x0，bs=4；5001/5002 dump：bossOn=0x0400，bs=6（=4+1[bit2]+1[stage>1]）。验证
  bulletSpeed 的 `btst #2` 与 `stage>1 +1` 两个分支（0x252C16..0x252C2E）。
- D `--poke 4200:0x813098:0x0001 --poke 4200:0x81B646:0x0040`：loop2=1 → rank=248(0xF8)（26093A 分支），
  bs=6（表2[15]=5 +二周目+1；stage=0 不 +4）。验证 loop2 分支。
- E `--poke 4200:0x81B63E:0x0001 --poke 4200:0x81B646:0x000F`：rank=255（52+6+240=298 → 26097C 截到 0xFF），
  bs=3（表1[14]=3）。验证上限。
- F 炸弹：vanilla（仅 free_play），`--press 4000:8:0x20`：3900 dump bombsUsed=0/bombs=3/stock=3；
  4050 与 4200 dump bombsUsed=1、bombs=2、stock=3；mode=0xA。验证 0x812940 用炸弹 +1（`addq.w #1,$812940` @0x24994A）。

## 8. old（白版）证据

- old vanilla 5000 帧：o3200..o5000 与 new n3200..n5000 的 stage/bossOn/gameRank/bulletSpeed/shipsLost/bombsUsed/
  continued/beeStages/0x813090/0x813098/0x81309C/0x8130C6/0x8130CE/0x813094/0x813096 全部一致（仅 0x803811 0 vs 1）。
- old rank 表指针 0x81315C=0x15FBC8（old 程序），与 new 0x260874 对应；old 3600/4000/4500/5000 rank=52/54/56/58、
  C6=141/541/1041/1541（与 new 同）。
- old start_stage（build-old2 + old cfg，`free_play,out_of_harm,start_stage=N`，5500 dump）：
  N=1 stage=1 x2=2 x4=4 C6=2040 rank=75 base=68；
  N=2 stage=2 x2=4 x4=8 C6=2037 rank=91 base=84；
  N=3 stage=3 x2=6 x4=12 C6=1903 rank=107 base=100；
  N=4 stage=4 x2=8 x4=16 C6=1757 rank=106 base=100；
  0x81315C=0x15FBC8，0x803811=0，bossOn=0，bs=0，CE=127/127/118/109。
  new 同配方：N=1 stage=1 base=68（C6=2040）；N=2 stage=2 base=84（C6=2010）；N=3 stage=3 base=100（C6=1884）；
  N=4 stage=4 base=100（C6=1755），x2/x4=2/4、4/8、6/12、8/16。
  → 两版 rank 基础表 [52,68,84,100,100] 在 5 关全部实测吻合（stage0 base 52 由 §3 默认流程给出）。
- old 长跑（build-old2 + old cfg，`free_play,out_of_harm`，14500 帧，每 100 帧 dump，目录 `<临时目录>/wf/boss/ofine`）：
  阶段序列与位值同 new：9800 0→0x501；10100 →0x1701；12400 →0xd701；12900 →0xcf01；13100 →0xcf19；
  13200 →0x0000 且 stage 0→1（同时 x2=2 x4=4）。
  但相位时刻与 5000 帧版 new 有差异（new：12000 0xd701、12600 0xcf01、12700 0xcf19、12900 0xcf1f、13000 0→1）：
  old 的主 Boss（0xd701）晚约 400 帧、关卡切换 13200 晚于 new 的 13000。old 8000..13200 的 C6 比 new 同帧 +5~+9
  （如 8000: old 4515 vs new 4510；12400 old 8908），CE 在 9800: old 502 vs new 504、12000 两者 836；
  old 14000：stage=1 rank=107（C6=10195>>8=39，68+39=107 ✓）、CE=51、x2=2 x4=4、ver=0、
  0x8130F8=0、bs=0、shipsLost=0。
- old 写者静态：kSetStage old 0x15F07A（同 new 逻辑）；gameRank old 写 0x15FC98（读 0x15FC2C 附近）；bulletSpeed
  old 写 0x15229C；shipsLost old `lea $812938,a3` 0x1496F0 / clr 0x15F354 / 读 0x18ED08；bombsUsed old
  `addq.w #1,$812940` 0x148FEE / 读 0x18ECFC；continued old addq 0x185D80、move 0x185C16；beeStages old
  clr 0x17E998 / addq #4 0x17EC90 / 读 0x17EC72；bossOn 位设置 old 与 new 对应（142C98/142CA0 等 bset #3/bclr #4，
  191188.. 等 bset 位序列）。
- old bombsUsed 行为未单独跑（仅静态 + old vanilla 全程 0）；old 续关未跑。

## 9. open / 未找到（含尝试）

- **Boss HP / 阶段计时 / 弹幕具体字段**：未定位固定 RAM 地址。尝试：
  1) new fine 与 move 两套运行在 12000..12500（bossOn=0xD701）对 0x810000..0x81459C、0x81459C..0x81521C、
     0x81521C..0x817F80、0x81B000..0x81B700 做“逐 100 帧单调下降 word”扫描：只有 ground 槽坐标移动量
     （0x81523E/0x8152DE 每 100 帧约 −1400），无 HP 样值。
  2) move 运行（`--press 3650:90:0x8` 自机 x 0x8103E8 4493→? 值 4473→3072 变化；Shot 持续；score 0x77183@12000→
     0x77633@12200→0x88633@12800；视觉 9800 见 WARNING+大型敌，12100 见爆炸）下同样无下降 HP 字。Boss 被击破时刻
     （12600 0xcf01）与不移动运行相同，说明这些 run 里 Boss 击破由脚本计时/固定流程决定或两 run 都命中了。
  3) 敌池：Boss 期 0x815E9E=0、0x815EA0=9（ground 槽 9 个 active），air 池 100 槽全 0；未见明显 Boss 记录结构。
  4) 静态：Boss 脚本（0x292794 起等 6 组 bset 序列）操作 a5/a6 指向的任务/脚本结构（如 0x11A(a6)、0x16(a5)、
     0x7F(a6) 等偏移），疑似 Boss 状态在动态任务块而非固定地址；未继续追 a6 基址。
  → 结论：本构建下未找到可作为固定地址的 Boss HP/相位计时/弹幕字段（可能确无固定地址）。
- **0x8130CA**：0..15 循环（约 25 帧 +1），语义未定（hypothesis/open）。
- **0x8130CE**：行为已实测（清 0/累计/Boss 期冻结；stage0 836、stage1 612、old 同），语义（卷轴进度 vs 脚本计数）待定。
- **0x813090**：游戏内 1；continue/game-over 运行（vanilla+free_play，死亡 2 次后，mode=0 的 6000 帧）观测 1→0。
  写者未找到；0x290232 以 ==3 判定。
- **0x81309C**：全程 0；写者未定位；仅 static 分支（bulletSpeed/252C44..、252C6A）。
- **0x8130F8 高字节 bit5 (0x2000)** 与低字节 bit5-7 (0x0020..0x0080)：全程序指令扫描无 bset/bclr/btst；实测未见。
- **续关流程**：new vanilla+free_play（`--press 3600:2000:0x10 --press 5700:6:0x10`，4800..7200 每 100 帧 dump）：
  4800 mode=0xA shipWord 0x8130BE=0 shipsLost=2；5200 shipWord=0xFFFF shipsLost=0；5800 mode=0；
  5700 的 Start 未触发续关（continued 仍 0、credits 0、mode 0）；6300 截图显示 CAVE logo/INSERT COIN（回启动/标题流程）。
  未捕获到 continue 倒计时界面；0x81B49A 的 addq（0x287242）条件未实跑。→ open。
- **二周目实际进入**：未实跑（仅 loop2Flag poke 验证 rank=0xF8、bs 表2+1 分支；关卡循环/二周目未观测）。→ open。
- **0x81B63E / 0x81B640**：被 rank（2608F4）和 bulletSpeed（252BEE）当“超频激活”布尔读（两字 or）；poke 0x81B63E=1
  即进入超频分支（§5b B/E）。语义疑为 P1/P2 超频开启标志/相关字；与 header 的 hyperOn 0x81B659 字节关系未查。→ hypothesis。
- **0x812948/0x81294A**：0x29029C `move.w #1,(a0)` 写二周目判定中间标记（a0 指向 0x812948 或 P2 0x81294A），
  实测未观察到写 1 场景。→ hypothesis/open。
- 部分小字表（0x813160 选表除默认 0 外未逐档跑；其他难度档位 0/2/3 未实跑，仅从 program.bin 读出表值）。
