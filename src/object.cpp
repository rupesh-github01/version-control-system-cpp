#include "object.hpp"
#include "crypto.hpp"
#include "compression.hpp"
#include "utils.hpp"
#include "exception.hpp"
#include <sstream>
#include <iomanip>

namespace cvcs {

// --- Object Base Class ---

std::string Object::serialize() const {
    std::string p = payload();
    return type() + " " + std::to_string(p.size()) + '\0' + p;
}

std::string Object::compute_hash() const {
    return crypto::sha1(serialize());
}

void Object::write_to_db(const std::filesystem::path& repo_root) const {
    std::string serialized = serialize();
    std::string hash = crypto::sha1(serialized);
    std::string compressed = compression::compress(serialized);

    std::filesystem::path obj_dir = repo_root / ".cvcs" / "objects" / hash.substr(0, 2);
    std::filesystem::path obj_path = obj_dir / hash.substr(2);

    try {
        utils::write_file(obj_path, compressed);
    } catch (const std::exception& e) {
        throw RepositoryException("failed to write object " + hash + " to database: " + e.what());
    }
}

std::unique_ptr<Object> Object::read_from_db(const std::filesystem::path& repo_root, const std::string& hash) {
    if (hash.size() != 40) {
        throw RepositoryException("invalid object hash length: " + hash);
    }

    std::filesystem::path obj_path = repo_root / ".cvcs" / "objects" / hash.substr(0, 2) / hash.substr(2);
    if (!std::filesystem::exists(obj_path)) {
        throw RepositoryException("object not found in database: " + hash);
    }

    std::string compressed = utils::read_file(obj_path);
    std::string decompressed = compression::decompress(compressed);

    // Parse Header: "<type> <size>\0<payload>"
    size_t space_pos = decompressed.find(' ');
    size_t null_pos = decompressed.find('\0');

    if (space_pos == std::string::npos || null_pos == std::string::npos || space_pos > null_pos) {
        throw RepositoryException("corrupted object header in database for: " + hash);
    }

    std::string obj_type = decompressed.substr(0, space_pos);
    std::string payload = decompressed.substr(null_pos + 1);

    std::unique_ptr<Object> obj;
    if (obj_type == "blob") {
        obj = std::make_unique<Blob>();
    } else if (obj_type == "tree") {
        obj = std::make_unique<Tree>();
    } else if (obj_type == "commit") {
        obj = std::make_unique<Commit>();
    } else {
        throw RepositoryException("unknown object type '" + obj_type + "' in database for: " + hash);
    }

    obj->deserialize_payload(payload);
    return obj;
}


// --- Tree Class ---

std::string Tree::payload() const {
    std::string out;
    for (const auto& entry : entries_) {
        out += entry.mode + " " + entry.type + " " + entry.hash + " " + entry.name + "\n";
    }
    return out;
}

void Tree::deserialize_payload(const std::string& payload) {
    entries_.clear();
    std::istringstream iss(payload);
    std::string line;
    while (std::getline(iss, line)) {
        if (line.empty()) continue;
        std::istringstream line_iss(line);
        TreeEntry entry;
        if (line_iss >> entry.mode >> entry.type >> entry.hash >> entry.name) {
            entries_.push_back(std::move(entry));
        } else {
            throw RepositoryException("corrupted tree entry line: " + line);
        }
    }
}


// --- Commit Class ---

std::string Commit::payload() const {
    std::string out;
    out += "tree " + tree_hash_ + "\n";
    if (!parent_hash_.empty()) {
        out += "parent " + parent_hash_ + "\n";
    }
    out += "author " + author_ + " " + std::to_string(std::chrono::system_clock::to_time_t(timestamp_)) + "\n";
    out += "committer " + committer_ + " " + std::to_string(std::chrono::system_clock::to_time_t(timestamp_)) + "\n";
    out += "\n";
    out += message_;
    return out;
}

void Commit::deserialize_payload(const std::string& payload) {
    std::istringstream iss(payload);
    std::string line;
    bool in_message = false;
    message_.clear();
    parent_hash_.clear();
    
    while (std::getline(iss, line)) {
        if (in_message) {
            message_ += line + "\n";
            continue;
        }
        
        if (line.empty()) {
            in_message = true;
            continue;
        }
        
        std::istringstream line_iss(line);
        std::string key;
        line_iss >> key;
        
        if (key == "tree") {
            line_iss >> tree_hash_;
        } else if (key == "parent") {
            line_iss >> parent_hash_;
        } else if (key == "author") {
            std::string rest;
            std::getline(line_iss, rest);
            if (!rest.empty() && rest[0] == ' ') rest = rest.substr(1);
            
            size_t last_space = rest.find_last_of(' ');
            if (last_space != std::string::npos) {
                author_ = rest.substr(0, last_space);
                std::string ts_str = rest.substr(last_space + 1);
                try {
                    std::time_t ts = std::stoll(ts_str);
                    timestamp_ = std::chrono::system_clock::from_time_t(ts);
                } catch (...) {
                    throw RepositoryException("invalid author timestamp in commit object: " + ts_str);
                }
            } else {
                throw RepositoryException("corrupted author line in commit: " + line);
            }
        } else if (key == "committer") {
            std::string rest;
            std::getline(line_iss, rest);
            if (!rest.empty() && rest[0] == ' ') rest = rest.substr(1);
            
            size_t last_space = rest.find_last_of(' ');
            if (last_space != std::string::npos) {
                committer_ = rest.substr(0, last_space);
            } else {
                committer_ = rest;
            }
        }
    }
    
    // Strip trailing newline from message
    if (!message_.empty() && message_.back() == '\n') {
        message_.pop_back();
    }
}

} // namespace cvcs
