# cVCS - C++ Version Control System

cVCS is a high-performance, local command-line Version Control System engineered in modern C++ (C++17). Designed to mirror Git's core internal architecture, cVCS operates as a content-addressable key-value store, utilizing SHA-1 hashing, zlib compression, a recursive Merkle Tree compiler, and the Myers Diff algorithm to manage files, directories, branches, and commit history.

This project was built from scratch using only the C++ Standard Library and the standard system `zlib` library, highlighting robust systems programming, data structure design, and algorithmic correctness.

---

## 1. Core Architecture & Metadata Layout

Upon executing `cvcs init`, a hidden `.cvcs` metadata directory is generated in the repository root. This folder houses the entire object database, branch pointers, active references, and the staging index:

```text
<repository-root>/
└── .cvcs/
    ├── objects/       # Content-addressable key-value store
    │   ├── [2-char]/  # Subdirectory (first 2 characters of the 40-character SHA-1)
    │   └── [38-char]  # Filename (remaining 38 characters containing compressed payload)
    ├── refs/
    │   └── heads/     # Branch pointers (each file contains a 40-char commit hash)
    │       └── main   # Default active branch
    ├── HEAD           # Text file containing active reference (e.g., "ref: refs/heads/main")
    └── index          # Staging area mapping relative file paths to staged SHA-1 hashes
```

### The Content-Addressable Database
Every tracked entity in the repository is stored as an compressed **Object** identified by its 40-character SHA-1 hash. Each object is structured with a header indicating its type and payload size, followed by a null byte (`\0`) and the raw payload:

`"<type> <size>\0<payload>"`

cVCS implements three concrete object types:

1.  **Blobs (Files)**: Store the raw binary or text contents of files.
    *   *Format*: `blob <size>\0<file_content>`
2.  **Trees (Directories)**: Snapshots of directories. Trees contain a list of directory entries, detailing file permissions (modes), object type (`blob` or `tree`), object hash, and name.
    *   *Format*: `tree <size>\0[mode] [type] [hash] [name]\n...`
3.  **Commits (History Nodes)**: Immutable metadata nodes in the Directed Acyclic Graph (DAG). Commits record the root tree hash, parent commit hash(es), author name, committer name, timestamp, and message.
    *   *Format*:
        ```text
        commit <size>\0tree [tree_hash]
        parent [parent_hash]
        author [name] <[email]> [timestamp]
        committer [name] <[email]> [timestamp]
        
        [message]
        ```

---

## 2. Advanced Algorithms Implemented

### A. Recursive Merkle Tree Compiler
When recording a commit, cVCS converts a flat list of staged paths and hashes in the `.cvcs/index` file into a hierarchical, cryptographic directory snapshot (a **Merkle Tree**):
1.  **Grouping**: The compiler parses the index and groups relative paths (e.g., `src/main.cpp`, `src/utils/crypto.cpp`, `README.md`) into a nested tree structure in memory.
2.  **Bottom-Up Compilation**: The tree is processed recursively from the leaves (blobs) up to the root. For each directory, the compiler serializes its child entries, computes the SHA-1 signature, instantiates a `Tree` object, compresses it, and writes it to the database.
3.  **Root Commit**: The resulting root tree hash represents the entire repository state and is embedded in the new `Commit` object.
4.  **Deterministic Hashing**: By utilizing `std::map`, tree entries are automatically sorted alphabetically by name. This guarantees that identical directory structures yield identical hashes.

### B. Myers Diff Algorithm
cVCS implements the classic **Myers Greedy Diff Algorithm** ($O(ND)$ time/space complexity) to compute the Shortest Edit Script (SES) between two file versions:
*   Determines the minimum number of insertions (`+`) and deletions (`-`) to transform one file into another.
*   Performs a breadth-first search along diagonals on an edit graph to find the furthest reaching path for a given edit distance.
*   Backtracks from the endpoint to reconstruct the optimal sequence of modifications.
*   Outputs colored differences in terminal displays: red `-` for deletions, green `+` for insertions, and neutral spacing for matches.

---

## 3. Build & Self-Test Instructions

### System Requirements
*   **Operating System**: macOS or Linux.
*   **Compiler**: A C++ compiler supporting C++17 (e.g., Apple Clang 13+, GCC 9+).
*   **Build Tools**: CMake (version 3.12 or newer).
*   **Libraries**: System `zlib` (standard on macOS and Linux).

### Compiling the Project
Build the project using modern CMake commands from the repository root:
```bash
# Configure and generate build files
cmake -B build -S .

# Compile the executable
cmake --build build
```
The compiled executable will be located at `./build/cvcs`.

### Running the Test Suite
cVCS features an integrated self-test runner containing **15 comprehensive unit and integration tests**. These tests verify SHA-1 accuracy, compression losslessness, staging area ordering, recursive folder staging, deletion staging, sandboxed Merkle Tree construction, parent-child commit DAG linking, Myers Diff correctness, and branch switching.

To run the self-test suite:
```bash
./build/cvcs test
```

---

## 4. Detailed CLI Usage Guide

Once compiled, cVCS supports the following commands:

### `cvcs init`
Initialize a new cVCS repository in the current directory, generating the `.cvcs` directory structure. If a repository already exists, it will safely reinitialize it without destroying history.
*   *Example*:
    ```bash
    ./build/cvcs init
    # Output: Initialized empty cVCS repository in /Users/ten/Documents/VCS/.cvcs
    ```

### `cvcs add <file/directory>...`
Stage file contents, directory structures, or file deletions for the next commit. If a directory is specified, it recursively stages all files within it, ignoring the `.cvcs` folder. If a staged file is deleted in the workspace, running `add` on it unstages it.
*   *Example*:
    ```bash
    ./build/cvcs add main.cpp src/utils/ README.md
    ```

### `cvcs commit -m "<message>"`
Compile the staged index into a Merkle Tree, record a new Commit object pointing to the tree and the current parent commit, update the branch pointer, and print a summary.
*   *Example*:
    ```bash
    ./build/cvcs commit -m "Implement SHA-1 hashing and CLI parsing"
    # Output: [main (root-commit) e684b0f] Implement SHA-1 hashing and CLI parsing
    #          3 file(s) staged
    ```

### `cvcs log`
Traverse the commit DAG backwards starting from the active commit, printing colored commit hashes, author metadata, timezone-formatted timestamps, and indented multi-line commit messages.
*   *Example*:
    ```bash
    ./build/cvcs log
    # Output:
    # commit 061c2257a7ab822f9e312d505d1f295d0c331cd2
    # Author: ten <ten@cvcs.local>
    # Date:   2026-06-25 23:34:16 +0530
    # 
    #     Implement SHA-1 hashing and CLI parsing
    ```

### `cvcs diff`
Show line-by-line colored differences (Myers Diff) between the unstaged files in the working directory and the staged blobs in the index.
*   *Example*:
    ```bash
    ./build/cvcs diff
    # Output:
    # diff --cvcs a/file_a.txt b/file_a.txt
    # index f81c371
    # --- a/file_a.txt
    # +++ b/file_a.txt
    #  content A modified
    # +content A extra line
    ```

### `cvcs branch [<name>]`
*   **List Branches**: If no name is provided, list all local branch references, sorting them alphabetically and highlighting the active branch with a green asterisk `*`.
*   **Create Branch**: If a name is provided, create a new branch pointer pointing to the current active commit.
*   *Example*:
    ```bash
    ./build/cvcs branch dev
    ./build/cvcs branch
    # Output:
    #   dev
    # * main
    ```

### `cvcs checkout <branch/hash>`
Safely switch the active branch or commit.
*   **Branch switching**: Points `HEAD` to the target branch and restores the workspace.
*   **Commit switching**: Points `HEAD` to a raw hash, placing the repository in a detached HEAD state.
*   **State Restoration**: Cleans up files from the CWD that were tracked in the previous state but are absent in the target, writes files from the target commit tree to the CWD (safely leaving untracked files untouched), and reconstructs the staging index.
*   *Example*:
    ```bash
    ./build/cvcs checkout dev
    # Output: Switched to branch 'dev'
    ```

### `cvcs hash-object [-w] <file>`
Compute the SHA-1 hash of a file's contents as if it were a blob. If the `-w` flag is provided, write the compressed blob to the object database.
*   *Example*:
    ```bash
    ./build/cvcs hash-object -w README.md
    # Output: da39a3ee5e6b4b0d3255bfef95601890afd80709
    ```

### `cvcs cat-file <hash>`
Decompress and print the raw payload content of any object in the database by its 40-character SHA-1 hash.
*   *Example*:
    ```bash
    ./build/cvcs cat-file da39a3ee5e6b4b0d3255bfef95601890afd80709
    ```

### `cvcs help`
Display the usage manual outlining all available commands and options.

---

## 5. Design Patterns & Engineering Highlights

*   **RAII (Resource Acquisition Is Initialization)**: Strictly manages all heap-allocated objects, zlib streams (`deflateEnd`/`inflateEnd`), and file handles using standard library smart pointers (`std::unique_ptr`, `std::shared_ptr`) and scope-bound file streams, guaranteeing zero memory leaks.
*   **Polymorphic Serialization**: Employs a clean object hierarchy where subclasses implement light payload overrides, allowing the base `Object` class to uniformly manage database reads, writes, header construction, and hashing, avoiding code duplication.
*   **Custom Exception Safety**: Implements a robust exception architecture (`CvcsException`) catching systems-level filesystem errors and user input parsing errors, printing user-friendly console warnings instead of crashing.
*   **Lexicographical Staging Order**: Stages files inside a `std::map`, ensuring that index lists are stored and written in strict alphabetical order. This guarantees deterministic Merkle Tree generation.
