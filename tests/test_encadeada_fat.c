/* Testes da alocação por lista encadeada e por FAT.
 *
 * Compilar e executar na raiz do repositório (Linux ou MinGW):
 *   gcc -std=c99 -Wall -Wextra -pedantic -o tests/test_encadeada_fat tests/test_encadeada_fat.c src/disco.c src/encadeada.c src/fat.c
 *   ./tests/test_encadeada_fat
 * No PowerShell: troque / por \ e use test_encadeada_fat.exe.
 *
 * O que é verificado:
 *   1. caso de exemplo (16 blocos, B = 512, p = 4) com mapa, blocos e leituras
 *      calculados à mão a partir das regras do enunciado;
 *   2. tamanho em blocos: ceil(T / (B - p)) na encadeada e ceil(T / B) na FAT,
 *      inclusive nas fronteiras exatas;
 *   3. ler: bloco e leituras em todas as fronteiras de bloco;
 *   4. erros e atomicidade (falha não altera o disco nem os contadores errados);
 *   5. reaproveitamento dos blocos liberados pela regra do menor número;
 *   6. métricas de X_estatisticas;
 *   7. estresse: 2 mecanismos x 3 tamanhos de bloco x 10 sementes x 300 operações,
 *      conferindo invariantes depois de CADA operação.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../src/disco.h"
#include "../src/encadeada.h"
#include "../src/fat.h"

static int total = 0, falhas = 0;

#define CHECK(cond)                                                          \
    do {                                                                     \
        total++;                                                             \
        if (!(cond)) {                                                       \
            falhas++;                                                        \
            printf("FALHOU %s:%d: %s\n", __FILE__, __LINE__, #cond);         \
        }                                                                    \
    } while (0)

#define CHECK_MAPA(d, esperado)                                              \
    do {                                                                     \
        char m_[256];                                                        \
        disco_mapa((d), m_);                                                 \
        total++;                                                             \
        if (strcmp(m_, (esperado)) != 0) {                                   \
            falhas++;                                                        \
            printf("FALHOU %s:%d: mapa \"%s\", esperado \"%s\"\n", __FILE__, __LINE__, m_, (esperado)); \
        }                                                                    \
    } while (0)

/* ------------------------------------------------------------------ fábrica */
static Encadeada *nova_enc(int blocos, int tam_bloco, int tam_ponteiro) {
    Disco *d = disco_novo(blocos, tam_bloco, tam_ponteiro);
    Encadeada *m = encadeada_nova(d);

    if (d == NULL || m == NULL) {
        printf("sem memoria nos testes\n");
        exit(2);
    }
    return m;
}

static Fat *nova_fat(int blocos, int tam_bloco, int tam_ponteiro) {
    Disco *d = disco_novo(blocos, tam_bloco, tam_ponteiro);
    Fat *m = fat_nova(d);

    if (d == NULL || m == NULL) {
        printf("sem memoria nos testes\n");
        exit(2);
    }
    return m;
}

static void liberar_enc(Encadeada *m) {
    Disco *d = m->disco;

    encadeada_destruir(m);
    disco_destruir(d);
}

static void liberar_fat(Fat *m) {
    Disco *d = m->disco;

    fat_destruir(m);
    disco_destruir(d);
}

/* cadeia do arquivo igual a `esperado` (lista terminada em -1) */
static int cadeia_enc(const Encadeada *m, const char *nome, const int *esperado) {
    int blk[64], k, n;
    char ind[64];

    n = encadeada_blocos(m, nome, blk, ind, 64);
    for (k = 0; k < n; k++)
        if (esperado[k] != blk[k] || ind[k] != 0)
            return 0;
    return esperado[n] == -1;
}

static int cadeia_fat(const Fat *m, const char *nome, const int *esperado) {
    int blk[64], k, n;
    char ind[64];

    n = fat_blocos(m, nome, blk, ind, 64);
    for (k = 0; k < n; k++)
        if (esperado[k] != blk[k] || ind[k] != 0)
            return 0;
    return esperado[n] == -1;
}

/* ------------------------------------------------------------------ 1. caso de exemplo */
static void caso_exemplo_encadeada(void) {
    Encadeada *m = nova_enc(16, 512, 4);                    /* 508 bytes uteis por bloco */
    Resultado rD, rE, rL;
    const int cA[] = {0, 1, 2, -1}, cD[] = {3, 4, 5, 6, 7, 10, -1}, cE[] = {11, 12, 13, 14, 15, -1};

    CHECK(encadeada_criar(m, "A", 1500).ok);                /* ceil(1500/508) = 3: 0-2 */
    CHECK(encadeada_criar(m, "B", 2048).ok);                /* ceil(2048/508) = 5: 3-7 (FAT usaria 4) */
    CHECK(encadeada_criar(m, "C", 1000).ok);                /* 2: 8-9 */
    CHECK_MAPA(m->disco, "AAABBBBBCC......");
    CHECK(encadeada_remover(m, "B").ok);
    rD = encadeada_criar(m, "D", 3000);                     /* 6: reaproveita 3-7 e pega 10 */
    CHECK(rD.ok && cadeia_enc(m, "D", cD));
    CHECK(strstr(rD.mensagem, "blocos 3-7,10 (6 blocos)") != NULL);
    rE = encadeada_criar(m, "E", 2500);                     /* 5 blocos, ha exatamente 5 livres */
    CHECK(rE.ok && cadeia_enc(m, "E", cE));
    CHECK(cadeia_enc(m, "A", cA));
    CHECK_MAPA(m->disco, "AAADDDDDCCDEEEEE");

    rL = encadeada_ler(m, "D", 2600);                       /* k = 2600/508 = 5 -> 6o bloco = 10 */
    CHECK(rL.ok && rL.bloco == 10 && rL.leituras == 6);
    CHECK(strstr(rL.mensagem, "bloco 10, 6 leituras") != NULL);
    CHECK(m->leituras_remocao == 4);                        /* remover B (5 blocos) leu 4 ponteiros */

    CHECK(!encadeada_criar(m, "F", 1).ok);                  /* disco cheio */
    liberar_enc(m);
}

static void caso_exemplo_fat(void) {
    Fat *m = nova_fat(16, 512, 4);
    Resultado rD, rE, rL;
    const int cD[] = {3, 4, 5, 6, 9, 10, -1}, cE[] = {11, 12, 13, 14, 15, -1};

    CHECK(fat_criar(m, "A", 1500).ok);                      /* 3: 0-2 */
    CHECK(fat_criar(m, "B", 2048).ok);                      /* 4: 3-6 */
    CHECK(fat_criar(m, "C", 1000).ok);                      /* 2: 7-8 */
    CHECK_MAPA(m->disco, "AAABBBBCC.......");
    CHECK(fat_remover(m, "B").ok);
    rD = fat_criar(m, "D", 3000);                           /* 6: 3-6 e 9-10 */
    CHECK(rD.ok && cadeia_fat(m, "D", cD));
    CHECK(strstr(rD.mensagem, "blocos 3-6,9-10 (6 blocos)") != NULL);
    rE = fat_criar(m, "E", 2500);                           /* 5: 11-15 */
    CHECK(rE.ok && cadeia_fat(m, "E", cE));
    CHECK_MAPA(m->disco, "AAADDDDCCDDEEEEE");

    rL = fat_ler(m, "D", 2600);                             /* k = 2600/512 = 5 -> bloco 10 */
    CHECK(rL.ok && rL.bloco == 10 && rL.leituras == 1);
    CHECK(m->leituras_remocao == 0);
    CHECK(fat_memoria_bytes(m) == 16 * 4);

    /* a tabela representa exatamente as cadeias */
    CHECK(m->tabela[3] == 4 && m->tabela[6] == 9 && m->tabela[10] == FAT_FIM);
    CHECK(m->tabela[2] == FAT_FIM && m->tabela[8] == FAT_FIM);
    liberar_fat(m);
}

/* ------------------------------------------------------------------ 2. tamanho em blocos */
static void test_tamanho_em_blocos(void) {
    /* {tamanho, blocos encadeada (util 508), blocos FAT (512)} */
    const long caso[][3] = {{1, 1, 1},     {508, 1, 1},   {509, 2, 1},   {512, 2, 1},
                            {513, 2, 2},   {1016, 2, 2},  {1017, 3, 2},  {1024, 3, 2},
                            {5080, 10, 10}, {5081, 11, 10}, {5120, 11, 10}, {5121, 11, 11}};
    int k;

    for (k = 0; k < (int)(sizeof caso / sizeof caso[0]); k++) {
        Encadeada *e = nova_enc(64, 512, 4);
        Fat *f = nova_fat(64, 512, 4);

        CHECK(encadeada_criar(e, "X", caso[k][0]).ok && encadeada_buscar(e, "X")->n_blocos == caso[k][1]);
        CHECK(fat_criar(f, "X", caso[k][0]).ok && fat_buscar(f, "X")->n_blocos == caso[k][2]);
        CHECK(e->disco->ocupados == caso[k][1] && f->disco->ocupados == caso[k][2]);
        liberar_enc(e);
        liberar_fat(f);
    }

    {   /* ponteiro maior: B = 64, p = 8 -> 56 uteis */
        Encadeada *e = nova_enc(8, 64, 8);

        CHECK(encadeada_criar(e, "X", 112).ok && encadeada_buscar(e, "X")->n_blocos == 2);
        CHECK(encadeada_criar(e, "Y", 113).ok && encadeada_buscar(e, "Y")->n_blocos == 3);
        liberar_enc(e);
    }
    {   /* B <= p: encadeada impossivel */
        Disco *d = disco_novo(8, 4, 4);

        CHECK(encadeada_nova(d) == NULL);
        CHECK(encadeada_nova(NULL) == NULL && fat_nova(NULL) == NULL);
        disco_destruir(d);
    }
}

/* ------------------------------------------------------------------ 3. leitura nas fronteiras */
static void test_leitura(void) {
    Encadeada *e = nova_enc(32, 512, 4);
    Fat *f = nova_fat(32, 512, 4);
    long off;
    int blkE[32], blkF[32], nE, nF;
    char ind[32];

    /* fragmenta para as cadeias nao serem contiguas */
    encadeada_criar(e, "P", 1000); encadeada_criar(e, "Q", 500); encadeada_criar(e, "R", 1000);
    fat_criar(f, "P", 1000); fat_criar(f, "Q", 500); fat_criar(f, "R", 1000);
    encadeada_remover(e, "Q"); fat_remover(f, "Q");
    encadeada_criar(e, "X", 5000);                          /* 10 blocos */
    fat_criar(f, "X", 5000);                                /* 10 blocos */
    nE = encadeada_blocos(e, "X", blkE, ind, 32);
    nF = fat_blocos(f, "X", blkF, ind, 32);
    CHECK(nE == 10 && nF == 10);
    CHECK(blkE[0] == 2 && blkE[1] == 5);                    /* reaproveitou o buraco de Q */
    CHECK(blkF[0] == 2 && blkF[1] == 5);

    for (off = 0; off < 5000; off++) {                      /* todos os bytes do arquivo */
        Resultado re = encadeada_ler(e, "X", off), rf = fat_ler(f, "X", off);
        long ke = off / 508, kf = off / 512;

        if (!(re.ok && re.bloco == blkE[ke] && re.leituras == ke + 1)) { CHECK(0); break; }
        if (!(rf.ok && rf.bloco == blkF[kf] && rf.leituras == 1)) { CHECK(0); break; }
    }
    CHECK(off == 5000);
    CHECK(encadeada_ler(e, "X", 507).leituras == 1 && encadeada_ler(e, "X", 508).leituras == 2);
    CHECK(fat_ler(f, "X", 511).bloco == blkF[0] && fat_ler(f, "X", 512).bloco == blkF[1]);
    CHECK(encadeada_ler(e, "X", 4999).leituras == 10);      /* ultimo byte: k = 9 */

    {   /* leituras acumuladas no disco e media por acesso */
        Estatisticas s;

        encadeada_estatisticas(e, &s);
        CHECK(e->acessos == 5000 + 3);                  /* laco + 3 leituras avulsas */
        CHECK(s.leituras_por_acesso > 5.0);
        fat_estatisticas(f, &s);
        CHECK(s.leituras_por_acesso > 0.999 && s.leituras_por_acesso < 1.001);
    }
    liberar_enc(e);
    liberar_fat(f);
}

/* ------------------------------------------------------------------ 4. erros e atomicidade */
static void test_erros(void) {
    Encadeada *e = nova_enc(16, 512, 4);
    Fat *f = nova_fat(16, 512, 4);
    char antes[32], depois[32], nome_longo[TAM_NOME + 8];
    long leit;
    Resultado r;

    encadeada_criar(e, "A", 1500);
    fat_criar(f, "A", 1500);
    memset(nome_longo, 'x', sizeof nome_longo - 1);
    nome_longo[sizeof nome_longo - 1] = '\0';

    disco_mapa(e->disco, antes);
    CHECK(encadeada_criar(e, "A", 10).motivo == MOTIVO_NOME_EXISTENTE);
    CHECK(encadeada_criar(e, "", 10).motivo == MOTIVO_NOME_INVALIDO);
    CHECK(encadeada_criar(e, NULL, 10).motivo == MOTIVO_NOME_INVALIDO);
    CHECK(encadeada_criar(e, nome_longo, 10).motivo == MOTIVO_NOME_INVALIDO);
    CHECK(encadeada_criar(e, "Z", 0).motivo == MOTIVO_TAMANHO_INVALIDO);
    CHECK(encadeada_criar(e, "Z", -3).motivo == MOTIVO_TAMANHO_INVALIDO);
    r = encadeada_criar(e, "Z", 13L * 508 + 1);             /* precisa 14, ha 13 */
    CHECK(!r.ok && r.motivo == MOTIVO_FALTA_ESPACO && strstr(r.mensagem, "13 livres") != NULL);
    disco_mapa(e->disco, depois);
    CHECK(strcmp(antes, depois) == 0 && encadeada_num_arquivos(e) == 1 && e->falhas_falta_espaco == 1);
    CHECK(encadeada_criar(e, "Z", 13L * 508).ok);           /* exatamente o que cabe */
    CHECK(disco_total_livres(e->disco) == 0);

    disco_mapa(f->disco, antes);
    CHECK(fat_criar(f, "A", 10).motivo == MOTIVO_NOME_EXISTENTE);
    CHECK(fat_criar(f, "", 10).motivo == MOTIVO_NOME_INVALIDO);
    CHECK(fat_criar(f, nome_longo, 10).motivo == MOTIVO_NOME_INVALIDO);
    CHECK(fat_criar(f, "Z", 0).motivo == MOTIVO_TAMANHO_INVALIDO);
    r = fat_criar(f, "Z", 13L * 512 + 1);
    CHECK(!r.ok && r.motivo == MOTIVO_FALTA_ESPACO);
    disco_mapa(f->disco, depois);
    CHECK(strcmp(antes, depois) == 0 && fat_num_arquivos(f) == 1 && f->falhas_falta_espaco == 1);
    CHECK(fat_criar(f, "Z", 13L * 512).ok);

    CHECK(encadeada_remover(e, "W").motivo == MOTIVO_INEXISTENTE);
    CHECK(encadeada_remover(e, NULL).motivo == MOTIVO_INEXISTENTE);
    CHECK(fat_remover(f, "W").motivo == MOTIVO_INEXISTENTE);
    CHECK(encadeada_ler(e, "W", 0).motivo == MOTIVO_INEXISTENTE);
    CHECK(fat_ler(f, "W", 0).motivo == MOTIVO_INEXISTENTE);

    leit = e->disco->leituras;                              /* erro de offset nao conta leitura */
    CHECK(encadeada_ler(e, "A", 1500).motivo == MOTIVO_OFFSET_INVALIDO);
    CHECK(encadeada_ler(e, "A", -1).motivo == MOTIVO_OFFSET_INVALIDO);
    CHECK(e->disco->leituras == leit && e->acessos == 0);
    leit = f->disco->leituras;
    CHECK(fat_ler(f, "A", 1500).motivo == MOTIVO_OFFSET_INVALIDO);
    CHECK(f->disco->leituras == leit && f->acessos == 0);

    r = encadeada_remover(e, "A");
    CHECK(r.ok && strstr(r.mensagem, "0-2") != NULL);
    CHECK(fat_remover(f, "A").ok);
    CHECK(f->tabela[0] == FAT_LIVRE && f->tabela[2] == FAT_LIVRE);
    CHECK(encadeada_buscar(e, "A") == NULL && fat_buscar(f, "A") == NULL);
    liberar_enc(e);
    liberar_fat(f);
}

/* ------------------------------------------------------------------ 5. menor bloco livre */
static void test_menor_livre(void) {
    Encadeada *e = nova_enc(12, 100, 4);                    /* 96 uteis */
    Fat *f = nova_fat(12, 100, 4);
    const int cX[] = {1, 3, 5, 6, 7, -1};
    Resultado r;

    /* um arquivo de 1 bloco em cada posicao: A0 .. A11? so 6, intercalando */
    encadeada_criar(e, "a", 50); encadeada_criar(e, "b", 50); encadeada_criar(e, "c", 50);
    encadeada_criar(e, "d", 50); encadeada_criar(e, "g", 50);
    fat_criar(f, "a", 50); fat_criar(f, "b", 50); fat_criar(f, "c", 50);
    fat_criar(f, "d", 50); fat_criar(f, "g", 50);
    encadeada_remover(e, "b"); encadeada_remover(e, "d");   /* livres: 1, 3, 5.. */
    fat_remover(f, "b"); fat_remover(f, "d");
    r = encadeada_criar(e, "X", 5 * 96);                    /* 5 blocos: 1, 3, 5, 6, 7 */
    CHECK(r.ok && cadeia_enc(e, "X", cX) && strstr(r.mensagem, "1,3,5-7") != NULL);
    r = fat_criar(f, "X", 5 * 100);
    CHECK(r.ok && cadeia_fat(f, "X", cX) && strstr(r.mensagem, "1,3,5-7") != NULL);
    {
        Estatisticas s;

        encadeada_estatisticas(e, &s);
        CHECK(s.espalhamento_max == 3);                     /* trechos {1}, {3}, {5,6,7} */
        fat_estatisticas(f, &s);
        CHECK(s.espalhamento_max == 3);
    }
    liberar_enc(e);
    liberar_fat(f);

    {   /* mensagem longa: cadeia de 60 trechos e cortada com ",..." sem estourar */
        Encadeada *g = nova_enc(240, 100, 4);
        char nome[16];
        int k;

        for (k = 0; k < 120; k++) {
            sprintf(nome, "f%d", k);
            encadeada_criar(g, nome, 50);
        }
        for (k = 0; k < 120; k += 2) {
            sprintf(nome, "f%d", k);
            encadeada_remover(g, nome);
        }
        r = encadeada_criar(g, "L", 60L * 96);
        CHECK(r.ok && strstr(r.mensagem, ",...") != NULL && strlen(r.mensagem) < MAX_MSG);
        liberar_enc(g);
    }
}

/* ------------------------------------------------------------------ 6. métricas */
static void test_metricas(void) {
    Encadeada *e = nova_enc(16, 512, 4);
    Fat *f = nova_fat(16, 512, 4);
    Estatisticas s;

    encadeada_criar(e, "A", 1500);                          /* 3 blocos: 3*508 - 1500 = 24 */
    encadeada_criar(e, "B", 2032);                          /* 4 blocos: 0 */
    encadeada_estatisticas(e, &s);
    CHECK(s.blocos_ocupados == 7 && s.blocos_livres == 9);
    CHECK(s.frag_interna_bytes == 24);
    CHECK(s.disco_localizar_bytes == 7 * 4 && s.memoria_localizar_bytes == 0);
    CHECK(s.buracos == 1 && s.maior_buraco == 9);
    CHECK(s.espalhamento_medio > 0.999 && s.espalhamento_medio < 1.001 && s.espalhamento_max == 1);
    CHECK(s.eficiencia > 3532.0 / 3584 - 1e-9 && s.eficiencia < 3532.0 / 3584 + 1e-9);
    CHECK(s.falhas_frag_externa == 0 && s.blocos_movidos == 0);

    fat_criar(f, "A", 1500);                                /* 3 blocos: 36 */
    fat_criar(f, "B", 2048);                                /* 4 blocos: 0 */
    fat_estatisticas(f, &s);
    CHECK(s.frag_interna_bytes == 36);
    CHECK(s.disco_localizar_bytes == 0 && s.memoria_localizar_bytes == 16 * 4);
    CHECK(s.eficiencia > 3548.0 / 3584 - 1e-9 && s.eficiencia < 3548.0 / 3584 + 1e-9);
    fat_remover(f, "A");
    fat_remover(f, "B");
    fat_estatisticas(f, &s);
    CHECK(s.memoria_localizar_bytes == 16 * 4);             /* a FAT custa N*p mesmo vazia */
    liberar_enc(e);
    liberar_fat(f);
}

/* ------------------------------------------------------------------ 7. estresse com invariantes */
static unsigned long long semente_rand;

static unsigned long long proximo_rand(void) {             /* splitmix64 */
    unsigned long long z = (semente_rand += 0x9E3779B97F4A7C15ULL);

    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
}

/* Invariantes comuns, a partir das cadeias (prox/tabela) e do mapa de bits:
 *  - cada cadeia tem n_blocos blocos, todos ocupados, de dados, com a inicial do dono;
 *  - nenhum bloco em dois arquivos; ocupados no disco = soma dos n_blocos;
 *  - cadeias crescentes (consequencia da regra do menor bloco livre);
 *  - n_blocos = ceil(tamanho / util);
 *  - FAT: entradas livres = FAT_LIVRE exatamente nos blocos livres. */
static void invariantes(const Disco *d, int util, int num, const char *const *nomes, const long *tams,
                        const int *ns, const int *primeiros, const int *prox, int fim, const int *tabela_fat) {
    char *usado = calloc((size_t)d->num_blocos, 1), *mapa = malloc((size_t)d->num_blocos + 1);
    int k, b, cont, anterior, soma = 0, ok = 1;

    disco_mapa(d, mapa);
    for (k = 0; k < num; k++) {
        cont = 0;
        anterior = -1;
        for (b = primeiros[k]; b != fim && cont <= d->num_blocos; b = prox[b], cont++) {
            if (b < 0 || b >= d->num_blocos || usado[b] || disco_esta_livre(d, b) || b <= anterior ||
                disco_tipo(d, b) != BLOCO_DADOS || mapa[b] != nomes[k][0] - 'a' + 'A')
                ok = 0;
            else
                usado[b] = 1;
            anterior = b;
        }
        if (cont != ns[k] || ns[k] != (int)((tams[k] + util - 1) / util))
            ok = 0;
        soma += ns[k];
    }
    if (d->ocupados != soma)
        ok = 0;
    if (tabela_fat != NULL)
        for (b = 0; b < d->num_blocos; b++)
            if ((tabela_fat[b] == FAT_LIVRE) != disco_esta_livre(d, b))
                ok = 0;
    CHECK(ok);
    free(usado);
    free(mapa);
}

static void estresse(int tam_bloco) {
    int semente, passo, k;
    const char *nomes[400];
    long tams[400];
    int ns[400], prim[400];

    for (semente = 1; semente <= 10; semente++) {
        Encadeada *e = nova_enc(256, tam_bloco, 4);
        Fat *f = nova_fat(256, tam_bloco, 4);
        long leit_rem_esperadas = 0;

        semente_rand = (unsigned long long)semente;
        for (passo = 0; passo < 300; passo++) {
            static char buf[300][16];
            long tam = 1 + (long)(proximo_rand() % (unsigned long long)(tam_bloco * 24));
            int n = encadeada_num_arquivos(e), livres_antes = disco_total_livres(e->disco);
            int primeiro_livre = disco_menor_livre(e->disco), ok_e, ok_f;
            long blocos_e = (tam + tam_bloco - 4 - 1) / (tam_bloco - 4);

            sprintf(buf[passo], "f%d", passo);              /* 'f' minusculo -> 'F' no mapa */
            ok_e = encadeada_criar(e, buf[passo], tam).ok;
            ok_f = fat_criar(f, buf[passo], tam).ok;
            CHECK(ok_e == (blocos_e <= livres_antes));      /* so falha por falta de espaco */
            if (ok_e)
                CHECK(encadeada_buscar(e, buf[passo])->primeiro == primeiro_livre);
            (void)ok_f;
            if (proximo_rand() % 10 < 4 && n > 0) {         /* remove um arquivo qualquer */
                const ArquivoEncadeado *a = encadeada_arquivo(e, (int)(proximo_rand() % (unsigned long long)n));
                char alvo[TAM_NOME];

                strcpy(alvo, a->nome);
                leit_rem_esperadas += a->n_blocos - 1;
                CHECK(encadeada_remover(e, alvo).ok);
                if (fat_buscar(f, alvo) != NULL)
                    CHECK(fat_remover(f, alvo).ok);
            }

            for (k = 0; k < e->num_arquivos; k++) {
                nomes[k] = e->arquivos[k].nome; tams[k] = e->arquivos[k].tamanho;
                ns[k] = e->arquivos[k].n_blocos; prim[k] = e->arquivos[k].primeiro;
            }
            invariantes(e->disco, tam_bloco - 4, e->num_arquivos, nomes, tams, ns, prim, e->prox, ENC_FIM, NULL);
            for (k = 0; k < f->num_arquivos; k++) {
                nomes[k] = f->arquivos[k].nome; tams[k] = f->arquivos[k].tamanho;
                ns[k] = f->arquivos[k].n_blocos; prim[k] = f->arquivos[k].primeiro;
            }
            invariantes(f->disco, tam_bloco, f->num_arquivos, nomes, tams, ns, prim, f->tabela, FAT_FIM, f->tabela);
        }
        CHECK(e->leituras_remocao == leit_rem_esperadas && f->leituras_remocao == 0);

        /* ao final: ler confere com a lista de blocos para todo bloco de todo arquivo */
        for (k = 0; k < e->num_arquivos; k++) {
            int blk[512], j, q;
            char ind[512];

            q = encadeada_blocos(e, e->arquivos[k].nome, blk, ind, 512);
            for (j = 0; j < q; j++) {
                Resultado r = encadeada_ler(e, e->arquivos[k].nome, (long)j * (tam_bloco - 4));

                CHECK(r.ok && r.bloco == blk[j] && r.leituras == j + 1);
            }
        }
        for (k = 0; k < f->num_arquivos; k++) {
            int blk[512], j, q;
            char ind[512];

            q = fat_blocos(f, f->arquivos[k].nome, blk, ind, 512);
            for (j = 0; j < q; j++) {
                Resultado r = fat_ler(f, f->arquivos[k].nome, (long)j * tam_bloco + tam_bloco - 1 <
                                                                      f->arquivos[k].tamanho
                                                                  ? (long)j * tam_bloco + tam_bloco - 1
                                                                  : f->arquivos[k].tamanho - 1);

                CHECK(r.ok && r.bloco == blk[j] && r.leituras == 1);
            }
        }
        {   /* remover tudo devolve o disco ao estado inicial */
            while (e->num_arquivos > 0) {
                char alvo[TAM_NOME];

                strcpy(alvo, e->arquivos[0].nome);
                encadeada_remover(e, alvo);
            }
            while (f->num_arquivos > 0) {
                char alvo[TAM_NOME];

                strcpy(alvo, f->arquivos[0].nome);
                fat_remover(f, alvo);
            }
            CHECK(disco_total_livres(e->disco) == 256 && disco_total_livres(f->disco) == 256);
            for (k = 0; k < 256; k++)
                if (f->tabela[k] != FAT_LIVRE)
                    break;
            CHECK(k == 256);
        }
        liberar_enc(e);
        liberar_fat(f);
    }
}

int main(void) {
    caso_exemplo_encadeada();
    caso_exemplo_fat();
    test_tamanho_em_blocos();
    test_leitura();
    test_erros();
    test_menor_livre();
    test_metricas();
    estresse(64);
    estresse(512);
    estresse(4096);

    printf("%d verificacoes, %d falhas\n", total, falhas);
    return falhas == 0 ? 0 : 1;
}
