#!/usr/bin/env bash
# The develop pre-release's notes: how to install it, and what develop has over main.
# Run by .github/workflows/ps5-develop.yml.
set -euo pipefail
base=${1:-origin/main}
repo=${GITHUB_REPOSITORY:-BenjaminAHawker/XPSemu}
sha=$(git rev-parse HEAD)

cat <<NOTES
**A test build of the \`develop\` branch**, made automatically from [\`${sha:0:8}\`](https://github.com/$repo/commit/$sha). It may be broken. This page always has the newest one.

## Install
1. **Back up \`/data/xpsemu/\` first.** This build uses the same settings, saves and Xbox hard disk as your normal XPSemu.
2. Unzip, and copy \`PPSA97360/\` to \`/data/homebrew/\` (delete an older \`PPSA97360\` first). You need the same setup as the normal XPSemu: kstuff and ShadowMountPlus.
3. It's its own title on the home screen, so your normal XPSemu (PPSA97358) stays. It doesn't update itself: come back here for a newer one.

**Reporting a problem:** say which build it is (System > Version shows \`develop.${sha:0:8}\`), the game, and what you did, and attach \`/data/xpsemu/game.log\`.

## Changes since main
NOTES

changes=$(git rev-list --first-parent "$base..HEAD" | while read -r c; do
  title=$(git log -1 --format=%s "$c")
  if [[ $title =~ ^Merge\ pull\ request\ \#([0-9]+) ]]; then    # its title is the body's first line
    body=$(git log -1 --format=%b "$c" | sed -n '/./{p;q}')
    title="${body:-$title} (#${BASH_REMATCH[1]})"
  fi
  echo "- $title"
done)
echo "${changes:-None.}"
