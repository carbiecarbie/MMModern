#!/usr/bin/env python3
"""Plays the real mmodern executable with scripted input and records evidence.

The game runs in its own invisible X display with a private player folder and
a copy of the save. Every input leaves a numbered picture and the loudest sound
since the one before; the run ends with a contact sheet, a sound recording, the
save fields that changed and a report. It fails on a crash, a hang or a step
that could not be done. It does not judge the pictures: look at them.

  play.py --preset m101-castleview -c "key Up; key Space; key Escape"
  play.py --save copy.mmsave route.txt
  play.py --setup -c "key Down 2; key Return"      (without game data: a folder list)
  play.py --compare RUN_BEFORE RUN_AFTER

Steps, one per line or separated by ';' ('#' starts a comment):
  key NAME [TIMES]    X key name: Up Left space Return Escape Tab F1 c ctrl+Left
  hold NAME SECONDS   keep a key down
  type TEXT           type literal text
  click X Y           left click, in the game's 320x200 coordinates
  dclick X Y          double click
  rclick X Y          right click
  move X Y            rest the pointer there, for example to see a hint
  wheel STEPS         turn the mouse wheel where the pointer is, negative is down
  drag X Y X2 Y2      press, move, take a picture, release
  wait SECONDS        let animations, speech or monsters run
  save                F9, then list the save fields changed since the last one
  expect FIELD VALUE  fail unless the last save holds this value, for example
                      expect snapshot.camera.mapId.number 28
"""
import argparse
import array
import os
import pathlib
import re
import shlex
import shutil
import signal
import subprocess
import sys
import tempfile
import time
import wave

REPO = pathlib.Path(__file__).resolve().parents[3]
TITLE = "MMModern"
SUSPECT = re.compile(r"not supported yet|cannot |can't |failed|warning|error|invalid|unable|unavailable|refus|assert|terminate", re.I)
# SDL announces its recording device; the game did not say this.
NOISE = re.compile(r"SDL disk i/o audio|Writing to file \[")
# Checksums, real elapsed time, and a second view of the maps[side:number] fields.
ROUTINE = re.compile(r"^envelope\.|playTimeSeconds|^snapshot\.maps\[")
FACING = "NESW"
LISTED = 25


class Failed(Exception):
    pass


class Closed(Exception):
    """The game ended normally, as after quitting from its own menu."""


def tool(*command, check=True, **options):
    done = subprocess.run([str(part) for part in command], text=True, capture_output=True, **options)
    if check and done.returncode:
        raise Failed(f"{command[0]} failed: {(done.stderr or done.stdout).strip()}")
    return done.stdout.strip()


def cached(build, name):
    cache = build / "CMakeCache.txt"
    found = re.search(rf"^{name}:[A-Z]+=(.+)$", cache.read_text(), re.M) if cache.is_file() else None
    return found.group(1) if found else None


def parse(text):
    steps = []
    for line in re.split(r"[;\n]", text):
        line = line.split("#", 1)[0].strip()
        if line:
            steps.append(line)
    return steps


def difference(left, right):
    """Share of pixels that differ, in percent."""
    size = tool("identify", "-format", "%w %h", left).split()
    if size != tool("identify", "-format", "%w %h", right).split():
        return 100.0
    done = subprocess.run(["compare", "-metric", "AE", str(left), str(right), "null:"], text=True, capture_output=True)
    if done.returncode > 1:
        raise Failed(f"compare failed: {done.stderr.strip()}")
    return 100 * float(done.stderr.split()[0]) / (int(size[0]) * int(size[1]))


class Game:
    def __init__(self, options, run):
        self.options, self.run = options, run
        self.rows, self.problems, self.notes = [], [], []
        self.count = self.heard = self.logged = 0
        self.last = self.window = self.fields = None
        self.processes = []

    def start(self):
        o, run = self.options, self.run
        player = run / "xdg" / "MMModern"
        if o.player:
            shutil.copytree(o.player, player)
        else:
            player.mkdir(parents=True)
        env = {k: v for k, v in os.environ.items() if not k.startswith("MMODERN_") and k != "WAYLAND_DISPLAY"}
        env.update(XDG_DATA_HOME=str(run / "xdg"), SDL_VIDEODRIVER="x11", SDL_AUDIODRIVER="disk",
                   SDL_DISKAUDIOFILE=str(run / "sound.raw"))
        self.save = None
        command = [o.build / "mmodern"]
        if o.preset or o.save:
            self.save = run / "working.mmsave"
            if o.preset:
                extra = ["--ui-data", o.ui] if o.ui else []
                print(tool(o.build / "mmodern_test_save", o.preset, o.game, self.save, *extra))
            else:
                shutil.copyfile(o.save, self.save)
            self.fields = self.dump()
            command += ["--load-game", o.game, self.save]
        elif o.setup:
            if o.game and not (player / "game-folder.txt").exists():
                (player / "game-folder.txt").write_text(f"{pathlib.Path(o.game).resolve()}\n")
        else:
            # The player's own entry, past the once-only full story.
            if not (player / "settings.ini").exists():
                (player / "settings.ini").write_text("won=0\ndarkside_intro_seen=1\n")
            command += [o.game]
        if o.ui and not o.setup:
            command += ["--ui-data", o.ui]

        reading, writing = os.pipe()
        self.processes.append(subprocess.Popen(
            ["Xvfb", "-displayfd", str(writing), "-screen", "0", "1067x800x24", "-nolisten", "tcp"],
            pass_fds=[writing], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL))
        os.close(writing)
        with os.fdopen(reading) as pipe:
            number = pipe.readline().strip()
        if not number:
            raise Failed("Xvfb did not start")
        env["DISPLAY"] = f":{number}"
        self.env = env
        with open(run / "console.log", "wb") as log:
            self.game = subprocess.Popen([str(part) for part in command], cwd=run, env=env, stdout=log, stderr=log)
        self.processes.append(self.game)
        self.focus(o.startup)
        time.sleep(o.settle)
        self.shot("start")

    def x(self, *command, check=True):
        return tool(*command, check=check, env=self.env, timeout=30)

    def alive(self):
        if self.game.poll() is not None:
            if self.game.returncode == 0:
                raise Closed
            raise Failed(f"the game crashed or stopped with exit code {self.game.returncode}")

    def focus(self, patience=10):
        """Title, cutscenes and play each open their own window."""
        limit = time.monotonic() + patience
        while time.monotonic() < limit:
            self.alive()
            found = self.x("xdotool", "search", "--onlyvisible", "--name", TITLE, check=False).split()
            if found:
                if found[-1] != self.window:
                    self.window = found[-1]
                    self.x("xdotool", "windowfocus", "--sync", self.window)
                return
            time.sleep(0.1)
        raise Failed("no game window appeared")

    def title(self):
        return self.x("xdotool", "getwindowname", self.window, check=False)

    def point(self, x, y):
        """The host window position of an original 320x200 pixel (4:3 picture)."""
        shape = dict(re.findall(r"^(WIDTH|HEIGHT)=(\d+)", self.x("xdotool", "getwindowgeometry", "--shell", self.window), re.M))
        width, height = int(shape["WIDTH"]), int(shape["HEIGHT"])
        w, h = (width, width * 3 // 4) if width * 3 <= height * 4 else (height * 4 // 3, height)
        return (width - w) // 2 + int((x + 0.5) * w / 320), (height - h) // 2 + int((y + 0.5) * h / 200)

    def news(self):
        # The game's own mmodern.log repeats these lines.
        text = (self.run / "console.log").read_text(errors="replace")
        fresh, self.logged = text[self.logged:], len(text)
        return [line for line in fresh.splitlines() if line.strip() and not NOISE.search(line)]

    def sound(self):
        """Loudest sample written since the last call, in percent; None without a device."""
        raw = self.run / "sound.raw"
        if not raw.is_file():
            return None
        with open(raw, "rb") as stream:
            stream.seek(self.heard)
            data = stream.read()
        data = data[:len(data) - len(data) % 4]
        self.heard += len(data)
        samples = array.array("h", data)
        return round(100 * max(max(samples), -min(samples)) / 32768) if samples else 0

    def shot(self, label, details=()):
        name = f"{self.count:03d}-{re.sub(r'[^A-Za-z0-9]+', '-', label).strip('-')[:40]}.png"
        path = self.run / name
        for attempt in range(3):
            self.focus()
            try:
                self.x("import", "-window", self.window, path)
                break
            except Failed:  # The window was replaced between the two calls.
                if attempt == 2:
                    raise
        changed = difference(self.last, path) if self.last else None
        self.rows.append((name, changed, self.sound(), self.title(), [*details, *self.inspect(name)]))
        self.last, self.count = path, self.count + 1

    def inspect(self, place):
        news = self.news()
        self.notes += [f"{place}: {line}" for line in news if SUSPECT.search(line)]
        return [f"log: {line}" for line in news]

    def dump(self):
        out = tool(self.options.build / "mmodern_save_dump", self.save)
        return dict(line.split("\t", 1) for line in out.splitlines() if "\t" in line)

    def checkpoint(self):
        if not self.save:
            raise Failed("'save' needs --preset or --save")
        before = self.save.stat().st_mtime_ns
        self.x("xdotool", "key", "F9")
        limit = time.monotonic() + 10
        while self.save.stat().st_mtime_ns == before:
            self.alive()
            if time.monotonic() > limit:
                raise Failed(f"F9 did not write the save; window title: {self.title()}")
            time.sleep(0.1)
        time.sleep(self.options.settle)
        now = self.dump()
        lines = [f"{key}: {self.fields.get(key, '-')} -> {now.get(key, '-')}"
                 for key in sorted(self.fields.keys() | now.keys())
                 if self.fields.get(key) != now.get(key) and not ROUTINE.search(key)]
        path = self.run / f"{self.count:03d}-changes.txt"
        path.write_text("\n".join(lines) + "\n")
        self.fields = now
        side, number, x, y, facing = (now[f"snapshot.camera.{key}"] for key in ("mapId.side", "mapId.number", "x", "y", "direction"))
        details = [f"at {('Clouds', 'Darkside')[int(side)]} map {number} ({x},{y}) {FACING[int(facing)]}; {len(lines)} fields changed"]
        self.shot("save", details + [f"  {line}" for line in lines[:LISTED]] +
                  ([f"  ... {len(lines) - LISTED} more in {path.name}"] if len(lines) > LISTED else []))

    def step(self, line):
        self.alive()
        self.focus()
        verb, _, rest = line.partition(" ")
        rest = rest.strip()
        words = shlex.split(rest) if verb != "type" else [rest]
        if verb == "key" and len(words) in (1, 2):
            for _ in range(int(words[1]) if len(words) == 2 else 1):
                self.x("xdotool", "key", "--clearmodifiers", words[0])
                time.sleep(self.options.settle)
                self.shot(f"key {words[0]}")
            return
        if verb == "hold" and len(words) == 2:
            self.x("xdotool", "keydown", words[0])
            time.sleep(float(words[1]))
            self.x("xdotool", "keyup", words[0], check=False)
        elif verb == "type" and rest:
            self.x("xdotool", "type", "--delay", "120", rest)
        elif verb == "click" and len(words) == 2:
            x, y = self.point(int(words[0]), int(words[1]))
            self.x("xdotool", "mousemove", "--window", self.window, x, y, "click", "1")
        elif verb == "dclick" and len(words) == 2:
            x, y = self.point(int(words[0]), int(words[1]))
            self.x("xdotool", "mousemove", "--window", self.window, x, y, "click", "--repeat", "2", "--delay", "200", "1")
        elif verb == "move" and len(words) == 2:
            x, y = self.point(int(words[0]), int(words[1]))
            self.x("xdotool", "mousemove", "--window", self.window, x, y)
            time.sleep(1)
        elif verb == "rclick" and len(words) == 2:
            x, y = self.point(int(words[0]), int(words[1]))
            self.x("xdotool", "mousemove", "--window", self.window, x, y, "click", "3")
        elif verb == "wheel" and len(words) == 1:
            steps = int(words[0])
            self.x("xdotool", "click", "--repeat", str(abs(steps)), "--delay", "20", "5" if steps < 0 else "4")
        elif verb == "drag" and len(words) == 4:
            x, y = self.point(int(words[0]), int(words[1]))
            self.x("xdotool", "mousemove", "--window", self.window, x, y, "mousedown", "1")
            time.sleep(0.2)
            x, y = self.point(int(words[2]), int(words[3]))
            self.x("xdotool", "mousemove", "--window", self.window, x, y)
            time.sleep(self.options.settle)
            self.shot(f"{line} (held)")
            self.x("xdotool", "mouseup", "1")
        elif verb == "wait" and len(words) == 1:
            time.sleep(float(words[0]))
        elif verb == "save" and not rest:
            return self.checkpoint()
        elif verb == "expect" and len(words) == 2:
            held = (self.fields or {}).get(words[0], "absent")
            if held != words[1]:
                raise Failed(f"expected {words[0]} = {words[1]}, the last save holds {held}")
            return None
        else:
            raise Failed(f"unknown step: {line}")
        time.sleep(self.options.settle)
        self.shot(line)

    def stop(self):
        """SDL turns SIGINT into an ordinary window close."""
        if self.game.poll() is None:
            self.game.send_signal(signal.SIGINT)
            try:
                self.game.wait(15)
            except subprocess.TimeoutExpired:
                self.problems.append("the game ignored the window close for 15 s (hang)")
                return
        if self.game.returncode:
            self.problems.append(f"the game closed with exit code {self.game.returncode}")
        self.inspect("on close")

    def close(self):
        for process in reversed(self.processes):
            if process.poll() is None:
                process.kill()
            process.wait()


def sheet(run, names, output):
    if names:
        tool("montage", "-label", "%t", *[run / name for name in names], "-tile", "4x", "-geometry", "400x300+4+4",
             "-background", "#222", "-fill", "white", output)


def play(options, steps):
    parent = pathlib.Path(options.out or tempfile.gettempdir()).resolve()
    if parent == REPO or REPO in parent.parents:
        raise Failed("pictures hold original game art: choose --out outside the checkout")
    os.umask(0o077)
    parent.mkdir(parents=True, exist_ok=True)
    run = pathlib.Path(tempfile.mkdtemp(prefix="mmodern-verify-", dir=parent))
    game = Game(options, run)
    done = 0
    try:
        game.start()
        for line in steps:
            done += 1
            game.step(line)
        game.stop()
    except Closed:
        game.inspect("on close")
        if done < len(steps):
            game.problems.append(f"the game closed at step {done} of {len(steps)}: {steps[max(done, 1) - 1]}")
    except (Failed, subprocess.TimeoutExpired, ValueError) as error:
        game.problems.append(f"{steps[done - 1] if done else 'start'}: {error}")
        try:
            game.shot("failure")
        except (Failed, Closed, AttributeError, subprocess.TimeoutExpired):
            pass
    finally:
        game.close()
    raw = run / "sound.raw"
    if raw.is_file():
        with wave.open(str(run / "sound.wav"), "wb") as sound:
            sound.setparams((2, 2, 48000, 0, "NONE", ""))
            sound.writeframes(raw.read_bytes())
        raw.unlink()
    report = []
    for name, changed, loud, title, news in game.rows:
        moved = "first picture" if changed is None else f"{changed:.1f}% of the picture changed" if changed else "NO VISIBLE CHANGE"
        heard = "no sound device" if loud is None else f"sound peak {loud}%" if loud else "silent"
        report.append(f"{name}  {moved}, {heard}  [{title}]")
        report += [f"    {line}" for line in news]
    for heading, lines in (("LOG LINES TO EXPLAIN:", game.notes), ("FAILED:", game.problems)):
        if lines:
            report += ["", heading] + [f"  {line}" for line in lines]
    if not game.problems:
        report += ["", f"All {len(steps)} steps ran without a crash or hang. Now look at the pictures."]
    try:
        sheet(run, [row[0] for row in game.rows], run / "sheet.png")
    except Failed as error:
        report.append(f"No contact sheet: {error}")
    (run / "report.txt").write_text("\n".join(report) + "\n")
    print("\n".join(report))
    print(f"\nEvidence: {run}")
    return 1 if game.problems else 0


def compare(left, right):
    """Pairs the pictures of two runs by step number, for example two builds.

    Clicks may differ between them, when the change moved a button.
    """
    pictures = [{p.name[:3]: p for p in pathlib.Path(side).glob("[0-9][0-9][0-9]-*.png")} for side in (left, right)]
    if not all(pictures):
        raise Failed("--compare needs the evidence folders of two runs")
    output = pathlib.Path(tempfile.mkdtemp(prefix="versus-", dir=right))
    for number in sorted(pictures[0].keys() | pictures[1].keys()):
        pair = [side.get(number) for side in pictures]
        if None in pair:
            print(f"{(pair[0] or pair[1]).name}: only in the {'first' if pair[0] else 'second'} run")
            continue
        name = pair[1].name if pair[0].name == pair[1].name else f"{pair[0].name} / {pair[1].name}"
        share = difference(*pair)
        if share:
            joined = output / pair[1].name
            tool("montage", *pair, "-tile", "2x1", "-geometry", "+4+4", joined)
            print(f"{name}: {share:.1f}% differs, side by side in {joined}")
        else:
            print(f"{name}: identical")
    return 0


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("route", nargs="?", help="file with the steps")
    p.add_argument("-c", "--commands", help="the steps themselves")
    entry = p.add_mutually_exclusive_group()
    entry.add_argument("--preset", help="mmodern_test_save preset to generate and load")
    entry.add_argument("--save", type=pathlib.Path, help="save to copy and load")
    entry.add_argument("--title", action="store_true", help="start as a player does, at the logos and title")
    entry.add_argument("--setup", action="store_true", help="start at the setup screen; opens its main page when the game folder is known")
    entry.add_argument("--compare", nargs=2, metavar="RUN")
    p.add_argument("--build", type=pathlib.Path, default=REPO / "build-linux-rel")
    p.add_argument("--game", help="game folder; default: the one the build was configured with")
    p.add_argument("--player", type=pathlib.Path,
                   help="player folder to copy, for example another run's xdg/MMModern or one holding a prepared settings.ini")
    p.add_argument("--ui", help="uncompressed English XEEN.DAT, when discovery needs it")
    p.add_argument("--out", help="parent folder for the evidence; default: the temporary folder")
    p.add_argument("--settle", type=float, default=0.6, help="seconds between an input and its picture")
    p.add_argument("--startup", type=float, default=60, help="seconds to wait for the first window")
    o = p.parse_args()
    missing = [name for name in ("Xvfb", "xdotool", "import", "compare", "montage") if not shutil.which(name)]
    if missing:
        p.error(f"missing {', '.join(missing)}: install Xvfb, xdotool and ImageMagick")
    if o.compare:
        return compare(*o.compare)
    if not (o.preset or o.save or o.title or o.setup):
        p.error("choose --preset, --save, --title or --setup")
    if bool(o.route) == bool(o.commands):
        p.error("give the steps as a file or with -c")
    o.build = o.build.resolve()
    needed = ["mmodern"] + (["mmodern_save_dump"] if o.preset or o.save else []) + (["mmodern_test_save"] if o.preset else [])
    absent = [name for name in needed if not (o.build / name).is_file()]
    if absent:
        p.error(f"build first: cmake --build {o.build} --target {' '.join(absent)}")
    o.game = o.game or os.environ.get("GAME") or cached(o.build, "MMODERN_XEEN_DATA_DIR")
    o.ui = o.ui or cached(o.build, "MMODERN_XEEN_UI_DATA")
    if o.game and not pathlib.Path(o.game).is_dir():
        p.error(f"no such game folder: {o.game}")
    if not o.game and not o.setup:
        p.error("no game folder: pass --game (only --setup works without the original data)")
    if o.player and not o.player.is_dir():
        p.error(f"no such player folder: {o.player}")
    return play(o, parse(o.commands or pathlib.Path(o.route).read_text()))


if __name__ == "__main__":
    try:
        sys.exit(main())
    except Failed as error:
        sys.exit(f"play.py: {error}")
