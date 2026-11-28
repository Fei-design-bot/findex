#include "indexer.h"
#include "semantic.h"
#include <iostream>
#include <string>
#include <filesystem>

#ifdef _WIN32
#include <windows.h>
#endif

namespace fs = std::filesystem;

// 收集目录下所有文件的完整路径
static std::vector<std::string> collectAllFiles(const std::string& dir) {
    std::vector<std::string> paths;
    std::error_code ec;
    fs::recursive_directory_iterator it(dir, fs::directory_options::skip_permission_denied, ec);
    for (const auto& e : it) {
        if (e.is_regular_file()) paths.push_back(e.path().string());
    }
    return paths;
}

static void printKeywordResult(const SearchResult& r, int rank) {
    std::cout << rank << ". " << r.doc->path << "\n"
              << "   (" << r.score << " 分) " << r.snippet << "\n";
}

static void printSemanticResult(const std::pair<float, std::string>& r, int rank) {
    std::cout << rank << ". " << r.second << "\n"
              << "   (语义相似度 " << r.first << ")\n";
}

int main(int argc, char* argv[]) {
#ifdef _WIN32
    // 统一控制台输入输出为 UTF-8，保证中文文件名/输入/输出编码一致
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif

    bool semantic = false;
    std::string dir = ".";
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--semantic" || a == "-s") semantic = true;
        else dir = a;
    }

    std::string exeDir = fs::absolute(argv[0]).parent_path().string();
    std::string toolPath = exeDir + "/embed_tool.py";

    if (semantic) {
        // ===== 语义搜索模式 =====
        std::vector<std::string> paths = collectAllFiles(dir);
        if (paths.empty()) {
            std::cout << "目录里没有文件。" << std::endl;
            return 0;
        }
        SemanticSearch sem;
        sem.build(toolPath, paths);
        std::cout << "\n已就绪，输入自然语言搜索，:q 退出\n" << std::endl;
        std::string query;
        while (true) {
            std::cout << "语义搜索> ";
            std::getline(std::cin, query);
            if (query == ":q" || query == ":quit") break;
            if (query.empty()) continue;
            auto results = sem.search(toolPath, query, 10);
            if (results.empty()) { std::cout << "  没有结果。" << std::endl; continue; }
            int rank = 1;
            for (const auto& r : results) printSemanticResult(r, rank++);
            std::cout << std::endl;
        }
    } else {
        // ===== 关键词搜索模式 =====
        FileIndexer indexer;
        auto docs = indexer.scan(dir);
        if (docs.empty()) {
            std::cout << "没有找到可索引的文本文件。" << std::endl;
            return 0;
        }
        SearchEngine engine;
        engine.build(std::move(docs));
        std::cout << "\n已就绪，输入关键词搜索（支持中文，:q 退出）\n" << std::endl;
        std::string query;
        while (true) {
            std::cout << "搜索> ";
            std::getline(std::cin, query);
            if (query == ":q" || query == ":quit") break;
            if (query.empty()) continue;
            auto results = engine.search(query, 10);
            if (results.empty()) { std::cout << "  没有匹配结果。" << std::endl; continue; }
            int rank = 1;
            for (const auto& r : results) printKeywordResult(r, rank++);
            std::cout << std::endl;
        }
    }
    return 0;
}
