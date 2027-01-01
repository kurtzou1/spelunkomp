# Features

Everything a player can switch on, game by game. Every feature is off unless chosen (free play and "Straight to the
title" are on to begin with, and can be turned off): with them all off a game plays as the board. They are chosen on
the in-game menu while playing (Esc, F1, a gamepad's Guide, or Start and Select together; the Controllers page's
Menu button can add the left stick's click, or leave only Start and Select), where each is under one of its tabs
(Game, Display, Sound, Online, Training, Modes, Cheats, Capture). The launcher's **Settings** page has only what is set
before a game starts, and what is set once: the renderer, the CRT output and screen, how the monitor stands, how the game starts and runs (Start, Processor between frames), the match's readouts and the export sizes; a game's own board settings are a card on its page, and autofire is on the Controllers page as well as in the in-game menu. The in-game menu keeps what a player changes while playing, the most changed first. A game's program lists its own with `--list-features`.

## The games

| Board | Games |
| --- | --- |
| CV1000 (SH-3) | Mushihimesama (and its 2011 Cave Matsuri Ver 1.5), Ibara, Ibara Kuro Black Label, Espgaluda II, Pink Sweets (and its Suicide Club hack), Mushihimesama Futari (Ver 1.0, Ver 1.5, Black Label and its 2009 Another Ver), Muchi Muchi Pork!, Deathsmiles and MegaBlack Label, DoDonPachi Dai-Fukkatsu (Ver 1.0, Ver 1.5 and Black Label), Akai Katana, DoDonPachi SaiDaiOuJou |
| Cave's 68000 board | DonPachi (Japan Ver 1.01 and US Ver 1.12), DoDonPachi, Dangun Feveron, ESP Ra.De., Guwange, Mazinger Z, Air Gallet |
| IGS PGM | DoDonPachi Dai-Ou-Jou and Black Label, Ketsui (and its 2007 IKD Special and trap15's Arrange), Espgaluda, DoDonPachi II: Bee Storm |

Each needs its own arcade ROM set, one version of it: the launcher's page for the game names the set.

## Every game

| Page | Feature | What it does |
| --- | --- | --- |
| Game | Free play | No coins needed: Start begins a game or continues one. Off: a coin (5, or a gamepad's Select) for each credit |
| Game | Start | Straight to the title: the board's checks, warning and logos run unseen. Or the whole boot, as the board shows it |
| Game | Processor between frames | Full (the default): all of each frame's wait spent busy, so the processor's clock is not turned down between frames, for the most speed, using more power and battery (port/keep_awake.h; docs/LAG.md). Light: only the last 3 ms of the wait, for longer on a battery (a Steam Deck about 1.6 to 2.7 W less, with more frames late); Light is Full with run-ahead at 2 frames or more, or Auto. Off: the processor rests as it will. The same game with any |
| Game | Slowdown | Arcade perfect unless changed: the board's CPU waiting on its memory worked out, so the game slows where a board does (CV1000: docs/SLOWDOWN.md; PGM: its waits). Light and Lighter (CV1000): nearly the same for less processor time; the PGM plays them as Arcade perfect. None: busy scenes at full speed, for a slow device. One row for both boards, in the launcher and the in-game menu, taking effect at once (online: the host's, fixed for the match). Not yet compared with a board. Not on Cave's 68000 board, which has none to add |
| Graphics | Rotate screen | A vertical game upright, or turned right or left for a screen on its side, its menu and readouts with it. In the in-game menu (Display) too, and turned at once |
| Graphics | Menu orientation | Auto: the menu, the notes (SCREENSHOT SAVED, STOPPED) and the readouts turn with the picture, so As the cabinet on a monitor on its side they read upright there too. Upright: never turned, as before. Or turned to the right, upside down or to the left, for a monitor turned another way. The stick, the arrows, the mouse and a finger work the turned menu as it stands |
| Graphics | Scaling | Whole pixels (the largest whole multiple that fits), a fixed multiple, or fill the window |
| Graphics | Aspect | As the cabinet's 4:3 monitor, or square pixels |
| Graphics | Shader | RetroArch's shaders through librashader: CRT Geom, CRT Lottes, CRT Guest, CRT Royale, CRT Light, CRT Newpixie (a light CRT look with chromatic aberration, ghosting, a little curvature and scanlines), Cathode (nativeshvc's slot-mask TV), CRT DOS (Retro Crisis' presets: a sharp computer monitor), scanlines, xBRZ and more, or your own preset |
| Graphics | Your own preset | The preset Your own draws with, chosen by name from every `.slangp` in the shaders folder all the games share (folders in it too, so a RetroArch shader pack goes in whole with its passes): `%APPDATA%\Spelunkomp\shaders\`, `~/Library/Application Support/Spelunkomp/shaders/`, `~/.local/share/Spelunkomp/shaders/`, or `user/Spelunkomp/shaders/` in portable mode. The launcher makes it, its **Open shaders folder** button opens it, and updates leave it alone. A game's own `shaders` folder, beside its settings, still works and comes first. A preset that fails to load says why, over the picture, in the menu and in the log. On Android the folder is in the app's own storage, which a computer over USB can usually reach but the phone's file manager usually can't: there is no import there yet |
| Graphics | Scanline direction | A shader's lines down the picture, as on the cabinet's turned monitor, or across it; Auto (the default) as the screen is shaped |
| Graphics | Renderer | GPU (the default): the board's drawing done by the graphics chip (docs/NATIVE.md). Software: by the processor, the reference the GPU is checked against; the same picture, for small integrated graphics (Intel UHD or Iris, a low-end phone's GPU) where it can be faster. Used from the next start; `--software` is Software whatever it says. The log (logs/game.log) suggests it when the GPU is Intel's integrated graphics or a low-end Mali or Adreno |
| Graphics | VSync | Off by default; on, each frame is shown at the screen's refresh, so the picture never tears
| Graphics | FPS counter | The frames shown each second, top right: under the board's rate (60, 59.2 or 57.4) when the machine is not keeping up |
| Graphics | Overlay opacity | How solid everything drawn over the picture is (the tools' readouts and notes, the input display, hit boxes, online play's words) and the gadgets' panels, as cps2recomp has it: Soft (the default, as they were drawn before), Faint or High contrast, changed at once (port/hud.h) |
| Graphics | Overlay text | The size of what the port writes over the game (online play's names, chat and readings, the FPS, speed and input lag readouts): Normal (the default), Large or Extra large; a line that doesn't fit is drawn smaller |
| Graphics | Overlay font | The letters of what the port writes over the game, at the screen's own size: Retro (the default), square dots, or Smooth, the launcher's; an arcade monitor or a small window keeps the game's own dots |
| Arcade monitor | CRT output | For a CRT of 15 kHz (CRT Emudriver on Windows, or a desktop at 15 kHz): Off, TV or Arcade monitor (the ranges the mode is made within: Switchres's `generic_15` or `arcade_15`). The game goes full screen on the CRT at its own lines and rate (CV1000 320 x 240 at 60.018 Hz, Cave's 68000 board 320 x 240 at 57.445 Hz, Mazinger Z 384 x 240, the PGM 448 x 224 at 59.186 Hz) as a super resolution of those lines (2560 columns): on Windows, and on Linux where the desktop is X11 (Batocera, say), made by Switchres as the game starts, with nothing to install; else a mode the system lists (the PGM's 224 lines one for one in a mode of 240 where the card has none of 224), else the desktop's own. Synced to the screen, one frame for each refresh, with a frame delay where the system says when it refreshes (Windows): each frame's controls read and its picture made as late before its refresh as the work allows, no added lag. Online always the board's clock. The in-game menu is compact there. A vertical game is shown as the board sends it. Set on the launcher's Settings page |
| Arcade monitor | CRT screen | Which screen is the CRT. Auto: the one whose desktop has 576 lines or fewer, else the main one; or the main one, or another in the order the system lists them. Set on the launcher's Settings page |
| Arcade monitor | CRT picture | A command (Display > Arcade monitor; Windows or Linux on X11, with the CRT output on): the picture's size and place on the CRT, set on the CRT itself with a test grid, the d-pad or arrows moving it and the shoulders or Q and E sizing it; kept for every game on this computer |
| Sound | Music, Music volume, Effects volume | In the CV1000 games, arcade music or your own MP3s, with separate levels for music and effects. The defaults are Arcade and both at 100%. [Setting it up](#your-own-music) |
| Sound | Sound filter | Softens the treble of what is played: Soft (from about 8 kHz) or Softer (about 5 kHz), a second-order low-pass on the sound as it is handed to the system only; the game, recordings and online play are as before. Each player's own online (port/sound_filter.h) |
| Controls | Touch profile (Android) | For games with a shot first, a bomb (the button named Bomb wherever it is, or game.cfg's `touch_auto_shot_bomb`: the guard barrier in Espgaluda and ESP Ra.De.) and a ship hit box. Arcade keeps the existing controls. Auto shot follows your finger, fires Full auto (or Rapid shot where there is no Full auto) while a ship is in play (a few frames on, a few more off, so that screens such as a stage's tally do not flicker it), and puts FOCUS over a larger BOMB near the left edge (a game's one more button, as Dai-Fukkatsu's HYPER, between them), Menu in the middle of the bottom row. Tap FOCUS to hold Shot or RAPID to switch back. Where the ship cannot fire (a boss's end, a stage's tally) the top button is SHOT, to hurry the tally on; FOCUS again, from the shot, as the next stage begins. A second finger put down away from the buttons does nothing (the first steers on). The game decides how held Shot behaves. Where held Shot charges an attack instead (Psikyo's games), the top button is the game's own (game.cfg's `touch_auto_shot_top`): MAGIC or CHARGE, holding Shot from a tap long enough for the attack (until the character's is charged, in Samurai Aces, Gunbird, Strikers 1945 and Tengai), or Gunbird 2's third button; Sol Divide's switches what is fired by turns between Shot and Sword, with MAGIC, both together, in BOMB's place (`touch_auto_shot_both`). ESP Ra.De.'s FOCUS holds its own laser button (`Focus Laser`). Deathsmiles fires the way the character faces, its lock shot held from the start (UNLOCK, then LOCK), with TURN, big, by BOMB, for the other way (`touch_auto_shot_turn`) and POWER, both shots together for Power-up. The same in Mazinger Z and the Raiden Fighters games (CHARGE) and Kingdom Grandprix (BOOST, the speed booster). Ibara's and Air Gallet's is LOCK, holding Shot, which holds the options where they are (`Unlock`). Where Shot held does nothing more than pressed by turns there is none (`None`). Batrider's and Battle Bakraid's is AURA: Shot let go long enough for the charge from a tap, and as long as it is held (`Rest Aura 200`), then fired again. So is Pink Sweets' and Suicide Club's big button, ROSE, for the Rose Cracker's gauge, which fills while nothing is fired. V-Five and Muchi Muchi Pork! have Shot held, not pressed by turns (`touch_auto_shot_fires`), and Raiden DX its own Rapid shot (`Held Rapid shot`); Muchi Muchi Pork!'s LARD holds the Lard attack in its place, the form's laser, until SHOT is pressed or the meter is empty (`Switch Lard attack`); Daioh's goes from one to the next of its three weapons, the one chosen held (`Switch Laser\|Missile`); Suicide Club's shot is its third button. Fingers only (game.cfg's `touch_fingers_only`, for a game with little more to press than its shot) is Auto shot without its buttons in play: the first finger steers and fires for as long as it is down, and nothing is fired without one. A second one presses by where it is: on the picture BOMB; under or beside it the top button or, with none there, the game's one other (Battle Garegga's FORM); or BOMB itself in a game with nothing else (Raiden), the picture then doing nothing. Each is as the button, from a tap or for as long as the finger stays; FOCUS and the like are on from a tap until the next, or, held for a quarter of a second, until it is lifted. A game with one more yet has that on show, large, where BOMB was (Batrider's SPECIAL, Ibara's FORM), and a game can say where each goes (Pink Sweets' `Rose|Speed|Form`). With no buttons to tell by, the room about the picture has a word as wide as it is: which is on, RAPID (or SHOT) in a very dark red, FOCUS (LOCK, LARD) in a very dark blue, a third (Daioh's ION, LASER and MISSILE, the next at each touch) in a very dark green; or, in a dark amber, what is pressed there, CHARGE or BOMB, brighter while it is. Darker yet with no finger down. The buttons are back out of play and on a tally. |
| Controls | Auto shot buttons (Android) | Where Auto shot puts FOCUS/RAPID and BOMB: Left (the right hand steers), or Right for the left hand, Coin and Start then moving to the left. |
| Controls | Touch movement 1:1 (Android) | In a game that can put its ship where it is told (so far the CV1000 games, Ketsui, Espgaluda, ESP Ra.De., Dangun Feveron, Hotdog Storm, the DonPachi games, Psikyo's games, Air Gallet, Mazinger Z, Battle Garegga, Armed Police Batrider, Battle Bakraid, Sorcer Striker, Batsugun and its Special Version, Dogyuun, V-Five, Truxton II, Sengeki Striker, Cyvern, Raiden, Raiden II, Raiden DX, the Raiden Fighters games, Viper Phase 1, Storm Blade, Twin Eagle II and Gun Frontier; where the field is wider than the screen, as in Ibara and Battle Garegga, the view follows the ship as the game's own steering moves it, on to the field's side while the finger holds the ship against the edge): following the finger, the ship goes exactly as far and as fast as the finger, as in Cave's own phone ports, instead of at the game's own speed; still leaning as it moves, held at the game's own edges, and through the game's own slowdown. Off unless chosen. A replay plays it as it was, as does a practice point's of the last attempt: what the ship was asked is kept with each frame's controls. Not used online (the finger is followed as usual there). |
| Controls | Autofire | For each of the game's buttons: Off, or pressed and let go 30, 20 or 15 times a second while held (by the board's frames: every other frame, two of three, two of four), as a cabinet's autofire board. The same in a replay, rewind and run-ahead; online each player's own (docs/ONLINE.md) |
| Controls | Rapid shot | A control of its own, Rapid shot (hold; S on the keyboard, no gamepad button until one is chosen): while held, the first button is pressed for some frames and let go for some, again and again, as the PC ports' Rapid Shot. Deathsmiles and Deathsmiles MegaBlack Label have two: Rapid shot left (hold; S) and Rapid shot right (hold; D), pulsing Shot left and Shot right. Rapid shot: pressed (1 to 8 of the board's frames, at first 4) and Rapid shot: let go (1 to 8, at first 3) are their Trigger time and Interval, which those ports show a frame less (their usual 3 and 2). Held with the game's full auto, for Mushihimesama's super shot (full auto held, the shot tapped quickly). By the board's frame number, so the same in a replay, rewind and run-ahead; online each player's own (runtime/board_settings.h) |
| Controls | Run-ahead | Takes out the frames of lag the game itself has: the game plays the same, only the picture is ahead (docs/LAG.md). Off, Auto (0 to 2 frames as the machine keeps up, fewer as soon as frames come late and more again once the next fits: port/auto_ahead.h), or 1 to 4 frames. Online none is run (rollback does its work), Auto or not |
| Controls | Input lag readout | The game's own frames from a press to the picture, what run-ahead takes off, and the port's own time; at the foot of the picture, moved above the input display and the speed readout where they leave it no room |
| Training mode | Practice point | The game kept as it is and brought back at once, as often as you like; a replay of your last attempt from it |
| Training mode | Rewind | Hold to run back through the last 30 seconds or so, then play on |
| Training mode | Fast forward | Hold to run several times as fast, without sound |
| Training mode | Input display | The stick and buttons as the game reads them |
| Training mode | Speed readout | How fast the game is going: under 100% where it slows down. On, with the host's time: beside it, this machine's own time a frame (the last second's mean), so a slow machine is told from the board's slowdown; logs/game.log has it a minute at a time |
| Display | Gadgets | Panels in the space beside the picture in a wide window, each on or off by itself on their own page (Display > Gadgets; a settings file from before, with one Gadgets for all, has them all as it was): the game's hidden counters read from its memory (a rank graph over the last half minute, gauges as meters, the second loop's terms), the score each stage made, the game's speed as a graph, this machine's frame rate as a graph (FPS: the longest time between two frames shown in each eight, against the board's frame; a red bar where a frame came late, and the rate as a number), the time this machine works on each frame as bars against the board's frame (Frame time: green, yellow, red at the line where frames begin to drop), the controls held. Only read, never written; none when the picture fills the window's width, and given way to the touch controls while they show (port/gadgets.h, docs/TRAINING.md#gadgets) |
| Display | Side art | Its own page under Display (the rows change the sides at once, the menu open). The game's own pictures in the space beside the picture: its title screen and, in some games, the pictures between its stages, each a moment of a run from the power on that game.cfg names (`side_art_N = name \| frame \| x y w h`, with `side_art_press` and `side_art_features` for the run; a moment that needs a run of its own, a later stage's picture, adds that run's features and controls: `\| start_stage=2`. Each set of moments is made in a run of its own; on a CV1000 a moment can keep parts of VRAM instead of the screen, `\| vram X Y W H [DX DY] [+ ...]`: the bitmap the game draws, clean of the HUD and sprites over it, which the headless runner's `--find-art FOLDER` finds: port/art_finder.h; on a PGM, whose screen is two tile layers and sprites, a moment can draw only some of the board's layers, `\| layers NAMES [X Y W H]`: background, sprites-behind, sprites and text joined by +, back to front over the backdrop's colour, `sprites:N` only the sprites at least N pixels across and down and `sprites!P,Q` those of palettes P and Q left out (a select screen's banner and timer), the part kept then as for the screen: the illustrations the PGM games draw as one big sprite, clean of the HUD and the ship and bullets: port/hw_pgm.h's LayerArt, the scene export's split of the picture). Made from the player's ROM set by the game program run again unseen (`--make-side-art FOLDER`) only by the launcher's Make side art, every game's at once (Games page, Tools: `--make-side-art-here`, two at a time; never by a game as it plays, whose Side art page says so until they are made), and kept in the game's folder (side-art/); nothing is shipped. Each run's pictures show as it ends; a run never presents its hidden window (macOS held each present for a drawable). On: one each side (the first moment on the left, the second on the right); Split: one picture's left half on the left and right half on the right, each against the game's picture. Size: Fit (whole, over a blurred copy of itself) or Fill (as large as fills the side). Picture: the game's order, its stage's, one by name, Cover (the launcher's cover of the game, downloaded or your own, on both sides: recomp-common/game_covers.h) or Two covers (its next cover on the right). Blurred game (a fourth choice, in every game, no pictures or run needed): the game's own picture as it plays, enlarged to cover the window, blurred and dimmed, under the picture and the gadgets, never over them; made on the graphics card each frame (the picture drawn a quarter of its size into a texture, halved with linear filtering, blurred in four small separable passes at an eighth, the taps a texel apart (Side art blur: Medium; Light at a quarter, Heavy at a sixteenth: port/backdrop.h), then stretched over the window by one pass: port/backdrop.h, port/gpu_base.cpp; the same in OpenGL under a shader, port/shading.cpp, and in SDL's renderer, port/main.cpp), so nothing is read back or blurred on the processor, and a stood-up game is blurred as it is shown; Size and Picture do not apply to it. Picture: Follow the stage, the default where the game has it (pictures named "Stage N" for two of its stages or more: that stage's while it is played; a stage with several pictures, "Stage N", "Stage N b", "Stage N c", has the first on the left and the second on the right, and with more than two the right side moves on to the next every 8 seconds, Split showing the first; a stage with one picture shows it on both sides; kept by name, `side_art_picture_id`; a game whose stages are played in the order the player picks, Deathsmiles, has them by place: `Game::stagePicture`), as the game has them, or one by name. A title is the whole title screen; the pictures made again when the plan's key changes (`SideArtPlan::Key`). The player's own left.png, right.png or split.png there come first. With the gadgets on too, each picture fits in the room below their panels on its side (a side with less than a third of its height left: the picture whole, the panels over it), its blurred copy under the panels, and they are drawn over Blurred game; not on Android (port/side_art.h) |
| Training mode | Speed (slow motion) | The Speed row at the page's top (as on the Game page): 3/4 down to 1/8 for study, or faster; the sound slowed with it. The game computes exactly the same frames |
| Training mode | Frame advance | Stops the game with the frame's number shown; then O, Tab or a gamepad's right trigger goes on a frame at a time (held: frame after frame). P or the row again plays on |
| Replays | Record replay, Play replay, Replay slot | Capture tab. Record replay keeps the board as it is and the controls the game is given each frame after, until the row again, a state loaded, a reset, a change of a feature that changes the game, or quitting; Play replay plays the slot's from where it began (F8 and Shift+F8 too); `REC` and the time so far over the picture while it records. A file for each of Replay slot's 99 (its own, not the save states' Slot), `replayN.bin` in the saves folder, compressed (a CV1000 game's about 16 MB, the others' well under 1 MB), whose row says what each holds (its length and when it was recorded); Record from power-on starts the game again and records from its first frame (a small file: the board as it is made compresses to little); Keep replay copies the slot's file to `exports/replays/` in the saves folder, named for the game and when it was recorded (Show replays folder opens it). While one plays: the game's controls, either player's, are the viewer's: left and right jump 10 s back and on (back through rewind's moments, kept while it plays; past them, from the last stage's start before it or the replay's, run on unseen), up and down change the speed (the player's own again at its end), button 1 stops it (left and right then go a frame back or on, held: frame after frame), button 2 with left or right goes to this stage's start, the stage before's or the next one's. The board is kept as each stage begins (`port/replay_marks.h`), so a stage seen once is gone to at once; one not seen yet is run to unseen. A bar along the top, for a few seconds after a press and while stopped, shows the place and where the stages begin (from the replay's ghost, or as they are met). Start takes over (the replay's features kept until a state is loaded or a reset), F8 takes over and records on into the Replay slot (the replay's frames before kept), and what was pressed is shown over the picture (Replay controls, on the Replays page, turns that off). Each frame a 300th of the board's RAM is hashed (`StateHashPart`), each 60 frames' hashes kept in the file and compared as it plays: "not as recorded from m:ss" at the first that differs, with the features that change the game (online play's: the Game page, the board, the cheats) as they were, set while it plays and the player's own again at its end. Each frame's controls are kept by the board's frame, so rewind and the practice point take a recording back with the game and a replay played on from where they take it; run-ahead's kept frames are not used meanwhile (the same frames either way). At its end the board's state hash is compared with the recording's: "not as recorded" if they differ. One with Touch movement 1:1 in it is a file of a newer format (5), which a build before it does not play; the others are as they were (4). Only for this build's state layout; not online (`--record-replay FRAME:FILE`, `--play-replay FRAME:FILE`, `--replay-keys FRAME:KEYS` for checks; `tools/check_replay.sh`) |
| Replays | Ghost, Ghost shows, Play against the ghost, Show ghosts folder | A recorded run's ship over the game being played, where it was at the same place of the same stage: by the game's own level timer where that is known (`level_clock` in `game.cfg`), else by the stage's time, put right by where the enemies are. It waits at a boss or a continue for the player. Ghost shows: Ship only; Ship and path (the second ahead of it, bombs, lost ships); Everything (its shots too). Always under the player's own ship. Each replay recorded, or played to its end exactly as recorded, has its ghost in `replayN.ghost` beside it (places and buttons only, nothing of the game's; 10 to 130 KB a minute, by how much is shot), in the Switch port's format. Keep replay copies both. Ghost lists by name the game's files in the ghosts folder (`ghosts` beside the `shaders` folder every game shares, folders in it too; told by the files' first line, `port/ghost_files.h`), then the replay slots that have one. A file there may carry who played it, said as it is chosen, and the replay it is from, as the Switch port's do. Play against the ghost uses that replay, or the slot's, or one beside the file with its name (`.bin`), and goes through the replay unseen to where its run begins the stage chosen (Ghost: start at) and hands the game over there, as Start does while a replay plays (the replay's features kept until a state is loaded or a reset; `--ghost FILE`, its place in the folder, or `--ghost "slot N"`; `--ghost-start FRAME`). It only reads the game: the same frames with it on or off. Not online, nor in attract mode (`runtime/ghost.h`, `port/ghost_keeper.h`, `port/ghost_shown.h`; `SPELUNK_GHOST_LOG=1` says each frame which of the ghost's it is) |
| Scene export | Export pictures, Show pictures folder | Side art's pictures (the moments game.cfg names, made the same way if they are not yet) copied as PNG files, the board's pixels, to exports/pictures beside the saves, named "<game> <moment>.png"; Show pictures folder opens it. Only for games with side art; not on Android (`--export-pictures FRAME` chooses it at a frame, for tests) |
| Scene export | Save scene, Record clip, Clip length, Show scenes folder | The picture taken apart, each of the board's layers by itself ([below](#scene-export)): Shift+F12 a frame, Ctrl+F12 a clip of 3, 5 or 10 seconds; Show scenes folder opens where they are saved |
| Online | Ping, Input delay, Hide names | What an online match shows at the bottom of the picture (docs/ONLINE.md) |

Always there: save states (F5 / F9, and the menu), pause (P) and a frame on (O; stopped, Tab or the right trigger too),
the speed from 1/8 to 8x (the menu, - and =; not in an online match),
the board's test switch (F2, or the menu's Test menu: a tap is held five seconds, as the games look for it held; on Psikyo's 68EC020 boards, Seta's 68000 one, Face's LINDA and Toaplan's second (but FixEight's), whose games look only at power-on, the board starts again with it held, on Toaplan's until Reset game) and service (F3), full screen (F11), screenshots (F12).
In a window, its place and size are kept in the game's `settings.ini` (`[window]`) and put back at the next start
where its title bar can still be grabbed on a screen; not full screen or maximised. Its shape is kept too (`shape`):
when the picture's shape, or the side art or gadgets widen it, changed since, only the place and height are put back
and the width fits the new shape.

## Scene export

The picture taken apart (`port/scene.h`; the in-game menu's **Game > Scene export** page, every game), in the files
cps2recomp's scene export writes, so that its scene diorama opens them. **Save scene** (Shift+F12) writes a folder in
`exports/scenes/` beside the saves: `picture.png`, the picture as shown, and each of the board's layers by itself as a
PNG with nothing where the layer has nothing; `scene.json` lists them back to front, and laid over each other on the
backdrop in that order they make `picture.png` again, pixel for pixel. What a layer is depends on the board:

- **Cave's 68000 board**: each tile layer at each of its tiles' priorities (`layer1`, or `layer1-p2` where a layer has
  tiles of more than one), and the sprites of each priority (`sprites-p0` to `sprites-p3`), as the chips put them: a
  sprite goes below the tiles of its own priority.
- **The PGM**: `sprites-behind` (the sprites the game puts behind the background), `background`, `sprites`, `text`.
- **The CV1000**, whose blitter draws each frame into one picture: the frame's draws in the order the game made them,
  run again from VRAM, a run of draws from the same part of VRAM in the same way one layer (`draws-1`...; joined to
  no more than 12), and `picture-under` for what no draw of the frame painted. Each layer has the picture's own pixels
  where it is in front, blends and all, and where a later one covers it, what its draws painted by themselves (their
  sources' colours, tinted; a blend as over nothing, its black left out).

- **Psikyo's 68EC020 boards**: `layer1`, `sprites-behind` (those under the second layer), `layer2`, `sprites`.
- **Psikyo's SH-2 boards**: at each priority from 0 its sprites (`sprites-p3`), its tile layers (`layer2-p3`) and a
  line colour made solid there (`fill-p3`).
- **Seibu SPI**: `back`, `middle`, `fore`, `text` and `sprites-p0` to `sprites-p3` among them (`back-fill`: the back
  layer's clear colour, where sprites go under it).
- **Seibu's two-V30 board**: `back`, `sprites-behind`, `front`, `sprites`, `text`. **With the COP** (Raiden II, DX):
  `sprites-p0`, `back`, `sprites-p1`, `middle`, `sprites-p2`, `front`, `sprites-p3`, `text`.
- **Super Kaneko Nova System**: the two tile maps by their tiles' priorities (`layer1-p2`, `layer2-p5`), the sprites'
  four (`sprites-p0` to `sprites-p3`) among them.
- **Seta's 68000 board**: `layer1`, `layer2`, `columns` (the sprites the chip draws in columns) and `sprites`, these two
  between the layers or in front of them.
- **Face's LINDA board**: `sprites`, `layer1` and `layer2` at each priority from 0 (`sprites-p1`, `layer2-p3`).
- **SSV**: the chip has a list, not layers: `background` (the tile rows under it all), then each run of the list's
  entries of one kind in its order (`rows-1`, `sprites-1`...).
- **Taito F2**: `text`, `layer1`, `layer2` and the sprite groups (`sprites-p0` to `sprites-p3`), in the order the
  priority chip ranks them.
- **Toaplan's GP9001 boards**: at each priority the three layers and the sprites (`layer1-p4`, `sprites-p4`), the
  text layer over all; with two chips (Batsugun, Dogyuun) each chip's apart (`chip1-`, `chip2-`).

On these boards a layer keeps its own pixels where one in front covers it (of sprites in one layer, the front one's; and
where the board puts its sprites together before the layers, as Super Kaneko's and Taito's do, a sprite hidden by
another sprite is in no layer), has the picture's where it is the one seen (blends and shadows in it), and a colour no
layer drew, other than the backdrop's, is a layer `backdrop` at the back. Nothing of this runs until a scene is asked
for. A clip takes each frame apart as it is drawn. A still is made when asked: on the Psikyo and Toaplan boards the
picture is drawn again from the board's memory; on the Seibu, SSV, Seta, Taito F2 and Super Kaneko ones, which change that
memory while or after they draw, one frame is run unseen and unheard and the board put back exactly as it was, so the
still is of the next frame.

The layers are turned as the picture is shown (a game made for a monitor on its side stood up), and `scene.json`'s
`pixelAspect` says a pixel's shape as the Graphics page's Aspect shows it (a PGM's are 1.5 times as tall as wide, stood
up). The sprites of a 68000 board or a PGM are saved each by itself too: `entries.png` holds every sprite drawn alone,
`entry-map.png` says which is in front at each pixel, and `scene.json`'s `entries` lists them front to back with the
box of the picture each covers. With the hit boxes on, they are a layer of their own (`overlay-boxes`) and listed in
`scene.json` (`boxes`: the ship's as player 1's); the training tools' writing is `overlay-hud`, at the writing's size.
**Record clip** (Ctrl+F12) saves the same for every frame of 3, 5 or 10 seconds (**Clip length**), each layer's frames
in a folder of its own (`sprites-p2/0001.png`...), written by threads beside the game; Ctrl+F12 again stops it sooner. **Show scenes folder**
opens `exports/scenes/` in the file manager (not on Android).

**The scene diorama** (`tools/diorama/diorama.html`, cps2recomp's): the launcher's **Open diorama** (Tools) opens it
in the browser; open a saved folder there (or drop it on the page) to see the layers as cut-outs at their own depths,
to turn, pull apart, photograph or record, a clip played frame by frame; click a sprite to pick it out of its layer.
Nothing leaves the browser. `--save-scene FRAME` and `--record-clip FRAME` do the same at a frame of a run (checks).

## From each game's facts

These rest on where each game keeps its stage, ships, bombs and the ship's safe time, and on its own hit test
(docs/TRAINING.md has the table of which game has which, and how each was found):

| Feature | What it does | Games |
| --- | --- | --- |
| Start at stage | A new game begins at the stage chosen, through the game's own start of it | all |
| Begin at the stage | (a command) A new game now at the stage chosen, from wherever the game is | as Start at stage |
| Straight to the boss | A new game run on unseen to the boss of its stage, the practice point set there | all (Akai Katana's stage 5 and Deathsmiles' castles time out) |
| Out of harm | Nothing hits the ship | all |
| Bombs never run out | The bombs filled again as used (a gauge kept full where the game has one in their place) | all |
| Ships never run out | A ship lost is not counted (Mazinger Z: energy) | all |
| Hit boxes | The ship's box, enemy bullets, enemies, ground enemies and the player's shots, each kind in a colour of its own or hidden | all |
| Bullet colour | (the Display page) The enemies' bullets and missiles drawn in shades of pink, cyan, green or white, known by their sprites' tiles (games/bgaregga/src/bgaregga.h); only the picture changes, and online each player has their own | Battle Garegga |
| Unlock hidden content | (the Game page) What the board's own codes unlock, choosable without them: Deathsmiles' Follett, Rosa and canyon stage; DoDonPachi Dai-Fukkatsu Ver 1.5's Strong Style, Ver 1.0's Type-B ship and Strong Style; Mushihimesama Futari Ver 1.0's Ultra mode; Futari Black Label's Spiritual Larsa after God mode's last boss, even with a ship lost; Muchi Muchi Pork's Manpuku and Harahara modes (up or down held as Start is pressed); Battle Garegga's four hidden ships (Gain, Chitta, Miyamoto and Bornnam). Off: as the board, where the codes still work. Held in RAM; Futari 1.0 copies its Ultra into the EEPROM as a game is played, as it does after its code, so the board keeps it unlocked from then on (as a real one does; the saves folder's eeprom.bin holds it). Online, the host's | Deathsmiles, Dai-Fukkatsu 1.0 and 1.5, Futari 1.0 and Black Label (both sets), Muchi Muchi Pork, Battle Garegga |

## The board's settings

These boards have no DIP switches: each game keeps its settings in its EEPROM (the PGM's: its battery RAM) and changes
them in its own test menu (F2). The **Board** page (under Game) has them, as the test menu does, each **As the board is
set** unless chosen: a choice is put in as the board starts (and at Reset game) in place of the test menu's, and the
board keeps its own, so As the board is set is the board again. Online, the host's. How each was found, and the
declarations: docs/TOOLKIT.md.

| Game | Its Board page |
| --- | --- |
| Air Gallet (`agallet`) | Difficulty, Hero counts, 1UP item appear point, Demonstration sound |
| DoDonPachi (`ddonpach`) | Game difficulty, Extend, Hero counts, C button, Continue, Advertise sound |
| DoDonPachi II: Bee Storm (`ddp2`) | Difficulty, Fighter life, Hidden stage limit, Continue, Demo sound |
| DoDonPachi Dai-Ou-Jou (`ddpdoj`) | Difficulty, Extend, Ship stock, Rapid fire (shot C), Continue, Demo sound |
| DoDonPachi Dai-Ou-Jou Black Label (`ddpdojblk`) | Difficulty, Extend, Ship stock, Rapid fire (shot C), Continue, Demo sound |
| DoDonPachi Dai-Ou-Jou Blue Label (`ddpdojblue`) | Difficulty, Extend, Ship stock, Rapid fire (shot C), Continue, Demo sound |
| Dangun Feveron (`dfeveron`) | Game difficulty, Extend, Hero counts, C button, Continue, Advertise sound |
| DonPachi (US 1.12) (`donpachi`) | Game difficulty, Extend, Hero counts, C button, Continue, Advertise sound |
| DonPachi (`donpachij`) | Game difficulty, Extend, Hero counts, C button, Continue, Advertise sound |
| Espgaluda (`espgal`) | Difficulty, Extend, Life counts, Full auto fire, Continue, Demo sound |
| Espgaluda II (`espgal2`) | Difficulty, Extend, Life stock, Continue, Demo sound, Rank display |
| ESP Ra.De. (`esprade`) | Game difficulty, Extend, Hero counts, Full auto, Continue, Advertise sound |
| Mushihimesama Futari Ver 1.0 (`futari10`) | Difficulty, Ship stock, Continue, Demo sound, Rank display |
| Mushihimesama Futari Ver 1.5 (`futari15`) | Difficulty, Ship stock, Continue, Demo sound, Rank display |
| Guwange (`guwange`) | Game difficulty, Damage level, C button, Continue, Advertise sound |
| Guwange Blue Label (`guwanges`) | Game difficulty, Damage level, C button, Continue, Advertise sound |
| Guwange: Omen (`guwangeo`) | Game difficulty, Damage level, C button, Continue, Advertise sound |
| Ibara (`ibara`) | Difficulty 1, Difficulty 2, Extend, Player counts, Continue play, Demo sound |
| Ibara Kuro Black Label (`ibarablk`) | Difficulty, Extend, Player counts, Continue play, Demo sound |
| Ketsui (`ket`) | Difficulty, Extend, Ship stock, Rapid fire (shot C), Continue, Demo sound, Rank display |
| Ketsui Arrange (`ketarr`) | Difficulty, Extend, Ship stock, Rapid fire (shot C), Continue, Demo sound, Rank display |
| Ketsui IKD 2007 Special (`ketikd`) | Difficulty, Extend, Ship stock, Rapid fire (shot C), Continue, Demo sound, Rank display |
| Mushihimesama Matsuri Ver 1.5 (`matsuri15`) | Difficulty, Ship stock, Rapid fire (shot C), Continue, Demo sound, Rank display |
| Mazinger Z (`mazinger`) | Difficulty, Life gauge, Demonstration sound |
| Muchi Muchi Pork! (`mmpork`) | Difficulty 1, Difficulty 2, Extend, Player counts, Continue play, Demo sound, Ranking save |
| Mushihimesama (`mushisam`) | Difficulty, Ship stock, Rapid fire (shot C), Continue, Demo sound, Rank display |
| Pink Sweets: Ibara Sorekara (`pinkswts`) | Difficulty 1, Difficulty 2, Extend, Player counts, Continue play, Demo sound, Ranking save |
| Pink Sweets: Suicide Club (`pinkswtssc`) | Difficulty 1, Difficulty 2, Extend, Player counts, Continue play, Demo sound, Ranking save |

Not yet: the later CV1000 games (Mushihimesama Futari Black Label and its Another Ver, Deathsmiles and MegaBlack
Label, DoDonPachi Dai-Fukkatsu Ver 1.0, 1.5 and Black Label, Akai Katana, SaiDaiOuJou), which write no settings to the
EEPROM: they keep them in the NAND flash (one block of it, the same in all nine). What their own test menus set is kept
in the saves folder, as their scores are; the Board page does not have them yet.

## Scores kept

A game's ranking is kept from one launch to the next, in the game's saves folder:

- **As the board keeps it**: the CV1000 games in the EEPROM (`eeprom.bin`) or, the later ones, the NAND flash
  (`nand.bin`: only the block the game writes, never the ROM set's file); DoDonPachi II: Bee Storm in the battery RAM
  (`eeprom.bin`). Pink Sweets and its Suicide Club keep theirs only with the Board page's **Ranking save** on: a new
  board has it off. ("Today's" ranking, in the CV1000 games that have one, begins anew at power on, as on the board:
  see below.)
- **Where the game forgets it** (Cave's 68000 boards: DonPachi, DoDonPachi, Dangun Feveron, ESP Ra.De., Guwange, Air
  Gallet, Mazinger Z, whose EEPROM has only the settings; Battle Garegga, whose four rankings are in work RAM; and Cave's PGM games, Dai-Ou-Jou, its Black Label and Blue
  Label, Ketsui, its IKD 2007 Special and its Arrange, and Espgaluda, which make their ranking anew at every power on; and Raiden, Raiden II
  and Raiden DX, whose boards keep nothing): the port keeps the table
  (`scores.bin`) and puts it back once the game has made its own. Loading a save state leaves this table as it is.
  Delete `scores.bin` for the board's own table again. Not in an online match: both sides have the game's own table,
  and the match's scores are not kept.

Not yet: Dai-Ou-Jou Black Label's Version A (its table is not Version B's, which is the one kept).

**Today's ranking from kept** (the Board page, off by default): most CV1000 games show only *today's* ranking in their
attract show and on the title, which the board makes anew from the game's own names and scores at every power on; the
ranking it keeps is shown only in its test menu (Mushihimesama: Back up data > Ranking display). With this on, today's
ranking begins as the kept one at power on and at Reset, so the attract show has your own names and scores; a score
made today goes into it as the board puts it there. Not in an online match, a replay, or after a save state is loaded
(until the next Reset): there the ranking is the match's, the replay's or the state's. In Mushihimesama, Espgaluda II,
Mushihimesama Futari 1.0, 1.5 and Black Label, Mushihimesama Matsuri, Deathsmiles and its MegaBlack Label,
DoDonPachi Dai-Fukkatsu 1.0, 1.5 and Black Label, Akai Katana and SaiDaiOuJou. Muchi Muchi Pork! shows the kept
ranking already ("up to today"). Not yet: Ibara, its Black Label, Pink Sweets and Suicide Club, whose today's ranking
and kept one have not been found in their memory.

## Alternative modes

- **Attract mode** (every game): the board started again and left to run its own show over and over, as a cabinet
  nobody is playing: the logos, the title, the demonstrations of play and the rankings, with the board's own sound. No
  coin is in (free play is off for it, so the show is not held at the press-start screen), the game is given no
  controls, and its features that change play (free play, a start at another stage, the cheats) are off while it runs.
  Start or a coin ends it, and the game is yours again as you had it. As cps2recomp's attract mode, with the whole show
  (cps2recomp's shooting games can also show only the demonstrations or only the story; not here yet). Not in an
  online match.

- **Dodge training** (DoDonPachi only so far): your ship alone against an emitter where a boss would be, firing the
  game's own enemy and boss patterns, one over and over, all in turn, or in scenarios from a warm-up to a gauntlet,
  with your hits counted (docs/DODGE.md). Not in the downloads yet: it is unfinished, and its patterns are data
  recorded from the game, made on the builder's machine (work/ddonpach/dodge_patterns.inc) like the translated code.

## Online play

Two players on two machines play a game's two-player mode together, with rollback, in every game: host from the
launcher's Online page or the in-game menu and give the other player the code, or list the match in the lobby.
The match has the host's board settings and free play; the training tools are off (docs/ONLINE.md).

## The launcher

One launcher for every game: finds each game's ROM set in a folder of them (or a set dropped on its window), lists
the games by name, release date or board, and has the Features, Controllers (keys and two gamepads, remapped) and
Online pages. In English, Spanish, Brazilian Portuguese and Korean. To start one game from a command or a
frontend, or run a cabinet from its stick: [CABINET.md](CABINET.md).

## Portable mode

Keeps the settings, saves, save states, each board's memory and the logs with the download instead of in your user
folder, so the whole folder can go on a usb drive and be carried to another computer. To turn it on, put an empty
file named `portable.txt` in the folder the download was unpacked to:

- Windows and Linux: beside the launcher (for an AppImage, beside the AppImage).
- macOS: beside `Spelunkomp.app`, in the folder it is in (never inside the app).

Everything then goes in a `user/` folder there. The first time, the launcher offers to copy what is already in your
user folder (nothing is moved or deleted). The folder must be one you can write to: not a read-only drive or Program
Files. Take `portable.txt` away to go back to your user folder, as it was. The launcher's Tools page shows which
folder is in use, with a button that opens it. Not on Android.

## Your own music

In a CV1000 game, pause during a tune and look at **Sound → Music**. The description shows the file name to
use for that tune and the current stage when known. The numbers are the game's own music cues, so the order
can differ from an album's.

1. Make a folder named `music` beside that game's `settings.ini`. On Mac, for example, use
   `~/Library/Application Support/Spelunkomp/Games/Mushihimesama/music/`.
2. Copy your own MP3 files into it. In Mushihimesama, `tune-7.mp3` replaces the main stage 1 theme.
   `tune-4.mp3` replaces the boss entrance and `tune-5.mp3` replaces the boss theme. To use a different
   version for just the first boss, add `tune-5-stage-1.mp3`. A stage-specific file takes priority.
3. Choose **Sound → Music → Your MP3s**. Switch back to Arcade and then to Your MP3s to read changed files.

Tracks loop from the beginning until the board changes the music. A missing or unreadable file leaves the
original tune in place. The game reads files up to 32 MiB each, keeping up to 192 MiB of decoded music in memory.
Loading a saved game restarts its replacement track. The original sound chip keeps running, so you can switch
back at any time. Music volume controls channel 0, and Effects volume controls the remaining channels, including
voices. A sound a game puts on a different channel follows that channel's level.

## Music and effects volume

**Sound → Music volume** and **Effects volume** set the two apart, from 100% to Off, in the CV1000 games, the PGM games
(Ketsui, DoDonPachi II, DoDonPachi DaiOuJou, Espgaluda) and Cave's own first games (DonPachi, DoDonPachi, Dangun
Feveron, ESP Ra.De., Guwange). Only what is heard changes: the game, its replays and online play are the same at any
setting.

These boards mix music and effects in one sound chip, but each game keeps its music on voices of its own: the
`music_voices` line of its `game.cfg` (DonPachi has a chip for each). A game without the line has no such rows.
`tests/check_volumes.py` checks a game's two halves against the whole.
