#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2027 Tommy McLeroy. Part of spelunkomp.
"""The README's picture of every game's title screen (docs/screenshots/titles.jpg), each made from your own ROM set by
the game's program, unseen, at the frame its game.cfg's side_art_1 names. Run it after adding a game:

  tools/make_titles.py --programs /Applications/Spelunkomp.app/Contents/MacOS --roms ROMS

ROMS holds each set as <id>.zip, or is the launcher's launcher.ini, which says where each is. A title made already
(work/titles/<id>/title.png) is used again: delete it to make it anew. Needs ImageMagick's magick.
"""
import argparse
import concurrent.futures
import os
import pathlib
import re
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
TILE, COLUMNS = (240, 320), 9
# (versions whose title is the same picture as another's)
SAME = {"donpachi": "donpachij", "ketikd": "ket", "ketarr": "ket", "s1945j": "s1945"}


def sheet(pictures, out, tile, columns, gap=8, back="#0B0B14"):
    """One picture of them all, `columns` to a row, the last row centred. Each is (file, width, height), drawn at that
    size in the middle of its tile."""
    tw, th = tile
    rows = -(-len(pictures) // columns)
    width, height = columns * (tw + gap) + gap, rows * (th + gap) + gap
    args = ["magick", "-size", f"{width}x{height}", f"xc:{back}"]
    for n, (file, w, h) in enumerate(pictures):
        row, col = divmod(n, columns)
        here = min(columns, len(pictures) - row * columns)
        left = (width - here * (tw + gap) + gap) // 2 + col * (tw + gap)
        args += ["(", str(file), "-alpha", "off", "-resize", f"{w}x{h}!", ")", "-geometry",
                 f"+{left + (tw - w) // 2}+{gap + row * (th + gap) + (th - h) // 2}", "-composite"]
    subprocess.run(args + ["-strip", "-quality", "88", str(out)], check=True)
    print(f"make_titles: {out}: {len(pictures)} titles, {width}x{height}")


def sets(where):
    if where.is_dir():
        return lambda game: where / f"{game}.zip"
    found, game = {}, None
    for line in where.read_text().splitlines():
        if line.startswith("["):
            game = line.strip("[]").removeprefix("game.")
        elif line.startswith("rom="):
            found[game] = pathlib.Path(line[4:])
    return found.get


def make(game, program, rom):
    folder = ROOT / "work/titles" / game
    picture = folder / "title.png"
    if picture.exists():
        return picture
    if not rom or not rom.exists() or not program.exists():
        return None
    folder.mkdir(parents=True, exist_ok=True)
    # (the whole screen at that frame, and no other picture: the game's own line may keep only a part)
    config = (ROOT / "games" / game / "game.cfg").read_text()
    frame = re.search(r"^side_art_1 = Title \| (\d+)", config, re.M)[1]
    config = re.sub(r"^side_art_(\d+|features|press) *=.*\n?", "", config, flags=re.M)
    (folder / "game.cfg").write_text(f"{config}\nside_art_1 = Title | {frame}\n")
    with open(folder / "make.log", "w") as log:
        subprocess.run([program, "--game", folder / "game.cfg", "--software", "--mute", "--roms", rom, "--saves", folder,
                        "--settings", folder / "settings.ini", "--make-side-art", folder], stdout=log, stderr=log,
                       env=dict(os.environ, SPELUNK_HIDDEN_WINDOW="1"))
    return picture if picture.exists() else None


def main():
    args = argparse.ArgumentParser()
    args.add_argument("--programs", type=pathlib.Path, required=True)
    args.add_argument("--roms", type=pathlib.Path, required=True)
    args = args.parse_args()
    rom = sets(args.roms)
    games = sorted((f.parent.name for f in ROOT.glob("games/*/game.cfg") if f.parent.name not in SAME),
                   key=lambda g: re.search(r"^name = (.*)", (ROOT / "games" / g / "game.cfg").read_text(), re.M)[1].lower())
    with concurrent.futures.ThreadPoolExecutor(2) as pool:
        made = dict(zip(games, pool.map(lambda g: make(g, args.programs / g, rom(g)), games)))
    missing = [g for g in games if not made[g]]
    if missing:
        sys.exit(f"make_titles: no title made for {', '.join(missing)} (its program, its set, or work/titles/<id>/make.log)")
    pictures = []
    for game in games:
        w, h = map(int, subprocess.run(["magick", "identify", "-format", "%w %h", str(made[game])], check=True,
                                       capture_output=True, text=True).stdout.split())
        # (the monitor is 4:3, on its side for the vertical games)
        pictures.append((made[game], *(TILE if h > w else (TILE[0], TILE[0] * 3 // 4))))
    sheet(pictures, ROOT / "docs/screenshots/titles.jpg", TILE, COLUMNS)


main()
