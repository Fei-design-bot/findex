#ifndef FINDEX_SEMANTIC_H
#define FINDEX_SEMANTIC_H

#include <string>
#include <vector>
#include <utility>

// 语义搜索：C++ 做向量检索，embedding 计算交给外部 embed_tool.py（Python + onnxruntime）
class SemanticSearch {
public:
    // 构建语义索引：对每个文件的"文件名（去扩展名）"批量算 embedding（调用 embed_tool.py）
    // toolPath: embed_tool.py 的绝对路径；paths: 文件完整路径
    void build(const std::string& toolPath, const std::vector<std::string>& paths);

    // 保存 / 加载索引（二进制向量 + 路径列表）
    void save(const std::string& vecBin, const std::string& namesTxt) const;
    bool load(const std::string& vecBin, const std::string& namesTxt);

    // 语义搜索：查询词算向量 + 余弦相似度，返回 top-k (相似度, 完整路径)
    std::vector<std::pair<float, std::string>> search(const std::string& toolPath,
                                                      const std::string& query,
                                                      std::size_t topk) const;
    std::size_t size() const { return vecs_.size(); }

private:
    std::vector<std::vector<float>> vecs_;  // 每个文件一个 512 维向量（已 L2 归一化）
    std::vector<std::string> paths_;        // 完整路径
};

#endif
