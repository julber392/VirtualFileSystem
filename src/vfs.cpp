#include "vfs.hpp"
#include <sstream>
#include <algorithm>
#include <stack>

using namespace vfs;

std::unique_ptr<Node> Directory::clone(Node* newParent) const {
    auto d = std::make_unique<Directory>(name, newParent);
    for (const auto& [k, v] : children) {
        d->children[k] = v->clone(d.get());
    }
    return d;
}

bool Directory::exists(const std::string& childName) const {
    return children.find(childName) != children.end();
}

Node* Directory::get(const std::string& childName) const {
    auto it = children.find(childName);
    if (it == children.end()) return nullptr;
    return it->second.get();
}

Node* Directory::add(std::unique_ptr<Node> node) {
    auto name = node->name;
    node->parent = this;
    auto it = children.emplace(name, std::move(node));
    if (!it.second) return nullptr;
    return it.first->second.get();
}

bool Directory::remove(const std::string& childName) {
    return children.erase(childName) > 0;
}

std::vector<std::string> Directory::list() const {
    std::vector<std::string> out;
    out.reserve(children.size());
    for (auto& [k, _] : children) out.push_back(k);
    std::sort(out.begin(), out.end());
    return out;
}

std::vector<std::string> vfs::splitPath(const std::string& path) {
    std::vector<std::string> parts;
    std::string cur;
    for (char c : path) {
        if (c == '/') {
            if (!cur.empty()) { parts.push_back(cur); cur.clear(); }
        } else {
            cur.push_back(c);
        }
    }
    if (!cur.empty()) parts.push_back(cur);
    return parts;
}

bool vfs::isAbsolute(const std::string& path) {
    return !path.empty() && path[0] == '/';
}

std::string vfs::joinPath(const std::vector<std::string>& parts) {
    std::ostringstream oss;
    for (size_t i=0;i<parts.size();++i) {
        oss << "/" << parts[i];
    }
    std::string s = oss.str();
    return s.empty() ? "/" : s;
}

Vfs::Vfs() {
    root = std::make_unique<Directory>("", nullptr);
    cwd = root.get();
}

std::string Vfs::pwd() const {
    std::vector<std::string> parts;
    const Node* cur = cwd;
    while (cur && cur->parent) {
        parts.push_back(cur->name);
        cur = cur->parent;
    }
    std::reverse(parts.begin(), parts.end());
    return joinPath(parts);
}

Node* Vfs::resolve(const std::string& path) const {
    const Directory* start = isAbsolute(path) ? root.get() : cwd;
    auto parts = splitPath(path);
    const Node* cur = start;
    for (const auto& p : parts) {
        if (p == ".") continue;
        if (p == "..") {
            cur = cur && cur->parent ? cur->parent : cur;
            continue;
        }
        if (!cur || cur->type() != NodeType::Directory) return nullptr;
        const Directory* d = static_cast<const Directory*>(cur);
        cur = d->get(p);
        if (!cur) return nullptr;
    }
    return const_cast<Node*>(cur);
}

Directory* Vfs::resolveDir(const std::string& path) const {
    auto n = resolve(path);
    if (n && n->type() == NodeType::Directory) return static_cast<Directory*>(n);
    return nullptr;
}

File* Vfs::resolveFile(const std::string& path) const {
    auto n = resolve(path);
    if (n && n->type() == NodeType::File) return static_cast<File*>(n);
    return nullptr;
}

Directory* Vfs::mkdir(const std::string& path) {
    auto parts = splitPath(path);
    Directory* cur = isAbsolute(path) ? root.get() : cwd;
    for (size_t i=0;i<parts.size();++i) {
        const auto& p = parts[i];
        if (p == "." || p.empty()) continue;
        if (p == "..") { cur = cur->parent ? static_cast<Directory*>(cur->parent) : cur; continue; }
        Node* existing = cur->get(p);
        if (existing) {
            if (existing->type() != NodeType::Directory) return nullptr;
            cur = static_cast<Directory*>(existing);
        } else {
            auto nd = std::make_unique<Directory>(p, cur);
            auto raw = nd.get();
            cur->add(std::move(nd));
            cur = raw;
        }
    }
    return cur;
}

File* Vfs::touch(const std::string& path) {
    auto parts = splitPath(path);
    if (parts.empty()) return nullptr;
    std::vector<std::string> dirs(parts.begin(), parts.end()-1);
    std::string fname = parts.back();
    Directory* dir = isAbsolute(path) ? root.get() : cwd;
    for (auto& p : dirs) {
        if (p == "." || p.empty()) continue;
        if (p == "..") { dir = dir->parent ? static_cast<Directory*>(dir->parent) : dir; continue; }
        Node* n = dir->get(p);
        if (!n) {
            auto nd = std::make_unique<Directory>(p, dir);
            auto raw = nd.get();
            dir->add(std::move(nd));
            dir = raw;
        } else if (n->type() == NodeType::Directory) {
            dir = static_cast<Directory*>(n);
        } else {
            return nullptr; // path conflicts with file
        }
    }
    if (dir->exists(fname)) {
        Node* n = dir->get(fname);
        if (n->type() == NodeType::File) return static_cast<File*>(n);
        return nullptr; // name conflict
    }
    auto f = std::make_unique<File>(fname, dir);
    auto raw = static_cast<File*>(f.get());
    dir->add(std::move(f));
    return raw;
}

bool Vfs::cd(const std::string& path) {
    if (path == "/" || path == "") { cwd = root.get(); return true; }
    if (auto d = resolveDir(path)) { cwd = d; return true; }
    return false;
}

static void collectForDelete(Directory* parent, const std::string& name) {
    // unique_ptr cleanup happens via erase
    parent->remove(name);
}

bool Vfs::rm(const std::string& path, bool recursive) {
    // find parent dir and child name
    auto parts = splitPath(path);
    if (parts.empty()) return false;
    std::vector<std::string> dirs(parts.begin(), parts.end()-1);
    std::string target = parts.back();
    Directory* dir = isAbsolute(path) ? root.get() : cwd;
    for (auto& p : dirs) {
        if (p == "." || p.empty()) continue;
        if (p == "..") { dir = dir->parent ? static_cast<Directory*>(dir->parent) : dir; continue; }
        Node* n = dir->get(p);
        if (!n || n->type() != NodeType::Directory) return false;
        dir = static_cast<Directory*>(n);
    }
    Node* n = dir->get(target);
    if (!n) return false;
    if (n->type() == NodeType::File) {
        return dir->remove(target);
    } else {
        if (!recursive) return false;
        return dir->remove(target);
    }
}

bool Vfs::write(const std::string& path, const std::string& data) {
    File* f = resolveFile(path);
    if (!f) f = touch(path);
    if (!f) return false;
    f->content = data;
    return true;
}

std::optional<std::string> Vfs::cat(const std::string& path) const {
    if (auto f = resolveFile(path)) return f->content;
    return std::nullopt;
}

static Directory* ensureParentDir(Vfs& v, const std::string& path, std::string& last) {
    auto parts = splitPath(path);
    if (parts.empty()) return nullptr;
    last = parts.back();
    parts.pop_back();
    Directory* dir = isAbsolute(path) ? v.root.get() : v.cwd;
    for (auto& p : parts) {
        if (p == "." || p.empty()) continue;
        if (p == "..") { dir = dir->parent ? static_cast<Directory*>(dir->parent) : dir; continue; }
        Node* n = dir->get(p);
        if (!n) {
            auto nd = std::make_unique<Directory>(p, dir);
            auto raw = nd.get();
            dir->add(std::move(nd));
            dir = raw;
        } else if (n->type() != NodeType::Directory) {
            return nullptr;
        } else dir = static_cast<Directory*>(n);
    }
    return dir;
}

bool Vfs::mv(const std::string& from, const std::string& to) {
    Node* src = resolve(from);
    if (!src) return false;
    // find src parent and key
    auto fromParts = splitPath(from);
    Directory* srcParent = nullptr;
    std::string srcName;
    if (fromParts.empty()) return false;
    srcName = fromParts.back();
    fromParts.pop_back();
    srcParent = isAbsolute(from) ? root.get() : cwd;
    for (auto& p : fromParts) {
        if (p == "." || p.empty()) continue;
        if (p == "..") { srcParent = srcParent->parent ? static_cast<Directory*>(srcParent->parent) : srcParent; continue; }
        Node* n = srcParent->get(p);
        if (!n || n->type()!=NodeType::Directory) return false;
        srcParent = static_cast<Directory*>(n);
    }
    std::string dstName;
    Directory* dstParent = ensureParentDir(*this, to, dstName);
    if (!dstParent) return false;
    if (dstParent->exists(dstName)) return false;
    // move unique_ptr between maps
    std::unique_ptr<Node> moving;
    auto it = srcParent->children.find(srcName);
    if (it == srcParent->children.end()) return false;
    moving = std::move(it->second);
    srcParent->children.erase(it);
    moving->name = dstName;
    moving->parent = dstParent;
    dstParent->children[dstName] = std::move(moving);
    return true;
}

bool Vfs::cp(const std::string& from, const std::string& to) {
    Node* src = resolve(from);
    if (!src) return false;
    std::string dstName;
    Directory* dstParent = ensureParentDir(*this, to, dstName);
    if (!dstParent) return false;
    if (dstParent->exists(dstName)) return false;
    auto copy = src->clone(dstParent);
    copy->name = dstName;
    dstParent->children[dstName] = std::move(copy);
    return true;
}

static void buildTree(const Directory* d, std::ostringstream& oss, const std::string& prefix) {
    auto entries = d->list();
    for (size_t i=0;i<entries.size();++i) {
        bool last = i+1==entries.size();
        const std::string& name = entries[i];
        const Node* n = d->get(name);
        oss << prefix << (last ? "└── " : "├── ") << name;
        if (n->type() == NodeType::Directory) {
            oss << "/\n";
            buildTree(static_cast<const Directory*>(n), oss, prefix + (last ? "    " : "│   "));
        } else {
            oss << "\n";
        }
    }
}

std::string Vfs::tree(const std::string& startPath) const {
    const Directory* start = startPath.empty() ? cwd : resolveDir(startPath);
    if (!start) return {};
    std::ostringstream oss;
    oss << ".\n";
    buildTree(start, oss, "");
    return oss.str();
}
