/* Alocação por FAT - tabela de alocação de arquivos (slides 3 e 4 do projeto).
 *
 * Os ponteiros "próximo bloco" saem dos blocos e vão para uma tabela com uma
 * entrada por bloco do disco, mantida EM MEMÓRIA (regra 6 do enunciado: fora
 * dos blocos simulados). Por isso:
 *   - o bloco inteiro guarda dados: n = ceil(T / B);
 *   - a tabela custa N * p bytes de memória, haja arquivos ou não;
 *   - ler o byte `offset` percorre a cadeia na tabela (memória, sem custo de
 *     disco) e lê só o bloco de dados: sempre 1 leitura;
 *   - remover percorre a tabela, sem leituras de disco.
 * Os blocos vêm do mapa de bits, um a um, pelo menor número livre (regra 1).
 * A FAT nunca falha por fragmentação externa.
 */
#ifndef FAT_H
#define FAT_H

#include "comum.h"
#include "disco.h"

#define FAT_FIM (-1)            /* entrada do último bloco de um arquivo */
#define FAT_LIVRE (-2)          /* entrada de bloco livre */

typedef struct {
    char nome[TAM_NOME];
    long tamanho;               /* em bytes */
    int primeiro;               /* primeiro bloco: a cadeia segue em tabela[] */
    int n_blocos;
} ArquivoFat;

typedef struct Fat {
    Disco *disco;               /* não pertence à Fat: quem criou o disco o destrói */
    int *tabela;                /* N entradas: próximo bloco, FAT_FIM ou FAT_LIVRE */
    ArquivoFat *arquivos;
    int num_arquivos;
    int cap_arquivos;
    long acessos;
    long criacoes_ok;
    long falhas_falta_espaco;
    long remocoes;
    long leituras_remocao;      /* sempre 0: a cadeia está na memória */
} Fat;

/* Devolve NULL se o disco for NULL ou faltar memória. */
Fat *fat_nova(Disco *disco);
void fat_destruir(Fat *m);

/* Comandos do enunciado. Em caso de erro, ok = 0 e o disco não é alterado. */
Resultado fat_criar(Fat *m, const char *nome, long tamanho);
Resultado fat_remover(Fat *m, const char *nome);
Resultado fat_ler(Fat *m, const char *nome, long offset);
void fat_mapa(const Fat *m, char *saida);               /* num_blocos + 1 bytes */

/* Contrato dos experimentos: blocos na ordem da cadeia; indireto[k] = 0. */
int fat_blocos(const Fat *m, const char *nome, int *blocos, char *indireto, int cap);

const ArquivoFat *fat_buscar(const Fat *m, const char *nome);
int fat_num_arquivos(const Fat *m);
const ArquivoFat *fat_arquivo(const Fat *m, int indice);
long fat_memoria_bytes(const Fat *m);                   /* N * p */

long fat_fragmentacao_interna(const Fat *m);
void fat_estatisticas(const Fat *m, Estatisticas *e);

#endif
