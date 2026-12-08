# =============================================================================
# Experimentos LISTA ENCADEADA x FAT (Samir)
# Rode sempre de dentro da pasta experimentos/encadeada_fat/.
# =============================================================================
#
# ALVOS
#   make testes      testes unitarios + diferencial (oraculo) + integracao com o
#                    teste_adaptador da equipe. Nao gera CSV.
#   make rapido      conferencia (~15 s): testes, 5 sementes, disco ate 2^16,
#                    verificacao e graficos em graficos_ef_teste/
#   make completo    ENTREGA: testes, 10 sementes, disco ate 2^20, roda DUAS
#                    vezes e exige CSVs identicos (reprodutibilidade),
#                    verificacao, graficos_ef/ e graficos_ef/resumo.md
#   make graficos    so refaz os graficos a partir de ef_resultados.csv
#   make clean       apaga executaveis, CSVs de teste e graficos_ef_teste/
#
# Linux:   make completo            (precisa de gcc, make, python3 com pandas,
#                                    matplotlib e numpy)
# Windows: mingw32-make completo CC=gcc
# Python diferente: make completo PYTHON="caminho/do/python"
# =============================================================================

REPO   ?= ../..
SRC     = $(REPO)/src
EXP     = ..
CC     ?= gcc
CFLAGS ?= -O2 -Wall -Wextra -std=c99 -I. -I$(EXP) -I$(SRC)

# ---- Python (mesma deteccao do Makefile de experimentos/) ---------------------
ifeq ($(origin PYTHON),undefined)
PYTHON := $(firstword $(foreach p,python3 python py,$(if $(findstring 12345,$(shell $(p) -c "print(12345)" 2>&1)),$(p))))
ifeq ($(PYTHON),)
ifneq ($(filter uv 0.% uv 1.% uv 2.%,$(wordlist 1,2,$(shell uv --version 2>&1))),)
PYTHON := uv run --with pandas --with matplotlib
endif
endif
endif

# ---- Fontes -------------------------------------------------------------------
MECS   = $(SRC)/disco.c $(SRC)/encadeada.c $(SRC)/fat.c
EQUIPE = $(EXP)/carga.c $(EXP)/metricas.c $(EXP)/adaptador_sim.c $(SRC)/contigua.c
# So encadeada e FAT: sem TEM_INODE o adaptador nao precisa dos i-nodes.
DEFS   = -DTEM_ENCADEADA -DTEM_FAT
HDRS   = $(wildcard *.h) $(wildcard $(EXP)/*.h) $(wildcard $(SRC)/*.h)

exp_encadeada_fat: exp_encadeada_fat.c $(MECS) $(EQUIPE) $(HDRS)
	$(CC) $(CFLAGS) $(DEFS) -o $@ exp_encadeada_fat.c $(EQUIPE) $(MECS) -lm

test_encadeada_fat: $(REPO)/tests/test_encadeada_fat.c $(MECS) $(HDRS)
	$(CC) -std=c99 -Wall -Wextra -pedantic -o $@ $(REPO)/tests/test_encadeada_fat.c $(MECS)

# oraculo: modelo provisorio da equipe com os nomes trocados (oraculo_renomeia.h)
oraculo.o: $(EXP)/provisorio/modelo_provisorio.c oraculo_renomeia.h $(HDRS)
	$(CC) $(CFLAGS) -include oraculo_renomeia.h -DPROV_ENCADEADA -DPROV_FAT -c -o $@ $(EXP)/provisorio/modelo_provisorio.c

teste_oraculo: teste_oraculo.c oraculo.o $(MECS) $(HDRS)
	$(CC) $(CFLAGS) -o $@ teste_oraculo.c oraculo.o $(MECS)

# teste da equipe (experimentos/teste_adaptador.c) com encadeada e FAT reais;
# i-nodes: real se existir src/inode.c, senao o provisorio.
ifneq ($(wildcard $(SRC)/inode.c),)
INODE = $(SRC)/inode.c
else
INODE = $(EXP)/provisorio/modelo_provisorio.c
IDEF  = -DPROV_INODE
endif
teste_adaptador: $(EXP)/teste_adaptador.c $(MECS) $(EQUIPE) $(HDRS)
	$(CC) $(CFLAGS) $(DEFS) -DTEM_INODE $(IDEF) -o $@ $(EXP)/teste_adaptador.c $(EQUIPE) $(MECS) $(INODE) -lm

# ---- Alvos principais ---------------------------------------------------------
testes: test_encadeada_fat teste_oraculo teste_adaptador
	./test_encadeada_fat
	./teste_oraculo
	./teste_adaptador

rapido: testes exp_encadeada_fat
	./exp_encadeada_fat ef_teste.csv --leituras ef_teste_leituras.csv --sementes 5 --rapido
	$(PYTHON) verificar_ef.py ef_teste.csv ef_teste_leituras.csv --sementes 5
	$(PYTHON) graficos_ef.py ef_teste.csv ef_teste_leituras.csv graficos_ef_teste

completo: testes exp_encadeada_fat
	./exp_encadeada_fat ef_resultados.csv --leituras ef_leituras.csv --sementes 10
	./exp_encadeada_fat ef_repeticao.csv --leituras ef_repeticao_leituras.csv --sementes 10
	$(PYTHON) -c "import filecmp,sys; ok=filecmp.cmp('ef_resultados.csv','ef_repeticao.csv',False) and filecmp.cmp('ef_leituras.csv','ef_repeticao_leituras.csv',False); print('reprodutibilidade:', 'OK (duas execucoes, CSVs identicos byte a byte)' if ok else 'FALHOU'); sys.exit(not ok)"
	$(PYTHON) -c "import os; [os.remove(f) for f in ('ef_repeticao.csv','ef_repeticao_leituras.csv')]"
	$(PYTHON) verificar_ef.py ef_resultados.csv ef_leituras.csv --sementes 10
	$(PYTHON) graficos_ef.py ef_resultados.csv ef_leituras.csv graficos_ef

graficos:
	$(PYTHON) graficos_ef.py ef_resultados.csv ef_leituras.csv graficos_ef

clean:
	$(PYTHON) -c "import glob,os,shutil; [os.remove(f) for f in glob.glob('exp_encadeada_fat*')+glob.glob('test_encadeada_fat*')+glob.glob('teste_oraculo*')+glob.glob('teste_adaptador*')+glob.glob('*.o')+glob.glob('ef_teste*.csv')+glob.glob('ef_repeticao*.csv') if os.path.isfile(f) and not f.endswith(('.c','.h'))]; shutil.rmtree('graficos_ef_teste', True)"

.PHONY: testes rapido completo graficos clean
