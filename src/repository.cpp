#include "repository.hpp"
#include "utils.hpp"
#include "exception.hpp"
#include "object.hpp"
#include "index.hpp"
#include "diff.hpp"
#include <iostream>
#include <fstream>
#include <sstream>
#include <cstring>

namespace cvcs {

void Repository::init(const std::filesystem::path& path) {
    std::filesystem::path abs_path = std::filesystem::absolute(path);
    std::filesystem::path cvcs_dir = abs_path / ".cvcs";

    if (utils::is_repository_initialized(abs_path)) {
        std::cout << "Reinitialized existing cVCS repository in " << cvcs_dir.string() << "\n";
        return;
    }

    try {
        // Create internal directory structure
        std::filesystem::create_directories(cvcs_dir / "objects");
        std::filesystem::create_directories(cvcs_dir / "refs" / "heads");

        // Initialize HEAD file pointing to refs/heads/main
        utils::write_file(cvcs_dir / "HEAD", "ref: refs/heads/main\n");

        // Initialize an empty index file
        utils::write_file(cvcs_dir / "index", "");

        std::cout << "Initialized empty cVCS repository in " << cvcs_dir.string() << "\n";
    } catch (const std::exception& e) {
        throw RepositoryException("failed to initialize repository: " + std::string(e.what()));
    }
}

std::string Repository::hash_object(const std::filesystem::path& filepath, bool write) {
    std::string content;
    try {
        content = utils::read_file(filepath);
    } catch (const std::exception& e) {
        throw RepositoryException("failed to read file for hashing: " + std::string(e.what()));
    }

    Blob blob(content);
    std::string hash = blob.compute_hash();

    if (write) {
        std::filesystem::path repo_root = utils::find_repository_root();
        blob.write_to_db(repo_root);
    }

    return hash;
}

void Repository::cat_file(const std::string& hash) {
    std::filesystem::path repo_root = utils::find_repository_root();
    std::unique_ptr<Object> obj = Object::read_from_db(repo_root, hash);
    std::cout << obj->payload();
}

namespace {

void stage_path(const std::filesystem::path& path, const std::filesystem::path& repo_root, Index& index) {
    if (std::filesystem::is_directory(path)) {
        for (const auto& entry : std::filesystem::directory_iterator(path)) {
            if (entry.path().filename() == ".cvcs") continue;
            stage_path(entry.path(), repo_root, index);
        }
    } else if (std::filesystem::is_regular_file(path)) {
        std::string rel_path = std::filesystem::relative(path, repo_root).string();
        std::string hash = Repository::hash_object(path, true); // true = write to db
        index.add_entry(rel_path, hash);
    }
}

} // namespace

void Repository::add(const std::filesystem::path& target_path) {
    std::filesystem::path repo_root = utils::find_repository_root();
    std::filesystem::path abs_target = std::filesystem::absolute(target_path);
    
    std::string repo_root_str = repo_root.string();
    std::string abs_target_str = abs_target.string();
    
    if (abs_target_str.find(repo_root_str) != 0) {
        throw RepositoryException("path is outside repository: " + target_path.string());
    }
    
    std::string rel_path_str = std::filesystem::relative(abs_target, repo_root).string();
    if (rel_path_str.find(".cvcs") == 0 || rel_path_str == ".cvcs") {
        throw RepositoryException("cannot stage files inside .cvcs directory");
    }

    Index index;
    index.load(repo_root);

    if (!std::filesystem::exists(abs_target)) {
        // Handle deletion: if previously staged, remove from index (similar to git add for deleted files)
        if (index.entries().find(rel_path_str) != index.entries().end()) {
            index.remove_entry(rel_path_str);
            index.save(repo_root);
            return;
        } else {
            throw RepositoryException("path does not exist: " + target_path.string());
        }
    }

    stage_path(abs_target, repo_root, index);
    index.save(repo_root);
}

std::string Repository::get_head_commit(const std::filesystem::path& repo_root) {
    std::filesystem::path head_path = repo_root / ".cvcs" / "HEAD";
    if (!std::filesystem::exists(head_path)) {
        throw RepositoryException("HEAD reference file missing");
    }

    std::string head_content = utils::read_file(head_path);
    while (!head_content.empty() && (head_content.back() == '\n' || head_content.back() == '\r' || head_content.back() == ' ')) {
        head_content.pop_back();
    }

    if (head_content.rfind("ref: ", 0) == 0) {
        std::string ref_path_str = head_content.substr(5);
        std::filesystem::path ref_path = repo_root / ".cvcs" / ref_path_str;
        if (!std::filesystem::exists(ref_path)) {
            return ""; // Branch unborn
        }
        std::string commit_hash = utils::read_file(ref_path);
        while (!commit_hash.empty() && (commit_hash.back() == '\n' || commit_hash.back() == '\r' || commit_hash.back() == ' ')) {
            commit_hash.pop_back();
        }
        return commit_hash;
    } else {
        return head_content;
    }
}

namespace {

struct MerkleNode {
    std::string name;
    bool is_dir = false;
    std::string hash;
    std::map<std::string, std::shared_ptr<MerkleNode>> children;
};

std::string write_merkle_tree(const std::shared_ptr<MerkleNode>& node, const std::filesystem::path& repo_root) {
    if (!node->is_dir) {
        return node->hash;
    }

    std::vector<TreeEntry> entries;
    for (const auto& [child_name, child_node] : node->children) {
        std::string child_hash = write_merkle_tree(child_node, repo_root);
        TreeEntry entry;
        entry.mode = child_node->is_dir ? "040000" : "100644";
        entry.type = child_node->is_dir ? "tree" : "blob";
        entry.hash = child_hash;
        entry.name = child_name;
        entries.push_back(std::move(entry));
    }

    Tree tree(std::move(entries));
    tree.write_to_db(repo_root);
    return tree.compute_hash();
}

void collect_tree_files(const std::filesystem::path& repo_root, const std::string& tree_hash, const std::string& current_prefix, std::map<std::string, std::string>& files) {
    std::unique_ptr<Object> obj = Object::read_from_db(repo_root, tree_hash);
    Tree* tree = dynamic_cast<Tree*>(obj.get());
    if (!tree) throw RepositoryException("corrupted tree object in database: " + tree_hash);
    
    for (const auto& entry : tree->entries()) {
        std::string path_prefix = current_prefix.empty() ? entry.name : current_prefix + "/" + entry.name;
        if (entry.type == "blob") {
            files[path_prefix] = entry.hash;
        } else if (entry.type == "tree") {
            collect_tree_files(repo_root, entry.hash, path_prefix, files);
        }
    }
}

} // namespace

std::string Repository::commit(const std::string& message) {
    std::filesystem::path repo_root = utils::find_repository_root();
    
    Index index;
    index.load(repo_root);
    
    if (index.entries().empty()) {
        throw RepositoryException("nothing to commit (create/copy files and use \"cvcs add\" to stage)");
    }

    // Compile index into Merkle Tree in-memory structure
    std::shared_ptr<MerkleNode> root_node = std::make_shared<MerkleNode>();
    root_node->name = "";
    root_node->is_dir = true;

    for (const auto& [rel_path, hash] : index.entries()) {
        std::vector<std::string> parts;
        std::stringstream ss(rel_path);
        std::string item;
        while (std::getline(ss, item, '/')) {
            if (!item.empty()) parts.push_back(item);
        }

        std::shared_ptr<MerkleNode> current = root_node;
        for (size_t i = 0; i < parts.size(); ++i) {
            const auto& part = parts[i];
            bool is_last = (i == parts.size() - 1);
            
            if (current->children.find(part) == current->children.end()) {
                auto new_node = std::make_shared<MerkleNode>();
                new_node->name = part;
                new_node->is_dir = !is_last;
                if (is_last) {
                    new_node->hash = hash;
                }
                current->children[part] = new_node;
            }
            current = current->children[part];
        }
    }

    std::string root_tree_hash = write_merkle_tree(root_node, repo_root);
    std::string parent_hash = get_head_commit(repo_root);

    // Set author metadata
    std::string author = "guest <guest@cvcs.local>";
    const char* env_user = std::getenv("USER");
    if (env_user && std::strlen(env_user) > 0) {
        author = std::string(env_user) + " <" + env_user + "@cvcs.local>";
    }
    std::string committer = author;
    auto now = utils::current_time();

    Commit commit_obj(root_tree_hash, parent_hash, author, committer, now, message);
    commit_obj.write_to_db(repo_root);
    std::string commit_hash = commit_obj.compute_hash();

    // Update branch ref or HEAD
    std::filesystem::path head_path = repo_root / ".cvcs" / "HEAD";
    std::string head_content = utils::read_file(head_path);
    while (!head_content.empty() && (head_content.back() == '\n' || head_content.back() == '\r' || head_content.back() == ' ')) {
        head_content.pop_back();
    }

    std::string branch_name = "detached HEAD";
    if (head_content.rfind("ref: ", 0) == 0) {
        std::string ref_path_str = head_content.substr(5);
        std::filesystem::path ref_path = repo_root / ".cvcs" / ref_path_str;
        utils::write_file(ref_path, commit_hash + "\n");
        
        size_t last_slash = ref_path_str.find_last_of('/');
        if (last_slash != std::string::npos) {
            branch_name = ref_path_str.substr(last_slash + 1);
        } else {
            branch_name = ref_path_str;
        }
    } else {
        utils::write_file(head_path, commit_hash + "\n");
    }

    std::string short_hash = commit_hash.substr(0, 7);
    bool is_root = parent_hash.empty();
    std::cout << "[" << branch_name << " " << (is_root ? "(root-commit) " : "") << short_hash << "] " 
              << message.substr(0, message.find('\n')) << "\n";
    std::cout << " " << index.entries().size() << " file(s) staged\n";

    return commit_hash;
}

void Repository::log() {
    std::filesystem::path repo_root = utils::find_repository_root();
    std::string commit_hash = get_head_commit(repo_root);

    if (commit_hash.empty()) {
        std::cout << "fatal: your current branch does not have any commits yet\n";
        return;
    }

    const char* YELLOW = "\033[33m";
    const char* RESET = "\033[0m";

    while (!commit_hash.empty()) {
        std::unique_ptr<Object> obj = Object::read_from_db(repo_root, commit_hash);
        Commit* commit = dynamic_cast<Commit*>(obj.get());
        if (!commit) {
            throw RepositoryException("database object is not a commit: " + commit_hash);
        }

        std::cout << YELLOW << "commit " << commit_hash << RESET << "\n";
        std::cout << "Author: " << commit->author() << "\n";
        std::cout << "Date:   " << utils::format_timestamp(commit->timestamp()) << "\n\n";

        std::stringstream ss(commit->message());
        std::string line;
        while (std::getline(ss, line)) {
            std::cout << "    " << line << "\n";
        }
        std::cout << "\n";

        commit_hash = commit->parent_hash();
    }
}

void Repository::branch(const std::string& branch_name) {
    std::filesystem::path repo_root = utils::find_repository_root();
    std::filesystem::path heads_dir = repo_root / ".cvcs" / "refs" / "heads";

    if (branch_name.empty()) {
        if (!std::filesystem::exists(heads_dir)) {
            return;
        }

        std::filesystem::path head_path = repo_root / ".cvcs" / "HEAD";
        std::string head_content = utils::read_file(head_path);
        while (!head_content.empty() && (head_content.back() == '\n' || head_content.back() == '\r' || head_content.back() == ' ')) {
            head_content.pop_back();
        }

        std::string active_branch;
        if (head_content.rfind("ref: refs/heads/", 0) == 0) {
            active_branch = head_content.substr(16);
        }

        const char* GREEN = "\033[32m";
        const char* RESET = "\033[0m";

        for (const auto& entry : std::filesystem::directory_iterator(heads_dir)) {
            std::string name = entry.path().filename().string();
            if (name == active_branch) {
                std::cout << "* " << GREEN << name << RESET << "\n";
            } else {
                std::cout << "  " << name << "\n";
            }
        }
    } else {
        std::string commit_hash = get_head_commit(repo_root);
        if (commit_hash.empty()) {
            throw RepositoryException("fatal: Not a valid object name: 'main' (cannot create branch from unborn branch)");
        }

        std::filesystem::path branch_path = heads_dir / branch_name;
        if (std::filesystem::exists(branch_path)) {
            throw RepositoryException("fatal: A branch named '" + branch_name + "' already exists");
        }

        utils::write_file(branch_path, commit_hash + "\n");
    }
}

void Repository::checkout(const std::string& target) {
    std::filesystem::path repo_root = utils::find_repository_root();
    std::filesystem::path branch_path = repo_root / ".cvcs" / "refs" / "heads" / target;
    std::filesystem::path head_path = repo_root / ".cvcs" / "HEAD";

    std::string target_commit_hash;
    bool is_branch = false;

    if (std::filesystem::exists(branch_path)) {
        std::string content = utils::read_file(branch_path);
        while (!content.empty() && (content.back() == '\n' || content.back() == '\r' || content.back() == ' ')) {
            content.pop_back();
        }
        target_commit_hash = content;
        is_branch = true;
    } else {
        if (target.size() == 40) {
            std::filesystem::path obj_path = repo_root / ".cvcs" / "objects" / target.substr(0, 2) / target.substr(2);
            if (std::filesystem::exists(obj_path)) {
                target_commit_hash = target;
            }
        }
    }

    if (target_commit_hash.empty()) {
        throw RepositoryException("error: pathspec '" + target + "' did not match any file(s) known to cvcs");
    }

    std::unique_ptr<Object> obj = Object::read_from_db(repo_root, target_commit_hash);
    Commit* commit = dynamic_cast<Commit*>(obj.get());
    if (!commit) {
        throw RepositoryException("target object is not a commit: " + target_commit_hash);
    }

    std::map<std::string, std::string> target_files;
    collect_tree_files(repo_root, commit->tree_hash(), "", target_files);

    Index current_index;
    current_index.load(repo_root);

    // Delete files in CWD that are currently tracked but not in target commit
    for (const auto& [rel_path, hash] : current_index.entries()) {
        if (target_files.find(rel_path) == target_files.end()) {
            std::filesystem::path disk_path = repo_root / rel_path;
            if (std::filesystem::exists(disk_path)) {
                std::filesystem::remove(disk_path);
                
                std::filesystem::path parent = disk_path.parent_path();
                while (parent != repo_root && std::filesystem::exists(parent) && std::filesystem::is_empty(parent)) {
                    std::filesystem::remove(parent);
                    parent = parent.parent_path();
                }
            }
        }
    }

    // Write target files to workspace
    for (const auto& [rel_path, blob_hash] : target_files) {
        std::unique_ptr<Object> blob_obj = Object::read_from_db(repo_root, blob_hash);
        Blob* blob = dynamic_cast<Blob*>(blob_obj.get());
        if (!blob) throw RepositoryException("corrupted blob object: " + blob_hash);

        std::filesystem::path disk_path = repo_root / rel_path;
        utils::write_file(disk_path, blob->content());
    }

    // Reconstruct index matching the target tree
    Index new_index;
    for (const auto& [rel_path, blob_hash] : target_files) {
        new_index.add_entry(rel_path, blob_hash);
    }
    new_index.save(repo_root);

    // Update HEAD ref
    if (is_branch) {
        utils::write_file(head_path, "ref: refs/heads/" + target + "\n");
        std::cout << "Switched to branch '" << target << "'\n";
    } else {
        utils::write_file(head_path, target_commit_hash + "\n");
        std::cout << "Note: switching to '" << target.substr(0, 7) << "' (detached HEAD)\n";
        std::cout << "HEAD is now at " << target.substr(0, 7) << "... " 
                  << commit->message().substr(0, commit->message().find('\n')) << "\n";
    }
}

void Repository::diff() {
    std::filesystem::path repo_root = utils::find_repository_root();
    Index index;
    index.load(repo_root);

    const char* RED = "\033[31m";
    const char* GREEN = "\033[32m";
    const char* RESET = "\033[0m";
    const char* BOLD = "\033[1m";

    bool has_diff = false;

    for (const auto& [rel_path, staged_hash] : index.entries()) {
        std::filesystem::path disk_path = repo_root / rel_path;
        std::string staged_content;
        try {
            std::unique_ptr<Object> obj = Object::read_from_db(repo_root, staged_hash);
            Blob* blob = dynamic_cast<Blob*>(obj.get());
            if (blob) staged_content = blob->content();
        } catch (...) {
            continue;
        }

        if (!std::filesystem::exists(disk_path)) {
            has_diff = true;
            std::cout << BOLD << "diff --cvcs a/" << rel_path << " b/" << rel_path << RESET << "\n";
            std::cout << "deleted file\n";
            std::vector<DiffElement> diffs = compute_diff(staged_content, "");
            for (const auto& el : diffs) {
                if (el.type == DiffType::DELETE) {
                    std::cout << RED << "-" << el.line << RESET << "\n";
                }
            }
            continue;
        }

        std::string disk_content = utils::read_file(disk_path);
        if (staged_content == disk_content) {
            continue;
        }

        has_diff = true;
        std::cout << BOLD << "diff --cvcs a/" << rel_path << " b/" << rel_path << RESET << "\n";
        std::cout << "index " << staged_hash.substr(0, 7) << "\n";
        std::cout << "--- a/" << rel_path << "\n";
        std::cout << "+++ b/" << rel_path << "\n";

        std::vector<DiffElement> diffs = compute_diff(staged_content, disk_content);
        for (const auto& el : diffs) {
            if (el.type == DiffType::DELETE) {
                std::cout << RED << "-" << el.line << RESET << "\n";
            } else if (el.type == DiffType::INSERT) {
                std::cout << GREEN << "+" << el.line << RESET << "\n";
            } else {
                std::cout << " " << el.line << "\n";
            }
        }
    }

    if (!has_diff) {
        std::cout << "No modifications in working directory relative to index.\n";
    }
}

} // namespace cvcs
