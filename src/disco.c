#include "disco.h"

#include <ctype.h>
#include <stdlib.h>

/* ---- mapa de bits: 1 bit por bloco (0 = livre, 1 = ocupado) ---- */
static int bit_get(const Disco *d, int i) {
    return (d->bits[i >> 3] >> (i & 7)) & 1;
}

static void bit_set(Disco *d, int i) {
    d->bits[i >> 3] = (unsigned char)(d->bits[i >> 3] | (1u << (i & 7)));
}

static void bit_clear(Disco *d, int i) {
    d->bits[i >> 3] = (unsigned char)(d->bits[i >> 3] & ~(1u << (i & 7)));
}

static int bloco_valido(const Disco *d, int i) {
    return i >= 0 && i < d->num_blocos;
}

Disco *disco_novo(int num_blocos, int tam_bloco, int tam_ponteiro) {
    Disco *d;

    if (num_blocos <= 0 || tam_bloco <= 0 || tam_ponteiro <= 0)
        return NULL;
    d = calloc(1, sizeof *d);
    if (d == NULL)
        return NULL;
    d->num_blocos = num_blocos;
    d->tam_bloco = tam_bloco;
    d->tam_ponteiro = tam_ponteiro;
    d->bits = calloc((size_t)(num_blocos + 7) / 8, 1);
    d->inicial = calloc((size_t)num_blocos, 1);
    d->tipo = calloc((size_t)num_blocos, 1);
    if (d->bits == NULL || d->inicial == NULL || d->tipo == NULL) {
        disco_destruir(d);
        return NULL;
    }
    return d;
}

void disco_destruir(Disco *d) {
    if (d == NULL)
        return;
    free(d->bits);
    free(d->inicial);
    free(d->tipo);
    free(d);
}

int disco_esta_livre(const Disco *d, int i) {
    return bloco_valido(d, i) && bit_get(d, i) == 0;
}

int disco_ocupar(Disco *d, int i, const char *dono, TipoBloco tipo) {
    if (!bloco_valido(d, i) || dono == NULL || dono[0] == '\0')
        return -1;
    if (tipo != BLOCO_DADOS && tipo != BLOCO_INDIRETO)
        return -1;
    if (bit_get(d, i))
        return -1;
    bit_set(d, i);
    d->inicial[i] = dono[0];
    d->tipo[i] = (unsigned char)tipo;
    d->ocupados++;
    return 0;
}

int disco_liberar(Disco *d, int i) {
    if (!bloco_valido(d, i) || !bit_get(d, i))
        return -1;
    bit_clear(d, i);
    d->inicial[i] = 0;
    d->tipo[i] = BLOCO_LIVRE;
    d->ocupados--;
    return 0;
}

TipoBloco disco_tipo(const Disco *d, int i) {
    if (!bloco_valido(d, i))
        return BLOCO_LIVRE;
    return (TipoBloco)d->tipo[i];
}

int disco_menor_livre(const Disco *d) {
    int i;

    for (i = 0; i < d->num_blocos; i++)
        if (!bit_get(d, i))
            return i;
    return -1;
}

int disco_total_livres(const Disco *d) {
    return d->num_blocos - d->ocupados;
}

int disco_buracos(const Disco *d, Buraco *saida, int capacidade) {
    int i, n = 0, inicio = -1;

    for (i = 0; i < d->num_blocos; i++) {
        if (!bit_get(d, i)) {
            if (inicio < 0)
                inicio = i;
        } else if (inicio >= 0) {
            if (n < capacidade) {
                saida[n].inicio = inicio;
                saida[n].tamanho = i - inicio;
            }
            n++;
            inicio = -1;
        }
    }
    if (inicio >= 0) {
        if (n < capacidade) {
            saida[n].inicio = inicio;
            saida[n].tamanho = d->num_blocos - inicio;
        }
        n++;
    }
    return n;
}

void disco_resumo_livres(const Disco *d, int *total, int *qtd_buracos, int *maior) {
    int i, corrente = 0, n = 0, max = 0;

    for (i = 0; i < d->num_blocos; i++) {
        if (!bit_get(d, i)) {
            if (corrente == 0)
                n++;
            corrente++;
            if (corrente > max)
                max = corrente;
        } else {
            corrente = 0;
        }
    }
    if (total != NULL)
        *total = d->num_blocos - d->ocupados;
    if (qtd_buracos != NULL)
        *qtd_buracos = n;
    if (maior != NULL)
        *maior = max;
}

void disco_mapa(const Disco *d, char *saida) {
    int i;

    for (i = 0; i < d->num_blocos; i++) {
        if (!bit_get(d, i))
            saida[i] = '.';
        else if (d->tipo[i] == BLOCO_INDIRETO)
            saida[i] = (char)tolower((unsigned char)d->inicial[i]);
        else
            saida[i] = (char)toupper((unsigned char)d->inicial[i]);
    }
    saida[d->num_blocos] = '\0';
}

void disco_registrar_leitura(Disco *d, long qtd) {
    d->leituras += qtd;
}
