# FreeBSD Ports Overlay

Working copy of the FreeBSD ports maintained upstream by
`douglas@douglasthrift.net`, on `master`. Changes to ports that someone else
maintains are prepared here too, on branches of their own (see "Other
maintainers' ports"). The authoritative copy of every port here is the
FreeBSD ports tree; this repo is where changes are prepared before they are
submitted, and where upstream changes are mirrored back.

**This repository is public, so nothing in it names the user's own tools or
setup — shell helpers, how keys are unlocked, how commits get signed.** Commands
written here are the ones any contributor could run (`git`, `rake`, `poudriere`,
`portlint`, `bugzilla`); the rest is the user's own and stays in their own
instructions.

## Commit messages

**Never add `Co-Authored-By: Claude ...` or `Claude-Session: ...` trailers to
commits in this repo.** Commits here follow FreeBSD ports conventions and their
content feeds patches submitted upstream via Bugzilla; a Claude trailer is both
off-convention and would leak into an upstream submission. This overrides any
default commit-message template.

The trailers that do belong are FreeBSD's, and only when they came from the
upstream commit being mirrored:

    PR:		123456
    Submitted by:	Some Contributor <contributor@example.com>
    Reviewed by:	Some Committer <committer@example.com>
    Approved by:	Douglas Thrift <douglas@douglasthrift.net> (maintainer)
    Approved by:	portmgr (blanket)

## Referring to bugs and attachments

**In anything written to the user, a Bugzilla bug or attachment is a Markdown
link, not a bare number** — `[bug 299978](https://bugs.freebsd.org/bugzilla/show_bug.cgi?id=299978)`,
`[attachment 276374](https://bugs.freebsd.org/bugzilla/attachment.cgi?id=276374)`.
Not in Bugzilla comments themselves, which render as plain text: there the
number alone is the convention, and Bugzilla links it.

**In a Bugzilla report or comment, address a person by the first name Bugzilla
shows for them, not by their login:** "Jane,", not "jdoe@,". Keep to what is
being asked and what the submitter can offer, and leave out phrases that
describe their work for them, such as "thank you for looking after it".

## Mirroring upstream commits

Upstream changes are brought in with `git am`, not by hand-editing, so the
original author and author date are preserved and only the committer becomes
the user. GitHub serves any ports commit as a ready-made mbox:

```sh
fetch -qo - https://github.com/freebsd/freebsd-ports/commit/<sha>.patch | git am
```

A patch that touches ports outside this overlay can be filtered — `git am`
passes `--include` and `--exclude` through to `git apply`:

```sh
fetch -qo - https://github.com/freebsd/freebsd-ports/commit/<sha>.patch |
    git am --include='dns/rubygem-simpleidn/*'
```

GitHub's `.patch` endpoint returns 403 intermittently. The same commit can
succeed and then be refused a minute later, and it does not track patch size or
file count, so it has to be handled rather than assumed away. The piped form
above fails safely (`git am` gets an empty stream), but any variant that writes
to a file must check the fetch succeeded, or it will apply whatever patch was
left there last. The fallback is to generate the patch from a local clone of
the ports tree:

```sh
git -C <ports-clone> format-patch -1 --stdout <sha> | git am
```

**A patch only applies if the local file matches the context it was authored
against.** Upstream tree-wide sweeps (removing `# $FreeBSD$`, moving `WWW=` into
Makefiles, `USE_RUBY=yes` → `USES=ruby`, man pages to `share/man`) change that
context, so patches must be replayed in upstream author-date order, or the port
directory must first be synced to the state the patch expects. `git am -3` does
not rescue a mismatch here: the blobs named in the patch's `index` lines are not
in this repo's object store unless the ports tree has been fetched as a remote.
The exception is a commit submitted from here that the committer changed before
landing it, whose starting blobs are here; the mirror-upstream-commit skill's
Step 3a covers it.

Finding the commits that touch a given port:

```sh
gh api "repos/freebsd/freebsd-ports/commits?path=dns/rubygem-simpleidn&since=<iso8601>" \
  --jq '.[] | "\(.sha[0:9]) \(.commit.author.date[0:10]) \(.commit.message|split("\n")[0])"'
```

## Other maintainers' ports

A change to a port someone else maintains is prepared here as well, so it gets
the same duplicate check, tests, and `rake diff[patch]` attachment as any
other. It never goes on `master`, which holds only the ports maintained from
here; it gets a branch named for the port and the change. The branch's first
commit copies the port unchanged from the ports tree, naming the ports commit
it was copied at, with `CI: no`, so that the next commit holds only the change.
`sysutils/ocijail` on `ocijail-workdir` shows the layout: `750fb19` copies the
port, and `4e65f18` adds the fix.

The port skills (`add-port`, `update-port`, `review-port-pr`, and
`mirror-upstream-commit`) are written for ports on `master`, but
`update-port`'s steps apply to a branch port too, apart from those only a new
version needs: reading the release notes, `set-version`, `makesum` and the
check against upstream's published hash, the requirement-floor check, and the
versions and release notes in the reviewer's brief. The bug's title names the
fix, not "Update to X.Y". The port's own maintainer, named on its `MAINTAINER`
line, is the one who approves the change.

If the port changes in the ports tree after the copy commit, `rake diff[patch]`
would undo that change. Bring the upstream commit onto the branch with
`git am -3`, as under "Mirroring upstream commits", and add `CI: no` to its
message, as for any mirrored commit. `-3` works here because the copy commit
holds the blobs the upstream patch names. The newest commit touching the port
is then the upstream one, so name the fix when making the patch:
`rake 'diff[patch,<fix commit>]'`.

Push the branch by name: `git push origin <branch>`, or, when splitting a push
as under "Caronade CI", `git push origin <sha>:refs/heads/<branch>` (git needs
the `refs/heads/` until the branch exists on the remote). Never push it to
`master`. Caronade builds branch pushes too. Every `rake` task reads the files
as they are on disk, so on a branch, `rake testport` and `rake diff` see a port
maintained from here as it was when the branch left `master`. Switch back to
`master` before testing or diffing one.

When the fault is in the software rather than in the port's own files, the fix
also goes to the software's own project. The ocijail fix went to
`dfr/ocijail` on GitHub as pull request 42, and the branch carries it as
`files/patch-*` until a release includes it.

## Updates on hold

- `sysutils/psmisc` stays at 22.16: newer versions are more Linux-specific.

## Caronade CI

**Offer the push in the same message as each commit, saying which of the
commits it carries will get caronade jobs.** Pushing is the user's call, but a
commit that is never offered has nothing to prompt the push, and only the push
starts the CI that checks it. When several ports are being updated together,
offer it once, with the last commit.

A Gitea push webhook on this repository drives caronade, which derives the
affected ports from each commit's **changed file paths** — the first two
segments of any added or modified path at least three deep, so a commit
touching `www/mod_wsgi/Makefile` generates a job for `www/mod_wsgi`. Commit
subjects are never consulted, whatever caronade's own README says. A commit
that touches only root-level files, this one included, generates nothing.

**Every commit that needs a job must be among the newest five of its push.**
Gitea cuts the commit list of a push to `[ui] FEED_MAX_COMMIT_NUM`, 5 by
default and unset on this server, before it notifies webhooks
(`services/repository/push.go`), and the list is newest first. Commits that
need no build (root-level files only, or `CI: no`) still take up places, but
losing them costs nothing; a dropped commit that needed a build gets no job and
no error. So when a push holds more than five, split it oldest first so each
batch ends with a commit that needs CI in its last five, naming its newest
commit: `git push origin <sha>:master`. Observed 2026-12-02: six commits, one
of them root-level only, built four ports, and `converters/py-unidecode`'s, the
oldest, had no job until its push was replayed.

**To run a commit's jobs again, replay its push.** caronade can't re-run a job,
and Gitea redelivers a webhook only from the repository's settings page. Check
`jls` first: a jail left behind by a failed build makes every later build fail
with "jail already running". Then take the `PushEvent` from an earlier job's
`https://caronade.douglasthrift.net/logs/<job id>/jobdata.v1.json` and replace
its commit with the one to rebuild: `id`, `message` and `url`, and `added`,
`modified` and `removed` from `git diff-tree --no-commit-id -r --name-status
<sha>`. Set `after` to the sha and `total_commits` to 1, and restore what
caronade trims when it saves the event: `repository.clone_url`,
`repository.default_branch` and `repository.id`. POST it to
`https://caronade.douglasthrift.net/` with `Content-Type: application/json`,
`X-GitHub-Event: push` (caronade reads GitHub's header names, which Gitea also
sends) and `X-Hub-Signature-256: sha256=<HMAC-SHA256 of the body, keyed with
the webhook's secret>`. Replay one commit at a time, so that
each replay builds only that commit's ports.

**But `.claude/skills/<name>/SKILL.md` is three deep, so a skill change does
generate a job — for the non-existent port `.claude/skills`, which fails.**
Observed 2026-10-19: pushing three commits, two of which touched
`.claude/skills/`, produced two builds whose `portlint` job died with
`portlint -A repo.git/.claude/skills` → `Makefile: No such file or directory`,
and whose jail job failed the same way.

This is not configurable. `getAffectedPorts` takes the first two segments of any
path more than two deep and passes them through `isSafePortName`, whose pattern
is `^[A-Za-z0-9_.+-]+/[A-Za-z0-9_.+-]+$` — the character class admits `.`, so a
leading-dot directory is accepted as a category. The only path-related setting in
caronade's config is each queue's `path_match`, an *inclusion* filter defaulting
to `^$`, so nothing can express "ignore dotfile directories". A one-line fix
belongs upstream at `codeberg.org/decke/caronade` (ports-mgmt/caronade,
`decke@FreeBSD.org`); no FreeBSD category begins with a dot.

**So put `CI: no` in any commit that touches `.claude/`, and do not bundle such
a change with one that needs CI.** The conflict is narrow and specific: a commit
carrying both a port change and a skill change generates the port's job *and* a
doomed `.claude/skills` job, and `CI: no` would suppress the one you want. That
is the only mechanical reason to split. A skill change shares a commit happily
with anything that needs no build of its own — a lockfile, the Rakefile, these
docs — and bundling is better when they are one piece of work, such as a
dependency update together with what was learned making it. The tag works
because `path_match` defaults to a pattern that never matches a real path, so no
queue can bypass it.

Jobs are generated per commit, on the queues listed under `default_queues`. That
setting lives in caronade's own config on the CI host, at
`/usr/local/etc/caronade/caronade.yaml` — root-owned, and generated from the
configuration-management repo, not a file in this repository. A line `CI: no` in
the commit message keeps caronade from building anything; `CI: yes` forces all
queues. With neither, the default applies. A change that will be submitted needs
`CI: yes`, since the default queues cover only the newest release on amd64. The
tag has to start its line, and is matched case-insensitively with `no` tested
before `yes`, so any `ci:` line containing "no" anywhere counts as no. A
`CI: no` commit that adds or modifies a path at least three deep still gets an
entry in caronade's list, with no builds, that stays marked as waiting. Nothing
is queued for it, so don't wait for it to finish.

Every mirrored upstream commit touches a port directory, so **mirroring in bulk
will match en masse** and queue a job per commit per default queue. Before any
bulk import, either disable the webhook for the duration or add `CI: no` to the
messages. Upstream commits have already been built by the FreeBSD cluster, so
there is nothing for CI to add.

## Rakefile

`rake` targets for working on ports. Note the Rakefile shells out to
`poudriere ports -l -q` at load time, so every target needs poudriere installed.

- `rake` / `rake update_githead` — create or update the `githead` poudriere ports tree.
  It updates only when the tree's timestamp in `poudriere ports -l -q` is before
  today, so check that timestamp before asking the user to run it: any
  `rake testport`, `portlint`, `diff` or `makepatch` since midnight has already
  done it.
- `rake register_overlay` — register this working copy as a poudriere ports tree
  named `overlay`, via `poudriere ports -c -m null -M <repo> -f none`. `-m null`
  means poudriere registers the directory without creating or populating it, and
  `-f none` is required or the create errors on the directory already existing.
- `rake testport[jailname,@flavor,-flags]` — `poudriere testport -b latest
  -p githead -O overlay`. `-O` takes a registered tree *name*, not a path, and
  poudriere nullfs-mounts it over the base tree, resolving ports through it
  first (`common.sh:874-875`, `:2310-2313`). So the build reads this working
  copy directly. `githead` stays as the base tree — it supplies `Mk/`, the
  dependencies and every port not carried here.

  `-b latest` prefetches binary packages for the dependencies rather than
  building them, matching the cron bulk builds configured outside this repo and
  caronade's own `poudriere.mk`. Without it a single port update rebuilds its
  whole dependency tree from source.

  The arguments are all optional and go in any order, told apart by their
  first character. One starting with `@` is the flavor, spelled as poudriere
  writes it after the origin, so `rake 'testport[@py311]'` tests
  `<origin>@py311` on this host's jail. Any starting with `-` is passed on to
  `poudriere testport` after the rest, so `rake 'testport[-i]'` opens a shell
  in the jail once the port is built and `rake 'testport[<jail>,-c]'` runs
  `make config` first; a flag that takes a value has it attached, as in `-J4`.
  The one left is the jail, which defaults to the one matching this host's
  version and architecture. A second flavor or a second jail is an error, and
  a jail whose name starts with `-` or `@` cannot be passed.

  This replaced copying the port's files into the root-owned `githead` with
  `sudo cp`, which is why `testport` now needs only one `sudo`, for the build
  itself. Removing that one would mean `poudriered`, and it is not worth it yet:
  `poudriere queue` is the client and takes `bulk` and `testport`, but the man
  page has said EXPERIMENTAL since 2018-03-08, and `write_usock` is `nc -U` with
  a heredoc that never reads a reply — so you get no build output, which is most
  of what `testport` is for.
- `rake diff[tree,patch,commit]` — what this port changes relative to the ports
  tree, which is what a PR attaches. Defaults to `githead`; `rake diff[default]`
  uses `/usr/ports`. For a new port it includes the port's `SUBDIR` line in the
  category Makefile, inserted in byte order, which is how 59 of the 62 category
  Makefiles were sorted when this was written.

  **When a port adds or changes a user or group, the lines for it go in `UIDs`
  and `GIDs` files at this repo's root**, which hold only lines the tree lacks.
  `-O` overlays port directories alone, so without them `testport` fails at
  stage for a new name ("Cannot find any information about group"), and tests
  the tree's old line for a changed one. The configuration-management repo's
  `poudriere` module installs `githead-make.conf`, which gives the build one
  list merged from these files and the tree's. Caronade's own recipe copies
  only port directories and `Mk/`, so the queues use one from that repo's
  `caronade` module, which merges them too. `rake diff` puts the lines for the
  port's `USERS` and `GROUPS` into the tree's files: a new one replaces its
  ID's `# free:` comment, or goes before the first higher ID. All three treat a
  name the tree already has the same way: the line here is used if the ID is
  the same, and the tree's if it isn't, so a change of ID is neither tested nor
  put in the patch. Remove the root entries once the change lands upstream (the
  mirror-upstream-commit skill, Step 6). `MOVED` and `UPDATING` entries are
  left to the committer.

  The output is in exactly the form `git format-patch` would give: the mail
  header of the latest commit touching the port (author, date, message), the
  diffstat, the diff, and the git version signature. So it applies with `git am`
  and keeps the author. The one difference is that any line starting `CI:`, in
  either case, is left out of the message, since it is for caronade. A `commit`
  argument names a different commit for the header, for when the change spans
  several here. While the port has uncommitted changes the header would describe
  a commit the diff does not match, so `rake diff` leaves it out and says so on
  stderr.

  `rake diff[patch]` writes that to `<PKGNAME>.diff` at the repo root, which
  `.gitignore` covers, and refuses to run while the port has uncommitted
  changes. Plain `rake diff` prints it, colored the way `git diff` would be —
  git's own `color.diff`/`color.ui` decide, via `git config --get-colorbool`,
  since git itself only ever sees the task's pipe.

  Both sides are added with `git add` from where they sit on disk into separate
  indexes of a throwaway repository in a temp directory, and the two trees are
  diffed — the same code path format-patch uses, so `--stat=72 --summary`
  reproduces its diffstat byte for byte. Nothing is copied into the ports tree,
  nothing is committed, and no `sudo` is involved. Because git reads the files
  itself, file modes and symlinks come through. `git diff --no-index`, which
  this replaced, cannot produce the diffstat: its paths are absolute, and the
  stat abbreviates them.

  **It follows `.gitignore`** — a leftover `work-*` directory or a `.orig` copy
  from `rake makepatch` stays out of the patch. The files compared are those
  `git ls-files --cached --others --exclude-standard` reports, plus all of the
  tree's own files so deletions still show.

  **`git diff` in this repo does not answer the same question.** It compares
  against this repo's own history, so once a change is committed here it shows
  nothing, and it never shows what differs from what FreeBSD ships. The
  Porter's Handbook's `git diff --staged` assumes you are working inside a
  ports tree checkout; this repo is an overlay.
  `PKGNAME` is resolved against the tree being diffed, since it depends on
  `Mk/` — `PYTHON_PKGNAMEPREFIX` and friends come from there.
- `rake portlint` — `portlint -C` for existing ports, `-A` for new ones. Which
  flag it picks comes from whether the port's `Makefile` exists in `githead`;
  the lint itself runs against this working copy, nothing is copied anywhere.
- `rake portclippy` — `portclippy`, which checks variable **order** against the
  handbook's `order` chapter. Not redundant with `portlint`, and the two do not
  agree: `security/py-SecretStorage` is clean under `portclippy` while
  `portlint` wants `RUN_DEPENDS` earlier. Treat neither as authoritative over
  the other. Most ports here currently fail it.
- `rake portfmt` — `portfmt -i`, formatting the Makefile in place.
- `rake makesum`, `rake distclean`
- `rake makepatch` — regenerate `files/patch-*` from `.orig` copies under
  `WRKDIR`, via `make makepatch`.

  **Three different things share the word "patch" here.** `rake diff[patch]`
  writes the single `<PKGNAME>.diff` a PR attaches, patching the *ports tree*.
  `files/patch-*` ship inside the port and patch the *software*, and
  `make makepatch` is what generates them. They are unrelated artifacts.

  The underlying `make makepatch` **never fetches** — it regenerates patches
  from `.orig` copies already under `WRKDIR` — so the task needs no `DISTDIR`
  override, unlike `makesum`. `WRKDIR` and `PATCHDIR` resolve inside this
  working copy whichever tree `PORTSDIR` names, verified identical under both.
  The one thing it takes from the tree is `SCRIPTSDIR`'s `smart_makepatch.sh`,
  which decides patch naming and whitespace handling — hence `with_portsdir`,
  and hence the `rake` task carrying an `update_githead` prerequisite that the
  `make` target itself has none of. That is a uniformity fix rather than a
  correctness one: bare `make makepatch` in a port directory works, and the two
  trees' copies of the script were byte-identical when this was written.
- `rake md5` / `sha1` / `sha256` / `sha512` — sums of the fetched distfiles, for
  checking one against the hash **upstream publishes**. Not for `distinfo`:
  `CHECKSUM_ALGORITHMS` is `sha256` alone and `rake makesum` writes it. The set
  tracks what projects publish, which is why it spans four algorithms and not
  the dozen `/sbin` offers — nothing publishes `sha384`, `rmd160` or `skein*`.

`portlint` and `diff` set `PORTSDIR` to the `githead` tree for the commands they
run, via the `with_portsdir` helper. It matters because `PORTSDIR` otherwise
defaults to `/usr/ports`, which nothing here manages and which can be days
behind — and `portlint` reads `MOVED`, `UIDs`, `GIDs` and `Mk/Uses/*.mk` out of
it, so rename and removal checks were being made against a stale copy. The
helper sets and restores the variable around the call rather than prefixing the
command, so `rake` still echoes `portlint -C` and the override does not leak
into another task in the same invocation.

The helper also marks that tree safe for git, through `GIT_CONFIG_COUNT`,
`GIT_CONFIG_KEY_0` and `GIT_CONFIG_VALUE_0`, restored the same way. The tree is
owned by root, so git otherwise refuses it as "dubious ownership", and
`portlint` — which asks git whether each dependency port is committed there
and ignores git's exit status — reports every dependency as "only partially
added to git and not committed (untracked: ; added but uncommitted: )".
Those empty lists are the sign. Observed from 2026-11-30 with portlint 2.26.0_1
and fixed here on 2026-12-01; a bare `portlint` outside `rake` still hits it.

`portclippy` and `portfmt` need no ports tree at all — they parse the Makefile —
so unlike `portlint`, `diff` and `testport` they carry no `update_githead`
prerequisite and never need `sudo`.

## Testing before submitting

`portlint` (`-A` for a new port, `-C` for an update) and `poudriere testport`,
which also covers `pkg-plist` verification and `stage-qa`. The Porter's Handbook
"Testing" chapter is the current authority on what is expected.

**Anything that needs `sudo` is the user's to run, and a build they start —
`rake testport` or a `poudriere bulk` — is yours to watch.** Set up the watch
in the same turn you hand over the command, and keep it going until the run
shows up: they may not get to it for hours, and may start it without saying
so. When a watch runs out with no run, say so in one line, give the command
again and set the watch up again. When they next write, check for a new run
and give its result in your reply. The watch reports every way a run can end —
a failure as well as a success — and its own exit: a watch that stops at the
first failure without saying so leaves that failure, and the rest of the run,
unseen. Observed 2026-11-18 and 2026-11-19: twice
a watch set up with the command ran out before the user started the run, and
twice it was not set up again — the first time because the skills then said
to ask instead, the second while waiting for the user to say they were
starting. They ran the `testport` the next morning without saying so, and
nobody looked at the result until they asked. The `add-port`, `update-port`
and `review-port-pr` skills say how to watch a `testport` run; a
`poudriere bulk` writes its runs to the same
`/usr/local/poudriere/data/logs/bulk/<jail>-githead/` directory. Report each
step when it ends: a watch over a `poudriere bulk` and the `pkg add` after it
reports the build when the build ends. On 2026-12-01 a background command
logged a `devel/gitea-runner` bulk as it finished, but notified only when it
exited after the install, so the build's result went unreported until the user
asked.

Submission goes through Bugzilla, product "Ports & Packages", component
"Individual Port(s)", titled `category/portname: Update to X.Y`. The handbook
prefers `git format-patch` over a plain diff, because it carries author identity
and applies with `git am` — the same mechanism used here for mirroring upstream.
Generate it from the base of the tree, mention added or deleted files explicitly
since git needs them named at commit time, and do not compress it. Subversion is
not mentioned anywhere in the current handbook; `svn.freebsd.org` still serves a
read-only archive frozen at r569609 from the April 2021 git migration, which is
why the old svn-based `rake diff` was replaced rather than repaired — it would
have produced a confident diff against a five-year-old tree.

Test every FreeBSD release that is still supported, not only the newest of each
branch, on every Tier 1 architecture, with one jail for each combination. Do not
hardcode which those are. Read the supported releases from
<https://www.freebsd.org/security/#sup>, leaving out any whose expected
end-of-life date has passed, since the page can still list one after that, and
the Tier 1 architectures from <https://www.freebsd.org/platforms/>. The
`OSVERSION` check in `Mk/bsd.port.mk` is no substitute: it can still allow a
release after its support has ended.

**A jail runs on its host's kernel, so a host can only run jails of its own
FreeBSD version or older.** Testing every supported release therefore takes a
host on the newest one; a host on an older release cannot test the newer ones at
all. poudriere does not refuse such a jail, it warns "Host kernel must be same
or newer than jail" and "Expect build failures" (`common.sh`), so a run there
says nothing about the port. Compare the jail's version with `sysctl -n
kern.osreldate` before proposing one, and list only the jails that actually ran
in a PR.

**An arm64 jail on an amd64 host runs under qemu, and some ports refuse to build
there:** `lang/rust` and the Go ports through `lang/go/bsd.go.mk` with
`IGNORE=fails to build with qemu-user-static`, and others with an `IGNORE` or
`BROKEN` of their own. It is not limited to compilers, so look rather than assume:
`git -c safe.directory=<tree> -C <tree> grep -l QEMU_EMULATING` shows what currently
behaves differently there (the trees are root-owned, hence `safe.directory`). A
dependency refused this way can only come from a binary package, at exactly the
version the tree wants, so compare that with pkg.freebsd.org before starting a run.
If they differ, the run fails at `fetch-depends` without testing the port.

## Installing a port before its package is published

A port can go onto a host before any package repository carries it: build it
with `poudriere bulk`, then install from that build's output. `<jail>` is the
jail matching the host's version and architecture, such as `152amd64`.

```sh
rake update_githead
sudo poudriere bulk -C -j <jail> -p githead -O overlay -b latest <category>/<port>
```

- `-O overlay` takes the port from this working copy, and needs
  `rake register_overlay` to have been run on that host. Leave it out to build
  the port as `githead` has it, for an update that is already committed
  upstream but not yet packaged.
- `-C` deletes the named port's existing package first. Without it, `bulk`
  keeps a package whose version has not changed, even when the port's files
  have.

Then add the package file. If an older version of the port is installed,
`pkg add` replaces it. At the same version it does nothing and still exits 0,
so after rebuilding a port whose version hasn't changed, add `-f`. It doesn't
upgrade dependencies that are already installed, so check that the host has
the versions `pkg info -d -F <file>` lists.

```sh
sudo pkg add /usr/local/poudriere/data/packages/<jail>-githead/All/<pkgname>-<version>.pkg
```
