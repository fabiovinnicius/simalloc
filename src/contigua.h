/* Alocação contígua (slides 4 e 5 do projeto).
 *
 * Cada arquivo ocupa blocos vizinhos. A criação pode falhar por dois motivos:
 *   - falta de espaço: há menos blocos livres do que o arquivo precisa;
 *   - fragmentação externa: há blocos livres suficientes, mas nenhum buraco
 *     comporta o arquivo sozinho.
 * A política (first, best ou worst fit) escolhe o buraco. A compactação, quando
 * ligada, só acontece quando a criação falharia por fragmentação externa.
 */
#ifndef CONTIGUA_H
#define CONTIGUA_H

#include "comum.h"
#include "disco.h"

typedef enum {
    POLITICA_FIRST = 0,
    POLITICA_BEST,
    POLITICA_WORST
} Politica;

typedef struct {
    char nome[TAM_NOME];
    long tamanho;       /* em bytes */
    int inicio;         /* primeiro bloco */
    int n_blocos;       /* ocupa os blocos inicio .. inicio + n_blocos - 1 */
} Arquivo;

typedef struct {
    Disco *disco;       /* não pertence à Contigua: quem criou o disco o destrói */
    Politica politica;
    int compactacao;    /* 1 = ligada, 0 = desligada */
    Arquivo *arquivos;
    int num_arquivos;
    int cap_arquivos;
    Buraco *buracos;    /* área de trabalho, DISCO_MAX_BURACOS posições */
    long acessos;       /* comandos ler bem-sucedidos */
    long criacoes_ok;
    long falhas_falta_espaco;
    long falhas_frag_externa;
    long blocos_movidos;
    long compactacoes;
} Contigua;

/* Devolve NULL se o disco for NULL ou faltar memória. */
Contigua *contigua_nova(Disco *disco, Politica politica, int compactacao);
void contigua_destruir(Contigua *c);

/* Comandos do enunciado. Em caso de erro, ok = 0 e o disco não é alterado. */
Resultado contigua_criar(Contigua *c, const char *nome, long tamanho);
Resultado contigua_remover(Contigua *c, const char *nome);
Resultado contigua_ler(Contigua *c, const char *nome, long offset);
/* `saida` precisa ter num_blocos + 1 bytes. */
void contigua_mapa(const Contigua *c, char *saida);

/* Move os arquivos para o início, sem buracos e na mesma ordem. Devolve os blocos
 * movidos. Normalmente é chamada por contigua_criar; fica pública para os testes. */
long contigua_compactar(Contigua *c);

/* Consultas. contigua_buscar devolve NULL se o arquivo não existe. */
const Arquivo *contigua_buscar(const Contigua *c, const char *nome);
int contigua_num_arquivos(const Contigua *c);
const Arquivo *contigua_arquivo(const Contigua *c, int indice);

long contigua_fragmentacao_interna(const Contigua *c);
void contigua_estatisticas(const Contigua *c, Estatisticas *e);

#endif
