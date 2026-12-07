#ifndef METRICAS_H
#define METRICAS_H
#include <stdio.h>
#include "sim_api.h"

typedef struct {
    Metodo metodo;
    /* espaco */
    double ocupacao;                 /* blocos usados / total                */
    int blocos_usados, blocos_dados, blocos_indiretos;
    long frag_interna_bytes;         /* sobra no ultimo bloco de dados        */
    long disco_ponteiros_bytes;      /* ponteiros dentro dos blocos (encadeada) */
    long disco_indiretos_bytes;      /* blocos indiretos (i-nodes)            */
    double eficiencia;               /* bytes de arquivos / bytes ocupados    */
    /* falhas e buracos */
    long tentativas, criados, falhas_espaco, falhas_frag;
    double ocup_1a_frag, ocup_1a_espaco;
    int n_buracos, maior_buraco;
    long blocos_movidos;
    /* acesso e memoria */
    long memoria_bytes;              /* FAT inteira ou i-nodes existentes     */
    double espalh_medio; int espalh_max;
    double leituras_medias;
    int n_arquivos;
} Metricas;

void contadores_zerar(Contadores *c);
void contadores_registrar_criacao(Contadores *c, int rc);
double metricas_ocupacao(Sim *s);

/* Calcula tudo a partir do estado final do disco. As leituras sao
 * amostradas (arquivo e offset sorteados) com um gerador derivado de
 * cfg->semente, entao o resultado e reproduzivel. */
void metricas_calcular(Sim *s, const Config *cfg, Metodo m, Metricas *r);

/* Comando "estat" */
void metricas_imprimir(FILE *f, const Metricas *r);
void comando_estat(Sim *s, const Config *cfg, Metodo m);

/* CSV (usado pelos experimentos) */
void metricas_csv_cabecalho(FILE *f);   /* sem quebra de linha */
void metricas_csv_linha(FILE *f, const Metricas *r); /* com quebra de linha */

#endif
