"""Monta i18n/gametext.tsv, a tradução dos textos que o jogo traz na cópia do jogador.

O repositório não leva os textos originais: cada linha tem só a marca (hash) da frase em inglês e as
traduções. Entrada: linhas "inglês|português|espanhol", em UTF-8, com os números na mesma ordem.
Uso: python scripts/gametext.py entrada.txt [mais.txt ...]   (as linhas novas entram na tabela atual)
"""
import pathlib
import re
import sys

TABLE = pathlib.Path(__file__).resolve().parent.parent / "i18n" / "gametext.tsv"


def key(text: str) -> str:
    """Só letras, números e o sinal antes deles contam; cada número vira #."""
    t = re.sub(r"[0-9]+", "#", text.lower().replace("#", ""))
    return "".join(c for i, c in enumerate(t) if "a" <= c <= "z" or c == "#" or c in "+-" and t[i + 1 : i + 2] == "#")


def mark(text: str) -> str:
    h = 0xCBF29CE484222325
    for b in key(text).encode():
        h = (h ^ b) * 0x100000001B3 & 0xFFFFFFFFFFFFFFFF
    return f"{h:016x}"


def main() -> None:
    table = {}
    if TABLE.exists():
        for line in TABLE.read_text("utf-8").splitlines():
            m, pt, es = line.split("\t")
            table[m] = (pt, es)
    for name in sys.argv[1:]:
        for line in pathlib.Path(name).read_text("utf-8").splitlines():
            if not line.strip():
                continue
            en, pt, es = line.split("|")
            holes = key(en).count("#")
            pt, es = (re.sub(r"\d+", "#", s.strip()) for s in (pt, es))
            if pt.count("#") != holes or es.count("#") != holes:
                sys.exit(f"{name}: números diferentes em {en!r}")
            table[mark(en)] = (pt, es)
    TABLE.parent.mkdir(exist_ok=True)
    TABLE.write_text("".join(f"{m}\t{pt}\t{es}\n" for m, (pt, es) in sorted(table.items())), "utf-8", newline="\n")
    print(len(table), "frases")


if __name__ == "__main__":
    main()
