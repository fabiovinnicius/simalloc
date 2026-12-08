#include "carga.h"
#include "metricas.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned long long splitmix64(unsigned long long *s) {
    unsigned long long z = (*s += 0x9E3779B97F4A7C15ULL);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
}
void rng_init(Rng *r, unsigned long long semente) { r->s = semente; }
unsigned long long rng_next(Rng *r) { return splitmix64(&r->s); }
double rng_uniforme(Rng *r) { return (rng_next(r) >> 11) * (1.0 / 9007199254740992.0); }

int carga_gerar(const Config *cfg, Carga *c) {
    c->n = 0; c->passos = NULL;
    if (cfg->arquivos <= 0) return 0;
    c->passos = malloc(sizeof(Passo) * (size_t)cfg->arquivos);
    if (!c->passos) return -1;
    c->n = cfg->arquivos;

    long lo = cfg->tam_min < 1 ? 1 : cfg->tam_min;
    long hi = cfg->tam_max < lo ? lo : cfg->tam_max;
    Rng r; rng_init(&r, cfg->semente);

    for (int i = 0; i < c->n; i++) {
        /* Ordem fixa: 3 sorteios por tentativa, sempre, mesmo sem remocao,
         * para a sequencia nao "desalinhar" entre configuracoes. */
        double ut = rng_uniforme(&r);
        double ur = rng_uniforme(&r);
        double ue = rng_uniforme(&r);
        double f = (cfg->distribuicao == DIST_PEQUENOS) ? ut * ut * ut : ut;
        long tam = lo + (long)(f * (double)(hi - lo + 1));
        if (tam > hi) tam = hi;
        c->passos[i].tam = tam;
        c->passos[i].remover = (ur < cfg->prob_remocao);
        c->passos[i].u_escolha = ue;
    }
    return 0;
}

void carga_liberar(Carga *c) { free(c->passos); c->passos = NULL; c->n = 0; }

void carga_executar(Sim *sim, const Carga *c) {
    Contadores *k = sim_contadores(sim);
    char nome[32], alvo[64];
    for (int i = 0; i < c->n; i++) {
        snprintf(nome, sizeof nome, "f%d", i);
        int rc = sim_criar(sim, nome, c->passos[i].tam);
        /* Falha nao altera o disco, entao a ocupacao agora e a de antes da tentativa. */
        if (rc == SIM_ERR_FRAG && k->ocup_1a_frag < 0) k->ocup_1a_frag = metricas_ocupacao(sim);
        if (rc == SIM_ERR_ESPACO && k->ocup_1a_espaco < 0) k->ocup_1a_espaco = metricas_ocupacao(sim);

        if (c->passos[i].remover) {
            int n = sim_n_arquivos(sim);
            if (n > 0) {
                int idx = (int)(c->passos[i].u_escolha * n);
                if (idx >= n) idx = n - 1;
                strncpy(alvo, sim_nome_arquivo(sim, idx), sizeof alvo - 1);
                alvo[sizeof alvo - 1] = '\0';
                sim_remover(sim, alvo);
            }
        }
    }
}
