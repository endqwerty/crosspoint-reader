# Upstream first: rebasing and syncing

Read this before rebasing, resolving conflicts with upstream, syncing the
personal `develop`, or rewriting history. The always-read rules are in
[../FORK.md](../FORK.md).

## Upstream first

Treat the original project as the authoritative, more stable implementation. The
fork is a linear series of local patches on top of upstream `develop`.

- Keep upstream history intact as the base. All fork-only commits must follow
  that base; never interleave upstream updates with local changes through merge
  commits. Upstream's own historical merges remain untouched.
- Fetch the official project (remote `official`) and rebase the local patch
  series onto its updated `develop`. Verify remote URLs rather than assuming a
  remote's role from its name. Never merge upstream into the customized branch.
- Task branches reach `develop` only as rebase (or squash) merges of pull
  requests on the personal fork; see [delivery.md](delivery.md). Do not
  introduce local merge commits or use `--rebase-merges` to preserve an
  interwoven fork history.
- Preserve upstream architecture, public interfaces, and behavior when resolving
  conflicts. Adapt or drop local changes that conflict with upstream's design;
  remove patches that upstream has superseded. Previously validated fork work
  is disposable when upstream implements its purpose differently. Invalidate
  obsolete code, tests and design assumptions; document any intentional loss
  of fork functionality instead of preserving incompatible architecture.
- Before rewriting existing local history, create a backup ref. Flatten legacy
  local merges into a reviewed patch series above the upstream base, preserving
  intended changes and human authorship. Revalidate the resulting source using
  the relevant tests and firmware target when source changes.
- Do not keep bundle or other off-repository backups of the fork's history; the
  user does not want them (2026-10-01). The backup ref that `sync-publish` leaves
  under `refs/fork-backup/` is enough.
- Rebasing published commits rewrites their IDs. When an authorized update
  requires a force push, use `--force-with-lease`, never an unconditional force
  push.

The owner reaffirmed on 2026-11-14: "The goal is to always use upstream and
then change as necessary." This includes rewriting fork code and losing any or
all fork features. Resolve integration work on that basis without asking to
preserve a conflicting fork implementation.

## Syncing with upstream

The agent does this as part of resolving work, without a pull request: at the
start of a task, and again before opening or updating a pull request if upstream
moved meanwhile. `scripts/fork-workflow.sh status` shows whether upstream is
ahead.

1. If the task already has commits, set them aside before anything else so
   `check` tests the sync candidate itself: on a clean tree, note both commits
   (`git rev-parse HEAD origin/develop`), `git reset --hard origin/develop`,
   and after step 3 `git cherry-pick <old origin/develop>..<old tip>`. Then,
   in the task worktree, `git fetch official` and `git rebase official/develop`.
   The thread stays on its task branch. With no task commits it has the same
   baseline as `origin/develop`, so this rebases the downstream series alone.
   Resolve conflicts by the "Upstream first" rules.
   Fixes that only adapt fork patches to the new upstream (build breaks, test
   stubs, test expectations for cache versions) go into the series' one
   `fix: adapt fork patches to upstream` commit: commit them with
   `git commit --fixup=<that commit>` and squash with
   `GIT_SEQUENCE_EDITOR=: git rebase -i --autosquash official/develop`. Do not
   add a dated adaptation commit per sync. Fix code that a commit above the
   adaptation commit added in that commit instead (`--fixup=<that commit>`),
   and resolve a conflict inside one feature's commit, such as a cache-version
   bump, in that commit. Commits keep their subjects, so later `sync-publish`
   runs need no override.
2. Validate the rebased series with `scripts/fork-workflow.sh check`, unless
   upstream changed only files the build and tests do not read. Add static
   analysis or targeted compatibility builds as required by the diff under
   [Local checks](builds.md#local-checks); changed shared source alone does not
   require `--full`. A sync does not run the four `firmware-handoff` reviews
   (its step 2; its step 5 defers syncs to this page): one independent read-only reviewer on a different model checks
   the conflict resolutions and the adaptation commit.
3. Publish it with `scripts/fork-workflow.sh sync-publish HEAD`, in its own
   command after reading the check result (on 2026-12-26 a chained publish
   pushed a sync whose host tests did not build). The script
   checks that this tree passed `check` in this worktree (set
   `CROSSPOINT_SYNC_UNCHECKED=1` only for the exception in step 2), that the commit contains the
   upstream tip and no merge commits, that every commit subject of
   `origin/develop`'s downstream series is still in the candidate's (a pull request merged while the rebase was
   in progress would otherwise be dropped, as happened on 2026-10-11; set
   `CROSSPOINT_SYNC_ALLOW_DROPPED=1` when a patch was dropped or retitled on
   purpose), that local `develop` is clean and (after
   a fast-forward) equals `origin/develop`, keeps the old tip under
   `refs/fork-backup/`, force-pushes
   with a lease on the inspected remote tip, moves local `develop`, and lists
   the open pull requests.
4. Each open pull request is now based on the old `develop`. Coordinate with
   its owning thread; do not mutate another active worktree. The owner runs
   `scripts/fork-workflow.sh restack`, which finds the old base in
   `origin/develop`'s reflog, rebases the task commits onto the new `develop`
   and updates the pull request.

Use `sync-publish` for the lease-push, checks and backup ref. Standing
upstream-sync authorization covers personal reader `develop`, verified by URL
(`https://github.com/endqwerty/crosspoint-reader.git` or its SSH equivalent),
and SDK fork `develop` (`https://github.com/endqwerty/freeink-sdk.git`) under
[Branches and pull requests](delivery.md). It does not cover official-project
pushes or release publication. Personal-fork PR integration uses the
authorization in [FORK.md](../FORK.md).

When syncing, re-check CrossInk's release notes ([scope.md](scope.md#porting-from-crossink)).

After an upstream update, confirm `AGENTS.md` still directs agents to
`docs/FORK.md` and review the fork's pages for rules or patches superseded by
upstream. File placement alone does not enforce linear history.

## Fork edits to upstream instruction files

The fork edits these upstream lines in place so the instructions do not
contradict the standing authorization. After a rebase onto upstream, check that
each still says the same thing, and re-apply it if an upstream change replaced
it. Take any new upstream rule as written, unless it contradicts the
authorization in [FORK.md](../FORK.md); then adapt it the same way and add it
to this list.

| File | Section | Fork change |
| --- | --- | --- |
| `AGENTS.md` | top | Pointer to `docs/FORK.md`. |
| `AGENTS.md` | Human ownership | The standing authorization replaces "fully autonomous agents are forbidden", ask-first commits, push-on-instruction, never opening a PR and human-written PR descriptions for fork work. The original rules are restated for the official project. Review subagents stay read-only. |
| `AGENTS.md` | Mandatory firmware handoff | Human acceptance and "hardware testing before a PR" follow the authorization for fork PRs (upstream replaced the checklist with this paragraph on 2026-10-11). |
| `CLAUDE.md` | whole file | Deleted: every agent loads `AGENTS.md` ([setup.md](setup.md#instruction-file-maintenance)). If upstream changes it, check whether it adds anything `AGENTS.md` lacks. |
| `.agents/rules/git-workflow.md` | Repository Detection Protocol | Roles of `origin`, `official`, `upstream`. |
| `.agents/rules/git-workflow.md` | Branch Naming Convention | Notes that T3-assigned names are kept and `feature/`, `codex/` are accepted. |
| `.agents/rules/testing-debugging.md` | Code Quality | Exception for `scripts/fork-workflow.sh check` (upstream moved the formatting rule here from `environment.md`). |
| `.agents/rules/git-workflow.md` | Git Operation Rules, authorization item | Replaced by the authorization; `origin` instead of `fork`. |
| `.agents/rules/git-workflow.md` | When to Commit | Ask-first and hardware-tested conditions replaced by the authorization. |
| `.agents/rules/testing-debugging.md` | CI/CD Pipeline Awareness | Local checks replace the GitHub Actions gate. |
| `.agents/skills/firmware-handoff/SKILL.md` | step 5 | Same change as the `AGENTS.md` handoff paragraph; sync and SDK changes keep their own flow. |
| `.agents/README.md` | top, Mandatory firmware review | Handoff wording; the stale `CLAUDE.md` sentence removed. |
