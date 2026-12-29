#!/usr/bin/env python3
"""Murmur FX: test, build and check everything with Akai's MPC Plugin SDK.

    python tools/build_all.py          tests and program renders, native build, skin + previews,
                                       native + arm32 + arm64 with validation, host_sim, zip (dist/)
    python tools/build_all.py test     tests and program renders only
    python tools/build_all.py skin     native build, skin and previews only

Run it with a Python that has numpy (test inputs) and Pillow (the skin is drawn from code). The project lives in
<sdk>/plugins/Murmur FX; set MPC_SDK=/path/to/mpc-plugin-builder-sdk to build it from anywhere else. Works on Windows,
macOS and Linux.
"""
import os
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
PROJ = os.path.dirname(HERE)
SDK = os.path.abspath(os.environ.get("MPC_SDK") or os.path.join(PROJ, "..", ".."))
NAME = "Murmur FX"
SLUG = "murmur-fx"
KIND = "fx"          # which skin tools/make_skin.py draws
EXT = ".dll" if os.name == "nt" else (".dylib" if sys.platform == "darwin" else ".so")
HOST = os.path.join(SDK, ".sdk-tools", "host_sim" + (".exe" if os.name == "nt" else ""))


def step(title, cmd, cwd=None, env=None):
    print("== " + title, flush=True)
    r = subprocess.call(cmd, cwd=cwd, env=env)
    if r != 0:
        sys.exit("FAILED: " + title)


def main():
    if not os.path.isfile(os.path.join(SDK, "tools", "build.py")):
        sys.exit("No MPC Plugin SDK at %s: put this folder in <sdk>/plugins/ or set MPC_SDK." % SDK)
    mode = sys.argv[1] if len(sys.argv) > 1 else ""
    if mode in ("", "test"):
        step("silence, write head, program renders", [sys.executable, os.path.join(HERE, "run_tests.py")])
        if mode == "test":
            return
    build = [sys.executable, os.path.join(SDK, "tools", "build.py"), PROJ]
    shutil.rmtree(os.path.join(PROJ, "skins"), ignore_errors=True)
    step("native build (parameter list for the skin)", build + ["--target", "native"])
    step("skin + previews", [sys.executable, os.path.join(HERE, "make_skin.py"), KIND, os.path.join(PROJ, "build", "params.json"),
                             os.path.join(PROJ, "skins"), "--preview", os.path.join(PROJ, "docs", "skin-preview")])
    if mode == "skin":
        return
    step("native + arm32 + arm64, validate", build)
    env = dict(os.environ, MPC_PLUGIN_FOLDER=PROJ)
    step("host_sim (the MPC host's load sequence and quirks)",
         [HOST, os.path.join(PROJ, "build", "native", SLUG + EXT), "test", "--seconds", "4",
          "--wav", os.path.join(PROJ, "build", "test.wav")], env=env)
    report = os.path.join(SDK, ".sdk-tools", "preset_report_check" + (".exe" if os.name == "nt" else ""))
    if os.path.isfile(report):      # built from GreasyCratez-Handbook/tools/preset_report_check.cpp
        step("a preset pick reports the knobs that moved, gently", [report, os.path.join(PROJ, "build", "native", SLUG + EXT), "--changed"])
    shutil.rmtree(os.path.join(PROJ, "dist"), ignore_errors=True)
    step("package (dist/)", [sys.executable, os.path.join(SDK, "tools", "package.py"), PROJ, "--out", os.path.join(PROJ, "dist")])
    print("\nOutput: " + os.path.join(PROJ, "build", "GreasyCratez - VST - " + NAME))


if __name__ == "__main__":
    main()
