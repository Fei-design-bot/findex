#ifndef FINDEX_INDEXER_H
#define FINDEX_INDEXER_H

#include "document.h"
#include <vector>
#include <string>

// 文件索引器：递归扫描目录、读取文本文件、建立可搜索的文档集合
class FileIndexer {
public:
    // 扫描目录，读取所有文本文件，返回文档列表（打印进度）
    std::vector<Document> scan(const std::string& rootDir) const;

private:
    // 判断扩展名是否为可索引的文本类型
    static bool isTextFile(const std::string& filename);
    // 读取一个文本文件内容；失败或过大返回空串
    static std::string readText(const std::string& path);
    // 递归遍历目录
    void walk(const std::string& dir, std::vector<Document>& out) const;
};

// 搜索引擎：对文档集合做关键词搜索（阶段1：子串匹配，支持中文）
class SearchEngine {
public:
    // 装载文档集合
    void build(std::vector<Document> docs);
    // 按查询词搜索，返回按相关度排序的结果（最多 limit 条）
    std::vector<SearchResult> search(const std::string& query, std::size_t limit) const;
    std::size_t size() const { return docs_.size(); }

private:
    std::vector<Document> docs_;
};

#endif
