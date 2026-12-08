# experimentos/encadeada_fat/

Lista encadeada e FAT: implementação (criação, remoção, leitura), testes, experimentos e gráficos (Samir).

## Layout

| Arquivo | Função |
|---|---|
| `src/encadeada.c/.h` | Lista encadeada: `n = ceil(T / (B - p))`, ponteiro do próximo bloco **dentro do bloco**, ler o bloco k = k + 1 leituras, remover = n − 1 leituras |
| `src/fat.c/.h` | FAT: `n = ceil(T / B)`, tabela de N entradas **na memória** (N·p bytes), ler = 1 leitura, remover = 0 leituras |
| `tests/test_encadeada_fat.c` | Testes unitários (53 mil verificações), no padrão de `tests/test_contigua.c` |
| `teste_oraculo.c` + `oraculo_renomeia.h` | Teste **diferencial**: compara cada comando com o modelo provisório do Maykon (`../provisorio/`) |
| `exp_encadeada_fat.c` | Roda os experimentos e grava `ef_resultados.csv` e `ef_leituras.csv` |
| `verificar_ef.py` | Confere os CSVs (estrutura, fórmulas, estatística) antes dos gráficos |
| `graficos_ef.py` | Gera `graficos_ef/ef1..ef7.png` e `graficos_ef/resumo.md` (média ± desvio e IC 95%) |

Os dois mecanismos seguem `../contrato_mecanismos.h`: o `Makefile` de `experimentos/` passa a usá-los sozinho no lugar dos provisórios.
Ambos usam o mapa de bits de `disco.h`, o bloco livre de menor número (regra 1), e a criação é atômica (falha não altera o disco).

## Metodologia

- **Mesma carga para os dois:** `carga.c` (splitmix64) sorteia a sequência uma vez por semente; cada mecanismo a aplica no próprio disco.
- **Fórmula:** (32 MiB, B = 512, p = 4, 1000 arquivos de 1K a 128K, uniforme, prob_remocao = 0,4):

| Experimento | Fator variado | Pergunta |
|---|---|---|
| `bloco` | B = 256 … 4096 (disco fixo em 32 MiB) | fragmentação interna × custo de localizar × leituras |
| `ponteiro` | p = 2, 4, 8 | quanto a encadeada perde de espaço útil |
| `remocao` | prob_remocao = 0,0 … 0,6 | espalhamento e custo de remover |
| `tamanho` | tam_max = 8K … 512K × distribuição | leituras por acesso aleatório |
| `disco` | N = 2^10 … 2^20 | memória da FAT |
| `posicao` | todo bloco k de todo arquivo | custo de ler o bloco k |

- **10 sementes** por configuração: pontos = média | barras = desvio padrão

## Validação

1. **Testes unitários**: caso de exemplo de 16 blocos calculado à mão, fronteiras de `ceil`, todo byte de um arquivo fragmentado, erros, atomicidade e estresse com invariantes conferidos após **cada** operação (cadeias × mapa de bits × tabela da FAT).
   Teste de mutação: 7 bugs injetados de propósito  foram todos detectados e corrigidos.
2. **Oráculo independente**: 144 mil comandos comparados com o modelo provisório, 0 divergências.
3. **Integração**: o `teste_adaptador` do Maykon passa (109/109) com a encadeada e a FAT reais.
4. **Experimentos**: cada linha do CSV é refeita sem o adaptador (`dif_execucao` = 0), e a média de leituras amostrada é comparada com a **esperança exata** (|z| < 4).
   O experimento `posicao` confere 2,6 milhões de leituras, com 0 erros.
5. **Reprodutibilidade**: `make completo` roda tudo duas vezes e exige CSVs idênticos com verificação byte a byte.

## Como replicar

Pré-requisitos: `gcc`, `make` e Python 3 com `pandas`, `matplotlib` e `numpy`.

```
cd experimentos/encadeada_fat
make testes      # só os testes (segundos)
make rapido      # ~15 s: testes + 5 sementes, gráficos em graficos_ef_teste/
make completo    # ~1 min: ENTREGA, 10 sementes, reprodutibilidade, graficos_ef/ e resumo.md
```

- Windows (MinGW): `mingw32-make completo CC=gcc`.
- Python fora do PATH/venv: `make completo PYTHON=/caminho/do/venv/bin/python`.
- "Python externally managed":
  `python3 -m venv ~/venv-ef && ~/venv-ef/bin/pip install pandas matplotlib numpy`.
- Sem `make`: veja os comandos de cada alvo no `Makefile` (são só `gcc` e `python`).

O resultado esperado no terminal é `validacao: 0 divergencias ... (OK)`, `reprodutibilidade: OK`, `OK: CSVs consistentes`.
Tudo depende só das sementes, os CSVs devem sair **idênticos** em qualquer máquina com o mesmo código.

## Principais resultados (configuração base, 10 sementes)

| | Encadeada | FAT |
|---|---|---|
| Leituras por acesso aleatório | 63,5 ± 2,9 | 1 |
| Leituras para remover um arquivo | 129,0 ± 3,5 | 0 |
| Custo de localizar | 255 KB **no disco** | 256 KB **na RAM** |
| Eficiência (bytes úteis / ocupados) | 98,83% | 99,60% |
| Falhas por fragmentação externa | 0 | 0 |

- **ef1**: ler o bloco k custa exatamente k + 1 na encadeada e 1 na FAT (previsão 5 confirmada).
- **ef4**: a FAT paga N·p sempre, mesmo com o disco vazio (256 KB com 6% de ocupação, contra 14 KB da encadeada); com o disco cheio, os dois se aproximam de N·p. A diferença está em *onde* fica o custo (RAM × disco) e no *preço em leituras*.
- **ef5**: a memória da FAT é proporcional a N (inclinação log-log = 1,000; previsão 4 confirmada).
- **ef3**: blocos maiores reduzem as leituras da encadeada (∝ 1/B) e o custo de localizar, mas aumentam a fragmentação interna.
- **ef6**: as duas espalham os arquivos da mesma forma (mesma regra do menor bloco livre); só a encadeada paga leituras para remover.
- **ef7**: cada byte de ponteiro tira espaço útil da encadeada (99,22% → 98,04% de p = 2 a p = 8); a FAT não muda.

## Decisões e limitações

- **Remoção na encadeada = n − 1 leituras**: para achar o próximo bloco é preciso ler o ponteiro do atual, o último não precisa ser lido, pois n sai do tamanho.
  O custo é contabilizado em `leituras_remocao`, separado das leituras do comando `ler`, para não alterar a métrica "leituras por acesso".
- **Alocação em uma varredura**: depois de ocupar o bloco x não existe bloco livre abaixo de x, então a busca continua de x + 1. O resultado é igual a chamar `disco_menor_livre` n vezes; o teste de estresse confere isso.
- **O custo é medido em leituras de disco, não em tempo de CPU**: o tempo do simulador mediria a implementação, não o mecanismo, e quebraria a reprodutibilidade byte a byte.

