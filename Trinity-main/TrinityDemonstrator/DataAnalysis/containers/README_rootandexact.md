# Building rootandexact.sif

`rootandexact.sif` is ROOT 6.30.04 (Ubuntu 22.04) with ExACT compiled in `/exact`. ExACT is
cloned during the build from the private repo `aotte6/Trinity` on github.gatech.edu (the
`exact/` folder of branch `main`), so the build has to log in to GitHub **as you**, over SSH.

Anyone in the group can build it. You need a one-time SSH setup (below), then you run
`build_rootandexact.sh`. **Do not build it with a plain `apptainer build`** - see
[Troubleshooting](#troubleshooting).

## One-time setup

1. **Make an SSH key without a passphrase** (skip this if you already have one on your
   github.gatech.edu account). The build cannot use an ssh-agent, so a key with a passphrase
   will not work.

   ```bash
   ssh-keygen -t ed25519 -N "" -f ~/.ssh/<keyname>
   ```

2. **Add the public key to GitHub**: on github.gatech.edu go to your profile picture ->
   Settings -> SSH and GPG keys -> New SSH key, and paste the contents of
   `~/.ssh/<keyname>.pub`.

3. **Add this entry to `~/.ssh/config`.** The `Host` line must be exactly
   `github.gatech.edu`, because that is the name the build connects to. Only the key file name
   is your own; nothing in the build depends on it.

   ```
   Host github.gatech.edu
     HostName github.gatech.edu
     User git
     IdentityFile ~/.ssh/<keyname>
     IdentitiesOnly yes
   ```

   ssh refuses a config that other people can write to and a key that other people can read,
   so set:

   ```bash
   chmod 700 ~/.ssh
   chmod 600 ~/.ssh/config ~/.ssh/<keyname>
   ```

4. **Record GitHub's host key** in `~/.ssh/known_hosts` by connecting once and answering
   `yes`:

   ```bash
   ssh -T git@github.gatech.edu
   ```

   It should answer `Hi <username>! You've successfully authenticated, but GitHub does not
   provide shell access.` The build checks the server against your `known_hosts` and never
   adds a host itself, so without this step it stops with "Host key verification failed".

5. **Check it works the way the build will use it** (no agent, no prompts). It should print
   one line ending in `refs/heads/main`:

   ```bash
   env -u SSH_AUTH_SOCK GIT_SSH_COMMAND="ssh -o BatchMode=yes" \
       git -C / ls-remote git@github.gatech.edu:aotte6/Trinity.git refs/heads/main
   ```

   (`git -C /` matters if you run it from inside `DataAnalysis/`: that folder has a broken old
   `.git` that makes git stop with `fatal: Invalid path '/storage'`.)

## Building

```bash
cd /projects/cos-lab-aotte6/cos-4a17118/Trinity/TrinityDemonstrator/DataAnalysis/containers
./build_rootandexact.sh                          # writes rootandexact_new.sif from main
./build_rootandexact.sh <output>.sif <branch>    # another output name and/or branch
```

It takes about 10 minutes. Before it starts, the script stops with a message if the output file
already exists (apptainer will not overwrite it), if your `~/.ssh/config` has no
`Host github.gatech.edu` entry, or if step 5 above fails.

The image is built from **GitHub**, not from the ExACT checkout in
`/data/TrinityLabComputer/Trinity/exact`. Commit and push ExACT changes before building, or they
will not be in the image.

The script runs this; use it only if you need to build by hand:

```bash
apptainer build --fakeroot --bind "$HOME/.ssh:/mnt:ro" \
    --build-arg BUILDER_HOME="$HOME" --build-arg TRINITY_BRANCH=main \
    rootandexact_new.sif rootandexact.def
```

## Putting the new image into use

Every analysis job runs `rootandexact.sif`, so check the new image and tell the group before
swapping it in. For example, check that ROOT starts and ExACT loads (it prints `(int) 0`):

```bash
apptainer exec rootandexact_new.sif root -l -b -q -e 'gSystem->Load("libExACT.so")'
```

Then keep the old image and move the new one into place:

```bash
mv rootandexact.sif rootandexact.sif.bak.<n>
mv rootandexact_new.sif rootandexact.sif
```

Scripts that bind `/data/TrinityLabComputer/Trinity/exact` over `/exact` (event cleaning,
EventGiFs, ...) keep using that checkout's library, not the one inside the image.

## Your key does not end up in the image

`build_rootandexact.sh` binds your `~/.ssh` read-only at `/mnt` for the build only. Inside the
build, ssh runs as root and looks in `/root/.ssh`, so the definition links `/root/.ssh` (for
`IdentityFile ~/.ssh/...` lines) and your own `$HOME/.ssh` path (for `IdentityFile` lines written
as full paths) to `/mnt`, clones the repo, and removes both links straight away. A finished image
has been checked: no key, `config` or `known_hosts` is anywhere in it, and `/mnt`, `/root` and
`/home` are as in the base image.

## Troubleshooting

The build log ends with these lines after **any** failure in the build, not only fakeroot
problems. Ignore them and read the lines above them:

```
INFO:    If error was from fakeroot, try --ignore-fakeroot-command and
INFO:      maybe use fakeroot inside the %post section ...
```

**`No ECDSA host key is known for github.gatech.edu and you have requested strict checking.` /
`Host key verification failed.`**

The build could not find github.gatech.edu in a `known_hosts` file. Either:

- it was started with a plain `apptainer build`, so your `~/.ssh` was never bound in. You can
  tell from the log: it shows `ln -s /mnt /nonexistent/.ssh` instead of your home directory.
  Build with `./build_rootandexact.sh`.
- or your `~/.ssh/known_hosts` does not have the host yet. Do setup step 4.

**`Permission denied (publickey)`**

GitHub did not accept a key. Check that the `Host` line in `~/.ssh/config` is exactly
`github.gatech.edu`, that the public key is on your GitHub account (step 2), and that the key
has no passphrase. Step 5 reproduces the build's login.

**`Bad owner or permissions on /root/.ssh/config`**

Your `~/.ssh/config` is writable by others. Run `chmod 600 ~/.ssh/config`.

**`<output>.sif already exists`**

Remove the old file or give `build_rootandexact.sh` another output name.
