# METHOD.md：ddpdojblk 工作 RAM 地址地图的探索与验证方法

本文说明 `ADDRESSES.md` / `STATE.md` 里的每条地址与数值**是怎么得到、怎么复核、怎么复现**的：headless 工具与确定性 recipe、old/new 两套 harness、RAM diff、poke 扰动、xref/反汇编静态佐证、独立复核流程、复现命令（相对路径 / 占位符），以及已知限制与教训。

- **占位符**：`<工作区>`、`<ROM目录>`、`<临时目录>`；本文不写本机绝对路径。
- **`$T`**：会话临时目录，研究时为 `.tmp/s/4c70ce2f`（工作区根下）。所有 dump / 截图 / 存档 / 日志 / 脚本都落在 `$T/wf/<组名>/` 下。
- **帧号**：一律 `--dump-ram` 帧号（post-frame）；`--poke-at F` 的结果在 dump F+1；`--ram-log` 帧 N = dump N+1。
- **事实来源**：`research/` 下 20 份笔记（10 个 key × `{<key>.md, <key>.verify.md}`）；以 `.verify.md` 为准。
- **安全边界**（研究期间遵守，复现时也请遵守）：禁止修改 `$T/repo*`、`$T/cfg`、`$T/tools`、`$T/build*`；写别人的组目录；访问网络；运行 git；读取或打印 token.txt；在交付物里写本机绝对路径。

---

## 1. 总体流程

```
需求：system / player / scoring / entities / boss / tables 六个主题
  ├─ 6 个发现组（discovery，每组 ~25 分钟预算）→ research/<key>.md
  ├─ 6 个独立复核组（verify，每组 ~15 分钟）→ research/<key>.verify.md
  │     （不采信发现笔记：重跑 + 逐字节 cmp + 重读反汇编 + 扰动 + 版本核对）
  ├─ 缺口分析（triage）：找 rejected / inconclusive / open 与矛盾 → 追加 4 个专题组
  │     gap1_boss_data（Boss 数据）
  │     gap2_continue_flow（续关流程）
  │     gap3_player_2p（2P 镜像、判定边界、帧奇偶门控）
  │     gap4_bee_pool（蜜蜂掉落池与按键位图）
  │     → 各自 <key>.md + <key>.verify.md
  └─ 写作：ADDRESSES.md（全表）、ddpdojblk_state.h + tests/（只读头文件）、
           STATE.md / METHOD.md / README.md（使用文档）
        → 门禁：C++20 编译 + 单测 + grep 无本机绝对路径
        → 独立评审 + 修订 → 发布
```

**每条结论的固定要素**：地址 + 宽度/字节序 + old/new 归属 + 状态 + 证据（确切命令或代码地址 + 多个帧观测）。没有证据的不写，找不到就写 `open`。

**状态词汇**（`ADDRESSES.md` §0.3）：`verified`（独立复核已重跑/重读确认）→ `verified（仅静态）` → `hypothesis` → `inconclusive` → `open`；`rejected` 是复核否定的条目（集中列 `ADDRESSES.md` §9，**不得**再引用）。
**只有 verified 进入确定读取路径**（`STATE.md` 正文、`ddpdojblk_state.h`）；hypothesis / open / inconclusive 集中列在 `ADDRESSES.md` §8 与 `STATE.md` §10。

**复核计数**（来自各 verify 小结，`ADDRESSES.md` §0.3）：system confirmed 11 组 / rejected 8 条；player 30+ / 20；scoring 16 / 5；tables 17 组 / 5；entities 12 组 / 10；boss 14 / 7；gap1 15 / 7；gap2 15 / 4；gap3 15 / 3；gap4 16 / 9（含 N1–N6 轻微）。

**复核改写了什么（代表性例子）**：

| 发现笔记的写法（曾标 verified） | 复核后的结论（以 verify 为准） |
| --- | --- |
| `0x80395B`/`0x80395C` 是 P2/P3 信用币 | 都是影子缓存（`0x80395B` 是 `0x803958` 的影子，`0x80395C` 是 `0x80395A` 的影子）；不是币数（system R1） |
| 续关屏时 mode 变 0 | 续关屏全程 `0x80E3CA=0x000A`（gap2） |
| `0x81B448` 是 P2 得分副本 | 是“本局最高分候选”（跨 P1/P2 取大，只增不减）（scoring） |
| `0x810416`（ship+0x30）是火力 | 每帧清零的卷轴推回修正量，全部实跑恒 0；不是 power（gap3 C6） |
| old 设置区可能在 `0x803800`–`0x803807` | old 与 new 同址 `0x803808`–`0x80380F`（system） |
| 续关“再按 Start 复活” | 触发键是 P1 位 `0x10`（游戏内 Laser，续关判定 `0x70` 掩码内的键；**Start 的 `0x8000` 不在掩码内**）；真 Start 按住 30 帧到 7000 仍不复活（gap2 R2） |
| Boss 副部件 HP `0x813846`/`0x81384A` “Stage 0 全程 `0xFFFFFFFF`” | 初值 new `0xA000` / old `0x9000`，前期递减到 −1（gap1 R1） |
| `0x81B5C0` 用 4 字节读（`--width 4 --bcd`）得 `0xB4`/`0xF0` | 那是把相邻 `0x81B5C2` 合进来的结果；槽是 width 2 的二进制 word 0..0x38（scoring C7） |
| `0x8103F6..` 判定框“全 dump 恒定” | 实际按版本/船型不同（new/old P1/P2 四套值，见 `ADDRESSES.md` §3.1） |
| `0x817F82` 的门控 `>= 0x0C` | 门槛在二周目判定块 `2902A0 cmpi.w #$C,d0`，不是蜂槽代码；蜂槽侧只做 `addq.w #4`（gap4 C15） |

---

## 2. 确定性 headless 运行

### 2.1 工具、二进制与目录

| 名称 | 路径（相对工作区） | 用途 |
| --- | --- | --- |
| new 二进制 | `$T/build/spelunk-headless` + `$T/repo/games/ddpdojblk/game.cfg` | new（黑版）：全部特性 |
| old（vanilla） | 任意 `spelunk-headless` 二进制 + `$T/cfg/ddpdojblk-old.cfg` | old（白版）不带特性 |
| old（带特性） | `$T/build-old2/spelunk-headless`（repo-old 副本 + A 半 hooks：`kNewGame=0x15BDFC`、`kSetStage=0x15F07A`）+ `$T/cfg/ddpdojblk-old.cfg` | old 的 `free_play` / `out_of_harm` / `start_stage` / `endless_*`（**必须用 build-old2**） |
| 程序镜像 | `$T/program.bin`（4 MB 解密镜像；CPU 大端，地址 = 文件偏移；A 半 `0x100000–0x1FFFFF` = old，B 半 `0x200000–0x3FFFFF` = new） | `dis.py` / `xref.py` 的输入（`--dump-program` 生成） |
| 工具 | `$T/tools/{ram,dis,xref,pngtool}.py`（都用 `python3 -I` 运行） | 读/比 dump、反汇编、找字面量、截图分析 |
| 临时目录 | `$T=.tmp/s/4c70ce2f`（研究时）；各组产物在 `$T/wf/<组名>/` | dump / 截图 / 存档 / 日志 / 脚本 |

**确定性**：`--cpu interpreter` 下（约 800–1080 fps；9000 帧 ≈ 11–12 s，13000 帧 ≈ 18 s），**同一 recipe 重跑逐字节相同**——复核组用 `cmp` 对拍（gap4：new/old 各 55 份 dump 全部一致；gap1/gap3 verify 用自跑 dump 复现了笔记数值）。所有运行加 `timeout 120`（长跑 180）。

### 2.2 命令行要点

| 选项 / 环境变量 | 说明 |
| --- | --- |
| `--game CFG --roms <ROM目录> --frames N --cpu interpreter` | 基本调用；ROM 只读；`--frames` 之后停止 |
| `--press FRAME:COUNT:BITS[:PLAYER]` | 从 FRAME 起按住 COUNT 帧；PLAYER 省略或 1 = P1，2 = P2；BITS 为 P1 位图（下表） |
| `--system FRAME:COUNT:BITS` | 系统开关：Coin1=`0x4`、Coin2=`0x8`、Start1=`0x10`、Start2=`0x20` |
| `--features free_play,out_of_harm,start_stage=N,endless_bombs,endless_ships` | 训练特性（默认关）。`free_play`：按 Start 自动给币；`out_of_harm`：每帧写 P1 safeFrames（`0x810424`）=`0xF0`（只护 P1）；`start_stage=N`：N=1→Stage 2 … 4→Stage 5（0=Off，需配合投币/Start）；`endless_bombs`/`endless_ships`：满弹/满命 |
| `--dump-ram FRAME:FILE` | 该帧 `RunFrame()` **之后**的 128 KB RAM（`port/headless_pgm.cpp:620-626`） |
| `--shot FRAME:FILE.png` | 该帧画面 448×224（竖屏已转正）；`--raw-shots` 为板卡原样 |
| `--ram-log FILE` | 每帧一张 128 KB RAM（**帧内 blank 时刻**采样，`port/headless_pgm.cpp:594-598`）：**ram-log 帧 N = dump 帧 N+1** |
| `--poke FROM:ADDR:VALUE[:BYTES]` / `--poke-at FRAME:ADDR:VALUE[:BYTES]` | 写工作 RAM：`--poke` 从 FROM 起**每帧**写；`--poke-at` 只在 `RunFrame` FRAME **之前**写一次（`port/headless68k.cpp:502-507`）。ADDR 与 VALUE **必须带 `0x` 前缀**（否则按十进制解析）；BYTES=1/2/4（默认 2），大端展开 |
| `--save-state FRAME:file` / `--load-state file` | 存档 / 读档续跑（帧号连续）；**续跑必须再次传 `--features ...`**，否则 out_of_harm 不生效（gap1 配方原话） |
| `SPELUNK_WATCH=lo-hi`（+`SPELUNK_WATCH_REPORTS=N`） | interpreter 打印该地址区间每次写入的 PC / 值 / 周期（hex，无 `0x`）：找写者例程（如 `SPELUNK_WATCH=803824-8038ba SPELUNK_WATCH_REPORTS=60`） |
| `SPELUNK_TRACE_AT=ADDR,...`、`SPELUNK_CYCLE_TRACE=FROM-TO:file` | 访问某地址时打印寄存器 / 每帧指令级 trace（`--cpu interpreter`；文件很大，少用） |
| `--hash-log`、`--ram-hash-log`、`--frame-log`、`--boxes` | 每帧状态哈希 / 每帧新画面 / 空闲循环自旋数 / 命中盒导出（研究里少用） |

**P1 按键位图（`--press`，实跑验证 = gap4 verify C12 的 8 组短跑）**：

| 位 | 含义 | 观测 |
| --- | --- | --- |
| `0x1` | Right | x 69→262→404 px |
| `0x2` | Left | x 69→32（左边界） |
| `0x4` | Up | y 83→12 |
| `0x8` | Down | y 83→210→212 |
| `0x10` | **Laser** | `0x810425=1`、shots1 活跃 0、活跃 0x8112F2 |
| `0x20` | **Bomb** | `0x81040A` 3→2；stock ≥1 时激活 Hyper 且不耗炸弹 |
| `0x40` | **Shot** | shots1 活跃 20→18、laserOn=0 |
| `0x80` | 无可见效果 | 与 baseline 相同 |

> 两个位图别混：`--press` 的 `0x10`=Laser、`0x40`=Shot、`0x20`=Bomb；`--system` 的 `0x10`=Start1。选机屏用 `0x10` 确认不受影响。早期共享说明（SHARED §3）把 Shot 写成 `0x10`、Right 写成 `0x8`，与实机相反——**以本表为准**。

### 2.3 踩过的坑（按踩到的顺序）

1. **帧号差 1**：`--dump-ram` 是 post-frame；`--poke-at F` 写在 `RunFrame` F 之前 → **效果在 dump F+1 可见、dump F 看不到**（gap3 R1：poke@4000，dump4000 无变化、dump4001 有变化）；`--ram-log` 在 blank 采样 → **ram-log 帧 N = dump 帧 N+1**（gap1 verify §0；gap1 笔记原帧号全是 ram-log 口径，写作时已换算为 dump 帧并保留对应关系）。凡“差 1 帧”的假异常先查这条。
2. **`--press` 位图写反**（见上表）：发现笔记里“按 Shot 复位/复活”的 `0x10` 其实是 Laser；`0x40` 才是 Shot。**除选机确认外，`0x10` 不能当 Shot 用**。
3. **old 带特性要 build-old2**：用 new 二进制 + old cfg 跑 `--features free_play,out_of_harm` 在 old 上 hooks 不触发（`kNewGame`/`kSetStage` 的 A 半地址不同）；old vanilla 则任何二进制 + old cfg 都可。
4. **续跑必须重传 `--features`**：`--load-state` 续跑时不给 `--features free_play,out_of_harm`，`out_of_harm` 不生效（每帧写 `0x810424=0xF0` 的拦截消失），很快就会掉光机数。
5. **`to_boss` 在此构建不可用**：加 `to_boss` 会打印 `no feature to_boss` 并被忽略（interpreter 的 `HasBossCue` 需要 `facts.bossOn` 回调，而 ddpdojblk 的 game 模块只给了 `bossWord`）。Boss 只能靠长跑 + `--save-state` 切段 + 逐帧 `--ram-log`（gap1 的 13010 帧配方）。
6. **`--poke` 的地址/值必须带 `0x` 前缀**：`--poke-at 4501:0x81B440:0x12340:4` 是合法的；不带的写法按十进制解析，会写到别的地址或报错。
7. **宽度**：读 word 用 width 2（`ram.py` 默认 2），**不要从奇数地址读 word**；`0x81B5C0` 用 `--width 4 --bcd` 会合并 `0x81B5C2`（new5000 → `0x000000B4`、old5000 → `0x000000F0`），看起来像“槽值很大”其实是两个 word；BCD 与二进制字段别混（score/chain/chainBest 是 BCD，`0x81B5C0`、`0x81309E`、`0x812950` 是二进制）。
8. **先验版本**：每个 dump 先读 `0x803811`（0=old、1=new；按 byte 读，`0x803811` 无绝对长字面量引用，别指望 xref 找它）；本文/各 verify 里的 old 声称都核对过 `0x803811=0`。
9. **帧奇偶门控 `0x80390C`**（奇 1 偶 0）：奇帧游 old 跳过命中测试、new 仍做子弹测试（gap3 C1/C2）→ 命中边界 / poke 实验要选对帧（gap3 verify 的判别实验专门 poke 后看 dump 4001 = 奇帧）。
10. **old/new 到达帧号不同**：同一 recipe，old 往往比 new 晚几十帧到 411 帧（stage 1：new 13000，old 13200；Boss `0xD701`：new 11980，old 12391；`0xCF01`：new 12507，old 12892）。按阶段值/事件对齐，**不要按帧号硬比**。
11. **特性会改变状态**：`out_of_harm` 把 `0x810424` 写成 `0xF0`、`free_play` 让 `0x80395A` 恒 0、`start_stage` 直接改 `0x813092`；要观察“自然值”（如 safeFrames 0x32、信用币）就别开对应特性。
12. **`--poke` 每帧写会压过游戏**：长期 `--poke` 会让该字段一直等于你的值（写者的效果看不到）；要观察因果用 `--poke-at`（一次），要看写者用 `SPELUNK_WATCH`。
13. **超时与磁盘**：单次 9000–13000 帧 ~11–18 s，`timeout 120` 足够但别排满 CPU；每份 dump 128 KB，逐帧 1000 帧 ≈ 125 MB——长跑用稀疏 dump + 存档点切段，别整段逐帧 `--ram-log` 落盘。

---

## 3. 证据手法

### 3.1 静态：反汇编 + xref（程序镜像）

- `--dump-program $T/program.bin`（或已有）→ `python3 -I $T/tools/dis.py $T/program.bin <START_HEX> <COUNT>` 反汇编 68k；`python3 -I $T/tools/xref.py $T/program.bin <ADDR_HEX...>` 找**绝对长（或 word）字面量**命中并反汇编上下文。
- 用途：找读/写点（`lea $81B5DA,a0` / `move.w $8103F6` / `bset #3,$8130F8`），确认语义（`abcd` 累加、`subq.w #1`、`cmpi.w #$C`）。
- 例：chain `0x81B5DA` → xref 命中 `286320/2863A2/2863A8`；chainBest `0x81B632` → `2863B6–2863C8`；`0x80395A` → `23D060 move.b $80395A,d0; beq; subq.b #1,$80395A; rts`。
- **局限**：无字面量引用的字段用 xref 找不到——`0x803811`（版本字节）、`0x8103F2`（机种 ID）、`0x8103F6` 判定框的加载指令、`0x81B5BE` 连锁块等 0 命中。这些只能靠运行期 + 代码流推理，并如实标 `open`。
- 静态结论若无运行期观测，只能记 `verified（仅静态）`。

### 3.2 RAM diff 与多帧序列

- `python3 -I $T/tools/ram.py diff a.bin b.bin` 看差异区间；`ram.py scan dump --word 0x8001` / `--long 0x239FB8` / `--changed other.bin` 找值/找变化。
- 多帧序列：同一 recipe 在不同帧 dump（如 4000/4500/5000），按事件对齐看单调性（score 递增、stage、`0x8130C6`、`0x8130BE` 2→1→0）。
- 例：`0x813092` stage 的长跑（8000..12900=0、13000..25500=1、25600=2）；`0x8130BE` 的 2→1→0→FFFF；`0x8130C6` 在 12900 停表（8962）、13000 恢复（9047）。
- **陷阱**：未初始化/随机/每帧刷新的值也会“动”；单帧变化不足为凭，要跨 recipe 复现；对“随时间增长”的量（如 `0x817F84`）不能直接叫它“分数”（见 3.5）。

### 3.3 截图对照

- `--shot FRAME:file.png`（448×224）；`python3 -I $T/tools/pngtool.py lum file.png`（整体/上下半亮度）、`probe FILE X Y [W H]`、`crop FILE OUT X Y W H [SCALE]`、`info FILE`。
- 用途：
  - 版本旁证：标题亮度 old ≈185（白底）/ new ≈69（黑底）；标题文案（`1ST 20000000PTS / 2ND 50000000PTS` vs `1ST 10000000PTS / 2ND 30000000PTS`；`0x80380D=1` → new `60M/120M`、old `50M/100M`；`0x80380F=0` 时标题文字变化）。
  - HUD 对照：score 显示 143420 ↔ `0x81B440=0x00014342`（×10）；连击/蜂数/BRD 文案。
  - 2P HUD 与 stage 名（如 2P 得分 `0x8413` → 84130）。
- 截图不用于逐像素 OCR（2P HUD 未逐像素核，`scoring` 已注明）；只作旁证。

### 3.4 写者监视（WATCH / TRACE）

- `SPELUNK_WATCH=lo-hi`（hex，无 `0x`）让 interpreter 打印每次写入的 PC / 值 / 周期；`SPELUNK_WATCH_REPORTS=N` 限条数。
- 例：`SPELUNK_WATCH=803824-8038ba SPELUNK_WATCH_REPORTS=60` 看高分表的插入写者（`287D0C` 写 `0x803828`、`287D00…`、`287C7E` 写 0xFF）；`SPELUNK_WATCH=81382c-813850` 看 Boss 任务上下文写者（`294B3A sub.l d2,0x16(a5)`）。
- 配合 `--load-state` + 少帧数（如 `--frames 11806`）只跑要看的几帧，输出短。
- `SPELUNK_TRACE_AT=ADDR,...`：每次访问打印寄存器；`SPELUNK_CYCLE_TRACE=FROM-TO:file`：帧区间内每条指令（很大，仅必要时用）。
- 用途与边界：WATCH 给“谁写的、写了什么”，是最直接的写者证据；但输出量大且周期信息依赖 interpreter。verify 里对个别 WATCH 结论改用“dump 实测 + 静态指令”双证（gap1 verify I11）。

### 3.5 poke 扰动

三种典型用法：

1. **边界实验**：poke 自机 x 到边界附近，看命中与 `0x80FA7E`/ship 标志（new：x=`0x1146` miss、`0x1147` hit、`0x12C7` hit、`0x12C8` miss → `[x−0x100, x+0x80]`；old：`0x1186` miss、`0x1187` hit、`0x1347` hit、`0x1348` miss → `[x−0xC0, x+0x100]`；gap3 C4/C5）。
2. **触发状态**：`--poke-at 4300:0x81B440:0x1002001:4` → 5060 高分表插入（新第 2 名、name1[0]=0xFF）；`--poke-at 4800:0x817F80:0x0009:2` → 下一只蜂后 `0x817F80=10`、`0x817F82` +4；`--poke-at 4400:0x80380D:3` → 标题 Extend 文案/阈值表索引（但阈值只在新游戏开始时读，晚 poke 不回溯）；`--poke-at 4500:0x81B65C:1:2` 给一个 hyper stock。
3. **因果否定**：`--poke 0x810416` 被每帧清零（不是火力）；直接 poke chain（`0x81B5DA`）不改 chainBest（`0x81B632` 恒 `0x16`）说明 best 只在有效命中时更新；poke 一个“随游玩增长”的字段不改变游戏行为 → 不能称其为因果。

**注意**：`--poke-at F` 的效果在 dump F+1 才看得到；`--poke` 每帧写会压过游戏写者；poke 负结果 = 不支持因果，不等于“无关”。

### 3.6 独立复核（verify）流程

每个发现笔记配一份 `.verify.md`，复核组**不采信笔记**，按固定套路：

1. **重跑**：同 recipe 重跑，dump 与作者 dump 逐字节 `cmp`（一致才算“可复现”）；对不上就记录差异。
2. **重读**：把笔记引用的指令/表逐条反汇编/读 `program.bin`（old 侧也要在 A 半重读，不能假设“同构”）。
3. **判别实验 / 扰动**：为关键归因做至少一个主动实验（如 Start vs Shot 的续关触发、poke 自机 x 的边界、poke stock 的 hyper）。
4. **版本核对**：每个 old dump 核 `0x803811=0`、new 核 `=1`。
5. **产出**：`confirmed` / `rejected` / `inconclusive` 列表 + 计数 + 需要改笔记的点（R 系列）；被否的写进 `ADDRESSES.md` §9。
6. **冲突裁决**：发现笔记与 verify 冲突 → 以 verify 为准；verify 未点名但只在一份笔记出现一次的，注明来源（如 `gap4 C7`、`system C10`）。

**复核常见发现**：帧号差 1（ram-log vs dump）；old/new 数值差（判定框、Boss 伤害、rank 上限……）；归因错（“Start 复活”实为 `0x10` 位）；写者地址错（`0x81293C` 不是 `24A030`；`0x80395C` 实为 `0x80395A` 的影子）；样本外推（“全程 FFFFFFFF”只看了 11900 以后）。

### 3.7 状态判定与写作

- `verified`：静态 + 运行期（或含扰动）双证，或笔记与复核双方实跑一致。
- `verified（仅静态）`：指令/表逐条对上，但没有运行期观测或扰动（如 several 表项、`0x812948/4A` 的逻辑）。
- `hypothesis`：结构/代码支持、语义未证实（常伴随运行值）。
- `inconclusive`：证据不足/未能复现/原 verified 被降级。
- `open`：未找到/未解明。
- **写作**：`ADDRESSES.md` 是全表（含 old 列与证据）；`STATE.md` 只放确定读取路径（verified），待确认单列 §10；`ddpdojblk_state.h` 只封装 verified 的读取；任何帧号一律换成 dump 帧口径。

---

## 4. 已知限制

- **Boss 只跑了 Stage 0**（stage 索引 0）：条目 16 = `0x81382C`、`0x813842`、`0x81523C` 只在 Stage 0 运行验证；其它关是否复用同一组地址 **open**（`to_boss` 不可用，未用 `start_stage` 逐关跑）。
- **2P 覆盖不全**：P2 吃蜂（`0x817F88/8A`）、P2 续关（`0x81B49E` 自增）、P2 失机复位 `0x817F80`、P2 的 `0x810487` laserOn 扰动、old 2P 全量自动流程只部分实跑。
- **old 侧只有静态/未重跑**：demo 字段（`0x812E98` 等）、`0x803928`、`0x803809=0` 的 old 运行、old 上榜运行、old 完整选机菜单循环。
- **未触发的场景**：二周目（`0x817F82>=0x0C` 门槛、`0x813098` 实际进入）、结算屏消费点（`28DB78`/`28DBC4`）、≥9 位得分的进位（`0x81B44C/44E/450`）、`0x81B4A0` 族非零、`0x81B4C0/4C4` 写者、`0x817F7E` 上限 `0x3C`、`0x800C` 蜜蜂记录、`0x817F86/88/8A` 非零、`0x8130FA=3` 瞬态、`0x8130D4` 因果。
- **未找到的写者/指令**：判定框 `+0x10/+0x12` 加载指令、`0x8103F2/0x810454` 写者、`0x813112/0x813136` 含义、`0x81B4C0/4C4` 写者、`0x81B5C0` 与 `0x81B5B2` 的机制、`0x813090/9C/98` 写者。
- **未归类区**：`0x800000–0x8007FF`、`0x809000`、`0x80B400`、`0x818C00–0x81B3FF`、`0x81B800`、`0x81C8EB`、`0x81CDEE` 等池的基址/步长/语义 open。
- **实验环境**：全部在无头模拟器 `spelunk-headless`（`--cpu interpreter`）里完成；未做与实机/真实板卡的逐帧比对；确定性仅在“同模拟器、同输入”范围内验证。
- **不做的事**：未修改 repo / cfg / tools / builds / research 笔记；未联网；未运行 git；未做新实验（文档是研究/复核成果的汇编）。
- 版本/电池细节：`0x803811` 无长字面量，版本判别只能读 RAM 或看标题亮度；`0x803800`/`0x803804` 是电池有效常数不是设置。

---

## 5. 后续建议

1. **其它关 Boss**：用 `start_stage=N`（new 或 old；old 需 build-old2 + old cfg）分别跑 Stage 2–5，看条目 16 / `0x81382C` / `0x813842` / `0x81523C` 是否复用；或给 ddpdojblk 的 game 模块补 `facts.bossOn` 回调以恢复 `to_boss`（本研究不改 repo）。
2. **Extend 2ND 与高位得分**：`0x80380D=1` + poke 分数逼近阈值，验证 2ND 步进阈值 `0x81B4B0` 与进位 `0x81B44C/44E/450`、`0x81B4A0` 族。
3. **二周目**：poke `0x817F82=12` 或 `0x813098=1` 后走 `290232` 分支，构造 `0x812948/4A` 非零。
4. **2P 补洞**：P2 吃蜂 run（`0x817F86/88/8A` 非零）、P2 续关（`0x81B49E` 自增）、P2 失机复位 `0x817F80`、P2 laserOn 扰动。
5. **补写者**：用 `SPELUNK_WATCH` 看 `0x8103F6..`、`0x8103F2`、`0x81B4C0/4C4`、`0x813090/9C/98` 的写点；用 `SPELUNK_TRACE_AT` 跟 `0x8130FA=3` 瞬态。
6. **未归类池**：`0x818C00–0x81B3FF` 的池结构（`0x81B800`、`0x81C8EB`、`0x81CDEE`）与 `0x80397C` 起的显示缓冲。
7. **实机对照**：若有板卡/FPGA 核心的逐帧 RAM，可对 `--ram-log` 做 `cmp`（`docs/ACCURACY.md` 的 FPGA harness 格式，`--ram-log` 兼容它），核对帧号/延迟。

---

## 6. 复现命令清单

> 所有命令在工作区根执行；`$T` 换成你的 `<临时目录>`；`<ROM目录>` 换成 ROM 所在目录（只读）。dump 文件名里的 `<组>` 自取。输出目录先 `mkdir -p`。

### 6.1 基准 recipe（new 1P，到 Stage 1 进行中）

```sh
T=.tmp/s/4c70ce2f            # <临时目录>
mkdir -p "$T/wf/repro"
timeout 120 "$T/build/spelunk-headless" \
  --game "$T/repo/games/ddpdojblk/game.cfg" --roms <ROM目录> \
  --frames 5000 --cpu interpreter \
  --system 3000:6:4 --system 3100:6:0x10 \
  --press 3300:6:0x10 --press 3400:6:0x10 --press 3500:6:0x10 --press 3600:1200:0x10 \
  --dump-ram 5000:"$T/wf/repro/new5000.bin" --shot 5000:"$T/wf/repro/new5000.png"
# 3000 投币(Coin1=0x4)、3100 Start(Start1=0x10)、3300/3400/3500 选机/选人/确认、3600 起按住 0x10（游戏内是 Laser）
```
（要按 Shot 把 `--press 3600:1200:0x10` 换成 `0x40`；要同时按住用 `0x50`。）

### 6.2 old（白版）

```sh
# vanilla（任意二进制 + old cfg）
timeout 120 "$T/build/spelunk-headless" --game "$T/cfg/ddpdojblk-old.cfg" --roms <ROM目录> \
  --frames 5000 --cpu interpreter \
  --system 3000:6:4 --system 3100:6:0x10 \
  --press 3300:6:0x10 --press 3400:6:0x10 --press 3500:6:0x10 --press 3600:1200:0x10 \
  --dump-ram 5000:"$T/wf/repro/old5000.bin" --shot 5000:"$T/wf/repro/old5000.png"

# 带特性：必须 build-old2 + old cfg
timeout 120 "$T/build-old2/spelunk-headless" --game "$T/cfg/ddpdojblk-old.cfg" --roms <ROM目录> \
  --frames 5500 --cpu interpreter --features free_play,out_of_harm,start_stage=1 \
  --system 3000:6:4 --system 3100:6:0x10 \
  --press 3300:6:0x10 --press 3400:6:0x10 --press 3500:6:0x10 --press 3600:1200:0x10 \
  --dump-ram 5500:"$T/wf/repro/old_feat.bin"
```

### 6.3 new 特性（free_play / out_of_harm / start_stage）

```sh
timeout 120 "$T/build/spelunk-headless" \
  --game "$T/repo/games/ddpdojblk/game.cfg" --roms <ROM目录> \
  --frames 5500 --cpu interpreter \
  --features free_play,out_of_harm,start_stage=1 \
  --system 3000:6:4 --system 3100:6:0x10 \
  --press 3300:6:0x10 --press 3400:6:0x10 --press 3500:6:0x10 --press 3600:1200:0x10 \
  --dump-ram 5500:"$T/wf/repro/new_feat.bin"
```

### 6.4 2P（双打；new 已验证，old 同样输入在 old 上跑）

```sh
timeout 120 "$T/build/spelunk-headless" \
  --game "$T/repo/games/ddpdojblk/game.cfg" --roms <ROM目录> \
  --frames 5000 --cpu interpreter \
  --system 3000:6:0x4 --system 3100:6:0x10 --system 3150:6:0x8 --system 3200:6:0x20 \
  --press 3300:6:0x10 --press 3400:6:0x10 --press 3500:6:0x10 \
  --press 3300:6:0x8:2 --press 3400:6:0x10:2 --press 3500:6:0x10:2 \
  --press 3600:1200:0x10 --press 3600:1200:0x10:2 \
  --dump-ram 5000:"$T/wf/repro/two2_5000.bin" --shot 5000:"$T/wf/repro/two2_5000.png"
# Coin1 3000、Start1 3100、Coin2 3150、Start2 3200；5000 帧：mode=0x18，ship1=ship2=0x8000；
# P1 score 0x1523、P2 score 0x8413（new）；old：0x3719 / 0x8476。
# 注：原 recipe 里 P2 的 0x8 按实机位图是 Down（不是 Right）；只影响选机画面里的输入，2P 已跑通。
```

### 6.5 无输入长跑（标题 / 演示）

```sh
timeout 180 "$T/build/spelunk-headless" \
  --game "$T/repo/games/ddpdojblk/game.cfg" --roms <ROM目录> \
  --frames 15650 --cpu interpreter \
  --dump-ram 3400:"$T/wf/repro/ni_3400.bin" --dump-ram 5900:"$T/wf/repro/ni_5900.bin" \
  --dump-ram 11600:"$T/wf/repro/ni_11600.bin" --shot 3400:"$T/wf/repro/ni_3400.png"
# 无投币无按键：50..3350 title；3400..5850 = demo #1（0x0A，0x812E98=0x239FB8）；5900 回 0；
# 11600 = 0x9 一帧（demo #3，0x812E98=0x23AFB8）
```

### 6.6 续关（默认 `0x803809=1`）：投币 → 全灭 → Start → Shot 位复活

```sh
# 公共前缀 P：--system 3000:6:0x4 --system 3100:6:0x10 --press 3300:6:0x10 --press 3400:6:0x10
#             --press 3500:6:0x10 --press 3600:1200:0x10
# 续关接受 → 复活（gap2 verify V/r17b）：P + 4800 投币 + 5250 Start1 + 5300 起按 P1 位 0x10（30 帧）
timeout 120 "$T/build/spelunk-headless" \
  --game "$T/repo/games/ddpdojblk/game.cfg" --roms <ROM目录> \
  --frames 7000 --cpu interpreter \
  --system 3000:6:0x4 --system 3100:6:0x10 \
  --press 3300:6:0x10 --press 3400:6:0x10 --press 3500:6:0x10 --press 3600:1200:0x10 \
  --poke-at 2000:0x803809:0x1:1 --system 4800:6:0x4 --system 5250:6:0x10 --press 5300:30:0x10 \
  --dump-ram 5250:"$T/wf/repro/cont_5250.bin" --dump-ram 5252:"$T/wf/repro/cont_5252.bin" \
  --dump-ram 6400:"$T/wf/repro/cont_6400.bin" --dump-ram 6600:"$T/wf/repro/cont_6600.bin"

# 对照 1（V/r17a）：把 "--press 5300:30:0x10" 换成 "--system 5300:30:0x10"（真 Start1）→ 到 7000 不复活
# 对照 2（V/r7）：去掉 "--system 5250:6:0x10" 与 5300 的键（只是投币后不按 Start）→ 倒计时耗尽，5650 起 mode=0
# old（V/old_rev2）：换 build-old2 + old cfg，用 --press 5300:300:0x10（同样 5250 Start1）
```
（配方要点：`P` 的 `0x10` 是 Laser，按到 4800 停手后自然掉光机数 → 5250 全灭；4800 投币使 `0x80395A≥1`；5250 按 Start1 → `0x813142` 0→1；5300 起按 **P1 位 0x10** → 6400 仍卡、6600 复活。`--poke-at 2000:0x803809:0x1:1` 显式钉住 1 COIN CONTINUE=ON。）

### 6.7 Boss 长跑（Stage 0）与存档切段

```sh
T=.tmp/s/4c70ce2f; mkdir -p "$T/wf/repro"
timeout 180 "$T/build/spelunk-headless" \
  --game "$T/repo/games/ddpdojblk/game.cfg" --roms <ROM目录> \
  --frames 13010 --cpu interpreter --features free_play,out_of_harm \
  --system 3000:6:4 --system 3100:6:0x10 \
  --press 3300:6:0x10 --press 3400:6:0x10 --press 3500:6:0x10 --press 3600:29000:0x10 \
  --dump-ram 9800:"$T/wf/repro/s9800.bin" --dump-ram 11900:"$T/wf/repro/s11900.bin" \
  --dump-ram 12507:"$T/wf/repro/s12507.bin" --dump-ram 12911:"$T/wf/repro/s12911.bin" \
  --save-state 9800:"$T/wf/repro/st9800.st" --save-state 11800:"$T/wf/repro/st11800.st" \
  --save-state 11900:"$T/wf/repro/st11900.st"

# 逐帧日志（ram-log 帧 N = dump 帧 N+1）：从 st11900 续跑，必须再次传 --features
timeout 120 "$T/build/spelunk-headless" \
  --game "$T/repo/games/ddpdojblk/game.cfg" --roms <ROM目录> \
  --frames 13001 --cpu interpreter --features free_play,out_of_harm \
  --load-state "$T/wf/repro/st11900.st" --ram-log "$T/wf/repro/ram11900.log"

# poke HP：从 st11900 续跑，只 poke 一次 0x100
timeout 120 "$T/build/spelunk-headless" \
  --game "$T/repo/games/ddpdojblk/game.cfg" --roms <ROM目录> \
  --frames 11910 --cpu interpreter --features free_play,out_of_harm \
  --load-state "$T/wf/repro/st11900.st" --poke-at 11900:0x813842:0x100:4 \
  --dump-ram 11901:"$T/wf/repro/poke_11901.bin" --dump-ram 11904:"$T/wf/repro/poke_11904.bin"

# 写者 watch：从 st11800 续跑 6 帧（需先在 11800 存 state）
SPELUNK_WATCH=81382c-813850 SPELUNK_WATCH_REPORTS=80 timeout 120 "$T/build/spelunk-headless" \
  --game "$T/repo/games/ddpdojblk/game.cfg" --roms <ROM目录> \
  --frames 11806 --cpu interpreter --features free_play,out_of_harm \
  --load-state "$T/wf/repro/st11800.st"

# old 长跑：二进制换 "$T/build-old2/spelunk-headless"、cfg 换 "$T/cfg/ddpdojblk-old.cfg"、--frames 13350
```
（无 shot 输入的 A/B 对照：同命令 load `st11800`，A 加 `--press 3600:29000:0x10`，B 不加 → 看 HP 是否只随受击下降。）

### 6.8 高分表插入 + watch

```sh
SPELUNK_WATCH=803824-8038ba SPELUNK_WATCH_REPORTS=60 timeout 120 "$T/build/spelunk-headless" \
  --game "$T/repo/games/ddpdojblk/game.cfg" --roms <ROM目录> --frames 6200 --cpu interpreter \
  --system 3000:6:4 --system 3100:6:0x10 \
  --press 3300:6:0x10 --press 3400:6:0x10 --press 3500:6:0x10 --press 3600:1200:0x10 \
  --poke-at 4300:0x81B440:0x1002001:4 \
  --dump-ram 4950:"$T/wf/repro/hs_4950.bin" --dump-ram 5060:"$T/wf/repro/hs_5060.bin" \
  --dump-ram 6200:"$T/wf/repro/hs_6200.bin"
# 5060：0x803824 分数表 = [01182223, 01006400, 00846001, 00816579, 00775305]，name1[0] = 0xFF
```

### 6.9 读 dump / 反汇编 / 截图工具

```sh
T=.tmp/s/4c70ce2f
D="$T/wf/repro/new5000.bin"
python3 -I "$T/tools/ram.py" get "$D" 0x803811 --width 1      # 版本字节 0/1
python3 -I "$T/tools/ram.py" get "$D" 0x80E3CA 0x813092 0x8130BE 0x8130F8   # 默认 width 2
python3 -I "$T/tools/ram.py" get "$D" 0x81B440 --width 4 --bcd               # 得分 BCD 值（×10 才是显示分）
python3 -I "$T/tools/ram.py" get "$D" 0x81B5C0 --width 2                     # chainGauge（二进制；别用 width 4）
python3 -I "$T/tools/ram.py" diff "$T/wf/repro/new5000.bin" "$T/wf/repro/old5000.bin"
python3 -I "$T/tools/ram.py" scan "$D" --word 0x8001
python3 -I "$T/tools/dis.py" "$T/program.bin" 2459D0 60      # 子弹测试反汇编
python3 -I "$T/tools/xref.py" "$T/program.bin" 81B5DA 81B632 # 找长字面量引用
python3 -I "$T/tools/pngtool.py" lum "$T/wf/repro/new5000.png"   # 标题亮度：old≈185 / new≈69
python3 -I "$T/tools/pngtool.py" crop "$T/wf/repro/new5000.png" "$T/wf/repro/hud.png" 0 0 448 32 2
```
（`dis.py` / `xref.py` 需要 `$T/program.bin`；没有就 `--dump-program` 生成一次：`... --frames 1 --dump-program "$T/program.bin"`。）

---

## 7. 教训（不要重蹈）

1. **`ddpdoj.h` 的地址不适用**。standalone `ddpdoj` ROM 的旧地址（如 score `0x81B1E4`）不适用于本 ROM 的 old 版；本 ROM 的 old 版用与 new 相同的 RAM 布局，个别数值不同。`ddpdoj.h` 可参考语义与说明，**地址必须实测**。
2. **`to_boss` 在此构建不可用**（`no feature to_boss`，被忽略）；Boss 用长跑 + 存档切段，或以后补 `facts.bossOn` 回调。
3. **SHARED 的三处错**（已在 gap 组纠正）：P1 位图反了（`0x10` 是 Laser、`0x40` 是 Shot、`0x1` Right、`0x2` Left、`0x4` Up、`0x8` Down）；续关屏 mode 仍是 `0x000A`（不是 0）；old 设置区不是 `0x803800..07` 而是与 new 同址 `0x803808–0x80380F`。另：`0x81B448` 不是 P2 副本（是最高分候选），`0x80395B/5C` 不是 P2/P3 币数（是影子）。
4. **帧号口径统一**：dump 是 post-frame；`--poke-at F` 的效果在 dump F+1；`--ram-log` 帧 N = dump N+1。写文档/做 diff 前先换算，否则处处“差 1 帧”。
5. **低字节不是完整值**：`0x8130BF` 单读 `0xFF` 分不清 `0x00FF` 与 `0xFFFF` → 读 word `0x8130BE`。（repo 的 `games/ddpdojblk/src/ddpdojblk.h` 里 `kShips=0x8130BF` 是 byte 低字节——本研究不改 repo，但 `ddpdojblk_state.h` 用 word。）
6. **别把相邻字合并读**：`0x81B5C0` 用 width 4 会把 `0x81B5C2` 合进来（0xB4/0xF0），得出“槽值不是 0..0x38”的假结论。读 word 前先确认宽度。
7. **“相关”不等于“因果”**：`0x817F84` 随游玩增长但语义 open；`0x810416` 被当火力其实是每帧清零的卷轴修正；`0x81293C` 每事件 +2 但 4990=6 的额外增量原因未明。只有**扰动 + 代码**双证才写 verified。
8. **样本外推与帧号对齐**：old/new 到达帧号不同（stage 1：13000 vs 13200；Boss `0xD701`：11980 vs 12391），按阶段值对齐；单帧/单 recipe 的观测不当常态；长跑里 stage 0 未到二周目、未到结算屏。
9. **发现笔记的自评“verified”不算数**：以 `.verify.md` 为准；被 rejected 的（`ADDRESSES.md` §9）绝不能再引用；hypothesis/open 不进确定读取路径。
10. **副作用与边界**：`--features` 会改被观察的值（out_of_harm 写 `0x810424=0xF0`、free_play 让币恒 0）；`--poke` 每帧写压过写者；`--load-state` 续跑必须重传 `--features`。
11. **文档卫生**：不写本机绝对路径（用 `<临时目录>`、`<ROM目录>`、`$T`）；交付前 `grep -rnE '(/Users|/home|/tmp)/' <文档>` 应为空；写别人的组目录、改 repo/cfg/tools/builds、联网、跑 git、读 token.txt 都是禁止项。
