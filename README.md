# findex — 本地语义文件搜索

一个本地优先的文件搜索工具：既支持**关键词搜索**，也支持**语义搜索**（用自然语言按"意思"找文件，而不是只按字面匹配）。

## 两种搜索

| 模式 | 命令 | 说明 |
|---|---|---|
| 关键词搜索 | `findex <目录>` | 文件名/内容子串匹配，支持中文 |
| 语义搜索 | `findex --semantic <目录>` | 用 BGE 中文 embedding，按语义相似度检索 |

**语义搜索的效果**：搜「肾脏」，即使文件名里没有"肾脏"两字，也能命中「肾肿瘤医学影像检测」这类语义相关的文件。

### 真实效果演示（索引桌面 8.5 万个文件后搜「肾脏」）

```
1. AI肾脏项目备份_20261112.tar.gz            (0.612)
2. 肾脏AI论文数据集汇总_开源+非开源.xlsx      (0.549)
3. 肾肿瘤AI论文调研.xlsx                     (0.501)
4. AI生成肾肿瘤CT参考论文整合.xlsx            (0.490)
5. 生成肾肿瘤CT论文调研内容.docx              (0.488)
...
```

即使文件名是「肾肿瘤AI论文调研」(没有"肾脏"两字)，也靠语义排到了前面。

## 编译

```bash
g++ -std=c++17 -O2 src/main.cpp src/indexer.cpp src/semantic.cpp -o findex
# 或 cmake
mkdir build && cd build && cmake .. && cmake --build .
```

> Windows(MinGW) 下加 `-static-libgcc -static-libstdc++`（CMakeLists 已处理）。

## 使用

```bash
# 关键词搜索
./findex C:\Users\cfy\Desktop

# 语义搜索（首次会计算所有文件的向量，几分钟）
./findex --semantic C:\Users\cfy\Desktop
```

语义搜索需要同目录下存在 `embed_tool.py` 和 `models/`，且 Python 环境装有 `onnxruntime` 和 `tokenizers`：

```bash
pip install onnxruntime tokenizers
```

## 架构

```
findex.exe (C++)
├── 文件遍历、索引、交互          → C++
├── 关键词搜索（倒排/子串匹配）    → C++
├── 语义搜索（余弦相似度检索）     → C++
└── embedding 计算（模型推理）     → 调用 embed_tool.py (Python + onnxruntime)
```

C++ 是主程序和引擎，Python 只做"算向量"这一件事（被 C++ 通过 system 调用）。

## 技术要点

- `std::filesystem` 递归遍历；Windows 中文路径用 `_wfopen`（UTF-8→UTF-16）
- 控制台统一 UTF-8（`SetConsoleCP/OutputCP`），解决中文乱码
- 语义模型：`BGE-small-zh` 量化版（24MB，512 维），余弦相似度检索
- tokenizer 用现成的 `tokenizers` 库（不自造轮子）

## 路线图

- [x] 关键词搜索（C++）
- [x] 语义搜索（C++ 引擎 + Python embedding）
- [ ] 内容 embedding（现在只算文件名，不算文件内容）
- [ ] 向量检索加速（hnswlib，文件量大时）
- [ ] PDF 文档解析（pdfium）
