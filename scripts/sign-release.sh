#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Signs the checksums of a release with the private key of the maintainer, uploads the signature and publishes the
# release. release.yml creates every release as a draft, which nobody else sees, so a release cannot go out unsigned.
# The app installs a new version only if this signature fits the key in packaging/release-signing-key.pub. See
# docs/building.md.
#   scripts/sign-release.sh [--no-attestations] <tag> <private key>
# A signature vouches for every file in the release, so the script first shows what it would sign: the checksums, the
# tag and its commit. It loads every file and compares it with its checksum, checks that GitHub and this clone agree
# on the commit of the tag and that it is part of origin/main, checks with gh attestation verify that release.yml
# built each file on main from that commit, and asks before it signs. Releases from before the attestations need
# --no-attestations, which a draft never gets. A release that is already published gets the signature and stays as it is. The packages are
# large, so OWLMATE_WORK_DIR may name a folder on a disk with enough space, which is created if needed. The default is a temporary folder in
# ${TMPDIR:-/tmp}. What it cannot notice: code that somebody brought to main himself, see docs/building.md.
set -euo pipefail

attestations=true
if [[ ${1:-} == --no-attestations ]]; then
  attestations=false
  shift
fi
if [[ $# -ne 2 ]]; then
  echo "Usage: $0 [--no-attestations] <tag, for example v0.2.0> <private key>" >&2
  exit 2
fi
tag=$1
key=$2
repository=${OWLMATE_REPOSITORY:-pauldoenicke/owlmate}
source_folder=$(cd "$(dirname "$0")/.." && pwd -P)
public=${OWLMATE_PUBLIC_KEY:-$source_folder/packaging/release-signing-key.pub}
main=${OWLMATE_MAIN_REF:-origin/main}
# The clone that knows the commits, this one unless the tests say otherwise
clone=${OWLMATE_CLONE:-$source_folder}
git_url=${OWLMATE_GIT_URL:-https://github.com/$repository.git}

if [[ ! -f $key ]]; then
  echo "The private key $key does not exist." >&2
  exit 1
fi
if [[ ! -f $public ]]; then
  echo "packaging/release-signing-key.pub is missing. Without it, no app can check the signature." >&2
  exit 1
fi

parent=${OWLMATE_WORK_DIR:-${TMPDIR:-/tmp}}
mkdir -p -- "$parent"
work=$(mktemp -d "$parent/owlmate-sign.XXXXXX")
trap 'rm -rf -- "$work"' EXIT
mkdir "$work/assets"

# A draft is what release.yml makes. An older release may be published already.
if ! draft=$(gh release view "$tag" --repo "$repository" --json isDraft --jq .isDraft); then
  echo "$repository has no release $tag, or GitHub could not be reached. Nothing was signed." >&2
  exit 1
fi
if [[ $draft != true && $draft != false ]]; then
  echo "GitHub did not say whether $tag is a draft. Nothing was signed." >&2
  exit 1
fi
# Every draft comes from release.yml with its attestations. A file without one there is what the check is for.
if [[ $draft == true && $attestations == false ]]; then
  echo "$tag is a draft, and drafts are always checked: --no-attestations is only for published releases from before" \
    "the attestations. Nothing was signed." >&2
  exit 1
fi

# Every file of the release, as everybody gets it once it is published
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
# Files that SHA256SUMS does not list would not be covered by the signature. Names are compared as they are, hidden
# ones included.
shopt -s dotglob nullglob
for file in "$work/assets"/*; do
  name=$(basename -- "$file")
  if [[ $name != SHA256SUMS && $name != SHA256SUMS.sig ]] && ! grep -qxF -- "$name" < <(cut -c67- "$sums"); then
    echo "$name is part of the release, but not of SHA256SUMS. Nothing was signed." >&2
    exit 1
  fi
done

# The tag as git knows it, always from the repository on GitHub, whatever origin names. A tag that exists here with
# another commit is not replaced.
if ! remote_tag=$(git -C "$clone" ls-remote --tags "$git_url" "refs/tags/$tag"); then
  echo "$git_url could not be reached. Check the network and try again. Nothing was signed." >&2
  exit 1
fi
if [[ -z $remote_tag ]]; then
  # A draft has no tag of its own. release.yml creates it before the draft, so without one the draft was made some
  # other way.
  echo "$git_url has no tag $tag. Nothing was signed." >&2
  exit 1
fi
commit=$(gh api "repos/$repository/commits/$tag" --jq .sha)
if ! git -C "$clone" fetch --quiet --no-tags "$git_url" "refs/tags/$tag:refs/tags/$tag"; then
  echo "The tag $tag on GitHub differs from the one in this clone, or the fetch failed. Nothing was signed." >&2
  exit 1
fi
local_commit=$(git -C "$clone" rev-parse --verify --quiet "refs/tags/$tag^{commit}" || true)
if [[ -z $local_commit || $local_commit != "$commit" ]]; then
  echo "GitHub names the commit $commit for $tag, git names ${local_commit:-none}. Nothing was signed." >&2
  exit 1
fi
if ! git -C "$clone" merge-base --is-ancestor "$commit" "$main"; then
  echo "The commit $commit of $tag is not part of $main. Nothing was signed." >&2
  exit 1
fi

# Each file as release.yml built it on main from this commit, on a runner of GitHub. SHA256SUMS counts as well, a
# signature of an earlier run does not.
if [[ $attestations == true ]]; then
  for file in "$work/assets"/*; do
    name=$(basename -- "$file")
    [[ $name == SHA256SUMS.sig ]] && continue
    if ! gh attestation verify "$file" --repo "$repository" \
      --signer-workflow "$repository/.github/workflows/release.yml" --source-ref refs/heads/main \
      --source-digest "$commit" --deny-self-hosted-runners > /dev/null; then
      echo "No valid attestation shows that release.yml built $name from $commit on main. Nothing was signed." >&2
      if [[ $draft == false ]]; then
        echo "Only for published releases from before the attestations: $0 --no-attestations $tag $key" >&2
      fi
      exit 1
    fi
  done
fi

echo
echo "Release:  $repository $tag"
echo "Commit:   $commit"
echo "          $(git -C "$clone" log -1 --format='%s' "$commit")"
echo "$main: $(git -C "$clone" rev-parse "$main")"
echo "SHA256SUMS, all files checked:"
cat "$sums"
echo
if [[ $attestations == true ]]; then
  echo "Attestations: every file was built by release.yml on main from $commit."
else
  echo "WARNING: --no-attestations, nothing shows that GitHub built these files from $commit. Sign only a release" \
    "from before the attestations, and only if nothing about it looks unexpected."
fi
if [[ $draft == true ]]; then
  echo "State:    draft, published after the signature"
else
  echo "State:    already published, gets the signature and stays as it is"
fi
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
if ! gh release upload "$tag" "$work/SHA256SUMS.sig" --repo "$repository" --clobber; then
  if [[ $draft == true ]]; then
    echo "The upload of SHA256SUMS.sig failed. $tag stays a draft. Run the script again." >&2
  else
    echo "The upload of SHA256SUMS.sig failed. $tag may now have no SHA256SUMS.sig. Run the script again." >&2
  fi
  exit 1
fi
echo "Signed: SHA256SUMS of $tag"
if [[ $draft == false ]]; then
  echo "$tag was already published and stays as it is."
  exit 0
fi
# Only now, so that nobody ever sees the release without its signature
if ! gh release edit "$tag" --repo "$repository" --draft=false --latest; then
  echo "SHA256SUMS.sig is uploaded, but $tag is still a draft. Publish it with:" >&2
  echo "  gh release edit $tag --repo $repository --draft=false --latest" >&2
  exit 1
fi
echo "Published: $tag"
