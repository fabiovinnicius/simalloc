#!/usr/bin/env python3
"""Graficos e tabela-resumo dos experimentos LISTA ENCADEADA x FAT.
Uso: python graficos_ef.py [ef_resultados.csv] [ef_leituras.csv] [pasta_saida]
Requer: pandas, matplotlib, numpy

Todos os pontos sao media entre sementes; barras de erro = desvio padrao
amostral (n-1). A tabela resumo.md traz tambem o intervalo de confianca de 95%
(t de Student) e o teste das previsoes do relatorio."""
import os
import sys
import numpy as np
import pandas as pd
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

RES = sys.argv[1] if len(sys.argv) > 1 else "ef_resultados.csv"
LEIT = sys.argv[2] if len(sys.argv) > 2 else "ef_leituras.csv"
OUT = sys.argv[3] if len(sys.argv) > 3 else "graficos_ef"
os.makedirs(OUT, exist_ok=True)
df = pd.read_csv(RES)
lp = pd.read_csv(LEIT) if os.path.exists(LEIT) else None

# Paleta categorica validada (slots 1 e 2) + cinza neutro para a teoria.
COR = {"encadeada": "#257de0", "fat": "#f47230"}
NOME = {"encadeada": "Lista encadeada", "fat": "FAT"}
TEORIA, TEXTO, TEXTO2, GRADE = "#8a8a8a", "#191919", "#666666", "#e6e6e6"
MET = ["encadeada", "fat"]
plt.rcParams.update({
    "font.size": 10, "axes.titlesize": 11, "axes.titleweight": "bold", "axes.labelcolor": TEXTO2,
    "axes.edgecolor": GRADE, "axes.grid": True, "grid.color": GRADE, "grid.linewidth": 0.8,
    "axes.axisbelow": True, "xtick.color": TEXTO2, "ytick.color": TEXTO2, "text.color": TEXTO,
    "axes.spines.top": False, "axes.spines.right": False, "lines.linewidth": 2, "lines.markersize": 6,
    "legend.frameon": False, "figure.dpi": 100,
})
# FAT com marcador diferente (quadrado vazado) para continuar visivel quando as curvas se sobrepoem.
ESTILO = {"encadeada": dict(marker="o", zorder=3), "fat": dict(marker="s", mfc="white", mew=1.6, zorder=2)}


def salvar(fig, nome, ajustar=True):
    if ajustar:
        fig.tight_layout()
    fig.savefig(f"{OUT}/{nome}.png", dpi=150)
    plt.close(fig)
    print("gerado", f"{OUT}/{nome}.png")


def agg(d, x, col):
    g = d.groupby(x)[col].agg(["mean", "std", "count"]).reset_index()
    g["std"] = g["std"].fillna(0)
    return g


def linha(ax, d, x, col, m, fator=1.0, **kw):
    g = agg(d[d.metodo == m], x, col)
    ax.errorbar(g[x], g["mean"] / fator, g["std"] / fator, color=COR[m], capsize=3,
                label=NOME[m], **{**ESTILO[m], **kw})
    return g


def nota(ax, texto, y=0.03, x=0.98):
    ax.text(x, y, texto, transform=ax.transAxes, ha="right" if x > 0.5 else "left", va="bottom",
            fontsize=8, color=TEXTO2)


def exp(nome):
    return df[df.exp == nome]


KB = 1024.0

# ---- ef1: custo de ler por posicao do bloco (exaustivo) -----------------------------------
if lp is not None and len(lp):
    g = lp.groupby(["metodo", "k"]).agg(leit=("leituras_media", "mean"), teo=("leituras_teoricas", "first"),
                                        n=("amostras", "sum")).reset_index()
    fig, ax = plt.subplots(figsize=(7.5, 4.2))
    for m in MET:
        s = g[g.metodo == m]
        ax.plot(s.k, s.leit, color=COR[m], label=f"{NOME[m]} (observado)")
    s = g[g.metodo == "encadeada"]
    ax.plot(s.k, s.teo, color=TEORIA, ls=(0, (4, 3)), lw=1.2, label="teoria: k + 1 (encadeada) e 1 (FAT)")
    ax.plot(g[g.metodo == "fat"].k, g[g.metodo == "fat"].teo, color=TEORIA, ls=(0, (4, 3)), lw=1.2)
    kmax = s.k.max()
    ax.annotate(f"bloco {kmax}: {int(s.leit.max())} leituras", (kmax, s.leit.max()), xytext=(-40, 0),
                textcoords="offset points", ha="right", va="top", color=TEXTO2, fontsize=9)
    ax.annotate("FAT: sempre 1 leitura", (kmax, 1), xytext=(-4, 6), textcoords="offset points", ha="right",
                va="bottom", color=TEXTO2, fontsize=9)
    ax.set_xlabel("posição k do bloco dentro do arquivo")
    ax.set_ylabel("leituras de disco para ler o bloco k")
    ax.set_title("Custo de ler o bloco k (todos os blocos de todos os arquivos)")
    tot, err = int(lp.amostras.sum()), int(lp.erros.sum())
    ax.text(0.01, 0.97, f"{tot:,} leituras conferidas, {err} divergências da teoria".replace(",", "."),
            transform=ax.transAxes, va="top", fontsize=9, color=TEXTO2)
    ax.legend(loc="center left", fontsize=9)
    salvar(fig, "ef1_leituras_por_posicao")

# ---- ef2: leituras por acesso aleatorio x tamanho dos arquivos -----------------------------
e = exp("tamanho")
if len(e):
    fig, axs = plt.subplots(1, 2, figsize=(10, 4.2), sharey=True)
    for ax, dist in zip(axs, ["uniforme", "pequenos"]):
        d = e[e.distribuicao == dist]
        for m in MET:
            linha(ax, d, "tam_max", "leituras_medias", m)
        t = agg(d[d.metodo == "encadeada"], "tam_max", "leituras_teoricas")
        ax.plot(t.tam_max, t["mean"], color=TEORIA, ls=(0, (4, 3)), lw=1.2, marker="x", label="esperança exata (encadeada)")
        ax.set_xscale("log", base=2)
        ax.set_yscale("log")
        ax.set_xticks(t.tam_max)
        ax.set_xticklabels([f"{v // 1024}K" for v in t.tam_max])
        ax.set_xlabel("tam_max dos arquivos (tam_min = 1K)")
        ax.set_title(f"distribuição {dist}")
    axs[0].set_ylabel("leituras por acesso aleatório (média)")
    axs[0].legend(fontsize=9)
    fig.suptitle("Ler um byte qualquer: a encadeada paga a cadeia, a FAT paga 1", fontweight="bold")
    salvar(fig, "ef2_leituras_vs_tamanho")

# ---- ef3: efeito do tamanho do bloco --------------------------------------------------------
e = exp("bloco")
if len(e):
    fig, axs = plt.subplots(1, 3, figsize=(13, 4))
    for m in MET:
        linha(axs[0], e, "tam_bloco", "frag_interna_bytes", m, KB)
        col = "disco_ponteiros_bytes" if m == "encadeada" else "memoria_bytes"
        linha(axs[1], e, "tam_bloco", col, m, KB)
        linha(axs[2], e, "tam_bloco", "leituras_medias", m)
    axs[0].set_title("Fragmentação interna")
    axs[0].set_ylabel("KB")
    axs[1].set_title("Custo de localizar os blocos")
    axs[1].set_ylabel("KB (encadeada: disco; FAT: RAM)")
    nota(axs[0], "curvas quase sobrepostas", 0.74, x=0.02)
    nota(axs[1], "curvas sobrepostas: disco cheio\nlogo blocos usados ≈ N", 0.80)
    axs[2].set_title("Leituras por acesso aleatório")
    axs[2].set_ylabel("leituras (média)")
    axs[2].set_yscale("log")
    for a in axs:
        a.set_xscale("log", base=2)
        a.set_xticks([256, 512, 1024, 2048, 4096])
        a.set_xticklabels(["256", "512", "1K", "2K", "4K"])
        a.set_xlabel("tam_bloco (bytes), disco fixo de 32 MiB")
        a.legend(fontsize=8)
    salvar(fig, "ef3_efeito_do_bloco")

# ---- ef4: custo de localizar x ocupacao do disco ----------------------------------------------
e = exp("tamanho")
if len(e):
    fig, ax = plt.subplots(figsize=(7.5, 4.2))
    for m in MET:
        col = "disco_ponteiros_bytes" if m == "encadeada" else "memoria_bytes"
        g = e[e.metodo == m].groupby(["distribuicao", "tam_max"])[["ocupacao", col]].mean().reset_index()
        g = g.sort_values("ocupacao")
        ax.plot(100 * g.ocupacao, g[col] / KB, color=COR[m], marker="o", label=NOME[m] + (" (ponteiros no disco)" if m == "encadeada" else " (tabela na memória)"))
    n_p = e.blocos.iloc[0] * e.tam_ponteiro.iloc[0] / KB
    ax.annotate(f"N · p = {n_p:.0f} KB", (100, n_p), xytext=(-4, 6), textcoords="offset points", ha="right",
                color=TEXTO2, fontsize=9)
    ax.set_xlabel("ocupação do disco ao fim da carga (%)")
    ax.set_ylabel("KB gastos para localizar blocos")
    ax.set_title("A FAT paga N·p sempre; a encadeada paga p por bloco usado")
    ax.set_xlim(0, 105)
    ax.set_ylim(0, None)
    ax.legend(fontsize=9, loc="lower right")
    salvar(fig, "ef4_localizar_vs_ocupacao")

# ---- ef5: tamanho do disco --------------------------------------------------------------------
e = exp("disco")
if len(e):
    fig, ax = plt.subplots(figsize=(7.5, 4.2))
    linha(ax, e[e.metodo == "fat"], "blocos", "memoria_bytes", "fat", KB)
    linha(ax, e[e.metodo == "encadeada"], "blocos", "disco_ponteiros_bytes", "encadeada", KB)
    ax.set_xscale("log", base=2)
    ax.set_yscale("log")
    ax.set_xlabel("blocos do disco (N)")
    ax.set_ylabel("KB para localizar blocos")
    ax.set_title("Memória da FAT cresce linearmente com N")
    ax.legend(["FAT: tabela na memória (N·p)", "Encadeada: ponteiros no disco"], fontsize=9)
    nota(ax, "a carga (1000 arquivos de até 128K) enche todos estes discos,\n"
             "então a encadeada também chega perto de N·p; com o disco vazio a FAT\n"
             "continua pagando N·p (veja ef4)")
    salvar(fig, "ef5_memoria_vs_disco")

# ---- ef6: churn (remocoes): espalhamento e custo de remover ------------------------------------
e = exp("remocao")
if len(e):
    fig, axs = plt.subplots(1, 2, figsize=(10, 4))
    for m in MET:
        linha(axs[0], e, "prob_remocao", "espalh_medio", m)
        linha(axs[1], e[e.remocoes > 0], "prob_remocao", "leit_remocao_media", m)   # sem remocao: indefinido
    axs[0].set_title("Espalhamento: trechos separados por arquivo")
    axs[0].set_ylabel("trechos (média)")
    axs[1].set_title("Leituras de disco para remover um arquivo")
    axs[1].set_ylabel("leituras por remoção (média)")
    axs[1].set_xlim(axs[0].get_xlim())
    nota(axs[0], "curvas sobrepostas:\nas duas usam o menor bloco livre", 0.70, x=0.02)
    nota(axs[1], "encadeada: n - 1 leituras (segue os ponteiros no disco)\nFAT: 0 (a cadeia está na memória)", 0.25)
    axs[0].legend(fontsize=9, loc="upper left")
    axs[1].legend(fontsize=9, loc="center right", bbox_to_anchor=(1.0, 0.6))
    for a in axs:
        a.set_xlabel("prob_remocao")
    salvar(fig, "ef6_remocao")

# ---- ef7: tamanho do ponteiro -------------------------------------------------------------------
e = exp("ponteiro")
if len(e):
    fig, axs = plt.subplots(1, 2, figsize=(10, 4))
    ps = sorted(e.tam_ponteiro.unique())
    w = 0.38
    for j, m in enumerate(MET):
        col = "disco_ponteiros_bytes" if m == "encadeada" else "memoria_bytes"
        g = agg(e[e.metodo == m], "tam_ponteiro", col)
        axs[0].bar(np.arange(len(ps)) + (j - 0.5) * w, g["mean"] / KB, w * 0.94, yerr=g["std"] / KB, capsize=3,
                   color=COR[m], label=NOME[m])
        g = agg(e[e.metodo == m], "tam_ponteiro", "eficiencia")
        xs = np.arange(len(ps)) + (j - 0.5) * w
        axs[1].bar(xs, 100 * g["mean"], w * 0.94, yerr=100 * g["std"], capsize=3, color=COR[m], label=NOME[m])
        for xi, v in zip(xs, 100 * g["mean"]):
            axs[1].text(xi, v + 0.05, f"{v:.2f}", ha="center", va="bottom", fontsize=8, color=TEXTO)
    axs[0].set_title("Custo de localizar")
    axs[0].set_ylabel("KB (encadeada: disco · FAT: memória)")
    axs[1].set_title("Eficiência: bytes dos arquivos / bytes ocupados")
    axs[1].set_ylabel("%")
    lo = 100 * e.eficiencia.min()
    axs[1].set_ylim(np.floor(lo) - 1, 100)
    for a in axs:
        a.set_xticks(range(len(ps)))
        a.set_xticklabels([f"p = {p} B" for p in ps])
    h, l = axs[0].get_legend_handles_labels()
    fig.legend(h, l, loc="upper center", ncol=2, fontsize=9)
    fig.tight_layout(rect=(0, 0, 1, 0.93))
    salvar(fig, "ef7_tamanho_do_ponteiro", ajustar=False)

# ---- resumo.md: configuracao base com media, desvio e IC 95% + teste das previsoes --------------
T95 = {1: 12.706, 2: 4.303, 3: 3.182, 4: 2.776, 5: 2.571, 6: 2.447, 7: 2.365, 8: 2.306, 9: 2.262, 10: 2.228,
       11: 2.201, 12: 2.179, 13: 2.160, 14: 2.145, 15: 2.131, 19: 2.093, 20: 2.086, 29: 2.045}
def t95(n):
    return T95.get(n - 1, T95[max(k for k in T95 if k <= n - 1)] if n > 1 else float("nan"))

b = exp("bloco")
b = b[b.tam_bloco == 512]
METRICAS = [("ocupacao", "Ocupação (%)", 100), ("criados", "Arquivos criados", 1), ("falhas_espaco", "Falhas por falta de espaço", 1),
            ("falhas_frag", "Falhas por fragmentação externa", 1), ("frag_interna_bytes", "Fragmentação interna (KB)", 1 / KB),
            ("disco_ponteiros_bytes", "Disco p/ localizar (KB)", 1 / KB), ("memoria_bytes", "Memória p/ localizar (KB)", 1 / KB),
            ("espalh_medio", "Espalhamento médio (trechos)", 1), ("espalh_max", "Espalhamento máximo", 1),
            ("leituras_medias", "Leituras por acesso aleatório", 1), ("leit_remocao_media", "Leituras por remoção", 1),
            ("eficiencia", "Eficiência (%)", 100)]
lin = ["# Resumo - lista encadeada x FAT", "",
       f"Configuração base: B = 512, p = 4, N = 65536 (32 MiB), 1000 tentativas de 1K a 128K (uniforme), "
       f"prob_remocao = 0,4. n = {b.semente.nunique()} sementes. Formato: média ± desvio [IC 95%].", "",
       "| Métrica | Lista encadeada | FAT |", "|---|---|---|"]
for col, rot, f in METRICAS:
    cel = []
    for m in MET:
        x = b[b.metodo == m][col] * f
        n, mu, sd = len(x), x.mean(), x.std()
        h = t95(n) * sd / np.sqrt(n) if n > 1 else float("nan")
        cel.append(f"{mu:.2f} ± {sd:.2f} [{mu - h:.2f}; {mu + h:.2f}]")
    lin.append(f"| {rot} | {cel[0]} | {cel[1]} |")

lin += ["", "## Previsões do relatório (seção 'Previsões a serem confrontadas')", ""]
d = exp("disco")
if len(d):
    f = d[d.metodo == "fat"].groupby("blocos").memoria_bytes.mean()
    incl = np.polyfit(np.log2(f.index.values.astype(float)), np.log2(f.values.astype(float)), 1)[0]
    lin.append(f"- **Previsão 4** (memória da FAT ∝ N): inclinação log-log = {incl:.3f} (1 = proporcional). "
               f"{'CONFIRMADA' if abs(incl - 1) < 0.01 else 'NÃO confirmada'}.")
if lp is not None and len(lp):
    s = lp[lp.metodo == "encadeada"].groupby("k").leituras_media.mean()
    a, c = np.polyfit(s.index.values.astype(float), s.values, 1)
    fatc = lp[lp.metodo == "fat"].leituras_media
    lin.append(f"- **Previsão 5** (leitura da encadeada cresce com a posição; FAT constante): encadeada = "
               f"{a:.3f}·k + {c:.3f} (esperado 1·k + 1); FAT entre {fatc.min():.0f} e {fatc.max():.0f} leitura(s). "
               f"{'CONFIRMADA' if abs(a - 1) < 1e-6 and abs(c - 1) < 1e-6 and fatc.max() == 1 else 'NÃO confirmada'}.")
lin.append(f"- **Previsão 1** (só a contígua falha por fragmentação externa): falhas_frag = "
           f"{int(df.falhas_frag.sum())} em {len(df)} execuções de encadeada/FAT. "
           f"{'CONFIRMADA' if df.falhas_frag.sum() == 0 else 'NÃO confirmada'}.")
t = exp("tamanho")
if len(t):
    lo = t[t.metodo == "encadeada"].groupby(["distribuicao", "tam_max"]).agg(oc=("ocupacao", "mean"), pt=("disco_ponteiros_bytes", "mean"))
    mem = t[t.metodo == "fat"].memoria_bytes.mean()
    menor = lo.sort_values("oc").iloc[0]
    lin.append(f"- **Observação**: com o disco a {100 * menor.oc:.0f}% os ponteiros da encadeada custam {menor.pt / KB:.0f} KB, "
               f"contra {mem / KB:.0f} KB da FAT; com o disco cheio os dois se aproximam de N·p. A FAT paga sempre e em RAM; "
               f"a encadeada paga por bloco usado e no disco (e em leituras).")
open(f"{OUT}/resumo.md", "w", encoding="utf-8").write("\n".join(lin) + "\n")
print("gerado", f"{OUT}/resumo.md")
