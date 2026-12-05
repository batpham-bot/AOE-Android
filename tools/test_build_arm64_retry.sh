#!/usr/bin/env bash
set -euo pipefail

script_dir=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
scratch=$(mktemp -d)
trap 'rm -rf "$scratch"' EXIT
mkdir "$scratch/bin"
export PATH="$scratch/bin:$PATH"
export calls="$scratch/calls" delays="$scratch/delays"

cat > "$scratch/bin/gradle" <<'STUB'
#!/usr/bin/env bash
set -euo pipefail
[[ "$*" == "--no-daemon :app:assembleDebug" ]] || exit 99
echo call >> "$calls"
attempt=$(wc -l < "$calls")
case "$scenario:$attempt" in
    success:*|recover:2) exit 0 ;;
    recover:1|limited:*|mixed:1)
        echo 'Received status code 429 from server: Too Many Requests' >&2
        exit 17 ;;
    other:*|mixed:2)
        echo 'Compilation failed' >&2
        exit 23 ;;
    *) exit 99 ;;
esac
STUB
cat > "$scratch/bin/sleep" <<'STUB'
#!/usr/bin/env bash
echo "$*" >> "$delays"
STUB
chmod +x "$scratch/bin/gradle" "$scratch/bin/sleep"

check() {
    export scenario="$1"
    local expected_status="$2" expected_calls="$3" expected_delays="$4"
    local status=0
    : > "$calls"
    : > "$delays"
    bash "$script_dir/build_arm64_apk.sh" > "$scratch/output" 2>&1 || status=$?
    if [[ "$status" != "$expected_status" || $(wc -l < "$calls") -ne "$expected_calls" || $(cat "$delays") != "$expected_delays" ]]; then
        cat "$scratch/output" >&2
        printf 'Failed %s: status=%s calls=%s delays=%s\n' "$scenario" "$status" "$(wc -l < "$calls")" "$(cat "$delays")" >&2
        exit 1
    fi
    echo "PASS: $scenario"
}

check success 0 1 ''
check recover 0 2 '30'
check limited 17 3 $'30\n60'
check other 23 1 ''
check mixed 23 2 '30'
