#!/usr/bin/env python3
"""Live ESP32 recovery proof. Run on the Snapserver host; faults affect one client."""

import argparse
import json
import signal
import subprocess
import time
import urllib.request
import uuid


def run(*args, check=True):
    return subprocess.run(args, check=check, capture_output=True, text=True, timeout=8)


def health(address):
    with urllib.request.urlopen(f"http://{address}:8000/health", timeout=3) as response:
        return json.load(response)


def connections(address):
    output = run(
        "ss", "-tnH", "state", "established", "dst", address, "sport", "=", ":1704"
    ).stdout
    return len(output.splitlines())


def wait_for_audio(address, baseline_uptime, anchor=0, timeout=90):
    start = time.monotonic()
    deadline = start + timeout
    consecutive = 0
    while time.monotonic() < deadline:
        try:
            data = health(address)
            if data["uptime_ms"] < baseline_uptime:
                raise AssertionError("ESP32 rebooted instead of reconnecting")
            healthy = (
                data["connected"]
                and 0 <= data["output_age_ms"] < 2000
                and data["output_bytes"] > anchor
                and connections(address) == 1
            )
            consecutive = consecutive + 1 if healthy else 0
            if consecutive >= 3:
                return data, round(time.monotonic() - start, 2)
        except OSError:
            consecutive = 0
        time.sleep(1)
    raise AssertionError("Audio output did not recover with one TCP connection")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "case", choices=["reset", "blackout6", "blackout30", "restart", "idle"]
    )
    parser.add_argument("--client", default="192.168.3.10")
    parser.add_argument("--server", default="192.168.3.5")
    args = parser.parse_args()

    def interrupt(*_):
        raise KeyboardInterrupt()

    signal.signal(signal.SIGTERM, interrupt)
    baseline, _ = wait_for_audio(args.client, 0)
    if args.case == "idle":
        # A transient proof tone, if used, is deliberately removed after this case.
        run("systemctl", "stop", "snapcast-proof-tone.service", check=False)
        run("systemctl", "stop", "librespot@casa.service")
        try:
            time.sleep(8)  # allow the existing audio buffer to drain
            initial = health(args.client)
            time.sleep(45)
            final = health(args.client)
            assert final["uptime_ms"] > initial["uptime_ms"]
            assert final["recoveries"] == initial["recoveries"], (
                "Idle triggered recovery"
            )
            print(
                json.dumps(
                    {
                        "case": "idle",
                        "result": "PASS",
                        "duration_s": 53,
                        "recoveries": final["recoveries"],
                    }
                ),
                flush=True,
            )
        finally:
            run("systemctl", "start", "librespot@casa.service")
        return
    if args.case == "restart":
        run("systemctl", "start", "librespot@casa.service")
        before = run(
            "systemctl", "show", "librespot@casa", "-p", "MainPID", "--value"
        ).stdout.strip()
        run("systemctl", "restart", "snapserver.service")
        after = run(
            "systemctl", "show", "librespot@casa", "-p", "MainPID", "--value"
        ).stdout.strip()
        assert int(after) > 0 and after != before, (
            "FIFO writer was not restarted with Snapserver"
        )
    elif args.case == "reset":
        run(
            "ss",
            "-K",
            "state",
            "established",
            "dst",
            args.client,
            "sport",
            "=",
            ":1704",
        )
    else:
        seconds = 6 if args.case == "blackout6" else 30
        name = "snapcast-proof-cleanup-" + uuid.uuid4().hex[:8]
        rule = [
            "-p",
            "tcp",
            "-s",
            args.server,
            "-d",
            args.client,
            "--sport",
            "1704",
            "-m",
            "comment",
            "--comment",
            "snapcast-recovery-proof",
            "-j",
            "DROP",
        ]
        # A separate OS timer removes the rule even if this proof process is killed.
        run(
            "systemd-run",
            "--quiet",
            "--collect",
            "--unit=" + name,
            "--on-active=45s",
            "/usr/sbin/iptables",
            "-D",
            "OUTPUT",
            *rule,
        )
        try:
            run("iptables", "-I", "OUTPUT", "1", *rule)
            time.sleep(seconds)
        finally:
            run("iptables", "-D", "OUTPUT", *rule, check=False)
            run("systemctl", "stop", name + ".timer", check=False)
    try:
        anchor = health(args.client)["output_bytes"]
    except OSError:
        anchor = baseline["output_bytes"]
    final, elapsed = wait_for_audio(args.client, baseline["uptime_ms"], anchor)
    print(
        json.dumps(
            {
                "case": args.case,
                "result": "PASS",
                "recovery_s": elapsed,
                "uptime_ms": final["uptime_ms"],
                "output_bytes": final["output_bytes"],
                "recoveries": final["recoveries"],
                "resyncs": final["resyncs"],
                "recovery_boots": final["recovery_boots"],
            }
        ),
        flush=True,
    )


if __name__ == "__main__":
    main()
