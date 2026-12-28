#!/usr/bin/env python3
"""Run one of the RX3 builds and measure how the Pi copes.

Usage: python3 rx3-speedtest.py bitedj
       python3 rx3-speedtest.py mixxx
Use the program normally, then quit it. A summary is printed and saved in ~/rx3-results.
"""
import csv
import datetime
import os
import subprocess
import sys
import time

STEP = 5  # seconds between samples


def read(path, default=""):
    try:
        with open(path) as f:
            return f.read()
    except OSError:
        return default


def meminfo():
    rows = (line.split(":") for line in read("/proc/meminfo").splitlines())
    return {k: int(v.split()[0]) // 1024 for k, v in rows}


def find_program(directory):
    for pid in filter(str.isdigit, os.listdir("/proc")):
        try:
            if os.readlink(f"/proc/{pid}/exe") == f"{directory}/bin/mixxx":
                return pid
        except OSError:
            pass
    return None


def cpu_seconds(pid):
    stat = read(f"/proc/{pid}/stat")
    if not stat:
        return None
    fields = stat.rsplit(")", 1)[1].split()
    return (int(fields[11]) + int(fields[12])) / os.sysconf("SC_CLK_TCK")


def rss_mb(pid):
    for line in read(f"/proc/{pid}/status").splitlines():
        if line.startswith("VmRSS"):
            return int(line.split()[1]) // 1024
    return 0


def throttled():
    try:
        out = subprocess.run(["vcgencmd", "get_throttled"], capture_output=True, text=True)
        return out.stdout.strip().split("=")[-1] or "unknown"
    except OSError:
        return "unknown"


def summarise(perf_path, samples, name):
    lines = [f"RX3 speed test: {name}", f"Pi: {read('/proc/device-tree/model').strip(chr(0)) or 'unknown'}"]
    rows = []
    if os.path.exists(perf_path):
        with open(perf_path) as f:
            rows = list(csv.DictReader(f))
    playing_seconds = dropouts = 0
    fps, fps_min, load = [], [], []
    for before, now in zip(rows, rows[1:]):
        if float(now["playing1"]) or float(now["playing2"]):
            playing_seconds += STEP
            dropouts += max(0, float(now["audio_dropouts_total"]) - float(before["audio_dropouts_total"]))
            load.append(float(now["audio_load"]))
            if float(now["fps_avg"]) > 0:
                fps.append(float(now["fps_avg"]))
                fps_min.append(float(now["fps_min"]))
    lines.append(f"Time with music playing: {playing_seconds} seconds")
    if playing_seconds:
        lines.append(f"Sound dropouts while playing: {dropouts:.0f}")
        lines.append(f"Highest sound engine load: {max(load) * 100:.0f}% (over about 80% is risky)")
    if fps:
        lines.append(f"Waveform frames per second: average {sum(fps) / len(fps):.0f}, lowest {min(fps_min):.0f} (target 60 in bitedj, 30 in mixxx)")
    if samples:
        cpu = [s["cpu"] for s in samples]
        lines.append(f"Processor: average {sum(cpu) / len(cpu):.0f}%, highest {max(cpu):.0f}% (100% = one core, 400% = all four)")
        lines.append(f"Program memory: highest {max(s['rss'] for s in samples)} MB")
        lines.append(f"Free memory on the Pi: lowest {min(s['free'] for s in samples)} MB")
        lines.append(f"Swap used: highest {max(s['swap'] for s in samples)} MB")
        lines.append(f"Temperature: highest {max(s['temp'] for s in samples):.0f} C")
    lines.append(f"Power or heat warnings: {throttled()} (0x0 = none)")
    return "\n".join(lines) + "\n"


def main():
    builds = {"bitedj": "/opt/rx3-v1", "mixxx": "/opt/rx3-v2"}
    if len(sys.argv) != 2 or sys.argv[1] not in builds:
        sys.exit(__doc__)
    name = sys.argv[1]
    if find_program(builds[name]):
        sys.exit("That version is already running. Quit it first.")
    out = os.path.expanduser("~/rx3-results")
    os.makedirs(out, exist_ok=True)
    base = f"{out}/{name}-{datetime.datetime.now():%Y%m%d-%H%M%S}"
    env = dict(os.environ, RX3_PERFLOG=base + "-app.csv")
    samples, pid, last = [], None, None
    with open(base + "-log.txt", "w") as log:
        program = subprocess.Popen([f"rx3-{name}"], env=env, stdout=log, stderr=log)
        while program.poll() is None:
            time.sleep(STEP)
            pid = pid or find_program(builds[name])
            now = (time.monotonic(), cpu_seconds(pid) if pid else None)
            if now[1] is None:
                continue
            if last:
                mem = meminfo()
                samples.append({
                    "cpu": 100 * (now[1] - last[1]) / (now[0] - last[0]),
                    "rss": rss_mb(pid),
                    "free": mem.get("MemAvailable", 0),
                    "swap": mem.get("SwapTotal", 0) - mem.get("SwapFree", 0),
                    "temp": int(read("/sys/class/thermal/thermal_zone0/temp", "0") or 0) / 1000,
                })
            last = now
    with open(base + "-pi.csv", "w", newline="") as f:
        writer = csv.DictWriter(f, ["cpu", "rss", "free", "swap", "temp"])
        writer.writeheader()
        writer.writerows(samples)
    text = summarise(base + "-app.csv", samples, name)
    with open(base + "-summary.txt", "w") as f:
        f.write(text)
    print("\n" + text + f"\nSaved in {base}-summary.txt")
    if program.returncode:
        print(f"The program ended with error {program.returncode}. See {base}-log.txt")


if __name__ == "__main__":
    main()
