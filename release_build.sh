#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
ver="$(tr -d '[:space:]' < VERSION)"
python3 -m pip install --quiet fonttools
rm -rf release
mkdir -p release
cd duell
python3 tools/build.py
cp "build/duell-$ver.fwsc" ../release/
for model in pro elite mke; do
    BOARD=smk37 MODEL="$model" python3 tools/build.py
    cp "build/smk37/duell-$ver-smk37-$model.fwsc" ../release/
done
cd ..
ls -l release
