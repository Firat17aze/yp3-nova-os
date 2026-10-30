# 04 — A-08: DECISÃO DE ARQUITETURA

## Alternativas avaliadas independentemente
Para cada uma: quem executa primeiro, quem cria o agendamento, qual contexto, quando ocorre `crt_init`, concorrência com LVGL stock, custo, e evidência faltante.

### A — Single-Owner com bootstrap por callback stock preexistente
Esperava um callback stock que já rodasse na ViewTask e pudesse hospedar a NOVA. **Rejeitada**: o único callback NOVA na ViewTask é o próprio `pump` (que precisa ser inserido). Não há callback stock preexistente que chame código NOVA. Evidência: `03`.

### B — Single-Owner com mailbox/evento RTOS comprovado
Postar um evento na fila da ViewTask para disparar o bootstrap. A fila existe e a ViewTask a drena, mas o executor despacha **mensagens stock**, não callbacks NOVA arbitrários (`0xD242B4`/`0xD23E50`). Usar isso exigiria forjar uma mensagem stock que roteie para NOVA — e esse roteamento só existe via dispatcher na PreTask. **Rejeitada como bootstrap puro** (dependência não comprovada da ABI do objeto-mensagem). INFERRED.

### C — Transferência explícita de propriedade com handshake
PreTask inicializa e "entrega" à ViewTask. **Rejeitada**: qualquer init de LVGL na PreTask reintroduz A08 (a ViewTask pode iterar a lista durante o init). É exatamente o defeito da AG2.

### D — Exclusão mútua por primitiva realmente disponível
Spinlock `LDREXB/STREXB` ou `PRIMASK`. **Rejeitada como mecanismo principal**: `PRIMASK` durante `lib_open`/FatFs/render causaria jitter inaceitável no DMA de áudio; spinlock em RTOS com preempção causa inversão de prioridade/starvation (concordo com a SECURITY-A08 nesse ponto). Uso **mínimo** de `DMB` apenas para publicar o nó do timer na inserção única — aceitável (microssegundos, sem desabilitar IRQ).

### E — Divisão controle/apresentação com fila de mensagens
PreTask só sinaliza; ViewTask apresenta. **Adotada como princípio.** A sinalização é um `strb` de 8 bits em `.noinit` (atômico no Cortex-M). A "fila" degenera para um único bit de estado + a inserção única do timer, porque é o mínimo comprovado (ver B).

### F — Outra solução inferida
Considerei registrar o timer estaticamente (nó pré-alocado) para evitar `lv_timer_create`; mas **linkar** o nó ainda muta a lista, então não elimina a ação cross-task. Sem ganho.

## Decisão: Single-Owner-on-ViewTask (E), com D (DMB) só na inserção
Regras mandatórias do projeto:
1. **PreTask nunca** chama `lv_init`, registros, UI ou teardown. Sua única ação LVGL é a inserção única e guardada do timer `pump`.
2. Todo o ciclo de vida (`crt_init`, `start`, `pump`, teardown) roda **exclusivamente na ViewTask**, dirigido por uma máquina de estados de 8 bits em `.noinit`.
3. As checagens `render_inflight`/`timer_iterator_inflight` **saem do `pump`** (causavam A08-02); passam a servir só como *gate* da inserção única na PreTask.
4. Estado em `.noinit` (imune ao `crt_init`), com validação de boot (magic + `pump.cb==pump` + range SRAM + `state` em faixa) — fecha A08-01 e o ponteiro residual.

## Por que resolve os dois defeitos (comparado à AG2)
| Defeito AG2 | Causa | Correção |
|---|---|---|
| A08-01 | guarda em `.bss` zerada por `crt_init`; `active=1` antes de `start()` concluir, na PreTask | estado em `.noinit`; `crt_init`+`start` na ViewTask; `ACTIVE` publicado só após `start()` ok no mesmo contexto dono |
| A08-02 | `pump` lê flags do handler stock sempre ativas | remoção das checagens do `pump`; dono único dispensa-as |
| corrida de init | init de LVGL na PreTask concorrente com iteração da ViewTask | **nenhum** LVGL na PreTask exceto a inserção guardada+DMB |
| teardown UAF | `nova_exit` libera no contexto do chamador | teardown só na ViewTask (dono); `nova_exit` apenas arma `PENDING_EXIT` |
| cancelamento no bootstrap | publicava ACTIVE na página errada | `startup` verifica `STOCK_PAGE_ID==10` antes de publicar ACTIVE |
| ponteiro `.noinit` residual | deref sem validação | range-check SRAM + `cb==pump` antes de qualquer deref |

## Custo (PROVEN_BINARY — build ARM)
Flash `.text` +208 B (249076→249284). RAM: `.bss` −4 B (15180→15176), `.noinit` 12 B (igual) → **RAM líquida ≈ −4 B**. Dentro do orçamento (5180 B livres no perfil). Sem novos símbolos indefinidos.

## Evidência faltante (declarada)
- Execução em dois núcleos reais da inserção guardada (TOCTOU de uma-vez) — bancada.
- Margem de pilha da ViewTask sob chamadas aninhadas da ROM — bancada.
- Ordem de bytes RGB565 / clock DWT — não afetam A-08 (afetam cor/velocidade).
