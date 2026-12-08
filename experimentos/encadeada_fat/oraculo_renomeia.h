/* Renomeia os simbolos do modelo provisorio (../provisorio/modelo_provisorio.c)
 * para que ele possa ser ligado JUNTO com a encadeada e a FAT reais e servir de
 * ORACULO no teste diferencial (teste_oraculo.c). Uso:
 *   gcc -include oraculo_renomeia.h -DPROV_ENCADEADA -DPROV_FAT -c ../provisorio/modelo_provisorio.c
 * O modelo provisorio foi escrito por outra pessoa (Maykon), a partir das
 * mesmas regras: concordar com ele e uma evidencia independente de correcao. */
#ifndef ORACULO_RENOMEIA_H
#define ORACULO_RENOMEIA_H
#define Encadeada          OraculoEncadeada
#define encadeada_nova     oraculo_encadeada_nova
#define encadeada_destruir oraculo_encadeada_destruir
#define encadeada_criar    oraculo_encadeada_criar
#define encadeada_remover  oraculo_encadeada_remover
#define encadeada_ler      oraculo_encadeada_ler
#define encadeada_blocos   oraculo_encadeada_blocos
#define Fat                OraculoFat
#define fat_nova           oraculo_fat_nova
#define fat_destruir       oraculo_fat_destruir
#define fat_criar          oraculo_fat_criar
#define fat_remover        oraculo_fat_remover
#define fat_ler            oraculo_fat_ler
#define fat_blocos         oraculo_fat_blocos
#endif
