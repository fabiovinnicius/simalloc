/* exp_encadeada_fat.c - experimentos de LISTA ENCADEADA x FAT (parte do Samir).
 *
 * Reaproveita a infraestrutura da equipe (carga.c, metricas.c, adaptador_sim.c):
 * a carga de cada semente e sorteada UMA vez e aplicada aos dois mecanismos,
 * cada um no seu proprio disco, e as metricas sao as mesmas do comando estat.
 *
 * Saidas (CSV, uma linha por configuracao x semente x mecanismo):
 *   ef_resultados.csv  metricas finais + colunas de validacao (ver abaixo)
 *   ef_leituras.csv    custo de ler POR POSICAO do bloco no arquivo (k = 0, 1, ...)
 *
 * Experimentos (um fator por vez; o resto fica na configuracao base):
 *   bloco     tam_bloco 256..4096, disco de 32 MiB          -> ponteiros x memoria da FAT
 *   ponteiro  tam_ponteiro 2, 4, 8                          -> idem
 *   remocao   prob_remocao 0.0..0.6                         -> espalhamento, leituras ao remover
 *   tamanho   tam_max 8K..512K x distribuicao               -> leituras por acesso aleatorio
 *   disco     2^10..2^20 blocos (--rapido: ate 2^16)        -> memoria da FAT
 *   posicao   (vai para ef_leituras.csv) le TODOS os blocos de TODOS os arquivos
 *
 * Validacao embutida (cada linha do CSV carrega o resultado):
 *   dif_execucao       0 se a execucao DIRETA (sem adaptador) deu o mesmo mapa e os
 *                      mesmos contadores que a execucao pelo adaptador da equipe
 *   leituras_teoricas  valor esperado EXATO das leituras medias que metricas.c amostra
 *   leituras_ep        erro-padrao dessa amostra (verificar_ef.py exige |z| < 4)
 *   erros (posicao)    leituras/bloco diferentes da teoria ou da lista de blocos
 *
 * Uso: ./exp_encadeada_fat [ef_resultados.csv] [--leituras ef_leituras.csv]
 *                          [--sementes N] [--exp NOME] [--rapido]
 *   NOME = bloco | ponteiro | remocao | tamanho | disco | posicao | todos (padrao)
 * O CSV e deterministico: rodar duas vezes gera arquivos identicos byte a byte
 * (o tempo de execucao so vai para o terminal). */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "sim_api.h"
#include "carga.h"
#include "metricas.h"
#include "encadeada.h"
#include "fat.h"

#define DISCO_BYTES (32L * 1024 * 1024)
#define AMOSTRAS_LEITURA 200        /* o mesmo valor fixo em metricas.c */

static const char *DN[] = {"uniforme", "pequenos"};
static const Metodo MECS[2] = {M_ENCADEADA, M_FAT};
static const char *MN[2] = {"encadeada", "fat"};

static int N_SEM = 10, RAPIDO = 0;
static long total_linhas = 0, total_divergencias = 0, total_leituras_conferidas = 0, total_erros_leitura = 0;

/* Mesma base de experimentos.c (32 MiB, B = 512, p = 4, 1000 arquivos de 1 KiB a 128 KiB). */
static Config base(void) {
    Config c;

    memset(&c, 0, sizeof c);
    c.tam_bloco = 512; c.blocos = (int)(DISCO_BYTES / 512); c.tam_ponteiro = 4;
    c.politica = POL_FIRST; c.compactacao = 0; c.diretos = 12;
    c.arquivos = 1000; c.tam_min = 1024; c.tam_max = 131072;
    c.distribuicao = DIST_UNIFORME; c.prob_remocao = 0.4;
    return c;
}

/* ------------------------------------------------------------------ execução direta
 * Aplica a carga direto na encadeada/FAT, sem o adaptador, com a MESMA regra de
 * carga_executar (arquivos f0, f1, ...; o removido e o de indice floor(u * n)
 * entre os existentes, em ordem de criacao). Serve para (1) ler contadores que o
 * adaptador nao expoe (leituras ao remover) e (2) conferir o adaptador. */
typedef struct {
    int qual;                      /* 0 = encadeada, 1 = fat */
    Disco *d;
    Encadeada *e;
    Fat *f;
    char (*nomes)[16];             /* existentes, em ordem de criacao */
    int n;
    long criados, falhas;
} Direto;

static Resultado d_criar(Direto *x, const char *nome, long t) {
    return x->qual ? fat_criar(x->f, nome, t) : encadeada_criar(x->e, nome, t);
}
static Resultado d_remover(Direto *x, const char *nome) {
    return x->qual ? fat_remover(x->f, nome) : encadeada_remover(x->e, nome);
}
static Resultado d_ler(Direto *x, const char *nome, long off) {
    return x->qual ? fat_ler(x->f, nome, off) : encadeada_ler(x->e, nome, off);
}
static int d_blocos(const Direto *x, const char *nome, int *blk, char *ind, int cap) {
    return x->qual ? fat_blocos(x->f, nome, blk, ind, cap) : encadeada_blocos(x->e, nome, blk, ind, cap);
}
static long d_remocoes(const Direto *x) { return x->qual ? x->f->remocoes : x->e->remocoes; }
static long d_leit_remocao(const Direto *x) { return x->qual ? x->f->leituras_remocao : x->e->leituras_remocao; }
static int d_util(const Direto *x) { return x->qual ? x->d->tam_bloco : x->d->tam_bloco - x->d->tam_ponteiro; }
static long d_tamanho(const Direto *x, const char *nome) {
    if (x->qual) { const ArquivoFat *a = fat_buscar(x->f, nome); return a ? a->tamanho : 0; }
    { const ArquivoEncadeado *a = encadeada_buscar(x->e, nome); return a ? a->tamanho : 0; }
}

static void sem_memoria(void) { fprintf(stderr, "sem memoria\n"); exit(1); }

static void direto_executar(Direto *x, int qual, const Config *c, const Carga *car) {
    int i;

    memset(x, 0, sizeof *x);
    x->qual = qual;
    x->d = disco_novo(c->blocos, c->tam_bloco, c->tam_ponteiro);
    if (!x->d) sem_memoria();
    if (qual) x->f = fat_nova(x->d); else x->e = encadeada_nova(x->d);
    x->nomes = malloc(sizeof *x->nomes * (size_t)(car->n > 0 ? car->n : 1));
    if ((qual ? (void *)x->f : (void *)x->e) == NULL || !x->nomes) sem_memoria();

    for (i = 0; i < car->n; i++) {
        char nome[16];

        snprintf(nome, sizeof nome, "f%d", i);
        if (d_criar(x, nome, car->passos[i].tam).ok) { strcpy(x->nomes[x->n++], nome); x->criados++; }
        else x->falhas++;
        if (car->passos[i].remover && x->n > 0) {
            int idx = (int)(car->passos[i].u_escolha * x->n);

            if (idx >= x->n) idx = x->n - 1;
            d_remover(x, x->nomes[idx]);
            memmove(&x->nomes[idx], &x->nomes[idx + 1], sizeof *x->nomes * (size_t)(x->n - idx - 1));
            x->n--;
        }
    }
}

static void direto_liberar(Direto *x) {
    if (x->qual) fat_destruir(x->f); else encadeada_destruir(x->e);
    disco_destruir(x->d);
    free(x->nomes);
}

/* Valor esperado EXATO (e variancia) das leituras do comando ler quando o
 * arquivo e sorteado uniformemente entre os existentes e o offset uniformemente
 * em [0, T): exatamente o que metricas.c amostra.
 * Encadeada: o byte `off` esta no bloco k = off / u e custa k + 1 leituras.
 * Com q = T / u blocos cheios e r = T % u bytes no ultimo:
 *   soma(k+1)   = u * q(q+1)/2       + r (q+1)
 *   soma(k+1)^2 = u * q(q+1)(2q+1)/6 + r (q+1)^2
 * FAT: sempre 1 (variancia 0). */
static void leituras_teoricas(const Direto *x, double *media, double *ep) {
    double e1 = 0, e2 = 0, var;
    int a;

    *media = 0; *ep = 0;
    if (x->n == 0) return;
    if (x->qual) { *media = 1.0; return; }
    for (a = 0; a < x->n; a++) {
        double T = (double)d_tamanho(x, x->nomes[a]), u = d_util(x);
        double q = floor(T / u), r = T - q * u;

        e1 += (u * q * (q + 1) / 2 + r * (q + 1)) / T;
        e2 += (u * q * (q + 1) * (2 * q + 1) / 6 + r * (q + 1) * (q + 1)) / T;
    }
    e1 /= x->n; e2 /= x->n;
    var = e2 - e1 * e1;
    *media = e1;
    *ep = sqrt(var > 0 ? var / AMOSTRAS_LEITURA : 0);
}

/* ------------------------------------------------------------------ uma configuração */
static void cabecalho(FILE *o) {
    fputs("exp,metodo,tam_bloco,tam_ponteiro,blocos,tam_min,tam_max,distribuicao,prob_remocao,semente,impl,"
          "remocoes,leit_remocao_media,leituras_teoricas,leituras_ep,dif_execucao,", o);
    metricas_csv_cabecalho(o);
    fputc('\n', o);
}

static void rodar(FILE *o, const char *exp, Config c) {
    int s, j;

    fprintf(stderr, "  [%s] bloco=%d p=%d blocos=%d tam=%ld..%ld dist=%s prob=%.1f\n", exp, c.tam_bloco,
            c.tam_ponteiro, c.blocos, c.tam_min, c.tam_max, DN[c.distribuicao], c.prob_remocao);
    for (s = 1; s <= N_SEM; s++) {
        Carga car;

        c.semente = (unsigned long long)s;
        if (carga_gerar(&c, &car)) sem_memoria();
        for (j = 0; j < 2; j++) {                     /* mesma carga nos dois mecanismos */
            Sim *sim = sim_novo(&c, MECS[j]);
            Direto x;
            Metricas r;
            char *m1, *m2;
            double teo, ep;
            int dif;

            if (!sim) sem_memoria();
            carga_executar(sim, &car);
            metricas_calcular(sim, &c, MECS[j], &r);

            direto_executar(&x, j, &c, &car);
            m1 = malloc((size_t)c.blocos + 1); m2 = malloc((size_t)c.blocos + 1);
            if (!m1 || !m2) sem_memoria();
            sim_mapa(sim, m1); disco_mapa(x.d, m2);
            dif = strcmp(m1, m2) != 0 || x.criados != r.criados || x.n != r.n_arquivos ||
                  x.falhas != r.falhas_espaco + r.falhas_frag;
            leituras_teoricas(&x, &teo, &ep);

            fprintf(o, "%s,%s,%d,%d,%d,%ld,%ld,%s,%.2f,%llu,%s,", exp, MN[j], c.tam_bloco, c.tam_ponteiro,
                    c.blocos, c.tam_min, c.tam_max, DN[c.distribuicao], c.prob_remocao, c.semente,
                    sim_origem(MECS[j]));
            fprintf(o, "%ld,%.4f,%.4f,%.4f,%d,", d_remocoes(&x),
                    d_remocoes(&x) ? (double)d_leit_remocao(&x) / (double)d_remocoes(&x) : 0.0, teo, ep, dif);
            metricas_csv_linha(o, &r);
            total_linhas++;
            total_divergencias += dif;
            free(m1); free(m2);
            direto_liberar(&x);
            sim_liberar(sim);
        }
        carga_liberar(&car);
    }
    fflush(o);
}

/* ------------------------------------------------------------------ experimentos */
static void exp_bloco(FILE *o) {
    int tb[] = {256, 512, 1024, 2048, 4096}, i;

    for (i = 0; i < 5; i++) {
        Config c = base();

        c.tam_bloco = tb[i]; c.blocos = (int)(DISCO_BYTES / tb[i]);
        rodar(o, "bloco", c);
    }
}

static void exp_ponteiro(FILE *o) {
    int p[] = {2, 4, 8}, i;

    for (i = 0; i < 3; i++) {
        Config c = base();

        c.tam_ponteiro = p[i];
        rodar(o, "ponteiro", c);
    }
}

static void exp_remocao(FILE *o) {
    int i;

    for (i = 0; i <= 6; i++) {
        Config c = base();

        c.prob_remocao = i / 10.0;
        rodar(o, "remocao", c);
    }
}

static void exp_tamanho(FILE *o) {
    long tmax[] = {8192, 32768, 131072, 524288};
    int i, d;

    for (d = 0; d < 2; d++)
        for (i = 0; i < 4; i++) {
            Config c = base();

            c.tam_max = tmax[i]; c.distribuicao = (Distribuicao)d;
            rodar(o, "tamanho", c);
        }
}

static void exp_disco(FILE *o) {
    int e, ate = RAPIDO ? 16 : 20;

    for (e = 10; e <= ate; e++) {
        Config c = base();

        c.blocos = 1 << e;
        rodar(o, "disco", c);
    }
}

/* Para cada semente e mecanismo: aplica a carga base e le o PRIMEIRO e o ULTIMO
 * byte de cada bloco k de cada arquivo. Confere: bloco devolvido == k-esimo da
 * lista de blocos; leituras == k + 1 (encadeada) ou 1 (FAT). Grava, por k, a
 * media/minimo/maximo observados e o numero de erros. */
static void exp_posicao(FILE *o) {
    Config c = base();
    int s, j;

    fprintf(stderr, "  [posicao] le todos os blocos de todos os arquivos (carga base)\n");
    fputs("metodo,tam_bloco,tam_ponteiro,semente,k,amostras,leituras_media,leituras_min,leituras_max,"
          "leituras_teoricas,erros\n", o);
    for (s = 1; s <= N_SEM; s++) {
        Carga car;

        c.semente = (unsigned long long)s;
        if (carga_gerar(&c, &car)) sem_memoria();
        for (j = 0; j < 2; j++) {
            Direto x;
            int kmax, k, a, q, cap = 4096, *blk = malloc(sizeof(int) * 4096);
            long *amostras, *soma, *mn, *mx, *erros;
            char *ind = malloc(4096);

            direto_executar(&x, j, &c, &car);
            kmax = (int)(c.tam_max / d_util(&x)) + 2;
            amostras = calloc((size_t)kmax, sizeof(long)); soma = calloc((size_t)kmax, sizeof(long));
            mn = calloc((size_t)kmax, sizeof(long)); mx = calloc((size_t)kmax, sizeof(long));
            erros = calloc((size_t)kmax, sizeof(long));
            if (!blk || !ind || !amostras || !soma || !mn || !mx || !erros) sem_memoria();

            for (a = 0; a < x.n; a++) {
                long T = d_tamanho(&x, x.nomes[a]), u = d_util(&x);

                q = d_blocos(&x, x.nomes[a], blk, ind, cap);
                if (q > cap || q > kmax) { fprintf(stderr, "ERRO: arquivo maior que o previsto\n"); exit(1); }
                for (k = 0; k < q; k++) {
                    long offs[2], esperado = j ? 1 : k + 1;
                    int t;

                    offs[0] = (long)k * u;
                    offs[1] = (long)k * u + u - 1 < T ? (long)k * u + u - 1 : T - 1;
                    for (t = 0; t < 2; t++) {
                        Resultado r = d_ler(&x, x.nomes[a], offs[t]);

                        if (!r.ok || r.bloco != blk[k] || r.leituras != esperado) erros[k]++;
                        if (amostras[k] == 0 || r.leituras < mn[k]) mn[k] = r.leituras;
                        if (r.leituras > mx[k]) mx[k] = r.leituras;
                        soma[k] += r.leituras;
                        amostras[k]++;
                        total_leituras_conferidas++;
                    }
                }
            }
            for (k = 0; k < kmax; k++) {
                if (amostras[k] == 0) continue;
                fprintf(o, "%s,%d,%d,%d,%d,%ld,%.4f,%ld,%ld,%d,%ld\n", MN[j], c.tam_bloco, c.tam_ponteiro, s, k,
                        amostras[k], (double)soma[k] / (double)amostras[k], mn[k], mx[k], j ? 1 : k + 1, erros[k]);
                total_erros_leitura += erros[k];
            }
            free(amostras); free(soma); free(mn); free(mx); free(erros); free(blk); free(ind);
            direto_liberar(&x);
        }
        carga_liberar(&car);
    }
    fflush(o);
}

int main(int argc, char **argv) {
    const char *saida = "ef_resultados.csv", *saida_leit = "ef_leituras.csv", *exp = "todos";
    int i, t, ok;
    FILE *o = NULL;
    clock_t t0 = clock();

    for (i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--sementes") && i + 1 < argc) N_SEM = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--leituras") && i + 1 < argc) saida_leit = argv[++i];
        else if (!strcmp(argv[i], "--exp") && i + 1 < argc) exp = argv[++i];
        else if (!strcmp(argv[i], "--rapido")) RAPIDO = 1;
        else if (argv[i][0] == '-') { fprintf(stderr, "opcao desconhecida: %s\n", argv[i]); return 2; }
        else saida = argv[i];
    }
    if (N_SEM < 1) { fprintf(stderr, "ERRO: --sementes deve ser >= 1\n"); return 2; }
    if (N_SEM < 5) fprintf(stderr, "aviso: o enunciado exige no minimo 5 sementes (pedido: %d)\n", N_SEM);
    for (i = 0; i < 2; i++)
        if (strcmp(sim_origem(MECS[i]), "real")) {
            fprintf(stderr, "ERRO: %s nao e a implementacao real (src/)\n", MN[i]);
            return 2;
        }

    t = !strcmp(exp, "todos");
    if (t || strcmp(exp, "posicao")) {
        o = fopen(saida, "wb");                       /* binario: mesmo CSV (\n) no Windows e no Linux */
        if (!o) { perror(saida); return 1; }
        cabecalho(o);
        if (t || !strcmp(exp, "bloco")) exp_bloco(o);
        if (t || !strcmp(exp, "ponteiro")) exp_ponteiro(o);
        if (t || !strcmp(exp, "remocao")) exp_remocao(o);
        if (t || !strcmp(exp, "tamanho")) exp_tamanho(o);
        if (t || !strcmp(exp, "disco")) exp_disco(o);
        fclose(o);
        fprintf(stderr, "gravado %s: %ld linhas, %d sementes por configuracao\n", saida, total_linhas, N_SEM);
    }
    if (t || !strcmp(exp, "posicao")) {
        o = fopen(saida_leit, "wb");
        if (!o) { perror(saida_leit); return 1; }
        exp_posicao(o);
        fclose(o);
        fprintf(stderr, "gravado %s: %ld leituras conferidas\n", saida_leit, total_leituras_conferidas);
    }
    if (total_linhas == 0 && total_leituras_conferidas == 0) {
        fprintf(stderr, "ERRO: experimento desconhecido: %s\n", exp);
        return 2;
    }

    ok = total_divergencias == 0 && total_erros_leitura == 0;
    fprintf(stderr, "validacao: %ld divergencias adaptador x execucao direta, %ld erros de leitura (%s) - %.0f s\n",
            total_divergencias, total_erros_leitura, ok ? "OK" : "FALHOU",
            (double)(clock() - t0) / CLOCKS_PER_SEC);
    return ok ? 0 : 1;
}
