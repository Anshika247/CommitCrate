# Architecture

```mermaid
flowchart TD
    main --> CommandParser
    CommandParser --> StagingArea
    CommandParser --> CommitManager
    CommandParser --> BranchManager
    CommandParser --> DiffEngine
    CommandParser --> RestoreManager
    BranchManager --> CommitManager
    RestoreManager --> StagingArea
    StagingArea --> RepositoryManager
    CommitManager --> RepositoryManager
    RepositoryManager --> FileManager
    RepositoryManager --> HashManager
```

## On disk
    .commitcrate/
      HEAD           current branch name
      index          "hash<TAB>path": the next commit's full snapshot
      refs/<branch>  latest commit id of that branch
      commits/<id>   parent, time, message, file list
      objects/<hash> file contents
      backup/        files saved by --force

## Design decisions (likely interview questions)
- **Content addressing.** A file's name in `objects/` is the SHA-256 of its bytes, so identical
  content is stored once and corruption is detectable.
- **Commit id = hash of the commit text**, which includes the parent id. Changing old history
  changes every later id.
- **Full snapshots, not deltas.** Restore is simple and fast; the cost is disk space. Git
  compresses and delta-packs objects.
- **Flat file list per commit.** Simpler than Git's tree objects, but repeats unchanged entries.
- **Branches are tiny files**, so creating one costs almost nothing.
- **Write to a temp file, then rename**, so a crash does not leave a half-written ref or index.
  This does not guarantee durability on power loss (no fsync).
- **Check everything, then modify.** Restore verifies conflicts and object hashes before
  touching the working folder.
- **Complexity.** `status` hashes every tracked file: O(total bytes). Git avoids this by caching
  file timestamps and sizes. The line diff is O(n*m) on the changed region.
