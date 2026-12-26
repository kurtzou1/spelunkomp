# confirm_final：最终需求确认（SELECT 名称 / 二周目 / 每击伤害 / 双池扫描 / HP）

本笔记记录对用户最终 10 条答复中可执行项的独立复核。证据口径：`--dump-ram` 帧号；`--poke-at F` 在 dump F+1 可见；`--ram-log` 帧 N = dump N+1；反汇编使用 4 MB 程序 dump（old A 半 `0x100000..0x1FFFFF`，new B 半 `0x200000..0x3FFFFF`）。

## 1. 名称映射（第 4 项）

- 在 old/new 上分别运行到 SELECT 界面（投币、Start、方向键切换），截图读取界面标签，并对同一时刻 dump 逐字读 `0x813084`/`0x813088`/`0x813008`：
  - `0x813084`（P1 船型）：`0`=TYPE-A（红），`2`=TYPE-B（绿）。
  - `0x813088`（P1 弹种）：`2`=Shotia（界面 SHOT），`4`=Leinyan（界面 LASER），`6`=Exy（界面 SHOT & LASER）。界面无英文人偶名，人偶名由界面顺序与 `game.cfg` 的 side_art 标签（Shotia/Leinyan/Exy）对应。
  - `0x813008` word = `(ship_index << 8) | doll_index`：观测 `0x0000`（TYPE-A+Shotia）、`0x0001`（TYPE-A+Leinyan）、`0x0002`（TYPE-A+Exy）、`0x0100`（TYPE-B+Shotia）；`0x813018` 在 1P 恒 `0xFFFF`，2P 观测 `0x0102`。
- old/new 映射一致。Shot/Laser Level（3b 与第 10 项）按用户指示忽略，不再展开。

## 2. 二周目条件（第 6 项）

### 2.1 静态（new `0x2901E0..0x2902C0`，old `0x18ECEA..0x18ED8E`）

调用链：场景表 `0x240F9A` 条目 id `0x1e` → handler `0x290BE8`；`0x290ACC` 初始化选机状态、调 `0x290B4C`（清 `0x81585C` 精灵；选机 shot 2/4/6 映射到 0/1/2 写 `0x81E0DC+0xE`），再 `290B3C jsr $2901E0(pc)`；`290B40 bcc 290B4A`，失败放音效 `d0=4`。

判定逻辑（new 地址）：

```
2901E0 tst.w $813098 ; bne fail
2901EA tst.w $80393A ; bne fail
2901F4 jsr $253A0A ; jsr $253A14
290200 if $81B63E != 0: jsr $285AF2 ; jsr $2539A2
290216 if $81B640 != 0: jsr $285C1C ; jsr $2539D6
29022C clr.w $81B6E4
290232 cmpi.w #$3,$813090 ; beq fail
29023E d0=$817F82 (beeStages)
290244 d1=$812940 (bombsUsed P1)
29024A d2=$81B49A (continued P1)
290250 d3=$812938 (shipsLost P1)
290256 lea $812948,a0 ; lea $8103E6,a1
290262 tst.w $8130BE ; bpl 29028A (P1 branch)
  P2 branch: d1=$812942, d2=$81B49E, d3=$81293A, a0=$81294A, a1=$810448
29028A tst.w d2 ; bne fail
290290 tst.w d3 ; beq set
290296 tst.w d1 ; bne check_carry
29029C move.w #$1,(a0)          ; 置位
2902A0 cmpi.w #$C,d0 ; bcc success
2902A8 cmpi.w #$2,d3 ; bls success
2902B0 cmpi.w #$3,d1 ; bls success
fail: andi #$FFFE,sr ; rts
success: ori #$1,sr ; rts
```

- 选侧：`S16(0x8130BE) >= 0` → P1，否则 P2；只评估一侧，只写 `0x812948` 或 `0x81294A`。
- 置位：`continued==0 && (shipsLost==0 || bombsUsed==0)`。
- 晋级（carry set）：`continued==0 && (beeStages>=12 || shipsLost<=2 || bombsUsed<=3)`。
- 前置门：`0x813098==0 && 0x80393A==0 && 0x813090!=3`。
- old 成功分支在 `0x18ED74` 额外按 shot 表 `0x1547B6` 重装炸弹（`move.w 0x5A(a1),d0; subq.w #2,d0; lea $1547B6,a0; adda.w d0,a0; ...`），new 无此动作。
- 全程序对 `0x812948/4A` 的引用只有本块的 `lea` 与 `move.w`，未找到读取点。

### 2.2 动态（new stage5 run）

- recipe：`--features free_play,out_of_harm,start_stage=4`，正常投币/Start/选机，Laser `3600:32000:0x10`，`SPELUNK_WATCH=812948-81294b`。
- watch 输出：`watch: 29029C writes 0001 to 812948 (cycle 9662435592)`。
- dump：20000 `bossOn=0`；26000 `bossOn=0x1701`；32000 `mode=0`、`stage=4`、`0x813090=1`、`loop2=0`、`beeStages=0`、continued P1/P2=0、shipsLost P1/P2=0、bombsUsed P1/P2=0、`0x812948=1`、`0x81294A=0`、ships P1=2/P2=0xFFFF、`bossDefeated=1`。场景变量 `0x81E116=0`、`0x81E112=1`、`0x81E114=0`。未观测到 `0x813098` 写入。

## 3. 每击伤害（第 7 项）

### 3.1 静态

- 玩家任务分派 `0x28B682`（P1）：`a0`=shots `0x810572`、`a1`=beam `0x811EF2`、`a2`=other `0x811802`、`a3`=aura `0x811892`、`a4`=ship `0x8103E6`、`d0=0x1000`、`d1=$81B63E`、`d2=$81B654`，跳 `0x244D62`；P2 对应 `0x810C32/0x811F12/0x811E02/0x811E92/0x810448`，`d0=0x800`、`d1=$81B640`、`d2=$81B656`。`0x244D62` 存 `d0->$80FA72`、`d1->$81B6E6`、`d2->$81B6E8`。
- 伤害生成 `0x254C40/0x254D06`：按 `ship+0x22`、`ship+0x5A`、`ship+0x58` 等算出索引，查 word 表 `0x24A824`（new 起 `0x96,0x98,0x9A,...`；old 表起 `0x94,...`），写入 beam `+0x0E`/`+0x1C`、aura/other `+0x18`。默认 new `0x96`=150、old `0x94`=148。
- beam：每帧 `24CE26` 将 `beam+0x1C` 复制到 `+0x0E`；hyper 时 `2453FA` 以 `+0x1C` 为底、`d5>>2` 为每级增量（`0x81309C<0` 再 >>1）按 `$81B6E8-1` 累加并写回 `+0x0E`。碰撞循环 `245420`（100 空中）/`245542`（50 地面），写者 `2454EE sub.w d5,0x18(a5)`；hyper 且 `beam+0x1A!=0` 且敌 bit1 → ×2；`$80FA7C==0 && 0x81308C==0` → ×3/4。
- aura：循环 150 敌，d5=`aura+0x18`；`$81B6E6!=0` → ×2；`0x81308C==0` → 折半；写者 `245300 sub.w d5,0x18(a5)`。
- other：循环 150 敌，d5=`other+0x18`；`0x81308C==0` → 折半；写者 `245250 sub.w d5,0x18(a5)`；帧内 `24CD0E` 写 `0x8001`、帧末 `254E28/254890` 清。

### 3.2 动态

- 常规 new run（`0x81308C=1`、hyper=0）：4000 时 `beam+0x0E`/`aura+0x18`/`other+0x18` 均 `0x96`；5000 时 `ship+0x22=2`，三路升 `0x98`。old：4000 `0x94`、5000 `0x96`。
- watch new：`245250 writes FFA2`（other，敌 HP `0x38`−`0x96`=`0xFFA2`）；`26892E writes 0x70`（敌 HP 重置）；`2454EE writes FFDA`（beam，`0x70`−`0x96`）；poke 敌 HP `0x38` 后 `245300 writes FFA2`（aura，new）。old 同 poke aura：`1449F2 writes FFA4`（`0x38`−`0x94`）。
- 结论：beam 与 aura 可分别读取（`beam+0x0E`/`beam+0x1C` 与 `aura+0x18`）；other 为第三路；三路同帧全命中同一敌人时名义总值 new `3×150=450`、old `3×148=444`（未计 hyper/`0x81308C`/敌人标志修正）。

## 4. 双池状态位扫描（第 8 项）

- 池 A `0x8171BE`（70×`0x2C`，两版共用）与池 B `0x817DC6`（10×`0x2C`，仅 new；old 恒 0）记录同构。
- 状态字 `+0x00`：bit15 活跃；bit12 `0x1000`=被 P1 吃；bit11 `0x0800`=被 P2 吃；bit7 `0x0080`=不派发；低字节 `&0x7C` 选择状态处理表。其他字段：`+0x02`/`+0x04` x/y，`+0x0A` 图号，`+0x18` 闪烁计数，`+0x1E` 类型初值，`+0x28` 状态例程指针。
- 头文件 `ReadDropPools()` 对两池逐槽解码，统计活跃槽上的 P1/P2 吃与不派发计数，并保留 `slots[]` 原始字段；`ScanDropPool()` 可单扫一池。

## 5. 主/副 HP（第 9 项）

- 只保留主 HP `0x813842`（long，满 `0x16C00`）与副 HP `0x813846`/`0x81384A`（long，初值 new `0xA000`/old `0x9000`）；`ReadBossHp()` 直接返回这三项与 `main_exhausted`。其余 Boss 相位/任务字段仅用于确认读取时机。

## 6. 口径确认（第 2、5 项）

- 第 2 项：`0x81B448` long BCD×10 = HIT 未重置前的总分峰值（链断前最高总分）；忽略旧“对应分数”字段。
- 第 5 项：Time Remain = hyper timer（`0x81B642` P1 / `0x81B644` P2 word）。
