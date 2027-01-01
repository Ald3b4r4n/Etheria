"""Junta engine/assets/race (regras e sons da raça que vem com o Etheria) e engine/assets/art (o baú e os frascos), mais
os retratos da história, de art/story, em engine/assets/pack/files.pack.

Formato: "ETPF", quantos arquivos, e para cada um: nome (24 bytes), início e tamanho (u32).
Uso: python scripts/pack_files.py
"""
import pathlib
import struct

ROOT = pathlib.Path(__file__).resolve().parent.parent
ASSETS = ROOT / "engine" / "assets"


def main() -> None:
    files = sorted(p for d in (ASSETS / "race", ASSETS / "art", ROOT / "art" / "story") for p in d.rglob("*") if p.is_file())
    at = 8 + 32 * len(files)
    head, body = b"ETPF" + struct.pack("<I", len(files)), b""
    for p in files:
        data, name = p.read_bytes(), p.name.encode("ascii")
        if len(name) > 24:
            raise SystemExit(f"nome longo demais: {p.name}")
        head += name.ljust(24, b"\0") + struct.pack("<2I", at + len(body), len(data))
        body += data
    out = ASSETS / "pack" / "files.pack"
    out.write_bytes(head + body)
    print(out.name, len(files), "arquivos", len(head + body) // 1024, "KB")


if __name__ == "__main__":
    main()
