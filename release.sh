#!/bin/bash
# Builds Alloy completely: code for both MPC generations, screens, checks and the release zips.
set -e; cd "$(dirname "$0")"; mkdir -p build
python3 ../../tools/build.py . > build/build.log 2>&1 || { tail -40 build/build.log; exit 1; }
python3 tools/finish_skin.py
python3 ../../tools/validate.py "build/ECHOSCAPE - VST - Alloy" | grep -E "WARN|ERROR|errors"
