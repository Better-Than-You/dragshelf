#!/usr/bin/env python3
"""Build a fake home for recording DragShelf demos.

Creates showcase files (wallpapers, README, a PDF, short videos) with recent
mtimes so they lead the palette, plus ~23k filler entries with old mtimes so
the footer count and search latency match a real home. Filler files are
sparse: they report a size but take no disk space.

Usage: demo/setup.py [DEMO_HOME] [--wallpapers DIR] [--entries N]
Default DEMO_HOME: /home/you if writable, else ~/dragshelf-demo.
"""
import argparse, os, random, shutil, subprocess, sys, time
from pathlib import Path

REPO = Path(__file__).resolve().parent.parent
BIN = REPO / "build" / "dragshelf"
NOW = time.time()
MIN, HOUR, DAY = 60, 3600, 86400
rng = random.Random(1219)
FONT = subprocess.run(["fc-match", "-f", "%{file}", "sans"], capture_output=True,
                      text=True).stdout or "DejaVu-Sans"


def default_home():
    you = Path("/home/you")
    if you.is_dir() and os.access(you, os.W_OK):
        return you
    return Path.home() / "dragshelf-demo"


def touch(path: Path, age: float):
    t = NOW - age
    os.utime(path, (t, t), follow_symlinks=False)


def sparse(path: Path, size: int, age: float):
    path.parent.mkdir(parents=True, exist_ok=True)
    with open(path, "wb") as f:
        f.truncate(size)
    touch(path, age)


def old():
    return rng.uniform(20 * DAY, 900 * DAY)


# ---------------------------------------------------------------- showcase
def showcase(home: Path, wallpapers: Path):
    pics = home / "Pictures" / "Wallpapers"
    pics.mkdir(parents=True, exist_ok=True)
    walls = sorted(p for p in wallpapers.iterdir()
                   if p.suffix.lower() in (".jpg", ".jpeg", ".png", ".webp"))
    # forest-calm first if present: it becomes the `:i wall` top hit.
    walls.sort(key=lambda p: (p.stem != "forest-calm", p.name))
    for i, src in enumerate(walls):
        stem = src.stem.lower().replace(" ", "-").replace("_", "-")
        dst = pics / f"wallpaper-{stem}{src.suffix.lower()}"
        shutil.copy2(src, dst)
        touch(dst, 8 * MIN if i == 0 else rng.uniform(1 * DAY, 12 * DAY))

    # Real repo checkout: README.md is the `read` hit.
    proj = home / "Projects" / "dragshelf"
    files = subprocess.run(["git", "-C", str(REPO), "ls-files"], capture_output=True,
                           text=True, check=True).stdout.split()
    for rel in files:
        src = REPO / rel
        if not src.is_file():
            continue
        dst = proj / rel
        dst.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(src, dst)
        touch(dst, rng.uniform(1 * DAY, 4 * DAY))
    touch(proj / "README.md", 15 * MIN)
    touch(proj / "src" / "fileindexmodel.cpp", 3 * HOUR)

    docs = home / "Documents"
    docs.mkdir(parents=True, exist_ok=True)
    pdf = docs / "project-proposal.pdf"
    subprocess.run(["magick", "-size", "1240x1754", "xc:white", "-fill", "#222",
                    "-font", FONT, "-pointsize", "56",
                    "-annotate", "+120+220", "Project Proposal",
                    "-pointsize", "28", "-fill", "#555",
                    "-annotate", "+120+300", "Q1 2027 · draft v3",
                    "-pointsize", "24", "-fill", "#333",
                    "-annotate", "+120+420",
                    "1. Goals\n\n2. Scope\n\n3. Timeline\n\n4. Budget\n\n5. Risks",
                    str(pdf)], check=True)
    touch(pdf, 3 * MIN)
    notes = docs / "meeting-notes.md"
    notes.write_text("# Meeting notes, 19 Dec\n\n- Ship the overhaul\n- Record the demo\n"
                     "- Post the thread on Friday\n")
    touch(notes, 2 * HOUR)

    shots = home / "Pictures" / "Screenshots"
    shots.mkdir(parents=True, exist_ok=True)
    shot = shots / "screenshot-2026-12-19.png"
    subprocess.run(["magick", "-size", "1920x1080", "gradient:#1e1e2e-#89b4fa", str(shot)],
                   check=True)
    touch(shot, 1 * HOUR)

    vids = home / "Videos"
    vids.mkdir(parents=True, exist_ok=True)
    for name, src, age in [("timelapse-sunset.mp4", "testsrc2", 40 * MIN),
                           ("screen-recording-2026-12-18.mp4", "smptebars", 1 * DAY + 2 * HOUR),
                           ("lecture-linear-algebra.mp4", "mandelbrot", 6 * DAY)]:
        out = vids / name
        subprocess.run(["ffmpeg", "-loglevel", "error", "-y", "-f", "lavfi", "-i",
                        f"{src}=size=1280x720:rate=30", "-t", "3", "-pix_fmt", "yuv420p",
                        str(out)], check=True)
        touch(out, age)

    dl = home / "Downloads"
    dl.mkdir(parents=True, exist_ok=True)
    palette = dl / "catppuccin-palette.png"
    subprocess.run(["magick", "-size", "200x100", "xc:#f5c2e7", "xc:#cba6f7", "xc:#89b4fa",
                    "xc:#a6e3a1", "+append", str(palette)], check=True)
    touch(palette, 5 * HOUR)


# ------------------------------------------------------------------ filler
WORDS = ("core api auth cache client config data db engine event graph http index "
         "io job log math model net parser queue render router schema server shell "
         "store stream task theme ui util view worker").split()
PROJECTS = ["weather-cli", "notes-sync", "pixel-editor", "budget-tracker", "chess-engine",
            "blog", "dotfiles", "ray-tracer", "todo-api", "markdown-preview", "mqtt-bridge",
            "portfolio-site", "rss-reader", "habit-tracker"]
JS = {"blog", "portfolio-site", "todo-api", "markdown-preview", "habit-tracker"}
PKGS = ("react react-dom lodash express axios chalk commander debug semver uuid yargs "
        "zod vite esbuild rollup postcss tailwindcss typescript eslint prettier jest "
        "ws dotenv cors body-parser mime glob minimatch picomatch fast-glob").split()


class Budget:
    def __init__(self, n):
        self.left = n

    def take(self):
        self.left -= 1
        return self.left >= 0


def gen_project(root: Path, name: str, b: Budget, dirs: list):
    p = root / name
    lang = "ts" if name in JS else rng.choice(["py", "rs", "go", "cpp"])
    sparse(p / "README.md", rng.randint(800, 6000), old()); b.take()
    sparse(p / ".gitignore", 120, old())
    for d in ["src", "tests", "docs", "assets"]:
        dirs.append(p / d); b.take()
        for _ in range(rng.randint(15, 60)):
            if not b.take():
                return
            w = f"{rng.choice(WORDS)}_{rng.choice(WORDS)}" if lang != "ts" else \
                f"{rng.choice(WORDS)}{rng.choice(WORDS).title()}"
            ext = {"assets": rng.choice(["png", "svg", "json"]), "docs": "md"}.get(d, lang)
            sparse(p / d / f"{w}.{ext}", rng.randint(200, 40000), old())
    if name in JS:
        nm = p / "node_modules"
        for pkg in PKGS:
            for sub in ["", "lib", "dist", "types"]:
                dirs.append(nm / pkg / sub if sub else nm / pkg); b.take()
                for _ in range(rng.randint(10, 45)):
                    if not b.take():
                        return
                    sparse(nm / pkg / sub / f"{rng.choice(WORDS)}.{rng.choice(['js', 'd.ts', 'map', 'cjs'])}",
                           rng.randint(100, 30000), old())
            sparse(nm / pkg / "package.json", 900, old()); b.take()
    else:
        tgt = p / ("target" if lang == "rs" else "build")
        for i in range(rng.randint(200, 700)):
            if not b.take():
                return
            sparse(tgt / f"obj{i // 100}" / f"{rng.choice(WORDS)}-{i:04x}.o",
                   rng.randint(1000, 90000), old())
            if i % 100 == 0:
                dirs.append(tgt / f"obj{i // 100}")


def filler(home: Path, total: int):
    b = Budget(total)
    dirs = []
    for name in PROJECTS:
        gen_project(home / "Projects", name, b, dirs)
        dirs.append(home / "Projects" / name)
    years = range(2021, 2027)
    for y in years:
        for m in range(1, 13):
            for i in range(rng.randint(8, 30)):
                if not b.take():
                    break
                sparse(home / "Pictures" / "Camera" / str(y) /
                       f"IMG_{y}{m:02d}{rng.randint(1, 28):02d}_{rng.randint(0, 999999):06d}.jpg",
                       rng.randint(1_500_000, 6_000_000), old())
        dirs.append(home / "Pictures" / "Camera" / str(y))
    kinds = [("Documents/archive", ["pdf", "docx", "odt", "txt", "xlsx"]),
             ("Music", ["flac", "mp3", "ogg"]), ("Videos/clips", ["mp4", "mkv", "webm"])]
    while b.left > 0:
        base, exts = rng.choice(kinds)
        d = home / base / f"{rng.choice(WORDS)}-{rng.randint(1, 40)}"
        f = d / f"{rng.choice(WORDS)}-{rng.choice(WORDS)}-{rng.randint(1, 999)}.{rng.choice(exts)}"
        if f.exists():
            continue
        if not d.exists():
            dirs.append(d); b.take()
        b.take()
        sparse(f, rng.randint(20_000, 80_000_000), old())
    return dirs


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("home", nargs="?", type=Path, default=default_home())
    ap.add_argument("--wallpapers", type=Path, default=Path.home() / "Pictures" / "Wallpapers")
    ap.add_argument("--entries", type=int, default=24900)
    a = ap.parse_args()
    home = a.home.resolve()

    if home == Path.home().resolve():
        sys.exit("refusing to use your real home")
    if home.exists() and any(home.iterdir()) and not (home / ".dragshelf-demo").exists():
        sys.exit(f"{home} is not empty and is not a demo home; pick another path")
    if not BIN.exists():
        sys.exit(f"build DragShelf first: {BIN} is missing")

    # Wipe the previous demo so mtimes are fresh for this recording.
    for child in home.iterdir() if home.exists() else []:
        if child.is_dir() and not child.is_symlink():
            shutil.rmtree(child)
        else:
            child.unlink()
    home.mkdir(parents=True, exist_ok=True)
    (home / ".dragshelf-demo").write_text("marker: created by demo/setup.py\n")

    cfg = home / ".config" / "dragshelf"
    cfg.mkdir(parents=True)
    (cfg / "config.json").write_text(
        '{\n  "auto_update": false,\n  "transparency": { "enabled": true, "base": 0.9 },\n'
        '  "theme": "auto",\n  "prefix": ":",\n  "files": "f",\n  "folder": "/",\n'
        '  "images": "i",\n  "videos": "v",\n  "documents": "d"\n}\n')
    (cfg / "excluded_dirs.txt").write_text("# dragshelf demo: nothing excluded\n")

    print(f"demo home: {home}")
    showcase(home, a.wallpapers)
    filler(home, a.entries)
    # Folders keep their creation time otherwise and would outrank everything.
    for root, subdirs, _ in os.walk(home, topdown=False):
        for d in subdirs:
            touch(Path(root) / d, old())
    for top in ["Projects", "Documents", "Pictures", "Videos", "Music", "Downloads"]:
        if (home / top).is_dir():
            touch(home / top, rng.uniform(30 * DAY, 400 * DAY))

    env = dict(os.environ, DRAGSHELF_HOME=str(home))
    r = subprocess.run([str(BIN), "--rebuild-index"], env=env)
    idx = home / ".cache" / "dragshelf" / "index"
    n = sum(1 for _ in open(idx)) if idx.exists() else 0
    print(f"rebuild-index exit {r.returncode}, {n} entries indexed")


if __name__ == "__main__":
    main()
