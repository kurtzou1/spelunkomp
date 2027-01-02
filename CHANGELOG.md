# Changelog

All notable changes are written here, in the form of [Keep a Changelog](https://keepachangelog.com/en/1.1.0/).
Versions follow [Semantic Versioning](https://semver.org/).

## Unreleased

- **Rotate screen** in the in-game menu (Display): turn a vertical game right or left while you play, its menu with it. It was
  Screen, in the launcher alone. Cyvern, Hotdog Storm, Mazinger Z and Sengeki Striker now turn the same way as the other games.
- **Armed Police Batrider: the Japanese version**, and every other region: Region on the Board page, taken as the game starts. One
  ROM set plays them all, and a set of the Japanese B version, or the European, Korean or Chinese one, now works by itself.
- **Strikers 1945: the Japanese version** (`s1945j`), in Strikers 1945's tile (its Version list), with the same training mode, hit boxes
  and board settings.
- **Ghost** (Capture, Replays): a recorded run's ship flies over your game, in step with you in every stage it played, with its path, bombs
  and lost ships, and its shots if you like. Record replay makes one beside the replay. An older replay
  gets its ghost once it has been played to its end. Off unless chosen, not online. By Arcade Laoban, from the Switch port.
- **Play against the ghost** (Capture, Replays): puts you where its run begins, or at a later stage of it (Ghost: start at), with its ship
  and power yours and the ghost beside you.
- **Ghosts folder**: put ghost files there (Show ghosts folder, in Capture, Replays) and choose one by name under Ghost. Each game lists
  its own, and says who played it. Ghosts made for the Switch port work, and so does Play against the ghost with the run inside them.
- **Watching a replay**: stop it and go a frame back or on, jump to the stage before or the next, and change its speed, all with the
  game's own controls, so a gamepad has them too. A bar shows how far it is and where its stages begin. By Arcade Laoban, from the
  Switch port.
- **Replays went wrong where Start was pressed** in a frame in which the game reads no controls, as on Truxton II's title: the press was
  recorded a frame late. Replays recorded before stay as they are.
- **Title pictures for every game**: Make side art (Tools) made none for 29 games, all but Battle Garegga of the Toaplan 2 games and
  every Psikyo, Kaneko, Seta, Taito F2 and Face game, and the first Raiden Fighters. Run it again to make the missing ones; the
  others are kept.
- **Set up buttons asks whose controller first**: it shows the player and the controller's name before the buttons, and waits
  for a button on it again. A button on another controller chooses that one.
- **Menu button can be Off** (Controllers page): no gamepad button opens the in-game menu, Start and Select together included.
  Esc, F1 and a key or button given to Open the menu still do.
- **Ketsui Arrange** (`ketarr`), trap15's arrangement of Ketsui, version 1.7: the options' formation on a fourth button, a
  rank you can raise, new scoring and extends, one loop, one player. MAME's `ketarr` set, or made from your Ketsui set with
  its patcher; in the Library it is in Ketsui's tile (its Version list). Training mode, hit boxes, side art and the board's
  settings as Ketsui's.
- **CRT launcher**: with CRT output on, the launcher opens on the CRT as a simple 240p list of the games, with the chosen one's
  picture and version. A stick and buttons are all it needs. Its menu (B) turns it for a monitor on its side, sets the picture's
  size and place for a tube that hides the edges (Picture size), and opens the full launcher. The Start up card has a switch to
  turn it off.
- **CRT picture goes further**: the picture can be made narrower, and moved, by up to 25 steps instead of 10. A place the screen's
  mode has no room for goes back to the last step that fits.
- **Last screens, screenshots and save states' pictures upright** on a monitor turned on its side (CRT output on, or Screen as the
  board sends it): they were saved lying on their side. The launcher turns the ones saved before.
- **Your own covers, several of them**: `covers/<id>-2.png` to `<id>-9.png` beside `<id>.png`; Cover in the game's pane goes through
  them.
- **Cathode shader** (Shader): Jeffrey Wilbur's slot-mask TV from [nativeshvc](https://github.com/jeff-strutb/nativeshvc). Scanlines
  widen as they brighten, colors keep their brightness, and dithered shadows turn see-through.
- **CHARGE in the three Raiden Fighters games** (Android, Auto shot): a tap holds the shot for as long as the ship's secondary
  weapon takes, 25 to 110 frames, no longer 1.6 to 1.9 seconds for every one; with nothing to charge the ship goes on firing.
- **Mushihimesama's ship ran off by itself for a second or two** under a finger (Android, Auto shot), as the music faded before
  a boss and at a stage's end, and as a boss went up; in Matsuri as a boss went up, and all along in a game of two players.
- **The ship ran off by itself as a bomb went off** under a finger (Android), in Armed Police Batrider, Battle Bakraid, Battle
  Garegga and DoDonPachi II, up to a hundred pixels with the finger still.
- **Daioh: 1:1 touch turned into a stick part way through a stage** (Android, issue #480), until a later weapon item was dropped:
  the port took a game for over at each third kind of item. The stage and score it reads were lost with it.
- **Daioh: a little of the finger's way lost as the game slows down**, under Touch movement 1:1 (Android).
- **The ship trembled as it went across** under Touch movement 1:1 (Android) in Armed Police Batrider, Battle Bakraid, Battle Garegga,
  Ibara, Ibara Kuro, both Pink Sweets, Muchi Muchi Pork! and Hotdog Storm, by a pixel or two. In Battle Garegga the view now goes all the
  way to the field's left, too.
- **Deathsmiles and Black Label: the ship ran off by itself once the boss was beaten** under a finger (Android), for the ten
  seconds in which its items are picked up; in Espgaluda II for the first second of each later stage. In a game of two players
  Auto shot saw no ship in any of the three.
- **Sol Divide: in a game of two players Auto shot found nobody to steer** (Android). And once a game had been lost, the title's
  demonstrations were taken for one.
- **Twin Eagle II: once a game had been lost, the title's demonstrations were taken for one** too: Auto shot saw a ship in them
  (Android), and the score by stage counted their points.
- **One frame less in Raiden** (Game > Input latency): the board could do it, and the menu never showed it. A press shows a whole
  frame (16.8 ms) sooner. Found, as the next two, by Arcade Laoban, who makes the Switch port.
- **Out of harm stayed on through a reset's start-up** in the games that keep the switch outside the board's memory (Batsugun,
  Daioh, Dogyuun, Gunbird and others), so the game begun was not quite a fresh one.
- **SaiDaiOuJou: no stage after loading a save state** made in the middle of one, when the game had just been started: side art that
  follows the stage and the score by stage waited for the next game.
- **The game no longer crashes as it is put aside** (Android, Home) on a 120 Hz screen.
- **A game put aside is still there on coming back by the app's icon** (Android), which went back to the launcher and ended it.
- **Online, Cave's CV1000 games no longer stop for a moment** on a phone (Android), once a match, the first time the other player's
  controls came late.
- **Less work for the SH-2 games** (Strikers 1945 II and III, Dragon Blaze, Gunbird 2, Sol Divide, Space Bomber, Cyvern, Sengeki
  Striker), most with Slowdown on Arcade perfect: the turns a game spends waiting for the next frame are worked out at once. The games run the same,
  frame for frame. By Arcade Laoban, from the Switch port.
- **Less work waiting on a timer** (CV1000, Slowdown on Arcade perfect): the turns a game spends polling a timer's count are
  worked out at once, as the RAM and blitter waits already were. The games run the same, frame for frame.
- **Fingers only in most games** (Android, Touch profile; issue #396), 59 more: a second finger on the picture is Bomb; under or
  beside it, the game's other command: Focus in Cave's games, Charge in Psikyo's and the Raiden Fighters games, and so on; or
  Bomb there, where the game has nothing else, as Raiden. The large word about the picture says which is on, or what is pressed
  there. Five games with one command more, such as Ibara, keep one button on show for it.
- **Auto shot has no FOCUS in Mad Shark and Viper Phase 1** (Android): the shot held only fires less there.
- **Daioh has Auto shot and Fingers only** (Android, Touch profile): the weapon chosen, ion shot, laser or missile, fires by itself, and
  the top button, or a second finger beside the picture, goes to the next. Bomb is that weapon's own.
- **Nostradamus closed as soon as it began with Auto shot** (Android): it has one button, and the profile looked for a second.
- **Building from source: `tools/translate_all.sh ROMS`** translates every game that still needs it, from one folder of ROM sets
  (.zip or .7z). One that fails doesn't stop the others, and running it again goes on with what is left.

## 0.16.1-beta.1

Two fixes in the Toaplan and Raizing games: voices and sound effects at the right pitch, and the test menu opens. The other
games are 0.16.0-beta.1's own programs, and still play online with it; online, the games fixed need 0.16.1 on both sides.

### Fixed

- **Voices and sound effects at the wrong pitch in Batsugun (and its Special Version), Truxton II, FixEight and Dogyuun**: too
  high by almost four semitones in Batsugun and Truxton II, too low by as much in FixEight and Dogyuun. Their sample chip's rate had been
  taken the wrong way round (a sample every 132 or 165 clocks, by its pin 7). The music was right. Save states from before still
  load; a replay recorded before may not play as recorded.
- **The test menu opens in the Toaplan and Raizing games**: Battle Garegga, Armed Police Batrider, Battle Bakraid, Sorcer Striker,
  Kingdom Grandprix, Batsugun, Truxton II, Dogyuun and V-Five. F2 and the menu's Test menu pressed a button these games do not
  open it with: their test switch is a DIP switch, looked at only as the board starts. They now start the board again with it
  on, and Reset game leaves. FixEight's, a button, worked.

## 0.16.0-beta.1

Seven more versions of six games: Raiden Fighters 2, Raiden Fighters Jet and Viper Phase 1 (with its New Version) on
Raiden Fighters' board, Daioh and Mad Shark on Seta's 68000 board, and Nostradamus on Face's LINDA board. The games that
still ran on an interpreter, or did in part, run translated code. CRT output comes to Linux, the in-game menu takes your
own colors, and the text over the game has new letters. A graphics driver reset no longer ends the game, and Touch
movement 1:1 on Android is mended in Raiden, DoDonPachi II, DonPachi and DoDonPachi.

### Added

- **CRT output on Linux** (X11: a CRT on Batocera, say): the game makes its own mode at the board's lines and exact rate as it
  starts, as on Windows, and puts the desktop back at the end. CRT picture works there too. Before, it only took a mode the
  system listed.
- **Overlay font** (Display): the text over the game is now in new letters at the screen's own size, outlined, with no boxes behind
  it (High contrast has them). Retro, in square dots, or Smooth, the launcher's font. An arcade monitor keeps the pixel letters.
  Overlay text is Normal, Large or Extra large.
- **Your own side art can be a JPG, GIF or BMP**, not only a PNG: `left`, `right` or `split` in the game's side-art folder (Side art >
  Show side art folder), of any size. A picture that is there and not shown now says why: another kind of file, another name,
  or one for Split while it is On. With your own picture shown, nothing is said of a missing cover any more.
- **Side art on Windows with an accent in your user name**: covers, your own pictures and the ones the launcher makes were not
  read or not written.
- **Developer in the launcher's Filter & Sort**: only the games by Cave, Psikyo, Toaplan, Raizing and so on, or Other for
  the makers of one game. The search finds games by their developer too.
- **Raiden Fighters 2 and Raiden Fighters Jet**, on Raiden Fighters' board ([docs/SEIBUSPI.md](docs/SEIBUSPI.md)): with free play,
  straight to the title, start at any stage or its boss (in Jet any of its levels, whichever course it is on), hit boxes, score by
  stage, touch movement 1:1, side art and online play.
- **Viper Phase 1 and its New Version**, on the same board: with all that the Raiden Fighters games have. Two versions in one tile
  of the Library: the first, whose special weapons run down a gauge, and the one that came after it.
- **Region in the Raiden Fighters games and Viper Phase 1** (the Board page): the game as it was sold in any of its 22 regions,
  Japan, the USA and Taiwan among them, from the one ROM set.
- **Nostradamus**, on a new board, Face's LINDA ([docs/LINDA.md](docs/LINDA.md)): with free play, the board's settings, start at
  any stage or its boss, hit boxes, touch movement 1:1 and online play. No board of its kind has been measured: it runs at
  the 60 Hz MAME has it at.
- **Daioh and Mad Shark**, on a new board, Seta's 68000 ([docs/SETA.md](docs/SETA.md)): with free play, the board's settings,
  start at any stage or its boss, hit boxes, touch movement 1:1 and online play. Daioh's fourth button is the bomb of the
  shot last held; its two-button Japanese panel is a setting.
- **Respawn in place, by Japhei**, for Daioh, Mad Shark and Nostradamus (the Mods tab, off unless chosen): a ship lost, or a
  game continued, goes on where it is.
- **The in-game menu in your own colors**: a cog beside Resume opens eight themes and every color of the menu, each set on
  a color wheel or typed as red, green and blue or hex. **Export theme** writes them to a JSON file, which works in any of
  these ports; to import one, put it in the `menu_themes` folder or drop it on the open menu. All the games share the choice.
- **Shader settings are the same in every game**: what you change under Display > Shader settings is kept for that shader in
  the whole collection, and no longer has to be set again in each game. Settings you had already made are taken from the
  first game you play with that shader.
- **The 68000 core's header comment** now says the trace bit is stored but trace exceptions are not modelled (issue #386).
- **Ketsui and Ketsui IKD 2007 Special: two new gadgets**. TO THE 2ND LOOP shows ships lost and bombs fired against the game's limit
  (6 together). BOSS names each of the 21 bosses and shows its health.
- **Start: Straight, no loading screen** (issue #100): straight to the title as before, the picture black until then instead of
  the word Loading.
- **check68k `--json FILE`** (issue #210): with `--cpu check` in the Cave 68000 runner (`hardware = cave68k`), an opt-in
  file of machine-readable JSON (`spelunk-check68k-1`): the counts, every mismatching block's registers, flags, cycles
  and writes (before, expected, got) and its `exit_status`. Without `--json`, the human output and exit codes are unchanged.
- **`tools/fx68kbench`: a synthetic 68k instruction-form bench** (issue #213). A small, ROM-free corpus of MC68000UM/ISA
  instruction forms (DIVU, DIVS, MOVEM, ABCD, Bcc, STOP, MOVE, interrupts and odd-address accesses) checked against
  the port's interpreter, with an optional external fx68k reference check.
- **GP9001 sprite clock budget, opt-in** (issue #388): `spelunk-headless` on the Toaplan 2 boards takes
  `SPELUNK_GP9001_SPRITE_CLOCKS=N` to override the sprites' 432 * 262-clock budget on both GP9001s where a board has
  two (Batsugun, Batsugunsp and Dogyuun) and `SPELUNK_GP9001_SPRITE_STATS=1` to print each frame's started, truncated
  and never-started sprites and dropped 8 x 8 pieces (a second `chip2` line for the second chip). Both are off by
  default and the default path is unchanged ([docs/TOAPLAN2.md](docs/TOAPLAN2.md)).
- **DoDonPachi Dai-Ou-Jou Black Label: two new gadgets**. BOSS shows the boss's health (and the first stage's two parts'), LASER
  DAMAGE what each hit of the beam, the aura and the rest takes. TO THE 2ND LOOP follows player 2 when they play alone, as the
  game's own test does.
- **Replay controls** (Replays page): Off hides the stick and buttons drawn over the game while a replay plays.
- **Fingers only, a touch profile with no buttons in play** (issue #396; Android, for now in Mushihimesama Futari Black Label and its
  Another Ver): the first finger steers and fires, anywhere on the screen, and lifting it stops both. A second finger on the
  picture is Bomb; under or beside it, Focus: a tap switches to it and back, and held it lasts until you lift it. The space
  around the picture, otherwise black, says which is on, RAPID or FOCUS, very dark.

### Changed

- **Raiden, Raiden II and Raiden DX run translated code**: their V30s' programs and their sound Z80's are made into C++ as the
  other games' are ([docs/NATIVE.md](docs/NATIVE.md)), on the same clocks as before. A build from source needs
  `tools/translatev30.sh` for them.
- **The 68000's code around each interrupt runs translated too** (1 to 4% of a game was interpreted there), with every interrupt
  taken at the same instruction as before. A build from source needs `tools/translate68k.sh` once more for each 68000 game;
  `tools/check_gen.sh` says which.
- **Armed Police Batrider and Mad Shark: an interrupt taken a few cycles late** by the translated code now and then (the sound CPU's in
  Batrider, a timer's in Mad Shark) is taken where the board takes it.
- **The sound Z80 runs translated code throughout**, in every game with one: up to 8% of its work, and DoDonPachi II's first seconds,
  were still interpreted. Nothing sounds or runs differently. A build from source needs `tools/translatez80.sh` (or
  `tools/translatev30.sh`) once more for each game; `tools/check_gen.sh` says which.
- **Batsugun, V-Five, FixEight and Dogyuun run their sound CPU's program translated too** (the NEC V25's), on the same clocks as
  before. A build from source needs `tools/translatev25.sh` for them.
- **DoDonPachi II runs the program of its protection chip's ARM translated too**, on the same clocks as before. A build from source
  needs `tools/translatearm.sh` for it.
- **Storm Blade and Twin Eagle II run translated code**: the V60's program and the ST010's, at the same speed of the board as before
  and with about half the work for your computer. A build from source needs `tools/translatev60.sh` for them.
- **The Raiden Fighters games and Viper Phase 1 run translated code**: the 386's program and the sound Z80's, at the same speed of the
  board as before and with about half the work for your computer. A build from source needs `tools/translatei386.sh` for them.
- **The Psikyo and Kaneko games on SH-2 boards, and four CV1000 versions, run translated code in every stage**: Strikers 1945 II
  and III, Dragon Blaze, Gunbird 2, Sol Divide, Space Bomber, Cyvern, Sengeki Striker, DoDonPachi Dai-Fukkatsu 1.0, Futari 1.0 and
  the 2007 Black Label, and Mushihimesama Matsuri 1.5. Code that had not been met while they were
  translated was interpreted. Nothing plays differently. A build from source needs `tools/explore.sh` for them, and
  `tools/check_gen.sh` now names a game whose translation is too old to keep the board's speed.
- **Toaplan's second board is drawn by the graphics chip**, as most other boards are: Battle Garegga, Armed Police Batrider, Battle
  Bakraid, Batsugun and the board's other games. The picture is the same, pixel for pixel.
- **Touch controls: no ring about the finger the ship follows** any more. It was under the finger, and with it gone the
  controls' picture is no longer made again, and given to the graphics chip, each frame the finger moves.

### Fixed

- **Armed Police Batrider's voices and sound effects were too high**: the board's second sample chip runs slower than its first (a
  sample every 165 clocks, not 132), and both ran at the first's rate, so what the second plays was a quarter too fast, almost
  four semitones up. The music was right. Save states from before still load; a replay recorded before may not play as recorded.
- **DonPachi (both sets) and DoDonPachi: the finger's way lost** under Touch movement 1:1 (Android), about a fifth of it at a
  middling speed: the ship was followed by the middle of its hit box, which moves by itself as the ship leans. A replay recorded
  in 0.15.0-beta.1 with Touch movement 1:1 in these three does not play as recorded any more.
- **DoDonPachi II's ship did not move with a slow finger** under Touch movement 1:1 (Android): the game keeps whole pixels, and
  the finger's way past the last one was lost each frame.
- **Raiden's ship moved in jerks under Touch movement 1:1** (Android, issue #456): four frames still, then a jump. The game keeps
  the ship's place to a sixteenth of a pixel, and the ship, not quite where the finger had it, was taken for one whose step was
  still to come, as in a slowdown.
- **Score by stage was wiped at the end of a game** where the game puts its score to 0 just before it is over (DoDonPachi
  SaiDaiOuJou): the stages now stay until the next game.
- **Raiden Fighters' see-through layers**: what the game draws half through was left out, the mission map's land among it.
- **A graphics driver reset no longer ends the game.** Windows resets a graphics card that has not answered for two seconds,
  and the game then crashed (reported in Deathsmiles Mega Black Label's swamp) or, with Processor between frames on Full,
  could freeze. It now sets its renderer up again and goes on, a frame or two lost and a line on the screen saying so; at a
  second reset it goes on with the Software renderer. `logs/game.log` has the driver's reason.
- **Score by stage past 9,999,999,999** in DoDonPachi SaiDaiOuJou, Dai-Fukkatsu (1.0, 1.5 and Black Label), Deathsmiles Mega
  Black Label and Akai Katana: the gadget read only the score's last ten digits, so passing ten thousand million looked
  like a new game. The stages before were lost and no best was kept, with Run-ahead on or off.
- **Run-ahead, rewind and online play on the 68000 boards**: after going back, a sound could start up to a frame late, where
  the chip is written to at a time the undone frames had left behind.
- **Samurai Aces, Gunbird, Strikers 1945 and Tengai: the test menu opens.** F2 and the menu's Test menu did nothing: these
  games look for the test switch only as the board starts. They now start the board again in it, and Reset game leaves it.
  Its row says where the DIP switches are: on the launcher.
- **The training tools' check** (`tools/check_tools.sh`) passed a game whose scripted run never left the title; the state line now gives the stage and score where a game has them, and the check fails when neither shows play, with DoDonPachi SaiDaiOuJou's stage and score now purely read.
- **CRT Royale no longer flickers** in the games made for a monitor on its side, with Scanline direction at Horizontal, or
  at Auto on a wide screen (issue #157): the shader took the taller picture for an interlaced one.

## 0.15.0-beta.1

Four more games: Raiden, Raiden II and Raiden DX, on two more boards (Seibu's), with training features, and Guwange:
Omen, an arrangement of Guwange Blue Label. The controller's sticks can be given to any action, the text over the
picture comes in four sizes, scenes can be exported on every board, and three CRT DOS shaders are added. On Android,
Auto shot and touch movement 1:1 come to more games, and Muchi Muchi Pork! and Deathsmiles no longer slow down twice on
some phones. Score by stage no longer loses its stages with Run-ahead on.

### Added

- **Overlay text** (Display): Small, Medium (the usual), Large or Extra large, for online play's names, chat and readings and the
  FPS, speed and input lag readouts. They are larger than they were, each dot a whole pixel of the board's, with a dark outline,
  so they read on a CRT too. A match's code is as large as fits.
- **Android TV**: the app is listed among a TV's apps, with a picture of its own.
- **CRT DOS shaders** (Shader): three of Retro Crisis' presets, a sharp computer monitor made for a 4K screen: clean, dirty
  (softer, the colours bleeding) and with scanlines.
- **Scene export on every board.** Save scene and Record clip now also work for the Psikyo, Seibu, Super Kaneko Nova
  System, SSV, Taito F2 and Toaplan games: tile layers, sprites (by priority where the board has them) and text apart,
  each layer whole also where another covers it ([docs/FEATURES.md](docs/FEATURES.md#scene-export)).
- **Raiden, Raiden II and Raiden DX measured against the FPGA cores**: the CPUs keep the cores' time to within some tens of clocks
  a frame, after a fault was put right in how long some of the V30's instructions take. How long the COP of Raiden II and DX
  takes is still not known ([docs/SEIBUV30.md](docs/SEIBUV30.md), [docs/SEIBUCOP.md](docs/SEIBUCOP.md)).
- **Raiden, Raiden II and Raiden DX: scores kept and side art.** Their rankings are kept from one launch to the next (the
  boards forget them at power off), and Display > Side art has their titles and fighters, drawn without the writing over them.
- **Raiden DX** (issue #399), on Raiden II's board with its own banks and third button (a faster shot). All three missions, with
  free play, straight to the title, the board's settings, and the training features: Start at stage (each stage of Bravo and
  Charlie, the extra stage too), Straight to the boss, Out of harm, Bombs and Ships never run out, and Hit boxes. The COP's time is
  not known, as in Raiden II ([docs/SEIBUCOP.md](docs/SEIBUCOP.md)).
- **Seibu's board with the COP, with Raiden II** (issue #399). One V30 and Seibu's own chip for the game's sums, its sprites
  unscrambled as the set is read. Free play, straight to the title, the board's settings, and the training features:
  Start at stage, Straight to the boss, Out of harm, Bombs and Ships never run out, and Hit boxes. How long the COP takes on a
  board is not known, so a busy scene may slow down less than a board's ([docs/SEIBUCOP.md](docs/SEIBUCOP.md)).
- **Seibu's two-V30 board, with Raiden** (issue #399). A V30 of its own, its clocks those of the chip (tested against nuV30's
  recordings of a real one), the board's sound chips and its own decryption of the sound program. Free play (the
  board's own switches), straight to the title, the board's settings, and the training features: Start at stage,
  Straight to the boss, Out of harm, Bombs and Ships never run out, and Hit boxes
  ([docs/SEIBUV30.md](docs/SEIBUV30.md)).
- **Guwange: Omen** (`guwangeo`), Coin-Op Game Studio's arrangement of Guwange Blue Label: grazing fills the skull meter,
  local cancels chain, OMEN X2 at a full meter, a hit box marker, a crimson palette. Made from your Guwange and Blue Label
  sets with the arrangement's kit; in the Library it is in Guwange's tile (its Version list). Blue Label's training,
  board settings and side art all hold.
- **Music volume and Effects volume** (Sound) in the PGM games and in DonPachi, DoDonPachi, Dangun Feveron, ESP Ra.De. and
  Guwange, as the CV1000 games have them.
- **The sticks can be given to any action**: each way of the right stick, and of the left one, in the launcher's
  Controllers page and in the game's own Set up buttons. The right stick was not heard at all. A way of the left stick
  given to something does that alone, so a stick can be turned a quarter for a screen held upright.
- **A controller's layout set up in the launcher works in the game**: Set up buttons (Controllers) was kept for the
  launcher alone, so the game played the controller as if it had not been set up. The layout keeps the right stick now
  too (one saved before has none: Reset to default, or set it up again). An arcade stick the system knows only as a
  joystick plays as well, as it did in the launcher.
- **A red close button in the launcher**, always at its top right: with a gamepad, Right along the tabs gets to it. It was
  there only in full screen, and not in Steam's game mode, so a gamepad alone could not close the launcher.
- **Pink Sweets Japhei Label in the Version list**: Japhei's arrangement is a mod of its own beside Suicide Club, always
  on there, with its own settings, saves and best scores. It takes the ROM set Pink Sweets has. The switch in the game's
  own menu stays.
- **Auto shot in more games** (Android, Controls → Touch profile): it was only offered where the game's buttons begin
  with Shot and Bomb. BOMB is now the game's bomb wherever it is, so Muchi Muchi Pork!, Espgaluda II, Mazinger Z and
  Twin Eagle II have it (their other button, as LARD or KAKUSEI, between FOCUS and BOMB); Espgaluda and ESP Ra.De.
  with the guard barrier in BOMB's place (ESP Ra.De.'s FOCUS holding its laser, its own button), Space Bomber with
  Capture, and Sol Divide with the MAGIC and SWORD/SHOT it was given (neither was ever seen). Deathsmiles and its
  MegaBlack Label fire the way the character faces, the lock shot held from the start (UNLOCK, LOCK), with a big TURN
  by BOMB and POWER for Power-up; Pink Sweets and its Suicide Club have ROSE for the Rose Cracker, which lets the shot go
  while its gauge fills (a tap for as long as it takes, or as long as it is held), Pink Sweets FORM and SPEED too, for
  the Rose Hips' formation and the ship's speed. Espgaluda's buttons named as they are (Kakusei, Guard barrier, Full
  auto), and Cyvern's third (Full auto); Sengeki Striker's Rapid and Guwange's Button C (its Blue Label's and Omen's
  too), which do nothing in play, are not shown.
- **Touch movement 1:1 in twelve more games** (Android, Controls): Hotdog Storm, Sengeki Striker and Cyvern, Raiden, Raiden II,
  Raiden DX and Raiden Fighters, Truxton II, DoDonPachi II, Storm Blade, Twin Eagle II and Gun Frontier. In all twelve
  the field is wider than the screen, and the view follows the ship sideways as it does with the game's own steering; in
  Truxton II, DoDonPachi II and Gun Frontier, whose view catches up a frame or more late, the ship stays under the finger
  while it does. In Twin Eagle II a shot's push back does not move the ship off the finger, and a ship spinning after a
  hit is steered too.
- **The game window remembers where it was and how large it was**, in windowed mode: each game's `settings.ini` keeps
  its place and size (`[window]`) and puts them back at the next start where its title bar can still be grabbed on a
  screen. The window's shape (`shape`) is kept too: when the picture's shape, or the side art or gadgets widen it,
  changed since, only its place and height are put back and the width fits the new shape. Full screen and maximised
  windows are not kept.

### Changed

- Opening a game executable without arguments uses the launcher’s saved ROM path and settings. If the set is missing, the launcher opens that game’s setup page.
- **Gadgets in Tate mode** follow Display > Menu orientation: on a monitor turned on its side they are turned with the game and
  stand in columns above and below the picture.
- **Replays with Touch movement 1:1** (Android): a replay can be recorded with it on, and plays exactly as it was; so does
  the practice point's replay of the last attempt. It was let go while one was recorded, as a replay kept only the
  controls and not where the ship was put. Such a replay is of a new format, not played by a build before this one;
  replays recorded before play as ever.
- **Battle Garegga's tinted bullets** cost less each frame: their shades now come from a table of the 256 brightness
  values instead of a power worked out for each of the 2,048 palette entries; the picture is the same.
- **A loading screen** while the game is run unseen to where something begins (the title, a stage, a boss, a training
  session, a jump in a replay), in place of the glimpses of the game racing there.
- **A Mods tab in the in-game menu** for the options by Japhei, which were on the Game page.
- **Auto shot's top button says what the shot held does in each game** (Android), every button having been measured in all
  of them. It is not always a focused shot: CHARGE in Mazinger Z and Raiden Fighters, BOOST in Kingdom Grandprix (the
  speed booster), LOCK in Ibara and Air Gallet (the options stay at their angle, or where they are). In Batrider and
  Battle Bakraid, where it is the shot let go that charges, AURA lets it go for the aura and the stronger attack after
  it. Where the shot held does nothing more than the shot by turns there is no button: Battle Garegga, Dogyuun, FixEight,
  Gun Frontier, Hotdog Storm, Raiden, Raiden II, Raiden DX, Sengeki Striker, Sorcer Striker, Storm Blade, Truxton II,
  Twin Eagle II and V-Five.

### Fixed

- **Black frame insertion with a shader** no longer goes black on a graphics driver that smooths the window by itself (an
  antialiasing override in NVIDIA's settings): the picture shown again was still copied the way that was mended for every
  other picture in 0.12.0.
- **Score by stage lost the stages before and kept no best** in the middle of a game, with Run-ahead on, in every game: a hit
  shown a frame or two ahead and then not made took the score down, which was read as a new game. The gadget now reads
  the game's own frames only.
- `--features` on the command line refuses a value a feature does not have, and lists the ones it has. `start_stage=6` in Gun
  Frontier asked for a seventh stage (they count from 0: the sixth is 5) and stopped on a white screen. The menu was right.
- **Muchi Muchi Pork and Deathsmiles on phones**: where the board slows down, some phones slowed down again on top of it,
  unevenly and with the sound breaking up. These games make their zoomed pictures in the same few places of the video
  memory, hundreds a frame, and the GPU waited for each before the next; now each has a place of its own. The board's
  slowdown and the pictures are the same as before ([docs/NATIVE.md](docs/NATIVE.md)).
- **PGM games (Ketsui, DoDonPachi Dai-Ou-Jou): sound after the test menu's Exit**: leaving the test menu resets the
  sound chip while the board runs, and the reset made a silent sample for every sample time since power on, so the game
  was silent for as long as it had run; the chip's clock now goes on from the reset.
- **Score by stage in SaiDaiOuJou, Mushihimesama Matsuri, Raiden II, Raiden DX and Twin Eagle II** counts a stage's
  results (items, hits, no miss, bombs, medals) in the stage they were made in: these games pay them after moving on to
  the next stage, and they were counted there. Best scores kept for a stage before this may be off by a bonus.
- **Score by stage in Twin Eagle II** goes on through the second stage, where it stopped, and ends with the game.
- **Score by stage in Sorcer Striker** has a line for each of its seven stages and the second loop's: every stage from the
  second on was counted as stage 2, and a new game could begin there. Best scores kept for its stages 1 and 2 before
  this may be wrong.
- **Big Picture flashed on Windows**: a console window opened and closed behind it over and over, bringing up the task
  bar, when a game without a video was shown. The game now plays in Big Picture with no window of its own.
- **Big Picture plays a game never started before**: its live picture did not come until the game had been played once.
- **Date added** in the launcher's Filter & Sort sorts by the day each game came to Spelunkomp; it did nothing.
- **Covers for ten games** that had none.
- **Storm Blade's hit boxes** are on the ships, enemies and bullets wherever the ship is: they were off sideways by as much
  as the picture had moved with it.
- **Z80: the block I/O instructions' flags** (INI/IND/INIR/INDR and OUTI/OUTD/OTIR/OTDR) follow the chip: S, Z and
  X/Y from B after its decrement, N from the byte moved, H and C together when its sum with C + 1 (INI), C - 1 (IND)
  or L after HL's step (OUTI/OUTD) carries out of bit 7, and P/V from the parity of the sum's low three bits and B.
  Only C had been kept, N set and Z set at B = 0. Translated Z80 code needs no translating again: block I/O always
  runs in the interpreter.
- **Storm Blade: a ship flying is in play**, not only one coming in: Bombs and Ships never run out filled the count up
  only as a new ship came in (a bomb used later stayed used), and the Auto shot touch profile (Android) saw no ship in
  play for most of the game.
- **Ibara Kuro's button labels** on the Controllers page and Set up buttons: button 3 is Full auto and button 4 is
  Formation; they were the other way round.
- **`tools/pgm_board.py` leaves no temporary folder behind**: every run copied the player's ROMs into the system's
  temporary directory and never removed it.
- **Auto shot fires** (Android) **in Muchi Muchi Pork!, Pink Sweets, its Suicide Club and Ibara**, where it pressed a Full
  auto button the games never read; in DoDonPachi, whose board comes with Full auto off; and in Kingdom Grandprix and
  FixEight, where Touch movement did not follow the finger either (the ship was looked for at a moment when the game's
  lists are empty). V-Five's shot is held, which fires nearly twice as fast as pressing it again and again,
  and so is Raiden DX's own rapid shot.
- **Touch controls with run-ahead on** (Android): in Mushihimesama, Matsuri and Space Bomber the ship was not found, so that
  it did not follow the finger and Auto shot did not fire.
- **Touch movement 1:1 at the sides of a field wider than the picture** (Android): with the finger the view stopped 15 to
  40 pixels short of the field's side in DonPachi, DoDonPachi, Dai-Ou-Jou, Ketsui, Espgaluda, Mushihimesama, Batsugun, Air
  Gallet, Truxton II, the Raiden games and others, where it goes on only as the stick is pushed against the edge.
- **Raiden Fighters' backgrounds** came apart from the view under Touch movement 1:1 (Android), and showed what is beyond
  the map at the side.
- **Touch movement 1:1 in the board's own slowdown** (Android): the ship is put only between the game's frames, never in the
  middle of one that takes two or more of the screen's. There the ship lost part of the finger's way, as in Muchi Muchi
  Pork! and Deathsmiles.
- **Raiden DX's missions**, which only Start picks, take the shot too (Android), and Matsuri's mode, shot and ship are no
  longer chosen by Auto shot firing.
- **CHARGE holds the shot until it is charged** (Android), as long as each character takes, lit meanwhile: it was held too
  short for two of Samurai Aces' six and some of Gunbird's, and far too long in Strikers 1945 and Tengai. In Mazinger Z
  Touch movement 1:1 goes on through the beam.
- **TURN in Deathsmiles** (Android) does nothing between two stages, and each stage begins with the character firing the way
  it goes, not as TURN was left.
- **LARD in Muchi Muchi Pork!** (Android) takes the Lard form and fires its laser until SHOT is pressed or the meter is
  empty: the shot, fired again at once, ended it before it began.
- **Sound on Android** goes to the phone at the phone's own rate: at the games' own, Samurai Aces, Raiden II and Raiden DX
  crackled.
- **Buttons named as what they do**: Ibara has three, the third its Formation; Muchi Muchi Pork! has three and Storm Blade
  two; V-Five's second takes a power-up from its bar, it is no bomb; Pink Sweets' second is the Rose Hips' formation, and
  Suicide Club's third is its shot, the first slowing the ship.
- **Touch buttons with a long name** have it in letters as large as fit, no longer half the size of the others'.

## 0.14.0-beta.1

Eleven more games on five more boards: Gun Frontier (Taito F2), Storm Blade and Twin Eagle II (Seta SSV), Raiden
Fighters (Seibu SPI), Cyvern and Sengeki Striker (Kaneko Super Nova), and Samurai Aces, Gunbird, Strikers 1945, Tengai
and Space Bomber (Psikyo), all with training features. The CV1000 games' exact slowdown costs about half of what it
did, saving a state no longer holds the game, and Score by stage keeps your best scores in nearly every game. The port
speaks Korean, touch movement 1:1 comes to 34 more games on Android, and saves and settings left behind by a December
launcher update are back.

### Added

- **Frame time**, a gadget every game has (Display > Gadgets > Frame time graph): how long this machine works on each
  frame, as bars against the board's own frame time: green with time to spare, yellow, then red at the line where frames
  begin to drop, so how close a game is to that shows while it still runs at full speed.
- **Korean**: the features' names and descriptions, the boards' options, the launcher's pages and the notices over the
  picture, beside Spanish and Brazilian Portuguese; and the shared menu's and launcher's Korean corrected. The games'
  own words are as they were.
- **Taito's F2 system, with Gun Frontier.** The 68000's program and the Z80's sound driver translated, the board's
  tile and sprite chips written fresh, and the frame, its interrupts and the chips' waits timed as the MiSTer core has
  them. Free play, straight to the title, the board's switches on the Board page, and the training features: Start at
  stage, Straight to the boss, Out of harm, Bombs and Ships never run out, and Hit boxes
  ([docs/TAITOF2.md](docs/TAITOF2.md)).
- **Gun Frontier: Japhei's options**, from their Gun Frontier PC (the Game page, each off unless chosen): Respawn in
  place, Full power, Damage to enemies, Faster shots and More from items.
- **Sengeki Striker: Respawn in place**, by Japhei, on its Game page (off unless chosen): from stage 3 on, a ship lost,
  or a game continued, goes on where it was lost, as the game does in stages 1 and 2, not from the section's start.
- **Pink Sweets: Japhei Label**, Japhei's own arrangement of the game, as one switch on its Game page (off unless
  chosen): bombs on Button 4, 40 pieces to a bomb and pieces from every item taken, with a counter over the status bar
  for each player; the rank held at its easiest; shots twice as strong; an item from every carrier, extends about four
  times as often; and its lettering on the title. It works online, where the host's choice is the match's.
- **Seta's SSV board, with Storm Blade**, from Japhei's Storm Blade PC port: its V60, ES5506 and ST010 cores and its
  picture. Free play, straight to the title, the board's settings, and the training features: Start at stage, Straight
  to the boss, Out of harm, Bombs and Ships never run out, and Hit boxes; and Japhei's Continue in the final stage
  ([docs/SSV.md](docs/SSV.md)).
- **Twin Eagle II** on the SSV board, from Japhei's port: free play (the board's own switch), straight to the title, the
  board's settings, and the training features: Start at stage, Straight to the boss, Out of harm, Bombs and Ships never
  run out, and Hit boxes.
- **Seibu's SPI board, with Raiden Fighters.** A 386 of its own (tested against SingleStepTests' recordings of a real
  chip), the YMF271 sound chip, and the board's decryption of its graphics. The samples the game takes
  minutes to copy into the board's flash at its first start are put there as it loads. Free play, straight to the
  title, and the training features: Start at stage (both loops), Straight to the boss, Out of harm, Bombs and Ships
  never run out, and Hit boxes ([docs/SEIBUSPI.md](docs/SEIBUSPI.md)).
- **Psikyo's first boards, with Samurai Aces, Gunbird, Strikers 1945 and Tengai.** The 68000 core runs as their 68EC020
  (its own instructions, operands, stack frames and times, from its manual), interpreted and translated; the two tile
  layers and zooming sprites, and the YM2610 and YMF278B sound sides, are new. Free play, straight to the title, the
  board's switches on the Board page, and the tools every board has ([docs/PSIKYO.md](docs/PSIKYO.md)).
- **Training features for Hotdog Storm**: Start at stage, Straight to the boss, Out of harm (no blinking), Bombs and
  Ships never run out, and Hit boxes (the ship, bullets, enemies, shots and ground enemies).
- **Training features for Samurai Aces, Gunbird, Strikers 1945 and Tengai**: Start at stage (both loops), Straight to
  the boss, Out of harm, Bombs and Ships never run out, and Hit boxes.
- **Show side art folder**: a row on Display > Side art that opens the folder your own left.png, right.png and
  split.png go in; a picture put there shows at once, without starting the game again.
- **Space Bomber** (`sbomber`, Psikyo, 1998) on Psikyo's PS3-V1 board: free play, straight to the title, the board's
  slowdown, and its training features: Start at stage (any part of its six worlds), Out of harm, Ships never run out,
  and Hit boxes ([docs/PSIKYOSH.md](docs/PSIKYOSH.md)).
- **Kaneko Super Nova (SKNS) board, with Cyvern: The Dragon Weapons and Sengeki Striker.** Reuses the SH-2 CPU core,
  on-chip peripherals, static translator, SH-2 bus/cache slowdown model and YMZ280B sound chip, adding Kaneko's
  VIEWIII-A ROZ/line-scroll tilemaps, SPCII-A/B RLE-compressed scaling sprites, HIT chip, MSM6242 RTC and NVRAM. Both
  games include free play, straight to the title, board slowdown, and full training features: Start at stage, Straight
  to the boss, Out of harm, Bombs and Ships never run out, and Hit boxes ([docs/SKNS.md](docs/SKNS.md)).
- **Truxton II: Respawn in place**, by Japhei (the Game page, off as ever unless chosen): a ship lost is replaced where
  it was lost and the stage goes on, bosses and all, as in Batsugun, instead of from the last checkpoint; a continue
  goes on from there too.
- **V-Five: Respawn in place**, by Japhei, from their Grind Stormer (the Game page, off unless chosen): a ship lost is
  replaced where it was lost and the stage goes on, instead of from the last checkpoint; a continue goes on from there
  too, and the music plays on.
- **Dogyuun: Respawn in place**, by Japhei, from their Dogyuun port (the Game page, off unless chosen): a ship lost
  is replaced where it was lost and the stage goes on, as the game already does with two players, instead of from the
  last checkpoint; a continue goes on from there too.
- **VSync** (the Display page, off by default): each picture waits for the screen's refresh, so it never tears. Off, a
  frame is shown the moment it is done, as before.
- **The launcher's text and UI scale**: 75% to 300%, at the top of Settings, shown as you choose it.
- **Date released** in the launcher's Filter & Sort.
- **Touch movement 1:1 in more games** (Android, Controls): the rest of the CV1000 games (Espgaluda II, Ibara and
  Ibara Kuro, Pink Sweets and Pink Sweets Suicide Club, Muchi Muchi Pork!, Deathsmiles and its MegaBlack Label, Akai
  Katana), Ketsui and its IKD 2007 Special, Espgaluda, ESP Ra.De. and Dangun Feveron; Psikyo's games (Strikers 1945 II
  and III, Gunbird 2, Dragon Blaze, Sol Divide and Space Bomber, each character within its own edges, and Samurai
  Aces, Gunbird, Strikers 1945 and Tengai); Air Gallet and Mazinger Z; Battle Garegga, Armed Police Batrider, Battle
  Bakraid and Sorcer Striker; and Batsugun and its Special Version, Dogyuun and V-Five. Where the field is wider than
  the screen (Ibara, Pink Sweets, Muchi Muchi Pork!, Battle Garegga, Batrider, Bakraid), the view follows the ship
  sideways as the game's own steering moves it.

### Changed

- **The board's exact slowdown costs far less on the CV1000 games**: a busy frame takes a bit over half the time it did
  (Akai Katana's first stage on a Steam Machine: 5.7 to 2.9 ms), with every cycle, and so every frame, the same as
  before. Run-ahead and slower devices gain the most ([docs/SLOWDOWN.md](docs/SLOWDOWN.md)).
- **Saving a state no longer holds the game for half a second**: a CV1000 game's state is 75 MB, and compressing it
  took that long. It is compressed and written in the background now, while the game goes on; one loaded straight
  after it was saved is that one. The files are the same as before, and older ones, compressed or not, still load.
- **The launcher shows covers by default**, and downloads the missing ones as it starts. Reset filters is first beside
  Search games, in pink, and the button "ROM set, board and more" is now "Game settings".
- Frame advance is no longer a row in the menu: P stops the game and O goes on a frame at a time, as before.
- **Your best scores in the gadget Score by stage**: the best total you have made (PB), every stage of the loop with
  the ones still to come, and under each stage finished how it stands against your best there: yellow for more, red for
  less. Kept for each game, and for each mode of Mushihimesama and Futari. A game counts when it begins at the first
  stage and is played without a continue, the training features that make it easier, rewind, the practice point, a
  loaded state or slow motion; not in replays or online. Display > Gadgets > Best scores clears them.
- **Score by stage and best scores in 16 more games**: Battle Garegga (each mode its own bests), Air Gallet, Batrider,
  Batsugun and its Special Version, Battle Bakraid, Cyvern, DoDonPachi II (Practice apart), Samurai Aces, Gunbird,
  Gunbird 2, Strikers 1945, II and III, Tengai and Dragon Blaze. Where a game shuffles its stages, the panel counts them
  in the order played. Batrider and Battle Bakraid's side art now follows the stage played.
- **Dai-Fukkatsu's touch BOMB button reads BOOST in the Power style** (Ver 1.0, 1.5 and Black Label, Android), where
  the bomb button switches the shot between Normal and Boost and there are no bombs to drop (`Game::touchLabel`).
- **Auto shot in Psikyo's games** (Android): the shot held there charges an attack rather than firing a laser, so the
  top button is no longer FOCUS, which held the shot for good and, in most of them, stopped the ship firing. It is the
  game's own instead (`touch_auto_shot_top` in game.cfg): MAGIC in Dragon Blaze and CHARGE in the others, which hold
  the shot from a tap long enough for the attack and then let go (Gunbird 2's CHARGE is its third button, which does
  it at once). In Sol Divide it switches what is fired by turns between the shot and the sword, and a big MAGIC presses
  the two together to cast the magic chosen (`touch_auto_shot_both`).
- **Score by stage and best scores in more games:** Ibara and Ibara Kuro Black Label, Muchi Muchi Pork, Pink Sweets
  and its Suicide Club, Mushihimesama Matsuri Ver 1.5, DoDonPachi SaiDaiOuJou, Mazinger Z, Hotdog Storm, Truxton II,
  V-Five, Sorcer Striker, Kingdom Grandprix, Sengeki Striker, Space Bomber, Sol Divide, Storm Blade, Twin Eagle II and
  Raiden Fighters (Sol Divide's score, which the game never shows, too). The attract show's demonstrations, which score
  too, are left out.
- **Score by stage and best scores in Dogyuun, FixEight and DoDonPachi Dai-Fukkatsu** (1.5, 1.0 and Black Label). The
  attract show's demonstrations, which score too, are left out.

### Fixed

- **Saves and settings from before are back**: a launcher update in December kept each game's things in a new folder and
  began with an empty one, leaving the old folder unused. The old folder is now moved in, and where the game has been
  played since, the two are joined: nothing is written over, and a file both have is kept in `earlier/`.
- **Sound with run-ahead on, on the Seibu SPI, Psikyo SH-2, Kaneko Super Nova and SSV boards**: in play, the input
  lag readout's frames were heard as well as the game's own, so the sound ran about twice as long, and at a change of
  run-ahead's frames a sample was lost. Only the game's own frames are heard now.
- **Gadgets beside a wide picture**: Deathsmiles, MegaBlack Label and Akai Katana filling a 16:9 screen left less than a
  panel's width at the sides and showed none. The panels are drawn smaller there, so they fit; the picture is as it was.
- **Score by stage** counts the bonus of a stage's end in the stage it was made in, also in Mushihimesama and
  Espgaluda II, whose results are paid after the game has moved on to the next stage. In Dangun Feveron, whose score
  begins at 0 again each stage, it keeps every stage's and the total, and in Mushihimesama the score no longer jumps by
  4,294,967,296 for part of a stage.
- **Score by stage** no longer shows the score of the attract show's demonstration in Mushihimesama and Espgaluda.
- **Score by stage** keeps the stages before when you rewind, go back to the practice point or load a state made in the
  same run: a score that went down was always taken as a new game.
- **Windows: scores, settings, save states and replays are kept every time.** Only the first save of each file was: a
  later one could not take its place. Saves in a folder with an accent in its name work too.
- **The launcher names each game's board**: Psikyo's SH-2 games were shown, and filtered, as CV1000 games.
- **Razer Panthera (PS4) on Linux, the Steam Deck and Steam Machine**: a game closes at once, and reads the stick from its
  first frame. SDL sent the stick a rumble packet it never takes, and waited 5 seconds on it.
- **68000: CHK's N flag** is now set when its value is negative and cleared otherwise, as the manual says, whether or
  not the instruction traps: it had been left as it was when CHK was in bounds.
- **Z80: R's top bit** keeps its value while the low seven bits count on each M1 cycle (only `LD R,A` writes bit 7):
  the interpreter and the translated code had incremented the whole byte, so bit 7 followed the wrap. Translated Z80
  code needs translating again (`tools/translatez80.sh`).
- **SH-3: unknown on-chip registers** are kept by their full address instead of a six-bit hash, so two registers that
  hashed to the same slot (such as 0xFFFFFF00 and 0xFFFFFF40) no longer overwrite each other.
- **CV1000 sound: the YMZ770 sample clock** keeps the exact fraction of a CPU cycle when a phrase changes its sample
  rate, instead of dropping it at each change; the phase is saved with the state. CV1000 save states and replays made
  by earlier versions are refused, as their layout is another.
- **Espgaluda II's Ships never run out** kept one ship, but the game's count has the ship flown in it: the third ship
  lost still ended the game, and the game stood still at the continue with the count put back. It now keeps two.
- **The touch controls' START label** (Android) was still half the size of MENU's and COIN's where a phone's
  navigation bar leaves a little less room under the picture: the bottom row is now a little larger there.
- **Tengai's Ships never run out** let the game end: the count has the ship flown in it, so it is kept at 2, not 1.
- **CV1000 sound: the AMM decoder's 16-bit samples** are rounded to the nearest step (halves away from zero) instead
  of adding 0.5 and truncating toward zero, which left negative samples up to half a step out; the decoder now
  meets ISO/IEC 13818-4's full accuracy limits on the Layer II conformance streams it takes (tests 24-31, 34, 35).

## 0.13.0-beta.1

Psikyo's SH-2 boards arrive with five games (Strikers 1945 II, Sol Divide, Gunbird 2, Strikers 1945 III and Dragon
Blaze), alongside five more Toaplan games (Dogyuun, FixEight, Truxton II, V-Five and Batsugun Special Version), all
with full training features. New gadgets for Cave's CV1000 games and Battle Garegga (rank, next item, bullet colour
and hidden ships), 1:1 touch movement and reworked auto-shot controls on Android, lighter CPU use on CV1000 with
Slowdown off, and fixes for Batrider's sound mix and Batsugun's fade slowdown.

### Added

- **Psikyo's SH-2 boards, with Strikers 1945 II, Sol Divide, Gunbird 2, Strikers 1945 III and Dragon Blaze.** The SH-2 is the CV1000's SH-3
  core built as an SH-2, its translated code checked against the interpreter; the PS6406B's sprites, scaling layers
  and blending, and the YMF278B's music, are new. Free play, the board's slowdown (from the SH-2's
  manual: not measured on a board), and the training features: Start at stage (either loop), Straight to the boss, Out
  of harm, Bombs and Ships (in Sol Divide, Magic and Life) never run out, and Hit boxes
  ([docs/PSIKYOSH.md](docs/PSIKYOSH.md)).
- **More gadgets** (Display > Gadgets): Mushihimesama's rank as a graph and what it is made of; Espgaluda II's
  Kakusei multiplier (to 100, 500 in a Zesshikai); Futari's counters in every set (the counter and the total, or
  Maniac's and God's multiplier and its meter); Akai Katana's gold coins and what they would score now; Deathsmiles'
  and MegaBlack Label's item counter and Power-up, the overall counter, and Death Mode.
- **Dogyuun** (`dogyuun`, Toaplan, 1992) on its TP-022 board, two GP9001s (first drawn over the second) with 16-bit
  word-swapped tile ROMs and a 12.5 MHz 68000 and scrambled NEC V25 (`nitro`): free play, straight to the title, the
  board's DIP switches and region jumpers on the Board page, the training tools, run-ahead and online play every board
  has, and its training features: Start at stage (all ten), Straight to the boss, Out of harm, Bombs and Ships never
  run out, and Hit boxes.
- **FixEight** (`fixeight`, Toaplan, 1992) on its TP-026 board, one GP9001, RAM text tile graphics, a NEC V25 with
  scrambled opcodes (`ts001turbo`), and a 93C46 16-bit EEPROM on the V25's P0 port: free play, straight to the title,
  EEPROM persistence (`eeprom.bin`), the training tools, run-ahead and online play every board has, and its training
  features: Start at stage (all seven), Straight to the boss, Out of harm, Bombs and Ships never run out, and Hit boxes.
- **Truxton II** (`truxton2`, Toaplan, 1992: Tatsujin Oh) on its TP-024 board, one GP9001, a text layer whose tiles
  live in RAM, and a YM2151 and OKI MSM6295 driven directly by the 68000 with no sound CPU: free play, straight to the
  title, the board's DIP switches and region jumpers on the Board page, the training tools, run-ahead and online play
  every board has, and its training features: Start at stage (any of its six), Straight to the boss, Out of harm, Bombs
  and Ships never run out, and Hit boxes.
- **V-Five** (`vfive`, Toaplan, 1993: the Japanese Grind Stormer) on its smaller board, one video chip and a V25 whose
  program's opcodes are scrambled (the V25's secure mode, now made): free play, straight to the title, the board's DIP
  switches on the Board page, the training tools, run-ahead and online play every board has, and its training
  features: Start at stage (any of its six), Straight to the boss, Out of harm (the game's own invulnerability), Bombs
  and Ships never run out, and Hit boxes.
- **Batsugun Special Version** (`batsugunsp`), with every feature the original has, in the Library under
  Batsugun's tile.
- **Next item gadget** (Battle Garegga, Display > Gadgets): the item the next drop leaves (power, medal, option), the
  kills still to go to it, and the three after it, as M2's port shows them.
- **Bullet colour** (Battle Garegga, Display > Bullet colour): the enemies' bullets and missiles in shades of pink,
  cyan, green or white, to stand out from the explosions and the ground, as M2's Rev.2016 offers. Only the picture
  changes: replays, online play and the game itself are as before.
- **Hidden ships** (Battle Garegga, Game > Unlock hidden content): Gain, Chitta, Miyamoto and Bornnam on the select
  screen without the title's code.
- **Rank gadget** (Battle Garegga, Display > Gadgets): the game's rank as a graph over the last half minute and a
  share from the easiest to its floor, as M2's port shows it.
- **Touch movement 1:1** (Android, Controls; in Mushihimesama and its Matsuri Ver 1.5, Futari 1.0, 1.5 and Black
  Label, DonPachi, DoDonPachi, Dai-Ou-Jou and its Black and Blue Labels, Dai-Fukkatsu 1.0, 1.5 and Black Label, and
  SaiDaiOuJou): following the finger, the ship goes exactly as
  far and as fast as the finger, as in Cave's own phone ports, instead of at the game's own speed. It still leans as
  it moves and is held at the game's own edges, and keeps up with the finger through the game's own slowdown (a
  frame of the screen in which the game's frame did not run is not taken for the game moving the ship); off unless
  chosen, and not used while a replay is recorded or online. A game offers it by putting its ship where it is told
  (`Game::moveShip`).
- **Auto shot buttons** (Android, Controls): FOCUS and BOMB at the right for the left hand, Coin and Start then at the
  left.

### Changed

- **Auto shot's buttons** (Android): FOCUS over a larger BOMB in one column near the left edge, and Menu in the middle
  of the bottom row, away from them; no STOP button (the profile fires Full auto). A game's one more button
  (Dai-Fukkatsu's HYPER) is between FOCUS and BOMB, away from the steering thumb; buttons the profile does without
  are not shown (`touch_auto_shot_hides` in game.cfg: Futari's Rapid and DoDonPachi II's Rapid shot, as the profile
  fires; SaiDaiOuJou's Hyper, whose hyper is the bomb button's). FOCUS and RAPID no longer flicker on screens where
  the ship is there only every other frame. Where the ship cannot fire (a boss's end, a stage's tally: its shots not
  out for a second) the top button is SHOT, to hurry the tally on, and FOCUS again, from the shot, once they are.
- **The picture held upright with the touch controls** (Android) is no longer at the very top of the screen: it is
  below the status bar and a camera's cut-out, and out of a phone's rounded corners.
- **CV1000 games with Slowdown on None take far less of the processor** (46% to 73% less in the three
  games measured, on a Mac): the games' wait for the blitter is worked out instead of run, as their wait for
  the next frame was. They play exactly the same. Arcade perfect, Light and Lighter already did this.

### Fixed

- **V-Five from a split or merged set**: its tiles are looked for in the parent's zip, `grindstm.zip` (or .7z), beside it.
- **Touch controls** (Android): a second finger put down away from the buttons, as a thumb that misses one does, no
  longer takes the steering from the finger followed: it does nothing, unless slid onto a button.
- **Touch controls in Dai-Fukkatsu** (Ver 1.0, 1.5 and Black Label, Android): with Type B chosen at the control
  select, which swaps the autofire and Hyper buttons, Auto shot fired the Hyper button instead of the autofire, and
  the HYPER button was the autofire. The touch controls now follow the game's choice (`Game::touchButtons`); the keys
  and a gamepad are as bound.
- **Auto shot in Dai-Ou-Jou** (Android): a laser bomb from FOCUS, two seconds and more without the ship's shots, was
  taken for a stage's end: the top button turned to SHOT and FOCUS was let go. A bomb's own time no longer counts.
- **Auto shot in SaiDaiOuJou** (Android): the top button turned to FOCUS a dozen seconds before the game began, the
  ship being in the game's memory through the mission's start: it now waits until the ship is the player's.
- **The touch controls' START label** (Android): upright with Display → Scaling at Fill the window, the bottom row's
  buttons are a few pixels smaller, and START's label (five letters) dropped to half the size of the others. A label
  is now as large as fits inside its button's ring.
- **Armed Police Batrider's sound effects** (shots, hits, explosions): fixed the dual-OKI mix in `machine/cave_z80.cpp` to MAME's shares (YM2151 0.25, each 12-bit OKI 0.5) — previously the OKIs were scaled as 14-bit (`* 2.4` vs FM `* 0.6`), leaving ADPCM sound effects 8× too quiet under the FM music.
- **Batsugun's fade slowdown** (after ship select and boss defeats): enabled horizontal-blank `hsync` in `Toaplan2::LineCounter` for Toaplan's own boards (`m_batsugun`, `m_truxton2`, `m_fixeight`) so Batsugun's palette upload loops (`00066E`) wait per scanline instead of stalling a full frame per chunk.
- **Batsugun's Bombs never run out** refilled the wrong byte (the ship's hit box): it now keeps the bombs at three.

## 0.12.0-beta.1

Three games from beyond Cave's boards: Battle Garegga, Sorcer Striker and Kingdom Grandprix on Toaplan's second
board, matched frame by frame against the Raizing FPGA core, Garegga with every training feature and the other two
with hit boxes. Shader settings while playing, black frame insertion on 120 Hz and faster screens, Set up buttons in
the in-game menu, and save states from a gamepad button.

### Added

- **Black frame insertion** (Display > Black frame insertion): on a screen of 120 Hz or faster (180, 240, 360 Hz and
  up), black frames between the game's frames clear its motion blur. Sharpest shows one lit frame in each game frame,
  Brighter half of them. It rests while the menu is open, paused or fast forwarding.
- **Set up buttons in the in-game menu** (Controls page): pick a controller, then press the button you want for each
  control as it lights up on a picture of the panel, as in the launcher.
- **Save states from a gamepad button**: Save state, Load state and the slot before or after can be given buttons on
  the Controllers page. Each slot shows the stage, the score, when it was saved and a small picture of the screen.
  A game's folder now goes inside Spelunkomp's own (`Spelunkomp/Games/<game>`); folders from before are moved in once.
- **Shader settings while playing**: Display > Shader settings lists the shader's own settings (scanline strength, mask,
  curve, brightness and the rest, as its maker named them) and changes the picture as you step them. Each shader keeps
  its own, and Default puts a row back to the shader's value.
- **Battle Garegga** (`bgaregga`, Raizing / Eighting, 1996), the first game from beyond Cave's boards, on Toaplan's
  second board (docs/TOAPLAN2.md, issue #240): free play, straight to the title, the board's DIP switches on the Board
  page (the region Japan by default), and the training tools, run-ahead and online play every board has. It has every
  game's own training features (Start at stage, Straight to the boss, Out of harm, Bombs and Ships never run out, Hit
  boxes), kept rankings and side art.
- **Armed Police Batrider** (`batrider`, Raizing / Eighting, 1998) on the same board, as the Raizing FPGA core's
  Batrider core runs it (its USA program, the one the core loads): free play, straight to the title, the board's DIP
  switches on the Board page, the training tools, run-ahead and online play every board has. Its board differs from
  Garegga's: the text layer's tiles and the palette are copied from work RAM (the 68000 waits while they are), the tiles
  are banked, and the sound side has two OKIs and talks to the 68000 through four latches. Its training features:
  Start at stage, Straight to the boss, Out of harm, Bombs and Ships never run out (the team of pilots goes round
  again), and Hit boxes.
- **Battle Bakraid** (`bbakraid`, Eighting, 1999), the Unlimited Version, as the Raizing FPGA core's Bakraid core runs
  it: free play, straight to the title, the board's DIP switches on the Board page, its EEPROM (settings and high
  scores) kept in the saves folder, the training tools, run-ahead and online play every board has. Its training
  features, as Batrider's: Start at stage (any of its eight maps), Straight to the boss, Out of harm, Bombs and Ships
  never run out, and Hit boxes.
- **Batsugun** (`batsugun`, Toaplan, 1993) on the same board, with its second video chip and its sound on a NEC V25
  (the toolkit's own, checked against every case of the V20 instruction tests): free play, straight to the title, the
  board's DIP switches on the Board page, the training tools, run-ahead and online play every board has, and its
  training features: Start at stage, Straight to the boss, Out of harm (the board's invulnerability switch), Bombs and
  Ships never run out, and Hit boxes.
- **Sorcer Striker** (`sstriker`, Raizing, 1993) and **Kingdom Grandprix** (`kingdmgp`, Raizing / Eighting, 1994) on
  the same board, as the Raizing FPGA core runs them: free play, straight to the title, the board's DIP switches on the
  Board page, the training tools, run-ahead and online play every board has, and Hit boxes: the ship, the bullets,
  the enemies (a boss's own boxes, as its test reads them) and the shots, as the games test them.
- **Preferred side online**: the Online page's **Preferred side** (No preference, Player 1, Player 2) picks the player
  you are in a match, hosting or joining. A player with a preference gets it; both wanting the same one, it is picked at
  random and the chat says so; neither, the host is player 1 as before. Both copies need this version.
- **Quit to launcher, one key or button**: the launcher's Controllers page has a new row for it, empty until you give it
  one. Pressed, the game quits at once and the launcher is back, as the menu's Quit game does.
- **The mouse pointer hides while it is still**: two seconds after it last moved, in the game; it comes back as soon as
  the mouse moves, and stays while the menu, a leave question, the chat or the CRT picture adjustment is open.
- **One frame less for the CV1000 and PGM games** (experimental; Game > Input latency): a press shows a whole frame
  sooner, 16.7 ms on the CV1000 and 16.9 ms on the PGM, with the game itself exactly as it was, as the Cave 68000 games
  already had. The PGM games rest it while Hit boxes are shown.
- **Covers as side art**: two more choices on the Side art picture row (Display > Side art)
  (recomp-common #189). **Cover** shows the cover the launcher shows for the game on both sides of the picture, and **Two
  covers** its next cover on the right. The covers are the ones the launcher downloads (Tools > Covers), or your own; a
  game downloads nothing itself.
- **Launcher: messages from the developer**: news about the port (online play being down, say) in a strip like the new
  version's, with Dismiss until the launcher is next opened, or for good with "Do not show again". Read from GitHub when
  the launcher opens, with the update check, and switched off with it.

### Changed

- **Scanline direction is back in the in-game menu** (Display, beside the shader it turns), as well as the launcher's
  Settings, and **Vertical is the default again**: a shader's lines run down the picture, as on the cabinet's monitor
  turned on its side, whatever shape the screen is. Auto is still there to choose. A game left at the old default
  (Auto) is Vertical now; Horizontal, chosen, is kept.

### Fixed

- **Sound crackle with run-ahead in the heaviest games** (SaiDaiOuJou's bosses): a frame run again for run-ahead on a
  change of the controls could come later than the sound waiting covered, and the sound ran dry. Now, after a gap, more
  sound waits (5 ms more a gap, 30 ms at most), given back after a minute with none.
- **Covers for Kingdom Grandprix, Hotdog Storm and Pink Sweets: Suicide Club**, which libretro's MAME flyers do not
  have, now come from its FBNeo ones (Kingdom Grandprix also as Shippu Mahou Daisakusen); DoDonPachi Dai-Ou-Jou Blue
  Label shows Dai-Ou-Jou's.
- **The launcher no longer flickers on a VRR screen** (#270): it draws every frame while it is in front, where it
  dropped to 4 frames a second whenever the mouse was still.
- **A black window with a shader on, once the picture or the menu grew past a size**, on PCs whose graphics driver
  forces antialiasing (an override in the NVIDIA control panel): the picture is now drawn to the window, never copied,
  which such a window refuses at any size but its own.
- **The Speed graph and Speed readout show the slowdown of the Cave 68000 games** (DoDonPachi, DonPachi, ESP Ra.De.,
  Guwange and the others): they stayed at 100% through it, as a game that is late still writes sprites. A frame is now
  late when the game has not swapped its sprite lists. Hotdog Storm, which never swaps them, is measured as before.
- **The FPS graph no longer goes red with Early frame on** when no frame was late: the frame after one started early
  keeps its place on the board's clock, and the longer gap before it was taken for a drop.
- **Autofire can be set for Guwange Blue Label alone**, and for every other version of a game (Controllers > Set for):
  only the main games were listed, so with autofire on for every game Blue Label always had it, and holding the shot
  never summoned (recomp-common #190). Thanks to Chocobobobo.

## 0.11.0-beta.1

Two more games, Hotdog Storm and Guwange Blue Label, and less input lag: a Game > Input latency page with Early
frame, One frame less and a run-ahead that works online. Online shows each match's ping, and on Android shaders no
longer slow a game down and a game comes back with its picture.

### Added

- **Hotdog Storm** (`hotdogst`, Marble / Ace International, 1996), on Cave's first 68000 board: free play, score
  saving and side art.
- **Guwange Blue Label** (`guwanges`, the 2000 7/7 Special Ver. of Guwange): training mode (stages 1 to 7, boss
  jump, hit boxes, the rank and score-by-stage gadgets), board settings, side art and score saving.
- **Game > Input latency** in the in-game menu, on every board, online too:
  - **Run-ahead** up to 3 frames, never more than the game's own lag allows, and each player's own choice online.
  - **Early frame** (experimental): a press starts the next frame at once, rather than at its turn.
  - **One frame less** (experimental; the Cave 68000 games): the picture is drawn from the frame's end, a whole
    frame sooner, with the game itself exactly as it was.
- **Online: ping for open matches and waiting room players**: the lobby shows "Ping ~38 ms" for each open match, and
  the waiting room beside each player's flag, a guess from where each of you is, so you can pick whom to join or invite.
- **Online: crossed invitations connect**: when two players invite each other to the same game at about the same
  moment, the second one's game joins the first one's match instead of both hosting and waiting.
- **Today's ranking from kept** (the Board page, off by default): the CV1000 games' attract show and title have
  only *today's* ranking, which the board makes anew from the game's own names at every power on, so a score you
  saved was only in the test menu. On, today's begins as your kept ranking. In Mushihimesama, Espgaluda II, the
  Futari games, Matsuri, Deathsmiles and MegaBlack Label, the Dai-Fukkatsu games, Akai Katana and SaiDaiOuJou.
- **Deathsmiles and MegaBlack Label have two Rapid shot controls**, one for each direction.
- **Recording time** at the top, in a corner or off (Replays page), for the REC clock while a replay records.
- **Shoulder buttons change tabs** (the launcher's Controllers page, on by default): off, they no longer change tab
  in the launcher or the in-game menu.

### Changed

- **Full screen is one setting for every game** in the collection: switched on for one game, every game starts
  full screen. It starts as the game played last had it.
- **The launcher's Library** has its tiles laid out anew, the open tab is marked by its underline alone, long menu
  texts scroll, Training and Cheats have Reset all, and clicking a game you share with a waiting room player picks
  it for the invitation (recomp-common synced).

### Fixed

- **Coins and Start that never counted**: a game closed during its very first start could keep half-written board
  settings (seen in Espgaluda II). Nothing is saved now until a new board is past its first boot.
- **Shaders on Android slowed games down**, Muchi Muchi Pork! most: they now run on a thread of their own.
- **A black screen on Android** when coming back to a game that was put aside.
- **Covers on Android** download: each stopped with "the answer was 0".
- **The 68000's rarer cases**: the time a divide by zero takes, illegal instructions and privilege checks (#198).

## 0.10.4-beta.1

Muchi Muchi Pork! runs at full speed on phones and handhelds whose GPU slowed it down.

### Fixed

- **Muchi Muchi Pork! slowed down on phones** (a Retroid Pocket Flip 2, and a Pixel 9 at its bosses: 42 to 58 frames
  a second, falling as it went on), whatever the Slowdown setting: its screen effects draw a frame in up to 150 steps,
  each of which went over all of the board's video memory on a phone's GPU. The steps now go over only what they
  draw, and as many run at once as can: Pork's boss on the Pixel 9 is a steady 60. The picture is the same, pixel
  for pixel (the renderer's check, on six games).

## 0.10.3-beta.1

Every system: Slowdown is one row (Arcade perfect, None, Light, Lighter) and is in the in-game menu too, where it
takes effect at once; the launcher shows the icon; and on Android the covers download and the launcher's Settings
page has every setting. 0.10.1-beta.1 and 0.10.2-beta.1 were Android only; this brings their changes to macOS,
Linux and Windows.

### Fixed

- **Covers on Android**: Filter & Sort > Pictures > Cover downloaded nothing there, and the Tools tab's Covers card
  had no Download (recomp-common #177).

### Changed

- **Slowdown is one row** for the CV1000 and the PGM games alike, Arcade perfect, None, Light or Lighter (the PGM
  plays Light and Lighter as Arcade perfect), and it is in the in-game menu as well as the launcher, taking effect
  at once (from 0.10.1-beta.1 on Android).
- **The launcher shows the icon** beside the name in the top bar.
- Online, the in-game menu leaves the match's own settings (free play, the slowdown, the board's) as they are for
  the match: changed on one side, the two games came apart.
- recomp-common synced to #177 (with #175's button panel layouts, which this port doesn't use).

## 0.10.2-beta.1

Android only: the PGM games (Dai-Ou-Jou, its Black Label and Blue versions, Ketsui, Ketsui IKD 2007 Special,
Espgaluda, DoDonPachi II) have their Slowdown again. The macOS, Linux and Windows downloads are still 0.10.0-beta.1's.

### Fixed

- **The PGM games ran without their board's slowdown in 0.10.1-beta.1**, and had no Slowdown setting: the one
  Slowdown row of that release was left out of their programs.

## 0.10.1-beta.1

Android only: its launcher's Settings page shows the settings set before a game starts (Slowdown among them),
Slowdown is one row for every game and is in the in-game menu too, and the launcher shows the icon. The macOS,
Linux and Windows downloads are 0.10.0-beta.1's; those changes come to them with the next release.

### Fixed

- **Android's launcher showed none of the settings that are set before a game starts** (Slowdown, Start, the
  renderer and the others on the launcher's Settings page): its list from the game's library had none of them marked
  as the launcher's.

### Changed

- **Slowdown is one row**, Arcade perfect, None, Light or Lighter, for the CV1000 and the PGM games alike (the PGM
  plays Light and Lighter as Arcade perfect), and it is in the in-game menu too: it takes effect at once.
- **The launcher shows the icon** beside the name in the top bar.
- Online, the in-game menu leaves the match's own settings (free play, the slowdown, the board's) as they are for
  the match: changed on one side, the two games came apart.

## 0.10.0-beta.1

Ketsui IKD 2007 Special; Light and Lighter slowdown for the Steam Deck, phones and older PCs; replays with 99 slots,
seeking, takeover and whole runs from power-on; favourites and a random game at start-up; covers from each game's
arcade flyers; a ROM manager's list of every set; a reset both players agree on in online matches; and faster Linux
and Windows downloads, built with profiles made on a Steam Machine and a Windows PC.

- **The launcher says whose a setting is**: a game's pane in the Library has a THIS GAME ONLY box (Favorite, Cover,
  Full screen, ROM set, board and more), and the Settings page says at the top that it is for every game.
- **Ketsui IKD 2007 Special** (`ketikd`), the version director Tsuneki Ikeda tuned by hand for the 2007 Cave Matsuri
  festival (2007/09/22 CAVEMATSURI VER.), with all of Ketsui's training features, hit boxes and readouts. In the Library it
  is in Ketsui's tile (its Version list). MAME's `ketikd` set, or a split one beside `ket.zip`.
- **Replays, easier to live with** (Capture tab): 99 replay slots, each saying how long its replay is and when it was
  recorded; F8 records or ends a recording and Shift+F8 plays; `REC` shows while one records. While one plays, left and
  right jump 10 seconds back and on, Start takes over (F8: takes over and records on, the replay's part before kept),
  and the input display shows what was pressed. **Record from power-on** starts the game again and records the whole run
  in a small file (about 0.3 MB on a CV1000 game, not 16). **Keep replay** copies a slot's replay into the replays
  folder, named for the game and when it was recorded; the launcher's Tools tab lists those too. A replay is checked as
  it plays, and one that goes differently says from when. The files are compressed (a CV1000 replay about 16 MB, not
  75); replays recorded with 0.9.0-beta.1 still play. Thanks to zmnpl.
- **A ROM manager's list of every set** ([`dat/spelunkomp.dat`](dat/spelunkomp.dat)): clrmamepro or ROMVault can check
  your sets against what the games read (each file's size, CRC32 and SHA-1; clones with their parents, so split, merged
  and non-merged sets all check) or rebuild them.
- **Slowdown as the board: Light and Lighter** (CV1000), for devices that can't spare the full model's time: the
  Steam Deck, phones, older PCs. Both keep the cache and the bus exact, so save states, run-ahead, rewind, replays and
  online play work as with On; the rest is an average fitted to the full model.
- **Favourites and a random game**: a Favorite switch in a game's pane (a star on its tile), a Favorites pill in Filter &
  Sort, and Settings > Start up > Start a game: Random game or Random favorite.
- **Covers** (Filter & Sort > Pictures > Cover): tall tiles with each game's arcade flyer, downloaded the first time
  (no art in the downloads); where a game has several, its pane has a choice. Your own `covers/<id>.png` wins.
- **Autofire for one game** (Controllers: Set for every game or one game), as Guwange's summon wants.
- **Shader on the launcher's Settings page** again, beside the in-game menu's; RetroArch preset packs such as Retro
  Crisis's, whose passes are named from RetroArch's own folders, now find their files in the shaders folders.
- **Online: Reset game** (Esc's Leave the match?, R or gamepad X) for a game that got stuck: both games start the board
  again at the same frame, and the chat says who did it. Online refresh: Off, 3, 5 or 10 seconds (Off shows a Refresh
  link).
- **Look in a folder** also looks in the folders inside it (three levels down), for sets sorted into folders.
- **Replay time** at the top, in a corner or off (Replays page).
- **Shut down** at the right of the launcher's top bar, with Restart and shut down on (two presses).
- The launcher rests instead of drawing at the screen rate while a game runs and while idle (a player saw it take a
  third of the GPU on Windows); the Settings search is at the top, and Buttons comes right after Connected.
- The plain CRT shader is named **CRT Geom**, for the shader it is (saved settings keep it).
- Linux and Windows downloads are built with profiles (PGO) made on a Steam Machine and a Windows PC: faster in the
  CV1000 games' heavy scenes, the same frames.
- The Discord invite link is a new one; the old one had expired.

## 0.9.0-beta.1

Replays: your play recorded and played again exactly, and watched from the launcher's new Tools tab beside your
saved scenes and clips; a launcher that can run a cabinet from the stick (start up straight into a game, restart or
shut down the computer, a close button in full screen); borderless full screen; larger game cards; and online
matches that connect whichever player hosts, with each player's version in the waiting room.

- **Replays** (Capture tab): Record replay keeps your play in one of nine replay slots of their own, Play replay plays it again, exactly,
  with the Game page and cheats it was recorded with. Rewind and the practice point take a recording back with the
  game; rewind, slow motion and frame advance work while one plays. Its end says if it did not go as recorded. Playing
  one leaves your own game as it was: it comes back when the replay ends or you quit, and the replay's scores, EEPROM and
  flash are never saved over yours. Thanks to zmnpl.
- **A Tools tab in the launcher**, in place of the Library's Tools drawer, with the tools, Find your games, Your files, and
  lists of your scenes, clips and replays, every game's, newest first, with a choice of one game's:
  each scene or clip opens in the diorama in your browser (not on a phone), and each replay's **Watch** starts its game
  and plays it from the start (`--replay FILE`), its length and when it was recorded beside it.
- **Start up** (the launcher's Settings tab): open the launcher with the computer, open it full screen, and start a game
  full screen as soon as it opens; quitting the game comes back to the launcher. With Restart and shut down on, the
  game's menu has a System tab with Restart the computer and Shut down the computer, in red, each asking for a second
  press, and the launcher has the same buttons. While the launcher is full screen it has a close button a gamepad
  reaches (the × at the right of the tabs).
- **Display: Full screen as** (launcher's Display page, not on a phone): Full screen, or a Borderless window as large as the
  screen, for what needs the game in a window (NVIDIA RTX HDR, overlays and recorders, switching to other windows at once).
  The launcher's Full screen, F11 and Alt+Enter go to whichever is chosen; not with the Arcade monitor's modes.
- **Card size** (the Library's Filter & Sort): Small, as the game cards were, Medium or Large.
- **Online: fewer matches that connect only when the other player hosts.** A player joining a host on a strict network now
  answers the address the host is really heard from. A host that has waited a while stays reachable, and its code works
  again after someone joined but couldn't connect.
- **Waiting room: each player's version** beside their name, and the players on another version listed too, last (a
  match needs the same version on both sides, so they can't be invited until one updates). Players no longer drop out
  of each other's lists while their game is open or minimized.
- **A new version shows in a pink banner** under the launcher's tabs, not only in the Library's Update drawer.
- **Arcade sticks**: Set up buttons no longer leaves a stick with working buttons but no directions, and the Akishop
  PS360+ on Windows has its lever (SDL's own layout for it had none).

## 0.8.0-beta.1

Scores kept in every game from one launch to the next, those whose board loses them at power off too; shaders on
Linux and the Steam Deck without the dropped frames; an optional countdown after the menu; the test menu opening at
the first press; the games' title screens on the launcher's tiles; and more and cleaner side art.

- **Shaders on Linux (the Steam Deck): drawn beside the game, not between its frames.** With any shader on, each frame
  waited for the GPU, the shader and the window in turn before the next could start, so a Deck could drop frames with
  neither its CPU nor its GPU busy. The shader now has a thread of its own; a frame is still shown as soon as it is drawn.
- **Countdown after the menu** (Game > Countdown after the menu: Off, the default, or 1 to 5 seconds): when the menu
  closes, a state loaded or not, the game waits that long with the seconds left over the picture in pink, so you are
  ready when it goes on. Buttons pressed during it are the game's at once. Thanks to zmnpl.
- **A press that closes the menu is no longer also the game's**: choosing Load state with the bomb button no longer
  loads the state and bombs. The button is kept from the game until it is let go; the stick, and a shot already held,
  are the game's at once. Thanks to zmnpl.
- **The launcher's tiles can show the games' title screens**: Filter & Sort > Pictures > **Title screen** puts each game's
  title (made with its side art) on its tile in place of its last screen; a game whose title has not been made keeps the
  picture it had. Last screen is as before.
- **Scores are kept in every game.** The later CV1000 games (Futari Black Label, Deathsmiles and MegaBlack Label,
  Dai-Fukkatsu, Akai Katana, SaiDaiOuJou) keep their rankings and test menu settings in the board's flash, which is now
  saved (`nand.bin`). DonPachi, DoDonPachi, Dangun Feveron, ESP Ra.De., Guwange, Air Gallet, Mazinger Z, Dai-Ou-Jou
  (Blue Label and Black Label's Version B too), Ketsui and Espgaluda lose theirs at power off on the real board; the
  port keeps them (`scores.bin`). Pink Sweets and Suicide Club keep theirs with Ranking save on (the Board page), which
  a new board has off.
- A save state loaded, or an online match joined, has the flash exactly as the state or the host has it.
- **The menu's Test menu opens the test menu in every game.** It (and a tap of F2) held the board's test switch for
  one second, and DoDonPachi, DonPachi and most CV1000 games look for it held longer, as the boards do, so it only
  opened when chosen again and again. One press is now held five seconds, and a note says the menu is on its way.
- **Library, Filter & Sort**: the boards (Hardware) have a row of their own with Series and Sort, under the search, and
  **Reset filters** turns every filter off and empties the search.
- **Deathsmiles and its MegaBlack Label, side art**: the "Stage N" pictures are gone (they were the stages' backgrounds
  in play, not illustrations), and Follow the stage with them. The title and the characters stay.
- Side art: Pink Sweets: Suicide Club has its two players, a rose sister and six boss cards, not only the title.
- Side art: Pink Sweets Boss 3's card is whole (its top was a strip of Boss 4's).
- Side art: Muchi Muchi Pork's Boss 5 "Target enemy" card.
- Side art: Akai Katana's stage-clear pictures are whole illustrations, put together from the game's own pieces, with no
  banner or text over them; the pictures that could not be had clean (a stage 3 card, a zoomed stage 4 one) are gone.

## 0.7.0-beta.1

Side art beside the picture in every game, each stage's own illustration made from your ROM set, or the game
itself blurred; two hacks in the Library (Pink Sweets: Suicide Club, Dai-Ou-Jou Blue Label) with one tile per
game and series pills; a tabbed in-game menu; CRTs with one setting; Auto run-ahead, rapid shot, the SPEED and FPS
gadgets, and ROM sets kept as .7z.

- **Side art for the PGM games, from the board's layers**: a picture can be drawn from only some of the board's layers
  and sprites, so DoDonPachi Dai-Ou-Jou, its Black Label and Blue Label show each stage's own clear
  illustration (the one the game holds until the tally), and the ship and element doll select
  art clean of its arrows and timer; Ketsui each stage's picture from its tally and the pilots' band; Espgaluda its
  character select and story cards clean of the banner, the timer, the words and the boss's smoke; every title clean of
  the scores and credits. No picture is a moment of play any more.
- **Side art for the Mushihime games, from VRAM**: Mushihime-sama, Mushihime-sama 1.5, Futari 1.0 and Futari Black Label
  (Japan) keep each stage's illustration, and Reco and Palm's select art, clean of the HUD and frames, as the board draws
  them. **Follow the stage** shows a stage with several pictures ("Stage N", "Stage N b", "Stage N c"): the first on
  the left, the second on the right, and with more than two the right side moves on every 8 seconds.

- **Akai Katana side art**: the stage-clear illustrations (two or three for each of the five stages, so Follow the
  stage shows them), made from your ROM set. DoDonPachi Dai-Fukkatsu has no stage illustrations (its stages end on a
  score tally), so it keeps its title and launch pictures.
- **Pink Sweets: Suicide Club** (`pinkswtssc`), Four Horsemen's 2017 hack of Pink Sweets: three buttons, and the rank
  and the Zan counter on screen. MAME's set (a clone of pinkswts); in the Library it is in Pink Sweets' tile (its
  Version list). Pink Sweets' training all holds.
- **DoDonPachi Dai-Ou-Jou Blue Label** (`ddpdojblue`), retromeister's hack of Black Label: straight into the second
  loop, an extend per stage for a long chain, the BRK counter, full power, Exy chosen, stage 5's continues. Made from
  your Black Label set with the hack's patcher; in the Library it is in Black Label's tile (its Version list).
- **Series pills and one tile per game in the Library**: Filter & Sort has a pill for each series (DoDonPachi,
  Mushihimesama, Espgaluda, Deathsmiles, Ibara) and Other. A game's other versions are folded into its tile and chosen
  in its Version list: Dai-Fukkatsu Ver 1.0 under Ver 1.5, DonPachi US under DonPachi, Futari Ver 1.0 under Ver 1.5,
  Futari Black Label Another Ver under Black Label. Versions as tiles brings back a tile for each.
- **Side art is made only by the launcher** (Tools > Make side art, every game's at once), never by a game as it plays,
  so turning Side art on costs nothing while playing. Until a game's pictures are made, its Side art page and a notice
  say where to make them. Blurred game needs no pictures.

- **Side art, the DonPachi games**: Dai-Ou-Jou, its Black Label and SDOJ show each stage's own clear illustration
  for Follow the stage (SDOJ's taken straight from video memory, clean of the tally); the pictures of the stage with
  only the ship (SDOJ, Dai-Ou-Jou, Black Label) are gone. Bee Storm's pilot cards no longer catch the select's timer.
- **Side art, Ibara, Ibara Kuro, Pink Sweets and Muchi Muchi Pork!**: their portraits, title and cast pictures taken
  straight from video memory; Pink Sweets' and Muchi Muchi Pork!'s boss cards as Boss pictures. None of the four has a
  picture of its own for each stage, so none has Follow the stage. A side art picture made in a frame that Straight to
  the boss does not show is no longer missed.
- **Gadgets, each on or off**: the Gadgets page is now under Display, and every gadget has its own switch there (the
  game's own, Score by stage, the Speed and FPS graphs, Controls) in place of one Gadgets switch for all. Gadgets that
  were on are all on, as before.
- **Overlay opacity** (Display), as in the CPS-2 collection: Soft (as before), Faint or High contrast, for everything
  drawn over the picture (the training tools' readouts, the input display, the hit boxes, online play's names) and the
  gadgets' panels. It changes at once.
- **The input lag readout is at the bottom of the picture**, above the input display and the speed readout only where
  they leave it no room.
- **ROM sets kept as .7z** work as well as .zip, for every game and for a clone with its parent or BIOS beside it (each
  either kind): the launcher finds them by name, the file picker and the Android import take both. The reader is
  recomp-common's, with the LZMA SDK for the 7z (solid or not).
- **CRTs with one setting, nothing to install**: the Arcade monitor page's six options are now two, **CRT output**
  (Off, TV, Arcade monitor) and **CRT screen** (Auto finds the CRT by its low-resolution desktop). On Windows the game
  makes its own mode with Switchres as it starts, at its own lines and exact rate (320 x 240 at 60.018 Hz on the
  CV1000, 57.445 Hz on Cave's 68000 board, 448 x 224 at 59.186 Hz on the PGM), as GroovyMAME does, so CRT Emudriver
  with EDID emulation is all it needs. It always goes full screen on the CRT, synced to the screen with the frame
  delay (no lag added), the menu compact, a vertical game as the board sends it. The old options (resolution, make
  the mode, monitor, keep the board's pace, compact menu, screen) are gone; saved values of them are ignored.
- **CRT picture**: the picture's size and place on the CRT, set on the CRT itself from the menu (Display > Arcade
  monitor; Windows, with the CRT output on): a test grid, the d-pad moving it and the shoulders sizing it, kept for every
  game on the computer, the other recomp ports too.
- **FPS**, a gadget every game has (Display > Gadgets): this machine's frame rate as a graph over the last half minute, with
  the rate as a number and a red bar where a frame came late, so you can see when your system drops frames. It times
  the frames shown, not the game's own speed, which the SPEED gadget shows: a game that slows down on its own stays flat here.
- **Side art: Blurred game.** A new choice for Side art in every game, with no pictures to make: each side shows the
  game's own picture as it plays, enlarged to cover the side, blurred and dimmed, never over the picture. It is drawn by
  the graphics card (the picture made smaller in a few tiny passes, then stretched over the window), so there is no lag and
  no cost to speak of, at any window size; the shader's path and a vertical (stood-up) picture have it too, and the
  gadgets are drawn over it.
- **Side art has its own page** (Display > Side art), apart from the Gadgets, with Side art size there too. Changing
  Side art, its picture, size or blur in the menu changes the sides at once, behind the menu.
- **Side art: the whole title screen**: each game's title picture is the title screen as it is, where it was cut to
  the top part of it, which left out half of the logo in DoDonPachi SaiDaiOuJou, Dai-Ou-Jou, Dai-Fukkatsu, Guwange,
  Ketsui and the Mushihimesama games. Pictures made before are made again the next time Side art is on.
- **Side art and gadgets side by side**: with both on, each side's picture fits in the room below that side's gadget
  panels, where the panels were drawn over it.
- **Side art blur** (Blurred game): how blurred the sides are, changed as you choose it: Medium (the default), Light
  (half as blurred) or Heavy (twice).
- **Follow the stage** is the default Side art picture in the games that have it, and DoDonPachi SaiDaiOuJou,
  Dai-Ou-Jou and Dai-Ou-Jou Black Label have it now, a picture for each of their five stages. A picture chosen before
  stays chosen.
- **Side art's Follow the stage in more games**: a picture for every stage in DoDonPachi II, Deathsmiles and its
  MegaBlack Label (each place's opening view, whatever order you play them in), Guwange and Mushihimesama Matsuri; it is
  offered only where a game has pictures of two stages or more (not the Futari games, which show none after the first).
- **Make side art** (the launcher's Games page, Tools): every game's side art made from your ROM sets at once, two
  games at a time, with a bar, instead of the first time each is played. Side art is made 2.5 times faster, and shows
  each picture as soon as it is made.
- **Gadgets and side art in Steam's Game Mode**: the games open full screen there, so the room beside the picture is
  theirs (gamescope's own bars had it); elsewhere the window opens wide with either on.
- **Export pictures** (Capture > Scene export): the game's pictures, its title and illustrations as Side art has them, written
  as PNG files to exports/pictures beside your saves, made from your ROM set the first time; Show pictures folder
  opens it (not on Android).
- **A leaner in-game menu**: each tab keeps what a player changes while playing, the most changed first (Game: free
  play, run-ahead, autofire; Display: the shader, the picture's shape and scaling, the readouts). Set-once settings moved to the
  launcher: the board's settings (a Board card on the game's page), the arcade monitor, how the monitor stands (Screen,
  Menu orientation, Scanline direction), Slowdown as the board, Start, Processor between frames, the renderer, the
  match's readouts (Ping, Input delay, Hide names), Clip length and Side art size. Autofire stays in the menu (Game's
  Controls page) and is on the Controllers page too. The Online tab is Host a match alone. Hotkeys for options are off for now.
- The menu on a stood-up (vertical) picture fits: its top row no longer runs into itself.
- **The in-game menu in tabs.** Back, Save state, Load state, Slot, Reset game, Quit game and Resume stay in a row at
  the top; every option is under one of the tabs, the same in every game and in cps2recomp: Game, Display, Sound,
  Online, Training, Modes, Cheats and Capture. LB/RB (or Q/E) change tab, X (or Delete) puts an option back as the
  Enhanced preset has it. The arcade monitor's compact menu is a CRT look of the same.
- **The launcher shows only what is set before a game starts**: the renderer and the arcade monitor's mode on its
  Settings page (once Features), a game's own board settings in a card on its page. Everything else is in the in-game
  menu, where it can be tried on the picture. The launcher is in tabs too, and a game leaves its last picture for its
  tile when quit from the menu.
- **Side art follows the stage**: Side art picture's Follow the stage shows the stage's own picture while it is
  played (Mushihimesama's five stage illustrations). A side art moment can need a run of its own (a later stage's,
  begun there), each made in turn.
- **Side art everywhere**: every game has its own now (Deathsmiles, its MegaBlack Label and Akai Katana had none),
  128 pictures in all: each ship type, pilot and element doll on the select screens (DoDonPachi Dai-Ou-Jou's
  Type-B, Shotia, Leinyan and Exy; SaiDaiOuJou's three girls; Futari's Palm; Ketsui's Type-B; Deathsmiles' five;
  ESP Ra.De.'s three; Guwange's three and their stories; Mazinger Z's robots; Air Gallet's comic panels), up to 32 a
  game.
- **More side art**: Guwange's player select, story drawings and stage 1 card; Ketsui's Type-A pilots; the Rose
  sisters in both Ibara; Futari's stage 1 illustration in all four sets; the launch in the three Dai-Fukkatsu and
  DoDonPachi; SaiDaiOuJou's Element Doll; DoDonPachi II's pilot and stage 1 card.
- **An icon**: a bullet pattern, long pink and blue bullets curling out of a round one. On macOS, Windows, Linux
  and Android, and on each game's window.
- **Side art** (Game > Gadgets): the game's own pictures beside the picture in a wide window, its title screen and
  the pictures between its stages, made from your ROM set the first time it is on (the game program run again unseen
  for a few seconds) and kept in the game's folder; nothing from the game is shipped. One each side, or one split
  across both sides; whole over a blurred copy of itself, or zoomed to fill the side. Your own left.png, right.png or
  split.png in the folder are shown instead.
- **Gadgets in fourteen more games**: ESP Ra.De. (score items and how far the counter goes, the power shot's
  multiplier and its time, the barrier), Espgaluda (Kakusei's multiplier, Overmode's level, gold and its step),
  Espgaluda II (Overmode's level, gold), every set of Mushihimesama Futari (the rank as a graph and what it is made
  of), Dangun Feveron (the rank as a graph, the cyborgs on the way to the extend) both sets of DonPachi and Guwange
  (the rank as a graph) Deathsmiles and its MegaBlack Label (the level chosen for each stage) and Akai Katana (Phantom
  form's energy as a number), each with the score by stage. Read from the game's memory, never written:
  tools/check_gadgets.sh plays a game with them on and off and finds every frame the same.
- **Rapid shot**: a control of its own that presses the shot for some frames and lets it go for some while held, the
  frames chosen on the Controls page (the PC ports' Trigger time and Interval: 4 and 3 frames at first, their 3 and 2).
  Held with full auto, for Mushihimesama's super shot. Online each player's own.
- **Run-ahead: Auto** (Game > Run-ahead, right after Off; issue #105): 0 to 2 frames ahead as this machine keeps up. Three frames
  over the board's frame in half a second take a frame off at once; after 3 s with the next level's cost (counted as a
  change of the controls costs it: two frames' work for 1, three for 2) within 85% of the board's frame, one is put
  back. A step up taken back soon waits longer before the next. So a heavy stretch brings back a frame or two of lag
  instead of dropped frames. The game is the same frame for frame at any level (the state, the sound: the check
  below), and the input lag readout says the level in use. Online none is run, as before. With Auto, Light is Full
  (Processor between frames), as at run-ahead 2. `tools/check_tools.sh` checks it with the level forced to change
  every few frames (`SPELUNK_AHEAD_FORCE_CYCLE`); `SPELUNK_AHEAD_LOG=1` says each change, and the program's end how
  many frames were run at each level. The row is kept by name now: a saved setting keeps its meaning, and an
  older build reads Auto as Off.
- **SPEED**, a gadget every game has: the game's speed as a graph, so the slowdown shows where it comes.
- **Processor between frames is Full by default** (Game page), for the most speed: on a Steam Deck, frames over
  16.7 ms in Akai Katana's lighter stretches 5 to 6% against Light's 21 to 22%, at 1.6 to 2.7 W more. Light gives the
  battery life back. A settings file keeps its Off and Full, and a Light chosen from now on; a Light from before (the
  old default, written down whenever another setting was changed) is read as Full.

## 0.6.0-beta.1

Gadgets beside the picture in eight games, Dai-Ou-Jou Black Label's scoring readouts and hidden bees, and faster
again: the slowdown's timing model up to 12% faster, the Android and Linux ARM64 downloads built with a profile,
and run-ahead's frames run again early when the controls change.

- **Gadgets**, panels in the space beside the picture in a wide window, as in M2's ports (Training mode > Gadgets,
  off by default): the rank as a graph, the chain and hyper gauges, chips, lard, zan, the next drops and medals, boss
  life, the second loop's terms and the score each stage made, read from the game's own memory, never written. In
  DoDonPachi, Dai-Ou-Jou and Black Label, Ketsui, Muchi Muchi Pork, Pink Sweets, Ibara and Mushihimesama; every game
  gets the controls held. None when the picture fills the window's width.
- **Gamepad buttons named as the pad prints them** on the Controllers page: on a Nintendo-layout pad A, B, X and Y
  are where its own letters are, not an Xbox pad's.
- **Show scenes folder** on Game > Scene export: opens exports/scenes in the file manager (not on Android).
- **Android and Linux ARM64 built with a profile**, as Linux x86_64 and Windows are: the same counts as Linux
  x86_64's, since clang counts the source, not the processor. About 8% faster at SaiDaiOuJou's boss and 7% at Muchi
  Muchi Pork's (Linux ARM64 on a MacBook Air), the same frames (the state hash each frame), and a smaller app.
- **The slowdown's timing model finds its paths faster**: the paths it keeps are one cache line each, and four
  times as many fit. The same counts, so the same slowdown, frames and picture. Headless from the boss on a Steam
  Machine: SaiDaiOuJou 11.8% faster, Muchi Muchi Pork 8.9%, Akai Katana (stage 1) 8.0%; on a Steam Deck 6.4%, 0.8%
  and 6.1%.
- **Run-ahead runs its frames again early** (run-ahead 1 and 2, offline): when the stick or a button changes, the
  frames ahead are run again in the wait before the next frame, not all at once at its start, so the change costs that
  frame one frame's work instead of three. The same frames, picture and sound. SaiDaiOuJou's boss on a Steam Machine
  at run-ahead 2 with the stick moving: from 60 to 70 frames late a minute to 2 or 3, the slowest 5% of frames from
  15.5 to 5.9 ms; Muchi Muchi Pork's from 154 to 53. SPELUNK_NO_AHEAD_EARLY=1 turns it off.
- **DoDonPachi Dai-Ou-Jou Black Label's scoring readouts**, what the game keeps and does not show: the most hits in a
  chain, the hyper gauge as a number (or, while a hyper is on, its level and the time it has left) with the hyper items
  held, the ranks as the game works them out (the bullets' speed, the game rank that sets their interval, the hyper
  rank), the bees taken in the stage, and the second loop's terms as the game tests them at the first
  loop's end (ships lost, bombs used, stages with all ten bees, no continue). Read from the game's memory while a stage
  is played, on the Training mode page.
- **Scoring readouts on the left or the right**: the switch is a choice of side (Off, Left, Right), so a game's own
  counters on one side stay clear. A settings file from before means the same (on is Left).
- **Hidden items, a kind of hit box**: where something a game hides is before it is found, as faint lines across the
  picture meeting there. Dai-Ou-Jou Black Label's hidden bees, read from its enemies' records as the stage puts them
  there: every stage and loop. On the Hit boxes page, its own colour or hidden, like the other kinds.

## 0.5.0-beta.1

Faster again, above all with run-ahead: the processor kept at speed between frames, run-ahead keeping only the
memory a frame changed, and the Windows and Linux downloads built with clang and a profile; and scene export, the
picture taken apart into its layers for cps2recomp's diorama.

- **Scene export** (Game > Scene export, Shift+F12; Ctrl+F12 a clip of 3, 5 or 10 seconds): the picture taken apart,
  each of the board's layers by itself as a see-through PNG (Cave's 68000 board: its tile layers and sprites by
  priority; the PGM: the sprites behind, the background, the sprites, the text; the CV1000: the frame's draws in the
  order the game made them), each sprite by itself, and the hit boxes and readouts as layers of their own, in
  cps2recomp's files: the launcher's Open diorama shows them in 3D (docs/FEATURES.md, Scene export).
- **Processor between frames**, on the Game page: the processor kept from turning its clock down while the program
  waits for the next frame, which on a Steam Machine let it fall from 4.8 to 3.7 GHz in play. Light (the default)
  spends the last 3 ms of each wait busy, Full all of it (more power and battery); with run-ahead at 2 frames or more,
  Light is Full. SaiDaiOuJou's boss on a Steam Machine: 7.8 ms a frame with it off, 6.0 Light, 5.45 Full; with
  run-ahead 2 and the stick moving, half as many frames late. The game plays exactly the same with any.
- **The Linux download is built with clang**, and can be built with a profile made on a Steam Machine or Deck
  (tools/release/linux.sh, run-pgo-linux.sh, docs/RELEASING.md): the same frames and hashes as gcc's build (three
  games of the three boards compared frame by frame), SaiDaiOuJou's busiest scene 4.4 ms a frame with gcc, 4.2 with
  clang, 3.7 with clang and a profile on a Steam Machine. gcc's own profiles, which this replaces, made it slower.
- **Run-ahead keeps only what a frame changed** (run-ahead 1 and 2, offline): a kept frame copied the board's whole
  16 MB of memory, now only the pages written since the last. The same frames; on a Steam Machine at SaiDaiOuJou's
  boss, run-ahead 1 with the stick moving went from 301 frames late a minute in 0.4.0 to 36 (with the clang build),
  and with it still costs no more than run-ahead off.
- **The Windows download is built with clang and a profile** made on a Windows PC (llvm-mingw, tools/release/
  windows.sh, run-pgo-windows.ps1): the same frames and hashes as gcc's build, SaiDaiOuJou's boss about 16% faster;
  run-ahead 1 with the stick moving from about 230 frames late a minute to about 45. It needs Windows 10 or later.

## 0.4.0-beta.1

Run-ahead that costs about one frame instead of two or three, so slowdown as the board and run-ahead fit on a Steam
Deck together; a macOS build laid out by profile, faster again; each game's board settings and autofire per button;
hidden content unlocked by a switch; a choice of which controller is which player; the menu turned with the picture;
and Espgaluda II's gems and Akai Katana's energy kept full in training.

- **The macOS app is built with profile-guided optimisation** (`PGO=1`, tools/release/pgo.sh): every game is played
  first with no window (stage 1 with either renderer and run-ahead, the boss with the slowdown on and off) and the
  code laid out by where their time goes. The same code, the same frames and hashes; SaiDaiOuJou's busiest scene about
  11-16% faster on an Apple M-series. Linux, Windows and Android are built as before.
- **Unlock hidden content**, a switch on the Game page: what the arcade boards' secret codes unlock can be chosen
  without entering them. Deathsmiles' Follett, Rosa and the canyon's extra stage; DoDonPachi Dai-Fukkatsu Ver 1.5's
  Strong Style, and Ver 1.0's Type-B ship and Strong Style; Mushihimesama Futari Ver 1.0's Ultra mode; Futari Black
  Label's Spiritual Larsa after God mode's last boss; Muchi Muchi Pork's Manpuku and Harahara modes. Off as the board,
  where the codes still work (the other versions have all of it from the start); Futari 1.0, as after its code, keeps
  Ultra unlocked in its EEPROM once a game is played with it. Online, the host's.
- **Run-ahead costs about one frame a frame** (run-ahead 1 and 2, offline). Its frames ahead were all run again at
  every frame; now they are run as the game's own and kept, and taken as the game's next frames while the controls
  stay as they were, so a frame shown costs one frame (and a kept moment) instead of two or three. On a Steam Deck in
  SaiDaiOuJou's first boss with the slowdown on and the controls changing every few frames: run-ahead 1 from 24.1 ms
  a frame to 13.6 (12.3 without run-ahead), run-ahead 2 from 35.0 to 13.6. The frames, the picture and the sound are
  the same as before (docs/LAG.md). `SPELUNK_NO_AHEAD_KEEP=1` turns it off.
- **Online rollback's sound is exact on the CV1000**: the sound decoders' history is kept with the rollback's moments,
  so frames run again make the same sound as frames run once (it was a little off after each rollback).
- **Which controller is which player** (recomp-common#99): the launcher's Controllers page gives each connected
  gamepad Automatic, Player 1, Player 2 or Not used (kept in settings.ini's `[controllers]`); the rest go to the
  players without one in the order they were connected, as before. A Steam Deck's own controls can be Not used, so
  two pads plugged into it play each other. Every connected gamepad is now opened, not only the first two.
- **The board's settings and autofire** (#56). A **Board** page (under Game, in the menu and the launcher) has each
  game's own test-menu settings: difficulty, lives, extends, continues, the board's own full-auto button and the like,
  put into the board's EEPROM (the PGM's battery RAM) as the board starts, the game's checksum made again where it has
  one. **As the board is set** (every one, to begin with) changes nothing, and the board's own are kept in the saves
  folder. In 22 of the 31 sets: every one of Cave's 68000 board and the PGM, and the CV1000 games that keep their settings in the EEPROM (the later ones keep them in the NAND flash, not yet) (docs/FEATURES.md). Online, the host's. **Autofire** for each button on the Controls page: 30, 20
  or 15 presses a second while held, by the board's frame number, so rollback, replays, rewind and run-ahead have the
  same; online each player's own, told to the other side as the match begins (online protocol 2: both players need
  this version).
- **Gems and energy kept full** (#55): two Training mode switches. Espgaluda II's "Gems kept full" holds the green
  gems at 500, the most the game allows, so Kakusei lasts as long as you want. Akai Katana's "Energy kept full" holds
  the energy gauge that Phantom form spends at the most the life bar leaves it. Akai Katana's Controllers page now
  names its buttons 3 and 4 as the game uses them: button 3 is full auto and button 4 is Phantom.
- **The menu turns with the picture** (#43). With a vertical game shown As the cabinet, for a monitor turned on its
  side, the in-game menu, the notes (SCREENSHOT SAVED, STOPPED, the online notes) and the readouts (input display,
  speed, FPS, input lag, the scoring readouts) were still drawn for an ordinary monitor and read sideways. A new
  **Menu orientation** setting on the Display page (the launcher's and the menu's) turns them with the picture: Auto,
  the default, follows the picture; Upright is as before; Top to the right, Upside down and Top to the left turn them
  for a monitor turned some other way. The menu is laid out for the turned screen's shape, up on the stick is up the
  list as you see it, and the mouse and touch find the row under them. The hit boxes stay on the picture. The game
  and its picture are the same frame for frame.
- **The test menu opens in Guwange.** F2 and the menu's Test menu command held the board's test switch for a moment
  only (the menu's, 10 frames), and Guwange looks for it held about half a second, so its test menu never opened. A
  press is now held a second at least. (On a Mac keyboard F2 is the brightness key unless fn is held: fn+F2, or the
  menu's command.)
- **Rewind works on the PGM games** (#48). Holding rewind in Dai-Ou-Jou Black Label, Ketsui, Espgaluda or DoDonPachi
  II only paused the game or went back a few frames: the board's saved state changes size with the number of sprites
  on screen, and each change threw rewind's history away. Rewind now keeps a state of any size. Save states are
  unchanged.
- **`make app` needs every game's translation**: it and `make collection` stop, naming each game without one and
  the command that makes it, instead of quietly building programs that run on the interpreters. `INTERPRETED=1` builds
  them anyway, marked: the app is `Spelunkomp (interpreted).app`, and such a program logs `interpreted build: no
  translated code` and has a note on its launcher row.
- **Run-ahead on the CV1000 costs a little less** (#46). Run-ahead runs the whole board again for each frame it looks
  ahead, so each frame of it costs about as much as the game itself; with Slowdown as the board on, that is too much
  for run-ahead 2 on many machines. The game's put-back no longer forgets the slowdown model's worked-out paths nor
  copies the 16 MB of main RAM back (SaiDaiOuJou), and run-ahead's frames no longer wait for the graphics chip from
  the fourth on. The game and the picture are the same frame for frame.

## 0.3.0-beta.1

A much lighter CV1000 (slower machines now hold 60), touch controls that follow the finger on Android, 99 save slots,
Spelunkomp's own online service, scoring readouts, a Renderer setting and the host's frame time, MAME's split sets,
and fixes for the lag readout's stutter and the trip to a stage or boss.

- **The CV1000 games run much lighter** (#18): the time the game spends waiting for its next frame is fast-forwarded
  exactly instead of run instruction by instruction, cutting 46-70% of the board-timing work in every CV1000 game.
  On a slower processor (an Apple M4's efficiency cores, about an Intel N150 or a Steam Deck) a busy frame went from
  21-27 ms to 10-17 ms, inside the 16.7 ms a frame needs; on a fast one it saves about a quarter. Slowdown is
  unchanged: every game was checked against the previous model on every frame and every skip, 193 runs over all 18
  CV1000 sets.
- **An FPS counter** (Display page, off by default): the frames this machine hands to the screen each second. Lower
  than the board's rate means the machine isn't keeping up; the game's own slowdown is the Speed readout's.
- **MAME's split and merged sets** (#29). A clone's split zip (`ddpdfk10.zip`, holding only the files that differ)
  is read with its parent's beside it (`ddpdfk.zip`; Dai-Ou-Jou's `ddp3.zip`, Bee Storm's `pgm.zip`), and a merged
  parent zip holding a clone's files is found for the clone. A split set missing its parent says which zip it needs.
- **The in-game menu answers a finger** on Android, whether the touch controls are on or off: tap a row to choose
  it, slide up or down to move through the rows. With the touch controls turned off and no gamepad, there was no
  way back to them; now a tap on Touch controls turns them on again. The touch controls' own buttons still work
  as before while the menu is open.
- **99 save-state slots** (were 9): the menu's Slot row and F6/F7 go from 1 to 99, around both ways. States already
  saved in slots 1-9 load as before.
- **Online play has its own service**, spelunkomp-online (`online/`, a copy of cps2recomp's), no longer cps2recomp's:
  the lobby, the waiting room and the codes are Spelunkomp's alone. Play online with this version on both sides.
- **Follow the finger** on Android, the touch controls' new way to move: put a finger down anywhere away from the
  buttons and the ship moves as it moves, the same distance on the screen, from where the ship is (not to under
  the finger, which would hide it), as some of Cave's own phone ports played. The ship's place is read from the
  game's own memory and the stick pushed toward where the finger says each frame, let go within half the ship's
  step. On by default; the on-screen stick is still there (Controls page: Touch movement, Stick).
- **Scoring readouts** (Training mode): a game's hidden counters written down the left of the picture, read from its
  memory. The first: Muchi Muchi Pork!'s lard meter as a number. More games' to come (docs/TRAINING.md).
- **Lard meter kept full** (Muchi Muchi Pork!) and **Gems kept full** (Espgaluda: 500, Kakusei for as long as you want
  it), on the Training mode page.
- **Scanline direction has Auto**, now the default (#28): with the picture stood up on a screen wider than tall, a
  shader's lines run across it; on a screen taller than wide, or As the cabinet, they run as on the cabinet. A Horizontal
  chosen before is kept; the old default, Vertical, becomes Auto.
- **CRT Newpixie sits with the other CRT shaders** in the Shader list (after CRT Light), no longer at the end after
  Your own. The Shader choice and the in-game menu's shorter list of shaders are now kept by name in settings.ini
  (`shader_id = crt-newpixie`), so a later change of order changes nothing. A settings.ini from an earlier release is
  read as it was and rewritten in the new form once, and the old number is still written beside the name, so an
  earlier release opening the file picks the same shader.
- **The input lag readout no longer stutters.** It found the game's lag by running twenty unseen frames inside one
  frame every few seconds, which made that frame late on a slower machine. It now runs one of them in each frame
  shown, and measures less often once the number is steady. The numbers it shows are the same.
- **No more stalls and memory growth on the way to a stage or boss** (#18): Begin at the stage and Straight to the
  boss run the game unseen and show one picture in 20, and with the GPU renderer each of those pictures waited for the
  20 frames of drawing queued before it (a quarter of a second on an Apple M4, far longer on small graphics), and
  the game's memory reached 1.3 GB there (mmpork). The unseen frames are now held to a few frames in flight: no
  stall, 0.7 GB, and the trip as fast as before.
- **A Renderer setting** on the Display page, in the launcher and the in-game menu (#18): GPU, as before, or Software,
  the processor drawing the same picture, for small integrated graphics where the GPU's drawing is the slow part. Used
  from the next start. The game's log suggests it when the GPU is Intel's integrated graphics or a low-end Mali or
  Adreno.
- **The host's own time a frame** (#18): the game's log (logs/game.log) says once a minute how long this machine took
  to make each frame (median, p95, the most, against the board's 16.7 ms), and the Speed readout has a new choice, **On,
  with the host's time**, that shows it beside the game's own speed: the board's slowdown told from the machine's.
- **Rewind's memory as it says**: rewind is held to 384 MB, but it took about 450 MB on a Mac (the GPU's 64 MB buffer
  it read VRAM back through, uncounted, and the gaps its moments left in the allocator). It now counts the buffer,
  keeps it only as large as a moment's reads, and keeps its moments in one store of its own: about 370 MB in all at
  the limit.

## 0.2.0-beta.1

Mushihimesama Matsuri Ver 1.5 joins the collection (26 games, 31 versions), and your own shaders get one folder for every
game, chosen by name.

- **Mushihimesama Matsuri Ver 1.5**, the version Cave made for its 2011 Cave Matsuri festival (FinalBurn Neo's
  `matsuri15` set), as its own entry beside Mushihimesama, with every training feature and the hit boxes.
- **Your own shaders, one folder for every game** (#16): the Shader setting's **Your own** now draws with a preset you
  choose by name, under **Your own preset**, from a `shaders` folder all the games share, beside the launcher's
  settings (a RetroArch shader pack can go in whole, its passes beside it). The launcher makes the folder, shows where it
  is and has an **Open shaders folder** button; updates leave it alone. A game's own `shaders` folder still works and
  comes first. A preset that fails to load says why (librashader's reason), over the picture and in the menu, instead
  of the picture quietly going without it.

## 0.1.0-beta.2

A fix for the CV1000 games' memory on Windows and some Linux desktops, the GPU named in the log, crash logs kept, and a
new CRT shader.

- **The CV1000 games' memory growth fixed.** With the GPU renderer, on Windows (and on some Linux desktops) a CV1000
  game's memory could grow by gigabytes in seconds, the game turning choppy, until it used all of the RAM and was
  stopped. It now stays flat. No input lag is added.
- **The GPU and driver named at startup**, in the game's log (logs/game.log), for reports.
- **Rewind's memory cap counts what it really holds**: up to 384 MB means 384 MB.
- **A crash leaves its log.** A game's output reached `logs/game.log` only in blocks, so a crash lost it and the
  launcher's report pointed at an empty log. It is now written as it goes, and on Windows a crash adds where it
  happened and the calls that led there (the build's unstripped programs and `tools/release/crash_where.sh` name them).
- **The left stick's click no longer opens the menu** unless you ask for it: a gamepad's Guide, or Start and Select
  together, open it now. The launcher's Controllers page has a **Menu button** setting to choose: Guide, left-stick
  click or Start+Select; Guide or Start+Select; or Start+Select only. Start and Select together always open it (Steam
  often takes Guide on a Steam Deck), and in an online match they ask Leave the match?. Esc and F1 are unchanged.
- **CRT Newpixie** on the Shader setting: RetroArch's newpixie-crt, a light CRT look with chromatic aberration,
  ghosting, a little curvature and scanlines.

## 0.1.0-beta.1

The first public version: 26 arcade shooting games (30 versions), Cave's and three made for its boards or under its licence, on
three boards, in one collection with one launcher. Each needs your own ROM set.

- **The games.** On the CV1000: Mushihimesama, Ibara, Ibara Kuro Black Label, Espgaluda II, Pink Sweets,
  Mushihimesama Futari (Ver 1.0, Ver 1.5, Black Label and its 2009 Another Ver), Muchi Muchi Pork!, Deathsmiles
  and MegaBlack Label, DoDonPachi Dai-Fukkatsu (Ver 1.0, Ver 1.5 and Black Label), Akai Katana and DoDonPachi SaiDaiOuJou. On Cave's 68000 board: DonPachi
  (Japan Ver 1.01 and US Ver 1.12), DoDonPachi, Dangun Feveron, ESP Ra.De. and Guwange, with Mazinger Z and Air
  Gallet. On IGS's PGM: DoDonPachi Dai-Ou-Jou and Black Label, Ketsui, Espgaluda, and DoDonPachi II: Bee Storm. All
  play with sound.
- **DonPachi in its Japanese version** (Ver 1.01, the one high-score players use) as the collection's DonPachi, with
  every training feature the US Ver 1.12 has; the US version is still there as "DonPachi (US 1.12)".
- **Futari Black Label in its Japanese version** (2007/12/11, the one score records use) as the collection's
  Mushihimesama Futari Black Label; the 2009 international re-release is still there as "Black Label Another Ver
  (2009)". **Futari Ver 1.0 and Dai-Fukkatsu Ver 1.0** beside their Ver 1.5s. All three with every training feature
  and the hit boxes of the versions they came from.
- **Native code.** Each game's code translated to C++ ahead of time (the SH-3, the 68000 and the Z80 sound
  drivers), checked against the interpreters; the boards' hardware written fresh. Drawn by the GPU, exact to the
  pixel against the software model: the CV1000 games from their own draw lists, the others from their sprite lists,
  tile layers and palettes.
- **Training mode** in every game: a practice point with a replay of the last attempt, rewind through the last 30
  seconds or so, fast forward, an input display and a speed readout. From each game's own memory: start at any
  stage or straight at its boss, out of harm, bombs and ships that never run out, and the hit boxes as the game's
  own hit test reads them (ship, bullets, enemies, ground enemies, shots), each kind in a colour of its own.
- **Online play** with rollback: a game's two-player mode with someone on another machine, by a code, the lobby or
  an invitation from the waiting room; the host's input delay; country flags in the waiting room.
- **No added lag**: the controls are read when the game reads them, and run-ahead takes out the frames the games
  themselves take to answer a press. An input lag readout shows both.
- **The boards' slowdown, on by default**: the CV1000's CPU cache, bus and pipeline and its blitter (draws that hang
  over the screen's left or top edge cost only their list entry, as in MAME: two boards filmed at 60 pictures a second
  agree), and the PGM's
  video memory waits, so the games slow down where a board does, as they are played and scored (it can be turned
  off on the Game page for a slow device).
- **The picture**: stood up for an ordinary screen or as the cabinet has it for one on its side; whole-pixel or
  fitted scaling; the cabinet's 4:3 shape or square pixels; RetroArch's CRT and scanline shaders, with the
  scanlines down the picture or across it.
- Free play, straight to the title, save states, pause and frame advance, half and double speed, the board's test
  and service switches; keyboard and two gamepads, remapped in the launcher.
- **The launcher**: finds each game's set in a folder, lists the games by name, release date or board, and has
  the Features, Controllers and Online pages; each game's page shows its own files.
- **The launcher updates itself** from this version on: it checks the releases when it opens and offers a new one on
  the Games page, where **Update** downloads it, checks it and puts it in place (on Android it hands the new APK to
  Android's installer). A beta is offered newer betas too; a final version only final ones.
- Builds for macOS (Apple silicon and Intel), Linux x86_64 and ARM64 (the Steam Deck and Steam Machine included),
  Windows x64, and Android 9 or later on 64-bit ARM (one app for the whole collection, with touch controls).
- **The 68000 games run at the 68000's own speed, to the cycle.** Checked against Cave's MiSTer core running
  (DoDonPachi from power-on, its work RAM at every frame) and against its 68000 alone over every instruction the
  games use: a dozen instructions had the wrong time (among them ADDQ to memory, a MOVE to -(An), MOVEM, long
  arithmetic from a register, EOR, and the divides, which now take as long as their operands make them), and an
  interrupt is now taken where the 68000 takes it, its acknowledge waiting for the E clock. Zoomed sprites are placed to the
  256th of a pixel and overlap as the core's sprite chip draws them (MAME's rounding left many a pixel off): ESP
  Ra.De.'s pictures equal to the core's in every frame compared. DoDonPachi's boot, title
  and attract demo now go as the core's, where its random choices had parted at the end of the boot (docs/SLOWDOWN.md).
- **The YMZ280B's interrupts on time.** On Cave's 68000 board, a sound that ends interrupts the 68000 at the sound
  chip's own tick, as the board does, where it had waited for the next sixteenth of a frame; and the chip takes a
  write, and the board its blank bit, when the 68000's bus makes it, not at the instruction's start. Against Cave's
  MiSTer core, DoDonPachi's work RAM is equal at every frame for its first 5,269 frames, 38 seconds into stage play,
  with the chip timed as the core times it (it had been 3,127). The chip keeps its board's crystal (the core runs it
  from the CPU's clock, which drifts from the crystal, so as played the two part at frame 3,128).
- **The PGM checked against its MiSTer core running**: DoDonPachi Dai-Ou-Jou's work RAM compared at every frame.
  The IGS023's video memory waits (and its own fetches holding the CPU), the time of each wait within the
  instruction, the sprite copy's start, the Z80's memory and sound latches as they are at the 68000's read, the
  sound clock and the level-4 interrupt are now the board's: 2,631 of 2,648 frames identical in attract and play, and
  8,205 of 8,250 through stage 5's slowdown, each difference a single frame (docs/SLOWDOWN.md, docs/PGM.md).
- **The CV1000's slowdown fitted to a real board**: the CPU's model (Slowdown as the board) is now measured against
  buffi's CV1000 benchmark run on an Ibara PCB, and every test is within 1.5% of the board but one (CPU QUICKSORT,
  6% fast); before, the CPU tests were up to 56% fast. The busy scenes slow down more than before, as the board's CPU
  is slower than the HS3 core the model followed (docs/SLOWDOWN.md, docs/plans/BENCHMARK.md). It costs about 15% more
  processor time than the model before.
- **Slow motion and frame advance** for study: the Speed row is at the top of the Training mode page too (3/4 down to
  1/8, or faster), with the sound now played slower or faster by as much (it was silent away from full speed), as
  cps2recomp does; the page's **Frame advance** row stops the game and shows the frame's number, and then O, Tab or a
  gamepad's right trigger goes on a frame at a time (held: frame after frame). The game computes exactly the same
  frames. Stopped, slowed or faster, the frame shown is the game's own (not run-ahead's).
- **Attract mode** in every game (Alternative modes): the board started again and left to run its own show over and
  over, with no coin in and no controls, as cps2recomp's; Start or a coin ends it.
- **Less sound lag**: the sound reaches the system about 15 ms after the game makes it, down from about 43 ms (95 ms
  on the PGM; docs/LAG.md's Sound): the sound device asked for small buffers, as cps2recomp does, and the sound waiting
  kept at 10 ms by playing it a touch faster or slower, where before it was whatever it had grown to (up to 200 ms).
  `tools/audio_lag.sh` measures it.
- **An arcade monitor** (CRT Emudriver, a custom resolution): a new **Arcade monitor** page on the launcher's
  Features page (and the in-game menu's Display page, which can only turn it back off), as cps2recomp has it, every
  game on all three boards. *Full screen resolution*: full screen in the board's own resolution, pixel for pixel
  (CV1000 and Cave's 68000 board 320 x 240, Mazinger Z 384 x 240, the PGM 448 x 224), or a super resolution of its
  lines and 1920 columns or more (the PGM's 224 in a mode of 240 where the card has none of 224), at the refresh
  nearest the board's (60.02, 57.44 or 59.19 Hz); a game made for a monitor on its side shown as the board sends it,
  for a monitor turned as the cabinet's was. *Screen*: which screen it opens and goes full screen on. *Make the mode
  at the board's rate* and *Monitor* (Windows): Switchres makes that mode at exactly the board's rate within the
  monitor's ranges, the desktop's mode back at the end. *Keep the board's pace* (off by default): on an arcade mode
  the frames are synced to the screen's refreshes, with a frame delay (Windows) that reads each frame's controls as
  late before its refresh as its work allows; on, the board's clock, as in a window; online always the board's.
  *Compact menu*: the in-game menu's small letters, on by itself on an arcade mode, drawn on the board's own lines.
  Not on Android (recomp-common's `arcade_screen.h`; Switchres downloaded when a Windows program is built).
- **CV1000 draws over the screen's left or top edge timed as MAME times them again** (a list entry's read), with
  "Slowdown as the board" on. Timing them by the pixels they paint (#56) made Mushihimesama's stage 3 late about
  three times as often as two boards filmed at 60 pictures a second (port 1,228 late frames, the boards 356 and 384
  over the same game frames; now 303). Espgaluda II, Futari and Deathsmiles slow down less in their busy stages too.
  docs/BOARD-VIDEO.md, docs/SLOWDOWN.md.
- **The CV1000 blitter's interrupt (IRQ1)**, with "Slowdown as the board" on: the board raises it when a draw list is
  done. Every CV1000 game registers a function for it. Futari 1.5 and Black Label time the blitter with it and drop
  their programmed slowdown in a frame whose list took over 14 ms. Without it the port always slowed by the full
  amount (Futari 1.5 over a whole game: 5,573 late frames before, 5,324 now). Off: unchanged. docs/SLOWDOWN.md.
- **The Discord link at the top of the launcher's Online page** ("Join us on Discord"), as cps2recomp has it.
- **Sound filter**: the in-game menu's **Game > Sound** page and the launcher's Features page, every game on all
  three boards. What the sound chips hand over can be harsh in the treble, a hiss and grit that headphones and good
  speakers bring out; **Soft** takes the treble down from about 8 kHz, **Softer** from about 5 kHz (a second-order
  low-pass on what is played only, at the rate the board's sound is made: the game, recordings and online play are as
  before, and it is each player's own in an online match). Off by default (`port/sound_filter.h`, from cps2recomp).
- **The 68000 takes an interrupt where a real one does, for every instruction the games use.** Each instruction
  form in the twelve 68000 and PGM games (8,176, and 500 branches, jumps, returns and traps) was run on fx68k, the
  cycle-exact 68000 in the MiSTer cores, with the interrupt raised at every half cycle; the instructions that look at
  the interrupt earlier or later than their last prefetch (MOVE.L, MOVE to (An)+, MOVEM, DIVU/DIVS and a dozen more)
  now do it where fx68k does.
- **The sound chip restarts a voice cleanly**: a voice started again while it still sounded (DoDonPachi's tunes) had
  kept its old place between two samples, and ended up to a few of the chip's ticks off.
- **Cave's 68000 boards run at 57.44 Hz, a board's measured rate** (272 lines at 15.625 kHz, as nullobject probed on
  a Dangun Feveron board for the Cave MiSTer core), not MAME's unmeasured 57.55 Hz (271.5 lines); the blank is the
  32 lines not shown. The games run 0.2% slower, as the board does.
- DoDonPachi matches the Cave MiSTer core byte for byte for all 10,400 frames of its play script (three minutes, its
  slowdown included: the same frames late on both), with the sound chip timed as the core times it (a measurement
  option). With the port's shipped timing (the board's own sound crystal) and the 68000 started at the core's moment,
  for the first 3,127 frames; exactly as shipped, 130 (a board's reset phase is its own). docs/SLOWDOWN.md has the
  table and why.
- **The PGM's slowdown measured against a real board.** The PGM core's own test ROMs, whose results on a board its
  author published, run on the port: the 68000 and the sprite DMA were already the board's (within 0.005%), the video
  memory's waits were not (up to 50% fast where the chip draws). They now follow the board's (231 of 268 results
  within 0.5%, every one within 2% but four one-line windows), with a read-modify-write's write after its prefetch.
  The games' waits drop 2-12%; the frames they drop stay as they were (docs/PGM.md).
