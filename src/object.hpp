#pragma once

#include <string>
#include <string_view>
#include <vector>
#include <memory>
#include <filesystem>
#include <chrono>

namespace cvcs {

class Object {
public:
    virtual ~Object() = default;

    // Return the object type string ("blob", "tree", "commit")
    [[nodiscard]] virtual std::string type() const = 0;

    // Return the raw payload of the object (excluding header)
    [[nodiscard]] virtual std::string payload() const = 0;

    // Load the object from its raw payload string
    virtual void deserialize_payload(const std::string& payload) = 0;

    // Serialize the full object (header + payload)
    [[nodiscard]] std::string serialize() const;

    // Compute the 40-character SHA-1 hash of the serialized object
    [[nodiscard]] std::string compute_hash() const;

    // Compress and write the object to the .cvcs/objects database
    void write_to_db(const std::filesystem::path& repo_root) const;

    // Read, decompress, and instantiate an object from the database by its hash
    static std::unique_ptr<Object> read_from_db(const std::filesystem::path& repo_root, const std::string& hash);
};

// 1. Blob class (Represents file content)
class Blob : public Object {
public:
    Blob() = default;
    explicit Blob(std::string content) : content_(std::move(content)) {}

    [[nodiscard]] std::string type() const override { return "blob"; }
    [[nodiscard]] std::string payload() const override { return content_; }
    void deserialize_payload(const std::string& payload) override { content_ = payload; }

    [[nodiscard]] const std::string& content() const { return content_; }

private:
    std::string content_;
};

// 2. Tree class (Represents a directory snapshot)
struct TreeEntry {
    std::string mode; // e.g., "100644" for files, "040000" for directories
    std::string type; // "blob" or "tree"
    std::string hash; // 40-character SHA-1 hash
    std::string name; // file or directory name
};

class Tree : public Object {
public:
    Tree() = default;
    explicit Tree(std::vector<TreeEntry> entries) : entries_(std::move(entries)) {}

    [[nodiscard]] std::string type() const override { return "tree"; }
    [[nodiscard]] std::string payload() const override;
    void deserialize_payload(const std::string& payload) override;

    [[nodiscard]] const std::vector<TreeEntry>& entries() const { return entries_; }
    void add_entry(TreeEntry entry) { entries_.push_back(std::move(entry)); }

private:
    std::vector<TreeEntry> entries_;
};

// 3. Commit class (Represents a commit metadata node)
class Commit : public Object {
public:
    Commit() = default;
    Commit(std::string tree_hash, 
           std::string parent_hash, 
           std::string author, 
           std::string committer, 
           std::chrono::system_clock::time_point timestamp, 
           std::string message)
        : tree_hash_(std::move(tree_hash))
        , parent_hash_(std::move(parent_hash))
        , author_(std::move(author))
        , committer_(std::move(committer))
        , timestamp_(timestamp)
        , message_(std::move(message)) {}

    [[nodiscard]] std::string type() const override { return "commit"; }
    [[nodiscard]] std::string payload() const override;
    void deserialize_payload(const std::string& payload) override;

    // Getters
    [[nodiscard]] const std::string& tree_hash() const { return tree_hash_; }
    [[nodiscard]] const std::string& parent_hash() const { return parent_hash_; }
    [[nodiscard]] const std::string& author() const { return author_; }
    [[nodiscard]] const std::string& committer() const { return committer_; }
    [[nodiscard]] std::chrono::system_clock::time_point timestamp() const { return timestamp_; }
    [[nodiscard]] const std::string& message() const { return message_; }

private:
    std::string tree_hash_;
    std::string parent_hash_;
    std::string author_;
    std::string committer_;
    std::chrono::system_clock::time_point timestamp_;
    std::string message_;
};

} // namespace cvcs
