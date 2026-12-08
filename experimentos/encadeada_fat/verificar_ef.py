#!/usr/bin/env python3
"""Confere os CSVs de exp_encadeada_fat antes de virarem grafico/slide.
Uso: python verificar_ef.py [ef_resultados.csv] [ef_leituras.csv] [--sementes N]
Sai com codigo 1 se alguma verificacao falhar. Requer: pandas

Verificacoes (cada uma imprime OK ou ERRO):
  estrutura   sementes por configuracao == N (e >= 5), sem duplicatas, os dois
              mecanismos em toda configuracao, impl == real
  carga       os dois mecanismos receberam a mesma carga (mesmas tentativas)
  contagem    criados + falhas == tentativas; nenhuma falha por fragmentacao externa
  execucao    dif_execucao == 0 (adaptador da equipe == execucao direta)
  formulas    FAT: memoria == N*p e 0 ponteiros no disco; encadeada: ponteiros ==
              blocos_dados*p e 0 de memoria; blocos sem indiretos
  leituras    FAT: leituras_medias == 1 exato; encadeada: |obs - teorico| / ep < 4
              (a media amostrada de 200 leituras bate com a esperanca exata)
  remocao     FAT gasta 0 leituras ao remover; encadeada > 0 quando ha remocoes
  posicao     ef_leituras.csv: 0 erros; min == max == teorico para todo k
"""
import sys
import pandas as pd

args = [a for a in sys.argv[1:] if not a.startswith("--")]
res = args[0] if len(args) > 0 else "ef_resultados.csv"
leit = args[1] if len(args) > 1 else "ef_leituras.csv"
esperadas = int(sys.argv[sys.argv.index("--sementes") + 1]) if "--sementes" in sys.argv else 10
Z_MAX = 4.0

erros = []
def conferir(nome, ok, detalhe=""):
    print(f"  {'OK  ' if ok else 'ERRO'} {nome}" + (f": {detalhe}" if detalhe and not ok else ""))
    if not ok:
        erros.append(nome)

df = pd.read_csv(res)
CHAVES = ["exp", "metodo", "tam_bloco", "tam_ponteiro", "blocos", "tam_min", "tam_max", "distribuicao", "prob_remocao"]
SEM_MET = [c for c in CHAVES if c != "metodo"]
print(f"{res}: {len(df)} linhas, experimentos {sorted(df.exp.unique())}")

n = df.groupby(CHAVES)["semente"].nunique()
conferir("estrutura: sementes por configuracao", (n == esperadas).all() and n.min() >= 5,
         f"contagens {n.value_counts().to_dict()}, esperado {esperadas}")
conferir("estrutura: sem linhas duplicadas", not df.duplicated(CHAVES + ["semente"]).any())
m = df.groupby(SEM_MET + ["semente"])["metodo"].nunique()
conferir("estrutura: encadeada e fat em toda configuracao", (m == 2).all(), f"{(m != 2).sum()} configuracoes incompletas")
conferir("estrutura: implementacoes reais", (df.impl == "real").all(), str(sorted(df[df.impl != "real"].metodo.unique())))

t = df.groupby(SEM_MET + ["semente"])["tentativas"].nunique()
conferir("carga: mesmas tentativas nos dois mecanismos", (t == 1).all())
conferir("contagem: criados + falhas == tentativas", ((df.criados + df.falhas_espaco + df.falhas_frag) == df.tentativas).all())
conferir("contagem: nenhuma falha por fragmentacao externa", (df.falhas_frag == 0).all())
conferir("execucao: adaptador == execucao direta", (df.dif_execucao == 0).all(), f"{(df.dif_execucao != 0).sum()} linhas divergentes")

fat, enc = df[df.metodo == "fat"], df[df.metodo == "encadeada"]
conferir("formulas: memoria da FAT == N * p", (fat.memoria_bytes == fat.blocos * fat.tam_ponteiro).all())
conferir("formulas: FAT sem ponteiros no disco", (fat.disco_ponteiros_bytes == 0).all())
conferir("formulas: ponteiros da encadeada == blocos_dados * p", (enc.disco_ponteiros_bytes == enc.blocos_dados * enc.tam_ponteiro).all())
conferir("formulas: encadeada sem memoria auxiliar", (enc.memoria_bytes == 0).all())
conferir("formulas: nenhum bloco indireto", (df.blocos_indiretos == 0).all() and (df.blocos_usados == df.blocos_dados).all())

conferir("leituras: FAT sempre 1", ((fat.leituras_medias - 1.0).abs() < 1e-9).all())
e = enc[enc.leituras_ep > 0]
z = ((e.leituras_medias - e.leituras_teoricas) / e.leituras_ep).abs()
conferir(f"leituras: encadeada amostrada == teorica (|z| < {Z_MAX:g})", (z < Z_MAX).all(),
         f"max |z| = {z.max():.2f} em {int((z >= Z_MAX).sum())} linhas")
print(f"       (max |z| = {z.max():.2f}; media de z = {((e.leituras_medias - e.leituras_teoricas) / e.leituras_ep).mean():+.2f}, esperado ~0)")

conferir("remocao: FAT gasta 0 leituras", (fat.leit_remocao_media == 0).all())
conferir("remocao: encadeada gasta leituras quando remove", (enc[enc.remocoes > 0].leit_remocao_media > 0).all())

try:
    lp = pd.read_csv(leit)
    print(f"{leit}: {len(lp)} linhas, {int(lp.amostras.sum())} leituras conferidas")
    conferir("posicao: 0 erros de bloco/leituras", lp.erros.sum() == 0, f"{int(lp.erros.sum())} erros")
    conferir("posicao: min == max == teorico", ((lp.leituras_min == lp.leituras_teoricas) &
                                                (lp.leituras_max == lp.leituras_teoricas)).all())
    conferir("posicao: sementes", lp.semente.nunique() == esperadas, f"{lp.semente.nunique()} sementes")
except FileNotFoundError:
    print(f"  (sem {leit}: verificacao de posicao pulada)")

if erros:
    print(f"FALHOU: {len(erros)} verificacoes")
    sys.exit(1)
print("OK: CSVs consistentes")
