/* adaptador_sim.c - liga o meu lado (carga, metricas, experimentos) ao
 * simulador do grupo SEM alterar o codigo deles.
 *
 * Contigua: usa src/contigua.c. Encadeada, FAT e i-nodes: usam as funcoes de
 * contrato_mecanismos.h (versao real em src/ ou, enquanto nao existir, a
 * provisoria de provisorio/). O Makefile define TEM_ENCADEADA / TEM_FAT /
 * TEM_INODE quando alguma das duas esta compilada e PROV_* quando for a
 * provisoria. */
#include <stdlib.h>
#include <string.h>
#include "sim_api.h"
#include "metricas.h"
#include "comum.h"
#include "disco.h"
#include "contigua.h"
#include "contrato_mecanismos.h"

typedef struct { char nome[TAM_NOME]; long tam; } Reg;

struct Sim {
    Config cfg; Metodo m;
    Disco *d;
    void *impl;                       /* Contigua* | struct Encadeada* | struct Fat* | struct Inode* */
    Reg *reg; ArquivoInfo *info;      /* arquivos em ORDEM DE CRIACAO (a lista da contigua
                                         troca a ordem em remover e compactar) */
    int n, cap;
    int *dono; char *ind;             /* buffers da visao */
    int sujo;                         /* visao precisa ser refeita */
    Contadores k;
};

int sim_disponivel(Metodo m) {
    switch (m) {
    case M_CONTIGUA: return 1;
#ifdef TEM_ENCADEADA
    case M_ENCADEADA: return 1;
#endif
#ifdef TEM_FAT
    case M_FAT: return 1;
#endif
#ifdef TEM_INODE
    case M_INODE: return 1;
#endif
    default: return 0;
    }
}

/* "real" ou "provisorio": vai para a coluna impl do CSV. */
const char *sim_origem(Metodo m) {
    switch (m) {
#ifdef PROV_ENCADEADA
    case M_ENCADEADA: return "provisorio";
#endif
#ifdef PROV_FAT
    case M_FAT: return "provisorio";
#endif
#ifdef PROV_INODE
    case M_INODE: return "provisorio";
#endif
    default: return sim_disponivel(m) ? "real" : "ausente";
    }
}

static int mapear(Motivo mo) {
    switch (mo) {
    case MOTIVO_NENHUM: return SIM_OK;
    case MOTIVO_FALTA_ESPACO: return SIM_ERR_ESPACO;
    case MOTIVO_FRAG_EXTERNA: return SIM_ERR_FRAG;
    case MOTIVO_NOME_EXISTENTE: return SIM_ERR_EXISTE;
    case MOTIVO_INEXISTENTE: return SIM_ERR_INEXISTE;
    case MOTIVO_OFFSET_INVALIDO: return SIM_ERR_OFFSET;
    default: return SIM_ERR_INVALIDO;
    }
}

/* ---------------------------------------------------------------- despacho */
static void *impl_novo(Sim *s) {
    const Config *cfg = &s->cfg;
    switch (s->m) {
    case M_CONTIGUA: {
        PoliticaSim p = cfg->politica;
        return contigua_nova(s->d, p == POL_BEST ? POLITICA_BEST : p == POL_WORST ? POLITICA_WORST : POLITICA_FIRST,
                             cfg->compactacao);
    }
#ifdef TEM_ENCADEADA
    case M_ENCADEADA: return encadeada_nova(s->d);
#endif
#ifdef TEM_FAT
    case M_FAT: return fat_nova(s->d);
#endif
#ifdef TEM_INODE
    case M_INODE: return inode_novo(s->d, cfg->diretos);
#endif
    default: return NULL;
    }
}

static void impl_destruir(Sim *s) {
    if (!s->impl) return;
    switch (s->m) {
    case M_CONTIGUA: contigua_destruir(s->impl); break;
#ifdef TEM_ENCADEADA
    case M_ENCADEADA: encadeada_destruir(s->impl); break;
#endif
#ifdef TEM_FAT
    case M_FAT: fat_destruir(s->impl); break;
#endif
#ifdef TEM_INODE
    case M_INODE: inode_destruir(s->impl); break;
#endif
    default: break;
    }
}

static Resultado impl_criar(Sim *s, const char *nome, long tam) {
    switch (s->m) {
#ifdef TEM_ENCADEADA
    case M_ENCADEADA: return encadeada_criar(s->impl, nome, tam);
#endif
#ifdef TEM_FAT
    case M_FAT: return fat_criar(s->impl, nome, tam);
#endif
#ifdef TEM_INODE
    case M_INODE: return inode_criar(s->impl, nome, tam);
#endif
    default: return contigua_criar(s->impl, nome, tam);
    }
}

static Resultado impl_remover(Sim *s, const char *nome) {
    switch (s->m) {
#ifdef TEM_ENCADEADA
    case M_ENCADEADA: return encadeada_remover(s->impl, nome);
#endif
#ifdef TEM_FAT
    case M_FAT: return fat_remover(s->impl, nome);
#endif
#ifdef TEM_INODE
    case M_INODE: return inode_remover(s->impl, nome);
#endif
    default: return contigua_remover(s->impl, nome);
    }
}

static Resultado impl_ler(Sim *s, const char *nome, long off) {
    switch (s->m) {
#ifdef TEM_ENCADEADA
    case M_ENCADEADA: return encadeada_ler(s->impl, nome, off);
#endif
#ifdef TEM_FAT
    case M_FAT: return fat_ler(s->impl, nome, off);
#endif
#ifdef TEM_INODE
    case M_INODE: return inode_ler(s->impl, nome, off);
#endif
    default: return contigua_ler(s->impl, nome, off);
    }
}

/* Blocos do arquivo, em ordem. Devolve a quantidade (0 se nao existe). */
static int impl_blocos(const Sim *s, const char *nome, int *blk, char *ind, int cap) {
    switch (s->m) {
#ifdef TEM_ENCADEADA
    case M_ENCADEADA: return encadeada_blocos(s->impl, nome, blk, ind, cap);
#endif
#ifdef TEM_FAT
    case M_FAT: return fat_blocos(s->impl, nome, blk, ind, cap);
#endif
#ifdef TEM_INODE
    case M_INODE: return inode_blocos(s->impl, nome, blk, ind, cap);
#endif
    default: {
        const Arquivo *a = contigua_buscar(s->impl, nome);
        int n = a ? a->n_blocos : 0;
        for (int b = 0; b < n && b < cap; b++) { blk[b] = a->inicio + b; ind[b] = 0; }
        return n;
    }
    }
}

/* ---------------------------------------------------------------- API */
Sim *sim_novo(const Config *cfg, Metodo m) {
    if (!sim_disponivel(m)) return NULL;
    Sim *s = calloc(1, sizeof *s);
    if (!s) return NULL;
    s->cfg = *cfg; s->m = m; s->sujo = 1;
    s->d = disco_novo(cfg->blocos, cfg->tam_bloco, cfg->tam_ponteiro);
    s->impl = s->d ? impl_novo(s) : NULL;
    s->dono = malloc(sizeof(int) * (size_t)cfg->blocos);
    s->ind = calloc((size_t)cfg->blocos, 1);
    if (!s->impl || !s->dono || !s->ind) { sim_liberar(s); return NULL; }
    contadores_zerar(&s->k);
    return s;
}

void sim_liberar(Sim *s) {
    if (!s) return;
    impl_destruir(s); disco_destruir(s->d);
    free(s->reg); free(s->info); free(s->dono); free(s->ind); free(s);
}

Contadores *sim_contadores(Sim *s) { return &s->k; }
const Contigua *adaptador_contigua(const Sim *s) { return s->m == M_CONTIGUA ? (const Contigua *)s->impl : NULL; }
const Disco *adaptador_disco(const Sim *s) { return s->d; }   /* para os testes */

int sim_n_arquivos(const Sim *s) { return s->n; }
const char *sim_nome_arquivo(const Sim *s, int idx) { return s->reg[idx].nome; }

int sim_criar(Sim *s, const char *nome, long tam) {
    Resultado r = impl_criar(s, nome, tam);
    int rc = mapear(r.motivo);
    if (r.ok) {
        if (s->n == s->cap) {
            s->cap = s->cap ? 2 * s->cap : 64;
            s->reg = realloc(s->reg, sizeof(Reg) * (size_t)s->cap);
            s->info = realloc(s->info, sizeof(ArquivoInfo) * (size_t)s->cap);
        }
        strcpy(s->reg[s->n].nome, nome); s->reg[s->n].tam = tam; s->n++;
    }
    s->sujo = 1;
    contadores_registrar_criacao(&s->k, rc);
    if (s->m == M_CONTIGUA) s->k.blocos_movidos = ((Contigua *)s->impl)->blocos_movidos;
    return rc;
}

int sim_remover(Sim *s, const char *nome) {
    Resultado r = impl_remover(s, nome);
    if (r.ok)
        for (int i = 0; i < s->n; i++)
            if (!strcmp(s->reg[i].nome, nome)) {
                memmove(&s->reg[i], &s->reg[i + 1], sizeof(Reg) * (size_t)(s->n - i - 1));
                s->n--; break;
            }
    s->sujo = 1;
    return mapear(r.motivo);
}

int sim_ler(Sim *s, const char *nome, long offset, int *leituras) {
    Resultado r = impl_ler(s, nome, offset);
    if (r.ok && leituras) *leituras = r.leituras;
    return mapear(r.motivo);
}

void sim_mapa(const Sim *s, char *saida) {
    if (s->m == M_CONTIGUA) contigua_mapa(s->impl, saida);
    else disco_mapa(s->d, saida);
}

void sim_visao(const Sim *s, VisaoDisco *v) {
    Sim *w = (Sim *)s;                                /* buffers internos de cache */
    if (w->sujo) {
        int N = s->cfg.blocos;
        for (int i = 0; i < N; i++) { w->dono[i] = -1; w->ind[i] = 0; }
        int cap = 64, *blk = malloc(sizeof(int) * (size_t)cap); char *ind = malloc((size_t)cap);
        for (int i = 0; i < s->n; i++) {
            int q = impl_blocos(s, s->reg[i].nome, blk, ind, cap);
            if (q > cap) {                            /* buffer pequeno: refaz com o tamanho certo */
                cap = q; blk = realloc(blk, sizeof(int) * (size_t)cap); ind = realloc(ind, (size_t)cap);
                q = impl_blocos(s, s->reg[i].nome, blk, ind, cap);
            }
            for (int b = 0; b < q; b++)
                if (blk[b] >= 0 && blk[b] < N) { w->dono[blk[b]] = i; w->ind[blk[b]] = ind[b]; }
            w->info[i].nome = s->reg[i].nome; w->info[i].tam = s->reg[i].tam;
        }
        free(blk); free(ind);
        w->sujo = 0;
    }
    v->blocos = s->cfg.blocos; v->dono = s->dono; v->indireto = s->ind;
    v->n_arq = s->n; v->arqs = s->info;
}
