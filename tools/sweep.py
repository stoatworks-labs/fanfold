#!/usr/bin/env python3
"""Move every parameter of both plugins and fail if any made no difference.

**This is the only thing in the repo that catches a dead control**, and it is
not a theoretical risk. A GLSL uniform whose name does not match the C++ is
silently ignored -- `glGetUniformLocation` returns -1 and `glUniform` on -1 is
a documented no-op -- so a slider can be stone dead while everything compiles,
links, loads and renders. The measurement checks will not catch it: they only
exercise the settings they set themselves.

Both registrations are swept: SW Fanfold on its own defaults, SW Fanfold Over
on the harness's portrait (a lit head and shoulders against a graded wall --
structure at three scales, not a flat frame, which would leave the Over's
luma-driven controls nothing to act on).

## The context table

Most controls belong to one layout or one profile and do nothing elsewhere,
by design: Arms is Spiral's, Bevel is Terrace's. The table says what has to
be true for each to be able to act. It was checked by emptying it once
(`--no-context`): the controls that then go dead are exactly the ones the
table names, and AGENTS.md lists them.

Usage::

    tools/sweep.py [--build BUILD_DIR] [--verbose] [--no-context]
"""

import argparse
import pathlib
import re
import subprocess
import sys
import tempfile
import zlib

REPO = pathlib.Path(__file__).resolve().parent.parent

MOTION = ["--frames", "30"]

# What else has to be true for a parameter to be able to do anything: --set
# lines, then raw harness arguments. Shared by both plugins, except where the
# Over's own defaults differ (Lines, Warp 0), which OVER_CONTEXT adds to.
CONTEXT = {
    "Bands":       (["Layout=Lines"], []),              # Blades counts blades, not bands
    "Arms":        (["Layout=Spiral"], []),
    "Sides":       (["Layout=Polygon"], []),
    "Amplitude":   (["Layout=Waves"], []),
    "Wavelength":  (["Layout=Waves"], []),
    "Bend":        (["Profile=Curl"], []),
    "Bevel":       (["Profile=Terrace"], []),
    "Shadow":          (["Palette=Custom"], []),
    "Shadow_Green":    (["Palette=Custom"], []),
    "Shadow_Blue":     (["Palette=Custom"], []),
    "Paper":           (["Palette=Custom"], []),
    "Paper_Green":     (["Palette=Custom"], []),
    "Paper_Blue":      (["Palette=Custom"], []),
    "Highlight":       (["Palette=Custom"], []),
    "Highlight_Green": (["Palette=Custom"], []),
    "Highlight_Blue":  (["Palette=Custom"], []),
    "Alt Paper":       (["Palette=Custom", "Alternate=1"], []),
    "Alt Paper_Green": (["Palette=Custom", "Alternate=1"], []),
    "Alt Paper_Blue":  (["Palette=Custom", "Alternate=1"], []),
    # Flow, Spin, Orbit, Drift and Sync need no context: three frames at
    # 60 fps already move the picture, and the source's Warp is on.
}

OVER_CONTEXT = {
    # The Over is Lines at Layout Mix 0.3: the other layouts' own controls
    # need their layout, and Lines ignores Centre Y.
    "Blades":      (["Layout Mix=1", "Layout=Blades"], []),
    "Curve":       (["Layout Mix=1", "Layout=Blades"], []),
    "Arms":        (["Layout Mix=1", "Layout=Spiral"], []),
    "Sides":       (["Layout Mix=1", "Layout=Polygon"], []),
    "Amplitude":   (["Layout Mix=1", "Layout=Waves"], []),
    "Wavelength":  (["Layout Mix=1", "Layout=Waves"], []),
    "Centre Y":    (["Layout Mix=1", "Layout=Rings"], []),
    # The Over's Warp is 0.
    "Warp Scale":  (["Warp=0.5"], []),
    "Drift":       (["Warp=0.5"], MOTION),
    # Hold smooths the clip over time: a still clip leaves it nothing to do.
    "Hold":        ([], ["--moving", "--frames", "20"]),
}

# The values every non-option parameter is swept across. The awkward numbers
# are load-bearing: a parameter the picture is periodic in (an angle) can
# land 0, 0.5 and 1 on identical frames and report a working slider as dead.
SWEEP_VALUES = [0.0, 0.137, 0.611, 1.0]
# Integer parameters take their raw value.
INTEGER_VALUES = {"Blades": [1, 5, 17], "Arms": [1, 4, 9], "Sides": [3, 5, 11]}

# Option parameters are swept across their elements; --list names them.
SKIP_KINDS = {"event", "text"}


def read_png(path):
    """Decode our own writer's PNG to raw bytes: 8-bit RGBA, filter 0."""
    data = path.read_bytes()
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        raise ValueError("not a PNG")
    pos, idat = 8, b""
    while pos < len(data):
        length = int.from_bytes(data[pos:pos + 4], "big")
        if data[pos + 4:pos + 8] == b"IDAT":
            idat += data[pos + 8:pos + 8 + length]
        pos += 12 + length
    return zlib.decompress(idat)


def render(harness, out, over, settings, raw, verbose):
    args = [str(harness), "--out", str(out), "--size", "480x270"]
    if over:
        args.append("--over")
    args += raw
    for setting in settings:
        args += ["--set", setting]
    if verbose:
        print("   ", " ".join(args))
    result = subprocess.run(args, capture_output=True, text=True)
    if result.returncode != 0:
        raise RuntimeError(f"fftest failed: {result.stderr.strip()}")
    return read_png(out)


LIST_LINE = re.compile(r"^(\d+)\s+(.{16})\s+(\S+)\s+(\S+)(?:\s+.*?)?(?:\s+\((.*)\))?$")


def parameters(harness, over):
    """(name, kind, option count) for every parameter, in host order, up to
    the About block (a text line and link buttons that never touch a pixel)."""
    args = [str(harness), "--list"] + (["--over"] if over else [])
    result = subprocess.run(args, capture_output=True, text=True)
    if result.returncode != 0:
        raise RuntimeError(f"fftest --list failed: {result.stderr.strip()}")
    found = []
    for line in result.stdout.splitlines()[1:]:
        m = LIST_LINE.match(line)
        if not m:
            raise RuntimeError(f"cannot read --list line: {line!r}")
        name, kind = m.group(2).strip(), m.group(3)
        if name == "About":
            break
        options = len(m.group(5).split(", ")) if m.group(5) else 0
        found.append((name, kind, options))
    return found


def sweep(harness, over, use_context, verbose, tmp):
    label = "SW Fanfold Over" if over else "SW Fanfold"
    dead, checked = [], 0
    for name, kind, options in parameters(harness, over):
        if kind in SKIP_KINDS:
            continue
        settings, raw = [], []
        if use_context:
            table = dict(CONTEXT)
            if over:
                table.update(OVER_CONTEXT)
            settings, raw = table.get(name, ([], []))
        if kind == "option":
            values = list(range(options))
        elif kind == "integer":
            values = INTEGER_VALUES[name]
        else:
            values = SWEEP_VALUES
        frames = [render(harness, tmp / "sweep.png", over, settings + [f"{name}={v}"], raw, verbose)
                  for v in values]
        checked += 1
        if all(f == frames[0] for f in frames[1:]):
            dead.append(f"{name} ({kind})")
            print(f"  DEAD {label}: {name}")
        elif verbose:
            print(f"  ok   {label}: {name}")
    return checked, dead


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--build", default="build")
    parser.add_argument("--verbose", action="store_true")
    parser.add_argument("--no-context", action="store_true",
                        help="sweep with the context table emptied, to check the table")
    args = parser.parse_args()

    harness = pathlib.Path(args.build)
    harness = (harness if harness.is_absolute() else REPO / harness) / "fftest"
    if not harness.exists():
        print(f"no fftest at {harness} -- build first", file=sys.stderr)
        return 2

    failed = False
    with tempfile.TemporaryDirectory() as tmp:
        tmp = pathlib.Path(tmp)
        for over in (False, True):
            label = "SW Fanfold Over" if over else "SW Fanfold"
            checked, dead = sweep(harness, over, not args.no_context, args.verbose, tmp)
            if dead:
                failed = True
                print(f"sweep {label}: {checked} parameters, {len(dead)} made no difference:")
                for entry in dead:
                    print(f"  - {entry}")
            else:
                print(f"sweep {label}: {checked} parameters, all live")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
