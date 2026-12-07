#!/bin/bash
set -euo pipefail

: "${RELEASE_REF:?Missing workflow ref}"
: "${CANDIDATE_TAG:?Missing candidate tag}"
if [[ "$RELEASE_REF" != refs/heads/main ]]; then
  echo 'Release promotion must be started from main.' >&2
  exit 1
fi
if [[ ! "$CANDIDATE_TAG" =~ ^v(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)-rc\.(0|[1-9][0-9]*)$ ]]; then
  echo 'Use a candidate tag such as v0.2.0-rc.1.' >&2
  exit 1
fi
stable_tag="${CANDIDATE_TAG%-rc.*}"
version="${stable_tag#v}"

if [[ "$(gh release view "$CANDIDATE_TAG" --json isPrerelease,isDraft --jq '.isPrerelease and (.isDraft | not)')" != true ]]; then
  echo 'The source must be a published pre-release.' >&2
  exit 1
fi

git fetch origin "refs/tags/$CANDIDATE_TAG:refs/tags/$CANDIDATE_TAG"
candidate_sha=$(git rev-parse "refs/tags/$CANDIDATE_TAG^{commit}")
if ! git merge-base --is-ancestor "$candidate_sha" HEAD; then
  echo 'The candidate commit is not part of main.' >&2
  exit 1
fi
refs=$(git ls-remote --tags origin "refs/tags/$stable_tag")
if [[ -n "$refs" ]]; then
  echo "Tag $stable_tag already exists; refusing to replace it." >&2
  exit 1
fi

assets=$(mktemp -d)
notes=$(mktemp)
trap 'rm -rf "$assets"; rm -f "$notes"' EXIT
gh release download "$CANDIDATE_TAG" --dir "$assets" \
  --pattern 'RetroCanvas-macOS-arm64.pkg' \
  --pattern "RetroCanvas-$version-Lite-x64.exe" \
  --pattern "RetroCanvas-$version-Full-x64.exe" \
  --pattern 'SHA256SUMS.txt'
(
  cd "$assets"
  test -f RetroCanvas-macOS-arm64.pkg
  test -f "RetroCanvas-$version-Lite-x64.exe"
  test -f "RetroCanvas-$version-Full-x64.exe"
  test -f SHA256SUMS.txt
  sha256sum RetroCanvas-macOS-arm64.pkg "RetroCanvas-$version-Lite-x64.exe" "RetroCanvas-$version-Full-x64.exe" > actual-checksums.txt
  cmp SHA256SUMS.txt actual-checksums.txt
  rm actual-checksums.txt
)
cat > "$notes" <<EOF
Stable release promoted from $CANDIDATE_TAG. These are the same installers that
were published with that candidate.

- macOS: Apple Silicon; the installer is unsigned and not notarized.
- Windows: x64 Full installer includes the Windows App SDK runtime; Lite requires it to be installed separately.
EOF
gh release create "$stable_tag" --target "$candidate_sha" \
  --title "Retro Canvas $stable_tag" --notes-file "$notes" \
  "$assets/RetroCanvas-macOS-arm64.pkg" \
  "$assets/RetroCanvas-$version-Lite-x64.exe" \
  "$assets/RetroCanvas-$version-Full-x64.exe" "$assets/SHA256SUMS.txt"
