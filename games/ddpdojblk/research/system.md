# 专题：系统状态机与设置（key = system）

> 版本列：**new** = 黑版（0x803811=1，程序在 B 半 0x200000+）；**old** = 白版（0x803811=0，程序在 A 半 0x100000+）。
> 占位符：`<工作区>` = 工作区根（DOJ），`<ROM目录>` = 只读 ROM 目录，`<临时目录>` = `.tmp/s/4c70ce2f/wf/system`（本文所有 dump / 截图 / watch 文件都在此）。
> 程序镜像：`.tmp/s/4c70ce2f/program.bin`（地址 = 文件偏移；`dis.py`/`xref.py` 用）。
> 状态：**verified** = 本组运行复现（dump/截图/watch 数值或反汇编 + 运行互证）；**hypothesis** = 有代码/字符串线索未定论；**open** = 未找到或未做完。
> 所有数值默认 16 进制；RAM 大端。

---

## 0. 结论速览（verified 条目计数见文末）

| # | 地址 | 宽 | 含义 | 状态 |
| --- | --- | --- | --- | --- |
| S1 | 0x803810 | word | 版本选择字（NVRAM 选择器）：0=old，1=new | verified |
| S2 | 0x803811 | byte | 版本字节（= 0x803810 字的低字节）：0=old，1=new | verified |
| S3 | 0x803800–0x803803 | long | 固定常数 0x36982136（电池 RAM 有效标记之一，非设置） | verified |
| S4 | 0x803804–0x803807 | long | 固定常数 0x76349621（同上，非设置） | verified |
| S5 | 0x80E3CA | word | 主模式：0x0 标题/logo/GAME OVER，0x9 机体选择与自机坠落瞬间，0x0A 游戏/演示/续关倒计时 | verified（0x18 双打值未本组复验） |
| S6 | 0x812E98 | long | demoInputs：演示脚本指针（非 0 = attract demo） | verified |
| S7 | 0x812E9C | long | 演示输入记录区指针（0x300000 / 0x300800 / 0x301000） | verified |
| S8 | 0x812E90 | word | 演示脚本播放标志（=1 播脚本；否则录输入） | verified |
| S9 | 0x812E94 | word | 当前演示脚本字节剩余帧数（倒计数） | verified |
| S10 | 0x812E96 | word | 演示脚本偏移（每读 2 字节 +2） | verified |
| S11 | 0x812E92 | byte | 当前演示输入位（位表同 `--press`） | verified |
| S12 | 0x803928 | word | attract demo 序号（0→1→2 逐轮递增） | verified |
| S13 | 0x80395A | byte | credits（投币数） | verified |
| S14 | 0x803808 | byte | 投币率/模式（coinage，0..0x12，含 FREE PLAY） | verified（代码+菜单字符串；未逐值 poke） |
| S15 | 0x803809 | byte | 1 COIN CONTINUE：0=OFF，1=ON | verified（运行 poke 0/1） |
| S16 | 0x80380A | byte | DEMO SOUND：0=OFF，1=ON | verified（菜单标签/默认）；行为=hypothesis |
| S17 | 0x80380B | byte | 投币口：0=2 CHUTES SINGLE，1=2 CHUTES MULTI，2=1 CHUTE SINGLE | verified（代码+菜单字符串） |
| S18 | 0x80380C | byte | 难度：0=EASY，1=NORMAL，2=HARD，3=VERY HARD | verified（标题 poke 0/3） |
| S19 | 0x80380D | byte | EXTEND 阈值档：0..3（表见 §4.4） | verified（标题默认/poke 1） |
| S20 | 0x80380E | byte | SHIP STOCK：0=2 机，1=3 机，2=4 机（表 [2,3,4,0,1]） | verified（poke 2 → 0x8130BE=4） |
| S21 | 0x80380F | byte | RAPID FIRE（SHOT C）：0=OFF（标题不显示 C BUTTON 行），1=FULL-AUTO | verified（标题 poke 0 + 代码） |
| S22 | 0x803824–0x803837 | 5×long | 高分分数表（BCD，与 0x81B440 同编码） | verified |
| S23 | 0x803838–0x803873 | 5×12B | 高分姓名块（3×long，低字节=字符码；首 long=0xFF 为待输入标记） | verified |
| S24 | 0x803874–0x8038B9 | 7×5×word | 高分 7 个属性数组 A0..A6（见 §5.2） | verified（A2/A3 语义=hypothesis） |
| S25 | 0x81B4AC | long | 本局下次 1UP 的分数阈值（BCD；由 0x80380D 索引表 1 拷贝） | verified（默认 + 0x80380D=3→0xFFFFFFFF） |

---

## 1. 版本开关 / 版本字节 / 电池区头 8 字节

### 1.1 0x803810（word）与 0x803811（byte）— **verified**

- 运行值（`ram.py get`）：
  - new：`new5000.bin`、`ni_new_*`、`free_new_*`：0x803810=0x00, **0x803811=0x01**（字 0x803810 = 0x0001）。
  - old：`old5000.bin`、`oldtitle_3100.bin`、`free_old_*`：0x803810=0x00, **0x803811=0x00**（字 0x803810 = 0x0000）。
  - 两版 cfg 用 `nvram_set 803810:0001`（new）/`0000`（old）切换，正是这个字。
- 代码（两版共用，A 半开机路径）：
  - `13BF14: move.w $803810,$81585C` —— 开机把版本字读入影子 0x81585C；
  - `13C0CC: move.w $81585C,$803810` 后 `13C0D6: beq $13C0E6`：字==0 → 走 old 初始化（`jsr $1413B6…` 在 A 半）；非 0 → `13C0DE: jmp $23BEEA` 进入 B 半（new）初始化。
- 0x803811 本身无绝对长字面量引用（在 program.bin 搜 4 字节 `00 80 38 11` 零命中）；它是 0x803810 字的低字节。
- old/new 两版地址相同（"同 new"）。

### 1.2 0x803800–0x803807 是 8 字节固定常数，不是设置区 — **verified**

- 两版运行 dump（new5000 / old5000 / oldtitle_3100）均为：
  `803800: 36 98 21 36 | 803804: 76 34 96 21` → long 0x803800 = 0x36982136，long 0x803804 = 0x76349621。
- 代码 `13C330: cmpi.l #$36982136,$803800` / `13C33E: cmpi.l #$76349621,$803804`，不等则 `13C382` 走"电池 RAM 无效→恢复默认"分支。它们是"电池 RAM 有效"标记。
- 结论：任务里给的 old 候选 `0x803800..0x803807` **不是** old 的设置区；old 与 new 的设置区实际是同一段 **0x803808..0x80380F**（见 §4）。

### 1.3 old 与 new 共用 0x803808–0x80380F 的双重证据

- new 代码读 0x803809/0x80380E/0x80380C/0x80380D/0x80380F：
  `288A9A: cmpi.b #$0,$803809`、`26011C: move.b $80380E,d0`、`25C230: … $80380C`、`25C258: … $80380D`、`2497AA: tst.b $80380F`。
- old 代码读同一批地址：`157D12/157D1A/157DAC`（0x803809，测试菜单）、`15F48A: move.b $80380E,d0`、`15839A/158578…`（0x80380E 显示）、`15B5A4/15B5CC/15B600`（设置显示）。
- 开机默认值拷贝：old `156540–156620` 从 ROM 0x158AA9 的字节 `01 01 02 01 00 00 01` 写 0x803809..0x80380F；new 在 ROM 0x259513 同序列。运行 dump 两版均一致：
  `803808..80380F = 00 01 01 02 01 00 00 01`（new5000 / old5000 / oldtitle_3100 相同）。

---

## 2. mode 0x80E3CA（word）— 取值表

地址两版相同（new5000 / old5000 / ni_new_* / gnew_* / gold_* 读取同一地址）。

**运行证据（帧号 = dump 的 `--dump-ram` 帧号，值为该帧之后）**

| 场景 | 帧范围（new，无输入 `ni_new_*`，每 50 帧一 dump） | mode |
| --- | --- | --- |
| 开机/标题/logo | 50 … 3350 | 0x0 |
| attract demo #1 | 3400 … 5850 | 0x0A（3400 时 0x812E98=0x239FB8） |
| 标题 | 5900 … 7500 | 0x0 |
| demo #2 | 7550 … 9950 | 0x0A |
| 标题 | 10000 … 11550 | 0x0 |
| demo #3（自机坠落一瞬） | **11600 = 0x9**，11650 … 14000 = 0x0A | 0x9→0x0A |
| 标题 | 14050 … 15650 | 0x0 |
| demo #4 | 15700 … 18150 | 0x0A |
| 标题 | 18200 … 19800 | 0x0 |
| demo #5 | 19850 … 20000 | 0x0A |

| 场景 | 帧（new，`gnew_*` 有输入流程） | mode |
| --- | --- | --- |
| 投币后标题 | 3050、3105 | 0x0 |
| Start 后机体/射击选择 | 3110 … 3800 | 0x9（持续约 700 帧直到按完选择键） |
| 游戏中（Shot 按住） | 3825 … 5025 | 0x0A |
| 自机坠落瞬间 | fine_new_5026 = 0x9，fine_new_5028 = 0x0A（5026–5027 两帧） | 0x9 |
| 残机 0 后（无币无续关） | 5050 … 5625 = 0x0A（现场剪影 + INSERT COIN，见 §4.2 续关屏） | 0x0A |
| 回到标题 | 5650 起 | 0x0 |

- old（`gold_*`，同一输入脚本）：3110–3800 = 0x9；3850–5600 = 0x0A（5050 起 0x8130BE=0xFFFF，画面同 new 的残机 0 提示）；5650 起 0x0；7250 = 0x9（attract demo 里自机坠落），7300–9700 = 0x0A，9750 = 0x0，11200 = 0x0A，13600 = 0x0，15000 = 0x0A。**old 取值与 new 相同，帧号差 ≤25 帧**。
- 续关分支（§4.2）：cont2_new_on / cont2_old_on：5000/5150/5250/5260/5400/6000/6500/7000 均为 0x0A（"PRESS START" 倒计时屏期间及按键后 mode 仍是 0x0A）；cont2_*_off（0x803809=0）：5000=0x0A → 5100 起 0x0（GAME OVER 屏），Start 起新游戏后 5260 起 0x9。
- **0x18（双打）**：仅见于共享说明（SHARED §2.3b：2P 5000 帧 mode=0x18）；本组未跑 2P，未复验 → 列 open。
- 小结：0x0 = 标题/logo/GAME OVER/无续关；0x9 = 选机及自机坠落瞬间（1–2 帧）；0x0A = 游戏、attract demo、续关倒计时屏（演示与游戏同为 0x0A，须靠 0x812E98 区分）。SHARED/头文件里"continue 时 mode=0"在本 ROM 的实测不成立：残机 0 的续关倒计时屏期间 mode 仍为 0x0A（至少 new/old 各一例）。

---

## 3. demoInputs 0x812E98 及演示相关字段

### 3.1 0x812E98（long）— **verified**
- 非 0 仅出现在 attract demo：`ni_new_3400` 0x812E98=0x239FB8（demo #1 脚本指针），`ni_new_11600` = 0x23AFB8（demo #3）。标题/游戏/续关/选机时恒为 0（ni_new_3000/3350/5900、gnew_3900/5000、cont2_* 均 0）。
- new 代码 `25C5B0–25C6D2`：`25C5D6: move.l (a0)+,$812E98`；`25C5DC: move.l (a0)+,$812E9C`；`25C5E2: move.w #$A,d0`（演示也用 mode 0x0A 建任务）。记录表 0x25C542 → 三条记录 0x25C54E/0x25C55E/0x25C56E（每记录含 d7、812E8A、812E8C、812E8E 与 812E98/812E9C 两个 long）。
- 脚本读取 `25C6A6`：`movea.l $812E98,a0; adda.w $812E96,a0; move.b (a0),d7`→0x812E94；`move.b 1(a0),d0`→0x812E92；`addq.w #2,$812E96`；`0x812E90==1` 时播脚本，否则往 0x812E9C 记录输入。
- old 对应：`15B94A / 15BA1A / 15BAC4`（同一结构）。

### 3.2 演示状态字段（均 new/old 同址）— **verified**

| 地址 | 宽 | 语义 | 运行观测（new，`ni_new_*`） |
| --- | --- | --- | --- |
| 0x812E9C | long | 演示输入记录区指针 | 3400 = 0x300000（demo #1）；11600 = 0x301000（demo #3）；标题/游戏 = 0 |
| 0x812E90 | word | 脚本播放标志 | 3400/3450/3500/4200/5000 = 1；标题 5900 = 0；11600 = 0，11650 = 1 |
| 0x812E94 | word | 当前命令剩余帧数 | 3400 = 53，3450 = 3，3500 = 23，4200 = 5，5000 = 8（随帧倒数） |
| 0x812E96 | word | 脚本偏移（字节） | 3400 = 2，3500 = 6，4200 = 236，5000 = 410；标题 = 0 |
| 0x812E92 | byte | 当前 6 位输入位 | 3400 = 0x00，3500 = 0x05（Up+Left），4200/5000 = 0x10（Shot）；与 `--press` 位表一致（0x10=Shot） |
| 0x803928 | word | demo 序号 | 3400 … 5000 = 0；5900 起 = 1；10000 = 2 |

**未解码（open）**：0x812E88（long，3400=0xC0002，3450=0x2，3500/4200/5000=0x40002）、0x812E8A/0x812E8C/0x812E8E（word，3400–5000 恒 2,2,0）、以及 0x812E9C 指向的记录区格式（0x300000/0x300800/0x301000 三块）。仅知 25C5B0–25C5E2 初始化它们，语义未验证。

- game.cpp 的 `Playing()` 判据 `Word(kMode)==0x0A && !Word(kDemoInputs) && !Word(kDemoInputs+2)`（即 0x812E98 这个 long 的两半都查）与本实测一致。

---

## 4. credits 0x80395A 与电池设置区 0x803808–0x80380F

### 4.1 credits 0x80395A（byte，old/new 同址）— **verified**

- 投币/开始（`cred_new_*` / `cred_old_*`，输入：coin 3000，coin 3100，coin 3200，Start1 3300，coin 4200）：
  | 帧 | mode | 0x80395A |
  | --- | --- | --- |
  | 2950 | 0x0 | 0 |
  | 3050（3000 投币后） | 0x0 | 1 |
  | 3150 | 0x0 | 2 |
  | 3250 | 0x0 | 3 |
  | 3350（Start 3300 后） | 0x9 | 2（-1） |
  | 4200 → 4250（4200 投币后） | 0x0A | 2 → 3 |
  | 5000 | 0x0A | 3 |
  old（`cred_old_*`）逐项完全相同。
- free_play（`--features free_play`，`free_new_*` / `free_old_*`）：2950=0、3050=0（mode 0x9）、3500=0、5000=0（mode 0x0A）——**按 Start 不给币、0x80395A 始终 0**，但游戏照常开始。两版相同。
- 续关按键消耗：cont2_new_on / cont2_old_on：5000=1，5250=1，**5260=0**（5250 Start 后扣 1 币）。
- 代码：new `23C73E–23C8E2`：先 `clr.b $80395A`（及 0x80395B/0x80395C），`cmpi.b #$1,$80380B` 分支，按 0x803808 索引表 0x23C6D2 写 0x803956/0x803957；`23D060: subq.b #1,$80395A`（Start 扣币）。old 同结构在 `13CAAA…13D3DC`。
- 0x80395B / 0x80395C 与 credits 一起清零：推测为 P2/P3 信用币计数（单人板未用）→ hypothesis。

### 4.2 0x803809（byte）1 COIN CONTINUE — **verified（运行 poke 0/1）**

- 默认值 1（两版）。测试菜单标签：表 0x25842A 按 0x803809 索引 32 字节字符串 → 0 = "OFF"，1 = "ON"（new 代码 258596–2585B0；屏幕标题 "1 COIN CONTINUE" 在 0x25840A）。
- 代码（new）：游戏结束/续关状态机 `288A80–288B52`：
  `288A9A: cmpi.b #$0,$803809; 288AA2: beq $288B52`（=0 直接跳去 GAME OVER）；=1 才检查 `25FE00`（`tst.w $813142` 且 `cmpi.w #$FFFF,$81308E` → 置位 carry）；carry 置位走 288AB0（接受续关），清零走 288ADA（倒计时等待：2 秒倒计 `0x4(a5)` 每 60 帧减 1、`0x5(a5)` 每帧减 1）。old 对应 `15F6B6 / 15F9E8 / 260114` 一带的 0x813142 引用。
- 运行实验（new 与 old 各做 off/on 两版，输入：coin 2950?+Start 3100 + Shot 3600:1200:0x10，死亡约 5026；另 4800 投 1 币，5250 按 Start1 6 帧）：`cont2_new_on / cont2_new_off / cont2_old_on / cont2_old_off`（dump 5000–7000，截图 5150/5400/6000）：
  | 量 | cont2_new_on | cont2_new_off | cont2_old_on | cont2_old_off |
  | --- | --- | --- | --- | --- |
  | 0x803809（由 poke 设定） | 1 | 0 | 1 | 0 |
  | 5000 mode | 0x0A | 0x0A | 0x0A | 0x0A |
  | 5100 mode | 0x0A | **0x0** | 0x0A | **0x0** |
  | 5100 截图 | "PRESS START" 倒计时 **8** | "GAME OVER" | "PRESS START" 倒计时 8 | "GAME OVER" |
  | 5250 时 0x80395A | 1 | 1 | 1 | 1 |
  | 5260 时 0x80395A | **0** | 0 | **0** | 0 |
  | 5260 mode | 0x0A | **0x9**（Start 起新游戏→选机） | 0x0A | **0x9** |
  | 0x81308E @5100 | 0xFFFF | 0xFFFF | 0xFFFF | 0xFFFF |
  | 0x8130D2 @5100 | 1 | 1 | 1 | 1 |
  | 0x8130D2 @5250 | 1 | 0 | 1 | 0 |
  | 0x813142 @5260 | **1** | 0 | **1** | 0 |
  | 0x8130BE @5100–7000 | 0xFFFF | 0xFFFF | 0xFFFF | 0xFFFF |
  | 0x81B49A @5100–7000 | 0 | 0 | 0 | 0 |
- 结论（verified）：
  - 0x803809=0：残机耗尽后直接 GAME OVER（mode 0），Start（有币）直接开新游戏（mode 0x9）。
  - 0x803809=1：残机耗尽后出现 "PRESS START" 续关倒计时屏（mode 保持 0x0A，0x81308E=0xFFFF 表示"无人存活"：`25FD94–25FDCE` 由存活人数−1 写入；0x8130D2=1 为"可续关请求"）；倒计时内按 Start 且 carry 置位（0x813142==0 && 0x81308E==0xFFFF）→ 扣 1 币、0x813142 0→1（=续关计数；`26035A: addq.w #1,$813142` 在玩家任务 mode 6 处理器；`260112: subq.w #1,$813142` 在 mode 2 新机处理器）、`288B22–288B2C: jsr $25FF38(d0=玩家, d1=8)` 把玩家任务 mode 写 8（0x8130FA=8 仅一帧瞬态，随后回 0）。
  - 默认无币无按键：mode 0x0A 持续到 5625 帧，5650 帧回 0x0（约 600 帧倒计时结束后 GAME OVER；`gnew`/`gold` 各一例，两版一致）。
- **open**：本次实验里续关被接受后 1750 帧内自机没有复活（0x8130BE 仍 0xFFFF、0x8103E6=0、0x81B49A 仍 0、0x813142 停在 1、mode 0x0A，截图 5400/6000 为冻结现场 + INSERT COIN）。静态看复活要经过玩家任务 mode 2（`26010E`→`260112` 才把船数从表 0x2600CE 写回 0x8130BE 并 `subq #1,$813142`），但本实验未到达。可能原因：还需再按 Start / 需要更多币 / 倒计时未结束（倒计时在 0x4(a5)，未直接定位其内存）。列为 open。
- 附：0x813142（word，续关已用计数，`25FE00` 判据）、0x81308E（word，存活人数−1，0xFFFF=全灭）、0x8130D2（word，续关请求标志，`25FD82` 置 1、`25FD8C` 清 0、`2607B2/2607DA` 读取）为本次顺带确认的辅助字段（verified：运行值 + 代码）。

### 4.3 设置区逐字节表（old/new 地址相同；宽 1 字节）

| 地址 | 名称 | 取值 | 默认 | old 地址 | 状态 |
| --- | --- | --- | --- | --- | --- |
| 0x803808 | COINAGE（投币率） | 0..0x12：0–8 = "1 COIN 1..9 CREDITS"；9–16 = "2..9 COINS 1 CREDIT"；0x11 = "2 COINS START"；0x12 = "FREE PLAY" | 0 | 同 new | verified（菜单字符串表 0x2581AA +0x20*v；`258540–258558` 按 0x803808 取串；`258560: cmpi.b #$11,$803808` 特判；23C6D2/23C73E 信用币计算按它索引；未逐值 poke 运行） |
| 0x803809 | 1 COIN CONTINUE | 0=OFF，1=ON | 1 | 同 new | verified（运行，见 §4.2） |
| 0x80380A | DEMO SOUND | 0=OFF，1=ON | 1 | 同 new | 地址/标签 verified（`2585B8–2585D2` 表 0x25842A；`1565A6`）；"静音演示"行为 hypothesis（headless 未测音频） |
| 0x80380B | 投币口 / CHUTE | 0="2 CHUTES SINGLE"，1="2 CHUTES MULTI"，2="1 CHUTE SINGLE" | 2 | 同 new | verified（`2585DA–2585F4` 表 0x25846A；`23C73E: cmpi.b #$1,$80380B` 分支；未运行 poke） |
| 0x80380C | DIFFICULTY | 0=EASY，1=NORMAL，2=HARD，3=VERY HARD | 1 | 同 new | verified（标题 poke，§4.4） |
| 0x80380D | EXTEND | 0..3（阈值档，表见 §4.4） | 0 | 同 new | verified（标题默认/poke 1，§4.4） |
| 0x80380E | SHIP STOCK | 0=2，1=3，2=4（ROM 表 [2,3,4,0,1]） | 0 | 同 new | verified（poke 2 → 0x8130BE=4，§4.4） |
| 0x80380F | RAPID FIRE (SHOT C) | 0=OFF（标题不显示 "C BUTTON FULL-AUTO" 行），1=ON（显示 FULL-AUTO） | 1 | 同 new | verified（标题 poke 0；`2497AA: tst.b $80380F; beq …; btst #6,0x18(a6); … bchg #4,0x1(a6)`；old 同 148E5E） |

（0x803808..0x80380F 默认字节两版实测均为 `00 01 01 02 01 00 00 01`：new5000 / old5000 / oldtitle_3100。）

### 4.4 设置项的静态表与运行时验证

**难度 0x80380C（verified）**
- 代码 new：`25C230`（标题用 0x80380C → 指针表 0x25C042 显示 EASY/NORMAL/HARD/VERY HARD；测试菜单字符串 0x2589C5 EASY / 0x2589E6 NORMAL / 0x258A06 HARD / 0x258A26 VERY HARD，另有 0x258911 "GAME CONFIGURATION" 菜单：1.DIFFICULTY 2.EXTEND 3.SHIP STOCK 4.RAPID FIRE (SHOT C)）；`25C258`（0x80380D）。
- 难度影响 rank（`2608A0–2608D2`）：`tst.w $803926` 时强制 d0=1；表 0x260896 words `[0xFFFF, 0, 1, 2]` → 0x813160；指针表 0x260886 longs `[0x26086E, 0x260874, 0x26087A, 0x260880]` → 0x81315C；`2608D2: movea.l $81315C,a0; move.w $813092,d2; move.b 0(a0,d2),d1` 用于关卡起始 rank。
- 运行（标题截图，new）：默认 0x80380C=1 → "RANK: NORMAL"（ni_new_2800.png / crop_new_title.png）；`--poke-at 2000:0x80380C:0x3:1` → "RANK: VERY HARD"（titlepoke_new.png / titlepoke_new_crop.png）；`--poke-at 2000:0x80380C:0x0:1` → "RANK: EASY"（ship4_title.png / ship4_title_crop.png）。2=HARD 未单独截图（按测试菜单串顺序与表值推得）→ hypothesis。
- old：标题默认同样 "RANK: NORMAL"（oldtitle_2900.png / crop_old_title.png）；old 代码 `15B5A4` 从 0x80380C 取显示、`158318` 等。

**扩展 0x80380D 与阈值表（verified）**
- ROM 表（long，BCD，单位=10 分；与 0x81B4AC 同）：
  | 表 | new 地址 | new 值（档 0..3） | old 地址 | old 值（档 0..3） |
  | --- | --- | --- | --- | --- |
  | 1ST（1UP 阈值） | 0x2883FE | 0x02000000, 0x06000000, 0x00700000, 0xFFFFFFFF = 20M, 60M, 7M, 无 | 0x186F3C | 0x01000000, 0x05000000, 0x00500000, 0xFFFFFFFF = 10M, 50M, 5M, 无 |
  | 2ND 增量 | 0x28840E | 0x03000000, 0x06000000, 0x01100000, 0xFFFFFFFF = 30M, 60M, 17M, — | 0x186F4C | 0x02000000, 0x05000000, 0x01500000, 0xFFFFFFFF = 20M, 50M, 21M, — |
- 代码：new `286FA6–286FD8`：`设置×4 → 表 0x2883FE 的 long → 0x81B4AC / 0x81B4B0`（另有 0x81B4B4/0x81B4B6）；old `185AE4–185B16` 表 0x186F3C。
- 标题显示（运行截图，crop_*）：new 默认（0x80380D=0）：**"1ST 20000000PTS / 2ND 50000000PTS"**；old 默认："1ST 10000000PTS / 2ND 30000000PTS"。new poke 0x80380D=1：**"1ST 60000000PTS / 2ND 120000000PTS"**。可见 **2ND = 表1 + 表2**（20M+30M=50M；60M+60M=120M；old 10M+20M=30M 同式）→ verified。
- 运行值：`0x81B4AC` = 表1[档]：ext_new10_4400 / ext_new20_4400（new，默认档 0）= 0x02000000；ext_old10_4400 = 0x01000000；ext_old10off_4400（`--poke-at 4400:0x80380D:0x3:1`）= 0xFFFFFFFF（无 1UP）。0x81B4B0 = 0、0x81B4B6 = 0（上述 dump）；0x81B4B4 在 old 档 3 时为 0xC，其余 0 → 语义未解（open）。
- 说明：`ext_new10/ext_new20/ext_old10` 三个运行的 dump 中 0x80380D 始终是 0（应在开机默认值覆盖前 poke 了），只能用作"默认档行为"证据；档位对阈值/标题的因果由 `titlepoke_new`（0x80380D=1）与 `ext_old10off`（档 3）成立。
- 未开：扩展奖励的实际发放条件（把 0x81B440 直接 poke 到阈值以上未触发 1UP 奖励，可能奖励检查在加分例程内）→ open。

**船数 0x80380E（verified）**
- 代码 new `26011C–26012A`：`move.b $80380E,d0; add.w d0,d0; lea $2600CE(pc),a1; adda.w d0,a1; move.w (a1),(a0)`（a0 = 0x8130BE）；表 0x2600CE = words `[2, 3, 4, 0, 1]`；old `15F48A–15F498` 表 0x15F43C = `[2, 3, 4, 0, 1]`（同值）。
- 运行：`ship4` 运行（`--poke-at 2000:0x80380E:0x2:1`）→ 3900 帧 `0x8130BE = 4`（默认档 0 时 new5000/gnew 中为 2）；`0x8130BC = 1`（推测为 P2 的船数槽，未验证）。档 1 未单独跑（表值 3）→ hypothesis。
- 表里档 3→0、档 4→1 的用途不明（可能给测试/特殊模式）→ open。

**RAPID FIRE 0x80380F（verified）**
- 标题：默认 1 → 显示 "C BUTTON FULL-AUTO"；`--poke-at 2000:0x80380F:0x0:1` → 该行消失（titlepoke_new_crop.png）。
- 代码 new `2497AA`：`tst.b $80380F; beq …; btst #6,0x18(a6); … bchg #4,0x1(a6)`；old `148E5E`。语义：C 键连射（全自动）开关。实际按键连射行为未做 press 实验（open）。

---

## 5. 高分表 0x803824–0x8038BA（150 字节 = 0x96）

两版区间相同（game.cfg `score_table = 803824-8038BA`，CRC 5e845191；old 与 new 结构/初值不同但布局一致）。**布局（verified）**：

### 5.1 分数 + 姓名

| 区间 | 条目 | 编码 | new 默认 | old 默认 |
| --- | --- | --- | --- | --- |
| 0x803824 + 4i（i=0..4，共 20B） | 分数（long） | BCD，与 0x81B440 同编码（显示值 = BCD×10） | 0x01182223, 0x00846001, 0x00816579, 0x00775305, 0x00699653 | 0x00729671, 0x00728094, 0x00719354, 0x00704468, 0x00694352 |
| 0x803838 + 12i（i=0..4，共 60B） | 姓名块（3×long） | 每 long 低字节 = 字符码（字体码，非 ASCII）；首 long = 0x000000FF 表示"新上榜待输入姓名" | i0=(0x38,0x48,0x0C)，i1=(0x28,0x58,0x48)，i2=(0x20,0x48,0x38)，i3=(0x20,0x30,0x28)，i4=(0x28,0x30,0x4C) | i0=(0x60,0x0C,0x5C)，i1=(0x58,0x4C,0x34)，i2=(0x34,0x00,0x20)，i3=(0x34,0x00,0x2C)，i4=(0x1C,0x00,0x4C) |

（默认值来自 new5000.bin / old5000.bin；初始化写者见 §5.4。）

### 5.2 属性数组（7 组 × 5 word，按名次 i 索引；A_k[i] = 基址 + 2i）

| 槽 | 基址 | 来源记录字（第 1 位 / 第 2 位） | 语义 | 证据 |
| --- | --- | --- | --- | --- |
| A0 | 0x803874 | 0x813098 / 0x81309C | 循环周目（loop） | 插入例程 287D7A→0x803876；默认全 0；watch 287D5E 移位 |
| A1 | 0x80387E | 0x813092 / 0x813094 | 关卡（0 起） | 287D7C→0x803880；新上榜实测 A1[1]=0（stage 0） |
| A2 | 0x803888 | 0x813084 / 0x813086 | 自机类型（0..2；P2 用 0x813086） | 287D80→0x80388A；实测 A2[1]=0 且 0x813084=0（hypothesis：0/1/2=A/B/C） |
| A3 | 0x803892 | 0x813088 / 0x81308A | 射击方式（实测 0x813088=2 时 A3=2；默认表出现 4、6 → 2/4/6 = SHOT/LASER/EXPERT 的假设） | 287D84→0x803894；hypothesis（值对应未逐一验证） |
| A4 | 0x80389C | 0x81B632 / 0x81B634 | MAX HIT（chainBest，BCD word） | 287D88→0x80389E；实测 0x81B632=0x29 → A4[1]=0x29 |
| A5 | 0x8038A6 | 0x81B49A / 0x81B49E | 是否续关（continued，word） | 287D8C→0x8038A8；实测 0x81B49A=0 → A5[1]=0 |
| A6 | 0x8038B0 | 0x81B44C / 0x81B44E | 排序/附加键（word；用途未完全解明） | 287D0E 写 0x8038B2；默认全 0 |

### 5.3 写入流程（verified：watch + 代码）

- 记录来源（new `287BD2–287CEC`）：+0 0x813098（loop），+2 0x813092（stage；0x81309A≠0 时强制 1/5），+4 0x813084（P2 0x813086），+6 0x813088（P2 0x81308A），+8 0x81B632（P2 0x81B634），+A 0x81B49A（P2 0x81B49E），另 d5 = 0x81B44C/0x81B44E，d7 = 分数 0x81B440/0x81B444，d6 = 0xFF/0xFE。
- 插入例程 new `287CEE–287D94`（helper `287D96` 从 0x803838/0x8038BA 反向扫描比较 (A6 word, 分数 long)）：
  - 名牌块后移 12 字节：`287D1C–287D28`；数组后移：`287D5E–287D72`（每个 A_k 一个写点）；写新记录：`287D7A / 287D7C / 287D80 / 287D84 / 287D88 / 287D8C`（A0..A5）与 `287D0E`（A6）；
  - 新姓名块首 long 置 0xFF：`287C7E: move.l d6,(a4)`；
  - old 同结构：`18683E–1868CA`，0xFF 写者 `1867BC`。
- 姓名输入（new `28F6E2–28F758` 找 0xFF 块，`28F7C8` 匹配）：`28F628` 把 0xFF 清 0（写 0x803844），`28F5F2` 预填 0x70 到 0x803848/0x80384C（2、3 字符位）；old：`18E10A`、`18E0D4`。
- 排名显示（new `25B58C–25B982`）：读分数与 A2/A3/A4/A5/A6 数组渲染分数/MAX HIT/续关标记等。
- 初始化：
  - 两版共用的 A 半开机路径 `186F6A–187018` 先写一套默认（分数=old 默认 0x729671…；A6 清 0 `186F88`；名字 `186F9C/9E/A0`；A4 `186FB4`；A2 `186FC8`；A3 `186FDC`；A5 `186FF0`；A0 `187004`；A1 `187018`）——周期 ≈ 5.46M（watch：hs2_new.watch 前 55 行）。
  - new 版自己的初始化 `28841E–2884E0`（分数 `28842C` 写 new 默认 0x1182223…；`28844A` A6；`28845E/460/462` 名字；`288476` A4；`28848A` A2；`28849E` A3；`2884B2` A5；`2884C6` A0；`2884DA` A1），实测在周期 478–480M 执行（watch hs_new.watch / hs2_new.watch），把默认表覆盖成 new 值（new5000 最终值）。old 运行只有 186F6A 一套（`hs_old.watch`）。

### 5.4 上榜实验（verified，new 复现 + old 一次）

- 复现命令（new，得分 0x01006400 插入第 2 名）：
  ```sh
  T=.tmp/s/4c70ce2f
  SPELUNK_WATCH=803824-8038ba SPELUNK_WATCH_REPORTS=60 timeout 120 "$T/build/spelunk-headless" \
    --game "$T/repo/games/ddpdojblk/game.cfg" --roms <ROM目录> --frames 6200 --cpu interpreter \
    --system 3000:6:4 --system 3100:6:0x10 \
    --press 3300:6:0x10 --press 3400:6:0x10 --press 3500:6:0x10 --press 3600:1200:0x10 \
    --poke-at 4300:0x81B440:0x1002001:4 \
    --dump-ram 4950:"$T/wf/system/hs2_new_4950.bin" --dump-ram 5060:"$T/wf/system/hs2_new_5060.bin" \
    --dump-ram 5200:"$T/wf/system/hs2_new_5200.bin" --dump-ram 6200:"$T/wf/system/hs2_new_6200.bin"
  ```
  - 4950（死前）：表仍默认，0x81B440=0x1006400；5060（自机坠落 5026 之后，0x8130BE=0xFFFF）：表变为 `[0x1182223, 0x1006400, 0x846001, 0x816579, 0x775305]`，name1[0]=**0xFF**，arr[1]（A0..A6）= `0, 0, 0, 2, 0x29, 0, 0`；6200 仍保持（姓名未输入，0xFF 标记仍 0）。
  - 说明：分数 0x1006400 是 poke 0x81B440=0x1002001 后继续射击增长所得；插入发生在 4950→5060 之间（死亡瞬间，即 0x9→0xA 之后）。上表其它 4 条被整体后移。
- 另一次（旧文件 `hs_new_*` / `hs_old_*`，9000 帧）：new 插入 0x1002001 到第 2 名（watch `287D0C` 写 0x803828、`287D00/287D04/287D1C/287D20/287D24/287D5E/287D62/287D66/287D6A/287D6E/287D72/287D7A–287D8C`、`287C7E` 写 0xFF），姓名输入 `28F628`（0→0x803844）与 `28F5F2`（0x70→0x803848/84C），`hs_new_8000.bin` 中 name1=[0, 0x70, 0x70]；old 插入 `18683E–1868CA` + `1867BC`（0xFF→0x803838），姓名输入 `18E10A`/`18E0D4` 在 8000 帧之后（`hs_old_8000.bin` 仍为 0xFF，watch 周期 2710M）。
- 低分不插入：默认表第 5 名为 new 0x699653 / old 0x694352；未做 "低于第 5 名" 的失败例（open，影响很小）。

---

## 6. open / 未完成

1. **续关接受后的复活**未在 1750 帧内发生（§4.2）：自机未重生、0x813142 停在 1、0x81B49A 仍 0；可能需再按 Start、更多币，或倒计时结束；status = open。
2. 0x80E3CA = **0x18（2P）** 仅来自 SHARED，本组未跑 2P（open）。
3. **扩展奖励发放**：直接把 0x81B440 poke 过阈值没有触发加命（奖励检查应在加分例程内）；0x81B4B0 / 0x81B4B4 / 0x81B4B6 语义未解（old 档 3 时 0x81B4B4=0xC）（open）。
4. 0x80380E 表值 3→0、4→1 的用途；0x80380E=1（3 机）未单独跑（hypothesis/open）。
5. 0x80380C=2（HARD）未单独截图（按菜单串顺序推断）；0x80380A（DEMO SOUND）、0x80380B（CHUTE）、0x803808（COINAGE）未做行为级 poke；0x80380B/0x803808 的具体计币语义未逐值验证（hypothesis）。
6. 0x80395B / 0x80395C（与 credits 一起清零，疑 P2/P3 币数）未验证（hypothesis）。
7. 0x812E88 / 0x812E8A / 0x812E8C / 0x812E8E 及 0x812E9C 记录区格式（0x300000/0x300800/0x301000）未解码（open）。
8. A2（0x813084）/A3（0x813088）的"机体/射击方式"值映射（0/1/2；2/4/6）只做了 2→A3=2、0→A2=0 两点 + 默认表里的 4/6 线索（hypothesis）；A6（0x81B44C）语义未解（open）。
9. 高分表"分数低于第 5 名不插入"的负例未跑；姓名输入界面未做按键实验（仅 watch 记录了默认预填 0x70）（open）。

---

## 7. 复现命令清单（全部用 `--cpu interpreter`）

```sh
T=.tmp/s/4c70ce2f; W="$T/wf/system"   # <临时目录>
# 新版基线（§2/§4 默认 settings/mode/version）
timeout 120 "$T/build/spelunk-headless" --game "$T/repo/games/ddpdojblk/game.cfg" --roms <ROM目录> \
  --frames 5000 --cpu interpreter --system 3000:6:4 --system 3100:6:0x10 \
  --press 3300:6:0x10 --press 3400:6:0x10 --press 3500:6:0x10 --press 3600:1200:0x10 \
  --dump-ram 5000:"$W/new5000.bin" --shot 5000:"$W/new5000.png"
# 旧版基线
timeout 120 "$T/build-old2/spelunk-headless" --game "$T/cfg/ddpdojblk-old.cfg" --roms <ROM目录> \
  --frames 5000 --cpu interpreter --system 3000:6:4 --system 3100:6:0x10 \
  --press 3300:6:0x10 --press 3400:6:0x10 --press 3500:6:0x10 --press 3600:1200:0x10 \
  --dump-ram 5000:"$W/old5000.bin" --shot 5000:"$W/old5000.png"
# 无输入 long run（mode/demo，每 50 帧 dump；ni_new_50..20000.bin，400 个）
timeout 120 "$T/build/spelunk-headless" --game "$T/repo/games/ddpdojblk/game.cfg" --roms <ROM目录> \
  --frames 20000 --cpu interpreter $(for f in $(seq 50 50 20000); do printf -- '--dump-ram %d:%s/ni_new_%d.bin ' $f "$W" $f; done)
# 旧版无输入标题（oldtitle_2900.png / oldtitle_3100.bin）
timeout 120 "$T/build-old2/spelunk-headless" --game "$T/cfg/ddpdojblk-old.cfg" --roms <ROM目录> \
  --frames 3100 --cpu interpreter --dump-ram 3100:"$W/oldtitle_3100.bin" --shot 2900:"$W/oldtitle_2900.png"
# 续关 poke 实验（new；off 用 0x0；old 换 build-old2+old cfg；dump/shot 帧 5000..7000）
timeout 120 "$T/build/spelunk-headless" --game "$T/repo/games/ddpdojblk/game.cfg" --roms <ROM目录> \
  --frames 7500 --cpu interpreter --system 3000:6:4 --system 3100:6:0x10 \
  --press 3300:6:0x10 --press 3400:6:0x10 --press 3500:6:0x10 --press 3600:1200:0x10 \
  --system 4800:6:4 --system 5250:6:0x10 --poke-at 2000:0x803809:0x1:1 \
  --dump-ram 5000:"$W/cont2_new_on_5000.bin" --shot 5150:"$W/cont2_new_on_5150.png" \
  --dump-ram 5260:"$W/cont2_new_on_5260.bin" --shot 5400:"$W/cont2_new_on_5400.png"
# 标题设置 poke（new，§4.4）
timeout 120 "$T/build/spelunk-headless" --game "$T/repo/games/ddpdojblk/game.cfg" --roms <ROM目录> \
  --frames 2950 --cpu interpreter --poke-at 2000:0x80380C:0x3:1 --poke-at 2000:0x80380F:0x0:1 \
  --poke-at 2000:0x80380D:0x1:1 --dump-ram 2950:"$W/titlepoke_new.bin" --shot 2900:"$W/titlepoke_new.png"
# 船数 poke（new：0x80380C=0, 0x80380E=2 → 3900 帧 0x8130BE=4）
timeout 120 "$T/build-spelunk-headless" --game "$T/repo/games/ddpdojblk/game.cfg" --roms <ROM目录> \
  --frames 5000 --cpu interpreter --poke-at 2000:0x80380C:0x0:1 --poke-at 2000:0x80380E:0x2:1 \
  --system 3000:6:4 --system 3100:6:0x10 --press 3300:6:0x10 --press 3400:6:0x10 \
  --press 3500:6:0x10 --press 3600:1200:0x10 --shot 2900:"$W/ship4_title.png" \
  --dump-ram 3900:"$W/ship4_3900.bin" --dump-ram 5000:"$W/ship4_5000.bin"
# 高分上榜（new，§5.4；命令见 §5.4 正文）
# 静态
python3 -I "$T/tools/dis.py" "$T/program.bin" 288A60 80      # 续关状态机
python3 -I "$T/tools/dis.py" "$T/program.bin" 25FD94 70      # 存活人数-1 / 25FE00 判据
python3 -I "$T/tools/dis.py" "$T/program.bin" 2600CE 10      # 船数表附近
python3 -I "$T/tools/dis.py" "$T/program.bin" 287D00 60      # 高分插入/移位
python3 -I "$T/tools/dis.py" "$T/program.bin" 28841E 50      # 高分初始化（new）
python3 -I "$T/tools/dis.py" "$T/program.bin" 13C330 20      # 电池 magic 校验
python3 -I "$T/tools/dis.py" "$T/program.bin" 13BF14 8       # 版本字读入
python3 -I "$T/tools/dis.py" "$T/program.bin" 13C0CC 12      # 版本字写回/分支
```

## 8. 证据文件索引（均在 `.tmp/s/4c70ce2f/wf/system/`）

- 基线/无输入：`new5000.bin/png`、`old5000.bin/png`、`ni_new_50..20000.bin` + `ni_new_*.png`、`oldtitle_2900.png`、`oldtitle_3100.bin`、`crop_new_title.png`、`crop_old_title.png`
- 游戏流程：`gnew_*.bin`（443 个，3050–16000）、`gold_*.bin`（317 个）、`fine_new_4260..5030.bin`（逐帧，含 5026/5027=0x9）
- 投币/free_play：`cred_new_*`、`cred_old_*`、`free_new_*`、`free_old_*`
- 续关：`cont2_new_on_*`、`cont2_new_off_*`、`cont2_old_on_*`、`cont2_old_off_*`（dump 5000–7000，png 5150/5400/6000）
- 设置 poke：`titlepoke_new.*`、`ship4_*`、`ext_new10_*`、`ext_new20_*`、`ext_old10_*`、`ext_old10off_*`（及各自 .log）
- 高分：`hs_new.watch`（158 行，含 new 初始化 28842C…、插入 287D…、姓名 28F6…）、`hs_old.watch`（114 行，old 初始化 186F6A…、插入 18683E…、姓名 18E10A…）、`hs2_new.watch`（启动期 watch）、`hs_new_*.bin/png`、`hs_old_*.bin/png`、`hs2_new_*.bin/png`
