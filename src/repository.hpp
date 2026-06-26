#pragma once

#include <filesystem>

namespace cvcs {

class Repository {
public:
    // Initialize a new cVCS repository in the given path (defaults to current directory).
    // Creates the .cvcs directory structure.
    static void init(const std::filesystem::path& path = std::filesystem::current_path());

    // Compute the SHA-1 hash of a file's contents, and optionally write it to the database as a blob.
    // Returns the 40-character hex hash.
    static std::string hash_object(const std::filesystem::path& filepath, bool write = false);

    // Retrieve an object from the database by its hash, and print its payload/contents.
    static void cat_file(const std::string& hash);

    // Add a file or directory recursively to the staging index.
    static void add(const std::filesystem::path& target_path);

    // Record staged changes to the repository by creating a Commit object.
    // Returns the 40-character commit hash.
    static std::string commit(const std::string& message);

    // Show the commit history starting from HEAD.
    static void log();

    // Get the commit hash that HEAD currently points to.
    // Returns empty string if no commits exist yet or the branch is unborn.
    static std::string get_head_commit(const std::filesystem::path& repo_root);

    // Create a branch or list existing branches.
    static void branch(const std::string& branch_name = "");

    // Switch branches or restore working tree files.
    static void checkout(const std::string& target);

    // Show changes between the working directory and the staging index.
    static void diff();
};

} // namespace cvcs
