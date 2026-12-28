#!/bin/bash
# Sets up NAM training the first time, then runs it.   run_trainer.sh <environment folder> <train_nam.py> [trainer options]
# Everything is downloaded into the environment folder; deleting that folder removes it all.
ENV="$1"; SCRIPT="$2"; shift 2
READY="$ENV/.ready-nam-0.13.0"
fail() { printf '{"stage":"error","message":"%s"}\n' "$1"; exit 1; }

if [[ ! -f "$READY" ]]; then
    echo '{"stage":"setup","message":"Downloading the training tools (first time only)"}'
    export PATH="/opt/homebrew/bin:/usr/local/bin:$PATH"
    BOOT="$ENV-setup"; LOG="$ENV-setup.log"
    mkdir -p "$(dirname "$ENV")" || fail "Can't create the folder for the training tools."
    : > "$LOG"          # downloads log here, not to the app, so stopping never waits for them
    PY=""
    for p in /usr/bin/python3 python3; do "$p" -c 'import sys, venv; sys.exit(sys.version_info < (3, 8))' >/dev/null 2>&1 && { PY="$p"; break; }; done
    [[ -n "$PY" ]] || fail "Python 3 isn't installed. Install Apple's command line tools (xcode-select --install), then try again."
    { "$PY" -m venv --clear "$BOOT" && "$BOOT/bin/python" -m pip install --quiet --disable-pip-version-check uv; } >> "$LOG" 2>&1 || fail "Couldn't set up the installer. Check your internet connection and try again."
    # Python 3.12 of its own, so the Mac's Python is left alone
    "$BOOT/bin/python" -m uv venv --quiet --clear --python 3.12 "$ENV" >> "$LOG" 2>&1 || fail "Couldn't download Python 3.12. Check your internet connection and try again."
    PACKAGES=("neural-amp-modeler==0.13.0")
    [[ "$(uname -sm)" == "Darwin arm64" ]] && PACKAGES+=("mlx>=0.22")
    "$BOOT/bin/python" -m uv pip install --quiet --python "$ENV/bin/python" "${PACKAGES[@]}" >> "$LOG" 2>&1 || fail "Couldn't download the training tools. Check your internet connection and try again."
    touch "$READY"
fi
exec "$ENV/bin/python" -u "$SCRIPT" "$@"
