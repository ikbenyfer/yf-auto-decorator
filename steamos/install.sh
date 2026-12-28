#!/usr/bin/env bash
# Installs Autobuild for Geometry Dash on SteamOS (Steam Deck) and other Linux with Steam.
# Geode, the mod loader, comes from its own official release when it is not there yet.
# Changes nothing outside the Geometry Dash folder and needs no password.
set -euo pipefail

APP=322170
LAUNCH='WINEDLLOVERRIDES="xinput1_4=n,b" %command%'
TEMP="$(mktemp -d)"
trap 'rm -rf "$TEMP"' EXIT

fail() { echo; echo "ERROR: $1" >&2; exit 1; }

for tool in curl python3 sha256sum; do
    command -v "$tool" >/dev/null || fail "$tool is not installed."
done

# The folder of the game: every Steam library, so also an SD card
find_game() {
    local root line library
    for root in "${XDG_DATA_HOME:-$HOME/.local/share}/Steam" "$HOME/.steam/steam" "$HOME/.steam/debian-installation" \
                "$HOME/.var/app/com.valvesoftware.Steam/data/Steam" "$HOME/.var/app/com.valvesoftware.Steam/.local/share/Steam"; do
        [ -d "$root/steamapps" ] || continue
        while IFS= read -r library; do
            if [ -f "$library/steamapps/common/Geometry Dash/libcocos2d.dll" ]; then
                echo "$library/steamapps/common/Geometry Dash"
                return 0
            fi
        done < <(echo "$root"; sed -n 's/^[[:space:]]*"path"[[:space:]]*"\(.*\)"[[:space:]]*$/\1/p' "$root/steamapps/libraryfolders.vdf" 2>/dev/null || true)
    done
    return 1
}

# download <repository> <end of the file name> <where to>: the file of the newest release, checked with its SHA-256
download() {
    local found url digest
    local login=()
    if [ -n "${GITHUB_TOKEN:-}" ]; then login=(-H "Authorization: Bearer $GITHUB_TOKEN"); fi  # only for the test on GitHub
    curl -fsSL --retry 3 ${login[@]+"${login[@]}"} "https://api.github.com/repos/$1/releases/latest" -o "$TEMP/release.json" ||
        fail "GitHub does not answer, or was asked too often from your internet address. Try again in an hour."
    found="$(python3 - "$TEMP/release.json" "$2" <<'PY'
import json, sys
for asset in json.load(open(sys.argv[1], encoding="utf8"))["assets"]:
    if ("/" + asset["name"]).endswith(sys.argv[2]):
        print(asset["browser_download_url"], asset.get("digest") or "-")
        break
PY
)"
    [ -n "$found" ] || fail "The newest version of $1 has no file for this."
    url="${found%% *}"; digest="${found##* }"
    case "$digest" in sha256:*) ;; *) fail "GitHub gave no checksum for the download." ;; esac
    curl -fL --retry 3 --progress-bar "$url" -o "$3" || fail "The download failed. Try again."
    echo "${digest#sha256:}  $3" | sha256sum -c --status || fail "The download is damaged, so nothing was changed. Try again."
}

echo "=== Autobuild for SteamOS ==="
if [ $# -ge 1 ]; then
    GAME="${1%/}"
    [ -f "$GAME/libcocos2d.dll" ] || fail "Geometry Dash is not in: $GAME"
else
    GAME="$(find_game)" || fail "Geometry Dash was not found. Install it in Steam and start it once. Is it somewhere else? Put the folder behind the command."
fi
echo "Geometry Dash: $GAME"
if pgrep -f 'GeometryDash\.exe' >/dev/null 2>&1; then fail "Close Geometry Dash first."; fi

# Everything is downloaded and checked before the first file is changed
download ikbenyfer/yf-auto-decorator /yf.auto-decorator.geode "$TEMP/mod.geode"
if [ ! -f "$GAME/Geode.dll" ]; then
    echo "Geode is not there yet, downloading it as well."
    download geode-sdk/geode -win.zip "$TEMP/geode.zip"
    python3 -m zipfile -e "$TEMP/geode.zip" "$TEMP/geode" || fail "Geode cannot be unpacked."
    [ -f "$TEMP/geode/Geode.dll" ] || fail "This Geode release looks different. Install Geode yourself: https://geode-sdk.org/install"
    find "$GAME" -maxdepth 1 -iname 'xinput1_4.dll' -delete  # two spellings of one name confuse Proton
    cp -r "$TEMP/geode/." "$GAME/"
    echo "Geode is installed."
fi
mkdir -p "$GAME/geode/mods"
cp "$TEMP/mod.geode" "$GAME/geode/mods/yf.auto-decorator.geode"
echo "Autobuild is installed."

# The text for Steam, on the clipboard where that is possible
copied=""
if command -v wl-copy >/dev/null && wl-copy "$LAUNCH" 2>/dev/null; then copied=1
else
    for dbus in qdbus6 qdbus; do
        if command -v "$dbus" >/dev/null && "$dbus" org.kde.klipper /klipper org.kde.klipper.klipper.setClipboardContents "$LAUNCH" >/dev/null 2>&1; then copied=1; break; fi
    done
fi
cat <<TEXT

ONE STEP LEFT, only the first time:
  1. In Steam, right click Geometry Dash and choose Properties.
  2. Put this under Launch Options:

     $LAUNCH

  3. Start the game. Autobuild is the red button in the main menu.
TEXT
if [ -n "$copied" ]; then echo; echo "(It is already copied: paste it with Ctrl+V.)"; fi
