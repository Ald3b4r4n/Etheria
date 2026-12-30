"""Leitor do contêiner XCR ("xcr File 1.00") de Warlords Battlecry III.

Cabeçalho (28 bytes): assinatura[20], quantidade u32, tamanho total u32.
Tabela: registros de 532 bytes: nome[256], caminho original[256], offset u32,
tamanho u32, reservado u32, checksum u32, marcas u32. Nome e caminho terminam em
zero; o que vem depois do zero é lixo de memória do empacotador.

O bit 0 das marcas diz que a entrada está cifrada por substituição de bytes. A
tabela sai de um gerador congruencial de 16 bits: cada valor novo vira a cifra do
próximo byte em claro, e os repetidos são descartados.
"""
import struct
import sys
from dataclasses import dataclass
from pathlib import Path

HEADER = 28
RECORD = 532
CIPHER_SEED = 0x2D8


def _cipher_tables():
    encode, seen, state = [], set(), CIPHER_SEED
    while len(encode) < 256:
        state = (state * 0x6255 + 0x3619) & 0xFFFF
        value = min(255, (state << 8) // 65535)
        if value not in seen:
            seen.add(value)
            encode.append(value)
    decode = bytearray(256)
    for plain, coded in enumerate(encode):
        decode[coded] = plain
    return bytes(encode), bytes(decode)


ENCODE, DECODE = _cipher_tables()


@dataclass
class Entry:
    name: str
    path: str
    offset: int
    size: int
    reserved: int
    checksum: int
    marks: int


class Xcr:
    def __init__(self, path):
        self.path = Path(path)
        self.data = self.path.read_bytes()
        if self.data[:9] != b"xcr File ":
            raise ValueError(f"{path}: não é um XCR")
        self.flags, self.count, self.total = struct.unpack_from("<III", self.data, 16)
        self.entries = []
        for i in range(self.count):
            at = HEADER + i * RECORD
            name = self._text(at)
            origin = self._text(at + 256)
            self.entries.append(Entry(name, origin, *struct.unpack_from("<5I", self.data, at + 512)))

    def _text(self, at):
        return self.data[at:at + 256].split(b"\0", 1)[0].decode("latin-1")

    def read(self, entry):
        raw = self.data[entry.offset:entry.offset + entry.size]
        return raw.translate(DECODE) if entry.marks & 1 else raw

    def by_name(self):
        return {e.name.upper(): e for e in self.entries}


def extract(source, target):
    for file in sorted(Path(source).rglob("*.xcr")):
        xcr = Xcr(file)
        out = Path(target) / file.relative_to(source).with_suffix("")
        out.mkdir(parents=True, exist_ok=True)
        for e in xcr.entries:
            (out / Path(e.name).name).write_bytes(xcr.read(e))


if __name__ == "__main__":
    extract(sys.argv[1], sys.argv[2])
