#ifndef CARGA_H
#define CARGA_H
#include "sim_api.h"

/* Gerador pseudoaleatorio proprio (splitmix64): mesma sequencia em Windows,
 * Linux e qualquer compilador, ao contrario de rand(). */
typedef struct { unsigned long long s; } Rng;
void rng_init(Rng *r, unsigned long long semente);
unsigned long long rng_next(Rng *r);
double rng_uniforme(Rng *r);          /* [0,1) */

/* Uma tentativa de criacao + a decisao de remocao que vem depois dela. */
typedef struct {
    long tam;          /* tamanho sorteado, em bytes                      */
    int remover;       /* 1 se, apos a tentativa, remove um arquivo       */
    double u_escolha;  /* em [0,1): escolhe o arquivo entre os existentes
                          do PROPRIO disco: indice = floor(u * n_existentes) */
} Passo;

typedef struct { int n; Passo *passos; } Carga;

/* Sorteia tudo UMA vez (depende so de semente, arquivos, tam_min, tam_max,
 * distribuicao, prob_remocao). Retorna 0 em sucesso. */
int carga_gerar(const Config *cfg, Carga *c);
void carga_liberar(Carga *c);

/* Aplica a carga a um disco (cada mecanismo usa o seu). Os arquivos se
 * chamam f0, f1, ... (numero da tentativa). */
void carga_executar(Sim *sim, const Carga *c);

#endif
