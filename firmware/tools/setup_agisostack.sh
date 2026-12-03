#!/usr/bin/env bash
# Изтегля AgIsoStack++ (MIT лиценз) във фиксирана, проверена версия.
# Стартиране от корена на проекта:  ./tools/setup_agisostack.sh
set -euo pipefail

COMMIT="fa34149dea028491d538ac93efebf9ef2bc5a108"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
DEST="$ROOT/components/agisostack/AgIsoStack-plus-plus"

if [ -f "$DEST/.commit" ] && [ "$(cat "$DEST/.commit")" = "$COMMIT" ]; then
  echo "AgIsoStack++ $COMMIT вече е изтеглен."
  exit 0
fi

rm -rf "$DEST"
mkdir -p "$DEST"

if command -v git >/dev/null 2>&1; then
  git init -q "$DEST"
  git -C "$DEST" remote add origin https://github.com/Open-Agriculture/AgIsoStack-plus-plus.git
  git -C "$DEST" fetch -q --depth 1 origin "$COMMIT"
  git -C "$DEST" checkout -q FETCH_HEAD
  rm -rf "$DEST/.git"
else
  TMP="$(mktemp -d)"
  curl -fsSL "https://codeload.github.com/Open-Agriculture/AgIsoStack-plus-plus/tar.gz/$COMMIT" -o "$TMP/agiso.tar.gz"
  tar -xzf "$TMP/agiso.tar.gz" -C "$DEST" --strip-components=1
  rm -rf "$TMP"
fi

echo "$COMMIT" > "$DEST/.commit"
echo "AgIsoStack++ $COMMIT -> $DEST"
