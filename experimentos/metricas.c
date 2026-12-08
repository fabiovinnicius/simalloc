#include "metricas.h"
#include "carga.h"
#include <stdlib.h>
#include <string.h>

#define AMOSTRAS_LEITURA 200

static const char *NOMES[] = {"contigua", "encadeada", "fat", "inode"};

void contadores_zerar(Contadores *c) {
    memset(c, 0, sizeof *c);
    c->ocup_1a_frag = -1.0;
    c->ocup_1a_espaco = -1.0;
}

void contadores_registrar_criacao(Contadores *c, int rc) {
    if (rc == SIM_ERR_EXISTE || rc == SIM_ERR_INVALIDO) return;
    c->tentativas++;
    if (rc == SIM_OK) c->criados++;
    else if (rc == SIM_ERR_ESPACO) c->falhas_espaco++;
    else if (rc == SIM_ERR_FRAG) c->falhas_frag++;
}

double metricas_ocupacao(Sim *s) {
    VisaoDisco v; sim_visao(s, &v);
    int u = 0;
    for (int i = 0; i < v.blocos; i++) if (v.dono[i] >= 0) u++;
    return v.blocos ? (double)u / v.blocos : 0.0;
}

void metricas_calcular(Sim *s, const Config *cfg, Metodo m, Metricas *r) {
    VisaoDisco v; sim_visao(s, &v);
    memset(r, 0, sizeof *r);
    r->metodo = m;
    int N = v.blocos, n = v.n_arq;
    long B = cfg->tam_bloco, p = cfg->tam_ponteiro;
    r->n_arquivos = n;

    int *nd = calloc(n ? n : 1, sizeof(int));
    int *ni = calloc(n ? n : 1, sizeof(int));
    int *runs = calloc(n ? n : 1, sizeof(int));

    /* Uma unica varredura: ocupacao, indiretos, buracos e trechos de cada arquivo. */
    int hole = 0;
    for (int i = 0; i < N; i++) {
        int o = v.dono[i];
        if (o < 0) {
            if (i == 0 || v.dono[i - 1] >= 0) { r->n_buracos++; hole = 0; }
            hole++;
            if (hole > r->maior_buraco) r->maior_buraco = hole;
        } else {
            r->blocos_usados++;
            if (v.indireto[i]) { ni[o]++; r->blocos_indiretos++; }
            else { nd[o]++; r->blocos_dados++; }
            if (i == 0 || v.dono[i - 1] != o) runs[o]++;   /* novo trecho */
        }
    }
    r->ocupacao = N ? (double)r->blocos_usados / N : 0.0;

    long util = (m == M_ENCADEADA) ? B - p : B;   /* bytes uteis por bloco de dados */
    long bytes_arq = 0; long soma_runs = 0; int com_blocos = 0;
    for (int a = 0; a < n; a++) {
        bytes_arq += v.arqs[a].tam;
        if (nd[a] > 0) {
            long sobra = (long)nd[a] * util - v.arqs[a].tam;
            if (sobra > 0) r->frag_interna_bytes += sobra;
        }
        if (runs[a] > 0) {
            soma_runs += runs[a]; com_blocos++;
            if (runs[a] > r->espalh_max) r->espalh_max = runs[a];
        }
    }
    r->espalh_medio = com_blocos ? (double)soma_runs / com_blocos : 0.0;
    r->eficiencia = r->blocos_usados ? (double)bytes_arq / ((double)r->blocos_usados * B) : 0.0;

    if (m == M_ENCADEADA) r->disco_ponteiros_bytes = (long)r->blocos_dados * p;
    if (m == M_INODE)     r->disco_indiretos_bytes = (long)r->blocos_indiretos * B;

    if (m == M_FAT)   r->memoria_bytes = (long)N * p;
    if (m == M_INODE) r->memoria_bytes = (long)n * 4L * (cfg->diretos + 3);

    Contadores *k = sim_contadores(s);
    r->tentativas = k->tentativas; r->criados = k->criados;
    r->falhas_espaco = k->falhas_espaco; r->falhas_frag = k->falhas_frag;
    r->blocos_movidos = k->blocos_movidos;
    r->ocup_1a_frag = k->ocup_1a_frag; r->ocup_1a_espaco = k->ocup_1a_espaco;

    /* Leituras por acesso aleatorio: amostra de (arquivo, offset). */
    if (n > 0) {
        Rng g; rng_init(&g, cfg->semente ^ 0xA5A5A5A5DEADBEEFULL);
        long soma = 0; int validas = 0;
        char nome[64];
        for (int t = 0; t < AMOSTRAS_LEITURA; t++) {
            int a = (int)(rng_uniforme(&g) * n); if (a >= n) a = n - 1;
            double uo = rng_uniforme(&g);
            long tam = v.arqs[a].tam;
            if (tam <= 0) continue;
            long off = (long)(uo * tam); if (off >= tam) off = tam - 1;
            strncpy(nome, v.arqs[a].nome, sizeof nome - 1); nome[sizeof nome - 1] = '\0';
            int l = 0;
            if (sim_ler(s, nome, off, &l) == SIM_OK) { soma += l; validas++; }
        }
        r->leituras_medias = validas ? (double)soma / validas : 0.0;
    }
    free(nd); free(ni); free(runs);
}

void metricas_imprimir(FILE *f, const Metricas *r) {
    fprintf(f, "=== estat: %s ===\n", NOMES[r->metodo]);
    fprintf(f, "Ocupacao:            %.1f%% (%d blocos: %d de dados, %d indiretos)\n",
            100.0 * r->ocupacao, r->blocos_usados, r->blocos_dados, r->blocos_indiretos);
    fprintf(f, "Arquivos existentes: %d  (eficiencia %.1f%%)\n", r->n_arquivos, 100.0 * r->eficiencia);
    fprintf(f, "Criacoes:            %ld tentativas, %ld ok\n", r->tentativas, r->criados);
    fprintf(f, "Falhas:              %ld por falta de espaco, %ld por fragmentacao externa\n",
            r->falhas_espaco, r->falhas_frag);
    fprintf(f, "Buracos:             %d (maior com %d blocos)\n", r->n_buracos, r->maior_buraco);
    fprintf(f, "Frag. interna:       %ld bytes\n", r->frag_interna_bytes);
    fprintf(f, "Disco p/ localizar:  %ld bytes (ponteiros %ld + indiretos %ld)\n",
            r->disco_ponteiros_bytes + r->disco_indiretos_bytes,
            r->disco_ponteiros_bytes, r->disco_indiretos_bytes);
    fprintf(f, "Memoria p/ localizar:%ld bytes\n", r->memoria_bytes);
    fprintf(f, "Espalhamento:        media %.2f trechos, max %d\n", r->espalh_medio, r->espalh_max);
    fprintf(f, "Leituras (aleat.):   media %.2f\n", r->leituras_medias);
    fprintf(f, "Blocos movidos:      %ld\n", r->blocos_movidos);
}

void comando_estat(Sim *s, const Config *cfg, Metodo m) {
    Metricas r;
    metricas_calcular(s, cfg, m, &r);
    metricas_imprimir(stdout, &r);
}

void metricas_csv_cabecalho(FILE *f) {
    fputs("ocupacao,blocos_usados,blocos_dados,blocos_indiretos,tentativas,criados,"
          "falhas_espaco,falhas_frag,ocup_1a_frag,ocup_1a_espaco,buracos,maior_buraco,"
          "frag_interna_bytes,disco_ponteiros_bytes,disco_indiretos_bytes,memoria_bytes,"
          "espalh_medio,espalh_max,leituras_medias,blocos_movidos,eficiencia,n_arquivos", f);
}

void metricas_csv_linha(FILE *f, const Metricas *r) {
    fprintf(f, "%.6f,%d,%d,%d,%ld,%ld,%ld,%ld,%.6f,%.6f,%d,%d,%ld,%ld,%ld,%ld,%.4f,%d,%.4f,%ld,%.6f,%d\n",
            r->ocupacao, r->blocos_usados, r->blocos_dados, r->blocos_indiretos,
            r->tentativas, r->criados, r->falhas_espaco, r->falhas_frag,
            r->ocup_1a_frag, r->ocup_1a_espaco, r->n_buracos, r->maior_buraco,
            r->frag_interna_bytes, r->disco_ponteiros_bytes, r->disco_indiretos_bytes,
            r->memoria_bytes, r->espalh_medio, r->espalh_max, r->leituras_medias,
            r->blocos_movidos, r->eficiencia, r->n_arquivos);
}
