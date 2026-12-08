/* Alocação por lista encadeada (slides 3 e 4 do projeto).
 *
 * Cada bloco de dados guarda, nos seus últimos p bytes, o número do próximo
 * bloco do arquivo. Por isso:
 *   - cada bloco comporta só B - p bytes do arquivo: n = ceil(T / (B - p));
 *   - o diretório guarda apenas o primeiro bloco (e o tamanho);
 *   - ler o byte `offset` exige percorrer a cadeia: o bloco k = offset / (B - p)
 *     custa k + 1 leituras de disco;
 *   - remover exige ler a cadeia para descobrir os blocos: n - 1 leituras (o
 *     ponteiro do último bloco não precisa ser lido, pois n vem do tamanho).
 *     Essas leituras ficam em `leituras_remocao`, separadas das do comando ler.
 * Os blocos vêm sempre do mapa de bits, um a um, pelo menor número livre
 * (regra 1 do enunciado). A encadeada nunca falha por fragmentação externa.
 *
 * O vetor `prox` representa o conteúdo desses p bytes de cada bloco, ou seja,
 * dados que estão NO DISCO (e não em memória, como na FAT).
 */
#ifndef ENCADEADA_H
#define ENCADEADA_H

#include "comum.h"
#include "disco.h"

#define ENC_FIM (-1)            /* ponteiro do último bloco do arquivo */

typedef struct {
    char nome[TAM_NOME];
    long tamanho;               /* em bytes */
    int primeiro;               /* primeiro bloco da cadeia */
    int n_blocos;
} ArquivoEncadeado;

typedef struct Encadeada {
    Disco *disco;               /* não pertence à Encadeada: quem criou o disco o destrói */
    int *prox;                  /* prox[i]: ponteiro gravado no bloco i (ENC_FIM no último) */
    ArquivoEncadeado *arquivos;
    int num_arquivos;
    int cap_arquivos;
    long acessos;               /* comandos ler bem-sucedidos */
    long criacoes_ok;
    long falhas_falta_espaco;
    long remocoes;
    long leituras_remocao;      /* leituras de disco gastas percorrendo cadeias para remover */
} Encadeada;

/* Devolve NULL se o disco for NULL, se B <= p (não sobra espaço útil) ou faltar memória. */
Encadeada *encadeada_nova(Disco *disco);
void encadeada_destruir(Encadeada *m);

/* Comandos do enunciado. Em caso de erro, ok = 0 e o disco não é alterado. */
Resultado encadeada_criar(Encadeada *m, const char *nome, long tamanho);
Resultado encadeada_remover(Encadeada *m, const char *nome);
Resultado encadeada_ler(Encadeada *m, const char *nome, long offset);
void encadeada_mapa(const Encadeada *m, char *saida);   /* num_blocos + 1 bytes */

/* Contrato dos experimentos (experimentos/contrato_mecanismos.h): blocos do
 * arquivo na ordem da cadeia; indireto[k] = 0 sempre. Devolve quantos são. */
int encadeada_blocos(const Encadeada *m, const char *nome, int *blocos, char *indireto, int cap);

/* Consultas. encadeada_buscar devolve NULL se o arquivo não existe. */
const ArquivoEncadeado *encadeada_buscar(const Encadeada *m, const char *nome);
int encadeada_num_arquivos(const Encadeada *m);
const ArquivoEncadeado *encadeada_arquivo(const Encadeada *m, int indice);
int encadeada_util_por_bloco(const Encadeada *m);       /* B - p */

long encadeada_fragmentacao_interna(const Encadeada *m);
void encadeada_estatisticas(const Encadeada *m, Estatisticas *e);

#endif
