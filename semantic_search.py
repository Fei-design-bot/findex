# -*- coding: utf-8 -*-
"""
semantic_search.py —— 本地语义文件搜索（阶段2：语义检索 demo）

用 BGE-small-zh 中文 embedding 模型，把文件名（去掉扩展名）变成 512 维向量，
按余弦相似度检索。搜索词和文件名即使字面不同、语义相近也能命中。

用法：
  python semantic_search.py build <目录> <索引名>
  python semantic_search.py search <索引名> <查询词>
"""
import os
import sys
import json
import numpy as np
from tokenizers import Tokenizer
import onnxruntime as ort

MODEL_DIR = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'models')


def load():
    tok = Tokenizer.from_file(os.path.join(MODEL_DIR, 'tokenizer.json'))
    sess = ort.InferenceSession(os.path.join(MODEL_DIR, 'model_quantized.onnx'))
    return tok, sess


def embed_one(tok, sess, text):
    """把单条文本编码成 512 维归一化向量（逐个编码，规避 batch padding 的坑）"""
    enc = tok.encode(text)
    ids = enc.ids
    input_ids = np.array([ids], dtype=np.int64)
    attention_mask = np.ones_like(input_ids)
    token_type_ids = np.zeros_like(input_ids)
    out = sess.run(None, {
        'input_ids': input_ids,
        'attention_mask': attention_mask,
        'token_type_ids': token_type_ids,
    })[0]  # (1, seq, 512)
    pooled = out[0].mean(axis=0)  # mean pooling
    pooled = pooled / (np.linalg.norm(pooled) + 1e-9)  # L2 归一化
    return pooled.astype(np.float32)


def build(root_dir, index_name):
    tok, sess = load()
    paths, vecs = [], []
    print(f'扫描 {root_dir} ...', flush=True)
    for root, dirs, files in os.walk(root_dir):
        for f in files:
            path = os.path.join(root, f)
            name = os.path.splitext(f)[0]  # 去掉扩展名
            if not name.strip():
                continue
            vecs.append(embed_one(tok, sess, name))
            paths.append(path)
            if len(paths) % 1000 == 0:
                print(f'  已处理 {len(paths)} 个文件 ...', flush=True)
    vecs = np.stack(vecs)
    np.save(index_name + '.vecs.npy', vecs)
    with open(index_name + '.paths.json', 'w', encoding='utf-8') as fp:
        json.dump(paths, fp, ensure_ascii=False)
    print(f'索引完成：{len(paths)} 个文件，向量已存到 {index_name}.vecs.npy / .paths.json', flush=True)


def search(index_name, query, topk=10):
    tok, sess = load()
    vecs = np.load(index_name + '.vecs.npy')
    with open(index_name + '.paths.json', encoding='utf-8') as fp:
        paths = json.load(fp)
    q = embed_one(tok, sess, query)
    sims = vecs @ q  # 向量已归一化，点积即余弦相似度
    idx = np.argsort(-sims)[:topk]
    for i in idx:
        print(f'{sims[i]:.4f}  {paths[i]}')


if __name__ == '__main__':
    if len(sys.argv) < 2:
        print('用法: python semantic_search.py build <目录> <索引名>')
        print('      python semantic_search.py search <索引名> <查询词>')
        sys.exit(1)
    cmd = sys.argv[1]
    if cmd == 'build' and len(sys.argv) >= 4:
        build(sys.argv[2], sys.argv[3])
    elif cmd == 'search' and len(sys.argv) >= 4:
        search(sys.argv[2], sys.argv[3])
    else:
        print('参数错误')
