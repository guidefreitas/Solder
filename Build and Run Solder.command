#!/bin/bash
# Double-click: builds Solder, installs the app, AU and VST3 for this user, then opens the app.
export PATH="/opt/homebrew/bin:/usr/local/bin:$PATH"
cd "$(dirname "$0")" || exit 1
mkdir -p build-mac
bash build_mac.sh 2>&1 | tee build-mac/build.log
status=${PIPESTATUS[0]}
echo "exit status $status" >> build-mac/build.log
if [[ $status -eq 0 ]]; then
    if pgrep -xq Solder; then      # an older copy is open: quit it (it remembers its settings) so the new one starts
        osascript -e 'quit app id "app.solder.standalone"' >/dev/null 2>&1
        for _ in 1 2 3 4 5 6 7 8 9 10; do pgrep -xq Solder || break; sleep 0.5; done
    fi
    open -n "$HOME/Applications/Solder.app"
    echo; echo "Solder is open. You can close this window."
else
    echo; echo "The build stopped with an error. Tell Claude: the log is in build-mac/build.log"
fi
