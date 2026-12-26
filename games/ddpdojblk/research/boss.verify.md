# 复核报告：关卡、Boss 与流程进度（group=boss）

复核对象：`deliverables/ddpdojblk-address-map/research/boss.md`（下称"笔记"）。
本报告只记录本人在本次复核中亲自执行的命令与观测值；未修改任何被审文件、repo、cfg、tools、builds。
临时产物全部在 `<临时目录>/wf/boss_verify/`（`<临时目录>` = `.tmp/s/4c70ce2f`）。

## 复核方式与说明

- 所有动态证据均为本次重新运行 `spelunk-headless --cpu interpreter` 所得，未复用笔记的 dump。
  笔记引用的 `<临时目录>/wf/boss/fine`、`<临时目录>/wf/boss/ofine` 在磁盘上**不存在**（`ls .tmp/s/4c70ce2f/wf/boss` → No such file or directory），
  因此笔记中以这两套长跑为依据的数值，全部通过本报告下述新运行重验，二者数值一致（见各条）。
- 运行配方（除注明外）：
  - new vanilla：`build/spelunk-headless --game <临时目录>/repo/games/ddpdojblk/game.cfg --roms <ROM目录> --frames 5000 --cpu interpreter --system 3000:6:4 --system 3100:6:0x10 --press 3300:6:0x10 --press 3400:6:0x10 --press 3500:6:0x10 --press 3600:1200:0x10 --dump-ram ...`
  - old vanilla：同配方，`--game <临时目录>/cfg/ddpdojblk-old.cfg`（`build/spelunk-headless`）。
  - new 长跑：`--frames 26000 --features free_play,out_of_harm --press 3600:25000:0x10`，在 36 个帧位 `--dump-ram`（3600..26000）。
  - old 长跑：`build-old2/spelunk-headless` + old cfg，`--frames 14500 --features free_play,out_of_harm --press 3600:13500:0x10`，15 个帧位 dump（3600..14000）。
  - 扰动：在 `--features free_play,out_of_harm`、5000/5002 帧配方上加 `--poke`/`--poke-at`（见 §3）。
- RAM 读取：`python3 -I <临时目录>/tools/ram.py get FILE ADDR --width 1`（单字节）或自写 `python3 -I <临时目录>/wf/boss_verify/fields.py FILE...`（一次打印 30 个字段，大端）。
- 反汇编：`python3 -I <临时目录>/tools/dis.py <临时目录>/program.bin HEX START COUNT`。
- 全程序扫描：本人自写字节模式扫描（`bset/bclr/btst #imm,abs.l` 编码 `08f9/08b9/0839 00bit 008130f8|f9`，指令起点 = 所打印引用地址 −4）。

字段确认总览（new/old 各一列，均为本次 dump 实测）：new `n5000.bin` vs old `o5000.bin`（vanilla）：
stage=0/0、x2=0/0、x4=0/0、rank=58/58、bossOn=0/0、C6=1541/1541、CE=200/200、CA=4/4、bs=0/0、
shipsLost=2/2、bombsUsed=0/0、continued=0/0、beeStg=0/0、rankPtr=0x260874/0x15FBC8、rankSel=0/0、ver=01/00、
0x813090=1/1、0x813098=0/0、0x81309C=0/0 —— 除版本字节 0x803811 与 rankPtr 取值外全部一致，与笔记 §8 相符。
（旁注：同帧 BCD score 本次实测 new 0x8013 / old 0x8006，有末位差，但 score 不属于本组笔记声称的字段集合。）

---

## 一、confirmed（复核成立）

### C1. kSetStage 与派生量（new 0x25FD0C / old 0x15F07A）
- 反汇编 `dis.py program.bin 25FD0C 14`：
  `25FD0C: move.w d0,$813092` / `25FD12: add.w d0,d0` / `25FD14: move.w d0,$813094` / `25FD1A: add.w d0,d0` / `25FD1C: move.w d0,$813096`。
- `dis.py program.bin 15F07A 14`：old 同序列（`15F07A..15F090`）。
- 动态：new 长跑 n13000：stage=1 x2=2 x4=4；n25600：stage=2 x2=4 x4=8；old 长跑 o13200：stage=1 x2=2 x4=4。
- old start_stage=2（`build-old2` + old cfg + `--features free_play,out_of_harm,start_stage=2`，5500 帧，`o_ss2.bin`）：stage=2 x2=4 x4=8，rank=91（=84+(2040>>8)=84+7）。

### C2. 清场例程 0x25FD24 与 stage 开始例程 0x25FD38
- `dis.py program.bin 25FD24 6`：`lea $8130CE,a0; move.w #$15,d0; move.w #$0,(a0)+; dbra d0,$25FD2E; rts` → 22 个 word 清 0x8130CE..0x8130F9（含 0x8130F8），与笔记一致。
- `dis.py program.bin 25FD38 22`：`bsr 25FD24; jsr 26331E; jsr 288E0C; jsr 289084; jsr 289AE0; jsr 28AC3A; jsr 289F3A; jsr 27E98A; jsr 28131E; move.w #$1,d0; jsr $241182; move.l d0,$813144; move.w #$0,0x6(a0); rts` —— 调用清单逐项吻合（笔记写"move.w #0,6(a0)"）。

### C3. stage 推进与 bossOn 阶段序列（new / old）
new 长跑（本次 36 帧位 dump）：
- stage：8000..12900=0；13000..25500=1；25600,26000=2。
- bossOn（0x8130F8 word）：9800=0x0501；10100=0x1701；12000=0xD701；12600=0xCF01；12700=0xCF19；12900=0xCF1F；13000=0x0000（同帧 stage 0→1）。
- stage 1：20600=0x0500；21100=0x0501；21200=0x1701；24800=0xD701；25300=0xCF01；25400=0xCF19；25500=0xCF1F；25600=0x0000（同帧 stage 1→2）。
old 长跑（build-old2 + old cfg）：
- 9800=0x0501；10100=0x1701；12400=0xD701；12900=0xCF01；13100=0xCF19；13200=0x0000 且 stage=1 x2=2 x4=4。
→ 笔记 §2"实测序列"、§8 old 序列、"主 Boss 晚约 400 帧、关卡切换 13200 晚于 13000" 全部复现。
- §2 位含义与观测逐位核对（本人用上述 word 值手算）：0x0501→hi=0x05(bit0,2)/lo=0x01(bit0)；0x1701→hi=0x17(bit0,1,2,4)/lo=bit0；
  0xD701→hi=0xD7(bits7,6,4,2,1,0)/lo=bit0；0xCF01→hi=0xCF(bits7,6,3,2,1,0；bit4=0)/lo=bit0；0xCF19→lo=bits0,3,4；0xCF1F→lo=bits0,1,2,3,4；0x0500→lo=0。与笔记逐条吻合。
  补充：0x1701 时 hi bit4 也为 1（0x17=0b10111，与 bset #4 0x2932D6 成对一致）；笔记只写"0xD701 时=1、击破后 0xCF01 时=0"，不完整但不矛盾。
- 0x8130F8 高字节 bit5（0x2000）：全程序字节扫描无任何 `bset/bclr/btst #5,$8130F8`；本人全部 dump 的 bossOn 也无 0x2000 位 → 笔记"bit5 无引用/未见"成立。
- 0x8130F8 低字节 bit5-7：扫描无 `bset/bclr/btst` 命中 → 成立。

### C4. bossOn 位操作地址（全程序指令级扫描复核）
本人用模式扫描独立得到（指令起点）：高字节 `bset #0`：0x292794, 0x2971E8, 0x29BCB4, 0x29ED32, 0x2A598C, 0x2A63AA（与笔记一致）；`bset #2`：0x29279C, 0x2971F0, 0x29BCBC, 0x29ED3A, 0x2A5994, 0x2A63B2（一致）；
`bset #6/#7` 成对 0x294DD4/0x294DDC, 0x298962/0x29896A, 0x29CA96/0x29CA9E, 0x29FE8A/0x29FE92, 0x2A6DAC/0x2A6DB4, 0x2A722E/0x2A7236（一致）；
`bclr #4`：仅 0x242960, 0x2429D8；`bset #3`：仅 0x242958, 0x2429D0（见 R3）。
低字节 `bset #0`：0x2927A4, 0x297A60, 0x29BCC4, 0x29ED42, 0x2A599C, 0x2A63BA；`bset #1` 0x285496；`bset #2` 0x28DE16；`bset #3` 0x28DB52；`bset #4` 0x2853DC —— 全部一致。
读取：`btst #0` 0x24552A/0x249EF0/0x25298A/0x252A16；`btst #1` 0x243D42..0x244030；`btst #2` 0x252C16, 0x253262, 0x25327C, 0x284AB6, 0x28609E, 0x286876, 0x286B9C；`btst #4` 0x259656；`btst #6` 0x25964C, 0x27EAE8, 0x27EC98, 0x27EE54, 0x284AD8, 0x285AD4, 0x285BFE, 0x289C60, 0x296A9C(+0x296C10/0x296DD6/0x29E6BA)；
`tst.b/tst.w + bmi`：0x276702(`tst.b`), 0x27687E, 0x27FE0E(`tst.w`), 0x27FED2, 0x281E2E, 0x289126, 0x28AD9C；`or.w $8130F8,d0` 0x281E64, 0x29EC28；`move.w $8130F8,d3` 0x259EF4（`dis.py 259EF2 4`：`259EF2: moveq #0,d3; 259EF4: move.w $8130F8,d3`）—— 均吻合。
低字节读取 `btst #0` 0x2844A6..0x287B64、`btst #1` 0x28540C/0x28DE1E、`btst #2` 0x285400、`btst #3` 0x2853D2 —— 吻合。

### C5. Boss 起始脚本 0x292794 与击破例程 0x242952
- `dis.py program.bin 292794 30`：`bset #0,$8130F8` / `bset #2,$8130F8` / `bset #0,$8130F9` / `move.l #$1A0,$81B626` / `lea 0x16(a5),a0` / `move.l a0,$81B62A` / `jsr 294AD6` / `jsr 294EEA` / `jsr 294F0A` / `move.w #$1,$81B414` / `move.w #$1,$81B416` / `tst.w $813098; beq` / `move.w #$1,$81B418` / `rts` —— 与笔记逐句一致（含"二周目再写 0x81B418"）。
- `dis.py program.bin 242952 30`：`jsr 28CB60; bset #3,$8130F8; bclr #4,$8130F8; move.w #$1,$812972; tst.w $8103E6; bmi 24298C; btst #0,$8103E6; beq 242994; btst #7,$8103E7; bne 242994; 24298C: bset #5,$8103E6; ... P2 同（0x810448）`；0x2429C4 起的第二份：`jsr 242A40; nop; jsr 28CB60; bset #3,$8130F8; bclr #4,$8130F8`（bset/bclr 在 0x2429D0/D8）—— 吻合。
- `clr.w $8130F8`：`28D616: clr.w $8130F8`、`28D722: clr.w $8130F8` 均实测存在。
  但笔记"0x28D6A2 调 kSetStage"地址有误，见 R5。

### C6. gameRank 0x81309E（new / old）
- `dis.py program.bin 2608D2 60`：逐条与笔记 §3 伪码一致（`movea.l $81315C,a0` / `move.w $813092,d2` / `move.b 0(a0,d2.w),d1` / `move.l $8130C6,d2` / `lsr.l #8,d2` / `add.w d2,d1` / `move.w $81B63E,d0; or.w $81B640,d0; beq` / `max(0x81B646,0x81B648)<<4` / `tst.w $813098` → 0xFF/0xF8 / 写入 `move.w d1,$81309E` @0x260944 / 上限 0xF0（非超频）或 0xFF（超频）@0x260964/0x26097C）。笔记所引地址 0x2608D2/0x26093A/0x26097C 等全部对应。
- 选表例程 `dis.py program.bin 260886 30`：`2608A0: move.b $80380C,d0; tst.w $803926; beq; move.b #1,d0; add.w d0,d0; lea $260896(pc),a0; adda.w; move.w (a0),$813160; add.w d0,d0; lea $260886(pc),a0; adda.w; move.l (a0),$81315C` —— 与笔记"0x2608CA 在 0x2608A0..0x2608D0 例程"完全一致。
- 表值（本人读 program.bin）：0x260886 起 4 个 long = 26086E/260874/26087A/260880；[0x26086E]=[16,16,24,32,32]、[0x260874]=[52,68,84,100,100]、[0x26087A]=[144,168,192,216,240]、[0x260880]=[255×5]；short 表 0x260896 = `ffff,0000,0001,0002` —— 笔记表值全部吻合。
- old：`dis.py 15FBD8 8` / 读表：old 指针表在 0x15FBDA = 0x15FBC2/0x15FBC8/0x15FBCE/0x15FBD4，表值 [16,16,24,32,32] / [52,68,84,100,100] / [144,168,192,216,240] / [255×5]，与 new 相同；short 表 0x15FBEA 同 new。old 选表代码 0x15FBF4..0x15FC24 与 new 同构；old 写者 `15FC98: move.w d1,$81309E`（笔记写"读 0x15FC2C 附近"——old 例程实际从 0x15FC26 开始，0x15FC2C 是 `move.w $813092,d2`；写入点 0x15FC98 正确）。
- 动态 rank 值（本次长跑）：new 3600=52（C6=141）、4000=54（541）、4500=56（1041）、5000=58（1541）、8000=69（4510）、9400=75（5910）、12000=85（8506）、13000=103（9047，base 68）、14000=107（10047）、25600=166（21143，base 84）、26000=168（21517）。
  old vanilla 4000=54（541）、4500=56（1041）、5000=58（1541）；old 长跑 8000=69（4515）、9400=75（5915）、9800=76（6314）、10100=77（6614）、12000=85（8512）、12400=86（8908）、12900=88（9369）、13200=104（9396，base 68）、14000=107（10195）。
  逐条手算 base+(C6>>8) 全部吻合；old rankPtr=0x15FBC8、new=0x260874，rankSel 均 0（dump 与笔记一致）。

### C7. bulletSpeed 0x812950（new 版部分）
- `dis.py program.bin 252BD0 60`：与笔记 §4 伪码逐句一致（`max(0x81B646,0x81B648)`；`tst.w d0; beq 252C30`；`0x81B63E|0x81B640` 非 0 则 `bne 252BFA`，否则 `lsr.w #2,d0; beq 252C30`；`d2=(d0-1)*2`；`lea $252B44(pc),a0`；`tst.w $813098` → `lea $252B8A(pc),a0`；`move.w 0(a0,d2.w),d0`；`btst #2,$8130F8; beq`；`addq.w #1,d0`；`cmpi.w #1,$813092; bls`；`addq.w #1,d0`；一周目 `tst.w $80393A; beq; tst.w $81309C; beq; cmpi.w #1,$81309C; beq; addq.w #5`；二周目 `addq.w #1` + `stage==4 && 0x81309C!=0 → addq.w #4`；`d1=8` 或 `0xF`；clamp；`move.w d0,$812950`）。
- 表 0x252B44 / 0x252B8A 是 **word 表**（`move.w 0(a0,d2.w)` 读取），本人按 word 读出：
  - 0x252B44（34 word）：[1,1,1,1,1, 2,2,2,2,2, 3,3,3,3,3, 4,4,4,4,4, 5,5,5,5, 6,6,6,6, 7,7,7,7, 8,8]
  - 0x252B8A（34 word）：[1,1,1,1,2,2,2,2,3,3,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13,14,14]
  二周目表与笔记完全一致；一周目表笔记有转写错误，见 R2。
- 扰动（new，free_play,out_of_harm，4200 起 poke，5000 dump）全部复现笔记 §5b：
  - A `--poke 4200:0x81B646:0x0040` → `pA.bin`：rank=58，bs=4（超频未开 → 64>>2=16 → 表[15]=4）。
  - B `--poke 4200:0x81B63E:0x0001 --poke 4200:0x81B646:0x000A` → `pB.bin`：rank=218，bs=2。
  - D `--poke 4200:0x813098:0x0001 --poke 4200:0x81B646:0x0040` → `pD.bin`：loop2=1，rank=248，bs=6（表2[15]=5 + 1）。
  - E `--poke 4200:0x81B63E:0x0001 --poke 4200:0x81B646:0x000F` → `pE.bin`：rank=255，bs=3。
  - C `--features free_play,out_of_harm,start_stage=2 --poke 4200:0x81B646:0x0040 --poke-at 5000:0x8130F8:0x0400`（5002 帧，dump 4999/5000/5001/5002）：
    `nC4999/nC5000`：stage=2，bossOn=0，bs=4；`nC5001/nC5002`：bossOn=0x0400，bs=6（4+1+1）。
- 默认流程全字段 bs=0（new/old 所有 dump）→ 笔记"0 是正常值"成立。

### C8. shipsLost 0x812938 / bombsUsed 0x812940 / continued 0x81B49A / beeStages 0x817F82（new + old）
- 静态（new）：`dis.py 24A04C` → `lea $812938,a3`；`dis.py 25FFE6 2` → `clr.w $812938; bra`；`290250: move.w $812938,d3`；
  `dis.py 24994A` → `addq.w #1,$812940`；`290244: move.w $812940,d1`；
  `dis.py 287242` → `addq.w #1,$81B49A`；`2870D8: move.w d0,$81B49A`；读取点 `253846: tst.w $81B49A`、`2843B6: move.w $81B49A,d6`、`29024A: move.w $81B49A,d2` 均实测存在；
  `dis.py 27F8E6` → `clr.w $817F82`；`27FC0C: addq.w #4,$817F82`；读取点 `27FBEE: move.w $817F82,d1`、`29023E: move.w $817F82,d0` 均存在。
- 静态（old，笔记 §8 所列）：`1496F0: lea $812938,a3`；`15F354: clr.w $812938`；`18ED08: move.w $812938,d3`；`148FEE: addq.w #1,$812940`；`18ECFC: move.w $812940,d1`；`185D80: addq.w #1,$81B49A`；`185C16: move.w d0,$81B49A`；`17E998: clr.w $817F82`；`17EC90: addq.w #4,$817F82`；`17EC72: move.w $817F82,d1` —— 全部逐地址核对成立。
- 动态 shipsLost（vanilla，本次新跑 4000/4500/5000 dump）：
  new `nv4000=0`（shipW=2, ships=02）→ `nv4500=1`（shipW=1, ships=01）→ `nv5000=2`（shipW=0, ships=00）；
  old `ov4000=0` → `ov4500=1` → `ov5000=2`，机体数同步 2→1→0 —— 笔记"new/old vanilla 0/1/2"复现。
  带 out_of_harm 的长跑 new/old 全程 shipsLost=0。
- 动态 bombsUsed（`--features free_play`，`--press 4000:8:0x20`，dump 3900/4050/4200），本次 new 与 old 都跑：
  new `nbomb3900`: bombsUsed=0，0x81040A=3，0x81040B=3；`nbomb4050`: bombsUsed=1，0x81040A=2，0x81040B=3，mode=10（0xA）；`nbomb4200`: bombsUsed=1，bombs=2，stock=3。
  old `obomb3900`: 0/3/3；`obomb4050`: bombsUsed=1，bombs=2，stock=3，mode=0xA；`obomb4200`: bombsUsed=1，bombs=2，stock=3。
  → 笔记 §5b F（new）复现；old 的 bombsUsed 行为这次也实跑确认（笔记只做了静态/全程 0）。
- continued、beeStages：本次全部 dump 均为 0（未刻意续关/吃蜂），与笔记"全程 0"一致。

### C9. 二周目判定块 0x290232..0x2902C0 与 old 对应块
- `dis.py program.bin 290232 50`：逐条与笔记 §5 反汇编一致（`cmpi.w #$3,$813090; beq 2902B6`；读 0x817F82/0x812940/0x81B49A/0x812938；`lea $812948,a0`；`0x8130BE<0` → 换 P2 0x812942/0x81B49E/0x81293A、`lea $81294A,a0`、`lea $810448,a1`；`29028A..2902C0` 分支与 `move.w #$1,(a0)`@0x29029C）。
- old 对应块 `dis.py program.bin 18ED08 42`：从 `move.w $812938,d3; lea $812948,a0; lea $8103E6,a1; tst.w $8130BE; bpl` 到 `move.w #$1,(a0)`@0x18ED54、`cmpi.w #$C,d0; bcc`、`cmpi.w #$2,d3; bls`、`cmpi.w #$3,d1; bls`、`andi #$FFFE,sr; rts` / `ori #$1,sr; rts` —— 与 new 同构，
  且 old 也 `lea $812948`/`lea $81294A` → **0x812948/0x81294A 在 old 同址**（笔记标"old 同址? 待证"，本次静态确认）。

### C10. framesPlayed 0x8130C6
- new 长跑：3600=141、4000=541、4500=1041、5000=1541、8000=4510、9400=5910、9700=6210、9800=6309、12000=8506、12400=8863、12500=8954、12600=8962、12700=8962、12800=8962、12900=8962（Boss 击破演出停表）、13000=9047、14000=10047、25600=21143、26000=21517 —— 笔记所引全部复现。
- old：4000=541、4500=1041、5000=1541（vanilla，与 new 同）；长跑 12400=8908、12900=13000=13100=9369（停表）、13200=9396、14000=10195。
- 死亡停顿：vanilla new `nv4500` C6=1041 正常，说明 4500/5000 的死亡停顿在 5000 之后，与笔记说法一致。

### C11. stageScroll? 0x8130CE 与 stageCycle? 0x8130CA（数值/行为部分）
- 0x8130CE：new 3600=52、4000=124、4500=169、5000=200、8000=377、9400=465、9700=483、9800=504、9900=544、10000=594、10100=644、11000=836、12000=12200=12400=12500=12600..12900=836（Boss 期冻结）、13000=5、13100=11、13200=17、14000=67、20600=477、21100=527、21200=551、24800=612、25500=612（冻结）、25600=5、26000=28 —— 与笔记 §5 所列一致（每关开始清 0 由 0x25FD24 静态确认）。
- old：9800=502（new 同帧 504）、12000=836、12400=836、12900..13100=836（冻结）、13200=1、14000=51 —— 与笔记 §8 一致。
- 0x8130CA：new 8000=12、9400=4、9700=0、9800=4、9900=8、10000=12、10100=0、11000=2、12000=8、12200=4、12400=14、12500=8、12600=12、12700=0、13000=10、13100=14、13200=2 —— 与笔记所列（含带"?"的 11000=2、12400=14、13000=10）一致。

### C12. rankTablePtr 0x81315C / rankTableSel 0x813160
- dump：new 全部 dump rankPtr=2492532=0x260874、rankSel=0；old 全部 dump rankPtr=1440712=0x15FBC8、rankSel=0。
- 静态依据见 C6。笔记"diff1 → 0x260874、默认 0"成立（0x80380C 默认 1 由 dump 反推的 rank 值一致）。

### C13. 0x813090 观测值
- 本次全部 dump：new/old 进入游戏后（mode=0xA）恒为 1；3600 帧（mode=9，尚未开始）new/old 均为 0。
  笔记"游戏内恒为 1（n4000..n5000...）"与观测一致；"fine 全程"无法核对（fine 不存在），且 3600 已见 0，见 I2。

### C14. old 长跑与 new 的差异量（数值部分，除 C6 差值范围外）
- old 8000 C6=4515 vs new 4510（+5）；9800 6314 vs 6309（+5）；10100 6614 vs 6609（+5）；12000 8512 vs 8506（+6）；
  old 12400 C6=8908（new 8863）；old 13200 C6=9396（new 9247）；old 14000：stage=1 rank=107 C6=10195 CE=51 x2=2 x4=4 ver=0 bossOn=0 bs=0 shipsLost=0 —— 单个数值均复现（"＋5~+9"的范围说法错误，见 R6）。

---

## 二、rejected（复核不成立）

### R1. bulletSpeed 的 old 版语义并非"同 new"（§0 表 old 列"同 new"、§4 只给 new 例程/表、档位写成"0..8（二周目 0..15）"）
old 的写入点确实在 0x15229C（`move.w d0,$812950`，operand 0x15229E，笔记地址对），但老版例程**从 0x15222A 开始，逻辑与 new 明显不同**：
- `dis.py program.bin 15222A 45`：
  - `15225A: lea $1521F8(pc),a0`（单表，**无** 0x813098 选二周目表的分支；new 在 0x252C04/0x252C0E 有）
  - `152262: btst #2,$8130F8; 15226A: beq 15226E; 15226C: addq.w #2,d0`（旧版固定 +2；new 是 +1，且 stage>1 再 +1）
  - `15226E: tst.w $813098; beq 152290`（非二周目跳过；**无** new 的一周目 `0x80393A`/`0x81309C` +5 分支）
  - `152278..15228E`：二周目 `addq.w #1,d0`；`stage==4 && 0x81309C!=0 → addq.w #4,d0`（这部分同 new）
  - `152290: cmpi.w #$A,d0; bls 15229C; 152298: move.w #$A,d0`（**上限 10**，new 是 8 或 0xF）
  - 表 0x1521F8（word，本人读出 34 项）：[1,1,2,2,3,3,4,4,5,5,6,7,8,9,10,10, 10,10,10,10,10,10,10,10,10,10, ...]（与 new 的 0x252B44 完全不同；第 16 项起为 10）。
- 动态差分（本次新旧同配置实跑，free_play,out_of_harm，`--poke 4200:0x81B63E:0x0001 --poke 4200:0x81B646:0x000A`）：
  new `pB.bin` bs=2；old `opB.bin` bs=5（old 表[9]=5）。
- 再测 bit2（`--poke-at 5000:0x8130F8:0x0400`，同 hyper 配置）：old `ob4999=5 → ob5001=7`（+2）；new `nb4999=2 → nb5001=3`（+1）。
- 再测 hyperRank=64 且超频开：new `npC5000` bs=8（表越界后取 clamp）；old `opC5000` bs=10。
→ 笔记关于 old bulletSpeed 的"同 new"（地址相同，语义/表/上限不同）不成立；笔记的 new 版公式与观测值本身成立（见 C7）。

### R2. new 一周目速度表 0x252B44 转写错误（§4 "速度表（program.bin 字节读出）"）
- 实际是 **word 表**（`252C12: move.w 0(a0,d2.w),d0`），34 个 word；本人 `struct.unpack_from('>H')` 读出：
  [1,1,1,1,1, 2,2,2,2,2, 3,3,3,3,3, 4,4,4,4,4, 5,5,5,5, 6,6,6,6, 7,7,7,7, 8,8]（分块 5,5,5,5,4,4,4,2）。
- 笔记写 [1×5, 2×5, 3×5, 4×5, 5×5, 6×5, 7×4] 并称"每 5 项 +1，1..8 封顶"。
  差异在索引 28、29（笔记 6/6，实际 7/7）与 32、33（笔记 7/7，实际 8/8）；"每 5 项 +1"也不对。
  该表在 index=(d0−1) 上取值（d0 上限 8/15 是在取表**之后**才 clamp，若 hyperRank 很大则会读到表尾甚至表外），所以表尾 4 项错误会影响 d0=29,30,33,34 等输入。
- 二周目表 0x252B8A 与笔记一致（C7）。
（另：笔记标"字节读出"与实际 word 读法不符；对索引 ≤23 的值因低字节 0 恰好相同。）

### R3. §2 "高字节 bset #3" 列表把 4 个 btst #3 读点误列为 bset
- 笔记："bset #3：0x242958, 0x2429D0（Boss 击破时；同处 bclr #4），以及 0x2847FE, 0x284B5E, 0x285CD6, 0x285E50"。
- `dis.py program.bin 2847FE 4` → `2847FE: 08390003008130f8 btst #3,$8130F8; bne $284B6C`（读，不是写）。
  全程序扫描显示 0x2847FE、0x284B5E、0x285CD6、0x285E50 四处均为 `btst #3`（编码 08 39 …）；高字节 `bset #3` 全程序只有 0x242958、0x2429D0 两处。笔记自己在"读取"行也把它们列为 btst #3，自相矛盾。

### R4. §2 bset #1 / #4 在 0x2A63xx 的地址互换
- `dis.py program.bin 2A631E 4`：`2A6322: 08f90001008130f8 bset #1,$8130F8`；`2A632A: 08f90004008130f8 bset #4,$8130F8`。
- 笔记把 0x2A632A 列进 bset #1、0x2A6322 列进 bset #4，正好相反（其余 5 组 pair 地址正确）。由指令字节直接判定，无歧义。

### R5. §1 "0x28D6A2 调 kSetStage" 地址错
- `dis.py program.bin 28D69C 4`：`28D69C: 4eb90025fd0c jsr $25FD0C`（= kSetStage）；`28D6A2: 4eb90027f8c4 jsr $27F8C4`。
- kSetStage 的调用点在 0x28D69C，不在 0x28D6A2。笔记同句的 `clr.w $8130F8` @0x28D616/0x28D722 正确。

### R6. §8 "old 8000..13200 的 C6 比 new 同帧 +5~+9" 的范围错误
- 本次新旧长跑同帧对比 C6：8000 +5、9400 +5、9800 +5、10100 +5、12000 +6、**12400 +45（old 8908 vs new 8863）**、**12900 +407（9369 vs 8962）**、**13000 +322（9369 vs 9047）**、**13100 +222（9369 vs 9147）**、**13200 +149（9396 vs 9247）**。
- 原因是 new 的停表窗口（12600..12900）早于 old（12900..13100）。笔记给出的例子 "12400 old 8908" 本身就与"＋5~+9"自相矛盾（笔记未写 new 同帧值）。所列单个 C6 数值本身正确。

### R7. 笔记引用的长跑证据目录不存在（方法层面）
- `ls .tmp/s/4c70ce2f/wf/boss` → `No such file or directory`；`find .tmp/s/4c70ce2f/wf -maxdepth 2 -name fine -o -name ofine` → 空。
- 笔记 §1/§3/§5/§7/§8 中所有"fine 每 100 帧 dump"、"ofine"、"wf/boss" 证据文件均无法复读；其数值经本人重新运行复现（C1-C14），但该证据链本身不可复核。此项按"证据缺失"记，不否定数值。

---

## 三、inconclusive（证据不足或未复核）

### I1. 语义 hypothesis：0x813090（gameModeWord?）、0x81309C（stageClearFlag?）、0x813098（loop2Flag 的语义）
- 观测值与读点已复核（C9/C13：8090 游戏内=1、3600 帧=0；809C/8098 全 0），但写者与语义本次未独立定位/证明；0x813090==3 只在 0x290232 见到一处比较。维持 hypothesis。

### I2. §5 "0x813090 游戏内恒为 1（fine 全程）"
- fine dump 不存在无法核对；本人 3600 帧（mode=9）new/old 均为 0，说明"全程"依赖是否已开局，笔记"游戏内"限定可接受但"fine 全程"表述无法证实。

### I3. 0x8130CE（stageScroll?）与 0x8130CA（stageCycle?）的语义
- 数值/清零/冻结/循环行为全部复核（C11），"卷轴进度 vs 脚本计数"、"每 ~25 帧 +1 的含义"仍属未定论；0x8130CA 在 11000 帧只观测到 2（笔记自身也带"?"）。

### I4. old start_stage 的 N=1/3/4 具体数值
- 本次只重跑 old N=2（stage=2 x2=4 x4=8 rank=91，C6=2040 而非笔记 2037，差 3 帧；rank 一致）。
  笔记 §8 的 old N=1（C6=2040 rank=75）、N=3（C6=1903 rank=107）、N=4（C6=1757 rank=106）以及 new N=1/3/4 的 C6 值未逐项重跑；
  old 基础表 [52,68,84,100,100] 已由 0x15FBC8 静态确认（C6），rank 公式成立，故这些值大概率正确但本次未实测。

### I5. Boss HP / 阶段计时 / 弹幕字段（§9 open 的负结果）
- 本次未重新做"单调下降扫描/敌池扫描"，无法独立确认或否定"无固定地址"；属于未复核的 open 项。

### I6. 0x81B63E / 0x81B640 的语义（hyper 开关 hypothesis）
- 已复核：rank（2608F4/2608FA）与 bulletSpeed（252BE8/252BEE）把二者 or 后当布尔；poke 0x81B63E=1 即进入超频分支（pB/pE/nb/ob 均验证）。
  但它们与 0x81B659（hyperOn）的关系、命名仍属未查（笔记自己标 hypothesis），维持 hypothesis。

### I7. 续关流程、二周目实际进入（§9 open）
- 本次未重跑 continue 倒计时/loop2 实战；continued 的写者地址与读点已静态复核（C8），但"0x287242 addq 的条件"、"0x81B49A 非 0 的实际路径"未实跑。

### I8. old continued / 0x8130CE 以外的 old 流程
- 笔记已自述"old 续关未跑"，本次同样未跑（inconclusive）。old bombsUsed 已由本次实跑补齐（C8，confirmed）。
