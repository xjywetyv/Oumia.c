#!/usr/bin/env python3
"""Oumia 底座代码能力自动评测：8 道经典题，执行判分"""
import json, re, subprocess, sys, os

BIN = "/root/.codebuddy/artifact/2f8a7d30-9c21-4f0b-1d9a-94e888690000/research/llama.cpp-ref/build/bin/llama-cli"
RUN = "/workspace/Oumia.c/codemax2/codemax2-run.sh"

TASKS = [
    ("two_sum", "def two_sum(nums, target):", "assert two_sum([2,7,11,15],9)==[0,1]; assert two_sum([3,2,4],6)==[1,2]; assert two_sum([3,3],6)==[0,1]",
     "实现 two_sum(nums, target)，返回两数之和等于 target 的两个下标列表（任意一解）"),
    ("is_palindrome", "def is_palindrome(s):", "assert is_palindrome('A man, a plan, a canal: Panama')==True; assert is_palindrome('race a car')==False; assert is_palindrome('')==True",
     "实现 is_palindrome(s)，忽略大小写与非字母数字字符判断回文"),
    ("roman_to_int", "def roman_to_int(s):", "assert roman_to_int('III')==3; assert roman_to_int('LVIII')==58; assert roman_to_int('MCMXCIV')==1994",
     "实现 roman_to_int(s)，罗马数字转整数"),
    ("max_subarray", "def max_subarray(nums):", "assert max_subarray([-2,1,-3,4,-1,2,1,-5,4])==6; assert max_subarray([1])==1; assert max_subarray([5,4,-1,7,8])==23",
     "实现 max_subarray(nums)，返回最大子数组和（Kadane）"),
    ("binary_search", "def binary_search(nums, target):", "assert binary_search([-1,0,3,5,9,12],9)==4; assert binary_search([-1,0,3,5,9,12],2)==-1; assert binary_search([5],5)==0",
     "实现 binary_search(nums, target)，有序数组二分查找返回下标，找不到返回 -1"),
    ("valid_parentheses", "def valid_parentheses(s):", "assert valid_parentheses('()[]{}')==True; assert valid_parentheses('(]')==False; assert valid_parentheses('{[()]}')==True; assert valid_parentheses('')==True",
     "实现 valid_parentheses(s)，判断括号串是否有效"),
    ("merge_sorted", "def merge_sorted(a, b):", "assert merge_sorted([1,3,5],[2,4,6])==[1,2,3,4,5,6]; assert merge_sorted([], [1])==[1]; assert merge_sorted([1,1,2],[1,3])==[1,1,1,2,3]",
     "实现 merge_sorted(a, b)，合并两个有序列表为一个有序列表"),
    ("climb_stairs", "def climb_stairs(n):", "assert climb_stairs(2)==2; assert climb_stairs(3)==3; assert climb_stairs(10)==89; assert climb_stairs(1)==1",
     "实现 climb_stairs(n)，每次爬 1 或 2 阶，求到第 n 阶的方法数"),
]

KW = json.dumps({"oum_thinking": False, "oum_style": "brief",
                 "oum_format": "只输出一个Python代码块，用```python包裹，不写解释"})

def gen(model, task):
    env = dict(os.environ, OM_MODEL=model, OM_N_PREDICT="240", OM_TEMP="0", OM_KWARGS=KW)
    prompt = f"用Python实现：{task[3]}。第一行必须是 def {task[0]}("
    r = subprocess.run([RUN, "-p", prompt], capture_output=True, text=True, env=env, timeout=180)
    return r.stdout

def extract(out):
    m = re.search(r"```python\n(.*?)```", out, re.S)
    if m: return m.group(1)
    m = re.search(r"(def \w+\(.*?)(?:\n\n|\Z)", out, re.S)
    if m: return m.group(1)
    return None

def judge(code, test):
    if not code: return "NO_CODE"
    try:
        ns = {}
        exec(code, ns)
        exec(test, ns)
        return "PASS"
    except Exception as e:
        return f"ERR:{type(e).__name__}"

def run_eval(model, label):
    scores = {}
    for t in TASKS:
        out = gen(model, t)
        code = extract(out)
        res = judge(code, t[2])
        scores[t[0]] = res
        print(f"  [{label}] {t[0]}: {res}", flush=True)
    p = sum(1 for v in scores.values() if v == "PASS")
    print(f"  == {label}: {p}/{len(TASKS)} ==", flush=True)
    return p, scores

if __name__ == "__main__":
    models = [
        ("/workspace/Oumia.c/Oumia-codemax2-3B.gguf", "当前底座"),
        ("/workspace/Oumia.c/codemax2/gkd-oum.gguf", "GKD蒸馏"),
    ]
    total = {}
    for m, label in models:
        p, s = run_eval(m, label)
        total[label] = p
    print("\n===== 汇总 =====")
    for label, p in total.items():
        print(f"{label}: {p}/{len(TASKS)}")
