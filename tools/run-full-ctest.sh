#!/usr/bin/env bash
# Complete suite for native Linux and the legacy disposable WSL clone.
# Keep main in one function: a sync may replace this script on disk.
set -u -o pipefail

main() {
usage() {
    echo "usage: $0 --build-dir <dir> [-j <jobs>] [--ctest <ctest>] [--sync-from <checkout> [--sync-only]]"
    echo "       $0 --fingerprint   # HEAD and full working diff SHA-256, including untracked files"
}

script_root=$(cd "$(dirname "$0")/.." && pwd -P) || exit 1
identity=(python3 -B "$script_root/tools/checkout_identity.py")
build_dir='' jobs=0 ctest_cmd=ctest sync_from='' sync_only=0 fingerprint=0
if [[ $# = 1 && $1 = --fingerprint ]]; then fingerprint=1; shift; fi
while (($#)); do
    case "$1" in
        --help|-h) usage; exit 0 ;;
        --build-dir|-j|--jobs|--ctest|--sync-from)
            (($# >= 2)) || { usage >&2; exit 2; }
            case "$1" in
                --build-dir) build_dir=$2 ;;
                -j|--jobs) jobs=$2 ;;
                --ctest) ctest_cmd=$2 ;;
                --sync-from) sync_from=$2 ;;
            esac
            shift 2 ;;
        --sync-only) sync_only=1; shift ;;
        *) usage >&2; exit 2 ;;
    esac
done

# Windows Git sometimes writes a drive-letter gitdir into a linked worktree.
source_dir=$(cd "${sync_from:-$script_root}" && pwd -P) || exit 1
if [[ -f "$source_dir/.git" ]]; then
    metadata=$(sed -n 's/^gitdir: //p' "$source_dir/.git")
    metadata=${metadata%$'\r'}
    case "$metadata" in
        [A-Za-z]:*) metadata=$(wslpath -u "$metadata") || exit 1 ;;
        /*) ;;
        *) metadata="$source_dir/$metadata" ;;
    esac
    source_git_dir=$(cd "$metadata" && pwd -P) || exit 1
else
    source_git_dir=$(cd "$source_dir/.git" && pwd -P) || exit 1
fi
source_id=("${identity[@]}" --root "$source_dir" --git-dir "$source_git_dir")
if ((fingerprint)); then "${source_id[@]}" --format legacy; exit $?; fi
[[ -n "$build_dir" && ( $sync_only = 0 || -n "$sync_from" ) ]] || { usage >&2; exit 2; }
[[ $jobs =~ ^[0-9]{1,3}$ ]] && ((10#$jobs <= 256)) || { usage >&2; exit 2; }
jobs=$((10#$jobs))
if ((jobs == 0)); then
    jobs=$(( $(nproc) / 2 ))
    ((jobs >= 1)) || jobs=1
    ((jobs <= 8)) || jobs=8
fi
if ((EUID == 0 && !sync_only)); then echo "Run the complete suite as a normal user." >&2; exit 1; fi
build_dir=$(cd "$build_dir" && pwd -P) || exit 1
cache="$build_dir/CMakeCache.txt"
configured_source=$(sed -n 's/^CMAKE_HOME_DIRECTORY:INTERNAL=//p' "$cache") || exit 1
[[ -n "$configured_source" && -f "$build_dir/CTestTestfile.cmake" ]] ||
    { echo "Missing configured CTest build." >&2; exit 1; }
repo=$(cd "$configured_source" && pwd -P) || exit 1
if [[ -n "$sync_from" ]]; then
    disposable=$(cd "${MMODERN_WSL_VALIDATION_CLONE:-$HOME/mmodern-linux}" && pwd -P) || exit 1
    [[ "$repo" = "$disposable" && -d "$repo/.git" && "$source_dir" != "$repo" ]] ||
        { echo "Refusing to replace anything except the distinct designated disposable clone." >&2; exit 1; }
    configured_build=$(sed -n 's/^CMAKE_CACHEFILE_DIR:INTERNAL=//p' "$cache") || exit 1
    [[ -n $configured_build && $(cd "$configured_build" && pwd -P) = "$build_dir" &&
       "$source_dir" != "$repo"/* && "$repo" != "$source_dir"/* ]] ||
        { echo "Refusing nested checkouts or a moved validation build." >&2; exit 1; }
    patch=$(mktemp) || exit 1
    trap 'rm -f -- "$patch"' EXIT
    source_before=$("${source_id[@]}" --format shell --patch "$patch") || exit 1
    read -r synced_head synced_sha source_raw _ <<< "$source_before"
    git -C "$repo" fetch --quiet --no-tags "$source_git_dir" HEAD &&
        [[ $(git -C "$repo" rev-parse FETCH_HEAD) = "$synced_head" ]] &&
        git -C "$repo" checkout --quiet --force --detach FETCH_HEAD &&
        git -C "$repo" clean -fdq &&
        { [[ ! -s "$patch" ]] || git -C "$repo" apply --binary --whitespace=nowarn "$patch"; } || exit 1
    synced=$("${identity[@]}" --root "$repo" --format shell) || exit 1
    read -r own_head own_sha own_raw _ <<< "$synced"
    [[ $own_head = "$synced_head" && $own_sha = "$synced_sha" ]] ||
        { echo "Synced HEAD or full diff differs." >&2; exit 1; }
    echo "Synced $repo to $own_head with diff SHA-256 $own_sha."
    if ! ((sync_only)) && [[ $own_raw != "$source_raw" ]]; then
        echo "Working bytes differ after sync. Check Git filters, EOL and file modes." >&2; exit 1
    fi
    ((sync_only)) && exit 0
elif [[ "$repo" != "$script_root" ]]; then
    echo "The build belongs to $repo, but the script belongs to $script_root." >&2; exit 1
fi

build_id=("${identity[@]}" --root "$repo" --build-dir "$build_dir" --format shell)
before=$("${build_id[@]}") || exit 1
if [[ -n "$sync_from" && $before != "$synced" ]]; then
    echo "Synced checkout changed before build." >&2; exit 1
fi
read -r synced_head synced_sha worktree_sha _ <<< "$before"
ctest_exe=$(command -v "$ctest_cmd") || { echo "ctest not found: $ctest_cmd" >&2; exit 1; }
run_id="$(date +%Y%m%d-%H%M%S)-$(head -c 4 /dev/urandom | od -An -tx1 | tr -d ' \n')"
result_dir="$build_dir/ctest-results/$run_id"
mkdir -p "$(dirname "$result_dir")" && mkdir "$result_dir" || exit 1
log="$result_dir/full.log" summary="$result_dir/summary.txt"
ctest_args=(--test-dir "$build_dir" --no-tests=error --output-on-failure --parallel "$jobs")
started=$(date --iso-8601=seconds)
start_ns=$(date +%s%N)
echo "Building and running full suite with $jobs parallel jobs. Results: $result_dir"
code=0 runner_error='' binary_sha='' cache_sha=''
cmake --build "$build_dir" --parallel "${CMAKE_BUILD_PARALLEL_LEVEL:-$jobs}" > "$result_dir/build.log" 2>&1 || code=$?
after_build=$("${build_id[@]}") || after_build=unavailable
if ((code)); then
    runner_error="Build failed; see build.log"
elif [[ $after_build != "$before" ]]; then
    runner_error="Checkout changed during build"
else
    cache_sha=$(sha256sum < "$cache") && binary_sha=$(sha256sum < "$build_dir/mmodern") ||
        runner_error="Could not identify the configured build"
fi
if [[ -z $runner_error ]]; then
    "$ctest_exe" "${ctest_args[@]}" > "$log" 2>&1 || code=$?
    [[ -s "$log" ]] || runner_error="ctest wrote no output"
    if ((code == 0)) && ! "${identity[@]}" --root "$repo" --build-dir "$build_dir" --check-log "$log" --ctest "$ctest_exe"; then
        runner_error="Incomplete CTest output"
    fi
    if [[ $(sha256sum < "$cache") != "$cache_sha" || $(sha256sum < "$build_dir/mmodern") != "$binary_sha" ]]; then
        runner_error="Configured build changed during CTest"
    fi
else
    echo "$runner_error" > "$log"
fi
after=$("${build_id[@]}") || after=unavailable
[[ $after = "$before" ]] || runner_error="Checkout changed during validation"
if [[ -n "$sync_from" ]]; then
    source_after=$("${source_id[@]}" --format shell) || source_after=unavailable
    [[ $source_before = "$source_after" ]] || runner_error="Sync source changed during validation"
fi
[[ -z "$runner_error" ]] || code=1
duration=$(awk -v s="$start_ns" -v e="$(date +%s%N)" 'BEGIN { printf "%.1f", (e - s) / 1e9 }')
{
    echo "Started: $started"
    echo "Finished: $(date --iso-8601=seconds)"
    echo "Executable: $ctest_exe"
    echo "Arguments: ${ctest_args[*]}"
    echo "Build directory: $build_dir"
    echo "Exit code: $code"
    echo "Parallel jobs: $jobs"
    echo "Duration seconds: $duration"
    echo "Runner error: $runner_error"
    echo "Source checkout: $source_dir"
    echo "Synced HEAD: $synced_head"
    echo "Synced diff SHA-256: $synced_sha"
    echo "Worktree SHA-256: $worktree_sha"
    echo "Build source: $repo"
    echo "Identity before build: $before"
    echo "Identity after build: $after_build"
    echo "Identity after tests: $after"
    echo "CMake cache SHA-256: ${cache_sha%% *}"
    echo "mmodern SHA-256: ${binary_sha%% *}"
    echo "Full output and failure details: $log"
    echo
    grep -E '^[0-9]+% tests passed|^Total Test time|^[[:space:]]*[0-9]+[[:space:]]+-[[:space:]]+|No tests were found|CMake Error|CTest Error' "$log" || :
} > "$summary.tmp" && mv "$summary.tmp" "$summary" || exit 1
echo "Finished. Exit code: $code. Summary: $summary"
exit "$code"
}
main "$@"
