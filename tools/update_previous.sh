#!/bin/bash
#
# Fetches Previous's source into third_party/previous.
#
#   tools/update_previous.sh [REVISION]
#
# Previous (https://previous.alternative-system.com/) is kept in Subversion
# on SourceForge, with no official git mirror, so it is not a submodule:
# its trunk is exported at REVISION (default: the one in
# third_party/previous/SVN_REVISION) and committed here, minus what
# BMNeXT must not ship:
#
#   src/*.BIN, src/*.ASM   NeXT's ROMs (and a ROM disassembly): NeXT's
#                          copyright; users bring their own
#   disks/                 blank disk images, not needed
#
# Needs svn (brew install subversion).
#

set -eu

HERE=$(cd "$(dirname "$0")/.." && pwd)
DEST=$HERE/third_party/previous
REV=${1:-$(cat "$DEST/SVN_REVISION" 2>/dev/null || echo HEAD)}
URL=https://svn.code.sf.net/p/previous/code/trunk

TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT

svn export -q -r "$REV" "$URL" "$TMP/previous"
REV=$(svn info -r "$REV" "$URL" | sed -n 's/^Last Changed Rev: //p')

rm -f "$TMP"/previous/src/*.BIN "$TMP"/previous/src/*.ASM
rm -rf "$TMP/previous/disks"

# Fixes from Previous's development branch, not in trunk at r1858
# (docs/UPDATING.md). A trunk that has them, or has changed too much for
# them, is left as it is.
FIXES=$HERE/src/patches/previous_cpu_fixes.diff
if patch -p1 -s -f --dry-run -d "$TMP/previous" < "$FIXES" >/dev/null 2>&1
then
    patch -p1 -s -d "$TMP/previous" < "$FIXES"
    echo "Applied src/patches/previous_cpu_fixes.diff"
else
    echo "NOT applied: src/patches/previous_cpu_fixes.diff. If trunk r$REV has" >&2
    echo "these fixes, delete it (docs/UPDATING.md); if not, port it." >&2
fi

rm -rf "$DEST"
mv "$TMP/previous" "$DEST"
echo "$REV" > "$DEST/SVN_REVISION"
echo "Previous trunk r$REV in third_party/previous"
