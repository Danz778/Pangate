# AGENTS.md

MoP 5.4.8 (build 18414) C++ server core (worldserver/authserver) with the playerbots module. Not a
Node/Python project; there is no npm, pip, or lint/format tooling in the repo.


## Repo layout

- `src/server/` (authserver, worldserver, game, scripts), `src/common/`, `src/tools/`, `src/updater/`
  (not built unless `UPDATER=1`). `dep/` holds bundled third-party libraries built as part of the tree.
- `modules/mod_playerbots/` is the playerbots module (`src/`: AI, Db, Factory, Manager, Scenario, strategy,
  Mgr, Travel, Utils). Config is `config/playerbots.conf.dist`.
- `modules/CMakeLists.txt` auto-discovers any `modules/<dir>` containing `.cpp`/`.h`, and drops
  `mod_playerbots` when `PLAYERBOTS=0`.
- `sql/updates/{world,characters,master}/` holds DB update files, named `YYYY_MM_DD_NN_<name>.sql`.
  Playerbots DB updates live under `modules/mod_playerbots/data/sql/`.
- `contrib/` (headless client, debugger, scripts converter, etc.) is tooling, not part of the server build.
- `doc/code_standards.md`: 4 spaces, no tabs, LF line endings only, no trailing whitespace, keep PRs to
  few squashed commits, no merge commits unless the PR is a merge.

## Gotchas

- **`modules/ModulesLoader.cpp` is generated (but tracked by git).** `modules/CMakeLists.txt` rewrites it from
  `ModulesLoader.cpp.in.cmake` on every configure (copy_if_different). Do not hand-edit it; change the
  module list through `modules/` directories or the template instead.
- **Upstream sync is automated.** `.github/workflows/upstream-sync.yml` (every 6 h) cherry-picks
  Legends-of-Azeroth `master` commits into `playerbot-beta` when they are "auto" per
  `.github/upstream-sync/upstream_sync.py`. Commits that need review block the run until ported by hand
  (`git cherry-pick -x`) or listed in `.github/upstream-sync/skip.txt`. Do not rewrite `playerbot-beta`
  history.
- **Branches:** the default branch is `playerbot`. The sync and pre-release target is `playerbot-beta`.
- **Database updates are applied by the worldserver** only when `Updates.EnableDatabases` in `worldserver.conf`
  enables them. `worldserver.conf.dist` sets it to `0` (disabled); `15` covers all four, including playerbots.
  Adding a `.sql` file to an update directory is the normal change; the sync workflow renames added files
  to today's date. Never ship a full `characters.sql`/`auth.sql`/`playerbots.sql` dump over an existing install.
- **Runtime data is not in the repo.** Map, vmap, and mmap data must be extracted from a 5.4.8 enUS client
  (see README §2). Bots need mmaps; generation takes hours. Without them the server runs but bots path poorly.
- **Config files:** copy `*.conf.dist` to `.conf` beside the binaries. The playerbots DB connection is set only
  in `worldserver.conf`. `SOAP.Enabled` is needed for GM-verb scripting.
- **Headless client credentials:** `contrib/headless-client/headless.local.json` holds account/password.
  It is not matched by the root `.gitignore`, so never stage or commit it, and do not read or print it. Environment variables `MOP_ACCOUNT` and `MOP_PASSWORD` are an alternative.
- Windows release binaries need `libmysql.dll`, `libcrypto-3-x64.dll`, and `libssl-3-x64.dll` copied beside
  them (see `windows-build-release.yml`).

## Working style

- Use modern C++ with RAII and smart pointers for new owning code; avoid owning raw pointers, leaks, and
  undefined behavior. Where existing engine APIs manage object lifetime, follow their ownership rules.
- Keep header/source structure tidy. Do not refactor unrelated legacy code.
- Read selectively: search file names or symbols first, then read only the relevant line ranges. Avoid
  rereading large files.
- Skip `build/`, `bin/`, `out/`, `.git/`, `.vs/`, raw assets, logs, and caches. Open `dep/` only when the task
  involves a bundled library.
- Keep explanations short, show targeted diffs, and do not paste back unchanged files.

## Output (max 8 lines)

1. Files and functions changed
2. Short diff
3. Risks / what to test after my build