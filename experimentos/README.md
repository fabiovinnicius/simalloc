# experimentos/

Carga automática por semente, métricas, comando `estat`, experimentos e gráficos (parte do Maykon).

| Arquivo | Para quê |
|---|---|
| `carga.c/.h` | Gerador próprio (splitmix64). Sorteia tudo **uma vez** por semente; cada mecanismo aplica a mesma sequência ao seu disco. |
| `metricas.c/.h` | As 9 métricas obrigatórias + eficiência, `comando_estat` e saída CSV. |
| `sim_api.h` | Contrato entre a minha parte e o simulador. |
| `adaptador_sim.c` | Implementa `sim_api.h` sobre `src/` e despacha para os 4 mecanismos. |
| `contrato_mecanismos.h` | **O que Samir e João Felipe precisam entregar** (ver abaixo). |
| `provisorio/` | Modelos de bancada de encadeada/FAT/i-nodes, só para testar o pipeline. Saem sozinhos quando o arquivo real aparece em `src/`. |
| `experimentos.c` | Roda os 4 experimentos e grava o CSV (coluna `impl` = `real` ou `provisorio`). |
| `verificar.py` | Confere o CSV antes de ir para o relatório (sementes, mecanismos, consistência). |
| `graficos.py` | Gera os gráficos g1–g9 (média ± desvio entre sementes). |

## Como rodar

```
make teste       # ~1 min: testes, demo, todos os experimentos com 5 sementes, verificação e gráficos (graficos_teste/)
make completo    # ENTREGA: 10 sementes, 4 mecanismos reais -> resultados.csv, verificação e graficos/
make graficos    # refaz só os gráficos a partir de resultados.csv
```

`make completo` **recusa rodar** se faltar algum mecanismo real ou se houver menos de 5 sementes, e não grava CSV parcial.
Depois da rodada, `verificar.py` falha se alguma configuração não tiver exatamente 10 sementes.

O Makefile procura o Python sozinho (`python3`, `python`, `py`). Se preferir forçar:

```
mingw32-make teste CC=gcc "PYTHON=uv run --python 3.14 --with pandas --with matplotlib"
```

Os gráficos precisam de `pandas`, `matplotlib` e `numpy`.

## Integração dos mecanismos (para o restante da equipe)

Crie `src/encadeada.c`, `src/fat.c` e `src/inode.c` com as funções de `contrato_mecanismos.h`
(mesmo padrão da contígua; as tags devem ser `struct Encadeada`, `struct Fat`, `struct Inode`):

```
X_nova / X_destruir / X_criar / X_remover / X_ler        (inode_novo recebe também D)
int X_blocos(const struct X *m, const char *nome, int *blocos, char *indireto, int cap)
```

`X_blocos` lista, em ordem, os blocos do arquivo (dados e indiretos) e é o que permite medir ocupação,
espalhamento e fragmentação interna sem o simulador conhecer a estrutura interna.
Nenhuma alteração no Makefile: ao existir `src/X.c`, ele troca o modelo provisório pelo real.
Conferência rápida: `make teste` roda `teste_adaptador`, que checa em cada mecanismo as propriedades dos slides
(só a contígua falha por fragmentação externa; leituras: contígua e FAT = 1, i-nodes de 1 a 3, encadeada k+1;
memória da FAT = N·p; i-nodes = 4·(D+3) por arquivo; ponteiros da encadeada = blocos de dados · p).

## Decisões desta parte

- **10 sementes** por configuração (slides e relatório), nunca menos que 5 (enunciado). `--rapido` só limita o experimento `disco`.
- **Mesma carga nos mecanismos:** tamanho, "remover?" e "qual arquivo" são sorteados uma vez; o arquivo removido é escolhido por índice entre os existentes do próprio disco.
- **Leituras aleatórias** amostradas (200 pares arquivo/offset) com gerador derivado da semente, então reprodutíveis.
- `src/disco.c`: `disco_menor_livre` agora pula bytes cheios do mapa de bits (mesmo resultado, ~6x mais rápido; ver `patches/`). Os testes da contígua continuam passando.

## Declaração de uso de IA

Usei o Claude (Anthropic) como apoio na revisão da minha parte (auditoria contra o enunciado e os slides, adaptador
dos mecanismos, `verificar.py`, Makefile e gráficos adicionais). Revisei e testei o resultado e sei explicar cada
arquivo desta pasta. *(Ajustar o texto ao que realmente aconteceu; repetir no último slide.)*
