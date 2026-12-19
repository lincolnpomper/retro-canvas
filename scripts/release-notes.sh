#!/bin/bash
set -euo pipefail

candidate_marker_start='<!-- retro-canvas-candidate-metadata:start -->'
candidate_marker_end='<!-- retro-canvas-candidate-metadata:end -->'

case "${1-}" in
  candidate)
    [ "$#" -eq 3 ] || { echo 'Usage: release-notes.sh candidate COMMIT BUILD' >&2; exit 1; }
    commit=$(git rev-parse --verify "$2^{commit}")
    build=$3
    # Use published stable releases, not arbitrary Git tags or release candidates.
    releases=$(gh api --paginate 'repos/{owner}/{repo}/releases?per_page=100' \
      --jq '.[] | select(.draft == false and .prerelease == false) | .tag_name')
    stable_commits=
    while IFS= read -r tag; do
      [[ "$tag" =~ ^v(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)$ ]] || continue
      tagged=$(git rev-parse --verify "refs/tags/$tag^{commit}" 2>/dev/null) || continue
      stable_commits="${stable_commits}${tagged}"$'\n'
    done <<< "$releases"
    base=
    while IFS= read -r ancestor; do
      if printf '%s' "$stable_commits" | grep -Fxq "$ancestor"; then
        base=$ancestor
        break
      fi
    done < <(git rev-list --first-parent "$commit")

    printf '## What\047s changed\n\n'
    if [ -n "$base" ]; then
      commits=$(git rev-list --first-parent --reverse "$base..$commit")
    else
      commits=$(git rev-list --first-parent --reverse "$commit")
    fi
    if [ -z "$commits" ]; then
      printf 'No new commits since the previous stable release.\n\n'
    else
      while IFS= read -r revision; do
        [ -n "$revision" ] || continue
        subject=$(git show -s --format=%s "$revision")
        body=$(git show -s --format=%b "$revision")
        printf '### %s\n\n' "$subject"
        if [ -n "$body" ]; then printf '%s\n\n' "$body"; fi
      done <<< "$commits"
    fi
    printf '%s\n' "$candidate_marker_start"
    printf 'Release candidate for testing. This is not a stable release.\n\nBuild: %s\n\n' "$build"
    printf '%s\n' '- macOS: Apple Silicon; the installer is unsigned and not notarized.'
    printf '%s\n' '- Windows: x64 Full installer includes the Windows App SDK runtime; Lite requires it to be installed separately.'
    printf '%s\n' "$candidate_marker_end"
    ;;
  stable)
    [ "$#" -eq 3 ] || { echo 'Usage: release-notes.sh stable CANDIDATE_TAG NOTES_FILE' >&2; exit 1; }
    candidate=$2
    notes=$3
    [ -f "$notes" ] || { echo 'Candidate release notes are unavailable.' >&2; exit 1; }
    # Refuse malformed markers rather than silently discarding edited notes.
    awk -v start="$candidate_marker_start" -v end="$candidate_marker_end" '
      $0 == start { starts++; if (inside || ends) exit 2; inside=1; next }
      $0 == end { ends++; if (!inside) exit 2; inside=0; next }
      END { if (inside || starts != ends || starts > 1) exit 2 }
    ' "$notes" || { echo 'Candidate release metadata markers are invalid.' >&2; exit 1; }
    if grep -Fxq "$candidate_marker_start" "$notes"; then
      awk -v start="$candidate_marker_start" -v end="$candidate_marker_end" '
        $0 == start { inside=1; next }
        $0 == end { inside=0; next }
        !inside { print }
      ' "$notes"
    else
      # Candidates created before metadata markers used this exact opening line.
      awk 'NR == 1 && $0 == "Release candidate for testing. This is not a stable release." { next } { print }' "$notes"
    fi
    printf '\n## Release information\n\n'
    printf 'Stable release promoted from %s. These are the same installers that\n' "$candidate"
    printf 'were published with that candidate.\n\n'
    printf '%s\n' '- macOS: Apple Silicon; the installer is unsigned and not notarized.'
    printf '%s\n' '- Windows: x64 Full installer includes the Windows App SDK runtime; Lite requires it to be installed separately.'
    ;;
  *) echo 'Use release-notes.sh candidate or stable.' >&2; exit 1 ;;
esac
