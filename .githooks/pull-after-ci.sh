#!/bin/sh
remote="$1"
sha="$2"

cd "$(git rev-parse --show-toplevel)" || exit 1
exec >>"$(git rev-parse --git-dir)/pull-after-ci.log" 2>&1

say() {
  echo "$(date '+%F %T') ${sha%"${sha#???????}"} $*"
}

say "waiting for CI"
start=$(date +%s)
sleep 15

while :; do
  elapsed=$(( $(date +%s) - start ))
  statuses="$(gh run list --commit "$sha" --json status --jq '.[].status')"

  if [ -z "$statuses" ]; then
    if [ "$elapsed" -ge 300 ]; then
      say "no CI runs found; giving up"
      exit 1
    fi
  elif ! printf '%s\n' "$statuses" | grep -qv '^completed$'; then
    break
  fi

  if [ "$elapsed" -ge 1800 ]; then
    say "timed out"
    exit 1
  fi
  sleep 30
done

if [ "$(git symbolic-ref --short -q HEAD)" != "main" ]; then
  git fetch "$remote" main
  say "fetched (not on main)"
  exit 0
fi

if git pull --ff-only "$remote" main; then
  say "pulled"
else
  say "pull failed"
  exit 1
fi
