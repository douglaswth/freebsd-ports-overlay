---
name: mirror-upstream-commit
description: Bring a landed FreeBSD ports commit into this overlay with git am, preserving the original author and author date. Use when a commit-hook or FreshPorts mail reports a commit to a maintained port, or when checking whether the overlay has fallen behind upstream.
allowed-tools: Bash(gh api *) Bash(fetch *) Bash(git *) Bash(grep *) Bash(diff *) Read Grep Glob AskUserQuestion
---

# Mirror an Upstream Commit

The authoritative copy of every port here is the FreeBSD ports tree. This repo
is where changes are prepared before submission and where upstream changes are
mirrored back. Mirroring uses `git am` so the original author and author date
survive and only the committer becomes the user.

Triggers: a commit-hook "A commit references this bug" mail; a FreshPorts
watch-list notification; or a periodic check for drift, which is the
mail-independent mode where the sharp edges live.

**Run each step as its own plain command, with the values written out, not as
one script with loops and variables.** Each command then reports its own failure
and can be matched against `allowed-tools` by itself. The exceptions are the
short pipes and `&&` pairs written in the steps, and Step 5's chain, which keeps
a dependent series from continuing past a failure.

## Step 1: Find what is missing

Per port, ask upstream for commits newer than the last one this repo has:

```sh
git log -1 --format='%aI' -- <category>/<port>
# <since>: that date plus one second, in UTC (e.g., 2026-12-08T20:04:58Z)
gh api 'repos/freebsd/freebsd-ports/commits?path=<category>/<port>&since=<since>' \
  --jq '.[] | "\(.sha[0:9]) \(.commit.author.date[0:10]) \(.commit.message|split("\n")[0])"'
```

**Most of what comes back is already mirrored.** GitHub's `since` filters on
**committer** date, which for a ports commit is routinely days later than the
author date the local mirror carries — so a commit you already have looks newer
than your own copy of it. Measured 2026-10-16: 16 of the 22 ports returned hits
and 14 of those were commits already present.

So match on **subject and author date** against local history before concluding
anything is new. A hit whose author date matches a local commit but whose subject
differs is usually a submission from here that landed with the committer's
changes; see Step 3a:

```sh
git log --date=short --pretty='%h %ad %an | %s' -- <category>/<port>
```

**Author date and commit date differ, and you must say which you are using.**
`0d01e25f7` was authored 2026-09-30 17:18:30Z and committed 2026-10-03
09:19:10Z. Quoting one as the other produced a confidently wrong timeline in the
one repo whose entire mirroring convention exists to keep the two apart.

## Step 2: Get the patch

GitHub serves any ports commit as a ready-made mbox:

```sh
fetch -qo - "https://github.com/freebsd/freebsd-ports/commit/<sha>.patch" | git am
```

**That endpoint returns 403 intermittently.** The same commit can succeed and
then be refused a minute later; it does not track patch size or file count, so
it has to be handled rather than assumed away. The piped form fails safely —
`git am` gets an empty stream — but any variant that writes to a file **must**
check the fetch succeeded, or it applies whatever patch was left there last:

```sh
fetch -qo <sha>.patch "https://github.com/freebsd/freebsd-ports/commit/<sha>.patch"
```

Go on only if it exited 0.

The fallback is a local clone of the ports tree:

```sh
git -C <ports-clone> format-patch -1 --stdout <sha> | git am
```

A patch touching anything this overlay does not carry, such as other ports or
the ports tree's own `UIDs`, `GIDs`, and category `Makefile`, can be filtered —
`git am` passes `--include` and `--exclude` through to `git apply`:

```sh
fetch -qo - "https://github.com/freebsd/freebsd-ports/commit/<sha>.patch" |
    git am --include='dns/rubygem-simpleidn/*'
```

Check the paths first, so you know whether a filter is needed at all:

```sh
grep -E '^(diff --git|new file|deleted file)' <sha>.patch
```

## Step 3: Order matters, and it is not hypothetical

**A patch only applies if the local file matches the context it was authored
against.** Upstream tree-wide sweeps — removing `# $FreeBSD$`, moving `WWW=`
into Makefiles, `USE_RUBY=yes` → `USES=ruby`, man pages to `share/man` — change
that context. So patches must be replayed in upstream **author-date order**, or
the port directory must first be synced to the state the patch expects.

`git am -3` does **not** rescue a mismatch here: the blobs named in the patch's
`index` lines are not in this repo's object store unless the ports tree has been
added as a remote and fetched. The one exception, a submission that landed with
the committer's changes, is Step 3a.

The ordering example, mirrored 2026-10-16: `0d01e25f7` ("fix Python library
linking") *creates* `www/mod_wsgi/files/patch-configure.ac`, and `6228cc78a`
(6.1.1) *modifies* that same file. Out of order, the second fails on a file that
does not exist yet. They landed as `d4319e0` and `bf770f8`, in that order.

## Step 3a: A submission that landed with the committer's changes

When a commit prepared here was submitted upstream and the committer changed it
before landing it, the overlay's own commit was built on the same starting state
as the upstream patch, so the blobs the patch starts from *are* here, and
`git am -3` can merge it. Step 1 shows this case as an upstream commit carrying
a local commit's author date under a different subject, the committer's.

Check the id before the `..` on the `index` line of each file under
`<category>/<port>/`, skipping the all-zero ones that new files carry:

```sh
git cat-file -e <blob> && echo present
```

A missing one means another upstream commit to the port landed in between, and
Step 3's ordering rule applies instead. When all are present, Step 4's
`git apply --check` failing is expected; this check takes its place.

`git am -3 --include='<category>/<port>/*' <sha>.patch` then falls back to a
three-way merge. `--include` leaves out the ports tree's own files, such as
`UIDs`, `GIDs`, and the category `Makefile`, whose starting blobs aren't here.

**When the merge is clean, `git am` commits straight away and never stops.**
Run Step 6's comparison on the new commit, since a file that merged cleanly can
still hold an overlay change the committer dropped. On a mismatch, write
upstream's copy over the file:

```sh
gh api -H 'Accept: application/vnd.github.raw+json' \
  'repos/freebsd/freebsd-ports/contents/<category>/<port>/<file>?ref=<sha>' > <category>/<port>/<file>
```

Go on only if it exited 0, since a failed request writes its error message over
the file. If upstream doesn't have the file, `git rm` it instead; if only the
mode differs, `chmod` it. Then `git add <category>/<port> && git commit --amend
--no-edit`, which keeps the author, the author date and upstream's message, and
run Step 6's comparison again.

**When it conflicts, `git am` stops.** Resolve each conflict by taking
upstream's side, since the mirror has to match upstream. Then run Step 6's
comparison while it is still stopped, for the same reason, and continue only
when every file matches:

```sh
git restore --theirs <category>/<port>/<file> && git add <category>/<port>/<file>
# Step 6's comparison, against <sha>
git am --continue
```

The result is one commit with upstream's message and trailers, changing only
what the committer changed relative to the submitted version. If the committer
landed it unchanged, `git am -3` prints "No changes -- Patch already applied."
and exits 0 without a commit, so upstream's message is never recorded; that is
the same outcome as gitea-cli 2.1.0 (`e30c0194e243`), whose files matched the
overlay's `f4e5d4e` and which was left as it was.

Worked example, 2026-12-03: upstream `719a9f6c3105`, py-unidecode 1.4.0 as
committed by Yusuf Yaman (nxjoseph@) with a PEP 517 build switch and unittest
support, on top of the overlay's `66eb9a1`. The Makefile conflicted and was
taken from upstream; the distinfo already matched upstream, so only the Makefile
changed. It landed as `249ced8`. The same day, `e52a167a7c74` (rubygem-adsf
1.5.3, whose committer also updated `WWW`) merged cleanly on top of `7bcd9fd`
and landed as `071ea4d` without stopping; Step 6 then found all three files
byte-identical to upstream.

Step 6's last paragraph, on `UIDs` and `GIDs`, still applies. Do it only after
`git am` has finished: amending while it is stopped changes the commit before
this one.

## Step 4: Preflight

Two properties gate the operation, and `git apply --check` tests only one of
them:

```sh
git status --porcelain            # must be empty of staged changes
git apply --check <sha>.patch     # writes nothing
```

`git am` **refuses outright on a dirty index** — `fatal: Dirty index: cannot
apply patches` — so a clean `apply --check` on a repo with staged work still
fails at the `am`. Check both. If Step 2 filters the patch, give
`git apply --check` here and each `git am` in Step 5 the same `--include`.

Only the **first** patch of a dependent pair can be `apply --check`ed; the
second's context does not exist until the first lands. So for a series: check,
apply, check the next, apply.

## Step 5: Apply

Apply a dependent series as **one** `&&`-chained command rather than separate
calls, so a failure stops the series instead of stranding the later patches
against a tree the earlier ones never reached:

```sh
git am <first>.patch && git am <second>.patch
```

If a patch other than the last adds or changes a user or group that has lines
in this repo's `UIDs` or `GIDs`, end the chain at that patch. Once it has
applied, remove the lines as Step 6's last paragraph says, then start a new
chain with the patches after it.

Whitespace warnings from `git am` on a patch that adds a `files/patch-*` are
normal: the embedded patch's own context lines carry trailing whitespace
upstream too.

If an `am` fails partway, the session is left mid-`am`. `git am --abort` is a
stop-and-ask, not a default — recover from the actual state first
(`git status`, `.git/rebase-apply`).

## Step 6: Verify the content, not just the application

**A clean `git am` proves the patch applied, not that the result matches
upstream.** Compare the port directory with upstream's at the commit you
mirrored, by mode, blob ID and path. No output from the second command means
every file matches and neither side has an extra one. `<tmp>` is a temporary
directory outside this repository:

```sh
gh api 'repos/freebsd/freebsd-ports/git/trees/<sha>:<category>/<port>?recursive=1' \
  --jq '.tree[] | select(.type == "blob") | "\(.mode) \(.sha) \(.path)"' > <tmp>/up.list
git -C <category>/<port> ls-files --format='%(objectmode) %(objectname) %(path)' \
  | diff - <tmp>/up.list
```

`git ls-files` reads the index, so this also works while `git am` is stopped,
once the resolved files are added.

Ask for the port's own tree, as above, not the whole commit's: the ports tree is
too big for one listing, which GitHub returns truncated and empty of the port.

Byte-identical across the whole directory is what settles it. This matters most
where the local file has diverged from upstream for a reason — a clean apply on
a structurally different file can land the intended content twice, or in the
wrong place.

**If the commit adds or changes the port's user or group in the ports tree,
remove its lines from `UIDs` and `GIDs` at this repo's root, and delete a file
that has no lines left.** Do this even when the port landed unchanged. A line
left behind with the same ID replaces the tree's, so if the tree's line changes
later, builds from here use the old one and `rake diff` puts it in the patch.
Put the removal in the mirrored commit: stage it (`git rm` a file with no lines
left, `git add` one that keeps some), then run `git commit --amend --no-edit`.
That works only while the mirrored commit is the newest one and hasn't been
pushed, so in a series, do it before applying the next patch, as Step 5 says.
If the commit has been pushed, or the port landed unchanged and there is no
mirrored commit, the removal is a commit of its own.

## Step 7: CI on push

Caronade derives the affected ports from each commit's **changed file paths** —
the first two segments of any added or modified path at least three deep. Jobs
are generated per commit, on the queues in `default_queues`.

So every mirrored commit generates jobs, and **mirroring in bulk matches en
masse**. Upstream commits have already been built by the FreeBSD cluster, so
there is nothing for CI to add. Before a bulk import, either disable the webhook
for the duration or put `CI: no` in the messages — the tag must start its line,
and is matched case-insensitively with `no` tested before `yes`.

A bulk import pushed in one go also runs into Gitea's limit: it sends caronade
only the newest five commits of a push, so with CI wanted, commits that need a
job must be among the newest five of a push (this repo's `CLAUDE.md`,
"Caronade CI", has the batching command).

Measured on the 2026-10-16 push of four commits: two builds, one per
port-touching commit, each with a `14.4/amd64` and a `portlint` job; the two
root-level-only commits generated nothing. For one or two commits that is cheap
enough to leave alone — ask the user rather than deciding, since rewriting an
upstream message to insert `CI: no` is a change to the thing being mirrored.

Expect one spurious `portlint` warning on a mirrored commit that sets
`PORTREVISION`: caronade's recipe runs `portlint -A` unconditionally, and new-port
mode objects to `PORTREVISION` on principle. The Rakefile picks `-C`/`-A` by
whether the port exists in `githead`; caronade's recipe does not.

## Never hand-edit instead

Mirroring is `git am` precisely so authorship survives. Hand-applying an
upstream change makes the user the author of someone else's work, and the commit
then misreports who wrote it. If a patch will not apply, fix the ordering or
sync the directory — do not retype the change.

Mirrored commits also keep upstream's own trailers (`PR:`, `Submitted by:`,
`Reviewed by:`, `Approved by:`) exactly as they came. **Never add
`Co-Authored-By: Claude` or `Claude-Session`** — see this repo's `CLAUDE.md`;
those would leak into an upstream submission.

## Common Mistakes

- **Treating `gh api … since=<author date>` results as new commits.** `since`
  filters on committer date; match subject and author date against local history.
- **Writing the patch to a file without checking the fetch.** A 403 leaves the
  previous patch in place and you apply that instead.
- **Reaching for `git am -3` when a patch conflicts.** The index blobs are
  usually not in this object store; the problem is ordering or context, not
  merge strategy. The exception is a submission that landed with the
  committer's changes, whose starting blobs are here (Step 3a): check with
  `git cat-file -e` first.
- **Concluding a mirror is correct because `git am` exited 0.** Compare against
  upstream's blobs.
- **Mirroring a dependent pair in message order rather than author-date order.**
  Check which commit creates a file the other modifies.
- **Splitting a dependent series across separate tool calls.** A later patch
  can then be applied after an earlier one failed, against a tree the earlier
  one never reached. One `&&`-chained command stops at the first failure. The
  exception is the stop Step 5 describes, for `UIDs` and `GIDs` lines.
- **Building a conclusion from output sliced with `head`/`tail`.** And an empty
  `grep` cannot distinguish "absent" from "the command died" — check the exit
  status alongside filtered output.
