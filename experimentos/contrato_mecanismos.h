/* contrato_mecanismos.h - o que a ENCADEADA, a FAT e os I-NODES precisam
 * oferecer para entrar nos experimentos, sem mexer em carga/metricas/graficos.
 *
 * Cada mecanismo segue o mesmo padrao da contigua (src/contigua.h):
 *   - recebe um Disco ja criado (disco_novo) e NAO o destroi;
 *   - criar/remover/ler devolvem Resultado (src/comum.h), e uma criacao que
 *     falha NAO altera o disco (atomica);
 *   - blocos livres sempre pelo mapa de bits de disco.h (disco_menor_livre,
 *     disco_ocupar, disco_liberar).
 *
 * Basta o grupo criar src/encadeada.c, src/fat.c e src/inode.c com as funcoes
 * abaixo. Se os nomes forem outros, ajustar so aqui (ou escrever funcoes
 * finas). O Makefile detecta a existencia dos arquivos em src/ e passa a usar
 * a versao real no lugar da provisoria (provisorio/modelo_provisorio.c).
 *
 * As tags das structs (struct Encadeada, struct Fat, struct Inode) devem ser
 * estas; o typedef fica a criterio de cada um.
 */
#ifndef CONTRATO_MECANISMOS_H
#define CONTRATO_MECANISMOS_H

#include "comum.h"
#include "disco.h"

/* ---- Funcao extra exigida de TODOS (alem de nova/destruir/criar/remover/ler):
 *
 *   int X_blocos(const struct X *m, const char *nome, int *blocos, char *indireto, int cap);
 *
 * Preenche, EM ORDEM, os blocos do arquivo (dados e indiretos): blocos[k] e o
 * numero do bloco e indireto[k] vale 1 se for bloco indireto de i-node, 0 se
 * for de dados. Devolve quantos blocos o arquivo tem (0 se nao existe) e
 * grava no maximo `cap`. E o que permite montar o mapa de espalhamento,
 * ocupacao e fragmentacao interna sem o simulador conhecer a estrutura interna. */

/* ---- Lista encadeada: cada bloco guarda B - p bytes uteis; ler le k + 1 blocos ---- */
struct Encadeada;
struct Encadeada *encadeada_nova(Disco *d);
void encadeada_destruir(struct Encadeada *m);
Resultado encadeada_criar(struct Encadeada *m, const char *nome, long tamanho);
Resultado encadeada_remover(struct Encadeada *m, const char *nome);
Resultado encadeada_ler(struct Encadeada *m, const char *nome, long offset);
int encadeada_blocos(const struct Encadeada *m, const char *nome, int *blocos, char *indireto, int cap);

/* ---- FAT: tabela em memoria (fora dos blocos); ler = 1 leitura ---- */
struct Fat;
struct Fat *fat_nova(Disco *d);
void fat_destruir(struct Fat *m);
Resultado fat_criar(struct Fat *m, const char *nome, long tamanho);
Resultado fat_remover(struct Fat *m, const char *nome);
Resultado fat_ler(struct Fat *m, const char *nome, long offset);
int fat_blocos(const struct Fat *m, const char *nome, int *blocos, char *indireto, int cap);

/* ---- I-nodes: D diretos, 1 indireto simples, 1 indireto duplo; ler = 1, 2 ou 3 ---- */
struct Inode;
struct Inode *inode_novo(Disco *d, int diretos);
void inode_destruir(struct Inode *m);
Resultado inode_criar(struct Inode *m, const char *nome, long tamanho);
Resultado inode_remover(struct Inode *m, const char *nome);
Resultado inode_ler(struct Inode *m, const char *nome, long offset);
int inode_blocos(const struct Inode *m, const char *nome, int *blocos, char *indireto, int cap);

#endif
