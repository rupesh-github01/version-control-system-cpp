#include "index.hpp"
#include "utils.hpp"
#include "exception.hpp"
#include <sstream>
#include <fstream>

namespace cvcs {

void Index::load(const std::filesystem::path& repo_root) {
    entries_.clear();
    std::filesystem::path index_path = repo_root / ".cvcs" / "index";
    
    if (!std::filesystem::exists(index_path)) {
        return;
    }

    std::string content = utils::read_file(index_path);
    std::istringstream iss(content);
    std::string line;
    
    while (std::getline(iss, line)) {
        if (line.empty()) continue;
        
        // Ensure the line has at least a 40-char hash and a space
        if (line.size() < 42 || line[40] != ' ') {
            throw RepositoryException("corrupted staging index line: " + line);
        }
        
        std::string hash = line.substr(0, 40);
        std::string rel_path = line.substr(41);
        entries_[rel_path] = hash;
    }
}

void Index::save(const std::filesystem::path& repo_root) const {
    std::filesystem::path index_path = repo_root / ".cvcs" / "index";
    std::string content;
    
    for (const auto& [rel_path, hash] : entries_) {
        content += hash + " " + rel_path + "\n";
    }
    
    try {
        utils::write_file(index_path, content);
    } catch (const std::exception& e) {
        throw RepositoryException("failed to save staging index: " + std::string(e.what()));
    }
}

void Index::add_entry(const std::string& rel_path, const std::string& hash) {
    entries_[rel_path] = hash;
}

void Index::remove_entry(const std::string& rel_path) {
    entries_.erase(rel_path);
}

} // namespace cvcs
