#!/usr/bin/env bash
# Push priority decks submitted through the game server to the `priority-deck-submissions` branch.
#
# usage: push_priority_submissions.sh <clone> <submissions_dir> [remote]
#
#   clone            a DEDICATED git clone of the commander repository (its checkout is switched to the
#                    submissions branch; do not use your working clone)
#   submissions_dir  the servatrice.ini [priority_decks] submissions_path
#   remote           git remote to push to (default: commander)
#
# New *.txt files are copied into docs/priority-decks/, committed with a plain message and pushed to
# `priority-deck-submissions` on the remote. Only after the push succeeds are the files removed from
# submissions_dir. Idempotent: no new files means nothing happens; a file already on the branch is just
# removed from submissions_dir. Never pushes to any other branch and never force-pushes. If the push is
# rejected it fetches, merges the remote branch and retries once. Uses whatever git credentials the host
# already has (deploy key, credential manager); it creates none. Runs under Git Bash on Windows.
set -u

BRANCH="priority-deck-submissions"
BASE_BRANCH="${PRIORITY_BASE_BRANCH:-commander-rules}"
DEST_REL="docs/priority-decks"

if [ $# -lt 2 ]; then
    echo "usage: $0 <clone> <submissions_dir> [remote]" >&2
    exit 2
fi
CLONE="$1"
SUBS="$2"
REMOTE="${3:-commander}"

[ -d "$SUBS" ] || { echo "no submissions directory: $SUBS"; exit 0; }
git -C "$CLONE" rev-parse --git-dir >/dev/null 2>&1 || { echo "not a git clone: $CLONE" >&2; exit 2; }

# Collect finished submissions (the server writes *.tmp first and renames, so *.txt is complete).
shopt -s nullglob
files=("$SUBS"/*.txt)
shopt -u nullglob
if [ ${#files[@]} -eq 0 ]; then
    exit 0
fi

g() { git -C "$CLONE" "$@"; }

GITDIR="$(g rev-parse --absolute-git-dir)"
LOCK="$GITDIR/priority-submissions.lock"
if ! mkdir "$LOCK" 2>/dev/null; then
    echo "another run holds $LOCK; skipping" >&2
    exit 0
fi
trap 'rmdir "$LOCK" 2>/dev/null' EXIT

if [ -n "$(g status --porcelain --untracked-files=no)" ]; then
    echo "clone has uncommitted changes; use a dedicated clone: $CLONE" >&2
    exit 1
fi

g fetch --quiet "$REMOTE" || { echo "fetch failed" >&2; exit 1; }
if g rev-parse --verify --quiet "refs/remotes/$REMOTE/$BRANCH" >/dev/null; then
    g checkout --quiet -B "$BRANCH" "refs/remotes/$REMOTE/$BRANCH" || exit 1
elif g rev-parse --verify --quiet "refs/remotes/$REMOTE/$BASE_BRANCH" >/dev/null; then
    g checkout --quiet -B "$BRANCH" "refs/remotes/$REMOTE/$BASE_BRANCH" || exit 1
else
    echo "remote $REMOTE has neither $BRANCH nor $BASE_BRANCH" >&2
    exit 1
fi

mkdir -p "$CLONE/$DEST_REL"
added=0
consumed=()   # sources to delete once everything is safely on the remote
for f in "${files[@]}"; do
    name="$(basename "$f")"
    dest="$CLONE/$DEST_REL/$name"
    if [ -e "$dest" ]; then
        if cmp -s "$f" "$dest"; then
            consumed+=("$f")      # already on the branch
            continue
        fi
        # Same name, different content: keep both.
        stem="${name%.txt}"
        n=2
        while [ -e "$CLONE/$DEST_REL/$stem-$n.txt" ]; do n=$((n + 1)); done
        dest="$CLONE/$DEST_REL/$stem-$n.txt"
    fi
    cp "$f" "$dest" || exit 1
    g add -- "$DEST_REL/$(basename "$dest")"
    consumed+=("$f")
    added=$((added + 1))
done

if [ "$added" -gt 0 ]; then
    g -c user.name="${GIT_AUTHOR_NAME:-Priority deck submissions}" \
      -c user.email="${GIT_AUTHOR_EMAIL:-priority-decks@users.noreply.github.com}" \
      commit --quiet -m "Add $added priority deck submission(s) from the game server" || exit 1

    # An explicit refspec to the one branch; never anything else, never --force.
    push() { g push --quiet "$REMOTE" "refs/heads/$BRANCH:refs/heads/$BRANCH"; }
    if ! push; then
        echo "push rejected; fetching and merging, then retrying once" >&2
        g fetch --quiet "$REMOTE" || exit 1
        if g rev-parse --verify --quiet "refs/remotes/$REMOTE/$BRANCH" >/dev/null; then
            if ! g -c user.name="Priority deck submissions" -c user.email="priority-decks@users.noreply.github.com" \
                 merge --quiet --no-edit "refs/remotes/$REMOTE/$BRANCH"; then
                g merge --abort 2>/dev/null
                echo "merge failed; submissions kept in $SUBS" >&2
                exit 1
            fi
        fi
        push || { echo "push failed again; submissions kept in $SUBS" >&2; exit 1; }
    fi
    echo "pushed $added submission(s) to $REMOTE/$BRANCH"
fi

for f in "${consumed[@]}"; do
    rm -f -- "$f"
done
exit 0
