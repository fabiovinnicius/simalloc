/* modelo_provisorio.c - ENCADEADA, FAT e I-NODES de BANCADA, so para testar a
 * minha parte (carga, metricas, experimentos, graficos) enquanto os mecanismos
 * reais nao chegam. NAO sao a entrega de ninguem: assim que existir
 * src/encadeada.c, src/fat.c ou src/inode.c, o Makefile para de compilar o
 * trecho correspondente daqui (-DPROV_ENCADEADA / -DPROV_FAT / -DPROV_INODE).
 *
 * Seguem o enunciado e os slides 3 e 4:
 *   encadeada: ceil(tam / (B - p)) blocos livres de menor numero; ler = k + 1.
 *   fat:       ceil(tam / B) blocos livres de menor numero; ler = 1.
 *   inode:     D diretos, indireto simples, indireto duplo; o indireto vem
 *              antes do primeiro dado que o usa; ler = 1, 2 ou 3.
 * Todos: criar e atomico; remover libera tudo. O CSV marca impl=provisorio. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "contrato_mecanismos.h"

typedef struct { char nome[TAM_NOME]; long tam; int n, *blk; char *ind; } PFile;
typedef struct { Disco *d; PFile *f; int n, cap, D; } PBase;

static Resultado res(int ok, Motivo m, const char *msg) {
    Resultado r; memset(&r, 0, sizeof r);
    r.ok = ok; r.motivo = m; r.bloco = -1;
    snprintf(r.mensagem, MAX_MSG, "%s", msg);
    return r;
}
static int p_achar(const PBase *b, const char *nome) {
    for (int i = 0; i < b->n; i++) if (!strcmp(b->f[i].nome, nome)) return i;
    return -1;
}
static PBase *p_novo(Disco *d, int D) {
    PBase *b = calloc(1, sizeof *b);
    if (b) { b->d = d; b->D = D; }
    return b;
}
static void p_destruir(PBase *b) {
    if (!b) return;
    for (int i = 0; i < b->n; i++) { free(b->f[i].blk); free(b->f[i].ind); }
    free(b->f); free(b);
}
static Resultado p_remover(PBase *b, const char *nome) {
    int i = nome ? p_achar(b, nome) : -1;
    if (i < 0) return res(0, MOTIVO_INEXISTENTE, "erro: o arquivo nao existe");
    for (int k = 0; k < b->f[i].n; k++) disco_liberar(b->d, b->f[i].blk[k]);
    free(b->f[i].blk); free(b->f[i].ind);
    b->f[i] = b->f[b->n - 1]; b->n--;
    return res(1, MOTIVO_NENHUM, "removido");
}
static int p_blocos(const PBase *b, const char *nome, int *blk, char *ind, int cap) {
    int i = p_achar(b, nome);
    if (i < 0) return 0;
    for (int k = 0; k < b->f[i].n && k < cap; k++) { blk[k] = b->f[i].blk[k]; ind[k] = b->f[i].ind[k]; }
    return b->f[i].n;
}

/* Plano de blocos de um arquivo: ind_plan[k] = 1 se o k-esimo bloco alocado e
 * indireto. Devolve o total de blocos (dados + indiretos), ou -1 se grande demais. */
static long plano(int kind, const Disco *d, int D, long tam, char **plan_out) {
    long B = d->tam_bloco, p = d->tam_ponteiro;
    long util = (kind == 0) ? B - p : B;
    if (util <= 0) return -1;
    long nd = (tam + util - 1) / util, P = B / p, total = nd;
    char *plan = NULL;
    if (kind == 2) {
        long rest = nd > D ? nd - D : 0;
        long ind1 = rest > 0, ind2 = 0;
        if (rest > P) { long r2 = rest - P; ind2 = 1 + (r2 + P - 1) / P; if (r2 > P * P) return -1; }
        total = nd + ind1 + ind2;
        plan = calloc((size_t)total, 1);
        if (!plan) return -1;
        long pos = 0, dados = 0;
        while (dados < nd) {
            if (dados == D) plan[pos++] = 1;                                    /* indireto simples */
            else if (dados == D + P) { plan[pos++] = 1; plan[pos++] = 1; }      /* indice do duplo + 1o indireto */
            else if (dados > D + P && (dados - D - P) % P == 0) plan[pos++] = 1; /* indireto do proximo grupo */
            pos++; dados++;
        }
    } else {
        plan = calloc((size_t)total, 1);
        if (!plan) return -1;
    }
    *plan_out = plan;
    return total;
}

static Resultado p_criar(PBase *b, int kind, const char *nome, long tam) {
    if (!nome || !nome[0] || strlen(nome) >= TAM_NOME) return res(0, MOTIVO_NOME_INVALIDO, "erro: nome invalido");
    if (p_achar(b, nome) >= 0) return res(0, MOTIVO_NOME_EXISTENTE, "erro: o arquivo ja existe");
    if (tam <= 0) return res(0, MOTIVO_TAMANHO_INVALIDO, "erro: tamanho invalido");
    char *plan = NULL;
    long total = plano(kind, b->d, b->D, tam, &plan);
    if (total < 0) return res(0, MOTIVO_TAMANHO_INVALIDO, "erro: arquivo grande demais");
    if (total > disco_total_livres(b->d)) { free(plan); return res(0, MOTIVO_FALTA_ESPACO, "falha por falta de espaco"); }
    if (b->n == b->cap) { b->cap = b->cap ? 2 * b->cap : 16; b->f = realloc(b->f, sizeof(PFile) * (size_t)b->cap); }
    PFile *f = &b->f[b->n];
    memset(f, 0, sizeof *f);
    strcpy(f->nome, nome); f->tam = tam; f->n = (int)total;
    f->blk = malloc(sizeof(int) * (size_t)total); f->ind = plan;
    for (long k = 0; k < total; k++) {
        int x = disco_menor_livre(b->d);
        disco_ocupar(b->d, x, nome, plan[k] ? BLOCO_INDIRETO : BLOCO_DADOS);
        f->blk[k] = x;
    }
    b->n++;
    return res(1, MOTIVO_NENHUM, "criado");
}

static Resultado p_ler(PBase *b, int kind, const char *nome, long off) {
    int i = nome ? p_achar(b, nome) : -1;
    if (i < 0) return res(0, MOTIVO_INEXISTENTE, "erro: o arquivo nao existe");
    if (off < 0 || off >= b->f[i].tam) return res(0, MOTIVO_OFFSET_INVALIDO, "erro: offset alem do fim");
    long B = b->d->tam_bloco, p = b->d->tam_ponteiro, P = B / p;
    Resultado r = res(1, MOTIVO_NENHUM, "lido");
    if (kind == 0) r.leituras = (int)(off / (B - p)) + 1;
    else if (kind == 1) r.leituras = 1;
    else { long k = off / B; r.leituras = k < b->D ? 1 : k < b->D + P ? 2 : 3; }
    disco_registrar_leitura(b->d, r.leituras);
    return r;
}

#ifdef PROV_ENCADEADA
struct Encadeada { PBase b; };
struct Encadeada *encadeada_nova(Disco *d) { return (struct Encadeada *)p_novo(d, 0); }
void encadeada_destruir(struct Encadeada *m) { p_destruir((PBase *)m); }
Resultado encadeada_criar(struct Encadeada *m, const char *n, long t) { return p_criar((PBase *)m, 0, n, t); }
Resultado encadeada_remover(struct Encadeada *m, const char *n) { return p_remover((PBase *)m, n); }
Resultado encadeada_ler(struct Encadeada *m, const char *n, long o) { return p_ler((PBase *)m, 0, n, o); }
int encadeada_blocos(const struct Encadeada *m, const char *n, int *b, char *i, int c) { return p_blocos((const PBase *)m, n, b, i, c); }
#endif
#ifdef PROV_FAT
struct Fat { PBase b; };
struct Fat *fat_nova(Disco *d) { return (struct Fat *)p_novo(d, 0); }
void fat_destruir(struct Fat *m) { p_destruir((PBase *)m); }
Resultado fat_criar(struct Fat *m, const char *n, long t) { return p_criar((PBase *)m, 1, n, t); }
Resultado fat_remover(struct Fat *m, const char *n) { return p_remover((PBase *)m, n); }
Resultado fat_ler(struct Fat *m, const char *n, long o) { return p_ler((PBase *)m, 1, n, o); }
int fat_blocos(const struct Fat *m, const char *n, int *b, char *i, int c) { return p_blocos((const PBase *)m, n, b, i, c); }
#endif
#ifdef PROV_INODE
struct Inode { PBase b; };
struct Inode *inode_novo(Disco *d, int D) { return (struct Inode *)p_novo(d, D); }
void inode_destruir(struct Inode *m) { p_destruir((PBase *)m); }
Resultado inode_criar(struct Inode *m, const char *n, long t) { return p_criar((PBase *)m, 2, n, t); }
Resultado inode_remover(struct Inode *m, const char *n) { return p_remover((PBase *)m, n); }
Resultado inode_ler(struct Inode *m, const char *n, long o) { return p_ler((PBase *)m, 2, n, o); }
int inode_blocos(const struct Inode *m, const char *n, int *b, char *i, int c) { return p_blocos((const PBase *)m, n, b, i, c); }
#endif
