/* teste_oraculo.c - teste DIFERENCIAL: encadeada e FAT reais (src/) x modelo
 * provisorio da equipe (provisorio/modelo_provisorio.c), usado como oraculo.
 *
 * Os dois recebem a mesma sequencia aleatoria de comandos (criar, remover, ler,
 * inclusive comandos invalidos) e, depois de CADA comando, compara-se:
 *   - ok e motivo do Resultado;
 *   - leituras do comando ler;
 *   - a lista de blocos de todos os arquivos existentes (ordem incluida);
 *   - o mapa do disco.
 * Configuracoes: B em {64, 512, 4096}, p em {2, 4, 8}, 20 sementes cada,
 * 400 comandos por semente. Qualquer diferenca e impressa e o teste falha. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "oraculo_renomeia.h"
#include "contrato_mecanismos.h"   /* com os nomes trocados: declara oraculo_* */
#undef Encadeada
#undef encadeada_nova
#undef encadeada_destruir
#undef encadeada_criar
#undef encadeada_remover
#undef encadeada_ler
#undef encadeada_blocos
#undef Fat
#undef fat_nova
#undef fat_destruir
#undef fat_criar
#undef fat_remover
#undef fat_ler
#undef fat_blocos
#include "encadeada.h"
#include "fat.h"

#define NBLOCOS 128

static int total = 0, falhas = 0;
static unsigned long long semente_rand;

static unsigned long long proximo_rand(void) {             /* splitmix64 */
    unsigned long long z = (semente_rand += 0x9E3779B97F4A7C15ULL);

    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
}

typedef struct {
    int fat;                         /* 0 = encadeada, 1 = fat */
    Disco *dr, *do_;                 /* disco do real e do oraculo */
    void *real, *orac;
} Par;

static Resultado r_criar(Par *p, const char *n, long t) {
    return p->fat ? fat_criar(p->real, n, t) : encadeada_criar(p->real, n, t);
}
static Resultado o_criar(Par *p, const char *n, long t) {
    return p->fat ? oraculo_fat_criar(p->orac, n, t) : oraculo_encadeada_criar(p->orac, n, t);
}
static Resultado r_remover(Par *p, const char *n) {
    return p->fat ? fat_remover(p->real, n) : encadeada_remover(p->real, n);
}
static Resultado o_remover(Par *p, const char *n) {
    return p->fat ? oraculo_fat_remover(p->orac, n) : oraculo_encadeada_remover(p->orac, n);
}
static Resultado r_ler(Par *p, const char *n, long o) {
    return p->fat ? fat_ler(p->real, n, o) : encadeada_ler(p->real, n, o);
}
static Resultado o_ler(Par *p, const char *n, long o) {
    return p->fat ? oraculo_fat_ler(p->orac, n, o) : oraculo_encadeada_ler(p->orac, n, o);
}
static int r_blocos(Par *p, const char *n, int *b, char *i, int c) {
    return p->fat ? fat_blocos(p->real, n, b, i, c) : encadeada_blocos(p->real, n, b, i, c);
}
static int o_blocos(Par *p, const char *n, int *b, char *i, int c) {
    return p->fat ? oraculo_fat_blocos(p->orac, n, b, i, c) : oraculo_encadeada_blocos(p->orac, n, b, i, c);
}

static int iguais(Resultado a, Resultado b, int compara_leituras) {
    return a.ok == b.ok && a.motivo == b.motivo && (!compara_leituras || !a.ok || a.leituras == b.leituras);
}

/* compara blocos de todos os nomes ja usados e o mapa */
static int estado_igual(Par *p, char nomes[][8], int usados) {
    static int b1[NBLOCOS], b2[NBLOCOS];
    static char i1[NBLOCOS], i2[NBLOCOS], m1[NBLOCOS + 1], m2[NBLOCOS + 1];
    int k, q1, q2;

    for (k = 0; k < usados; k++) {
        q1 = r_blocos(p, nomes[k], b1, i1, NBLOCOS);
        q2 = o_blocos(p, nomes[k], b2, i2, NBLOCOS);
        if (q1 != q2 || memcmp(b1, b2, sizeof(int) * (size_t)q1) || memcmp(i1, i2, (size_t)q1))
            return 0;
    }
    disco_mapa(p->dr, m1);
    disco_mapa(p->do_, m2);
    return strcmp(m1, m2) == 0;
}

static void rodada(int fat, int tam_bloco, int tam_ponteiro, int semente) {
    static char nomes[400][8];
    Par p;
    int passo, usados = 0, ok_rodada = 1;

    p.fat = fat;
    p.dr = disco_novo(NBLOCOS, tam_bloco, tam_ponteiro);
    p.do_ = disco_novo(NBLOCOS, tam_bloco, tam_ponteiro);
    p.real = fat ? (void *)fat_nova(p.dr) : (void *)encadeada_nova(p.dr);
    p.orac = fat ? (void *)oraculo_fat_nova(p.do_) : (void *)oraculo_encadeada_nova(p.do_);
    if (!p.real || !p.orac) { printf("sem memoria\n"); exit(2); }
    semente_rand = (unsigned long long)semente * 7919u + (unsigned long long)tam_bloco + (unsigned long long)fat;

    for (passo = 0; passo < 400 && ok_rodada; passo++) {
        unsigned long long op = proximo_rand() % 100;
        Resultado a, b;

        if (op < 50) {                                      /* criar (as vezes nome repetido ou tamanho invalido) */
            long t = (long)(proximo_rand() % (unsigned long long)(tam_bloco * 20)) - (long)(tam_bloco / 8);
            const char *nome;

            if (proximo_rand() % 10 == 0 && usados > 0) nome = nomes[proximo_rand() % (unsigned long long)usados];
            else { sprintf(nomes[usados], "f%d", usados); nome = nomes[usados++]; }
            a = r_criar(&p, nome, t);
            b = o_criar(&p, nome, t);
            if (!iguais(a, b, 0)) { printf("  criar %s %ld: real ok=%d motivo=%d, oraculo ok=%d motivo=%d\n", nome, t, a.ok, a.motivo, b.ok, b.motivo); ok_rodada = 0; }
        } else if (op < 75) {                               /* remover (as vezes inexistente) */
            const char *nome = usados ? nomes[proximo_rand() % (unsigned long long)usados] : "nada";

            a = r_remover(&p, nome);
            b = o_remover(&p, nome);
            if (!iguais(a, b, 0)) { printf("  remover %s: real ok=%d, oraculo ok=%d\n", nome, a.ok, b.ok); ok_rodada = 0; }
        } else {                                            /* ler (as vezes fora do arquivo) */
            const char *nome = usados ? nomes[proximo_rand() % (unsigned long long)usados] : "nada";
            long off = (long)(proximo_rand() % (unsigned long long)(tam_bloco * 22)) - 2;

            a = r_ler(&p, nome, off);
            b = o_ler(&p, nome, off);
            if (!iguais(a, b, 1)) { printf("  ler %s %ld: real ok=%d leit=%d, oraculo ok=%d leit=%d\n", nome, off, a.ok, a.leituras, b.ok, b.leituras); ok_rodada = 0; }
        }
        if (ok_rodada && !estado_igual(&p, nomes, usados)) { printf("  estado diferente apos o passo %d\n", passo); ok_rodada = 0; }
        total++;
    }
    if (!ok_rodada) {
        falhas++;
        printf("FALHOU %s B=%d p=%d semente=%d\n", fat ? "fat" : "encadeada", tam_bloco, tam_ponteiro, semente);
    }
    if (fat) { fat_destruir(p.real); oraculo_fat_destruir(p.orac); }
    else { encadeada_destruir(p.real); oraculo_encadeada_destruir(p.orac); }
    disco_destruir(p.dr);
    disco_destruir(p.do_);
}

int main(void) {
    const int B[] = {64, 512, 4096}, P[] = {2, 4, 8};
    int m, i, j, s;

    for (m = 0; m < 2; m++)
        for (i = 0; i < 3; i++)
            for (j = 0; j < 3; j++)
                for (s = 1; s <= 20; s++)
                    rodada(m, B[i], P[j], s);
    printf("teste diferencial (real x oraculo): %d comandos comparados, %d rodadas com divergencia\n", total, falhas);
    return falhas != 0;
}
