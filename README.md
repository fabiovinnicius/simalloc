Simulador de disco em linha de comando que compara, sob as mesmas condições, quatro mecanismos de alocação de arquivos: contígua (first, best e worst fit, com compactação), lista encadeada, FAT e i-nodes. Mede fragmentação, espaço e memória gastos e leituras por acesso, com cargas reproduzíveis por semente.

## Equipe

- Fábio Vinnicius Silva Sousa
- João Felipe Galdino de Lima
- Maykon Jordson Barbosa Ribeiro
- Samir Herculano de Sousa

## Mecanismos simulados

| Mecanismo | Ideia | Custo principal |
|---|---|---|
| Contígua | Cada arquivo ocupa blocos vizinhos | Fragmentação externa: o espaço livre vira buracos que, isoladamente, podem ser pequenos demais |
| Lista encadeada | Cada bloco guarda o número do próximo | Acesso aleatório lento; parte do bloco vai para o ponteiro |
| FAT | Os ponteiros ficam numa tabela na memória | A tabela ocupa memória proporcional ao tamanho do disco |
| I-nodes | D endereços diretos, um indireto simples e um indireto duplo | Os blocos indiretos ocupam disco e custam leituras extras |

Variações: a contígua aceita as políticas `first`, `best` e `worst`, e a compactação pode ser ligada ou desligada. Os blocos livres são controlados por **mapa de bits** nos quatro mecanismos.

## Estrutura do repositório *(sugestão, a confirmar)*

```
alocadisk/
├── src/            código do simulador
├── setups/         arquivos de setup (inclui o caso de teste do enunciado)
├── tests/          testes com resultados esperados
├── experimentos/   scripts e dados dos experimentos
├── docs/           slides, relatório e registro de mudanças
└── README.md
```
