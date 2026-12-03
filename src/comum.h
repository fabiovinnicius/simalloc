/* Tipos compartilhados pelos mecanismos de alocação (contígua, encadeada, FAT, i-nodes).
 *
 * Proposta de interface comum: cada mecanismo devolve um Resultado nos comandos
 * criar/remover/ler e preenche uma Estatisticas, assim o menu de comandos, a
 * carga automática e os experimentos tratam os quatro do mesmo jeito.
 *
 * As mensagens são só ASCII (sem acentos) para não quebrar no console do Windows.
 */
#ifndef COMUM_H
#define COMUM_H

#define TAM_NOME 64   /* nome do arquivo: até 63 caracteres + '\0' */
#define MAX_MSG 256

typedef enum {
    MOTIVO_NENHUM = 0,
    MOTIVO_FALTA_ESPACO,      /* menos blocos livres do que o necessário */
    MOTIVO_FRAG_EXTERNA,      /* livres suficientes, mas nenhum buraco comporta o arquivo */
    MOTIVO_NOME_EXISTENTE,
    MOTIVO_INEXISTENTE,
    MOTIVO_OFFSET_INVALIDO,
    MOTIVO_TAMANHO_INVALIDO,
    MOTIVO_NOME_INVALIDO,
    MOTIVO_MEMORIA
} Motivo;

typedef struct {
    int ok;                   /* 1 = comando executado, 0 = erro (o disco não foi alterado) */
    Motivo motivo;            /* MOTIVO_NENHUM quando ok */
    char mensagem[MAX_MSG];   /* texto pronto para imprimir */
    int bloco;                /* ler: bloco que contém o byte */
    int leituras;             /* ler: leituras de disco necessárias */
} Resultado;

typedef struct {
    double ocupacao;                  /* blocos ocupados (dados e indiretos) / total */
    int blocos_ocupados;
    int blocos_livres;
    long criacoes_ok;
    long falhas_falta_espaco;
    long falhas_frag_externa;
    int buracos;                      /* trechos livres contíguos */
    int maior_buraco;
    long frag_interna_bytes;          /* sobra no último bloco de dados de cada arquivo */
    long disco_localizar_bytes;       /* ponteiros da encadeada, blocos indiretos dos i-nodes */
    long memoria_localizar_bytes;     /* FAT inteira, i-nodes dos arquivos existentes */
    double espalhamento_medio;        /* trechos separados por arquivo */
    int espalhamento_max;
    long blocos_movidos;              /* compactação */
    long compactacoes;
    double leituras_por_acesso;       /* média de leituras por comando ler */
    double eficiencia;                /* bytes dos arquivos / bytes ocupados */
} Estatisticas;

#endif
