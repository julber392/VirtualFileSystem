#pragma once
#include <string>
#include <unordered_map>
#include <memory>
#include <vector>
#include <optional>

namespace vfs {

enum class NodeType { File, Directory };

struct Node {
    std::string name;
    Node* parent;
    explicit Node(std::string name, Node* parent=nullptr) : name(std::move(name)), parent(parent) {}
    virtual ~Node() = default;
    virtual NodeType type() const = 0;
    virtual std::unique_ptr<Node> clone(Node* newParent) const = 0;
};

struct File : public Node {
    std::string content;
    explicit File(std::string name, Node* parent=nullptr) : Node(std::move(name), parent) {}
    NodeType type() const override { return NodeType::File; }
    std::unique_ptr<Node> clone(Node* newParent) const override {
        auto f = std::make_unique<File>(name, newParent);
        f->content = content;
        return f;
    }
};

struct Directory : public Node {
    std::unordered_map<std::string, std::unique_ptr<Node>> children;
    explicit Directory(std::string name, Node* parent=nullptr) : Node(std::move(name), parent) {}
    NodeType type() const override { return NodeType::Directory; }
    std::unique_ptr<Node> clone(Node* newParent) const override;

    bool exists(const std::string& childName) const;
    Node* get(const std::string& childName) const;
    Node* add(std::unique_ptr<Node> node);
    bool remove(const std::string& childName);
    std::vector<std::string> list() const;
};

struct Vfs {
    std::unique_ptr<Directory> root;
    Directory* cwd;

    Vfs();
    std::string pwd() const;
    Directory* mkdir(const std::string& path);
    File* touch(const std::string& path);
    Node* resolve(const std::string& path) const; // returns nullptr if not found
    Directory* resolveDir(const std::string& path) const;
    File* resolveFile(const std::string& path) const;
    bool cd(const std::string& path);
    bool rm(const std::string& path, bool recursive);
    bool write(const std::string& path, const std::string& data);
    std::optional<std::string> cat(const std::string& path) const;
    bool mv(const std::string& from, const std::string& to);
    bool cp(const std::string& from, const std::string& to);
    std::string tree(const std::string& startPath = "") const;
};

// utils
std::vector<std::string> splitPath(const std::string& path);
bool isAbsolute(const std::string& path);
std::string joinPath(const std::vector<std::string>& parts);
}

