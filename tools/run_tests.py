#!/usr/bin/env python3
"""Builds and runs Murmur FX's tests with the SDK's zig (native), from any folder:

    python tools/run_tests.py            silence, write-head and program renders (tests/render_test.cpp)

Renders land in build/renders/NN Name.wav. The inputs (a drum loop and a piano phrase) are made by
tools/make_test_inputs.py into build/test-inputs when they are missing.
"""
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
PROJ = os.path.dirname(HERE)
SDK = os.path.abspath(os.environ.get("MPC_SDK") or os.path.join(PROJ, "..", ".."))
ZIGPY = os.path.join(SDK, ".sdk-tools", "zigenv", "Scripts", "python.exe")
if not os.path.isfile(ZIGPY):
    ZIGPY = os.path.join(SDK, ".sdk-tools", "zigenv", "bin", "python")
EXE = ".exe" if os.name == "nt" else ""
FLAGS = ["-std=c++17", "-O2", "-Wall", "-Wextra", "-Wshadow", "-Werror", "-I" + os.path.join(SDK, "framework")]


def build_run(src, name, args=(), env=None):
    exe = os.path.join(PROJ, "build", name + EXE)
    os.makedirs(os.path.dirname(exe), exist_ok=True)
    print("== %s" % name, flush=True)
    subprocess.check_call([ZIGPY, "-m", "ziglang", "c++"] + FLAGS + [os.path.join(PROJ, "tests", src), "-o", exe])
    return subprocess.call([exe] + list(args), cwd=PROJ, env=env)


def main():
    renders = os.path.join(PROJ, "build", "renders")
    os.makedirs(renders, exist_ok=True)
    inputs = os.path.join(PROJ, "build", "test-inputs")
    if not all(os.path.isfile(os.path.join(inputs, n)) for n in ("04 Felt Piano.wav", "15 Drum Loop.wav")):
        subprocess.check_call([sys.executable, os.path.join(HERE, "make_test_inputs.py")])
    return build_run("render_test.cpp", "render_test", [renders, inputs])


if __name__ == "__main__":
    sys.exit(main())
