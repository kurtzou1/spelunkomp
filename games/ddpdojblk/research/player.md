# 玩家机体与武装（key=player）研究笔记

范围：P1/P2 ship 记录、ships/bombs、自机弹槽、laser/aura/beam、hyper 字段。
约定：所有命令均在工作区根执行；`T=.tmp/s/4c70ce2f`，`W=$T/wf/player`（`<临时目录>/wf/player`）。
ROM 位于 `<ROM目录>`。RAM dump 为 128 KB（偏移 0 = CPU 0x800000，大端）。

## 0. 实验清单（可复现）

所有运行均为 `timeout 120 <spelunk-headless> --game <cfg> --roms <ROM目录> --frames N --cpu interpreter ...`：

| 名称 | cfg/二进制 | 输入要点 | dumps |
| --- | --- | --- | --- |
| new 基线（laser） | new | 3000:6:4, 3100:6:0x10, 3300/3400/3500:6:0x10, 3600:1100:0x10 | new3650,new3700,new4000,new4500,new4990,new5000 |
| old 基线（laser） | old cfg, new 二进制（vanilla） | 同上 | old3650,old3700,old4000,old4500,old5000 |
| new 炸弹 | new | 基线 + `--press 4500:6:0x20` | bomb4500,bomb4510,bomb4560,bomb4700,bomb5000 |
| new B3(0x40) 射击（shot 弹槽） | new | 基线但 3600:1100:0x40 | b3_4000,b3_4500 |
| old B3 射击 | old cfg | 同上 | oldb3_4000,oldb3_4500 |
| new 选机变异（Right 于选机画面） | new | 3300:6:0x18（Right+Shot），3600:1100:0x10，另 3600:1100:0x2（Down） | alt3600,alt4000,alt5000 |
| new 选机变异 + B3 | new | 3300:6:0x18，3600:1000:0x40 | altb3_4000,altb3_4500 |
| 2P（new/old） | new / old(build-old2+old cfg) | 共享说明 2.3b 配方（P2 用 Right+Shot 选机） | two_new4000,two_new5000,two_old4000,two_old5000 |
| hyper poke（new/old） | new / old(build-old2+old cfg) | 基线 + `--poke-at 4400:0x81B65C:0x1:2 --poke-at 4400:0x81B642:0x95F:2 --press 4500:6:0x20` | hyp2_4500/4510/4550/4700/4900；ohyp_* 同帧 |
| hyper 仅 poke 库存（对照） | new | `--poke-at 4400:0x81B65D:0x1:1 --poke-at 4400:0x81B64A:0x95F:2 --press 4500:6:0x20` | hyp4400/4510/4600/4800 |

观测工具：`python3 -I $W/hd.py FILE ADDR:N ...`（临时 hexdump 脚本）与 `$T/tools/ram.py get/diff`、`$T/tools/dis.py`、`$T/tools/xref.py`。

关键输入位实测结论（与共享说明命名不同处特别注明）：
- P1 `0x10`：自机 **laser（beam）**。new4000：beam `0x811EF2`=0x8201 活跃、shots1 `0x810572` 全 0、ship+0x3F(`0x810425`)=1、ship+0x18=0x1000。old4000 同（beam 活跃，`0x810425`=1）。
- P1 `0x40`（B3）：自机 **shot 弹**。b3_4000：shots1 19 槽活跃（flags 0x83CA…）、beam/aura/other 全 0、ship+0x3F=0、ship+0x18=0x4000。oldb3_4000 同（shots1 19 槽，flags 0x83CA）。
- P1 `0x20`：bomb（bomb run 4500→4510 bombs 4→3，safeFrames 0x5F→0xFF，ship 首字 0x8000→0xC0C0）。
- 因此共享说明的 "Shot=0x10" 在 headless 中实际触发的是 laser 光束；"B3=0x40" 触发 shot 弹槽。

---

## 1. P1/P2 ship 记录

基址：P1 `0x8103E6`，P2 `0x810448`（间距 0x62 = 98 字节）。
**old/new 同址**：`ram.py diff old4000 new4000 --min 0x8103E6 --max 0x8104AA` 仅 8 字节差异（+0x10..+0x17 的 box 与 +0x1A/+0x38 两个字节，详见 §1.4 注）；2P 下 old/new 同帧记录除少量动画/RNG 字段外一致（two_old5000 vs two_new5000：P1 除 +0x10..16/1E 外相同；P2 仅 +0x1A/+0x28/+0x38 差 1~5）。
**old/new 运行证据**：old4000/old4500（old cfg 跑完 4600 帧）观测到 ship `0x8103E6` 首字 0x8000、x/y、bombs/bombStock、safeFrames、+0x3F 均与 new 同帧一致（old4000 0x810424/25 = 0x32/0x01、0x81040A/B=3/3、0x8130BE=2）；old4500 0x810424=0x5F、bombs=4/4、0x8130BE=1，与 new4500 完全一致。

| 名称 | old | new | 宽 | 编码 | 语义 | 状态 | 证据 |
| --- | --- | --- | --- | --- | --- | --- | --- |
| ship1 基址 | 同 new | 0x8103E6 | — | 记录 | P1 自机记录 | verified | 见下表 |
| ship2 基址 | 同 new | 0x810448 | — | 记录 | P2 自机记录 | verified | two_new5000/two_old5000 两个记录；xref 1426F8/142702、142774/14277C、24270A 等成对 lea |
| ship+0x00 | 同 new | 0x8103E6 / 0x810448 | word | 位标志 | bit 0x8000=在飞（负数=flown）；0x4000=bomb 中（bomb4510/4560 0xC0C0、4700 0xC000）；0x0100=击坠/复活中（new4990 0x0100，new5000 0x0500；bomb5000 0x9000 为 0x8000|0x1000，0x1000 疑滚转/其他）；0x0001=hyper 中（hyp2_4510/4550/4700 = 0x8001）；0x0080 位见 game.cpp（flags&0x80）；0x0040→0x4000 位由 1524CA `bclr #6,$8103E6` 在炸弹补满时清除 | verified（各值均有 dump）；0x1000 语义 hypothesis |
| ship+0x02 | 同 new | 0x8103E8 | word | ×64 px | 自机 x（板面像素*64）。new4000=0x1179(69.9px)，new4500=0x1000(64px)，alt（按 Down）y 变化 0x14C0→0x0E00 | verified | new4000/new4500/alt5000；代码 287352 `move.l $8103E8,d1` 作为坐标对；game.cpp MoveShip 使用 kX=2,kY=4 |
| ship+0x04 | 同 new | 0x8103EA | word | ×64 px | 自机 y。new4000=0x14C0(83px)，alt4000=0x14C0→alt5000=0x0E00（按住 Down 上移） | verified | 同上 |
| ship+0x06/+0x08 | 同 new | 0x8103EC/0x8103EE | word×2 | — | 所有 dump 恒为 0xFA00/0xFC00（疑绘制偏移/速度，未证） | hypothesis | new4000/old4000/b3_4000/alt4000 全同 |
| ship+0x0C | 同 new | 0x8103F2 | word | 选择 ID? | 默认 0x1520；选机按 Right（3300:0x18）→0x1BC4（new alt4000、altb3_4000）；2P 的 P2 同为 0x1BC4（two_new4000/two_old4000）。疑为选机/ship 类型或 shot 表索引 | verified（差异与选机因果）；语义 hypothesis | `diff new4000 alt4000 --min 0x810300 --max 0x811000`：0x8103F2 1520→1bc4 |
| ship+0x0E | 同 new | 0x8103F4 | word | — | 恒 0x0620（全 dump） | verified（常量）语义 open |
| ship+0x10..+0x17 | **old 不同**（见注） | 0x8103F6..0x8103FD | 4×word | 64 分 px，signed | 自机判定框：+0x10 右、+0x12 左、+0x14 下、+0x16 上（game.cpp HitBoxes/MoveShip 依此，命中测试 244D62-2459D0）。new 默认 P1：0x0080/0x0100/0x0080/0x0080；new alt 与 new P2：0x0100/0x0080/0x0080/0x0080；**old P1 默认：0x0100/0x00C0/0x00C0/0x00C0；old P2：0x00C0/0x0100/0x00C0/0x00C0**（old4000、old4500、oldb3_4000、two_old4000/5000 vs new4000、new4500、b3_4000、two_new4000/5000） | verified（数值/差异）；old-new 差异是否版本 hitbox 调整 open | 见 §1.4 注 |
| ship+0x18 | 同 new | 0x8103FE | word | 位/值 | 激光按下（0x10）时 0x1000；shot（0x40）时 0x4000；alt（选机变异）激光 0x1200；死亡时 0；bomb 后 0x1000。疑元素/射击状态位 | verified 值；语义 hypothesis | new4000=1000、b3_4000=4000、oldb3_4000=4000、alt4000=1200 |
| ship+0x1A | old 0x09FF（激光）/0x16FF（B3）；new 0x0CFF（激光）/0x16FF（B3） | 0x810400 | word | — | old4000=09FF, oldb3_4000=16FF, old4500=09FF；new4000=0CFF, b3_4000=16FF, new4500=0CFF, alt4000=1220, altb3_4000=13FF；死亡 0x16FF。疑动画/状态计数 | verified 数值；语义 hypothesis | 各 dump |
| ship+0x1E | old 0x0916 / new 0x0C16；alt 0x0C13 | 0x81041E | word | — | 同 +0x1A 一类（old4500=0916，new4500=0C16，alt4000=0C13，P2 new=0F13/old=0F12） | verified 数值；语义 hypothesis | 各 dump |
| ship+0x24 | 同 new | 0x81040A（P2: 0x81046C） | byte | 数 | 剩余炸弹。new4000=3，new4500=4（吃 bomb 道具/复活后），new4990=5；bomb run 4500=4→4510=3（+0x25 保持 4）；old4000=3、old4500=4、old5000=5；P2 two_new5000=0x81046C=2 | verified | ram.py get；xref 1524A8/252EA0 `move.b $81040A`、`cmp.b $81040B` |
| ship+0x25 | 同 new | 0x81040B（P2: 0x81046D） | byte | 数 | 炸弹上限（bombStock）。new4000=3, 4500=4, 4990=5；bomb 时不变（4510=4）；1524B8-1524CA：bombs++ 到 stock 时 `bclr #6,$8103E6` | verified | 同上 |
| ship+0x26..+0x3D | 同 new | 0x81040C..0x810423 | 混合 | — | bomb 相关/动画混合区：+0x26 bomb4510=0x0101；+0x28 波动 0x0002..0x0038（bomb4510=0x0008,4560=0x0004,4700=0x0038,new4500=0x0018）；+0x2C 恒 0x0302（P1）/0x0301（P2）；+0x2E：new P1 默认 0，old P1 与 new alt 为 0x0004；+0x36=0x0302（P2 0x0301）；+0x38 见 +0x1E | 部分 verified（值），语义 open | hd 各 dump |
| ship+0x3E | 同 new | 0x810424（P2: 0x810486） | byte | 帧数 | safeFrames（离危险帧数）。new4000=0x32，new4500=0x5F，old4000=0x32、old4500=0x5F；bomb4510/4560=0xFF（炸弹中）；two_new4000=0x96（P1）; two_new5000 P2=0xC2。代码 25286C：`move.b #$50,$810424`（boss 位 2 in 0x8130F8 时 0x78）；252886：`move.b #$50,$810486`（P2）；285AEA 每帧 -2 的是 0x81B642 不是它 | verified | 各 dump + dis 15286C/152886 + header/game.cpp |
| ship+0x3F | 同 new | 0x810425（P2: 0x810487） | byte | 0/1 | 激光（beam）开启标志：按 0x10 时 1（old4000=1,new4000=1），按 0x40 或死亡时 0（oldb3_4000=0,b3_4000=0,new5000=0）。game.cpp 只在 ship+0x3F 非 0 时测 laser 三个记录 | verified | ram.py get + game.cpp kShipLaserOn |
| ship+0x50..+0x60 | 同 new（P2 局部不同） | 0x810436..0x810446 | word | — | 常量/尾字段：+0x50=0x001C,+0x52=0x4410,+0x54=0x0204(P2 new 0x0304),+0x56=0x0200(P2 new 0x0301),+0x58=0,+0x5A=0x0002(P2 0x0006),+0x5C=0,+0x5E=0,+0x60=0x0080（活着）/0x0000（死亡：new4990,new5000,alt5000；bomb4510 时 0x810444=0xFFC0） | 值 verified；语义 open | hd new4000/new4990/two_new5000/two_old5000 |

注（§1.4，old/new +0x10..+0x17 差异，未定论）：
- old4000/old4500/oldb3_4000/two_old5000 P1 box=(+0x10..+0x16)=0x0100,0x00C0,0x00C0,0x00C0；old P2=(0x00C0,0x0100,0x00C0,0x00C0)。
- new4000/new4500/newb3/two_new5000 P1 box=(0x0080,0x0100,0x0080,0x0080)；new P2=(0x0100,0x0080,0x0080,0x0080)。
- 两版设置的全局设置区（0x803800..0x80380F）与 gameRank（0x81309E=0x36）在 old4000/new4000 完全相同；仅版本字节 0x803810 不同（0/1）。+0x0C 也同为 0x1520。因此排除 "难度/选机不同" 的简单解释；但 old 下 P1 的 +0x1A/+0x38 也与 new 不同（09 系列 vs 0C 系列）。是否 old 版自机 hitbox 更大（0xC0=3px vs 0x80=2px）需用子弹命中实验判定 → open。

## 2. 攻击状态记录（伴随 laser）

`0x8104AA`（P1，0x64 字节）与 `0x81050E`（P2，0x64 字节），位于 ship2 之后、shots1 之前（0x8104AA-0x8103E6=2*0x62；0x81050E-0x8104AA=0x64；0x810572-0x81050E=0x64）。xref/清除代码 151DC0：`andi.w #$DFFB,$8104AA`；`lea $811EF2,a0; lea $811F32,a1; lea $8104AA,a2` 随后一起清零（P2 用 0x81050E/0x811F12/0x811F52）。

| 名称 | old | new | 宽 | 语义 | 状态 | 证据 |
| --- | --- | --- | --- | --- | --- | --- |
| attack1/attack2 基址 | 同 new | 0x8104AA / 0x81050E | 0x64 | 激光/攻击状态块 | verified | 151DC0/151E08 反汇编；new4000 P1=0xF007, P2(2P)=0xF007 |
| +0x00 | 同 new | 0x8104AA | word | 标志：laser 时 0xF007（new4000/4500/alt4000/two_new4000）；shot(B3) 时 0x8003（b3_4000）；死亡 0（new4990） | verified | hd 各 dump |
| +0x02/+0x04 | 同 new | 0x8104AC/AE | word×2 | 疑激光发射点（new4000 0x1A0A,0x14C0；alt4000 0x10DF,0x14C0；b3_4000 0x1179,0x1CE2） | hypothesis（值 verified） | hd |
| +0x0A/+0x0C/+0x0E/... | 同 new | ... | word | 0x0006, 0x5354(laser)/0x3D24(b3), 0x0418, 0x0002, 0xFFFF；P2 two_new4000: 0x0006,0x52C4,0x0418,0x0006,0xFFFF | 值 verified；语义 open | hd |
| +0x22/+0x24 | 同 new | 0x8104CC/CE | word×2 | 与 ship 的 x/y 同值（0x1179,0x14C0；4500 0x1000,0x0E00） | verified | diff new4000↔new4500 0x8104CC-0x8104CD 相同变化 |

## 3. 自机弹槽 shots1/shots2（shot 弹，0x40 触发）

- `shots1 = 0x810572`（P1），`shots2 = 0x810C32`（P2；0x810572+36*0x30=0x810C32，36*0x30=0x6C0）。**old/new 同址**：oldb3_4000 19 槽活跃（flags 0x83CA，box 0x0280/0x0500/0x0280/0x0280）与 new b3_4000 相同；two_old4000/two_new4000 均 0 槽（该输入下是 laser 而非 shot）。
- 活跃判定：+0x00 word 的 0x8000 位（代码 244EE4 `tst.w (a6); bmi` 取负数；244F0E-244F52 用 +0x02/+0x04 与 +0x10..+0x16 建包围盒并于 0x80FA74 取并集；d6=0x23 → 36 槽；244F4E `lea 0x2E(a6),a6` 步进 0x30）。
- 字段：

| 名称 | old | new | 宽 | 语义 | 状态 | 证据 |
| --- | --- | --- | --- | --- | --- | --- |
| shot+0x00 | 同 new | 0x810572+k*0x30 | word | 活跃/类型标志（0x8000 活跃；观测 0x83CA,0x81CA,0x80C2,0x814B,0x81CB,0x800A） | verified | b3_4000/4500、altb3_4000、oldb3_4000/4500、new4000 |
| shot+0x02/+0x04 | 同 new | +2/+4 | word×2 | x/y（×64 px）；b3_4000 slot0 x=0x54DD,y=0x1D57；b3_4500 slot0 x=0x144B,y=0x15A2 | verified | 各 dump；244EF4 movem.w (a6),d0/d2 |
| shot+0x10 | 同 new | +0x10 | word | 右边界（64 分 px）：默认机 0x0280，alt 机 0x0300 | verified（差值） | b3_4000 vs altb3_4000；244F1A lea 0xE(a6)=slot+0x10 |
| shot+0x12 | 同 new | +0x12 | word | 左/宽：默认 0x0500，alt 0x0580 | verified | 同上 |
| shot+0x14 | 同 new | +0x14 | word | 下：默认 0x0280，alt 0x0200 | verified | 同上 |
| shot+0x16 | 同 new | +0x16 | word | 上：默认 0x0280，alt 0x0200 | verified | 同上 |
| shot+0x18 | 同 new | +0x18 | word | 疑 power/伤害/穿透：默认机观测 0000,001C,0028,0034 与负数 FFAC..FFF4；alt 机常见 001F、002D、0006、FFE7/FF62；old 同（0014,001C,002F,FF90..）；game.cpp HitBoxes 跳过 bit15 置位的槽（`Word(at+kShotPower)&0x8000`），即正/非负值槽参与判定 | 值 verified；语义 hypothesis | shots.py 统计 b3_4000/4500、altb3_4000/4500、oldb3_4000/4500；game.cpp:93-99 |
| 其余偏移 +0x06..+0x0F、+0x1A..+0x2F | 同 new | ... | — | 未逐一验证（b3 槽含 0xFE00,0xFD00,0xC584,0x0218,0x4401,0x4002,0xF7CC 等动画/速度/spawn id 字段） | open | hd b3_4500 0x810572 |

## 4. Laser 三记录 + 附加记录（laser 状态，0x10 触发；+0x3F 非 0 时测）

- `beam1 = 0x811EF2`（P1，0x20 字节），`beam2 = 0x811F12`（P2）。代码 28B682-28B6B8：`lea $810572,a0; lea $811ef2,a1; lea $811802,a2; lea $811892,a3; lea $8103e6,a4; move.w #$1000,d0`（P2 版 28B6C8：0x810C32/0x811F12/0x811E02/0x811E92/0x810448, d0=0x800）。**old/new 同址**：old4000 beam/aura/other 与 new4000 逐字段一致（仅 0x811F00/0x811F0E 的 0x94 vs 0x96、aura+0x1A/+0x1E 的 0x94/0x14 vs 0x96/0x24 等 id 差），oldb3_4000 三记录全 0 与 b3_4000 相同。
- 字段（new4000 = old4000 除注明）：

| 名称 | old | new | 宽 | 值（new4000，按 0x10 激光） | 状态/证据 |
| --- | --- | --- | --- | --- | --- |
| beam+0x00 | 同 new | 0x811EF2/0x811F12 | word | 0x8201（0x8000|0x0200|0x0001）；game.cpp 要求 (w&0x8200)==0x8200 | verified（old4000=0x8201）；b3 全 0 |
| beam+0x02/+0x04 | 同 new | ... | word×2 | x=0x1979, y=0x14C0（alt4000 x=0x1000） | verified |
| beam+0x06 | 同 new | ... | word | 0x4E82（alt4000 0x57FB）；game.cpp: end=min(x+0x400+reach(+6), word(+0x10)) | verified |
| beam+0x08/+0x0A | 同 new | ... | word×2 | 0x0180/0x0180（=下/上边界 6px，game.cpp kLaserDown=8,kLaserUp=0xA） | verified |
| beam+0x0E/+0x1A | old 0x0094 / new 0x0096 | ... | word | 0x0096（同值两处；疑 id/伤害） | verified 值；语义 open |
| beam+0x10 | 同 new | ... | word | 0x7400（末端 x，464px 屏幕外） | verified |
| beam+0x12 | 同 new | ... | word | 0x67FB | verified 值；语义 open |
| other+H | 同 new | 0x811802/0x811E02 | 0x20 | 首字=0（不活跃）；但字段已填：+2=0x7E4F,+4=0x14C0,+6=0xFA00,+8=0xFC00,+A=0x0001,+C=0x3C18,+E=0x0820,+10=0x0400,+12=0x0C00,+14=0x0200,+16=0x0200,+18=0x0096,+1A=1,+1C=2,+1E=0x0024(old +1E=0x14) | verified（new4000/old4000）；game.cpp: (w&0x8000)&&x<0x7000 才用 |
| aura+H | 同 new | 0x811892/0x811E92 | 0x20 | 首字=0x8003（活跃）；+2=0x1179(=ship x),+4=0x14C0,+6=0xF800,+8=0xFB00,+A=0x0002,+C=0x2E20,+E=0x0828,+10=0x0C00,+12=0x0600,+14=0x0400,+16=0x0400,+18=0x0096,+1A=1,+1C=2,+1E=0x0024(old 0x14) | verified |
| 附加 A：0x811F32/0x811F52 | 同 new（xref 一致） | 0x811F32/0x811F52 | 0x20 | P1 第二 beam 侧记录：flags 0x8000,x=0x697B,y=0x14C0,+6=FA00,+8=FC00,+A=1,+C=4E54,+E=0620,+10=001E,+12=0024,+14=B7EA,+16=0003,+18=001E,+1A=0,+1C=2,+1E=0200（alt4000 同，仅 +0x14 0xB8B2） | verified（值）；语义 hypothesis；151DF4 与 811EF2 一起清零，14B756/14C202 xref |
| 附加 B：0x8112F2/0x8118F2 | xref 同结构（old 151DEE/151E36/14C1FC） | 0x8112F2/0x8118F2 | 32×0x30 | 激光按住的 32 槽（new4000 12 槽活跃：flags 0x8000/0x800A，slot0 x=0x1F0A,y=0x14C0；two_new4000 P1 12 槽、P2 14 槽；old two_old4000 同 12/14 槽；b3_4000 全 0） | verified（活跃性）；语义 hypothesis（疑激光柱/段） |

## 5. Hyper（P1 主，P2 镜像）

**old/new 同址**：hyper poke 实验 old（ohyp_*）与 new（hyp2_*）同帧同值：4510 timer 0x951(new)/0x94F(old)，rank=1, level=1, on=1, gameRank=0x48, bulletSpeed=1；4550 timer 0x915(new)/0x913(old)；4700 两者 timer 均为 0x7F7；4900 两者 timer 0，rank 0，on 0，gameRank=0x39。
代码（new B 半 / old A 半）：285A12/18466C（激活入口：`tst.w $81B63E; bne...; tst.w $81B658; beq...; and.b #$11,$8103E6; bne...; move.w #1,$81B63E; ... move.w $81B65C,d0; move.w d0,$81B654; add.w d0,$81B646; cmpi.w #$23,$81B646 (old: #$F); move.b #0,$81B64E; move.b #0,$81B64F; clr.w $81B65C; jsr 25325E`）；285AEA/184744 `subq.w #2,$81B642; bcc`；285AF2/18474C 到期清 63E/642/654/658；285B0C 起清零；2530BE/1526CC（hyper 道具拾取：`addq.w #1,$81B65C; move.w #$95F,$81B642`）；287682/1861C0（gauge 满 0x95F 处理）；24A006（ship 损失：`move.w $81B646,d0; lsr.w #2,d0; move.w d0,$81B646`，清 81B65C）。

| 名称 | old | new | 宽 | 编码 | 语义 | 状态 | 证据 |
| --- | --- | --- | --- | --- | --- | --- | --- |
| hyperGauge P1 | 同 new | 0x81B64A | word | 满 0x95F | 击杀累积；287682：满时若库存<5 且 item 未满则 0→生成道具；287678 `move.w #$95F,$81B64A` 保持；2875E2 清 0 | verified | new4000=0x34（word 读取），old4000=0x34；hyp2 4500=0x331→4510=0x33F→4550=0x361→4700=0x3B1→4900=0x60B；hyp4800=0x2FE |
| hyperRank P1 | 同 new | 0x81B646 | word | 数 | 激活时 += level（285A62）；new 上限 0x23=35（old 上限 0x0F=15，1846C2）；船损 >>2（24A00C）。hyp2 4510/4550/4700=1；4900=0（船损后） | verified（含 old） | 反汇编 + dumps |
| hyperActive P1 | 同 new | 0x81B63E | word | 0/1 | hyper 激活标志（285A30 置 1；285B0C 清 0）。实测 hyp2：4500=0，4510/4550/4700=1，4900=0；ohyp（old）4510/4700=1（P2 镜像 0x81B640=0 全程） | verified | `ram.py get hyp2_*/ohyp_* 0x81B63E` + 285A30/285B0C |
| hyperLeft/timer P1 | 同 new | 0x81B642 | word | 从 0x95F 每帧 -2 | 拾取 hyper 道具时置 0x95F（2530D0）；每帧 -2（仅当 0x8130F8 bit6=0 且 0x80392C=0）；减到负（bcc 借位）时若 81B63E 置 0x81B6FA=0x48 并清零 63E/642/654/658。hyp2：4500=0x95F(poke)→4510=0x951→4550=0x915→4700=0x7F7→4900=0；ohyp 同（0x95F→0x94F→0x913→0x7F7→0） | verified | 反汇编 285AEA/2530D0 + dumps |
| hyperLevel P1 | 同 new | 0x81B654 word / **byte 0x81B655** | word（字节低） | 数 | 本次 hyper 使用的库存数；激活时 `move.w $81B65C,d0; move.w d0,$81B654`；结束清零。hyp2 4510/4550/4700=0x0001（即 0x81B655=1），4500/4900=0 | verified | dumps + 285A56-285A5C |
| hyperOn P1 | 同 new | 0x81B658 word / **byte 0x81B659** | word（字节低） | 0/1 | 1=hyper 中。输入例程 148ED4-148F3E（old；new 对应 248ED4 附近）在消耗库存时 `move.w #$1,(a2)`（a2=0x81B658）；285A1C `tst.w $81B658` 检测；285AF2 后清零。hyp2/ohyp：4500=0，4510/4550/4700=0x0001（0x81B659=1），4900=0 | verified | dumps + 反汇编 148ED4/285A1C |
| hyperStock P1 | 同 new | 0x81B65C word / byte 0x81B65D | word | 0..5 | 持有 hyper 道具数：拾取 `addq.w #1,$81B65C`（2530CA），满 5 或 item 满 4 时 gauge 停 0x95F（28768C-28769E）；激活时 `clr.w $81B65C`（285A8A）；输入例程读 word 作 d1 并 `subq.w #1,d1`。hyp4800=0x0001（byte 0x81B65D=1）；hyp2 4500=0x0001（poke）→4510=0 | verified | dumps + 反汇编 |
| hyperMisc | 同 new | 0x81B64E byte / 0x81B64F byte | byte | 数 | 激活时清零（285A7A/285A82）；183282 old `subq.b #1,$81B64E` 计时/闪烁；28328A 重载 0x81B64F | verified 值（0）；语义 hypothesis | 反汇编 |
| hyper item 计数 | 同 new | 0x81B6E0 | word | 数 | gauge 满后生成的 hyper 道具计数（2876C6 `addq.w #1,$81B6E0`；上限 4 停 0x95F）；初始化清零（253960） | verified（代码） | 287682 反汇编 |
| P2 镜像 | 同 new（清零点见 253968） | 0x81B640(active),0x81B644(timer),0x81B648(rank),0x81B64C(gauge),0x81B650/0x81B656(level),0x81B65A(on),0x81B65E(stock) | word | — | 清空例程 253968-2539A0 逐个清 0x81B640/64C/644/650/656/65A/65E/6A0/6E2；285B3C 起为 P2 激活入口（读 0x81B65A、0x81B65E、0x81B648，上限 0x23）；2530E6 拾取 P2 道具（0x81B65E、0x81B644=0x95F）；287640 满 0x95F→0x81B64C | hypothesis（强代码证据，未做 P2 实跑激活） | 反汇编 |

**hyper 对输入/移动/rank 的影响（实跑）**：
- 触发方式：bomb 键（0x20）在 stock word（0x81B65C）非 0 时进入 hyper 激活分支（148ED4：`move.w (a1),d1; beq 148F86`，非 0 则 `subq.w #1,d1; ... move.w #1,(a2)`），不消耗 bomb（hyp 仅 poke stock 实验：4500 press 0x20 后 bombs 仍 4/4，而 bomb run 同帧 4→3）。
- 生效期 rank/bulletSpeed：hyp2 4510→4700 gameRank 0x81309E 0x38→0x48（+16=hyperRank 1×16），bulletSpeed 0x812950 0→1；old ohyp 同帧一致（0x48/1）；hyper 结束（4900）回 0x39/0。
- 船首字 +0x0001 置位（0x8001）与 on 同步（hyp2 4510-4700）。
- 船损（24A006 等）：hyperRank >>= 2、清 stock、清 81B63E/642/654/658、恢复 gameRank/bulletSpeed（hyp2 4900 与 ohyp 4900 实测）。

注（对照实验 hyp 系列：只 poke 库存/gauge 而不 poke 0x81B642）：4400 poke 0x81B65D=1 + 0x81B64A=0x95F 后，4500 按 bomb 触发激活（rank 0→1 在 4510/4600），但因 0x81B642=0，285AEA 执行 `subq.w #2,$81B642` 立即借位 → 走 285AF2 取消分支：4510/4600 见 rank=1 而 63E/642/654/658 全 0；4800 见 81B642=0x95F、81B65C=1（这是 4400 的 poke 令 gauge 满后 287682 生成道具、~4797 被拾取，2530D0 置 0x95F 加库存）、rank=0（其间船损 24A00C >>2）。该对照反证 0x81B642 必须 >0 才能维持 hyper，且 0x95F 计时起点在拾取道具时。

## 6. ships / bombs / 计数

| 名称 | old | new | 宽 | 编码 | 语义 | 状态 | 证据 |
| --- | --- | --- | --- | --- | --- | --- | --- |
| ships 剩余机 | 同 new | 0x8130BE word（低字节即 0x8130BF byte） | word(byte) | 数，0xFF=无游戏 | 新游戏 2（new4000/old4000/two_old4000=2），死亡后 1（new4500/old4500=1），再死后 0（new4990=0），无游戏 0xFF（new3650）；上限 0x14（25310E/15271C `cmpi.w #$14,$8130BE` → addq.w #1 → jsr 2878CC） | verified | ram.py get 各 dump + 反汇编 25310E |
| bombs / bombStock | 同 new | 0x81040A / 0x81040B | byte | 数 | 见 §1 +0x24/+0x25。P2 位于 ship2+0x24/+0x25=0x81046C/0x81046D（two_new5000 P2=2/2） | verified | 各 dump + 1524A8 |
| shipsLost P1/P2 | 同 new | 0x812938 / 0x81293A | word | 数 | 船损计数（24A046 `lea $812934,a1; lea $812938,a3`；24A0EA P2 `lea $812936,a1; lea $81293A,a3`） | verified（代码） | 24A046-24A052、24A0EA |
| 死亡计数（+2）| 同 new | 0x81293C / 0x81293E | word | 数 | 24A030/24A06C `addq.w #2,$81293C`（P1）/0x81293E（P2） | verified（代码）；语义 hypothesis | 24A030、24A06C |
| bombsUsed | 同 new | 0x812940 | word | 数 | 共享说明列为 bombsUsed；未单独复验本组 | hypothesis（来自共享说明） | — |
| hyper 道具上限 | — | 5 | — | — | 28768C `cmpi.w #$5,$81B65C`；287696 `cmpi.w #$4,$81B6E0` | verified（代码） | 287682 反汇编 |

**未完成的子项（open）**：
- **ship select 全局计数/选择变量**：选机 Right（3300:0x18）使 ship+0x0C 0x1520→0x1BC4、box +0x10/+0x12 互换、+0x18 0x1000→0x1200、+0x1A/+0x38 改变、attack+0x12（0x8104EA-EC）变化（diff new4000 alt4000 列 24 字节）。未定位独立的 "ship select" 全局地址（可能在 0x8104xx 菜单状态或 0x81B5xx；未做时间分辨 dump 序列）。
- **power（火力等级）**：未找到独立 power 计数器；shots+0x18 的语义未定（疑 power/伤害）。尝试过：b3 与 altb3 槽值对比（+0x18 有稳定 0x1F 与变化值）、game.cpp kShotPower 用法、244EE0 逐条反汇编（该段未读 +0x18，读 +0x02/+0x04/+0x10..+0x16）。
- **extend 计数**：仅验证 1UP 上限 0x14（25310E / 15271C）与分数阈值（共享说明 old 10M/30M、new 20M/50M）未在本组复验；未找到 extend 次数计数器地址。
- **ship+0x10..17 old/new 差异**：见 §1.4 注（old 0xC0 vs new 0x80），尚未用子弹命中实验确认是否 hitbox 差异。
- **ship+0x18/+0x1A/+0x38/+0x2E** 的确切语义，**ship 尾字段 +0x50..+0x60** 的语义，**attack 记录** 大部分字段语义，**0x8112F2/0x8118F2** 与 **0x811F32/0x811F52** 的确切用途。
- **hyper P2 激活**：未实跑（仅代码证据 285B3C/2530E6/287640/253968）。
- hyp2 中 0x81B63E 的值未单独读取确认。
