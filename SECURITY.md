# Security

## Reporting a problem

If you find a security problem in Macro 24 (the devices, their sources or the build tools in `source/`), please report it privately: open the repository's **Security** tab and click **Report a vulnerability**. Please do not open a public issue for it.

Say what you found, which version (release or commit) it affects and how to reproduce it. You will get an answer as soon as possible; Macro 24 is maintained by one person in their spare time.

## Supported versions

Only the latest release gets fixes.

## What the devices can do

Macro 24 and Macro 24 Mist run inside Bitwig Studio as Nitro devices. Their DSP is a single Nitro core: it reads MIDI notes and the device's own parameters and writes audio. The Nitro sources (`source/plaits/nitro/`) contain no file or network access, and the device document the build script writes holds the panel, the parameters and the Nitro code only. The presets are Bitwig preset files with parameter values.

## What the build tools do

The tools in `source/` run on your machine only when you build or test: `build_device.py` runs the compiler of your own Bitwig installation and the document codec of the blueprint repository; `tools/nitro_harness.py` compiles generated C with `clang` and runs the result; `reference/build.sh` compiles the upstream Plaits code with `g++`. None of them uses the network. Read them before running them, as you would any build script.
