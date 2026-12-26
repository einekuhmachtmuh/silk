#!/usr/bin/env python3
import argparse
import hashlib
import pathlib
import struct
import sys

MAGIC = 0x07230203
VERSION_1_3 = 0x00010300
OP_ENTRY_POINT, OP_TYPE_FLOAT, OP_TYPE_VECTOR, OP_TYPE_MATRIX = 15, 22, 23, 24
OP_TYPE_STRUCT, OP_TYPE_POINTER, OP_VARIABLE, OP_DECORATE, OP_MEMBER_DECORATE = 30, 32, 59, 71, 72
DEC_BLOCK, DEC_COL_MAJOR, DEC_MATRIX_STRIDE = 2, 5, 7
DEC_LOCATION, DEC_BINDING, DEC_SET, DEC_OFFSET = 30, 33, 34, 35
SC_INPUT, SC_UNIFORM, SC_OUTPUT, SC_PUSH = 1, 2, 3, 9
MODEL_VERTEX, MODEL_FRAGMENT = 0, 4


class AbiError(Exception):
    pass


def read_string(words, start):
    raw = bytearray()
    for index in range(start, len(words)):
        chunk = struct.pack("<I", words[index])
        end = chunk.find(b"\0")
        if end >= 0:
            raw.extend(chunk[:end])
            return raw.decode("utf-8"), index + 1
        raw.extend(chunk)
    raise AbiError("unterminated OpEntryPoint name")


class Module:
    def __init__(self, path):
        self.path = pathlib.Path(path)
        data = self.path.read_bytes()
        if len(data) < 20 or len(data) % 4:
            raise AbiError(f"{path}: invalid SPIR-V byte length")
        self.words = struct.unpack(f"<{len(data)//4}I", data)
        if self.words[0] != MAGIC or self.words[1] != VERSION_1_3:
            raise AbiError(f"{path}: expected SPIR-V 1.3")
        self.types, self.vars, self.dec, self.member_dec, self.entries = {}, {}, {}, {}, []
        self.parse()

    def parse(self):
        i = 5
        while i < len(self.words):
            head = self.words[i]
            count, op = head >> 16, head & 0xffff
            if count < 1 or i + count > len(self.words):
                raise AbiError(f"{self.path}: malformed instruction at word {i}")
            a = self.words[i+1:i+count]
            if op == OP_ENTRY_POINT:
                name, next_i = read_string(a, 2)
                self.entries.append((a[0], a[1], name, tuple(a[next_i:])))
            elif op == OP_TYPE_FLOAT:
                self.types[a[0]] = ("float", a[1])
            elif op == OP_TYPE_VECTOR:
                self.types[a[0]] = ("vector", a[1], a[2])
            elif op == OP_TYPE_MATRIX:
                self.types[a[0]] = ("matrix", a[1], a[2])
            elif op == OP_TYPE_STRUCT:
                self.types[a[0]] = ("struct", tuple(a[1:]))
            elif op == OP_TYPE_POINTER:
                self.types[a[0]] = ("pointer", a[1], a[2])
            elif op == OP_VARIABLE:
                self.vars[a[1]] = (a[0], a[2])
            elif op == OP_DECORATE:
                self.dec.setdefault(a[0], {})[a[1]] = tuple(a[2:])
            elif op == OP_MEMBER_DECORATE:
                self.member_dec.setdefault((a[0], a[1]), {})[a[2]] = tuple(a[3:])
            i += count

    def type(self, ident, kind):
        value = self.types.get(ident)
        if value is None or value[0] != kind:
            raise AbiError(f"{self.path}: type %{ident} is not {kind}")
        return value

    def vec(self, ident, n):
        _, component, count = self.type(ident, "vector")
        _, width = self.type(component, "float")
        return count == n and width == 32

    def mat4(self, ident):
        _, column_type, count = self.type(ident, "matrix")
        return count == 4 and self.vec(column_type, 4)

    def pointee(self, variable, storage):
        pointer, actual_storage = self.vars[variable]
        _, pointer_storage, element = self.type(pointer, "pointer")
        if actual_storage != storage or pointer_storage != storage:
            raise AbiError(f"{self.path}: variable %{variable} storage mismatch")
        return element

    def member(self, struct_id, index, decoration):
        return self.member_dec.get((struct_id, index), {}).get(decoration)

    def entry(self, model):
        if sum(1 for e in self.entries if e[0] == model and e[2] == "main") != 1:
            raise AbiError(f"{self.path}: expected one main entry point for model {model}")

    def uniform(self):
        matches = [
            v for v, (_, storage) in self.vars.items()
            if storage == SC_UNIFORM
            and self.dec.get(v, {}).get(DEC_SET) == (0,)
            and self.dec.get(v, {}).get(DEC_BINDING) == (0,)
        ]
        if len(matches) != 1:
            raise AbiError(f"{self.path}: expected one set 0/binding 0 uniform")
        sid = self.pointee(matches[0], SC_UNIFORM)
        members = self.type(sid, "struct")[1]
        if DEC_BLOCK not in self.dec.get(sid, {}) or len(members) != 5:
            raise AbiError(f"{self.path}: malformed frame uniform Block")
        for index, offset in enumerate((0, 64, 128, 144, 160)):
            if self.member(sid, index, DEC_OFFSET) != (offset,):
                raise AbiError(f"{self.path}: frame member {index} offset mismatch")
        if not self.mat4(members[0]) or not self.mat4(members[1]):
            raise AbiError(f"{self.path}: frame mat4 layout mismatch")
        if any(not self.vec(members[index], 4) for index in (2, 3, 4)):
            raise AbiError(f"{self.path}: frame vec4 layout mismatch")
        for index in (0, 1):
            layout = self.member_dec.get((sid, index), {})
            if DEC_COL_MAJOR not in layout or self.member(sid, index, DEC_MATRIX_STRIDE) != (16,):
                raise AbiError(f"{self.path}: matrix must be column-major with stride 16")

    def push(self):
        matches = [v for v, (_, storage) in self.vars.items() if storage == SC_PUSH]
        if len(matches) != 1:
            raise AbiError(f"{self.path}: expected one push-constant variable")
        sid = self.pointee(matches[0], SC_PUSH)
        members = self.type(sid, "struct")[1]
        if DEC_BLOCK not in self.dec.get(sid, {}) or len(members) != 2:
            raise AbiError(f"{self.path}: malformed material push Block")
        for index, offset in enumerate((0, 16)):
            if self.member(sid, index, DEC_OFFSET) != (offset,) or not self.vec(members[index], 4):
                raise AbiError(f"{self.path}: push-constant member layout mismatch")

    def locations(self, storage, expected):
        found = {}
        for v, (_, actual_storage) in self.vars.items():
            if actual_storage != storage:
                continue
            loc = self.dec.get(v, {}).get(DEC_LOCATION)
            if loc is None:
                continue
            if len(loc) != 1 or loc[0] in found:
                raise AbiError(f"{self.path}: duplicate/malformed Location")
            found[loc[0]] = self.pointee(v, storage)
        if set(found) != set(expected):
            raise AbiError(f"{self.path}: locations {sorted(found)} != {sorted(expected)}")
        for loc, count in expected.items():
            if count == 1:
                if self.types.get(found[loc]) != ("float", 32):
                    raise AbiError(f"{self.path}: location {loc} must be a 32-bit float scalar")
            elif not self.vec(found[loc], count):
                raise AbiError(f"{self.path}: location {loc} must be float vec{count}")


def digest(path):
    return hashlib.sha256(pathlib.Path(path).read_bytes()).hexdigest()


def clean(value):
    return " ".join(value.replace("\r", " ").replace("\n", " ").split())


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--vertex", required=True)
    ap.add_argument("--fragment", required=True)
    ap.add_argument("--manifest", required=True)
    ap.add_argument("--ndk-revision", required=True)
    ap.add_argument("--glslc-version", required=True)
    ap.add_argument("--spirv-val-version", required=True)
    args = ap.parse_args()

    vert, frag = Module(args.vertex), Module(args.fragment)
    vert.entry(MODEL_VERTEX)
    frag.entry(MODEL_FRAGMENT)
    vert.uniform()
    frag.uniform()
    frag.push()
    vert.locations(SC_INPUT, {0: 3, 1: 3, 2: 2, 3: 4})
    vert.locations(SC_OUTPUT, {1: 3, 2: 3, 3: 2, 4: 1, 5: 3})
    frag.locations(SC_INPUT, {1: 3, 2: 3, 3: 2, 4: 1, 5: 3})
    frag.locations(SC_OUTPUT, {0: 4})

    root = pathlib.Path(__file__).resolve().parent.parent
    lines = [
        "schema_version=7",
        "target_environment=vulkan1.1",
        "spirv_version=1.3",
        f"ndk_revision={clean(args.ndk_revision)}",
        f"glslc_version={clean(args.glslc_version)}",
        f"spirv_val_version={clean(args.spirv_val_version)}",
        f"vertex_source_sha256={digest(root / 'shaders/vulkan/scene.vert')}",
        f"fragment_source_sha256={digest(root / 'shaders/vulkan/scene.frag')}",
        f"vertex_spirv_sha256={digest(args.vertex)}",
        f"fragment_spirv_sha256={digest(args.fragment)}",
        "scene_abi_version=3",
        "vertex_stride=48",
        "shader_vertex_inputs=location0:vec3;location1:vec3;location2:vec2;location3:vec4",
        "shader_vertex_outputs=location1:vec3;location2:vec3;location3:vec2;location4:float;location5:vec3",
        "shader_fragment_inputs=location1:vec3;location2:vec3;location3:vec2;location4:float;location5:vec3",
        "varying_semantic_location4=hosiery-visual-stretch;source=vertex-auxiliary.w",
        "varying_semantic_location5=world-position;source=vertex-body-model-times-position;consumer=hosiery-fragment-derivative-bump",
        "pipeline_vertex_attribute_0=R32G32B32_SFLOAT;offset=0;semantic=position",
        "pipeline_vertex_attribute_1=R32G32B32_SFLOAT;offset=12;semantic=normal",
        "pipeline_vertex_attribute_2=R32G32_SFLOAT;offset=24;semantic=uv",
        "pipeline_vertex_attribute_3=R32G32B32A32_SFLOAT;offset=32;semantic=layout-auxiliary",
        "pipeline_auxiliary_layout=abdomen-height.x;hosiery.rest-wale.xyz,stretch.w;otherwise-zero",
        "frame_uniform=set:0;binding:0;std140;size:176;offsets:0,64,128,144,160",
        "frame_camera_forward=world_direction;homogeneous_w=0;orthographic_view_direction=-camera_forward",
        "frame_matrices=column_major;matrix_stride=16",
        "material_push=fragment;std430;size:32;offsets:0,16",
        "hosiery_material_parameters=preview-coverage-proxy;two-sided-normal-flip;roughness-wale;roughness-course",
        "hosiery_yarn_transmission_preview=base-color-alpha;uncalibrated;effective-alpha=coverage-proxy*(1-transmission-proxy)",
        "opaque_material_alpha=base-color-alpha*parameters-x-opacity-multiplier",
    ]
    manifest = pathlib.Path(args.manifest)
    manifest.parent.mkdir(parents=True, exist_ok=True)
    manifest.write_text("\n".join(lines) + "\n", encoding="utf-8")
    print(f"[vulkan-abi] SPIR-V 1.3 ABI verified; manifest={manifest}")


if __name__ == "__main__":
    try:
        main()
    except (AbiError, OSError, struct.error, ValueError) as error:
        print(f"[vulkan-abi] ERROR: {error}", file=sys.stderr)
        sys.exit(1)
