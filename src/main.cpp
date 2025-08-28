#include "vfs.hpp"
#include <iostream>
#include <sstream>
#include <vector>
#include <cctype>

using namespace vfs;

static std::vector<std::string> tokenize(const std::string& line) {
    std::vector<std::string> tokens;
    std::string cur;
    bool inQuotes = false;
    char quoteChar = 0;
    for (size_t i=0;i<line.size();++i) {
        char c = line[i];
        if (inQuotes) {
            if (c == quoteChar) { inQuotes = false; tokens.push_back(cur); cur.clear(); }
            else cur.push_back(c);
        } else {
            if (std::isspace(static_cast<unsigned char>(c))) {
                if (!cur.empty()) { tokens.push_back(cur); cur.clear(); }
            } else if (c == '"' || c=='\'') {
                if (!cur.empty()) { tokens.push_back(cur); cur.clear(); }
                inQuotes = true; quoteChar = c;
            } else {
                cur.push_back(c);
            }
        }
    }
    if (!cur.empty()) tokens.push_back(cur);
    return tokens;
}

static void printHelp() {
    std::cout << "Commands:\n"
              << "  pwd\n"
              << "  ls [path]\n"
              << "  mkdir <path>\n"
              << "  touch <path>\n"
              << "  cd <path>|..|/\n"
              << "  write <file> <text or \"quoted text\">\n"
              << "  cat <file>\n"
              << "  rm <path> [-r|--recursive]\n"
              << "  mv <from> <to>\n"
              << "  cp <from> <to>\n"
              << "  tree [path]\n"
              << "  help\n"
              << "  exit\n";
}

int main() {
    Vfs v;
    std::cout << "In-Memory VFS (C++17). Type 'help' for commands.\n";
    std::string line;
    while (std::cout << (v.pwd().empty()?"/":v.pwd()) << " > " && std::getline(std::cin, line)) {
        auto t = tokenize(line);
        if (t.empty()) continue;
        const std::string& cmd = t[0];
        try {
            if (cmd == "help") {
                printHelp();
            } else if (cmd == "pwd") {
                std::cout << (v.pwd().empty()?"/":v.pwd()) << "\n";
            } else if (cmd == "ls") {
                Directory* d = nullptr;
                if (t.size() == 1) d = v.cwd;
                else d = v.resolveDir(t[1]);
                if (!d) { std::cout << "No such directory\n"; continue; }
                auto items = d->list();
                for (auto& name : items) {
                    auto n = d->get(name);
                    std::cout << name << (n->type()==NodeType::Directory?"/":"") << "\n";
                }
            } else if (cmd == "mkdir") {
                if (t.size()<2) { std::cout << "Usage: mkdir <path>\n"; continue; }
                if (!v.mkdir(t[1])) std::cout << "mkdir failed\n";
            } else if (cmd == "touch") {
                if (t.size()<2) { std::cout << "Usage: touch <path>\n"; continue; }
                if (!v.touch(t[1])) std::cout << "touch failed\n";
            } else if (cmd == "cd") {
                if (t.size()<2) { std::cout << "Usage: cd <path>\n"; continue; }
                if (!v.cd(t[1])) std::cout << "No such directory\n";
            } else if (cmd == "write") {
                if (t.size()<3) { std::cout << "Usage: write <file> <text>\n"; continue; }
                // reconstruct everything after second token as data if not already handled by quotes
                std::string data;
                // if tokens came split, concatenate with spaces starting from t[2]
                for (size_t i=2;i<t.size();++i) {
                    if (i>2) data.push_back(' ');
                    data += t[i];
                }
                if (!v.write(t[1], data)) std::cout << "write failed\n";
            } else if (cmd == "cat") {
                if (t.size()<2) { std::cout << "Usage: cat <file>\n"; continue; }
                auto c = v.cat(t[1]);
                if (!c) std::cout << "No such file\n";
                else std::cout << *c << "\n";
            } else if (cmd == "rm") {
                if (t.size()<2) { std::cout << "Usage: rm <path> [-r]\n"; continue; }
                bool recursive = false;
                if (t.size()>=3 && (t[2]=="-r" || t[2]=="--recursive")) recursive = true;
                if (!v.rm(t[1], recursive)) std::cout << "rm failed (use -r for directories)\n";
            } else if (cmd == "mv") {
                if (t.size()<3) { std::cout << "Usage: mv <from> <to>\n"; continue; }
                if (!v.mv(t[1], t[2])) std::cout << "mv failed\n";
            } else if (cmd == "cp") {
                if (t.size()<3) { std::cout << "Usage: cp <from> <to>\n"; continue; }
                if (!v.cp(t[1], t[2])) std::cout << "cp failed\n";
            } else if (cmd == "tree") {
                std::string start = t.size()>=2 ? t[1] : "";
                auto out = v.tree(start);
                if (out.empty()) std::cout << "No such directory\n";
                else std::cout << out;
            } else if (cmd == "exit" || cmd == "quit") {
                break;
            } else {
                std::cout << "Unknown command. Type 'help'.\n";
            }
        } catch (const std::exception& e) {
            std::cout << "Error: " << e.what() << "\n";
        }
    }
    return 0;
}
