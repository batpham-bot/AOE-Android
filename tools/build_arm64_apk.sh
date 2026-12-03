#!/usr/bin/env bash
# Retry temporary Maven HTTP 429 failures without hiding other Gradle errors.
set -euo pipefail

log=$(mktemp)
trap 'rm -f "$log"' EXIT

for attempt in 1 2 3; do
    if gradle --no-daemon :app:assembleDebug 2>&1 | tee "$log"; then
        exit 0
    else
        statuses=("${PIPESTATUS[@]}")
    fi

    if (( statuses[1] != 0 )); then
        exit "${statuses[1]}"
    fi
    if (( attempt == 3 )) || ! grep -Eq 'Received status code 429 from server|HTTP (error |response )?429' "$log"; then
        exit "${statuses[0]}"
    fi

    delay=$((30 * attempt))
    echo "Dependency download rate-limited (HTTP 429); retrying in ${delay}s (attempt $((attempt + 1))/3)."
    sleep "$delay"
done
