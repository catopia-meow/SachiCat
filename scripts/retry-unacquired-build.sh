#!/usr/bin/env bash
# Re-runs a failed build when GitHub never gave its jobs a machine
# ("The job was not acquired by Runner of type hosted"), which happens often for macOS.
# Called by .github/workflows/retry-build.yml. A build that started and failed is left alone.
#
# Needs GH_TOKEN, GITHUB_REPOSITORY and the RUN_* / HEAD_* variables below.
set -euo pipefail

: "${RUN_ID:?}" "${RUN_ATTEMPT:?}" "${HEAD_BRANCH:?}" "${HEAD_SHA:?}"

MAX_ATTEMPTS=2
repo="repos/$GITHUB_REPOSITORY"

# A job without a machine ends with no runner and no steps, after about 15 minutes.
counts=$(gh api "$repo/actions/runs/$RUN_ID/attempts/$RUN_ATTEMPT/jobs?per_page=100" --jq '
  [.jobs[] | select(.conclusion != "success" and .conclusion != "skipped" and .conclusion != "neutral")]
  | [length, (map(select((.runner_id // 0) == 0 and (.steps | length) == 0)) | length)] | @tsv')
read -r failed unacquired <<<"$counts"

if [ "$failed" -eq 0 ] || [ "$failed" -ne "$unacquired" ]; then
  echo "::notice::$failed job(s) did not pass, $unacquired of them for lack of a machine. Not retrying a real failure."
  exit 0
fi

if [ "$RUN_ATTEMPT" -ge "$MAX_ATTEMPTS" ]; then
  echo "::notice::No runner after $RUN_ATTEMPT attempts. See $GITHUB_SERVER_URL/$GITHUB_REPOSITORY/actions/runs/$RUN_ID"
  exit 0
fi

# Retry only a release tag that still points to this commit.
current=$(gh api "$repo/git/matching-refs/tags/$HEAD_BRANCH" --jq '.[].ref')
if ! grep -Fxq "refs/tags/$HEAD_BRANCH" <<<"$current"; then
  exit 0
fi
current=$(gh api "$repo/commits/tags/$HEAD_BRANCH" --jq .sha)
if [ "$current" != "$HEAD_SHA" ]; then
  echo "::notice::$HEAD_BRANCH has moved on, so this build is no longer needed."
  exit 0
fi

gh api -X POST "$repo/actions/runs/$RUN_ID/rerun-failed-jobs" >/dev/null
echo "Started attempt $((RUN_ATTEMPT + 1))."
