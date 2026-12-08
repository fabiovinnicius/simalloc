# SimAlloc

SimAlloc é um simulador experimental de alocação de arquivos em disco, desenvolvido em C, com uma infraestrutura para executar cargas reproduzíveis e comparar mecanismos de alocação por métricas de espaço, fragmentação e custo de acesso.

## Equipe

- Fábio Vinnicius Silva Sousa
- João Felipe Galdino de Lima
- Maykon Jordson Barbosa Ribeiro
- Samir Herculano de Sousa

## Objetivos

- Simular operações de criação, remoção e leitura de arquivos.
- Representar o disco como um conjunto de blocos e acompanhar sua ocupação.
- Comparar políticas de alocação contígua: First Fit, Best Fit e Worst Fit.
- Avaliar o efeito da compactação após falhas por fragmentação externa.
- Preparar uma comparação comum entre alocação contígua, lista encadeada, FAT e i-nodes.
- Coletar métricas em CSV e produzir gráficos agregados por semente.

## Estado de implementação

| Componente | Situação observada no repositório |
|---|---|
| Modelo de disco (`src/disco.c/.h`) | Implementado: vetor de blocos, mapa de bits, tipos de bloco, busca de livres, resumo de buracos e mapa textual |
| Alocação contígua (`src/contigua.c/.h`) | Implementada: criação, remoção, leitura, First/Best/Worst Fit, compactação e estatísticas |
| Lista encadeada | Existe modelo provisório em `experimentos/provisorio/`; não há `src/encadeada.c` |
| FAT | Existe modelo provisório em `experimentos/provisorio/`; não há `src/fat.c` |
| i-nodes | Existe modelo provisório em `experimentos/provisorio/`; não há `src/inode.c` |
| Carga reproduzível | Implementada em `experimentos/carga.c/.h`, com gerador próprio baseado em splitmix64 |
| Métricas e CSV | Implementados em `experimentos/metricas.c/.h` |
| Adaptador experimental | Implementado em `experimentos/adaptador_sim.c`, com seleção automática entre fonte real e provisória |
| Verificação dos resultados | Implementada em `experimentos/verificar.py` |
| Geração de gráficos | Implementada em `experimentos/graficos.py` |
| Testes automatizados | `tests/test_contigua.c` e `experimentos/teste_adaptador.c` |
| Aplicação/CLI geral e setups | Não aparecem no snapshot disponibilizado |

## Mecanismos modelados

### Alocação contígua

Cada arquivo ocupa uma sequência de blocos consecutivos. Para tamanho de arquivo `T` e bloco de `B` bytes, são necessários `ceil(T/B)` blocos. A escolha do trecho livre é feita por uma das políticas:

- **First Fit:** primeiro trecho livre que comporta o arquivo.
- **Best Fit:** menor trecho suficiente.
- **Worst Fit:** maior trecho disponível.

A compactação, quando habilitada, é acionada após uma falha por fragmentação externa. Os arquivos são deslocados para o início do disco, preservando sua ordem; a quantidade de blocos movidos é contabilizada.

## Métricas coletadas

A infraestrutura calcula, entre outras:

- ocupação e quantidade de blocos usados (dados e indiretos);
- tentativas, criações bem-sucedidas e falhas por falta de espaço ou fragmentação externa;
- ocupação na primeira falha de cada tipo;
- quantidade de buracos livres e tamanho do maior buraco;
- fragmentação interna em bytes;
- espaço auxiliar em disco para ponteiros e blocos indiretos;
- memória auxiliar para estruturas de localização;
- espalhamento médio e máximo dos arquivos;
- média de leituras para acessos aleatórios;
- blocos movidos pela compactação;
- eficiência entre bytes de conteúdo e bytes ocupados.

As leituras aleatórias são amostradas em 200 pares arquivo/offset, com gerador derivado da semente da carga.

## Estrutura do repositório

```text
simalloc-main
├── src/
├── tests/
├── experimentos/
├── docs/
└── README.md
```

## Compilação e testes

É necessário um compilador C compatível com C99 e GNU Make. Para a etapa de gráficos/verificação, também são necessários Python 3, `pandas`, `matplotlib` e `numpy`.

No Linux:

```bash
sudo apt install build-essential python3 python3-pip
python3 -m pip install pandas matplotlib numpy
cd experimentos
make teste
```

No Windows, com MinGW e `mingw32-make`:

```powershell
cd experimentos
mingw32-make teste CC=gcc
```

O alvo `teste` compila o executável experimental e o teste do adaptador, executa a demonstração, roda os experimentos rápidos com cinco sementes, verifica o CSV e gera gráficos em `graficos_teste/`. Ele aceita modelos provisórios, portanto seus resultados dos mecanismos ainda não implementados são apenas testes de integração.

### Execução completa

```bash
cd experimentos
make completo
```

Esse alvo requer dez sementes e as quatro implementações reais. O Makefile detecta a ausência de `src/encadeada.c`, `src/fat.c` ou `src/inode.c`; se algum arquivo estiver ausente, a execução completa não deve ser considerada concluída. Quando todas as implementações existirem, o alvo gera `resultados.csv`, valida dez sementes por configuração e produz `graficos/`.

Outros alvos:

```bash
make graficos  # recria os gráficos a partir de resultados.csv
make clean     # remove executáveis e artefatos de teste indicados no Makefile
```

## Desenho dos experimentos

O programa `experimentos.c` contempla quatro famílias de experimentos:

1. **Política:** combina First/Best/Worst Fit, compactação ligada/desligada e probabilidades de remoção de 0,1 a 0,6.
2. **Tamanho do bloco:** 256, 512, 1024, 2048 e 4096 bytes, mantendo o tamanho total do disco em bytes.
3. **Carga:** distribuições de tamanho e quantidade de endereços diretos dos i-nodes (`D=4` e `D=12`).
4. **Tamanho do disco:** avalia o crescimento das estruturas de localização da FAT e dos i-nodes.

A carga é gerada uma vez por semente e reaplicada aos mecanismos, permitindo comparação sob as mesmas operações. O padrão é dez sementes; o alvo de teste usa cinco.

## Dados já versionados e limitações

- `experimentos/teste.csv`: execução de teste com cinco sementes. Neste arquivo, as linhas de `contigua` estão marcadas como `real`; as linhas de `encadeada`, `fat` e `inode` estão marcadas como `provisorio`.
- `experimentos/resultados_parcial.csv`: conjunto parcial da alocação contígua com dez sementes; não contém resultados dos outros três mecanismos.
- `experimentos/graficos_teste/` e `experimentos/graficos_parcial/`: imagens geradas em etapas de teste/parciais. Não equivalem ao conjunto final de gráficos de uma execução completa.

## Documentação

O relatório técnico em LaTeX está em [`docs/SimAlloc - Report.tex`](docs/SimAlloc%20-%20Report.tex). Ele descreve o modelo, as métricas, a metodologia e os resultados que podem ser sustentados pelos dados disponíveis, destacando as limitações do estágio atual.
