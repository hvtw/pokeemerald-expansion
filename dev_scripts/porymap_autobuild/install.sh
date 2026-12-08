#!/bin/sh
# Installs and starts the porymap-autobuild systemd user service.
# Linger makes it start when WSL boots (e.g. when Porymap opens the project),
# without needing a terminal open.
set -e
dir=$(cd "$(dirname "$0")" && pwd)
mkdir -p ~/.config/systemd/user
ln -sf "$dir/porymap-autobuild.service" ~/.config/systemd/user/porymap-autobuild.service
systemctl --user daemon-reload
systemctl --user enable --now porymap-autobuild.service
loginctl enable-linger "$(id -un)"
systemctl --user --no-pager status porymap-autobuild.service | head -5
