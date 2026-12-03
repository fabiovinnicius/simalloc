/* Modelo do disco e mapa de bits (slide 3 do projeto).
 *
 * O disco é um vetor de blocos. Cada bloco está livre, guarda dados de um
 * arquivo ou é um bloco indireto de i-node. Os blocos livres são controlados
 * por um mapa de bits real (1 bit por bloco: 0 = livre, 1 = ocupado), usado
 * pelos quatro mecanismos.
 *
 * A FAT e os i-nodes ficam fora destes blocos (regra 6 do enunciado): só os
 * blocos indiretos dos i-nodes ocupam blocos do disco.
 */
#ifndef DISCO_H
#define DISCO_H

typedef enum {
    BLOCO_LIVRE = 0,
    BLOCO_DADOS,
    BLOCO_INDIRETO
} TipoBloco;

typedef struct {
    int inicio;
    int tamanho;
} Buraco;

typedef struct {
    int num_blocos;
    int tam_bloco;                /* B, em bytes */
    int tam_ponteiro;             /* p, em bytes */
    int ocupados;                 /* quantidade de bits 1 */
    long leituras;                /* contador de leituras de disco */
    unsigned char *bits;          /* mapa de bits: (num_blocos + 7) / 8 bytes */
    char *inicial;                /* primeira letra do nome do dono de cada bloco */
    unsigned char *tipo;          /* TipoBloco de cada bloco */
} Disco;

/* Quantas posições o vetor de buracos precisa ter: nunca há mais que (N + 1) / 2 buracos. */
#define DISCO_MAX_BURACOS(d) (((d)->num_blocos + 1) / 2)

/* Devolve NULL se algum parâmetro for <= 0 ou faltar memória. */
Disco *disco_novo(int num_blocos, int tam_bloco, int tam_ponteiro);
void disco_destruir(Disco *d);

int disco_esta_livre(const Disco *d, int i);
/* Marca o bloco i como ocupado pelo arquivo `dono`. Devolve 0 se deu certo, -1 se
 * o bloco não existe, já está ocupado, ou o tipo/dono são inválidos. */
int disco_ocupar(Disco *d, int i, const char *dono, TipoBloco tipo);
/* Devolve 0 se deu certo, -1 se o bloco não existe ou já está livre. */
int disco_liberar(Disco *d, int i);
TipoBloco disco_tipo(const Disco *d, int i);

/* Bloco livre de menor número (regra 1 do enunciado), ou -1 se o disco está cheio. */
int disco_menor_livre(const Disco *d);
int disco_total_livres(const Disco *d);

/* Trechos livres contíguos, em ordem de endereço. Grava até `capacidade` buracos em
 * `saida` e devolve quantos buracos existem. Use DISCO_MAX_BURACOS(d) como capacidade. */
int disco_buracos(const Disco *d, Buraco *saida, int capacidade);

/* Uma única varredura: total de livres, número de buracos e tamanho do maior.
 * A contígua usa isto para separar falta de espaço (total < necessário) de
 * fragmentação externa (total suficiente, mas maior buraco pequeno).
 * Qualquer ponteiro de saída pode ser NULL. */
void disco_resumo_livres(const Disco *d, int *total, int *qtd_buracos, int *maior);

/* Escreve o mapa em `saida`: um caractere por bloco, primeira letra do nome em
 * maiúscula nos blocos de dados, minúscula nos indiretos e '.' nos livres.
 * `saida` precisa ter num_blocos + 1 bytes. */
void disco_mapa(const Disco *d, char *saida);

void disco_registrar_leitura(Disco *d, long qtd);

#endif
