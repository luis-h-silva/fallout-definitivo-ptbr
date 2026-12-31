#!/usr/bin/env python3
"""holodiscos.py LARGURAS PIPBOY.MSG : ajusta as linhas dos holodiscos à tela.

O jogo não quebra essas linhas sozinho: cada mensagem é uma linha pronta. Só as
que passam da largura mudam, e a sobra desce para a linha seguinte.

LARGURAS vem do robô: SELFTEST=1 SELFTEST_TOUR=widths ./fallout-ce 2>&1 | grep '^WIDTH'
"""
import re
import sys

LIMITE = 346  # 350 da tela do Pip-Boy, menos a margem
FIM, PARAGRAFO = "**END-DISK**", "**END-PAR**"

largura = {}
for linha in open(sys.argv[1]):
    _, fonte, letra, valor = linha.split()
    if fonte == "101":
        largura[int(letra)] = int(valor)


def medir(texto):
    return sum(largura[b] for b in texto.encode("cp1252"))


def arrumar(linhas):
    saida, i, linhas = [], 0, list(linhas)
    while i < len(linhas):
        atual = linhas[i]
        if atual in (FIM, PARAGRAFO) or medir(atual) <= LIMITE:
            saida.append(atual)
            i += 1
            continue
        palavras, sobra = atual.split(" "), []
        while len(palavras) > 1 and medir(" ".join(palavras)) > LIMITE:
            sobra.insert(0, palavras.pop())
        saida.append(" ".join(palavras))
        resto = " ".join(sobra)
        seguinte = linhas[i + 1] if i + 1 < len(linhas) else FIM
        # Título, lista e fim de parágrafo não recebem a sobra.
        if seguinte in (FIM, PARAGRAFO) or seguinte[:1] in "•-*" or atual[-1:] in ":":
            linhas[i] = resto
        else:
            linhas[i + 1] = resto + " " + seguinte
            i += 1
    return saida


caminho = sys.argv[2]
bruto = open(caminho, "rb").read()
quebra = "\r\n" if b"\r\n" in bruto else "\n"
texto = bruto.decode("cp1252").replace("\r\n", "\n")

mudadas = 0
for disco in range(1, 40):
    base = 1000 * disco
    blocos = [m for m in re.finditer(r"(?m)^\{(\d+)\}\{([^}]*)\}\{([^}]*)\}[^\n]*\n", texto) if base <= int(m.group(1)) < base + 500]
    if not blocos:
        continue
    linhas = [b.group(3) for b in blocos]
    if FIM not in linhas:
        continue
    novas = arrumar(linhas)
    if novas == linhas:
        continue
    mudadas += sum(1 for l in linhas if medir(l) > LIMITE)
    assert len(novas) < 500
    corpo = "".join("{%d}{}{%s}\n" % (base + n, l) for n, l in enumerate(novas))
    texto = texto[: blocos[0].start()] + corpo + texto[blocos[-1].end():]

open(caminho, "wb").write(texto.replace("\n", quebra).encode("cp1252"))
print("linhas largas demais:", mudadas)
