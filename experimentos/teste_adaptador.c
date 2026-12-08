/* Testa o adaptador + a minha parte contra o caso de exemplo do enunciado
 * (coluna "Contigua" e "Contigua com compactacao") e confere as metricas
 * contra contigua_estatisticas() do grupo. */
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "sim_api.h"
#include "carga.h"
#include "metricas.h"
#include "contigua.h"
#include "disco.h"
extern const Contigua *adaptador_contigua(const Sim *s);
extern const Disco *adaptador_disco(const Sim *s);

static int total, falhas;
#define CHECK(c) do { total++; if (!(c)) { falhas++; printf("FALHOU linha %d: %s\n", __LINE__, #c); } } while (0)

static Config cfg16(int comp) {
    Config c; memset(&c, 0, sizeof c);
    c.blocos = 16; c.tam_bloco = 512; c.tam_ponteiro = 4; c.diretos = 4;
    c.politica = POL_FIRST; c.compactacao = comp; return c;
}

static void enunciado(int comp) {
    Config c = cfg16(comp); Sim *s = sim_novo(&c, M_CONTIGUA); char mapa[64]; int l = 0;
    CHECK(sim_criar(s, "A", 1500) == SIM_OK);
    CHECK(sim_criar(s, "B", 2048) == SIM_OK);
    CHECK(sim_criar(s, "C", 1000) == SIM_OK);
    CHECK(sim_remover(s, "B") == SIM_OK);
    CHECK(sim_criar(s, "D", 3000) == SIM_OK);
    int rc = sim_criar(s, "E", 2500);
    if (comp) { CHECK(rc == SIM_OK); CHECK(sim_contadores(s)->blocos_movidos == 8); }
    else      { CHECK(rc == SIM_ERR_FRAG); CHECK(sim_contadores(s)->falhas_frag == 1); }
    CHECK(sim_ler(s, "D", 2600, &l) == SIM_OK && l == 1);
    sim_mapa(s, mapa);
    CHECK(strcmp(mapa, comp ? "AAACCDDDDDDEEEEE" : "AAA....CCDDDDDD.") == 0);
    if (strcmp(mapa, comp ? "AAACCDDDDDDEEEEE" : "AAA....CCDDDDDD.")) printf("  mapa obtido: %s\n", mapa);
    CHECK(sim_criar(s, "A", 10) == SIM_ERR_EXISTE);
    CHECK(sim_remover(s, "Z") == SIM_ERR_INEXISTE);
    CHECK(sim_ler(s, "A", 99999, &l) == SIM_ERR_OFFSET);
    sim_liberar(s);
}

static void confere_com_grupo(int comp, PoliticaSim pol) {
    Config c; memset(&c, 0, sizeof c);
    c.blocos = 4096; c.tam_bloco = 512; c.tam_ponteiro = 4; c.diretos = 12; c.politica = pol;
    c.compactacao = comp; c.arquivos = 1000; c.tam_min = 1024; c.tam_max = 131072; c.prob_remocao = 0.4; c.semente = 42;
    Carga car; carga_gerar(&c, &car);
    Sim *s = sim_novo(&c, M_CONTIGUA); carga_executar(s, &car);
    Metricas r; metricas_calcular(s, &c, M_CONTIGUA, &r);
    Estatisticas e; contigua_estatisticas(adaptador_contigua(s), &e);
    CHECK(fabs(r.ocupacao - e.ocupacao) < 1e-12);
    CHECK(r.n_buracos == e.buracos && r.maior_buraco == e.maior_buraco);
    CHECK(r.frag_interna_bytes == e.frag_interna_bytes);
    CHECK(fabs(r.eficiencia - e.eficiencia) < 1e-9);
    CHECK(r.criados == e.criacoes_ok);
    CHECK(r.falhas_espaco == e.falhas_falta_espaco && r.falhas_frag == e.falhas_frag_externa);
    CHECK(r.blocos_movidos == e.blocos_movidos);
    CHECK(r.espalh_max <= 1);
    CHECK(r.tentativas == c.arquivos);
    /* reprodutibilidade: segunda execucao da mesma carga gera o mesmo mapa */
    Sim *s2 = sim_novo(&c, M_CONTIGUA); carga_executar(s2, &car);
    static char m1[4097], m2[4097]; sim_mapa(s, m1); sim_mapa(s2, m2);
    CHECK(strcmp(m1, m2) == 0);
    printf("  comp=%d pol=%d: ocup %.1f%%, %ld falhas frag, %ld falhas espaco, %ld movidos, 1a falha frag em %.1f%% (-100 = nunca falhou)\n",
           comp, (int)pol, 100 * r.ocupacao, r.falhas_frag, r.falhas_espaco, r.blocos_movidos, 100 * r.ocup_1a_frag);
    sim_liberar(s); sim_liberar(s2); carga_liberar(&car);
}


/* Propriedades que valem para QUALQUER mecanismo (real ou provisorio), conforme
 * o enunciado e as previsoes dos slides. */
static void todos_mecanismos(void) {
    static const char *MN[] = {"contigua", "encadeada", "fat", "inode"};
    Config c; memset(&c, 0, sizeof c);
    c.blocos = 4096; c.tam_bloco = 512; c.tam_ponteiro = 4; c.diretos = 12; c.politica = POL_FIRST;
    c.arquivos = 1000; c.tam_min = 1024; c.tam_max = 131072; c.prob_remocao = 0.4; c.semente = 7;
    Carga car; carga_gerar(&c, &car);
    for (int m = 0; m < 4; m++) {
        if (!sim_disponivel((Metodo)m)) { printf("  %s: ausente, pulado\n", MN[m]); continue; }
        Sim *s = sim_novo(&c, (Metodo)m), *s2 = sim_novo(&c, (Metodo)m);
        CHECK(s && s2);
        carga_executar(s, &car); carga_executar(s2, &car);
        Metricas r; metricas_calcular(s, &c, (Metodo)m, &r);
        static char m1[4097], m2[4097]; sim_mapa(s, m1); sim_mapa(s2, m2);
        CHECK(strcmp(m1, m2) == 0);                                 /* reprodutivel por semente */
        CHECK(r.tentativas == c.arquivos);                          /* mesma carga em todos */
        CHECK(r.criados + r.falhas_espaco + r.falhas_frag == r.tentativas);
        if (m != M_CONTIGUA) CHECK(r.falhas_frag == 0);             /* previsao 1: so a contigua */
        CHECK(r.blocos_usados == r.blocos_dados + r.blocos_indiretos);
        CHECK(r.ocupacao >= 0 && r.ocupacao <= 1);
        /* a visao precisa bater com o mapa de bits do disco */
        const Disco *d = adaptador_disco(s);
        CHECK(r.blocos_usados == d->ocupados);
        VisaoDisco v; sim_visao(s, &v);
        int dono_ok = 1;
        for (int i = 0; i < v.blocos; i++) if ((v.dono[i] >= 0) != !disco_esta_livre(d, i)) dono_ok = 0;
        CHECK(dono_ok);
        if (m == M_CONTIGUA || m == M_FAT) CHECK(fabs(r.leituras_medias - 1.0) < 1e-9);   /* previsao 4 */
        if (m == M_INODE) CHECK(r.leituras_medias >= 1.0 && r.leituras_medias <= 3.0);
        if (m == M_ENCADEADA) CHECK(r.leituras_medias > 3.0);
        if (m == M_FAT) CHECK(r.memoria_bytes == 4096L * 4);        /* N x p */
        if (m == M_INODE) CHECK(r.memoria_bytes == (long)r.n_arquivos * 4 * (12 + 3));
        if (m == M_ENCADEADA) CHECK(r.disco_ponteiros_bytes == (long)r.blocos_dados * 4);
        printf("  %-9s ocup %.1f%%, %ld falhas, leituras %.2f, memoria %ld B, disco p/ localizar %ld B\n", MN[m],
               100 * r.ocupacao, r.falhas_espaco + r.falhas_frag, r.leituras_medias, r.memoria_bytes,
               r.disco_ponteiros_bytes + r.disco_indiretos_bytes);
        sim_liberar(s); sim_liberar(s2);
    }
    carga_liberar(&car);
}

/* A carga so depende da semente e dos parametros da carga: independe do mecanismo. */
static int passos_iguais(const Carga *x, const Carga *y) {
    if (x->n != y->n) return 0;
    for (int i = 0; i < x->n; i++)
        if (x->passos[i].tam != y->passos[i].tam || x->passos[i].remover != y->passos[i].remover ||
            x->passos[i].u_escolha != y->passos[i].u_escolha) return 0;
    return 1;
}

static void carga_reprodutivel(void) {
    Config c; memset(&c, 0, sizeof c);
    c.arquivos = 500; c.tam_min = 1024; c.tam_max = 131072; c.prob_remocao = 0.3; c.semente = 99;
    Carga a, b, d; carga_gerar(&c, &a); carga_gerar(&c, &b);
    CHECK(passos_iguais(&a, &b));
    c.semente = 100; carga_gerar(&c, &d);
    CHECK(!passos_iguais(&a, &d));
    c.semente = 99; c.prob_remocao = 0.6; Carga e; carga_gerar(&c, &e);      /* mesmos tamanhos, outro prob */
    int mesmos = 1; for (int i = 0; i < a.n; i++) if (a.passos[i].tam != e.passos[i].tam) mesmos = 0;
    CHECK(mesmos);
    carga_liberar(&a); carga_liberar(&b); carga_liberar(&d); carga_liberar(&e);
}

int main(void) {
    puts("caso do enunciado (contigua):"); enunciado(0);
    puts("caso do enunciado (contigua com compactacao):"); enunciado(1);
    puts("metricas x contigua_estatisticas, carga automatica:");
    for (int p = 0; p < 3; p++) { confere_com_grupo(0, (PoliticaSim)p); }
    confere_com_grupo(1, POL_FIRST);
    puts("carga reprodutivel por semente:"); carga_reprodutivel();
    puts("propriedades por mecanismo:"); todos_mecanismos();
    printf("%d verificacoes, %d falhas\n", total, falhas);
    return falhas != 0;
}
