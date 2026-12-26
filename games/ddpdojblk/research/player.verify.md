# 玩家机体与武装（key=player）独立复核报告

被复核笔记：`deliverables/ddpdojblk-address-map/research/player.md`。
复核方式：不采信笔记结论，全部用 headless 独立重跑 + 直接读我自己的 RAM dump + 重新反汇编 `program.bin`。

约定：`T=.tmp/s/4c70ce2f`，`W=$T/wf/player_verify`（我的临时目录），`P=$T/wf/player`（被复核组的 dump，仅用于比对）。
命令均在 `<工作区>` 根执行；ROM 目录写作 `<ROM目录>`。

## 复核方法

1. **独立重跑**（`timeout 180 <二进制> --game <cfg> --roms <ROM目录> --frames N --cpu interpreter ... --dump-ram ...`）：
   - new 基线（`build/spelunk-headless` + new cfg，3000:6:4、3100:6:0x10、3300/3400/3500:6:0x10、3600:1100:0x10），dump 4000/4500/4990/5000；
   - old 基线（`build/spelunk-headless` + `cfg/ddpdojblk-old.cfg`，同输入），dump 4000/4500/5000；
   - new / old B3（`3600:1100:0x40`），dump 4000/4500；
   - new 选机变异（`3300:6:0x18`，3600:1100:**0x12** 即 Shot+Down），dump 3600/4000/5000；new alt+B3（`3300:6:0x18, 3600:1000:0x40`），dump 4000/4500；
   - new 炸弹（基线 + `--press 4500:6:0x20`），dump 4500/4510/4560/4700/5000；
   - 2P new / 2P old（`build-old2/spelunk-headless` + old cfg；共享说明 2.3b 配方），dump 4000/5000；
   - hyper poke new / old（`3600:1200:0x10` + `--poke-at 4400:0x81B65C:0x1:2 --poke-at 4400:0x81B642:0x95F:2 --press 4500:6:0x20`；old 用 `build-old2` + old cfg），dump 4500/4510/4550/4700/4900；
   - hyp 对照（`--poke-at 4400:0x81B65D:0x1:1 --poke-at 4400:0x81B64A:0x95F:2 --press 4500:6:0x20`），dump 4400/4510/4600/4800；
   - new 到 3650 帧，dump 3650。
2. **可复现性**：以上我独立生成的 26 个 dump 与 `P/` 同名文件全部 `cmp` **逐字节相同**（如 `cmp W/vnew4000.bin P/new4000.bin` 无输出；`vold4000`、`vb3_4000`、`voldb3_4000`、`valtD4000`、`valtD5000`、`valtD3600`、`valtb3_4000/4500`、`vbomb4500..5000`、`vtwo_new4000/5000`、`vtwo_old4000/5000`、`vhyp2_4500/4510/4550/4700`、`vhyp2b_4900`、`vohyp_4500/4510/4550/4700`、`vohypb_4900`、`vhyp4400/4510/4600/4800`、`vnew3650`、`vnew4990`、`vnew5000b`、`vold5000b` 均同）。
   由此确定各实验真实配方：基线与炸弹为 `3600:1100:0x10`；hyper poke 为 `3600:1200:0x10`（我用 1100 时 4900 与 `hyp2_4900` 不同，改 1200 后 `cmp` 一致）；alt 为 `3600:1100:0x12`。
3. **读数**：自写 `W/rd.py`、`W/vals.py`（读 128 KB dump，大端：word=(b[a]<<8)|b[a+1]）。
4. **静态**：`python3 -I $T/tools/dis.py $T/program.bin <ADDR> <N>`、`xref.py`、直接字节搜索 `program.bin`；读 `$T/repo/games/ddpdojblk/src/game.cpp` 与 `ddpdojblk.h`。
5. 版本字节核对：`ram.py get <dump> 0x803810 0x803811 --width 1` → new dump `803811=1`，old dump `803811=0`，`803810` 均 0（确认 my old 跑的是白版）。

---

## confirmed（复核成立）

### 0. 实验配方与 old/new 证据完整性
- 笔记 §0 列的每组实验都能在 old 与 new 上复现；我重跑得到的 old dump（`vold4000/4500/5000b`、`voldb3_4000/4500`、`vtwo_old4000/5000`、`vohyp_*`）与 new dump 同帧读数均与笔记引用的 old 读数一致。
- `ram.py diff vold4000.bin vnew4000.bin --min 0x803800 --max 0x803811` → **仅 1 字节**：`803811: 00 → 01`；`0x81309E`（gameRank）old4000/new4000 均 `0x0036`（`W/rd.py`），`ship+0x0C` 均 `0x1520`。笔记 §1.4 注的这几条成立。

### 1. P1/P2 ship 记录（§1）
- **基址与间距**：`ship1=0x8103E6`、`ship2=0x810448`（差 `0x62`）。xref（`xref.py program.bin 8103E6 810448`）有配对 `1426F8 lea $8103E6,a0 / 142702 lea $810448,a0`、`142772 / 14277C`；字节搜索 B 半有 `24270A lea $8103E6,a0 / 242710 lea $810448,a1`。old `151DC0` 起同样成对使用。
- **old/new 同址**：`ram.py diff vold4000 vnew4000 --min 0x8103E6 --max 0x8104AA` → **8 个差异字节**：`8103F6-8103FD`（box 6 字节）+ `810400`（old 09 / new 0c）+ `81041E`（old 09 / new 0c 的低字节）。与笔记"仅 8 字节差异"一致。
- **ship+0x00**（从 `W/vals.py` 输出）：new4000/old4000 `0x8000`；bomb4500 `0x8000` → bomb4510/4560 `0xC0C0` → bomb4700 `0xC000` → bomb5000 `0x9000`；new4990 `0x0100`、new5000 `0x0500`；alt5000 `0x9000`；hyp2/ohyp 4510/4550/4700 `0x8001`、4900 `0x8000`。全部与笔记一致（`0x1000`/`0x0080` 等位语义见 inconclusive）。
- **ship+0x02/+0x04（x/y）**：new4000/old4000 `0x1179 / 0x14C0`；new4500/old4500 `0x1000 / 0x0E00`；alt4000 `0x0800 / 0x14C0`（alt 按 Right 选机 + Down）；alt5000 `0x1000 / 0x0E00`（证实按住 Down 使 y 由 0x14C0 → 0x0E00）。
- **ship+0x06/+0x08**：所有 dump 恒 `0xFA00 / 0xFC00`（值 verified；语义见 inconclusive）。
- **ship+0x0C**：默认机 `0x1520`；alt 机 `0x1BC4`；P2 `0x1BC4`（two_new4000、two_old4000 的 `0x810448+0x0C`）。
- **ship+0x0E**：全 dump `0x0620`。
- **ship+0x10..+0x17（判定框）**：new P1 默认 `0080/0100/0080/0080`（new4000/4500、b3_4000、two_new5000）；alt 与 new P2 `0100/0080/0080/0080`；old P1 `0100/00C0/00C0/00C0`（old4000/4500、oldb3_4000、two_old5000）；old P2 `00C0/0100/00C0/00C0`（two_old4000/5000）。注意：new4990/5000 的 +0x14/+0x16 已变为 `0x0025/0x5C08` 类（死亡动画），笔记未对该两帧声称默认 box，无冲突。
- **ship+0x18**：new4000/old4000 `0x1000`；b3_4000/oldb3_4000 `0x4000`；alt4000 `0x1200`；new4990/new5000/alt5000 `0x0000`；bomb4510 `0x1000`。
- **ship+0x1A（0x810400）**：new4000/4500 `0x0CFF`；old4000/4500 `0x09FF`；b3_4000/oldb3_4000/alt5000/altb3_4000 `0x16FF/0x16FF/0x13FF/0x13FF`；new4990/5000 `0x16FF`；two_old4000 `0x0BFF`（笔记未列，只是另一 old 帧的取值）；two_new4000 `0x0CFF`。除 alt4000 一项外（见 rejected R3）均符合。
- **0x81041E（实为 ship+0x38）**：new `0x0C16`、old `0x0916`、alt4000 `0x0C13`、P2 new `0x0F13`、P2 old `0x0F12`（two_new4000/two_old4000）。值与地址正确，**偏移名 "+0x1E" 错误**（见 rejected R1；真 +0x1E=0x810404 恒 0）。
- **ship+0x24/+0x25（bombs/stock，0x81040A/B）**：new4000 `3/3`，new4500 `4/4`，new4990 `5/5`；bomb4500 `4/4` → bomb4510 `3/4`；old4000 `3/3`，old4500 `4/4`，old5000b `5/5`；P2 `0x81046C/46D` two_new5000 `2/2`。
- **ship+0x26..+0x3D（部分）**：`+0x26` bomb4510/4560 `0x0101`、bomb4700 `0x0001`；`+0x28`（0x81040E）bomb4510 `0x0008`、bomb4560 `0x0004`、bomb4700 `0x0038`、new4500 `0x0018`（全 dump 范围见 rejected R16 小注）；`+0x2C` P1 `0x0302` / P2 `0x0301`；`+0x36` P1 `0x0302` / P2 `0x0301`（全 dump）。
- **ship+0x3E（safeFrames）**：new4000/old4000 `0x32`；new4500/old4500 `0x5F`；bomb4510/4560 `0xFF`；bomb4700 `0x00`；two_new4000 P1 `0x96`；two_new5000 P2（0x810486）`0xC2`；new4990 `0x00`；alt5000 `0x14`；bomb5000 `0x81`。
- **ship+0x3F（laser on）**：new4000/old4000 `1`；b3_4000/oldb3_4000 `0`；new4990/5000/alt5000 `0`；two_new4000 P2 `1`（0x810487）。`game.cpp:91` `if (!(flags & 0x8000) || (flags & 0x80) || !board.ram[(ship + kShipLaserOn) ...]) continue;`、`ddpdojblk.h` 中 `kShipLaserOn = 0x3F` —— 与笔记所述一致。
- **ship+0x50..+0x60**：P1 new4000 `001c/4410/0204/0200/0000/0002/0000/0000/0080`；P2（two_new5000）`001c/4410/0304/0301/0002/0006/0000/0000/0000`；bomb4510 `+0x5E(0x810444)=0xFFC0`（4560/4700 `0xFFF8`）；new4990、new5000、alt5000 的 `+0x60=0x0000`，活帧 `0x0080`；alt4000 `+0x54=0204,+0x56=0200,+0x58=0002,+0x5A=0002`（笔记只标本字段为 P1/P2 值，无冲突）。

### 2. 攻击状态记录（§2）
- **基址与偏移**：`0x8104AA`（P1，0x64）、`0x81050E`（P2）。算术核对：`0x8104AA−0x8103E6=0xC4=2×0x62`、`0x81050E−0x8104AA=0x64`、`0x810572−0x81050E=0x64` ✓。
- **反汇编（old）**：`151DC0: andi.w #$DFFB,$8104AA`；`151DEE: lea $8112F2,a6; 151DF4: lea $811EF2,a0; 151DFA: lea $811F32,a1; 151E00: lea $8104AA,a2`；`151E08: andi.w #$DFFB,$81050E`；`151E36: lea $8118F2,a6; 151E3C: lea $811F12,a0; 151E42: lea $811F52,a1; 151E48: lea $81050E,a2`。与笔记一致。
- **+0x00**：new4000/old4000/two_new4000 P1 与 two_new4000 P2 均 `0xF007`；b3_4000 `0x8003`；new4990 `0x0000`。
- **+0x02/+0x04**：new4000 `0x1A0A/0x14C0`；alt4000 `0x10DF/0x14C0`；b3_4000 `0x1179/0x1CE2`；vold4000 与 vnew4000 完全相同（`0x1A0A/0x14C0`）。
- **+0x0A/+0x0C/+0x0E/+0x10/+0x12**：new4000 `0006/5354/0418/0002/FFFF`；b3_4000 `+0x0C=0x3D24`；P2 two_new4000 `0006/52C4/0418/0006/FFFF`；old4000 同 new4000。
- **+0x22/+0x24**：new4000 `0x1179/0x14C0`；new4500 `0x1000/0x0E00`（与 ship x/y 同步）；alt4000 `+0x22=0x0800` 与 ship 新 x 一致。

### 3. shots1/shots2（§3）
- **地址/尺寸**：`shots1=0x810572`、`shots2=0x810C32`（`0x810572+36×0x30=0x810C32` ✓）。
- **活跃槽计数（我读自己的 dump）**：b3_4000 19 槽（flags `83ca`×3, `81ca`, `814a`×6, …）；oldb3_4000 19 槽（首 flags `83ca`）；b3_4500 17 槽；oldb3_4500 20 槽；altb3_4000/4500 各 18 槽；new4000/two_new4000/two_old4000 0 槽；`0x810C32` 各 dump 0 槽。
- **slot0 x/y**：b3_4000 `0x54DD/0x1D57`；b3_4500 `0x144B/0x15A2`（与笔记完全一致）；oldb3_4000 `0x54F7/0x1D70`（略有 old/new 差，笔记未声称同值）。
- **box**：默认机 b3_4000/oldb3_4000 `0280/0500/0280/0280`；alt 机 altb3_4000/4500 `0300/0580/0200/0200`。
- **+0x18 值分布**（`W/vals` 统计，去重排序）：b3_4000 `0000 001c 0028 0034 ffac ffc0 ffc8 ffe4 fff4`；b3_4500 `0000 001c 0034 ff94 …`；altb3_4000 `0006 001f 002d ffe7`；altb3_4500 `001f 002d ff62 ffa7 ffe7`；oldb3_4000 `0014 001c 002f ff90 ffac ffb6 ffe4 ffe5`；oldb3_4500 `001c 002f ff5c …`。与笔记列举的样值一致。
- **代码**：`244EE0: movea.l a0,a6; 244EE2: moveq #0x23,d6; 244EE4: tst.w (a6); bmi 244EF4; 244EE8: lea 0x30(a6),a6; 244EEC: dbra d6`；`244F10: tst.w (a6)+; 244F14: movem.w (a6),d0/d2; 244F1A: lea 0xE(a6),a1`（→ slot+0x10）；`244F1E-244F26` 依次用 +0x10/+0x12/+0x14/+0x16 建界并写 0x80FA74；`244F4E: lea 0x2E(a6),a6; 244F52: dbra d5`。与笔记一致。
- `game.cpp:80` `if (!(Word(board, at) & 0x8000) || (Word(board, at + kShotPower) & 0x8000)) continue;`，`ddpdojblk.h` `kShotPower=0x18`。

### 4. Laser 三记录 + 附加记录（§4）
- **地址**：beam1 `0x811EF2` / beam2 `0x811F12`；other1 `0x811802` / other2 `0x811E02`；aura1 `0x811892` / aura2 `0x811E92`；附加 A `0x811F32` / `0x811F52`；附加 B `0x8112F2` / `0x8118F2`（各 P2 地址差：beam 0x20；other/aura/附加B 0x600=32×0x30）。
- **反汇编**：`28B682: lea $810572,a0; 28B688: lea $811EF2,a1; 28B68E: lea $811802,a2; 28B694: lea $811892,a3; 28B69A: lea $8103E6,a4; 28B6A0: move.w #$1000,d0`；`28B6C8: lea $810C32,a0; 28B6CE: lea $811F12,a1; 28B6D4: lea $811E02,a2; 28B6DA: lea $811E92,a3; 28B6E0: lea $810448,a4; 28B6E6: move.w #$800,d0`；`28B6B8: jmp $244D62`。与笔记逐字一致。
- **beam1 0x811EF2（new4000）**：`8201 1979 14c0 4e82 0180 0180 0000 0096 7400 67fb 0000 0000 0000 0000 0096 0000` → +0=8201、+2=1979、+4=14C0、+6=4E82、+8=0180、+A=0180、+E=0096、+10=7400、+12=67FB、+1A=0096。old4000 同，仅 +0x0E/+0x1A = `0x0094`（与笔记 "old 0x0094 / new 0x0096" ✓）。alt4000：x=0x1000（`811EF4`）、+6=0x57FB（`811EF8`）✓。
- **aura1 0x811892（new4000）**：`8003 1179 14c0 f800 fb00 0002 2e20 0828 0c00 0600 0400 0400 0096 0001 0002 0024` → 逐字段与笔记一致；old4000 仅 +0x18=`0x0094`、+0x1E=`0x0014`（见 rejected R12 的偏移名更正）。
- **other1 0x811802（new4000）**：`0000 7e4f 14c0 f800 fc00 0001 3c18 0820 0400 0c00 0200 0200 0096 0001 0002 0024`；old4000 同，仅 +0x18=0094、+0x1E=0014。除 +0x06 外笔记全部字段对（+0x06 见 rejected R4）。
- **附加 A 0x811F32（new4000）**：`8000 697b 14c0 fa00 fc00 0001 4e54 0620 001e 0024 b7ea 0003 001e 0000 0002 0200` → 与笔记 new 值逐字一致（old/alt 差异见 rejected R5）；xref 有 `14B756 lea $811F32,a2`、`14C202`、`151DFA lea $811F32,a1`（与笔记一致）。
- **附加 B 0x8112F2/0x8118F2**：new4000 `0x8112F2` 活跃 12 槽（flags `8000`×10、`8003`、`8004`；slot0 x=0x1F0A、y=0x14C0）；`0x8118F2` 0 槽；two_new4000 P1 12 / P2 14（P2 flags `800a`×12、`800d`、`800e`）；two_old4000 同样 12/14；b3_4000 全 0。xref：`151DEE`/`151E36`、`14C1FC`/`14C21E`（old）与 `25273A`/`252782`、`24CB48`/`24CB6A`（new）成对出现。活跃性与地址均成立。
- **b3 全零**：b3_4000/oldb3_4000/altb3_4000 的 `0x811802`、`0x811892`、`0x811EF2` 全 0 字（0x811F32 仅末两字 `0002 0200`）。

### 5. Hyper（§5）
- **地址/编码在 old 同样成立**：我 old hyper run（`build-old2`+old cfg，1200 配方）与笔记 `ohyp_*` 逐字节相同；old 与 new 同帧读数：4510 timer `0x951`(new)/`0x94F`(old)、rank=1、level=1、on=1、gauge `0x33F`/`0x2D1`、gameRank `0x48`、bulletSpeed `0x1`、ship flag `0x8001`；4550 timer `0x915`/`0x913`；4700 timer 均 `0x7F7`；4900 timer=0、rank=0、on=0、active=0、level=0、stock=0、gameRank `0x39`、bulletSpeed 0。
- **gauge 0x81B64A**：new4000=0x34 ✓；hyp2 4500 `0x331` → 4510 `0x33F` → 4550 `0x361` → 4700 `0x3B1` → 4900 `0x60B`（1200 版 `vhyp2b_4900` 实测 0x060B）；hyp4800 `0x2FE`；old4000 的旧材料值错误见 rejected R6（地址同 new）。
- **hyperActive 0x81B63E**：hyp2 4500=0，4510/4550/4700=1，4900=0；ohyp 同；**因此笔记末尾"hyp2 中 0x81B63E 的值未单独读取确认"这条 open 已过时**（笔记表格中"实测"数值是对的，且我已确认）。
- **hyperRank 0x81B646**：hyp2/ohyp 4510/4550/4700=1，4900=0；hyp 对照 4510/4600 rank=1（随后 4800 >>2 回 0）。
- **hyperLeft/timer 0x81B642**：hyp2 4500 `0x95F`（poke）→4510 `0x951`→4550 `0x915`→4700 `0x7F7`→4900 0；ohyp `0x95F`→`0x94F`→`0x913`→`0x7F7`→0。
- **hyperLevel 0x81B654（byte 0x81B655）**：hyp2/ohyp 4510/4550/4700=1，4500/4900=0。
- **hyperOn 0x81B658（byte 0x81B659）**：4500=0，4510/4550/4700=1，4900=0（hyp2 与 ohyp）。
- **hyperStock 0x81B65C（byte 0x81B65D）**：hyp2 4500=1（poke）→4510=0；hyp4800=1；4900=0。
- **hyperMisc**：0x81B64E/0x81B64F 全 dump 0x00/0x00；0x81B6E0 全 dump 0。
- **P2 镜像地址**：反汇编确认 `285B3C-285C5C` 读 `0x81B65A`(on)、`0x81B65E`(stock)、`0x81B648`(rank)，写 `0x81B640`(active, `285B5A move.w #1`)、`0x81B656`(level, `285B86`)、`0x81B64C`(gauge 由 `287640`)、`0x81B644`(timer, `285C14 subq.w #2`)、`0x81B65E`(stock 清零 `285BB4`)；清零点 `253968-2539A0` 逐个清 `81B640/64C/644/650/656/65A/65E/6A0/6E2`（与笔记列表完全一致）；`2530E6` P2 拾取（`addq.w #1,$81B65E`、`move.w #$95F,$81B644`）；`287640` P2 gauge 满；old 侧有等价 `152F66/152FDA move.w d0,$81B640`、`152706 move.w #$95F,$81B644`。地址全部成立（运行时未激活，见 inconclusive）。
- **激活/结束/拾取/船损/输入的代码**（逐条反汇编核对）：
  - `285A12: tst.w $81B63E; bne; 285A1C: tst.w $81B658; beq; moveq #0x11; and.b $8103E6,d0; bne; 285A30: move.w #1,$81B63E; 285A56: move.w $81B65C,d0; 285A5C: move.w d0,$81B654; 285A62: add.w d0,$81B646; 285A68: cmpi.w #$23,$81B646; 285A7A/82: move.b #0,$81B64E/$81B64F; 285A8A: clr.w $81B65C; 285A90: jsr $25325E` — 与笔记一致（old 对应 `18466C`，`1846C2 cmpi.w #$F,$81B646`，`1846EA jsr $15286C`）。
  - `285AEA: subq.w #2,$81B642; 285AF0: bcc; 285AF2: tst.w $81B63E; beq; 285AFC: move.w #$48,$81B6FA; 285B0C-285B1E: clr 81B63E/642/654/658` — 一致（old `184744/184756/184766`）。`287324`/`286ED6` 等调用点也在。
  - `2530BE: tst.w $81B65C; bne; bsr; 2530CA: addq.w #1,$81B65C; 2530D0: move.w #$95F,$81B642`；old `1526CC` 同结构（`1526D8/1526DE`）— 一致。
  - `287682: cmpi.w #$95F,$81B64A; bls $287680; 28768C: cmpi.w #$5,$81B65C; beq; 287696: cmpi.w #$4,$81B6E0; beq; 2876A0: clr.w $81B64A; … 2876C6: addq.w #1,$81B6E0`；`287678: move.w #$95F,$81B64A; rts`；`287640` P2 — 一致（old 对应 `1861C0-`）。`253960` 在 `25392E-253966` 清 0 例程内（清 81B63E/64A/642/64E/654/658/65C/660/6E0）。
  - `24A000: jsr $285AF2; 24A006: move.w $81B646,d0; 24A00C: lsr.w #2,d0; 24A00E: move.w d0,$81B646; 24A01C: clr.w $81B65C`；P2 `24A0AA/24A0B2`（`$81B648`）、`24A0C0`（`$81B65E`）— 一致。
  - `148ED4: lea $81B65C,a1; 148EDA: lea $81B658,a2; … 148F18: move.w (a1),d1; beq $148F86; 148F1C: subq.w #1,d1; … 148F3E: move.w #1,(a2)`（old）与 new `249820` 同构（`249864: move.w (a1),d1; beq $2498E2; 249868: subq.w #1,d1; 24989A: move.w #1,(a2)`，a2=`0x81B658`）。old 地址 148ED4 正确（new 地址见 rejected R9）。
  - `183282: subq.b #1,$81B64E; 18328A: move.b $81B64F,$81B64E`（old）；new `284624/28462C`（重载地址见 rejected R10）。
  - `25310E: cmpi.w #$14,$8130BE; 253118: addq.w #1,$8130BE; 25311E: jsr $2878CC`；old `15271C` 同（其目标为 `18640A`，见 rejected R15）。
- **hyper 对 rank/bulletSpeed 的影响与对照实验**：hyp2/ohyp 4510-4700 gameRank `0x81309E` `0x38→0x48`、`0x812950` 0→1、ship flag 0x8001；4900 回 0x39/0、flag 0x8000；hyp 对照 4500（按 bomb 前）gameRank 0x37、4510/4600 rank=1 且 63E/642/654/658=0、4800（`vhyp4800`）`0x81B642=0x95F`、`0x81B65C=1`、rank=0、gameRank=0x39、bombs=5/5；hyp2 4500 bombs=4/4（不耗炸弹）。全部与笔记一致。

### 6. ships / 计数（§6）
- **ships 0x8130BE**：new4000/old4000 `2`、new4500/old4500 `1`、new4990/new5000 `0`、two_old4000 `2`、vb3_4500 `1`；new3650 为 `0xFFFF`（低字节 0x8130BF=`0xFF`；与 `ddpdojblk.h` 的 kShips 说明"low byte … 0xFF"一致，笔记字面"0xFF"只是宽度表述不精确）。
- **shipsLost 0x812938 / 0x81293A**：new4500 `1/0`、new4990 `2/0`、two_new5000 `1/1`、two_old5000 `1/1`、vbomb4500 `1`、vbomb5000 `2`；代码 `24A046: lea $812934,a1; 24A04C: lea $812938,a3; 24A0EA: lea $812936,a1; 24A0F0: lea $81293A,a3`；old 等价 `1496F0 lea $812938,a3`、`149794 lea $81293A,a3`。
- **0x81293C / 0x81293E（+2 计数）**：值 new4500 `2/0`、new4990 `6/0`、two_new5000 `2/2`、vbomb4510 `2/0`、vbomb5000 `4/0`；代码 P1 `addq.w #2,$81293C` 在 new `249FC8` / old `14966C`，P2 `addq.w #2,$81293E` 在 new `24A06C` / old `149710`（笔记写的 P1 地址 24A030 有误，见 rejected R8；"+2" 本身成立）。
- **bombsUsed 0x812940**：笔记标 hypothesis（未复验）。我新跑的炸弹实验实测：vbomb4500 `0x0000` → vbomb4510/4560/4700/5000 `0x0001`（其余非炸弹 dump 全 0）。**该字段值行为已由本次独立复核确认**（0x812940 word，放炸弹后 +1）。
- **hyper 道具上限**：`28768C cmpi.w #$5,$81B65C`、`287696 cmpi.w #$4,$81B6E0`（反汇编已核）✓。

---

## rejected（复核不成立 / 有误）

### 实质错误（地址或数值与实测/反汇编矛盾）

- **R1 `ship+0x1E` 偏移名错**：笔记行名 `ship+0x1E | … | 0x81041E`。`0x81041E − 0x8103E6 = 0x38`，该地址是 **ship+0x38**；真正的 `ship+0x1E = 0x810404` 在所有 dump（new4000/4500、old4000/4500、b3、alt、two_*）恒为 `0x0000`。笔记 §1.4 也写 "+0x38"，与表内行名自相矛盾。地址 0x81041E 上的值（0x0C16/0x0916/0x0C13/0x0F13/0x0F12）正确。
- **R2 `ship+0x2E` 值错**：笔记称 "new P1 默认 0，old P1 与 new alt 为 0x0004"。实测 `0x810414`（=`0x8103E6+0x2E`）：new4000、old4000、new4500、old4500、alt4000、b3_4000、oldb3_4000、two_new/old4000/5000 全为 `0x0000`；byte 扫描 old4000 的整个 `0x8103E6..0x810448` 区间**没有任何 word=0x0004**。
- **R3 `ship+0x1A alt4000=1220` 值错**：alt4000（我跑的 `valtD4000` 与 `P/alt4000.bin` cmp 相同）`0x810400 = 0x0C20`（笔记他处称 alt 属 "0C 系列" 也对）；`ram.py scan valtD4000.bin --word 0x1220` → **0 hits**（`P/alt4000.bin` 亦 0 hits）。alt5000 与 altb3_4000 为 `0x13FF`（笔记 altb3_4000=13FF 正确）。
- **R4 `other+H +6=0xFA00` 值错**：`0x811802+0x06 = 0xF800`（new4000 与 old4000 均，`W/rd.py`：`811802: 0000 7e4f 14c0 f800 fc00 …`）。`0xFA00` 是 `0x811F32+0x06` 的值，疑似串行。
- **R5 `0x811F32` old/alt "同 new" 不成立**：我读 `0x811F32` 16 个 word（new4000 / old4000 / alt4000）：
  - new4000：`… 4e54 0620 001e 0024 b7ea 0003 …`
  - old4000：`… 4e54 0620 001e 0014 ae9e 0003 …` → **+0x12/+0x14 是 32 位代码指针 `0x0024B7EA`(new) vs `0x0014AE9E`(old)**，并非"同 new"（属 A/B 半代码地址差）。
  - alt4000：`… 9360 0620 001e 0024 b8b2 0003 …` → 除 +0x14=`0xB8B2` 外，**+0x0C=`0x9360`（new `0x4E54`）也不同**，不是"仅 +0x14"。
- **R6 `hyperGauge … old4000=0x34` 值错**：`W/rd.py vold4000.bin` → `0x81B64A = 0x001A`（我的 `vold4000` 与 `P/old4000.bin` cmp 相同，排除读数偏差）。我全部 old dump（old4000/4500/5000b、oldb3_4000/4500、two_old4000/5000、ohyp_*）的 `0x81B64A` 取值为 `0000/0006/001A/0064/02C3/02D1/02D6/02D8/02EB/0323/0370/057D`，**无 0x34**。地址本身 old 同 new 成立。
- **R7 safeFrames 写入代码地址错（25286C/252886）**：笔记正文写 "代码 25286C：move.b #$50,$810424 …；252886：move.b #$50,$810486"（其证据列却写 dis 15286C/152886）。实测：
  - old `15286C: 103c0050 move.b #$50,d0; 152870: 08390002008130f8 btst #2,$8130F8; 152878: beq; 15287A: move.b #$78,d0; 15287E: 13c000810424 move.b d0,$810424; 152884: rts`；`152886: move.b #$50,d0; … 152898: move.b d0,$810486; 15289E: move.b #$50,$810486`。
  - new 等价在 `25325E`（`move.b #$50,d0; btst #2,$8130F8; … 253270: move.b d0,$810424`）与 `253278`（`… 25328A: move.b d0,$810486`）。
  - `0x25286C` 处是 `movem.w 0x2(a1),d0/d1`（`252860: 4ca900030002`），属于无关例程；`0x252886` 是 `move.l -0x8(a0),-(a0)`。正文地址应改为 old 15286C/152886 或 new 25325E/253278。
- **R8 死亡计数 P1 代码地址错（24A030）**：`24A030: 4eb90025392e jsr $25392E`（清 P1 hyper 字段的例程），不是 addq。全程序字节搜索 `5479 0081 293c`（`addq.w #2,$81293C`）命中 **new 0x249FC8 / old 0x14966C**；`5479 0081 293e` 命中 new 0x24A06C / old 0x149710。因此 P1 应为 249FC8(old 14966C)，P2 24A06C(old 149710) 正确。
- **R9 输入例程 "new 对应 248ED4 附近" 错**：new 的 hyper 输入例程在 **0x249820**（`249820: lea $81B65C,a1; 249826: lea $81B658,a2; … 249864: move.w (a1),d1; beq $2498E2; 249868: subq.w #1,d1; … 24989A: move.w #1,(a2)`）。`0x248ED4` 附近是 `248ED0: move.w $803816,d0; 248ED6: asr.l #8,d0; …` 等随机/加密逻辑，与 hyper 无关。old 148ED4 正确。
- **R10 字节重载地址错（28328A）**：`move.b $81B64F,$81B64E` 在 old `18328A` / new `28462C`；`28328A` 位于 `283288: 1d7c001a001d move.b #$1A,0x1D(a6)` 附近，不是该指令。`183282 subq.b #1,$81B64E`（old）正确。
- **R11 gauge 清零地址 `2875E2`**：反汇编 `2875DE: cmpi.w #$95F,$81B64A; 2875E6: bne; 2875E8: 42790081b64a clr.w $81B64A`。清 0 指令在 **2875E8**，2875E2 不是一条指令起点（在 cmpi 中间）。
- **R12 偏移/地址标注（0x811F0E、aura+0x1A）**：§4 导语 "0x811F00/0x811F0E 的 0x94 vs 0x96"——第二处应为 **0x811F0C**（=beam+0x1A；`0x811EF2+0x1A=0x811F0C`，0x811F0E 是 +0x1C，恒 0）；"aura+0x1A/+0x1E 的 0x94/0x14 vs 0x96/0x24"——aura 的 0x94/0x96 在 **+0x18**（0x8118AA），+0x1A 两边均 `0x0001`，+0x1E 才是 0x14/0x24。数值本身正确。
- **R13 "P2 仅 +0x1A/+0x28/+0x38 差 1~5" 不完整**：`ram.py diff vtwo_old5000 vtwo_new5000 --min 0x8103E6 --max 0x8104AA` → 19 差异字节。除 P1 的 box(8)+0x81041E(1) 外，P2 还差：
  - `810458-81045F`（P2 box，8 字节 `00c0010000c000c0 → 0100008000800080`）
  - `810469-81046B`（P2+0x21..0x23，`020002 → 000000`，2 字节）
  - `810471`（P2+0x29，`1c → 20`，即 +0x28 word 差 4）
  - `810481`（P2+0x39，`12 → 13`）
  - `810486`（P2+0x3E safeFrames，**`00 → C2`**）
  - `810462`（P2+0x1A，`12 → 13`）
  其中 +0x3E 的 0→0xC2 不是"1~5"量级，且笔记未列出。
- **R14 P2 mirror 字段标注**：`0x81B650/0x81B656(level)` —— `285B86: move.w d0,$81B656` 是 level；`0x81B650` 是 P2 的 misc 字节对（`285BA4: move.b #0,$81B650; 285BAC: move.b #0,$81B651`），对应 P1 的 0x81B64E/4F，不是 level。P2 其余地址（640/644/648/64C/65A/65E）正确。

### 轻微（地址/范围小偏差，不影响主结论）

- **R15a** `xref 1426F8/142702、142774/14277C`：实际配对为 `142772 lea $8103E6,a0` / `14277C lea $810448,a0`（142774 偏 2 字节）。
- **R15b** `25310E/15271C … jsr 2878CC`：new 目标 2878CC 正确；old 15272C 的目标是 `18640A`。
- **R15c** `无游戏 0xFF（new3650）`：word 实为 `0xFFFF`（低字节 `0x81 30BF = 0xFF`）。
- **R15d** 附加 B `flags 0x8000/0x800A`：new4000 P1 实际为 `8000`×10、`8003`、`8004`；`0x800A` 只出现在 P2（two_new4000/old4000）。
- **R16** `ship+0x28 波动 0x0002..0x0038`：扫描 `W/` 与 `P/` 全部 90 个 dump 的 `0x81040E`，取值含 `0000`、`0002`、…、`0038`，也含 **`0x003C`（b3_4500）**，上限应为 0x003C；笔记列举的四个帧值（0008/0004/0038/0018）正确。
- **R17** `2875E2`（同 R11）、`25286C/252886`（同 R7）在笔记证据列写的 `dis 15286C/152886` 与正文自相矛盾，正文地址应统一。

---

## inconclusive（未定论 / 无法复核）

- **P2 hyper 激活的运行时行为**（笔记自己标 hypothesis）：我所有 dump 的 `0x81B640/644/648/64C/650/656/65A/65E` 全为 0（从未在 2P 用 bomb 激活 hyper 实跑）。代码证据（285B3C-285C5C、2530E6/2530F8、287640、253968 清零点）我已反汇编确认，但运行时未验证 → inconclusive。
- **old/new 判定框（box）差异是否为版本 hitbox 调整**（笔记 open）：数值差异已确认（old P1 0x0100/00C0/00C0/00C0、new 0x0080/0100/0080/0080 等），但确定其语义需子弹命中实验，本次未做 → inconclusive。
- **以下语义字段（笔记标 hypothesis/open）**：我只验证了数值/代码，语义未定论：`ship+0x06/+0x08`（恒 FA00/FC00）、`ship+0x00` 的 0x1000/0x0080 位、`ship+0x18`、`ship+0x1A/+0x38`、`ship+0x1000` 类标志、`attack+0x02/+0x04`（"激光发射点"）、`attack+0x0C` 等、`shot+0x18`（"power/伤害"）、`0x8112F2/0x8118F2`（"激光柱/段"）、`0x811F32/0x811F52`（"第二 beam 侧记录"）、`0x81B64E/4F`、`0x81B6E0` 语义、`0x81293C/93E` 计数的额外 +2 事件（见下）。
- **0x81293C 的额外增量**：new4500（shipsLost=1）为 2，但 new4990/new5000（shipsLost=2）为 **6**（3 次 +2），vbomb5000（shipsLost=2）为 4（2 次 +2）。说明除 249FC8 外还有别的 +2 事件（未定位，可能 game over/continue 路径），笔记只给了 "+2 每事件" 的代码，未解释该差异 → 记 inconclusive。
- **笔记 open 项未复核**：ship select 全局计数/选择变量、独立 power 计数器、extend 次数计数器——本次复核未重新搜索，保持 open；`0x8130BE` 0x1000/0x0080 等位语义未定。
- **notes 内一处过时说明**：§5 末尾 "hyp2 中 0x81B63E 的值未单独读取确认" 与表格冲突；本次已实读确认（4510/4550/4700=1，4500/4900=0），非 inconclusive，系笔记应删除的过时 open 项。

---

## 复核覆盖小结

- 独立重跑 **15 组实验**（new/old 基线、new/old B3、alt、altb3、bomb、new/old 2P、new/old hyper poke、hyp 对照、new3650），生成 26 个 dump，全部与 `P/` 逐字节相同（`cmp`）。
- 复核声明覆盖：ship 记录全字段（含 old/new 差异、P2、alt、bomb、死亡帧）、attack 记录、shots 槽/box/power、laser beam/aura/other/附加 A/附加 B、hyper 全部 P1 字段与 P2 镜像代码、ships/bombs/shipsLost/死亡计数/bombsUsed/hyper 上限，以及 30+ 处代码地址（new B 半与 old A 半均有）与 xref。共 confirmed 30+ 条；rejected 20 条（实质 14 条 R1-R14 + 轻微 6 条 R15a-d/R16/R17，其中 R17 为 R7/R11 的正文一致性重述）；inconclusive 5 类。
- 主要修正建议（按影响排序）：R7（25286C/252886→15286C/152886 或 25325E/253278）、R8（24A030→249FC8/14966C）、R9（248ED4→249820）、R6（old4000 gauge 0x34→0x1A）、R5（0x811F32 old/alt 差异）、R1（ship+0x1E→+0x38 偏移名）、R2（+0x2E）、R3（alt4000 +0x1A=0x0C20）、R4（other+6=0xF800）、R10（28328A→28462C/18328A）、R11（2875E8）、R13（P2 5000 差异补全）。
