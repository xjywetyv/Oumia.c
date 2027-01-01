import ast
import re
import subprocess
import sys

BIN = "/root/.codebuddy/artifact/2f8a7d30-9c21-4f0b-1d9a-94e888690000/research/llama.cpp-ref/build/bin/llama-cli"
QUESTION = "写一个Pygame 贪吃蛇小游戏"


def run(model, lora=None):
    cmd = [BIN, "-m", model]
    if lora:
        cmd += ["--lora", lora]
    cmd += ["-p", QUESTION, "-n", "1200", "-t", "5", "-c", "4096", "-st"]
    p = subprocess.run(cmd, capture_output=True, text=True, timeout=600)
    out = p.stdout
    return out.split("> " + QUESTION, 1)[-1] if "> " + QUESTION in out else out


def check(text):
    res = {}
    res["has_md_fence"] = "```" in text
    res["has_md_bold"] = "**" in text
    res["five_steps"] = all(f"{i}. " in text for i in range(1, 6))
    blocks = re.findall(r"```[a-zA-Z0-9_+-]*\s*\n(.*?)```", text, re.S)
    code = max(blocks, key=len) if blocks else ""
    if not code:
        lines = text.splitlines()
        start = next((i for i, l in enumerate(lines) if l.startswith("import ") or l.startswith("from ")), None)
        if start is not None:
            end = len(lines)
            for i in range(start + 1, len(lines)):
                if re.match(r"^(运行|请注意|希望|要运行|完整代码|以上|如需)", lines[i].strip()):
                    end = i
                    break
            code = "\n".join(lines[start:end]).strip()
    res["code_chars"] = len(code)
    try:
        tree = ast.parse(code)
        res["syntax_ok"] = True
    except SyntaxError as e:
        res["syntax_ok"] = False
        res["syntax_err"] = str(e)
        return res
    defined = set()
    for node in ast.walk(tree):
        if isinstance(node, ast.Name) and isinstance(node.ctx, ast.Store):
            defined.add(node.id)
        elif isinstance(node, (ast.FunctionDef, ast.ClassDef)):
            defined.add(node.name)
        elif isinstance(node, ast.arg):
            defined.add(node.arg)
        elif isinstance(node, ast.Import):
            for a in node.names:
                defined.add(a.asname or a.name.split(".")[0])
        elif isinstance(node, ast.ImportFrom):
            for a in node.names:
                defined.add(a.asname or a.name)
    builtins = set(dir(__builtins__)) | {"pygame", "sys", "random", "collections", "deque"}
    used = {n.id for n in ast.walk(tree) if isinstance(n, ast.Name) and isinstance(n.ctx, ast.Load)}
    res["undef"] = sorted(used - defined - builtins)
    res["calls_quit_builtin"] = any(
        isinstance(n, ast.Call) and isinstance(n.func, ast.Name) and n.func.id == "quit"
        for n in ast.walk(tree)
    )
    res["has_wasd"] = "K_w" in code and "K_a" in code and "K_s" in code and "K_d" in code
    res["uses_direction_keys"] = "K_LEFT" in code and "K_UP" in code
    res["snake_block_before_def"] = (
        "snake_block" in code and code.find("snake_block") < code.find("snake_block =")
    )
    return res


if __name__ == "__main__":
    for model in sys.argv[1:]:
        text = run(model)
        print("===", model, "===")
        print(check(text))
        print("--- head ---")
        print(text[:400])
