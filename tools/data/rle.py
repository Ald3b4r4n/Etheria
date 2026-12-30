"""Decodificador dos sprites RLE de Warlords Battlecry III.

Cabeçalho: sinal[2] ("RS" ou "RL"), tamanho do corpo u32, largura u16, altura u16,
8 paletas de 256 cores de 16 bits (RGB 5-6-5), u32 bytes por tabela de linhas, u32
bytes das tabelas, u16 quantidade de tabelas, u16 reservado.

Corpo: as tabelas de offsets (uma entrada por linha; a tabela n aponta para o ponto
da linha em x = 128 * n) e depois os códigos:
    0x00..0xF9  um pixel com a cor da paleta
    0xFA n      n pixels de sombra cheia
    0xFB..0xFE  um pixel de borda de sombra, do mais escuro ao mais claro
    0xFF n      n pixels transparentes (0xFF 0xFF logo no início: linha vazia)
Os códigos de sombra só existem em "RS"; em "RL" 0x00..0xFE são todos cores.
"""
import struct
from dataclasses import dataclass

import numpy as np

PALETTES = 10
TABLES = PALETTES + 8 * 512
BODY = TABLES + 12
SHADOW_FULL, SKIP = 0xFA, 0xFF


@dataclass
class Sheet:
    kind: str
    width: int
    height: int
    palettes: np.ndarray   # [8][256] RGB565
    index: np.ndarray      # [h][w] código do pixel; 0xFF transparente


def decode(data):
    kind, size, width, height = struct.unpack_from("<2sIHH", data, 0)
    if kind not in (b"RS", b"RL") or size + BODY != len(data):
        raise ValueError("não é um RLE")
    palettes = np.frombuffer(data, "<u2", 8 * 256, PALETTES).reshape(8, 256)
    row_bytes, table_bytes, tables, _ = struct.unpack_from("<IIHH", data, TABLES)
    body = memoryview(data)[BODY:]
    shadowed = kind == b"RS"
    starts = struct.unpack_from(f"<{height}I", body, 0)
    index = np.full((height, width), SKIP, np.uint8)
    for y, at in enumerate(starts):
        row, x = index[y], 0
        if body[at] == SKIP and body[at + 1] == SKIP:
            continue
        while x < width:
            code = body[at]
            if code == SKIP:
                x += body[at + 1]
                at += 2
            elif code == SHADOW_FULL and shadowed:
                n = body[at + 1]
                row[x:x + n] = SHADOW_FULL
                x += n
                at += 2
            else:
                row[x] = code
                x += 1
                at += 1
        if x != width:
            raise ValueError(f"linha {y}: {x} pixels em vez de {width}")
    return Sheet(kind.decode(), width, height, palettes, index)


def rgb565(values):
    v = values.astype(np.uint32)
    r, g, b = v >> 11, (v >> 5) & 63, v & 31
    return np.stack([(r * 255 + 15) // 31, (g * 255 + 31) // 63, (b * 255 + 15) // 31], -1).astype(np.uint8)


def to_rgba(sheet, palette=0, shadow=(110, 90, 65, 40, 20)):
    rgb = rgb565(sheet.palettes[palette])[sheet.index]
    alpha = np.full(sheet.index.shape, 255, np.uint8)
    alpha[sheet.index == SKIP] = 0
    for step, value in enumerate(shadow if sheet.kind == "RS" else ()):
        mask = sheet.index == SHADOW_FULL + step
        rgb[mask] = 0
        alpha[mask] = value
    return np.dstack([rgb, alpha])
