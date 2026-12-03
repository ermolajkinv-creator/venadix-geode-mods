# Invoked by the Setup button with the local pairing key and the bundled converter.
set -euo pipefail
umask 077
if [[ $# != 2 || ! $1 =~ ^[0-9a-f]{32}$ ]]; then
    echo "Use Video > Setup inside Geometry Dash to pair this computer." >&2
    exit 1
fi

packages=()
command -v python3 >/dev/null || packages+=(python)
if ! command -v ffmpeg >/dev/null || ! command -v ffprobe >/dev/null; then packages+=(ffmpeg); fi
command -v yt-dlp >/dev/null || packages+=(yt-dlp)
command -v node >/dev/null || packages+=(nodejs)
if (( ${#packages[@]} )); then
    if ! command -v pacman >/dev/null; then
        echo "Install the missing packages with your distribution's package manager: ${packages[*]}. Then repeat Setup." >&2
        exit 1
    fi
    sudo pacman -S --needed "${packages[@]}"
fi

data="${XDG_DATA_HOME:-$HOME/.local/share}/winter-jukebox"
bin="$HOME/.local/bin"
mkdir -p -- "$data" "$bin"
stage=$(mktemp -d -- "$data/.setup.XXXXXXXX")
trap 'rm -rf -- "$stage"' EXIT
printf '%s' "$2" | base64 --decode > "$stage/nong.py"
python3 -m py_compile "$stage/nong.py"
printf '%s\n' "$1" > "$stage/pair"
mv -f -- "$stage/nong.py" "$data/nong.py"
mv -f -- "$stage/pair" "$data/pair"
# Keep the launcher on the same filesystem as its destination for atomic replacement.
launcher=$(mktemp -- "$bin/.winter-jukebox.XXXXXXXX")
trap 'rm -rf -- "$stage"; rm -f -- "$launcher"' EXIT
printf '#!/bin/bash\nexec python3 %q\n' "$data/nong.py" > "$launcher"
chmod 700 "$launcher"
mv -f -- "$launcher" "$bin/winter-jukebox"
rm -rf -- "$stage"
trap - EXIT

echo 'Next time, run ~/.local/bin/winter-jukebox in your Linux terminal.'
exec "$bin/winter-jukebox"
