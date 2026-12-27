# Recorded session (Linux build)

```text
$ commitcrate init
Initialized empty CommitCrate repository in /home/you/demo/.commitcrate
$ echo "hello" > notes.txt
$ commitcrate add notes.txt
$ commitcrate commit -m "Initial commit"
[main 8e3736c9] Initial commit
 1 file(s) changed
$ echo "more" >> notes.txt
$ commitcrate status
On branch main

Not staged:
  modified: notes.txt
$ commitcrate diff
--- a/notes.txt
+++ b/notes.txt
@@ -1,1 +1,2 @@
 hello
+more
$ commitcrate restore 8e3736c9
error: you have uncommitted changes; commit them first, or use --force (a backup is made)
$ commitcrate add .
$ commitcrate commit -m "Add a line"
[main 5b192e14] Add a line
 1 file(s) changed
$ commitcrate log
commit 5b192e1488b9fc3c0cd7ca8cbaacf5e3c5cb59babbff7f926b5d63f2192abcfa
Parent:  8e3736c9
Date:    2026-12-26 14:19:56
Files:   1

    Add a line

commit 8e3736c9de018e9f2baddb96cef8ce1eaf0fdff030bcd6d8458736a58cbb538a
Parent:  (none)
Date:    2026-12-26 14:19:56
Files:   1

    Initial commit

$ commitcrate branch feature
Created branch feature
$ commitcrate checkout feature
Switched to branch feature
$ commitcrate branch
* feature
  main
$ commitcrate restore 8e3736c9
Restored files from commit 8e3736c9 (branch and history unchanged)
$ cat notes.txt
hello
$ commitcrate restore HEAD --force
Restored files from commit 5b192e14 (branch and history unchanged)
Previous versions saved in /home/you/demo/.commitcrate/backup/1798294796701
$ commitcrate nonsense
error: unknown command 'nonsense' (try 'commitcrate help')
```
