#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Signs the checksums of a published release with the private key of the maintainer and uploads the signature. The app
# installs a new version only if this signature fits the key in packaging/release-signing-key.pub. See docs/building.md.
#   scripts/sign-release.sh <tag> <private key>
set -euo pipefail

if [[ $# -ne 2 ]]; then
  echo "Usage: $0 <tag, for example v0.2.0> <private key>" >&2
  exit 2
fi
tag=$1
key=$2
repository=${OWLMATE_REPOSITORY:-pauldoenicke/owlmate}
source_folder=$(cd "$(dirname "$0")/.." && pwd -P)
public="$source_folder/packaging/release-signing-key.pub"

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

gh release download "$tag" --repo "$repository" --pattern SHA256SUMS --dir "$work"
openssl dgst -sha256 -sign "$key" -out "$work/SHA256SUMS.sig" "$work/SHA256SUMS"
# The same check as the app, with the key that the app contains
if ! openssl dgst -sha256 -verify "$public" -signature "$work/SHA256SUMS.sig" "$work/SHA256SUMS" > /dev/null; then
  echo "The signature does not fit packaging/release-signing-key.pub. Nothing was uploaded." >&2
  exit 1
fi
gh release upload "$tag" "$work/SHA256SUMS.sig" --repo "$repository" --clobber
echo "Signed: SHA256SUMS of $tag"
