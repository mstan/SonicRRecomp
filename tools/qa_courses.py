"""Run distinct Saturn Sonic R course and mode cases in a new isolated folder."""

import argparse
import json
import re
import shutil
import subprocess
from pathlib import Path


COURSES = ("resort-island", "radical-city", "regal-ruin", "reactive-factory", "radiant-emerald")
ROSTER = ("sonic", "tails", "knuckles", "amy", "eggman", "metal-sonic", "tails-doll", "metal-knuckles", "eggrobo")
SETUP = ((759, 9, 0x1000), (781, 9, 0x0400), (945, 9, 0x4000), (967, 8, 0x0400))


def menu_pulses(course, mode, cold_battery, character):
    presses = list(SETUP if cold_battery else ())
    presses.extend(((2450, 12, 0x0800), (2650, 12, 0x0400)))
    if mode != "grand-prix":
        presses.append((2850, 12, 0x8000))
    if mode.startswith("versus-"):
        presses.append((2900, 12, 0x8000))
    presses.append((2950, 12, 0x0400))
    if mode.startswith("time-"):
        options = ("time-normal", "time-reverse", "time-balloon", "time-tag")
        presses.extend((3020 + 45 * i, 12, 0x8000) for i in range(options.index(mode)))
    if mode == "versus-balloon":
        presses.append((3120, 12, 0x8000))
    select_character = character != "sonic"
    if select_character and character != "super-sonic":
        presses.extend((3200 + 45 * i, 12, 0x8000) for i in range(ROSTER.index(character)))
    presses.append((3650 if select_character else 3200, 12, 0x0400))
    if mode.startswith(("time-", "versus-")):
        presses.append((3335, 12, 0x0400))
    selection = 3850 if select_character else 3450
    presses.extend((selection + 45 * i, 12, 0x8000) for i in range(course))
    presses.extend(((4100 if select_character else 3700, 12, 0x0400),
                    (5100 if select_character else 4600, 250, 0x0100),
                    (5400 if select_character else 4900, 36, 0x4100)))
    return presses


def run_case(args, course, battery):
    folder = args.output / f"{COURSES[course]}-{args.mode}"
    folder.mkdir()
    frames = folder / "frames"
    frames.mkdir()
    cold_battery = not battery.exists()
    command = [
        str(args.runner), str(args.bios), "--frames", str(args.frames), "--disc", str(args.disc),
        "--battery", str(battery), "--capture-every", "120", str(frames),
        "--frame", str(folder / "final.ppm"), "--trace-cd", "--audio", str(folder / "audio.wav"),
        "--dump-low-ram", str(folder / "low.bin"), "--dump-high-ram", str(folder / "high.bin"),
        "--dump-sound-ram", str(folder / "sound.bin"), "--dump-scu-dsp", str(folder / "scu.dsp"),
    ]
    if args.assisted:
        command.append("--qa-assisted-tag" if args.mode == "time-tag" else "--qa-assisted-finish")
    if args.rival:
        command.append("--qa-assisted-rival")
    if args.ending:
        command.append("--qa-assisted-ending")
    if args.character == "super-sonic":
        command.append("--qa-assisted-super-sonic")
    if args.record_misses:
        command.extend(("--record-sh2-misses", str(folder / "sh2-misses.csv")))
    if args.fit_size:
        command.extend(("--fit-size", *args.fit_size))
    for start, duration, bits in menu_pulses(course, args.mode, cold_battery, args.character):
        command.extend(("--pad", f"{start}:{duration}:{bits:04x}"))
    if args.mode.startswith("versus-"):
        command.extend(("--pad2", "3260:12:8000", "--pad2", "3345:12:0400", "--pad2", "4630:180:8100"))
    (folder / "args.json").write_text(json.dumps(command, indent=2), encoding="utf-8")
    with (folder / "run.txt").open("wb") as log:
        result = subprocess.run(command, stdout=log, stderr=subprocess.STDOUT, check=False)
    output = (folder / "run.txt").read_text(encoding="utf-8", errors="replace")
    counters = re.findall(r"\binterpreted=(\d+)", output)
    outcome = {
        "course_requested": COURSES[course],
        "mode_requested": args.mode,
        "character_requested": args.character,
        "exit_code": result.returncode,
        "last_frame": re.findall(r"^frames=(\d+)", output, re.M),
        "capture_failures": re.findall(r"\bfailed_captures=(\d+)", output),
        "interpreted": [int(n) for n in counters],
        "guest_finish": re.findall(r"^QA guest (?:rival )?finish .*$", output, re.M),
    }
    print(json.dumps(outcome), flush=True)
    return outcome


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("runner", type=Path)
    parser.add_argument("bios", type=Path)
    parser.add_argument("disc", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--mode", choices=("grand-prix", "time-normal", "time-reverse", "time-balloon", "time-tag",
                                           "versus-normal", "versus-balloon"),
                        default="grand-prix")
    parser.add_argument("--course", action="append", choices=COURSES)
    parser.add_argument("--frames", type=int, default=9600)
    parser.add_argument("--seed", type=Path, help="Copy known test progress to the new folder")
    parser.add_argument("--character", choices=(*ROSTER, "super-sonic"), default="sonic",
                        help="Choose a racer in the Grand Prix character menu")
    parser.add_argument("--fit-size", nargs=2, metavar=("WIDTH", "HEIGHT"))
    assistance = parser.add_mutually_exclusive_group()
    assistance.add_argument("--assisted", action="store_true", help="Use the separate assisted QA runner")
    assistance.add_argument("--rival", action="store_true", help="Seed the qualifying tokens and shorten the rival race")
    assistance.add_argument("--ending", action="store_true", help="Finish Radiant Emerald and exit its results screen")
    parser.add_argument("--record-misses", action="store_true", help="Use the separate SH-2 diagnostic build")
    parser.add_argument("--carry-progress", action="store_true", help="Carry only this audit's battery between cases")
    args = parser.parse_args()
    if args.frames <= 0 or (args.assisted and args.mode not in ("grand-prix", "time-tag")):
        parser.error("frames must be positive, and assisted QA requires Grand Prix or Time Attack Tag")
    if args.rival and args.mode != "grand-prix":
        parser.error("the rival scenario runs separately from a Grand Prix start")
    if args.ending and (args.mode != "grand-prix" or args.course != ["radiant-emerald"] or not args.seed):
        parser.error("the ending scenario requires Radiant Emerald and an isolated unlock seed")
    if args.character != "sonic" and args.mode != "grand-prix":
        parser.error("the character shortcut requires the Grand Prix character menu")
    if args.character not in ROSTER[:5] and not args.seed:
        parser.error("a secret racer requires an isolated unlock seed")
    if args.character == "super-sonic" and (args.assisted or args.rival or args.ending):
        parser.error("run the Super Sonic character assist as a separate case")
    args.output = args.output.resolve()
    args.output.mkdir()
    summary = args.output / "summary.ndjson"
    failed = False
    for name in dict.fromkeys(args.course or COURSES):
        course = COURSES.index(name)
        battery = args.output / ("qa.battery" if args.carry_progress else f"{name}.battery")
        if args.seed and not battery.exists():
            shutil.copyfile(args.seed, battery)
        outcome = run_case(args, course, battery)
        with summary.open("a", encoding="utf-8") as stream:
            stream.write(json.dumps(outcome) + "\n")
        failed |= bool(outcome["exit_code"] or any(outcome["interpreted"]) or outcome["capture_failures"] != ["0"])
    return int(failed)


if __name__ == "__main__":
    raise SystemExit(main())
