# =============================================================================
# Makefile dos experimentos (carga, metricas, estat, experimentos e graficos)
# Rode sempre de dentro da pasta experimentos/.
# =============================================================================
#
# ALVOS
#   make teste       conferencia rapida (~1 min): testes, demo, todos os
#                    experimentos com 5 sementes, verificacao e graficos em
#                    graficos_teste/. Aceita mecanismos provisorios.
#   make completo    ENTREGA: 10 sementes, os 4 mecanismos REAIS ->
#                    resultados.csv, verificacao e graficos/ (usar no relatorio).
#                    Aborta, sem gravar nada, se faltar algum mecanismo real.
#   make graficos    so refaz os graficos a partir de resultados.csv
#   make clean       apaga executaveis, teste.csv e graficos_teste/
#
# COMO USAR
#   Linux (uma vez):  sudo apt install gcc make python3 python3-pip
#                     pip install pandas matplotlib numpy
#                     cd simalloc-main/experimentos
#                     make teste
#                     make completo
#
#   Windows (uma vez: MinGW com gcc e mingw32-make, e uv instalados):
#                     cd simalloc-main\experimentos
#                     mingw32-make teste CC=gcc
#                     mingw32-make completo CC=gcc
#
# MECANISMOS
#   Se existir src/encadeada.c, src/fat.c ou src/inode.c, a versao real entra
#   sozinha. Senao entra o modelo provisorio (provisorio/), so para testar o
#   pipeline; o CSV marca impl=provisorio e o `completo` recusa rodar.
#   Contrato que cada mecanismo deve seguir: contrato_mecanismos.h.
#
# SEM MAKE (equivalente ao `completo`, com os 3 mecanismos reais em src/)
#   gcc -O2 -std=c99 -I. -I../src -DTEM_ENCADEADA -DTEM_FAT -DTEM_INODE \
#       -o experimentos experimentos.c carga.c metricas.c adaptador_sim.c \
#       ../src/disco.c ../src/contigua.c ../src/encadeada.c ../src/fat.c \
#       ../src/inode.c -lm
#   ./experimentos resultados.csv --completo
#   python verificar.py resultados.csv --sementes 10
#   python graficos.py resultados.csv graficos
# =============================================================================

# ---- Configuracao geral -----------------------------------------------------
REPO   ?= ..
SRC     = $(REPO)/src
CC     ?= gcc
CFLAGS ?= -O2 -Wall -Wextra -std=c99 -I. -I$(SRC)

# ---- Python -----------------------------------------------------------------
# Tenta python3, python e py (so vale quem realmente executa: no Windows,
# python3 costuma ser um atalho da Microsoft Store que nao roda). Se nenhum
# servir, usa o uv, que instala pandas e matplotlib sozinho.
# Para forcar outro:
#   make PYTHON="uv run --python 3.14 --with pandas --with matplotlib" teste
ifeq ($(origin PYTHON),undefined)
PYTHON := $(firstword $(foreach p,python3 python py,$(if $(findstring 12345,$(shell $(p) -c "print(12345)" 2>&1)),$(p))))
ifeq ($(PYTHON),)
ifneq ($(filter uv 0.% uv 1.% uv 2.%,$(wordlist 1,2,$(shell uv --version 2>&1))),)
PYTHON := uv run --with pandas --with matplotlib
endif
endif
endif
ifeq ($(strip $(PYTHON)),)
$(warning Python nao encontrado: instale python/uv ou passe PYTHON="..."; so a verificacao e os graficos dependem dele)
endif

# ---- Fontes: minhas, do grupo e mecanismos (real ou provisorio) -------------
MINHA = carga.c metricas.c
REAL  = adaptador_sim.c $(SRC)/disco.c $(SRC)/contigua.c
DEFS  =
PROV  = 0

ifneq ($(wildcard $(SRC)/encadeada.c),)
REAL += $(SRC)/encadeada.c
else
DEFS += -DPROV_ENCADEADA
PROV  = 1
endif

ifneq ($(wildcard $(SRC)/fat.c),)
REAL += $(SRC)/fat.c
else
DEFS += -DPROV_FAT
PROV  = 1
endif

ifneq ($(wildcard $(SRC)/inode.c),)
REAL += $(SRC)/inode.c
else
DEFS += -DPROV_INODE
PROV  = 1
endif

ifeq ($(PROV),1)
REAL += provisorio/modelo_provisorio.c
endif

# Real ou provisorio, o mecanismo conta como presente.
DEFS += -DTEM_ENCADEADA -DTEM_FAT -DTEM_INODE

HDRS = $(wildcard *.h) $(wildcard $(SRC)/*.h)

# ---- Executaveis ------------------------------------------------------------
experimentos: experimentos.c $(MINHA) $(REAL) $(HDRS)
	$(CC) $(CFLAGS) $(DEFS) -o $@ experimentos.c $(MINHA) $(REAL) -lm

teste_adaptador: teste_adaptador.c $(MINHA) $(REAL) $(HDRS)
	$(CC) $(CFLAGS) $(DEFS) -o $@ teste_adaptador.c $(MINHA) $(REAL) -lm

# ---- Alvos principais -------------------------------------------------------
teste: experimentos teste_adaptador
	./teste_adaptador
	./experimentos --demo
	./experimentos teste.csv --sementes 5 --rapido
	$(PYTHON) verificar.py teste.csv --sementes 5 --permitir-provisorio
	$(PYTHON) graficos.py teste.csv graficos_teste

completo: experimentos
	./experimentos resultados.csv --completo
	$(PYTHON) verificar.py resultados.csv --sementes 10
	$(PYTHON) graficos.py resultados.csv graficos

graficos:
	$(PYTHON) graficos.py resultados.csv graficos

# ---- Limpeza ----------------------------------------------------------------
clean:
	$(PYTHON) -c "import glob,os,shutil; [os.remove(f) for f in glob.glob('experimentos*')+glob.glob('teste_adaptador*')+['teste.csv'] if os.path.isfile(f) and not f.endswith(('.c','.h'))]; shutil.rmtree('graficos_teste', True)"

.PHONY: teste completo graficos clean