#include "semantic.h"
#include <fstream>
#include <sstream>
#include <iostream>
#include <cstdlib>
#include <cstdio>
#include <cmath>
#include <algorithm>

namespace {

const std::size_t EMBED_DIM = 512;

// 调用 embed_tool.py：写入文本（每行一个）到临时文件，读回每行一个向量
std::vector<std::vector<float>> embedBatch(const std::string& toolPath,
                                           const std::vector<std::string>& texts) {
    std::vector<std::vector<float>> result;
    const std::string inFile = toolPath + ".in.tmp";
    const std::string outFile = toolPath + ".out.tmp";

    // 写输入
    {
        std::ofstream fin(inFile, std::ios::binary);
        for (const auto& t : texts) fin << t << "\n";
    }
    // 调用 Python（stdin 重定向批量模式）
    std::string cmd = "python \"" + toolPath + "\" < \"" + inFile + "\" > \"" + outFile + "\" 2>nul";
    std::system(cmd.c_str());

    // 读输出：每行一个 512 维向量
    std::ifstream fout(outFile);
    std::string line;
    while (std::getline(fout, line)) {
        std::istringstream iss(line);
        std::vector<float> v;
        v.reserve(EMBED_DIM);
        float x;
        while (iss >> x) v.push_back(x);
        if (!v.empty()) result.push_back(std::move(v));
    }
    std::remove(inFile.c_str());
    std::remove(outFile.c_str());
    return result;
}

// 调用 embed_tool.py --text 模式：算单个文本（查询词）的向量
std::vector<std::vector<float>> embedText(const std::string& toolPath, const std::string& text) {
    std::vector<std::vector<float>> result;
    const std::string inFile = toolPath + ".in.tmp";
    const std::string outFile = toolPath + ".out.tmp";
    {
        std::ofstream fin(inFile, std::ios::binary);
        fin << text << "\n";
    }
    std::string cmd = "python \"" + toolPath + "\" --text < \"" + inFile + "\" > \"" + outFile + "\" 2>nul";
    std::system(cmd.c_str());
    std::ifstream fout(outFile);
    std::string line;
    while (std::getline(fout, line)) {
        std::istringstream iss(line);
        std::vector<float> v;
        float x;
        while (iss >> x) v.push_back(x);
        if (!v.empty()) result.push_back(std::move(v));
    }
    std::remove(inFile.c_str());
    std::remove(outFile.c_str());
    return result;
}

}  // namespace

void SemanticSearch::build(const std::string& toolPath, const std::vector<std::string>& paths) {
    paths_ = paths;
    vecs_.clear();
    std::cout << "正在计算语义向量（" << paths.size()
              << " 个文件，含文件名+内容摘要，可能需要几分钟）..." << std::endl;
    // 一次加载模型：传文件路径，embed_tool.py 读文件名+内容摘要算 embedding
    vecs_ = embedBatch(toolPath, paths);
    std::cout << "语义索引完成：" << vecs_.size() << " 个向量" << std::endl;
}

void SemanticSearch::save(const std::string& vecBin, const std::string& namesTxt) const {
    std::ofstream fv(vecBin, std::ios::binary);
    for (const auto& v : vecs_)
        fv.write(reinterpret_cast<const char*>(v.data()),
                 static_cast<std::streamsize>(v.size() * sizeof(float)));
    std::ofstream fn(namesTxt, std::ios::binary);
    for (const auto& n : paths_) fn << n << "\n";
}

bool SemanticSearch::load(const std::string& vecBin, const std::string& namesTxt) {
    vecs_.clear();
    paths_.clear();
    std::ifstream fv(vecBin, std::ios::binary);
    std::ifstream fn(namesTxt);
    if (!fv || !fn) return false;
    std::string line;
    while (std::getline(fn, line)) {
        if (!line.empty()) paths_.push_back(line);
    }
    std::vector<float> buf(EMBED_DIM);
    for (std::size_t i = 0; i < paths_.size(); ++i) {
        fv.read(reinterpret_cast<char*>(buf.data()),
                static_cast<std::streamsize>(EMBED_DIM * sizeof(float)));
        if (fv.gcount() != static_cast<std::streamsize>(EMBED_DIM * sizeof(float))) break;
        vecs_.push_back(buf);
    }
    return !vecs_.empty();
}

std::vector<std::pair<float, std::string>> SemanticSearch::search(
        const std::string& toolPath, const std::string& query, std::size_t topk) const {
    std::vector<std::pair<float, std::string>> result;
    if (vecs_.empty()) return result;

    // 查询词算向量（单个，--text 模式）
    auto qv = embedText(toolPath, query);
    if (qv.empty() || qv[0].size() != EMBED_DIM) return result;
    const auto& q = qv[0];

    // 余弦相似度（向量已 L2 归一化，点积即可）
    std::vector<std::pair<float, std::size_t>> scored;
    scored.reserve(vecs_.size());
    for (std::size_t i = 0; i < vecs_.size(); ++i) {
        const auto& v = vecs_[i];
        if (v.size() != EMBED_DIM) continue;
        float s = 0.0f;
        for (std::size_t k = 0; k < EMBED_DIM; ++k) s += v[k] * q[k];
        scored.emplace_back(s, i);
    }
    std::partial_sort(scored.begin(),
                      scored.begin() + std::min(topk, scored.size()),
                      scored.end(),
                      [](const auto& a, const auto& b) { return a.first > b.first; });
    for (std::size_t i = 0; i < topk && i < scored.size(); ++i)
        result.emplace_back(scored[i].first, paths_[scored[i].second]);
    return result;
}
