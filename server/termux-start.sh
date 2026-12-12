#!/data/data/com.termux/files/usr/bin/bash
# Starts the Collaboration server inside Termux and keeps the phone awake.
#   bash termux-start.sh
cd "$(dirname "$0")" || exit 1

if ! command -v python3 > /dev/null 2>&1; then
    echo "Installing Python..."
    pkg install -y python || exit 1
fi
# keeps Android from putting Termux to sleep (skipped if the command does not exist)
command -v termux-wake-lock > /dev/null 2>&1 && termux-wake-lock

echo
echo "Starting the Collaboration server. KEEP THIS WINDOW OPEN."
echo "In the mod settings, Server address:  http://127.0.0.1:8787"
echo "Stop it with Ctrl+C."
echo
exec python3 collab_server.py
