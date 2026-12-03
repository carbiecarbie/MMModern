#!/usr/bin/env bash
# One new working save, user folder and log directory per launch.
set -euo pipefail
if (( $# < 3 || $# > 4 )); then
    echo "usage: bash $0 <existing-item-dir> <build-dir> <game-dir> [preset-file|--setup]" >&2
    exit 2
fi
umask 077
item=$(realpath -e -- "$1")
build=$(realpath -e -- "$2")
game=$(realpath -e -- "$3")
repo=$(cd "$(dirname "$0")/.." && pwd -P)
user_data=${XDG_DATA_HOME:-}
[[ $user_data = /* ]] || user_data="$HOME/.local/share"
for protected in "$repo" "$build" "$game" "$(realpath -m -- "$user_data/MMModern")"; do
    if [[ $item = "$protected" || $item = "$protected"/* ]]; then
        echo "Use a separate local play-test folder." >&2; exit 1
    fi
done
[[ -d "$item" && -d "$game" && -x "$build/mmodern" ]]
seed="$item/xdg-seed"
if [[ -e "$seed" || -L "$seed" ]]; then
    [[ -d "$seed" && ! -L "$seed" && -z $(find "$seed" ! -type d ! -type f -print -quit) ]] ||
        { echo "The XDG seed must contain ordinary files and directories." >&2; exit 1; }
fi
run=$(mktemp -d -- "$item/run-XXXXXXXX")
mkdir "$run/xdg"
if [[ -d "$seed" ]]; then cp -R -- "$seed/." "$run/xdg/"; fi
for name in "${!MMODERN_@}"; do unset "$name"; done
export XDG_DATA_HOME="$run/xdg"
args=("$game")
case "${4:-}" in
    --setup) args=() ;;
    '') ;;
    *)
        cp -- "$4" "$run/working.mmsave"
        args=(--load-game "$game" "$run/working.mmsave")
        cfg="$XDG_DATA_HOME/MMModern/XEEN.CFG"
        if [[ -f "$cfg" ]]; then args+=(--xeen-cfg "$cfg"); fi
        ;;
esac
echo "Play-test logs and working files: $run"
cd "$run"
exec "$build/mmodern" "${args[@]}" >console.log 2>&1
