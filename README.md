# CommitCrate
*Every change has a history.*

A Git-inspired local version control system written from scratch in C++17. It does not call Git.

## Build (Windows 10/11, MSYS2 UCRT64)
In the **MSYS2 UCRT64** terminal, install the tools once:

    pacman -S --needed mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-ninja

Then, from the project folder:

    cmake -S . -B build -G Ninja
    cmake --build build
    ctest --test-dir build --output-on-failure

The program is `build/commitcrate.exe`. To use it anywhere, add the `build` folder to PATH.
To build from a VS Code terminal or task, `C:\msys64\ucrt64\bin` must be on PATH.

Without CMake (UCRT64 terminal):

    g++ -std=c++17 -static -Iinclude src/*.cpp -o commitcrate.exe

## Example
    mkdir demo && cd demo
    commitcrate init
    echo "hello" > notes.txt
    commitcrate add notes.txt
    commitcrate commit -m "Initial commit"
    echo "more" >> notes.txt
    commitcrate status
    commitcrate diff
    commitcrate add .
    commitcrate commit -m "Add a line"
    commitcrate log
    commitcrate branch feature
    commitcrate checkout feature

Run `commitcrate help` for every command. A recorded session is in [docs/DEMO.md](docs/DEMO.md).

## Behaviour worth knowing
- `restore <commit>` changes files and the staging area, not history. Commit to keep the result,
  or run `commitcrate restore HEAD --force` to go back.
- `restore` and `checkout` refuse to run over uncommitted or untracked work. `--force` first
  copies the affected files to `.commitcrate/backup/`.
- `diff` compares the latest commit with the working folder, including untracked files
  (unlike `git diff`).
- `.commitcrateignore`: one pattern per line; `*`, `?`, `dir/`, `/anchored`, `#` comments.

## Features
Done: init, add (files, folders, `.`, deletions), commit, status, log, diff (working and between
commits), restore, branch (list, create, delete), checkout, ignore file, SHA-256, deduplicated
storage, integrity checks, streaming of large files for hashing and copying, help, tests.

Not done:
- merge, remotes, tags, detached HEAD
- compression of stored objects and nested tree objects (each commit lists all its files)
- locking against two commands running at once
- restore/checkout are not transactional: if a file is locked midway, some files may already
  be updated (the staging area and branch are not moved)
- line diff is skipped for binary files, files over 2 MB and very large changes
- symbolic links are not versioned; non-English file names on Windows are untested and may fail
