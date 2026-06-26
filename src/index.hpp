#pragma once

#include <filesystem>
#include <string>
#include <map>

namespace cvcs {

class Index {
public:
    Index() = default;

    // Load the index from the .cvcs/index file in the given repository root.
    // If the file is empty or does not exist, the index remains empty.
    void load(const std::filesystem::path& repo_root);

    // Save the current index entries to the .cvcs/index file in the given repository root.
    void save(const std::filesystem::path& repo_root) const;

    // Add or update a file entry in the staging area.
    void add_entry(const std::string& rel_path, const std::string& hash);

    // Remove a file entry from the staging area.
    void remove_entry(const std::string& rel_path);

    // Get all staged entries as a read-only map (relative_path -> SHA-1 hash).
    [[nodiscard]] const std::map<std::string, std::string>& entries() const { return entries_; }

    // Clear all staged entries.
    void clear() { entries_.clear(); }

private:
    std::map<std::string, std::string> entries_; // Sorted relative_path -> hash
};

} // namespace cvcs
