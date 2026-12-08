/* experimentos.c - roda as configuracoes do slide "Experimentos" com varias
 * sementes e grava tudo em um CSV (lido por graficos.py).
 * Uso: ./experimentos [saida.csv] [--sementes N] [--rapido] [--exp NOME] [--demo] [--completo]
 *   NOME = politica | bloco | carga | disco | todos (padrao)
 *   --rapido    limita so o experimento "disco" (ate 65.536 blocos); as sementes nao mudam
 *   --completo  modo de entrega: exige os 4 mecanismos REAIS (nada provisorio ou
 *               ausente), todos os experimentos e no minimo 5 sementes (padrao 10).
 *               Se algo faltar, aborta ANTES de gravar, para nao gerar CSV parcial. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "sim_api.h"
#include "carga.h"
#include "metricas.h"

static const char *MN[] = {"contigua", "encadeada", "fat", "inode"};
static const char *PN[] = {"first", "best", "worst"};
static const char *DN[] = {"uniforme", "pequenos"};
static const Metodo TODOS[4] = {M_CONTIGUA, M_ENCADEADA, M_FAT, M_INODE};
#define DISCO_BYTES (32L * 1024 * 1024)

static int N_SEM = 10, RAPIDO = 0;   /* 10 sementes: o que os slides e o relatorio prometem */

static Config base(void) {
    Config c; memset(&c, 0, sizeof c);
    c.tam_bloco = 512; c.blocos = (int)(DISCO_BYTES / 512); c.tam_ponteiro = 4;
    c.politica = POL_FIRST; c.compactacao = 0; c.diretos = 12;
    c.arquivos = 1000; c.tam_min = 1024; c.tam_max = 131072;
    c.distribuicao = DIST_UNIFORME; c.prob_remocao = 0.4;
    return c;
}

static void rodar(FILE *out, const char *exp, Config c, const Metodo *ms, int nm) {
    fprintf(stderr, "  [%s] politica=%s comp=%d prob=%.1f bloco=%d blocos=%d dist=%s D=%d\n", exp, PN[c.politica],
            c.compactacao, c.prob_remocao, c.tam_bloco, c.blocos, DN[c.distribuicao], c.diretos);
    for (int s = 1; s <= N_SEM; s++) {
        c.semente = (unsigned long long)s;
        Carga car;
        if (carga_gerar(&c, &car)) { fprintf(stderr, "sem memoria\n"); exit(1); }
        for (int j = 0; j < nm; j++) {          /* mesma carga nos mecanismos */
            Sim *sim = sim_novo(&c, ms[j]);
            if (!sim) { static int avisou[4]; if (!avisou[ms[j]]++) fprintf(stderr, "aviso: mecanismo %s nao implementado, pulando\n", MN[ms[j]]); continue; }
            carga_executar(sim, &car);
            Metricas r; metricas_calcular(sim, &c, ms[j], &r);
            fprintf(out, "%s,%s,%s,%s,%.2f,%d,%d,%s,%d,%llu,%s,", exp, MN[ms[j]], PN[c.politica],
                    c.compactacao ? "sim" : "nao", c.prob_remocao, c.tam_bloco, c.blocos,
                    DN[c.distribuicao], c.diretos, c.semente, sim_origem(ms[j]));
            metricas_csv_linha(out, &r);
            sim_liberar(sim);
        }
        carga_liberar(&car);
    }
    fflush(out);
}

static void exp_politica(FILE *o) {      /* politica x compactacao x prob_remocao */
    Metodo m = M_CONTIGUA;
    for (int p = 0; p < 3; p++) for (int comp = 0; comp < 2; comp++)
        for (int i = 1; i <= 6; i++) {
            Config c = base(); c.politica = (PoliticaSim)p; c.compactacao = comp; c.prob_remocao = i / 10.0;
            rodar(o, "politica", c, &m, 1);
        }
}
static void exp_bloco(FILE *o) {         /* tam_bloco, disco de tamanho fixo em bytes */
    int tb[] = {256, 512, 1024, 2048, 4096};
    for (int i = 0; i < 5; i++) {
        Config c = base(); c.tam_bloco = tb[i]; c.blocos = (int)(DISCO_BYTES / tb[i]);
        rodar(o, "bloco", c, TODOS, 4);
    }
}
static void exp_carga(FILE *o) {         /* distribuicao x D */
    int D[] = {4, 12};
    for (int d = 0; d < 2; d++) for (int k = 0; k < 2; k++) {
        Config c = base(); c.distribuicao = (Distribuicao)d; c.diretos = D[k];
        rodar(o, "carga", c, TODOS, 4);
    }
}
static void exp_disco(FILE *o) {         /* memoria da FAT e dos i-nodes x tamanho do disco */
    Metodo ms[2] = {M_FAT, M_INODE};
    int ate = RAPIDO ? 16 : 20;
    for (int e = 10; e <= ate; e++) {
        Config c = base(); c.blocos = 1 << e;
        rodar(o, "disco", c, ms, 2);
    }
}

static void demo(void) {                 /* "estat" para os 4 mecanismos, semente 42 */
    Config c = base(); c.semente = 42; c.blocos = 4096;
    Carga car; carga_gerar(&c, &car);
    for (int j = 0; j < 4; j++) {
        Sim *s = sim_novo(&c, TODOS[j]);
        if (!s) continue;
        carga_executar(s, &car);
        comando_estat(s, &c, TODOS[j]);
        puts("");
        sim_liberar(s);
    }
    carga_liberar(&car);
}

/* Confere se os mecanismos exigidos existem (e sao os reais, em --completo). */
static int confere_mecanismos(int completo) {
    int ruim = 0;
    for (int j = 0; j < 4; j++) {
        const char *o = sim_origem(TODOS[j]);
        if (!strcmp(o, "real")) continue;
        fprintf(stderr, "%s: mecanismo %s esta %s%s\n", completo ? "ERRO" : "aviso", MN[TODOS[j]], o,
                !strcmp(o, "provisorio") ? " (modelo de bancada; os numeros NAO valem para o relatorio)"
                                         : " (as linhas dele serao puladas)");
        ruim++;
    }
    return ruim;
}

int main(int argc, char **argv) {
    const char *saida = "resultados.csv", *exp = "todos";
    int completo = 0, sem_dada = 0;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--sementes") && i + 1 < argc) { N_SEM = atoi(argv[++i]); sem_dada = 1; }
        else if (!strcmp(argv[i], "--exp") && i + 1 < argc) exp = argv[++i];
        else if (!strcmp(argv[i], "--rapido")) RAPIDO = 1;
        else if (!strcmp(argv[i], "--completo")) completo = 1;
        else if (!strcmp(argv[i], "--demo")) { confere_mecanismos(0); demo(); return 0; }
        else saida = argv[i];
    }
    (void)sem_dada;
    if (completo) {
        if (strcmp(exp, "todos")) { fprintf(stderr, "ERRO: --completo roda todos os experimentos (retire --exp)\n"); return 2; }
        if (RAPIDO) { fprintf(stderr, "ERRO: --completo nao combina com --rapido\n"); return 2; }
        if (N_SEM < 5) { fprintf(stderr, "ERRO: o enunciado exige no minimo 5 sementes (pedido: %d)\n", N_SEM); return 2; }
        if (confere_mecanismos(1)) { fprintf(stderr, "Nada foi gravado. Coloque encadeada.c, fat.c e inode.c em src/ (veja contrato_mecanismos.h).\n"); return 2; }
    } else {
        confere_mecanismos(0);
        if (N_SEM < 5) fprintf(stderr, "aviso: o enunciado exige no minimo 5 sementes\n");
    }
    FILE *o = fopen(saida, "w");
    if (!o) { perror(saida); return 1; }
    fputs("exp,metodo,politica,compactacao,prob_remocao,tam_bloco,blocos,distribuicao,diretos,semente,impl,", o);
    metricas_csv_cabecalho(o); fputc('\n', o);
    clock_t t0 = clock();
    int t = !strcmp(exp, "todos");
    if (t || !strcmp(exp, "politica")) exp_politica(o);
    if (t || !strcmp(exp, "bloco")) exp_bloco(o);
    if (t || !strcmp(exp, "carga")) exp_carga(o);
    if (t || !strcmp(exp, "disco")) exp_disco(o);
    fclose(o);
    fprintf(stderr, "gravado em %s (%d sementes por configuracao, %.0f s)\n", saida, N_SEM,
            (double)(clock() - t0) / CLOCKS_PER_SEC);
    return 0;
}
