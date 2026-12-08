# Resumo - lista encadeada x FAT

Configuração base: B = 512, p = 4, N = 65536 (32 MiB), 1000 tentativas de 1K a 128K (uniforme), prob_remocao = 0,4. n = 10 sementes. Formato: média ± desvio [IC 95%].

| Métrica | Lista encadeada | FAT |
|---|---|---|
| Ocupação (%) | 99.74 ± 0.15 [99.63; 99.85] | 99.81 ± 0.16 [99.69; 99.92] |
| Arquivos criados | 926.10 ± 17.84 [913.34; 938.86] | 928.70 ± 16.45 [916.94; 940.46] |
| Falhas por falta de espaço | 73.90 ± 17.84 [61.14; 86.66] | 71.30 ± 16.45 [59.54; 83.06] |
| Falhas por fragmentação externa | 0.00 ± 0.00 [0.00; 0.00] | 0.00 ± 0.00 [0.00; 0.00] |
| Fragmentação interna (KB) | 128.20 ± 2.39 [126.50; 129.91] | 131.87 ± 3.08 [129.67; 134.07] |
| Disco p/ localizar (KB) | 255.34 ± 0.39 [255.06; 255.61] | 0.00 ± 0.00 [0.00; 0.00] |
| Memória p/ localizar (KB) | 0.00 ± 0.00 [0.00; 0.00] | 256.00 ± 0.00 [256.00; 256.00] |
| Espalhamento médio (trechos) | 1.74 ± 0.03 [1.72; 1.76] | 1.74 ± 0.03 [1.72; 1.76] |
| Espalhamento máximo | 6.90 ± 0.74 [6.37; 7.43] | 7.20 ± 0.92 [6.54; 7.86] |
| Leituras por acesso aleatório | 63.49 ± 2.93 [61.40; 65.58] | 1.00 ± 0.00 [1.00; 1.00] |
| Leituras por remoção | 128.97 ± 3.48 [126.49; 131.46] | 0.00 ± 0.00 [0.00; 0.00] |
| Eficiência (%) | 98.83 ± 0.01 [98.82; 98.83] | 99.60 ± 0.01 [99.59; 99.60] |

## Previsões do relatório (seção 'Previsões a serem confrontadas')

- **Previsão 4** (memória da FAT ∝ N): inclinação log-log = 1.000 (1 = proporcional). CONFIRMADA.
- **Previsão 5** (leitura da encadeada cresce com a posição; FAT constante): encadeada = 1.000·k + 1.000 (esperado 1·k + 1); FAT entre 1 e 1 leitura(s). CONFIRMADA.
- **Previsão 1** (só a contígua falha por fragmentação externa): falhas_frag = 0 em 680 execuções de encadeada/FAT. CONFIRMADA.
- **Observação**: com o disco a 6% os ponteiros da encadeada custam 14 KB, contra 256 KB da FAT; com o disco cheio os dois se aproximam de N·p. A FAT paga sempre e em RAM; a encadeada paga por bloco usado e no disco (e em leituras).
