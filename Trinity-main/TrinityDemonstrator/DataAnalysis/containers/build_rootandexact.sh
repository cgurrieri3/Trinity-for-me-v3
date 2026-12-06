#!/bin/bash
# build_rootandexact.sh [output.sif] [branch]
#
# Builds rootandexact.def. ExACT is cloned from github.gatech.edu over SSH as you, through the
# "Host github.gatech.edu" entry in your ~/.ssh/config (see README.md), so any user with that
# entry can build it whatever their key file is called. ~/.ssh is bound read-only at /mnt for the
# build only; the key never goes into the image.
# Writes rootandexact_new.sif by default: check it, then move it over rootandexact.sif yourself.

OUT=${1:-rootandexact_new.sif}
BRANCH=${2:-main}

cd "$(dirname "${BASH_SOURCE[0]}")" || exit 1

if [ -e "$OUT" ]; then
    echo "$OUT already exists - remove it or give another output name (apptainer will not overwrite it)"
    exit 1
fi

# Check the config entry works before the build spends ~10 min getting to the clone. The build
# has no ssh-agent, so the agent is left out here too: a key that needs a passphrase fails now.
# git runs from / because DataAnalysis/ holds a broken old .git that makes git stop.
if ! grep -qiE '^[[:space:]]*Host[[:space:]]+(.*[[:space:]])?github\.gatech\.edu([[:space:]]|$)' "$HOME/.ssh/config" 2> /dev/null; then
    echo "No 'Host github.gatech.edu' entry in ~/.ssh/config - add the one shown in README.md"
    exit 1
fi
if ! env -u SSH_AUTH_SOCK GIT_SSH_COMMAND="ssh -o BatchMode=yes -o StrictHostKeyChecking=yes" \
        git -C / ls-remote --exit-code git@github.gatech.edu:aotte6/Trinity.git "refs/heads/$BRANCH" > /dev/null; then
    echo "Cannot read branch $BRANCH of aotte6/Trinity through your ~/.ssh/config entry for github.gatech.edu."
    echo "Check the key is on your GitHub account and has no passphrase, and run"
    echo "'ssh -T git@github.gatech.edu' once to put the host in ~/.ssh/known_hosts."
    exit 1
fi

echo "Building $OUT from branch $BRANCH through your ~/.ssh/config entry for github.gatech.edu"
apptainer build --fakeroot --bind "$HOME/.ssh:/mnt:ro" \
    --build-arg BUILDER_HOME="$HOME" --build-arg TRINITY_BRANCH="$BRANCH" \
    "$OUT" rootandexact.def
