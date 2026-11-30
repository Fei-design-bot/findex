# -*- coding: utf-8 -*-
"""
embed_tool.py —— embedding 工具，供 C++ 的 findex 调用。

两种模式：
1) 文件路径模式（stdin，每行一个文件路径）：
   读文件名 + 文本内容摘要，算 embedding，每行输出一个 512 维向量。
   供 C++ build 阶段批量调用（一次加载模型）。

2) 文本模式（命令行参数）：
   python embed_tool.py --text "查询词"
   输出一个 512 维向量，供 C++ search 阶段调用。
"""
import sys
import os
import numpy as np
from tokenizers import Tokenizer
import onnxruntime as ort

# Windows 下 stdin/stdout 默认 GBK，这里强制 UTF-8，避免中文读成乱码
if hasattr(sys.stdin, 'reconfigure'):
    sys.stdin.reconfigure(encoding='utf-8')
if hasattr(sys.stdout, 'reconfigure'):
    sys.stdout.reconfigure(encoding='utf-8')

MODEL_DIR = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'models')

_tok = None
_sess = None

TEXT_EXTS = {'.txt', '.md', '.markdown', '.cpp', '.cc', '.cxx', '.c', '.h', '.hpp',
             '.py', '.js', '.ts', '.json', '.xml', '.yaml', '.yml', '.csv', '.tsv',
             '.html', '.css', '.log', '.ini', '.cfg', '.toml', '.sh', '.bat'}


def _load():
    global _tok, _sess
    if _tok is None:
        _tok = Tokenizer.from_file(os.path.join(MODEL_DIR, 'tokenizer.json'))
        _sess = ort.InferenceSession(os.path.join(MODEL_DIR, 'model_quantized.onnx'))
    return _tok, _sess


def embed_one(text):
    tok, sess = _load()
    enc = tok.encode(text)
    input_ids = np.array([enc.ids], dtype=np.int64)
    attention_mask = np.ones_like(input_ids)
    token_type_ids = np.zeros_like(input_ids)
    out = sess.run(None, {
        'input_ids': input_ids,
        'attention_mask': attention_mask,
        'token_type_ids': token_type_ids,
    })[0]
    pooled = out[0].mean(axis=0)
    pooled = pooled / (np.linalg.norm(pooled) + 1e-9)
    return pooled.astype(np.float32)


def make_file_text(path):
    """文件名 + 目录上下文 + 文本内容摘要，作为 embedding 文本"""
    name = os.path.splitext(os.path.basename(path))[0]
    # 目录上下文：取最后 3 级目录名，给短文件名提供语义
    # （纯数字文件名加上目录后，能关联到它所属的主题，而不是和无关词混淆）
    dirpath = os.path.dirname(path)
    dirparts = [p for p in dirpath.replace('\\', '/').split('/') if p]
    ctx = ' '.join(dirparts[-3:]) if dirparts else ''
    summary = ''
    ext = os.path.splitext(path)[1].lower()
    if ext in TEXT_EXTS:
        try:
            with open(path, 'rb') as f:
                data = f.read(2000)  # 前 2000 字节，约 600+ 中文字
            summary = data.decode('utf-8', errors='ignore')
            summary = summary.replace('\n', ' ').replace('\r', ' ')
            summary = summary[:400]  # 截断到 400 字符
        except Exception:
            summary = ''
    elif ext == '.pdf':
        # PDF 用 pypdf 提取前几页文本
        try:
            from pypdf import PdfReader
            reader = PdfReader(path)
            pages = [page.extract_text() or '' for page in reader.pages[:3]]
            summary = ' '.join(pages)
            summary = summary.replace('\n', ' ').replace('\r', ' ')
            summary = summary[:400]
        except Exception:
            summary = ''
    text = (name + ' ' + ctx + ' ' + summary).strip()
    return text[:500]


def print_vec(v):
    print(' '.join(f'{x:.6f}' for x in v))


if __name__ == '__main__':
    if len(sys.argv) > 1 and sys.argv[1] == '--text':
        # 文本模式（查询词）：命令行参数或 stdin
        texts = sys.argv[2:]
        if not texts:
            texts = [l.rstrip('\n') for l in sys.stdin]
        for text in texts:
            if text.strip():
                print_vec(embed_one(text.strip()))
    elif len(sys.argv) > 1:
        # 兼容：直接命令行文本
        for text in sys.argv[1:]:
            if text.strip():
                print_vec(embed_one(text.strip()))
    else:
        # 文件路径模式（stdin，每行一个路径）
        for line in sys.stdin:
            path = line.strip()
            if not path:
                continue
            print_vec(embed_one(make_file_text(path)))
