#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Creates the key pair that releases are signed with: ECDSA on the curve P-256. The private key never belongs into a
# repository or into GitHub, so the folder has to be outside of every git repository. Prints the path of the public key,
# which goes to packaging/release-signing-key.pub. See docs/building.md.
#   scripts/release-key.sh <folder>
set -euo pipefail

if [[ $# -ne 1 || -z $1 ]]; then
  echo "Usage: $0 <folder outside of the repository>" >&2
  exit 2
fi

repository=$(cd "$(dirname "$0")/.." && pwd -P)
# inside <existing folder>: whether it lies in this repository, also through links, or in any other work tree of git,
# for example a second clone, from which a key could be committed by mistake as well
inside() {
  [[ $1 == "$repository" || $1 == "$repository"/* ]] && return 0
  [[ $(git -C "$1" rev-parse --is-inside-work-tree 2> /dev/null) == true ]] && return 0
  # A folder in .git itself is not part of the work tree, but no place for a key either.
  [[ -n $(git -C "$1" rev-parse --git-dir 2> /dev/null) ]]
}
# The folder may not exist yet. Then the nearest one that does decides, before anything is created.
existing=$1
while [[ ! -d $existing ]]; do
  existing=$(dirname -- "$existing")
done
if inside "$(cd -- "$existing" && pwd -P)"; then
  echo "Refused: $1 is inside a git repository. The private key must stay outside of every repository." >&2
  exit 1
fi
mkdir -p -- "$1"
folder=$(cd -- "$1" && pwd -P)
if inside "$folder"; then
  echo "Refused: $folder is inside a git repository. The private key must stay outside of every repository." >&2
  exit 1
fi

private="$folder/release-signing-key.pem"
public="$folder/release-signing-key.pub"
if [[ -e $private || -e $public ]]; then
  echo "Refused: $folder already contains a key. Nothing was overwritten." >&2
  exit 1
fi

# Nobody else may read the private key, not even for a moment.
umask 077
openssl genpkey -algorithm EC -pkeyopt ec_paramgen_curve:P-256 -out "$private" 2> /dev/null
openssl pkey -in "$private" -pubout -out "$public" 2> /dev/null
chmod 600 "$private"
chmod 644 "$public"
echo "$public"
