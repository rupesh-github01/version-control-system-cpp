#pragma once

#include <filesystem>
#include <string>
#include <chrono>

namespace cvcs::utils {

// Find the root of the cVCS repository (containing .cvcs) starting from the given path.
// Throws RepositoryException if not found.
std::filesystem::path find_repository_root(const std::filesystem::path& start_path = std::filesystem::current_path());

// Check if a repository is initialized.
bool is_repository_initialized(const std::filesystem::path& root_path);

// Read entire file content as a string.
std::string read_file(const std::filesystem::path& path);

// Write entire content to a file. Creates parent directories if they do not exist.
void write_file(const std::filesystem::path& path, const std::string& content);

// Format a system timestamp into a human-readable string.
std::string format_timestamp(std::chrono::system_clock::time_point tp);

// Get current system time as a time_point.
std::chrono::system_clock::time_point current_time();

} // namespace cvcs::utils
