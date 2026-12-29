#!/usr/bin/env python3
#
#  Created by niihuel on 2026/12/28.
#  Copyright (c) 2026 niihuel. All rights reserved.
#
"""Compares the gallery without and with Android's performance hints on a connected phone, in about a minute.

    script/android/performance_hints.py [serial]

Install the gallery first (KitGallery/Android/README.md, a release build) and leave the phone unlocked, cool, and off
its power saving mode. The battery's current only says something without a cable: `adb tcpip 5555`, `adb connect`.
"""

import re
import statistics
import subprocess
import sys

PACKAGE = "io.github.niiihuel.kitgallery"
ROUNDS = 3  # Of each, in turns, so that a phone that warms up does so for both.
SECONDS = 5
ADB = ["adb"] + (["-s", sys.argv[1]] if len(sys.argv) > 1 else [])

# On the phone. Flicks the list with pauses, after which the clocks have fallen, while it reads the rest.
SCENE = r"""
am force-stop PACKAGE
setprop debug.morphglass.performance_hints HINTS
setprop debug.morphglass.frame_log 1
am start -W -n PACKAGE/.MainActivity >/dev/null
sleep 2
logcat -c
set -- $(wm size | tail -1 | tr -cs 0-9 ' ')
x=$(($1 / 2)); top=$(($2 / 4)); bottom=$(($2 * 3 / 4))
(while :; do
    input swipe $x $bottom $x $top 150; sleep 0.5
    input swipe $x $top $x $bottom 150; sleep 0.5
done) &
flicks=$!
(while :; do
    for policy in /sys/devices/system/cpu/cpufreq/policy*; do
        read clock 2>/dev/null <$policy/scaling_cur_freq && echo "CLOCK ${policy##*policy} $clock"
    done
    sleep 0.05
done) 2>/dev/null &
clocks=$!
layer=$(dumpsys SurfaceFlinger --list | grep 'SurfaceView.*PACKAGE.*BLAST' | tail -1)
layer=${layer#RequestedLayerState\{}; layer=${layer%% parentId*}
for i in $(seq $((SECONDS * 2))); do
    sleep 0.45
    echo LATENCY; dumpsys SurfaceFlinger --latency "$layer"
    echo "CURRENT $(cmd battery get current_now 2>/dev/null)"
done
kill $flicks $clocks
echo "PID $(pidof PACKAGE)"; dumpsys performance_hint
logcat -d -s LIGHTMORPH_ANDROID_FRAME
"""


def shell(script):
    return subprocess.run(ADB + ["shell", script], text=True, errors="replace", capture_output=True).stdout


class Round:
    def __init__(self, text):
        self.periods, shown = [], set()
        self.clocks, self.currents = {}, []
        self.layout, self.drawing, self.card = [], [], []
        self.sessions, process = 0, None
        for line in text.splitlines():
            words = line.split()
            if len(words) == 3 and all(word.isdigit() for word in words):
                # Not yet shown: the largest number there is.
                if 0 < int(words[1]) < 1 << 62:
                    shown.add(int(words[1]))
            elif len(words) == 1 and words[0].isdigit():
                self.periods.append(int(words[0]))
            elif words[:1] == ["CLOCK"] and int(words[2]) > 0:
                self.clocks.setdefault(int(words[1]), []).append(int(words[2]) / 1000)
            elif words[:1] == ["CURRENT"] and re.fullmatch(r"-?\d+", words[-1]):
                self.currents.append(int(words[-1]) / 1000)
            elif words[:1] == ["PID"]:
                process = words[1:]
            elif words[:1] == ["SessionPID:"]:
                self.sessions += words[1:] == process
            else:
                values = {name: float(value) for name, value in re.findall(r"(\w+)=(-?[\d.]+)", line)}
                if "tick" in values:
                    self.layout.append(values["tick"])
                elif "gpu" in values:
                    if values["avail"]:
                        self.card.append(values["gpu"])
                elif "acq" in values:
                    # Without the wait for an image of the window.
                    self.drawing.append(sum(values[part] for part in ("ana", "res", "atl", "cmp", "fin", "sub", "pres")))
        times = sorted(shown)
        self.gaps = [after - before for before, after in zip(times, times[1:])]


def percentiles(values):
    if len(values) < 20:
        return "not known"
    cuts = statistics.quantiles(values, n=100)
    return f"{cuts[49]:.1f} / {cuts[94]:.1f} / {cuts[98]:.1f}"


def summary(rounds):
    every = lambda name: [value for round in rounds for value in getattr(round, name)]
    periods = [period for period in every("periods") if period > 0]
    rows = {}
    if periods and every("gaps"):
        # The refreshes each picture stayed for. The longer gaps are the pauses.
        stays = [round(gap / min(periods)) for gap in every("gaps")]
        stays = [stay for stay in stays if stay <= 8]
        twice = sum(stay > 1 for stay in stays)
        rows["frames shown"] = str(len(stays))
        rows["shown twice or longer"] = f"{twice} ({100 * twice / max(len(stays), 1):.1f} %)"
    rows["layout, ms p50 / p95 / p99"] = percentiles(every("layout"))
    rows["drawing, ms p50 / p95 / p99"] = percentiles(every("drawing"))
    rows["graphics card, ms p50 / p95 / p99"] = percentiles(every("card"))
    policies = sorted({policy for round in rounds for policy in round.clocks})
    if not policies:
        rows["processor, MHz mean"] = "not known"
    for policy in policies:
        clocks = [clock for round in rounds for clock in round.clocks.get(policy, [])]
        rows[f"processor {policy} and up, MHz mean"] = f"{statistics.mean(clocks):.0f}"
    currents = every("currents")
    rows["battery, mA mean"] = f"{statistics.mean(currents):.0f}" if currents else "not known"
    return rows


def main():
    if not shell(f"pm path {PACKAGE}").strip():
        sys.exit("The gallery is not installed on the phone, or no phone is connected.")
    rounds = {"0": [], "1": []}
    try:
        for index in range(2 * ROUNDS):
            # 0 1 1 0 0 1
            hints = "01"[(index + 1) // 2 % 2]
            scene = SCENE.replace("PACKAGE", PACKAGE).replace("HINTS", hints).replace("SECONDS", str(SECONDS))
            rounds[hints].append(Round(shell(scene)))
            print(f"round {index + 1} of {2 * ROUNDS}", file=sys.stderr)
    finally:
        shell(
            f"am force-stop {PACKAGE}; setprop debug.morphglass.performance_hints ''; "
            "setprop debug.morphglass.frame_log ''"
        )
    before, after = summary(rounds["0"]), summary(rounds["1"])
    print(shell("getprop ro.product.model; getprop ro.build.version.release").strip().replace("\n", ", Android "))
    print(f"{'':36}{'without hints':>24}{'with hints':>24}")
    for name in before | after:
        print(f"{name:36}{before.get(name, 'not known'):>24}{after.get(name, 'not known'):>24}")
    sessions = [min(round.sessions for round in rounds[hints]) for hints in "01"]
    if sessions[1] <= sessions[0]:
        print("\nNo session of the gallery was seen (`dumpsys performance_hint`): the phone may have no support.")


if __name__ == "__main__":
    main()
