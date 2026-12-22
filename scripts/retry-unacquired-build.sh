#!/usr/bin/env bash
# Re-runs a failed build when GitHub never gave its jobs a machine
# ("The job was not acquired by Runner of type hosted"), which happens often for macOS.
# Called by .github/workflows/retry-build.yml. A build that started and failed is left alone.
#
# Needs GH_TOKEN, GITHUB_REPOSITORY and the RUN_* / HEAD_* variables below.
set -euo pipefail

: "${RUN_ID:?}" "${RUN_ATTEMPT:?}" "${RUN_EVENT:?}" "${HEAD_BRANCH:?}" "${HEAD_SHA:?}"

# With the waits below, 30 attempts cover about a day. GitHub refuses more than 50 re-runs.
MAX_ATTEMPTS=30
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
  echo "::error::GitHub gave this build no machine in $RUN_ATTEMPT attempts. Re-run the failed jobs by hand: $GITHUB_SERVER_URL/$GITHUB_REPOSITORY/actions/runs/$RUN_ID"
  exit 1
fi

wait_minutes=$((RUN_ATTEMPT * 5))
[ "$wait_minutes" -le 45 ] || wait_minutes=45
echo "No machine for attempt $RUN_ATTEMPT. Trying again in $wait_minutes minutes."
sleep "$((wait_minutes * 60))"

# Things may have changed during the wait: a re-run by hand, a newer commit, a merged pull request.
state=$(gh api "$repo/actions/runs/$RUN_ID" --jq '"\(.run_attempt) \(.status)"')
if [ "$state" != "$RUN_ATTEMPT completed" ]; then
  echo "::notice::The build was already started again."
  exit 0
fi

if [ "$RUN_EVENT" = pull_request ]; then
  current=$(gh api -X GET "$repo/pulls" -f state=open -f "head=$GITHUB_REPOSITORY_OWNER:$HEAD_BRANCH" --jq '.[0].head.sha // ""')
else
  # HEAD_BRANCH holds the tag's name when a tag was pushed. matching-refs answers [] for a deleted ref.
  current=$(for kind in heads tags; do
    found=$(gh api "$repo/git/matching-refs/$kind/$HEAD_BRANCH" --jq ".[] | select(.ref == \"refs/$kind/$HEAD_BRANCH\") | .ref")
    if [ -n "$found" ]; then
      gh api "$repo/commits/$kind/$HEAD_BRANCH" --jq .sha
      break
    fi
  done)
fi
if [ "$current" != "$HEAD_SHA" ]; then
  echo "::notice::$HEAD_BRANCH has moved on, so this build is no longer needed."
  exit 0
fi

gh api -X POST "$repo/actions/runs/$RUN_ID/rerun-failed-jobs" >/dev/null
echo "Started attempt $((RUN_ATTEMPT + 1))."
