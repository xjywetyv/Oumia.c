"""把 kb/*.md 切成块，构建 BM25 检索索引（JSONL）。
用法: python3 build_index.py kb/ index.jsonl
"""
import sys, os, json, re, math
from collections import Counter

def split_blocks(text):
    blocks, cur = [], []
    for line in text.splitlines():
        if line.startswith('## '):
            if cur:
                blocks.append('\n'.join(cur).strip())
                cur = []
            cur.append(line)
        elif cur:
            cur.append(line)
    if cur:
        blocks.append('\n'.join(cur).strip())
    return [b for b in blocks if b]

def tokenize(s):
    s = s.lower()
    return re.findall(r'[\u4e00-\u9fff]+|[a-z0-9_]+', s)

def main():
    kb_dir = sys.argv[1] if len(sys.argv) > 1 else 'kb'
    out = sys.argv[2] if len(sys.argv) > 2 else 'index.jsonl'
    docs = []
    for fn in sorted(os.listdir(kb_dir)):
        if not fn.endswith('.md'):
            continue
        with open(os.path.join(kb_dir, fn), encoding='utf-8') as f:
            for block in split_blocks(f.read()):
                title = block.splitlines()[0].replace('## ', '').strip()
                docs.append({'id': f'{fn}::{title}', 'text': block, 'tokens': tokenize(block)})
    avgdl = sum(len(d['tokens']) for d in docs) / max(len(docs), 1)
    df = Counter()
    for d in docs:
        for t in set(d['tokens']):
            df[t] += 1
    with open(out, 'w', encoding='utf-8') as f:
        meta = {'n': len(docs), 'avgdl': avgdl, 'df': dict(df)}
        f.write(json.dumps({'_meta': meta}, ensure_ascii=False) + '\n')
        for d in docs:
            f.write(json.dumps({'id': d['id'], 'text': d['text'], 'tf': dict(Counter(d['tokens']))}, ensure_ascii=False) + '\n')
    print(f'索引构建完成: {len(docs)} 块 -> {out}')

if __name__ == '__main__':
    main()
