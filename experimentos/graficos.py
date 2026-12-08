#!/usr/bin/env python3
"""Le o CSV de experimentos.c e gera os graficos (media +- desvio entre sementes).
Uso: python3 graficos.py [resultados.csv] [pasta_saida]
Requer: pandas, matplotlib, numpy"""
import os, sys
import numpy as np
import pandas as pd
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

CSV = sys.argv[1] if len(sys.argv) > 1 else "resultados.csv"
OUT = sys.argv[2] if len(sys.argv) > 2 else "graficos"
os.makedirs(OUT, exist_ok=True)
df = pd.read_csv(CSV)
TODOS = ["contigua", "encadeada", "fat", "inode"]
COR = {"contigua": "#2c3e50", "encadeada": "#e67e22", "fat": "#27ae60", "inode": "#8e44ad"}
if "impl" in df.columns and (df.impl == "provisorio").any():
    print("AVISO: o CSV tem mecanismos PROVISORIOS; os graficos nao servem para o relatorio")
tem = lambda e: (df.exp == e).any()
def presentes(d): return [m for m in TODOS if (d.metodo == m).any()]

def salvar(fig, nome):
    fig.tight_layout(); fig.savefig(f"{OUT}/{nome}.png", dpi=150); plt.close(fig)
    print("gerado", f"{OUT}/{nome}.png")

def ms(d, chaves, col):
    g = d.groupby(chaves)[col].agg(["mean", "std"]).fillna(0).reset_index()
    return g

# ---- Experimento "politica" ----
if tem("politica"):
    e1 = df[df.exp == "politica"]
    # 1) barras: falhas por tipo (prob_remocao = 0,4)
    d = e1[np.isclose(e1.prob_remocao, 0.4)]
    rot, x = [], 0
    fig, ax = plt.subplots(figsize=(7, 4))
    combos = [(p, c) for p in ["first", "best", "worst"] for c in ["nao", "sim"]]
    for i, (p, c) in enumerate(combos):
        s = d[(d.politica == p) & (d.compactacao == c)]
        ax.bar(i - 0.2, s.falhas_frag.mean(), 0.4, yerr=s.falhas_frag.std(), capsize=3,
               color="#c0392b", label="fragmentação externa" if i == 0 else None)
        ax.bar(i + 0.2, s.falhas_espaco.mean(), 0.4, yerr=s.falhas_espaco.std(), capsize=3,
               color="#2980b9", label="falta de espaço" if i == 0 else None)
        rot.append(f"{p}\n{'com' if c == 'sim' else 'sem'} comp.")
    ax.set_xticks(range(len(combos))); ax.set_xticklabels(rot, fontsize=8)
    ax.set_ylabel("falhas de criação"); ax.set_title("Contígua: falhas por tipo (prob_remocao = 0,4)")
    ax.legend(); salvar(fig, "g1_falhas_por_tipo")

    # 2) linhas: falhas por fragmentacao x prob_remocao
    fig, ax = plt.subplots(figsize=(7, 4))
    for p in ["first", "best", "worst"]:
        for c, ls in [("nao", "-"), ("sim", "--")]:
            g = ms(e1[(e1.politica == p) & (e1.compactacao == c)], "prob_remocao", "falhas_frag")
            ax.errorbar(g.prob_remocao, g["mean"], g["std"], ls=ls, marker="o", capsize=2,
                        label=f"{p}{' + comp.' if c == 'sim' else ''}")
    ax.set_xlabel("prob_remocao"); ax.set_ylabel("falhas por fragmentação externa")
    ax.set_title("Evolução da fragmentação externa"); ax.legend(fontsize=7); salvar(fig, "g2_frag_vs_remocao")

    # 3) ocupacao na 1a falha por fragmentacao (previsao: ~70%)
    d = e1[(e1.compactacao == "nao") & (e1.ocup_1a_frag >= 0)]
    if len(d):
        fig, ax = plt.subplots(figsize=(7, 4))
        for p in ["first", "best", "worst"]:
            g = ms(d[d.politica == p], "prob_remocao", "ocup_1a_frag")
            ax.errorbar(g.prob_remocao, 100 * g["mean"], 100 * g["std"], marker="o", capsize=2, label=p)
        ax.axhline(70, color="gray", ls=":", label="previsão (70%)")
        ax.set_xlabel("prob_remocao"); ax.set_ylabel("ocupação na 1ª falha (%)")
        ax.set_title("Ocupação quando a contígua falha por fragmentação"); ax.legend()
        salvar(fig, "g3_ocupacao_primeira_falha")

# ---- Experimento "bloco" ----
if tem("bloco"):
    e2 = df[df.exp == "bloco"]
    fig, axs = plt.subplots(1, 2, figsize=(10, 4))
    for m in presentes(e2):
        g = ms(e2[e2.metodo == m], "tam_bloco", "frag_interna_bytes")
        axs[0].errorbar(g.tam_bloco, g["mean"] / 1024, g["std"] / 1024, marker="o", capsize=2, label=m, color=COR[m])
        g = ms(e2[e2.metodo == m], "tam_bloco", "disco_ponteiros_bytes")
        h = ms(e2[e2.metodo == m], "tam_bloco", "disco_indiretos_bytes")
        axs[1].errorbar(g.tam_bloco, (g["mean"] + h["mean"]) / 1024, marker="o", label=m, color=COR[m])
    axs[0].set_title("Fragmentação interna"); axs[0].set_ylabel("KB")
    axs[1].set_title("Disco gasto para localizar blocos"); axs[1].set_ylabel("KB")
    for a in axs: a.set_xscale("log", base=2); a.set_xlabel("tam_bloco (bytes)"); a.legend(fontsize=8)
    salvar(fig, "g4_efeito_do_bloco")

# ---- Experimento "carga" ----
if tem("carga"):
    e3 = df[df.exp == "carga"].copy()
    e3["cfg"] = e3.distribuicao + "\nD=" + e3.diretos.astype(str)
    cfgs = sorted(e3.cfg.unique()); mets = presentes(e3)
    w = 0.8 / len(mets)
    def barras(ax, col, titulo, ylabel, fator=1024.0, log=False):
        for j, m in enumerate(mets):
            g = [e3[(e3.cfg == c) & (e3.metodo == m)][col] for c in cfgs]
            ax.bar(np.arange(len(cfgs)) + j * w, [x.mean() / fator for x in g], w,
                   yerr=[x.std() / fator for x in g], capsize=2, color=COR[m], label=m)
        ax.set_xticks(np.arange(len(cfgs)) + 0.4 - w / 2); ax.set_xticklabels(cfgs)
        ax.set_ylabel(ylabel); ax.set_title(titulo); ax.legend(fontsize=8)
        if log: ax.set_yscale("log")
    # barras empilhadas: ponteiros + indiretos (espaco em disco para localizar)
    fig, ax = plt.subplots(figsize=(9, 4))
    for j, m in enumerate(mets):
        pt = np.array([e3[(e3.cfg == c) & (e3.metodo == m)].disco_ponteiros_bytes.mean() / 1024 for c in cfgs])
        ind = np.array([e3[(e3.cfg == c) & (e3.metodo == m)].disco_indiretos_bytes.mean() / 1024 for c in cfgs])
        xs = np.arange(len(cfgs)) + j * w
        ax.bar(xs, pt, w, color="#e67e22", label="ponteiros" if j == 0 else None)
        ax.bar(xs, ind, w, bottom=pt, color="#8e44ad", label="blocos indiretos" if j == 0 else None)
        for x in xs: ax.text(x, 0, m[:3], ha="center", va="bottom", fontsize=6)
    ax.set_xticks(np.arange(len(cfgs)) + 0.4 - w / 2); ax.set_xticklabels(cfgs)
    ax.set_ylabel("KB"); ax.set_title("Espaço em disco para localizar (barras: " + ", ".join(mets) + ")")
    ax.legend(); salvar(fig, "g5_espaco_localizacao")
    # leituras por acesso aleatorio
    fig, ax = plt.subplots(figsize=(9, 4))
    barras(ax, "leituras_medias", "Leituras por acesso aleatório", "leituras (média)", fator=1.0, log=True)
    salvar(fig, "g6_leituras")
    # memoria para localizar, nos 4 mecanismos (slide: "memoria e espaco de localizacao")
    fig, ax = plt.subplots(figsize=(9, 4))
    barras(ax, "memoria_bytes", "Memória para localizar blocos (FAT inteira; i-nodes existentes)", "KB")
    salvar(fig, "g8_memoria_mecanismos")
    # espalhamento (metrica 7)
    fig, ax = plt.subplots(figsize=(9, 4))
    barras(ax, "espalh_medio", "Espalhamento: trechos separados por arquivo", "trechos (média)", fator=1.0)
    salvar(fig, "g9_espalhamento")

# ---- Experimento "disco" ----
if tem("disco"):
    e4 = df[df.exp == "disco"]
    fig, ax = plt.subplots(figsize=(7, 4))
    for m in ["fat", "inode"]:
        g = ms(e4[e4.metodo == m], "blocos", "memoria_bytes")
        ax.errorbar(g.blocos, g["mean"] / 1024, g["std"] / 1024, marker="o", capsize=2, label=m, color=COR[m])
    ax.set_xscale("log", base=2); ax.set_yscale("log")
    ax.set_xlabel("blocos do disco"); ax.set_ylabel("memória (KB)")
    ax.set_title("Memória: FAT cresce com o disco, i-nodes com os arquivos"); ax.legend()
    salvar(fig, "g7_memoria_vs_disco")
