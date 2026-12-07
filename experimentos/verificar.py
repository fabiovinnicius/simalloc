#!/usr/bin/env python3
"""Confere se um CSV de experimentos esta pronto para virar relatorio.
Uso: python verificar.py resultados.csv [--sementes N] [--exp NOME] [--permitir-provisorio]
Sai com codigo 1 se algo estiver errado. Requer: pandas"""
import sys
import pandas as pd

arq = next((a for a in sys.argv[1:] if not a.startswith("--")), "resultados.csv")
esperadas = int(sys.argv[sys.argv.index("--sementes") + 1]) if "--sementes" in sys.argv else 10
prov_ok = "--permitir-provisorio" in sys.argv
df = pd.read_csv(arq)
erros, avisos = [], []

CHAVES = ["exp", "metodo", "politica", "compactacao", "prob_remocao", "tam_bloco",
          "blocos", "distribuicao", "diretos"]
EXP_METODOS = {"politica": {"contigua"}, "bloco": {"contigua", "encadeada", "fat", "inode"},
               "carga": {"contigua", "encadeada", "fat", "inode"}, "disco": {"fat", "inode"}}

# 1) sementes por configuracao: todas iguais ao esperado (e nunca menos que 5)
n = df.groupby(CHAVES)["semente"].nunique()
if n.min() < 5:
    erros.append(f"{(n < 5).sum()} configuracoes com menos de 5 sementes (minimo do enunciado)")
if (n != esperadas).any():
    ruins = n[n != esperadas]
    erros.append(f"{len(ruins)} configuracoes sem exatamente {esperadas} sementes "
                 f"(contagens: {ruins.value_counts().to_dict()}) - rodada interrompida?")
# 2) linhas duplicadas
if df.duplicated(CHAVES + ["semente"]).any():
    erros.append("ha linhas duplicadas (mesma configuracao e semente)")
# 3) experimentos e mecanismos completos (--exp NOME confere so aquele experimento)
if "--exp" in sys.argv:
    e0 = sys.argv[sys.argv.index("--exp") + 1]
    EXP_METODOS = {e0: EXP_METODOS[e0]}
for e, ms in EXP_METODOS.items():
    sub = df[df.exp == e]
    if sub.empty:
        erros.append(f"experimento '{e}' ausente")
    elif ms - set(sub.metodo):
        erros.append(f"experimento '{e}' sem os mecanismos: {sorted(ms - set(sub.metodo))}")
# 4) origem dos mecanismos
if "impl" in df and not prov_ok and (df.impl != "real").any():
    erros.append(f"ha mecanismos nao reais no CSV: {sorted(df[df.impl != 'real'].metodo.unique())}")
elif "impl" in df and (df.impl == "provisorio").any():
    avisos.append("CSV com mecanismos PROVISORIOS: nao usar no relatorio")
# 5) consistencia das metricas
if ((df.falhas_espaco + df.falhas_frag + df.criados) != df.tentativas).any():
    erros.append("criados + falhas != tentativas em alguma linha")
if (df[df.metodo != "contigua"].falhas_frag > 0).any():
    erros.append("mecanismo nao contiguo com falha por fragmentacao externa (previsao 1 diz que so a contigua)")
if (df[df.compactacao == "nao"].blocos_movidos > 0).any():
    erros.append("blocos movidos sem compactacao")
if ((df.ocupacao < 0) | (df.ocupacao > 1)).any():
    erros.append("ocupacao fora de [0,1]")
# 6) mesma carga: para cada (exp, semente, config sem metodo) todos os mecanismos tentam o mesmo numero
t = df.groupby([c for c in CHAVES if c != "metodo"] + ["semente"])["tentativas"].nunique()
if (t > 1).any():
    erros.append("mecanismos com numero de tentativas diferente para a mesma carga")

print(f"{arq}: {len(df)} linhas, exp={sorted(df.exp.unique())}, metodos={sorted(df.metodo.unique())}")
print(f"sementes por configuracao: {n.value_counts().to_dict()}")
for a in avisos: print("AVISO:", a)
for e in erros: print("ERRO:", e)
if erros: sys.exit(1)
print("OK: CSV consistente")
