#include "indexer.h"
#include <algorithm>
#include <cctype>
#include <fstream>
#include <iostream>
#include <sstream>
#include <filesystem>

#ifdef _WIN32
#include <windows.h>
#include <cstdio>
#include <cwchar>
#endif

namespace fs = std::filesystem;

namespace {

// 文本扩展名白名单
const std::vector<std::string> kTextExts = {
    ".txt", ".md", ".markdown", ".cpp", ".cc", ".cxx", ".c", ".h", ".hpp",
    ".py", ".js", ".ts", ".json", ".xml", ".yaml", ".yml", ".csv", ".tsv",
    ".html", ".css", ".log", ".ini", ".cfg", ".toml", ".sh", ".bat",
};

// 单文件内容上限（避免读入超大文件把内存打爆）
const std::size_t kMaxFileSize = 10 * 1024 * 1024;  // 10 MB

std::string toLower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return std::tolower(c); });
    return s;
}

// 提取匹配位置附近的上下文片段（前后各约 40 字符）
std::string makeSnippet(const std::string& text, std::size_t pos, std::size_t len) {
    const std::size_t ctx = 40;
    std::size_t start = pos > ctx ? pos - ctx : 0;
    std::size_t end = std::min(text.size(), pos + len + ctx);
    // 对齐 UTF-8 字符边界，避免切断多字节中文（否则开头/结尾出现乱码）
    while (start > 0 && (static_cast<unsigned char>(text[start]) & 0xC0) == 0x80) --start;
    while (end < text.size() && (static_cast<unsigned char>(text[end]) & 0xC0) == 0x80) ++end;
    std::string s = text.substr(start, end - start);
    // 去掉换行，避免片段串行
    std::replace(s.begin(), s.end(), '\n', ' ');
    std::replace(s.begin(), s.end(), '\r', ' ');
    return s;
}

}  // namespace

bool FileIndexer::isTextFile(const std::string& filename) {
    std::string lower = toLower(filename);
    for (const auto& ext : kTextExts)
        if (lower.size() >= ext.size() &&
            lower.compare(lower.size() - ext.size(), ext.size(), ext) == 0)
            return true;
    return false;
}

std::string FileIndexer::readText(const std::string& path) {
    std::error_code ec;
    auto sz = fs::file_size(path, ec);
    if (ec || sz == 0 || sz > kMaxFileSize) return "";
    std::string buf(sz, '\0');
#ifdef _WIN32
    // Windows 下 ifstream 无法打开含中文(非ASCII)的窄字符路径，
    // 改用宽字符 _wfopen（UTF-8 → UTF-16）。
    int wlen = MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, nullptr, 0);
    std::wstring wpath(wlen, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, &wpath[0], wlen);
    FILE* f = _wfopen(wpath.c_str(), L"rb");
    if (!f) return "";
    std::size_t n = fread(buf.data(), 1, static_cast<std::size_t>(sz), f);
    fclose(f);
    buf.resize(n);
#else
    std::ifstream in(path, std::ios::binary);
    if (!in) return "";
    in.read(buf.data(), static_cast<std::streamsize>(sz));
    buf.resize(static_cast<std::size_t>(in.gcount()));
#endif
    return buf;
}

void FileIndexer::walk(const std::string& dir, std::vector<Document>& out) const {
    std::error_code ec;
    fs::directory_iterator it(dir, fs::directory_options::skip_permission_denied, ec);
    if (ec) return;
    for (const auto& entry : it) {
        std::error_code e2;
        if (entry.is_directory(e2)) {
            walk(entry.path().string(), out);
        } else if (entry.is_regular_file(e2)) {
            std::string path = entry.path().string();
            std::string filename = entry.path().filename().string();
            // 跳过 findex 自己的索引文件和临时文件
            std::string lowerFn = toLower(filename);
            if (lowerFn.find("desktop_index") != std::string::npos ||
                lowerFn.find(".vecs.npy") != std::string::npos ||
                lowerFn.find(".paths.json") != std::string::npos ||
                lowerFn.find(".tmp") != std::string::npos) continue;
            std::string content;
            std::size_t size = 0;
            std::error_code e3;
            size = fs::file_size(path, e3);
            if (isTextFile(filename)) {
                content = readText(path);   // 文本文件才读内容
            }
            // 所有文件都索引（至少按文件名可搜），文本文件额外带内容
            Document d{path, filename, content, size};
            out.push_back(std::move(d));
        }
    }
}

std::vector<Document> FileIndexer::scan(const std::string& rootDir) const {
    std::vector<Document> docs;
    std::cout << "扫描目录: " << rootDir << std::endl;
    walk(rootDir, docs);
    std::cout << "索引完成: " << docs.size() << " 个文本文件" << std::endl;
    return docs;
}

void SearchEngine::build(std::vector<Document> docs) {
    docs_ = std::move(docs);
}

std::vector<SearchResult> SearchEngine::search(const std::string& query, std::size_t limit) const {
    std::vector<SearchResult> results;
    if (query.empty()) return results;

    std::string q = query;
    std::string ql = toLower(query);

    for (const auto& doc : docs_) {
        int score = 0;
        std::string snippet;
        bool hit = false;

        // 1) 文件名匹配（权重最高）
        std::string fnl = toLower(doc.filename);
        if (fnl.find(ql) != std::string::npos) {
            score += 1000;
            hit = true;
            if (snippet.empty()) snippet = "[文件名命中] " + doc.filename;
        }

        // 2) 内容匹配（统计出现次数）
        std::string cl = toLower(doc.content);
        std::size_t pos = 0;
        int count = 0;
        while ((pos = cl.find(ql, pos)) != std::string::npos) {
            count++;
            if (snippet.empty())
                snippet = makeSnippet(doc.content, pos, q.size());
            pos += ql.size();
        }
        if (count >= 2) {   // 内容至少出现 2 次才算命中，过滤"碰巧出现一次"的噪声
            score += count;
            hit = true;
        }

        if (hit) {
            results.push_back(SearchResult{&doc, score, snippet});
        }
    }

    // 按得分降序排序
    std::sort(results.begin(), results.end(),
              [](const SearchResult& a, const SearchResult& b) {
                  return a.score > b.score;
              });
    if (results.size() > limit) results.resize(limit);
    return results;
}
