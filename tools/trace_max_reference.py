#!/usr/bin/env python3
"""Capture original MAX with an unmodified, pinned PPSSPP debugger oracle."""
import argparse
import asyncio
import base64
import json
from pathlib import Path
import re
import subprocess
import sys
import time

import websockets

ROOT = Path(__file__).resolve().parents[1]


async def trace(args, process, port):
    out = args.output
    out.mkdir(parents=True, exist_ok=True)
    observations = {"emulator_pid": process.pid, "input": str(args.iso),
                    "cpu": "interpreter", "graphics": "software", "captures": [],
                    "events": []}
    ticket = 0
    async with websockets.connect(f"ws://127.0.0.1:{port}/debugger",
            subprotocols=["debugger.ppsspp.org"], max_size=64 * 1024 * 1024,
            open_timeout=15) as ws:
        async def recv():
            message = json.loads(await asyncio.wait_for(ws.recv(), 120))
            if message.get("event") in {"cpu.breakpoint.hit", "log"}:
                observations["events"].append(message)
            return message

        async def request(event, **fields):
            nonlocal ticket
            ticket += 1
            await ws.send(json.dumps({"event": event, "ticket": ticket, **fields}))
            while True:
                response = await recv()
                if response.get("ticket") == ticket:
                    if response["event"] == "error":
                        raise RuntimeError(response)
                    return response

        version = await request("version", name="Alpha native comparison", version="1")
        if version.get("pid") != process.pid:
            raise RuntimeError("Debugger connected to a different process")
        observations["version"] = version
        await request("broadcast.config.set", disallowed={"logger": True})
        for address in (0x089EA550, 0x089EA5D0):
            await request("cpu.breakpoint.add", address=address, enabled=False, log=True,
                          logFormat="MAX GE callback pc={pc} a0={a0} a1={a1} a2={a2}")
        if args.trace_inputs:
            await request("cpu.breakpoint.add", address=0x088051F0, enabled=False,
                          log=True, condition="a3 != 0",
                          logFormat="MAX input buttons={a3}")

        plan = [(seconds, "capture", "") for seconds in args.seconds]
        for spec in args.press:
            when, button = spec.split(":", 1)
            plan.extend([(float(when), "press", button), (float(when) + 0.1, "release", button)])
        for seconds, operation, button in sorted(plan):
            await request("cpu.runUntilTime", us=round(seconds * 1_000_000))
            while True:
                message = await recv()
                if message.get("event") == "cpu.stepping":
                    break
            if operation != "capture":
                await request("input.buttons.send", buttons={button: operation == "press"})
                continue
            status = await request("cpu.status")
            screenshot = await request("gpu.buffer.screenshot", type="uri", alpha=False)
            path = out / f"MAX_PPSSPP_{round(seconds * 1000):06d}ms.png"
            path.write_bytes(base64.b64decode(screenshot["uri"].split(",", 1)[1]))
            state = await request("memory.read", address=0x08E692D0, size=512)
            state_path = path.with_suffix(".state.bin")
            state_path.write_bytes(base64.b64decode(state["base64"]))
            threads = await request("hle.thread.list")
            observations["captures"].append({"seconds": seconds, "status": status,
                "image": str(path.relative_to(ROOT)), "threads": threads})
            (out / "observations.json").write_text(json.dumps(observations, indent=2) + "\n")
            print(f"Captured original MAX at {seconds}s, pc={status['pc']:08X}", flush=True)
        if args.interactive:
            current_us=round(max(args.seconds)*1_000_000)
            print('MAX reference console ready; JSON: {"advance":1,"press":"down"}, {"advance":1}, {"quit":true}',flush=True)
            while True:
                line=await asyncio.to_thread(sys.stdin.readline)
                if not line:break
                command=json.loads(line)
                if command.get('quit'):break
                button=command.get('press')
                if button:await request('input.buttons.send',buttons={button:True})
                async def run_to(us):
                    await request('cpu.runUntilTime',us=us)
                    while (await recv()).get('event')!='cpu.stepping':pass
                if button:
                    current_us+=100000;await run_to(current_us)
                    await request('input.buttons.send',buttons={button:False})
                current_us+=round(float(command.get('advance',0.2))*1_000_000)
                await run_to(current_us)
                screenshot=await request('gpu.buffer.screenshot',type='uri',alpha=False)
                path=out/'latest.png';path.write_bytes(base64.b64decode(screenshot['uri'].split(',',1)[1]))
                status=await request('cpu.status')
                if 'read' in command:
                    spec=command['read'];address=int(str(spec['address']),0);size=int(spec['size'])
                    dump=await request('memory.read',address=address,size=size)
                    (out/'latest.bin').write_bytes(base64.b64decode(dump['base64']))
                print(json.dumps({'seconds':current_us/1_000_000,'image':str(path),'pc':status['pc']}),flush=True)
        if args.dump_memory:
            for name, address, size in (("ram", 0x08000000, 32 * 1024 * 1024),
                                        ("vram", 0x04000000, 2 * 1024 * 1024)):
                dump = await request("memory.read", address=address, size=size)
                (ROOT / "build" / ("max_reference_last." + name)).write_bytes(base64.b64decode(dump["base64"]))
            registers = {}
            for thread in threads["threads"]:
                registers[str(thread["id"])] = await request("cpu.getAllRegs", thread=thread["id"])
            (ROOT / "build/max_reference_last.registers.json").write_text(json.dumps(registers, indent=2) + "\n")


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("iso", type=Path)
    ap.add_argument("--seconds", type=float, nargs="+", default=[0.2, 0.5, 1, 2, 3, 5, 8])
    ap.add_argument("--output", type=Path, default=ROOT / "evidence/max_ppsspp_reference")
    ap.add_argument("--dump-memory", action="store_true", help="Save one current RAM/VRAM/register snapshot under build/")
    ap.add_argument("--press", action="append", default=[], help="Send a 100-ms press as emulated-seconds:button")
    ap.add_argument("--trace-inputs", action="store_true", help="Log nonzero original game controller samples")
    ap.add_argument("--interactive",action="store_true",help="Keep the paused original running for JSON console commands")
    args = ap.parse_args()
    args.iso = args.iso.resolve()
    args.output = args.output.resolve()
    args.output.mkdir(parents=True, exist_ok=True)
    exe = ROOT / "build/ppsspp-reference/PPSSPPHeadless"
    memstick = ROOT / "build/ppsspp-reference-memstick"
    memstick.mkdir(exist_ok=True)
    log_path = args.output / "emulator.log"
    with log_path.open("w") as log:
        process = subprocess.Popen([str(exe), "--cpu=interpreter", "--graphics=software",
            "--debugger=0", f"--timeout-wall={1800 if args.interactive else 300}", f"--timeout-emulated={3600 if args.interactive else max(args.seconds)+2:g}", "--log",
            "--memstick=" + str(memstick), str(args.iso)], stdout=log, stderr=subprocess.STDOUT,
            cwd=exe.parent)
        try:
            deadline = time.monotonic() + 45
            port = None
            while time.monotonic() < deadline and process.poll() is None:
                match = re.search(r"Listening on port (\d+)", log_path.read_text(errors="replace"))
                if match:
                    port = int(match[1])
                    break
                time.sleep(0.1)
            if port is None:
                raise RuntimeError("PPSSPP debugger did not start; inspect " + str(log_path))
            asyncio.run(trace(args, process, port))
        finally:
            if process.poll() is None:
                process.terminate()
                try:
                    process.wait(timeout=5)
                except subprocess.TimeoutExpired:
                    process.kill()
                    process.wait()


if __name__ == "__main__":
    main()
