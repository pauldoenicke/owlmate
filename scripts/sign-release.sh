#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Signs the checksums of a published release with the private key of the maintainer and uploads the signature. The app
# installs a new version only if this signature fits the key in packaging/release-signing-key.pub. See docs/building.md.
#   scripts/sign-release.sh <tag> <private key>
# A signature vouches for every file in the release, so the script first shows what it would sign: the checksums, the
# tag and its commit. It loads every listed file and compares it with its checksum, checks that the commit is part of
# origin/main as this clone knows it, and asks before it signs.
set -euo pipefail

if [[ $# -ne 2 ]]; then
  echo "Usage: $0 <tag, for example v0.2.0> <private key>" >&2
  exit 2
fi
tag=$1
key=$2
repository=${OWLMATE_REPOSITORY:-pauldoenicke/owlmate}
source_folder=$(cd "$(dirname "$0")/.." && pwd -P)
public=${OWLMATE_PUBLIC_KEY:-$source_folder/packaging/release-signing-key.pub}
main=${OWLMATE_MAIN_REF:-origin/main}

if [[ ! -f $key ]]; then
  echo "The private key $key does not exist." >&2
  exit 1
fi
if [[ ! -f $public ]]; then
  echo "packaging/release-signing-key.pub is missing. Without it, no app can check the signature." >&2
  exit 1
fi

work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
mkdir "$work/assets"

# Every file of the release, as everybody else gets it
gh release download "$tag" --repo "$repository" --dir "$work/assets"
sums="$work/assets/SHA256SUMS"
if [[ ! -f $sums ]]; then
  echo "The release $tag has no SHA256SUMS." >&2
  exit 1
fi
# Only plain names, so that checking cannot read anything outside of the folder
if grep -Evq '^[0-9a-f]{64}  [A-Za-z0-9][A-Za-z0-9._-]*$' "$sums"; then
  echo "SHA256SUMS contains lines of another form. Nothing was signed." >&2
  exit 1
fi
if command -v sha256sum > /dev/null; then
  check=(sha256sum --check --strict)
else
  check=(shasum --algorithm 256 --check)
fi
if ! (cd "$work/assets" && "${check[@]}" SHA256SUMS); then
  echo "The files of $tag do not fit SHA256SUMS. Nothing was signed." >&2
  exit 1
fi
# Files that SHA256SUMS does not list would not be covered by the signature.
for file in "$work/assets"/*; do
  name=$(basename -- "$file")
  if [[ $name != SHA256SUMS && $name != SHA256SUMS.sig ]] && ! grep -q "  $name\$" "$sums"; then
    echo "$name is part of the release, but not of SHA256SUMS. Nothing was signed." >&2
    exit 1
  fi
done

commit=$(gh api "repos/$repository/commits/$tag" --jq .sha)
if ! git -C "$source_folder" cat-file -e "$commit^{commit}" 2> /dev/null; then
  echo "The commit $commit of $tag is unknown here. Run git fetch first. Nothing was signed." >&2
  exit 1
fi
if ! git -C "$source_folder" merge-base --is-ancestor "$commit" "$main"; then
  echo "The commit $commit of $tag is not part of $main. Nothing was signed." >&2
  exit 1
fi

echo
echo "Release:  $repository $tag"
echo "Commit:   $commit"
echo "          $(git -C "$source_folder" log -1 --format='%s' "$commit")"
echo "$main: $(git -C "$source_folder" rev-parse "$main")"
echo "SHA256SUMS, all files checked:"
cat "$sums"
echo
read -r -p "Sign SHA256SUMS of $tag with $key? [y/N] " answer || answer=
if [[ $answer != y && $answer != Y ]]; then
  echo "Nothing was signed." >&2
  exit 1
fi

openssl dgst -sha256 -sign "$key" -out "$work/SHA256SUMS.sig" "$sums"
# The same check as the app, with the key that the app contains
if ! openssl dgst -sha256 -verify "$public" -signature "$work/SHA256SUMS.sig" "$sums" > /dev/null; then
  echo "The signature does not fit packaging/release-signing-key.pub. Nothing was uploaded." >&2
  exit 1
fi
gh release upload "$tag" "$work/SHA256SUMS.sig" --repo "$repository" --clobber
echo "Signed: SHA256SUMS of $tag"
