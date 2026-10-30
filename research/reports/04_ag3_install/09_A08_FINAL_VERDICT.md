# 09 — A-08: VEREDITO FINAL

## Classificação: **PARTIAL_MITIGATION** (protótipo: EXPERIMENTAL_PASS em host + build ARM)
Não classifico como `OFFLINE_RESOLVED_WITH_EVIDENCE` porque a constituição do projeto proíbe declarar resolução de execução física com base em modelo, e resta um resíduo (TOCTOU da inserção única em dois núcleos; margem de pilha; drenagem de DMA) que só bancada fecha.

## O que ficou PROVADO
- **A08-01 e A08-02 reproduzidos nos bytes reais** (Unicorn; `02`). CONFIRMED.
- Premissa "uniprocessador" dos agentes anteriores **REFUTED** (dois contextos + mailbox HW; `02`).
- Protótipo Single-Owner-on-ViewTask **compila e linka em ARM real sem símbolos indefinidos**, elimina `lvgl_busy`, põe o estado em `.noinit`, custa +208 B flash / −4 B RAM (`06`,`08`).
- Contrato demonstrado em host: `pump` progride; nenhum LVGL na PreTask (exceto a inserção sancionada); ACTIVE nunca na página errada; ponteiro residual rejeitado; teardown no dono. **5/5 mutações adversariais detectadas; baseline limpo** (`07`).

## O que NÃO está provado (honesto)
- Que os dois contextos são dois núcleos físicos em paralelo (INFERRED) — não muda a correção do design, muda a necessidade do `DMB`.
- Ausência de corrida na inserção única sob paralelismo real (TOCTOU de uma-vez) — bancada.
- Margem de pilha, cor RGB565, clock, drenagem de DMA — bancada.

## Menor conjunto de mudanças que corrige A-08 (resposta à Questão 1)
1. `lvgl_busy` → máquina de estados de 8 bits em `.noinit`.
2. Remover `render_inflight`/`timer_iterator_inflight` do `pump`.
3. PreTask vira sinalizador puro (`state=PENDING_START`) + **uma** inserção de timer guardada por `already_running||timer_act` + `DMB`.
4. `crt_init`/`start`/teardown movidos para o `pump` (ViewTask); `start()` retorna status; `nova_exit` só arma `PENDING_EXIT`.
5. Validação de boot do `.noinit` (magic + range SRAM + `cb==pump` + `state` em faixa) antes de qualquer deref.

Essas cinco mudanças estão no patch `patches/01_fw_port_a08_single_owner.patch` e compilam em ARM.

## Condição de parada aplicável?
Nenhuma linha foi abandonada por depender de API inexistente, bootloader físico ou enfraquecimento de invariante. A única hipótese refutada (bootstrap por callback stock preexistente / fila como canal de callback NOVA arbitrário) foi documentada e substituída pela inserção única comprovada. A-08 **pode** ser mitigado por software ao ponto demonstrado; o restante é físico e está isolado e declarado.
