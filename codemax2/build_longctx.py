import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
GGUF_PY = os.environ.get("GGUF_PY", "/root/.codebuddy/artifact/2f8a7d30-9c21-4f0b-1d9a-94e888690000/research/llama.cpp-ref/gguf-py")
sys.path.insert(0, GGUF_PY)
import gguf
from gguf import GGUFReader, GGUFWriter, GGUFValueType

FACTOR = int(os.environ.get("OUMIA_FACTOR", "4"))
ORIG_CTX = int(os.environ.get("OUMIA_ORIG_CTX", "32768"))
LONG_CTX = int(os.environ.get("OUMIA_CTX", str(ORIG_CTX * FACTOR)))
ARCH = os.environ.get("OUMIA_ARCH", "qwen2")
USE_YARN = os.environ.get("OUMIA_YARN", "1") == "1"

ROPE_KEYS = {
    ARCH + ".rope.scaling.type": ("yarn", GGUFValueType.STRING),
    ARCH + ".rope.scaling.factor": (float(FACTOR), GGUFValueType.FLOAT32),
    ARCH + ".rope.scaling.original_context_length": (ORIG_CTX, GGUFValueType.UINT32),
    ARCH + ".rope.scaling.yarn_ext_factor": (1.0, GGUFValueType.FLOAT32),
    ARCH + ".rope.scaling.yarn_beta_fast": (32.0, GGUFValueType.FLOAT32),
    ARCH + ".rope.scaling.yarn_beta_slow": (1.0, GGUFValueType.FLOAT32),
} if USE_YARN else {}


def build(src, dst):
    reader = GGUFReader(src)
    arch = reader.fields[gguf.Keys.General.ARCHITECTURE].contents()
    if isinstance(arch, bytes):
        arch = arch.decode("utf-8")
    if USE_YARN:
        assert arch == ARCH, "unexpected arch: " + arch

    writer = GGUFWriter(dst, arch, endianess=reader.endianess)
    for field in reader.fields.values():
        name = field.name
        if name == gguf.Keys.General.ARCHITECTURE or name.startswith("GGUF."):
            continue
        if name == ARCH + ".context_length" or name in ROPE_KEYS:
            continue
        vt = field.types[0]
        st = field.types[-1] if vt == GGUFValueType.ARRAY else None
        val = field.contents()
        if name == "oumia.runtime.defaults":
            d = json.loads(val)
            d["ctx_size"] = 16384
            d["rope_scaling"] = "none"
            val = json.dumps(d, ensure_ascii=False)
        elif name == "oumia.runtime.presets":
            p = json.loads(val)
            p["longctx"] = {
                "ctx_size": LONG_CTX,
                "temp": 0.5,
                "top_p": 0.9,
                "threads": 8,
                "cache_type_k": "q8_0",
                "cache_type_v": "q8_0",
                "ubatch_size": 256,
                "rope_scaling": "none",
            }
            p["longctx-phone"] = {
                "ctx_size": 32768,
                "temp": 0.6,
                "top_p": 0.9,
                "threads": 4,
                "cache_type_k": "q8_0",
                "cache_type_v": "q8_0",
                "ubatch_size": 256,
                "rope_scaling": "none",
            }
            val = json.dumps(p, ensure_ascii=False)
        elif name == "oumia.version":
            val = os.environ.get("OUMIA_VERSION", "Oumia-codemax2-3B-LongCtx")
        writer.add_key_value(name, val, vt, sub_type=st)

    writer.add_key_value(ARCH + ".context_length", LONG_CTX, GGUFValueType.UINT32)
    for k, (v, t) in ROPE_KEYS.items():
        writer.add_key_value(k, v, t)

    for tensor in reader.tensors:
        writer.add_tensor_info(tensor.name, tensor.data.shape, tensor.data.dtype, tensor.data.nbytes, tensor.tensor_type)
    writer.write_header_to_file()
    writer.write_kv_data_to_file()
    writer.write_ti_data_to_file()
    for tensor in reader.tensors:
        writer.write_tensor_data(tensor.data, tensor_endianess=reader.endianess)
    writer.close()
    reader.data._mmap.close()
    print("longctx ->", dst, "ctx", LONG_CTX, "factor", FACTOR)


if __name__ == "__main__":
    src = sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, "..", "Oumia-codemax2-3B.gguf")
    dst = sys.argv[2] if len(sys.argv) > 2 else os.path.join(HERE, "..", "Oumia-codemax2-3B-LongCtx.gguf")
    build(src, dst)
