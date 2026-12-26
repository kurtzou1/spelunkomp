# gap3_player_2p — 自机火力/判定框/船选择与 P2 镜像运行时验证

本笔记补齐 `player.md:50-64, 92, 130, 152-154` 与 `tables.md:50, 83, 177-179` 的缺口。
所有命令在工作区根执行；`$T` = 工作区内 `.tmp/s/4c70ce2f`（笔记中写 `<临时目录>`）；
ROM 目录写 `<ROM目录>`；本组临时产物（dump/脚本/反汇编）在 `<临时目录>/wf/gap3_player_2p/`。

- new = 黑版：`$T/build/spelunk-headless`（或 vanilla 旧二进制亦可，见下）+ `$T/repo/games/ddpdojblk/game.cfg`，`0x803811=1`。
- old = 白版：`$T/build-old2/spelunk-headless`（带特性时必须）+ `$T/cfg/ddpdojblk-old.cfg`，`0x803811=0`。
- 1P recipe（SHARED §2.1/§2.3）：`--system 3000:6:4 --system 3100:6:0x10 --press 3300:6:0x10 --press 3400:6:0x10 --press 3500:6:0x10 --press 3600:1200:0x10`。
- 2P recipe（SHARED §2.3b）：`--system 3000:6:0x4 --system 3100:6:0x10 --system 3150:6:0x8 --system 3200:6:0x20 --press 3300:6:0x10 --press 3400:6:0x10 --press 3500:6:0x10 --press 3300:6:0x8:2 --press 3400:6:0x10:2 --press 3500:6:0x10:2 --press 3600:1200:0x10 --press 3600:1200:0x10:2`。
- 工具：`python3 -I $T/tools/ram.py get/diff`、`dis.py $T/program.bin START COUNT`（地址=文件偏移；old 代码在 A 半 0x10xxxx，new 在 B 半 0x24xxxx）、`refs.py`（本组自写：`<临时目录>/wf/gap3_player_2p/refs.py`，列某地址全部长字面量引用及覆盖指令）、`finddisp.py`、`scanlea.py`、边界探针 `probe2.py`。
- 实证方法学（两条，后续所有帧号都按此解读）：
  1. **`--poke-at F` 在该帧 CPU 执行之后写入 RAM**：`--poke-at 4001:0x817F8C+6*0x40+2:0x1179:2` 后 dump 4001，槽 6 的 x 恰为 0x1179、word0=0x8000、`0x80FA7E` 仍 0（见 `pn_x0x1179_0x14C0.bin`）；dump 4002 才看到子弹被更新（x−0xCE，y−0x37）并做命中判定。故边界实验统一：**4001 帧 poke，4002 帧 dump**。
  2. **帧奇偶门控 0x80390C**：new/old 完全相同：3999=1、4000=0、4001=1、4010=0（`o_np3999/4000/4001/4010`、`n_np3999/4000/4001/4010` 的 `0x80390C` word）。分派：new `28B6B0 tst.w $80390C; bne 28B706` → `28B706 tst.w $813098; beq 28B728` → `28B728 jmp 244D40`（只走子弹测试 2459D0）；偶帧 `28B6B8 jmp 244D62`（完整包装）。old `18A1EC tst.w $80390C; bne 18A242` → `18A242 tst.w $813098; beq 18A254(rts)` → `18A24C jmp 144432`；偶帧 `18A1F4 jmp 144454`。所有本组 Stage 1 dump 的 `0x813098=0`（new4000/hyp2p_4450/ohyp2p_4450）。**推论（已复现）：奇数帧 old 完全跳过命中测试（18A254 rts），new 仍做子弹测试（244D40→2459D0）**。这解释了早期 odd 帧探针（`po_center`/`pn_x*`，dump 4001）全部 miss 的现象。

---

## 1. 自机火力 / 射击（player.md:50-64, 92 的缺口）

### 1.1 ship+0x30（0x810416 / 0x810478）：不是火力，是每帧的卷轴推回修正量

| 名称 | old | new | 宽 | 编码 | 语义 | 状态 | 证据 |
| --- | --- | --- | --- | --- | --- | --- | --- |
| ship+0x30（P1） | 0x810416（同 new） | 0x810416（=ship1 0x8103E6+0x30） | word | 64 分 px，signed | 自机被屏幕卷轴推回时的水平修正量（每帧先清 0，见下写者），射击/激光生成时用于 x 定位；**不是火力等级** | verified（地址/读写点）；语义 hypothesis | 见下读/写点 + poke 对照 |
| ship+0x30（P2） | 0x810478（同 new） | 0x810478（=ship2 0x810448+0x30） | word | 同上 | P2 镜像 | verified（地址） | `refs.py`：0x810416/0x810478 成对出现于全部读点（+0x1E/+2 偏移） |

**读点（全部长字面量引用，`python3 -I $T/wf/gap3_player_2p/refs.py $T/program.bin 810416` 及 810478）**：

- new：`24CB5A move.w $810416,d4`（激光；`24CB60 tst.w d7; bne 24CB82` 选 P1/P2，`24CB7C move.w $810478,d4`；`24CB82 addi.w #$300,d4`；`24CC3A sub.w d4,-0x4(a1)` 从激光记录 x 里减去 d4）、`24CDE0`（同结构的另一路）、`2547B2 move.w $810416,d0; move.w $8103EA,d1; ...; addi.w #$800,d0; add.w 0x2(a6),d0; cmpi.w #$7800,d0`（射击生成：加到弹 x 上）、`2547E6, 254B68, 254B9E, 254BD4`（同一族 4 处）。
- old：`14C20E, 14C494`（激光：`14C236 addi.w #$300,d4`；`14C230/14C4B6 move.w $810478,d4`）、`153D6E, 153DA2, 154124, 15415A, 154190`（射击：`154124 move.w $810416,d0; move.w $8103EA,d1; ...; 15413E addi.w #$800,d0; 154142 add.w d0,0x2(a6)`，与 new 2547B2 同构）。
- 结论：old/new 读点一一对应、用法相同（`d4 = 0x810416 + 0x300` 用减法进激光 x；`d0 = 0x810416 + 0x800` 加进弹/射击 x）。**不是 power、也不决定弹数**。

**写点（之前 xref 长字面量找不到；用 `finddisp.py $T/program.bin 30` 按 `0x30(aN)` 找到）**：

- new（自机更新例程，a6=ship1/ship2 记录；同段 2496EE 起还有 `tst.b 0x1(a6)` 等，另有 0x3E(a6) safeFrames 计数的 249536，故确认 a6 为 ship 基址）：
  - `24958A moveq #0,d0; 2d400030 move.l d0,0x30(a6)` — **每帧先清 0（连 +0x32 一起清）**
  - `2495D0 move.w d2,0x30(a6)`、`2495D4 move.w d3,0x32(a6)`（初始化）
  - `249678 sub.w d2,0x30(a6)`（d2>0x6500 的左向裁切）、`249694 sub.w d2,0x30(a6)`（d2<0x800 的右向裁切）
  - `2496CA subi.w #$48,0x30(a6)`（`tst.w $812954` 非 0 时）
  - `2496E0 add.w d0,0x30(a6)`（`d2<0x800` 时 `d0 = 0x800 − d2`）
- old：`148C3E move.l d0,0x30(a6)`、`148C84 move.w d2,0x30(a6)`、`148D2C sub.w d2,0x30(a6)`、`148D48 sub.w d2,0x30(a6)`、`148D7E subi.w #$48,0x30(a6)`、`148D94 add.w d0,0x30(a6)` — 与 new 六处一一对应（offset 0x30 的写法、常数 0x48 都相同）。
- 语义解释（hypothesis，强代码证据）：+0x30/+0x32 是"本帧自机位置被卷轴/边界推回的位移量"，先清零再由 `sub.w d2,0x30(a6)`/`add.w d0,0x30(a6)` 累计；射击/激光生成把它加回 x（弹）或减去（激光），以免自机被推回时弹/光束与机头错位。
- **poke 实测（负结果）**：`--poke 3980:0x810416:0x0100:2` → dump 3985/4001/4002 的 0x810416 均为 0x0000（`pw_c3985/c4001/c4002`，激光 x 0x811EF4 仍 0x1979），因为 24958A 每帧先清 0。对照 `--poke 3980:0x810420:0x1234:2` 在 3985 读到 0x1134（证明 poke 生效但被游戏改写，`pw_d3985`）。因此"改 0x810416 → 光束 x 平移"的直接因果无法用 poke 观测（读点代码本身已明确减法/加法）→ 数值因果 open，读写点 verified。
- 全部实跑中 0x810416=0（new4000、old4000、two_new5000、hyp2p_4450~4900、ohyp2p_4450~4900）→ 它平时不是火力值。

### 1.2 shots+0x18（kShotPower）与敌 HP 0x81459C+0x18（静态 verified）

| 名称 | old | new | 宽 | 编码 | 语义 | 状态 | 证据 |
| --- | --- | --- | --- | --- | --- | --- | --- |
| shot+0x18 | 同 new（代码结构相同） | shots1 0x810572 / shots2 0x810C32 +0x18（0x30 步长） | word | signed | **伤害/穿透值**：命中时 `d5 = shot+0x18`，再 `sub.w d5,0x16(a5)` 扣敌 +0x18 HP；同时 `shot+0x18 -= 敌HP`（穿透后剩余） | verified（代码） | 见下 2450F0 段反汇编 |
| 敌 HP +0x18 | 同 new | enemies 0x81459C+0x18（a5=enemy+2，故指令写 `0x16(a5)`） | word | signed | 敌机 HP；被 shot+0x18 扣减；`bmi` 即死 | verified（代码） | 24515A/245170 |
| 0x81308C | 同 new | 0x81308C | word | 0/1 | 伤害折减开关：非 0 → 用满 d5；为 0 → 用 d5 的 3/4（`lsr.w #2`）；值来自 25FD94 例程（见下） | verified（值/代码）；语义 open | new4000=1/old4000=1；hyp2p_4450=0/ohyp2p_4450=0 |

**new 2450F0–245190（射击→敌机伤害循环；`dis.py $T/program.bin 2450F0 25` 与 `245120 45`）**：
```
2450F4 movea.l a0,a6 ; a6 = 射击记录（步长 0x2E + 已消费 2 字节 = 0x30）
2450F6 move.w #$23,d6             ; 36 个 shot 槽
245108 move.w (a6)+,d5; bpl 2450FC ; 槽 word0 bit15 必须置位（活着）
24510C move.w (a6)+,d4; add.w d7,d4; add.w 0xC(a6),d4 ; x+right (+0x10)
245114 cmp.w d1,d4; bcs skip ; 245118 sub.w 0xE(a6),d4 ; -left(+0x12)
245120 move.w (a6),d4; add.w d7,d4; add.w 0x10(a6),d4 ; y+down(+0x14)
24512C/130 sub.w 0x12(a6),d4      ; -up(+0x16)
245138 moveq #$30,d4; and.b -0x4(a6),d4; bne skip ; shot byte0 & 0x30 == 0
245140 tst.w 0x14(a6); bmi skip   ; shot+0x18 必须非负（= game.cpp kShotPower bit15 规则）
245146 move.w $80FA72,d4; or.w d4,-0x2(a5)   ; a5=enemy+2 → 敌 word0 |= 命中掩码
245150 bset #7,-0x3(a6)           ; shot+1 bit7
245156 move.w 0x14(a6),d5         ; d5 = shot+0x18 = 火力
24515A move.w 0x16(a5),d4         ; d4 = enemy+0x18 = 敌 HP（0x81459C+0x18）
24515E sub.w d4,0x14(a6)          ; shot+0x18 -= 敌HP（穿透剩余）
245162 tst.w $81308C; bne 245170
24516A move.w d5,d4; lsr.w #2,d4; sub.w d4,d5  ; d5 = 3/4 火力
245170 sub.w d5,0x16(a5)          ; enemy+0x18 -= d5
245174 bmi 24517E ; 245176 lea 0x2C(a6),a6; dbra d6,245108
245180 lea 0x1E(a5),a5; dbra d6,2450B4      ; a5=enemy+2，步长 0x1E → 0x20
```
**old 1446C0–144758（同构，已核对）**：`1446C0/1447E8 move.w #$23,d6`；`144724 move.w 0x14(a6),d5`；`144728 tst.w $81308C; bne 144736`；`144730-734 d4=d5>>2; d5-=d4`；`14473C move.w 0x16(a5),d4`；`144740 sub.w d4,0x14(a6)`；`14474A cmpi.w #$6F00,(a5)`；`144750 sub.w d5,0x16(a5)`。

- 结论：**shots+0x18 就是伤害/穿透值**（不是待定）：与敌 +0x18 HP 直接相减；game.cpp 的 `Word(at+kShotPower)&0x8000` 跳过规则与 245140 一致；玩家受击/敌弹判定另在 244EE0 一侧（245030 段有 `tst.w $81308C`）。
- 运行时"吃火力道具后 shots+0x18 分布变化"与"敌 HP 逐步扣减"的逐帧实录 **未做**（本组运行中未找到可触发 power 道具的输入路径；全 dump 中 0x810416 恒 0）→ 运行时给 **open**；上表是静态 verified。
- 0x81308C 写者：new `25FD94-25FDFE`（kSetStage 一族）：`clr.w $81308C`；测两 long `0x813112`(=0x8130FA+0x18) 与 `0x813136`(=0x81311E+0x18) 是否非 0，各 `addq.w #1`，再 `subq.w #1`；结果为 0 则置 1、否则清 0；`move.w $81308C,$81308E`。old 对应 `15F100-15F16A`。实测值：new4000/old4000：0x813112=9、0x813136=0 → 0x81308C=1；hyp2p_4450/ohyp2p_4450：0x813112=8/0xA、0x813136=9 → 0x81308C=0。语义（两个 long 是什么，疑与 loop/玩家状态相关）open。

---

## 2. 判定框（player.md:152-154 的缺口）

### 2.1 运行时边界实验（new/old 1P，ship.x=0x1179，ship.y=0x14C0）

方法：1P recipe，`--press 3600:420:0x10`（激光按住）；4001 帧用 `--poke-at` 把敌弹池槽 6（`0x817F8C+6*0x40=0x81810C`）word0=0x8000、+2=x、+4=y，+0x06..+0x3E 从基线模板槽复制（`probe2.py`）；4002 帧 dump，读槽 6 word0（bit 0x10 即命中）、`0x80FA7E`、ship1 word（0x8103E6）。原命令要点：
```
python3 -I $T/wf/gap3_player_2p/probe2.py <cfg> <bin> 4001 6 0x1146 0x14C0 4002 <out> <tmpl.bin> 6
```
（`probe2.py` 内部为 `--poke-at 4001:0x81810C:0x8000:2` 等，然后 `--dump-ram 4002:<out>.bin`。）

**NEW（新黑版，P1 默认 ship 0；判定框值 right 0x80 / left 0x100 / down 0x80 / up 0x80，x=0x1179）**：

| poke x | 4002 槽6 x（=x−0xCE） | 槽6 word0 | 0x80FA7E | 结果 | 文件 |
| --- | --- | --- | --- | --- | --- |
| 0x1146 | 0x1078 | 0x8000 | 0 | miss | `pnE_0x1146.bin` |
| 0x1147 | 0x1079 | 0x9000 | 1 | **hit** | `pnE_0x1147.bin` |
| 0x1247 | 0x1179 | 0x9000 | 1 | hit | `pnE_c.bin` |
| 0x12C7 | 0x11F9 | 0x9000 | 1 | **hit** | `pnE_0x12C7.bin` |
| 0x12C8 | 0x11FA | 0x8000 | 0 | miss | `pnE_0x12C8.bin` |

→ new 命中 x 区间 = [ship.x − 0x100, ship.x + 0x80]（闭区间）= [0x1079, 0x11F9]（与 right=0x80/left=0x100 完全吻合）。`pnB_*` 同结果复现一次。

**OLD（旧白版，P1 默认 ship 0；判定框值 right 0x100 / left 0xC0 / down 0xC0 / up 0xC0，x=0x1179）**：

| poke x | 4002 槽6 x（=x−0xCE） | 槽6 word0 | 0x80FA7E | 结果 | 文件 |
| --- | --- | --- | --- | --- | --- |
| 0x1186 | 0x10B8 | 0x8000 | 0 | miss | `poE_0x1186.bin` |
| 0x1187 | 0x10B9 | 0x9000 | 1 | **hit** | `poE_0x1187.bin` |
| 0x1347 | 0x1279 | 0x9000 | 1 | **hit** | `poE_0x1347.bin` |
| 0x1348 | 0x127A | 0x8000 | 0 | miss | `poE_0x1348.bin` |
| poE_c | 0x1179 | 0x9000 | 1 | hit | `poE_c.bin` |

→ old 命中 x 区间 = [ship.x − 0xC0, ship.x + 0x100] = [0x10B9, 0x1279]（与 right=0x100/left=0xC0 完全吻合）。

结论（**verified**）：old/new 的 ship+0x10..+0x17 数值差 **就是命中框差**（不是显示或无关字段）：
| | old | new |
| --- | --- | --- |
| P1(ship0) 判定框右/左/下/上（+0x10/+0x12/+0x14/+0x16） | 0x100/0xC0/0xC0/0xC0 | 0x80/0x100/0x80/0x80 |
| P1(ship2=alt) | （old 未测 alt） | 0x100/0x80/0x80/0x80 |
| P2(ship2)（two_new4000/two_old4000 等） | 0xC0/0x100/0xC0/0xC0 | 0x100/0x80/0x80/0x80 |
（数值重读自 new4000/old4000/alt4000；P2 的数值见 `hyp2p_4450`：0x810458=0x100、0x81045A=0x80、0x81045C=0x80、0x81045E=0x80（new）；`ohyp2p_4510`：0xC0/0x100/0xC0/0xC0（old）。）

**命中标记（verified）**：命中时槽 6 word0 0x8000→0x9000（byte0 bit 0x10），`0x80FA7E` word=1，ship1 word（0x8103E6）0x8000→0x9000；未命中为 0x8000 / 0 / 0x8000。另有 y 未探边界：`pn_y14f7_x*` 四个 dump 的 4002/4003 槽 6 最终 y=0x14C0（=中心，poke 0x14F7−0x37），实际只是另一组 x 探针（x=0x112B 命中、0xFAB 未命中）→ **y 方向边界未实测（open）**。

### 2.2 判定代码（old/new 均已反汇编核对）

- new 命中包装 `244D62`：`move.w d0,$80FA72; move.w d1,$81B6E6; move.w d2,$81B6E8; move.w #$2800,d7; tst.w (a4); bpl 244EE0; clr.w $80FA7E; jsr 2459D0; tst.w $80FA7E; bne 244EE0`。
- new 子弹测试 `2459D0`（old `1450AE`，指令序列相同）：`d0=x+0x10(a4); d1=x−0x12(a4); d2=y+0x14(a4); d3=y−0x16(a4); a6=0x817F8E; d6=6/10/15/18/20`（由 `0x81B414/16/18/1A` 轮转 → 70/110/160/190/210 条）；每槽：`cmp d4,d0 bcs skip; cmp d1,d4 bcs skip; cmp d3,d4 bcs skip; cmp d4,d2 bcs skip; moveq #$51,d4; and.b -4(a6),d4; bne skip; moveq #$10,d4; or.b d4,-4(a6); or.b d4,(a4); move.w #$1,$80FA7E`。→ 判定用 `x+0x10`(右) 与 `x−0x12`(左)、`y+0x14`(下) 与 `y−0x16`(上)，与 2.1 的闭区间观察一致。
- old 包装 `144454`：`clr.w $80FA7E`（144470）`jsr 1450AE`（144476）。old 144432 为奇帧另一路（`tst.w $813098` 后进）。
- **old/new 代码地址不是统一差 0x100000**：wrapper old 144454 vs new 244D62；bullet test old 1450AE vs new 2459D0；射击/伤害 old 1446C0 vs new 2450F0；ship spawn old 1488A0 vs new 2491C0；ship 更新 old 148C3E vs new 24958A（差约 0x10094C）。引用 old 地址时须按模式定位，不能直接 −0x100000。

### 2.3 判定框数值的加载表

- 未找到：在 `program.bin` 中对连续 big-endian 模式（0x0080/0x0100/0x0080/0x0080、0x0100/0x00C0/0x00C0/0x00C0、0x0100/0x0080/0x0080/0x0080 等）搜索均 0 命中；`finddisp.py` 查 +0x10..+0x17 的写入只找到 ship 模板拷贝 `2492E0 lea $24915E(pc),a0`（模板 0x24915E 的 +0x10=0x0000、+0x12=0x0000、+0x14=0x0080、+0x16=0x0080，且只在 `tst.b 0x6(a5)==0` 时拷贝 0x31 word，new；old 同结构约 0x1488xx）→ +0x10/+0x12 是模板之后按 (版本, 玩家, 船型) 另行赋值。**写入 0x8103F6/0x8103F8 的指令未定位 → open**（尝试：字面量 xref、finddisp 0x10/0x12 写、模板追踪、连续模式搜索）。

---

## 3. 选机全局变量与 0x8103F2（player.md:92 缺口）

### 3.1 选机变量（verified，含 old 对照）

| 名称 | old | new | 宽 | 编码 | 语义 | 状态 | 证据 |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 选机原始值 P1 船 | 同 new | 0x813084 | word | {0,2} | P1 船型：0=ship0（默认）、2=ship2（另一机）。本 ROM 只有 2 种（Left/Right 都到 2，再右转回 0） | verified | 见下表 dumps |
| 选机原始值 P2 船 | 同 new | 0x813086 | word | {0,2} / 0xFF | P2 船型（1P 未加入时 0x00FF=255） | verified | 1P new4000=0x00FF；2P hyp2p_4450=0x0002 |
| 选机原始值 P1 射击类型 | 同 new | 0x813088 | word | {2,4,6} | P1 shot type（2=默认、4、6 循环） | verified | new4000=2；selR1c=4；selR3=6 |
| 选机原始值 P2 射击类型 | 同 new | 0x81308A | word | {2,4,6} / 0xFF | P2 shot type | verified | 1P new4000=0x00FF；2P hyp2p_4450=0x0006 |
| 选择索引 P1（2 字节） | 同 new | 0x813008（船 idx）/ 0x813009（shot idx） | 2×byte | 0/1 与 0/1/2 | 菜单光标：`raw = shipTbl[idx]`、`shotTbl[idx]` | verified（值） | 见下表 |
| 选择索引 P2 | 同 new | 0x813018 / 0x813019 | 2×byte | 同上 | P2 光标 | verified | 2P hyp2p_4450：0x813018 word=0x0102 → (01,02) |
| 表 ship | 同 new（同内容） | 25D986 | 2×word | {0,2} | `00 00 00 02` → raw ship[2] = {0,2} | verified | program.bin 25D986 字节 |
| 表 shot | 同 new | 25D98A | 3×word | {2,4,6} | `00 02 00 04 00 06` → raw shot[3] = {2,4,6} | verified | program.bin 25D98A 字节 |

选机 dumps 表（全为 4000 帧，1P，通过选机菜单按键序列得到 `sel*` 文件；`new4000`=默认、`alt4000`= 一次 Right）：

| 文件 | 0x813008 word（字节） | 0x813084 | 0x813088 | 0x8103F2 (ship+0x0C) | 框 +0x10/+0x12/+0x14/+0x16 |
| --- | --- | --- | --- | --- | --- |
| new4000（默认） | 0x0000 (00,00) | 0 | 2 | 0x1520 | 0x0080/0x0100/0x0080/0x0080 |
| alt4000（Right×1） | 0x0100 (01,00) | 2 | 2 | 0x1BC4 | 0x0100/0x0080/0x0080/0x0080 |
| selL（Left） | 0x0100 (01,00) | 2 | 2 | 0x1BC4 | 同 alt |
| selR1c | 0x0001 (00,01) | 0 | 4 | 0x1520 | — |
| selR2 / selR2c | 0x0000 (00,00) | 0 | 2 | 0x1520 | — |
| selR2b | 0x0101 (01,01) | 2 | 4 | 0x1BC4 | — |
| selR3 | 0x0102 (01,02) | 2 | 6 | 0x1BC4 | — |
| old4000（默认） | 0x0000 | 0 | 2 | 0x1520 | 0x0100/0x00C0/0x00C0/0x00C0 |
| hyp2p_4450 / ohyp2p_4450（2P） | P1 0x0000；P2 0x0102 (01,02) | 0 / 2 | 2 / 6 | P1 0x1520 / P2 0x1BC4 | 见 §2.1 |

- **3 种船型不存在**：Left/Right 都只在 ship {0,2} 间切，且 default 为 0、Right/Left 到 2，再 Right 回 0（selR2=0、selR2b=2 取决于哪次确认/再按；shot 类型独立循环 2→4→6→2）。`0x813084` 只有 0 和 2 两个值 → "第三船型" negative（verified negative）。
- 写者（长字面量 refs，`refs.py` 813084/813086/81308A 全量）：new 0x813084：`2600FA, 260722, 26081E`；0x813086：`2600E4`（默认写 0xFF）、`26072E, 26082E`；0x813088：`260100, 260728, 260824`；0x81308A：`2600EA, 260734, 260834`。old：0x813084：`15F468, 15FA76, 15FB72`；0x813086：`15F452, 15FA82, 15FB82`；0x813088：`15FA7A`；0x81308A：`15F458, 15FA86`（`15FA78-15FA8C` 反汇编：`move.w d4,(a0); move.w d1,$813088; move.w d2,$813086; move.w d3,$81308A; move.w d4,$813080`）。默认值代码 25D9E8 附近：未选（0xFF）时 P1 用 (0,0)、P2 用 (1,2)；写 0x813008/9（P1）与 0x813018/9（P2）（据反汇编，数值已由 dumps 验证：2P 中 P2 = (01,02)）。
- 高分表 A2/A3 映射（tables.md 提及的 0x813084/86 与 0x813088/8A）：`system.md` 的 A2（船）地址即 0x813084/86（值 0/2）；A3（shot）即 0x813088/8A（值 2/4/6）。**1P 时 P2 两项为 0x00FF**（高分表 P2 栏在 1P 未使用时为 0xFFFF/0x00FF 类填充值）；**是否由高分表写入/读取未做独立复验 → 该"写入方向"仍 open**。

### 3.2 ship+0x0C = 0x8103F2（P1）/ 0x810454（P2）

| 名称 | old | new | 宽 | 编码 | 语义 | 状态 | 证据 |
| --- | --- | --- | --- | --- | --- | --- | --- |
| ship+0x0C | 0x8103F2（P2 0x810454） | 同 old | word | ID/偏移 | 与 0x813084（船型）一一对应：ship 0 → 0x1520；ship 2 → 0x1BC4（old/new 相同，P2 同值） | verified（值/相关）；语义、写者 open | alt4000=0x1BC4、new4000=0x1520、hyp2p_4450 P1 0x1520 / P2 0x1BC4、ohyp2p 同；写者未定位 |

- 0x1520 / 0x1BC4 在程序中出现在按 0x64 递增的偏移表里：new `25CF90`：`0000 1390 0000 13F4 0000 1458 0000 14BC 0000 1520 ... 0000 1BC4`（long 表）；new `255350`：`132C 0000 1390 0000 ... 1520 ... 1BC4 ...`；old `15C300` 同布局；另有配对表 new `25E4B0` = `... 0000 1520 0000 1BC4 0025 576E 0025 583A`（old `15D800` 对应 `... 0000 1520 0000 1BC4 0015 4D2A 0015 4DF6`）。推测 0x1520/0x1BC4 是 0x64 步长的数据块偏移（疑弹幕/激光脚本或机体参数表），未定 → open。
- **写者未找到**：`refs.py` 0x8103F2 无长字面量写；ship spawn 段（new 2491C0-2493EC / old 1488A0-148A60）只有 `2491FC move.w $813084,0x58(a6); 249204 move.w $813088,0x5A(a6)`（P2：`249284/24928C` 用 0x813086/0x81308A；old `14895C/148964`）；模板 0x24915E 的 +0x0C=0；`finddisp 0xc` 的写点里没有以 ship 基址的（24932A `move.w d0,0xC(a3)` 的 a3 是另一状态结构，非 ship）。→ open。

---

## 4. 2P Hyper 运行时（player.md:130 "P2 镜像 hypothesis" → verified）

2P recipe + `--poke-at 4400:0x81B65E:0x1:2 --poke-at 4400:0x81B644:0x95F:2`（P2 库存 word、P2 计时 word），`--press 4500:6:0x20:2`（P2 Bomb）。dump：`hyp2p_4450/4510/4550/4700/4900`（new）、`ohyp2p_*`（old，old cfg + 旧二进制）。

读法提醒：0x81B65E word = 0x0001 → 低字节 0x81B65F=1；0x81B656 word = 0x0001 → 低字节 0x81B657=1；0x81B65A word = 0x0001 → 低字节 0x81B65B=1。**不要把 "0x81B65E/65A/656 的 word=1" 误记成高字节**（本组初测曾误读，已按字节核对）。

| 名称（P2 镜像；P1 = P2−2） | old | new | 宽 | 编码 | new 4450→4510→4550→4700→4900 | old 4450→4510→4550→4700→4900 | 状态 |
| --- | --- | --- | --- | --- | --- | --- | --- |
| P2 active | 0x81B640 | 0x81B640 | word | 0/1 | 0→1→1→1→1 | 0→1→1→1→1 | verified |
| P2 timer（hyperLeft） | 0x81B644 | 0x81B644 | word | 从 0x95F 每帧 −2 | 0x95F(poke)→0x951→0x915→0x7F7→0x667 | 0x95F→0x94F→0x913→0x7F7→0x667 | verified |
| P2 rank（hyperRank） | 0x81B648 | 0x81B648 | word | 数 | 0→1→1→1→1 | 0→1→1→1→1 | verified |
| P2 hyperGauge | 0x81B64C | 0x81B64C | word | 满 0x95F | 0x93→0xB2→0xB6→0x100→0x134 | 0x29E→0x29E→0x2C3→0x2F7→0x309 | verified |
| P2 hyperLevel（word 0x81B656 / 低字节 0x81B657） | 0x81B656 | 0x81B656 | word | 数 | 0→1→1→1→1 | 0→1→1→1→1 | verified |
| P2 hyperOn（word 0x81B65A / 低字节 0x81B65B） | 0x81B65A | 0x81B65A | word | 0/1 | 0→1→1→1→1 | 0→1→1→1→1 | verified |
| P2 hyperStock（word 0x81B65E / 低字节 0x81B65F） | 0x81B65E | 0x81B65E | word | 0..5 | 1(poke)→0→0→0→0 | 1→0→0→0→0 | verified |
| P2 misc（P1 0x81B64E/4F 镜像） | 0x81B650/51 | 0x81B650/51 | byte | — | 均 0 | 均 0 | verified（值） |
| P1 对应字段 | 同 new | 0x81B63E/42/46/4A/54/58/5C | word | — | active 0x63E=0 全程、timer 0x642=0、rank 0x646=0、level 0x654=0、on 0x658=0、stock 0x65C=0；gauge 0x64A：0x20→0x2C→0x2C→0x29C→0x2B0 | 0x63E/42/46/54/58/5C 全 0；0x64A：0x28A→0x28C→0x294→0x2C4→0x52E | verified（P1 未被 P2 hyper 改动） |
| gameRank 0x81309E | 同 new | 0x81309E | word | 数 | 0x37→0x47→0x47→0x48→0x49 | 0x37→0x47→0x47→0x48→0x49 | verified（P2 hyper 拉高） |
| bulletSpeed 0x812950 | 同 new | 0x812950 | word | 数 | 0→1→1→1→1 | 0→1→1→1→1 | verified（P2 hyper 拉高） |
| ship2 word 0x810448 | 同 new | 0x810448 | word | 0x8000/0x8001 | 0x8000→0x8001→0x8001→0x8001→0x8001 | 0x0500（当时 P2 非飞行态，old 轨迹不同）→0x8001→… | verified（new；old 4450 为 0x0500） |
| P2 bombs 0x81046C/46D | 同 new | 0x81046C/46D | 2×byte | 数 | 01/01 全程不变（hyper 不消耗 bomb） | 4450 为 01/01 → 4510 起 02/02 | verified（new 不变；old 变化见注） |

- 结论：**P2 hyper 镜像在 new 与 old 实跑都完全成立**：按 P2 Bomb 后 0x81B640=1、0x81B648=1、0x81B656 word=1（byte 0x81B657）、0x81B65A word=1（byte 0x81B65B）、0x81B65C/65E 的库存 1→0、0x81B644 从 0x95F 每帧 −2、0x81B64C 继续涨，并把 gameRank 0x81309E 由 0x37 抬到 0x47（+16=hyperRank 1×16，同 player.md 1P 公式）、bulletSpeed 0x812950 0→1；P1 全部 hyper 字段不受影响。4500→4510 的计时差（new 0x95F−0x951=0xE=7 帧×2；old 0x95F−0x94F=0x10=8 帧×2）说明 old 激活时点晚 1 帧（轨迹差异）。
- 注（old 差异）：old 2P 在后段与 new 轨迹不同（4700/4900 双方分数、连锁值均不同；4450 时 ship2=0x0500 表示 P2 当时尚未/重新上机；old 4510 起 P2 bombs 0x81046C=0x0202 而 new 恒 01/01，old P1 bombs 0x81040A 也有 0404/0505 变化）。这些是玩法/受击节奏差异，不影响镜像字段的验证（每个字段 old 都逐帧读到 1/0x95F 等一致值）。
- player.md:130 原列为 hypothesis，现可升为 **verified（new+old 实跑）**；player.md:130 列的地址 `0x81B650/0x81B656(level)、0x81B65A(on)、0x81B65E(stock)` 全部正确，其中 level/on/stock 的有效字节是 **word 的低字节** 0x81B657 / 0x81B65B / 0x81B65F（word 0x81B656/65A/65E），与 P1（0x81B654→byte 0x81B655、0x81B658→byte 0x81B659、0x81B65C→byte 0x81B65D）同规则。

---

## 5. P2 初始 Bomb 01/01 的原因 与 P2 连锁块对称命名（tables.md:50, 83, 177-179）

### 5.1 P2 初始炸弹 01/01 = 表按 shot type 取 (bombs, stock)（verified）

- 新（船初始化/上机例程，a6=ship 记录；old 同构）：
  - new `2491FC move.w $813084,0x58(a6)`（P1 ship 记录+0x58=0x8103E6+0x58=0x81043E? 实际=0x81043E 附近；P2 在 `249284/24928C` 写 0x58/0x5A）；`249204 move.w $813088,0x5A(a6)`（+0x5A = shot raw）。
  - new `24932E-24935E`：`move.w 0x5A(a6),d0; subq.w #2,d0; lea $2551FA,a0; adda.w d0,a0; move.b (a0)+,d0; move.b d0,0x24(a6); move.b (a0)+,0x25(a6); tst.w d6; beq 24935A; ...; 24935A move.b d0,0x24(a6); move.b d0,0x25(a6)`。
  - old `148A00-148A30`：同指令，表 `lea $1547B6,a0`。
  - 表内容：new `0x2551FA` = `03 03 02 02 01 01`；old `0x1547B6` = `03 03 02 02 01 01`（程序镜像里该 6 字节模式命中 0e467、1547b6、2551fa；0e467 像是同值的数据）。
  - 于是：shot raw 2 → (0x03, 0x03)；shot raw 4 → (0x02,0x02)；shot raw 6 → (0x01,0x01)。**索引 = (ship+0x5A − 2)**，写 ship+0x24（bombs 剩余）与 ship+0x25（bombStock 上限），P1: 0x81040A/0x81040B；P2: 0x81046C/0x81046D。
- 实测对应：P1 ship+0x5A = 0x0002（0x810440，new4000 等）→ 3/3（new4000=0x81040A/0B=0303）；P2 ship+0x5A = 0x0006（0x8104A2，hyp2p_4450/ohyp2p_4450 均 `0x8104A2=0x0006`，因为 P2 的选机走 `0x813018/19=(01,02)` → shot idx 2 → raw 6）→ **1/1**（hyp2p_4450：0x81046C/46D=0x0101；tables.md 的 two_new_4000 P1=03/03、P2=01/01 复现）。故 **"P2 初始 Bomb 01/01" 只是 P2 默认选的是 shot type 6（tables.md 的默认 (1,2) 即 ship2+shot6），查表得 1/1，不是 2P 特殊规则**。
- 1P new4000 的 P2 字段为 0xFF 是因为 P2 未加入（0x813086/0x81308A=0x00FF）。若让 P2 用 shot type 2 加入，应得 03/03（**未实跑，hypothesis**：只验证了 P2 shot=6 的 1/1 和 P1 shot=2 的 3/3）。

### 5.2 P2 连锁块 0x81B5E8–0x81B60A（与 P1 0x81B5BE 起步长 0x2A 对称；verified 布局，部分字段语义 hypothesis）

观测：`hyp2p_4450/4510/4700/4900` 与 `ohyp2p_4450/4510/4700/4900` 的 word 表（P1/P2 同偏移成对读）。布局 = P1 基址 0x81B5BE，P2 = P1 + 0x2A（0x81B5E8），块长 0x2A（至 0x81B5E8 / 0x81B612 为止，+0x24..+0x28 全 0）。

| 偏移 | P1 地址 | P2 地址 | new 4450 / 4510 / 4700 / 4900（P1 \| P2） | old 4450 / 4700（P1 \| P2） | 语义 | 状态 |
| --- | --- | --- | --- | --- | --- | --- |
| +0x1C | 0x81B5DA | 0x81B604 | P1 2,7,0,7 \| P2 8,0x21,0x34,2 | P1 0,0x21 \| P2 0x38,0x51 | **chain（BCD 连击数）**：P2 的 0x81B604 随击杀变成 BCD 递增并按 chain 重置；P1 0x81B5DA 已验 | verified（P2 数值/BCD） |
| +0x1E | 0x81B5DC | 0x81B606 | P1 0x14,0x14,0,0 \| P2 0x38,0x21,0x34,0x43 | P1 0x14,0x21 \| P2 0x38,0x51（new 4900 P2=0x43） | 非递减 BCD 最大值（疑 chainBest/本局最高连锁；0x14=20、0x38=38、0x43=43、0x51=51 均 BCD）。注意 ddpdojblk.h 的 kChainBest=0x81B632 是另一个地址，两者关系未核 | hypothesis（值 verified） |
| +0x02 | 0x81B5C0 | 0x81B5EA | P1 0x22,0x33,0,0 \| P2 0x37,0x36,0x18,0 | P1 0x08,0x30 \| P2 0,0x18 | chainGauge（P1 0x81B5C0 已验；P2 镜像：0x37→0x36→0x18→0） | verified（P2 值），语义 hypothesis |
| +0x16 | 0x81B5D4 | 0x81B5FE | P1 0x26,0x246,0,0x295 \| P2 0x318,0x1683,0x3531,0x8 | P1 0,0x2292 \| P2 0x6580,0x3401 | BCD word，随击杀增长的大数，疑 chain 得分累加 | hypothesis（值/BCD verified） |
| +0x1A | 0x81B5D8 | 0x81B602 | P1 0x932,0x932,0,0 \| P2 0x6580,0x1683,0x3531,0x5052 | P1 0x932,0x2292 \| P2 0x6580,0x3401 | 同行 +0x16 的 BCD 大数（4450 old P2 两者同值 0x6580；tables.md 的 dthA 亦 +0x16=+0x1A） | hypothesis（值 verified） |
| +0x00 | 0x81B5BE | 0x81B5E8 | P1 8,8,0,0 \| P2 8,8,8,8 | 8 全程 | 恒 8（P1 阵亡后 0）——疑连锁槽数/状态 | hypothesis（值 verified） |
| +0x04 | 0x81B5C2 | 0x81B5EC | P1 0xF0,0xF0,0,0xB4 \| P2 0xF0,0x78,0x78,0x78 | 同 | 0xF0/0x78 计时类（240/120），疑连锁计时 | hypothesis（值 verified） |
| +0x06 | 0x81B5C4 | 0x81B5EE | P1 0x78,0x78,0,0x78 \| P2 0x78,0,0,0x78 | 0,0x78,0 | 0/0x78 | 值 verified，语义 open |
| +0x08 | 0x81B5C6 | 0x81B5F0 | P1 0x26,0x38,0,0x38 \| P2 0x38,0x38,0x38,0x24 | P1 0x0A,0x38 \| P2 0x38,0x38 | 0x38=56 常见（疑 gauge 满值/上限；0x81B5B2 恒 56 的同类），未扰动 | 值 verified，语义 open |
| +0x0A | 0x81B5C8 | 0x81B5F2 | P1 0 全程 \| P2 0x87,0x77,0x77,0x06 | P1 0,0xEE \| P2 0x87,0x77 | P2 特有非零值（递增/重置） | 值 verified，语义 open |
| +0x0C | 0x81B5CA | 0x81B5F4 | P1 0 \| P2 0,0x36,0x18,0 | P1 0,0x30 \| P2 0,0x18 | 同 +0x02 的伴随字 | 值 verified，语义 open |
| +0x0E | 0x81B5CC | 0x81B5F6 | P1 0x140,0x140,0,0 \| P2 0x197,0x2E,0xDB,0x1A3 | P1 0x142,0x9C \| P2 0x197,0xA5 | 疑爆炸/得分累计（P1 0x140/0x142 稳定） | 值 verified，语义 open |
| +0x12 | 0x81B5D0 | 0x81B5FA | P1 0x18,0x62,0,0 \| P2 0x70,0x164,0x210,0 | P1 0,0x197 \| P2 0,0x204 | 递增计数（疑命中数/伤害计数） | 值 verified，语义 open |
| +0x20 | 0x81B5DE | 0x81B608 | P1 0x1E,0x1E,0,0x1E \| P2 0x1E,1,2,1 | P1 0x0F,0x1B \| P2 0x1E,2 | 0..30；疑 rank/显示等级 | 值 verified，语义 open |
| +0x22 | 0x81B5E0 | 0x81B60A | P1 0x12 全程 \| P2 0 | P1 0x14 → 0x12，P2 0 | P1 专用常量（new 0x12=18、old 0x14=20） | 值 verified，语义 open |
| +0x10, +0x14, +0x18, +0x24..+0x28 | 0x81B5CE, D2, D6, E2..E6 | 0x81B5F8, FC, 600, 60C..610 | 全 0（新旧/各帧） | 全 0 | 恒 0 空隙/保留 | 值 verified |

- 结论：**P2 块与 P1 严格 +0x2A 镜像（地址 verified）**；其中链/连锁值 0x81B604、最高连锁候选 0x81B606、gauge 0x81B5EA、BCD 大数 0x81B5FE/0x81B602 有实跑数值；其余偏移只有"值 + 位置"，语义仍 hypothesis/open（未做扰动、未找到读写该块的指令基点）。

---

## 6. Open / 未解决（含尝试过的办法）

1. **0x810416/0x810478 的数值因果未实测**：poke 0x810416 被 24958A 每帧清零（dump 恒 0），无法用 poke 观察光束/射击 x 位移；仅静态（读点 24CB5A→24CC3A、2547B2）+ 写者（24958A..2496E0 / old 148C3E..148D94）证明。"卷轴推回修正量"语义为 hypothesis。可试：把自机开到屏幕左/右边界制造 d2 触发裁切，再看 0x810416 非 0 时 0x811EF4/射击 x 的相对关系；或改 24958A 之后的读者。
2. **"power 道具 / 火力等级"未找到可触发路径**：所有实跑 0x810416=0、shots+0x18 未做逐帧分布统计；shots+0x18 的伤害语义为静态 verified（245156/245170、old 144724/144750），运行时"吃道具→+0x18 变化→敌 0x81459C+0x18 扣血"未实录。可试：用 start_stage 或 poke shots+0x18 后再让射击命中敌机读 0x81459C+0x18。
3. **判定框 y 方向边界未实测**（pn_y14f7 系列最终 y 均落回中心 0x14C0，只成另一组 x 探针）。
4. **判定框数值的加载/写者表未找到**（0x8103F6..0x8103FC 的写入指令；模板 0x24915E 只给 +0x14/+0x16=0x80，+0x10/+0x12=0；连续模式搜索 0 命中）。
5. **0x8103F2（ship+0x0C）写者未定位**；0x1520/0x1BC4 在 0x64 步长偏移表（25CF90/255350/15C300）与配对表（25E4B0/15D800）中出现，但引用这些表的指令/用途未解。
6. **0x81308C 语义**：值 0/1 由 25FD94 依两个 long（0x813112/0x813136）算出，在伤害例程里决定 3/4 折减；这两个 long 是什么未核（疑与 loop/玩家状态相关）。
7. **高分表 A2/A3 ↔ 0x813084/86/88/8A 的写入方向未独立复验**（仅确认两端地址/取值一致；1P 时 P2 栏 0x00FF）。
8. **P2 用 shot type 2 加入时是否得 03/03** 未实跑（只有 P2 shot6→01/01、P1 shot2→03/03 的实测）。
9. **P2 连锁块各字段语义**（+0x00/+0x04/+0x06/+0x08/+0x0A/+0x0C/+0x0E/+0x12/+0x20/+0x22）未定位读写指令，仅值与对称性 verified。
10. **old 2P 轨迹差异**（4450 ship2=0x0500、P2 bombs 0x81046C 4510 变 0x0202、P1 bombs 0404/0505）原因未查（疑 old 的受击/上机节奏与 new 不同）。

---

**verified 条目统计**（本笔记）：状态以 verified 开头的表格行 29 条，加正文中确认的 8 条地址/布局项（0x80390C 奇偶词；命中标记 0x80FA7E word 与弹 byte0 bit 0x10、ship word 0x9000；ship 判定框 old/new 数值；new 边界区间 [x−0x100, x+0x80]；old 边界区间 [x−0xC0, x+0x100]；炸弹表 new 0x2551FA / old 0x1547B6；ship+0x5A 与 ship+0x24/25；P2 连锁块 0x81B5E8 = P1+0x2A 布局），共 **37** 条。
