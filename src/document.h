#ifndef FINDEX_DOCUMENT_H
#define FINDEX_DOCUMENT_H

#include <string>

// 一篇被索引的文档（阶段1：一个文本文件）
struct Document {
    std::string path;      // 完整路径
    std::string filename;  // 文件名（含扩展名）
    std::string content;   // 文本内容
    std::size_t size;      // 字节大小
};

// 一条搜索结果
struct SearchResult {
    const Document* doc;   // 命中的文档
    int score;             // 相关度得分（越高越靠前）
    std::string snippet;   // 匹配位置的上下文片段
};

#endif
