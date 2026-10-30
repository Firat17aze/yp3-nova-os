# 05 — A-08: MÁQUINA DE ESTADOS DO CICLO DE VIDA

Estado em `.noinit` (sobrevive a `crt_init`): `{ uint32_t magic; void *pump; volatile uint8_t state; uint8_t reentry; }` (12 B alinhados). `state ∈ {OFF=0, PENDING_START=1, ACTIVE=2, PENDING_EXIT=3, PARKED=4}`.

## Diagrama
```
        PreTask (contexto 0)                 ViewTask (contexto 2, dentro de pump)
   [*] --> OFF
   OFF --(página 10 + insere timer + DMB)--> PENDING_START
   PENDING_START --(pump: página!=10)----------------------> OFF           (cancelado no bootstrap)
   PENDING_START --(pump: crt_init; start()==0; página==10)-> ACTIVE
   PENDING_START --(pump: start()!=0)----------------------> PARKED        (rollback a stock)
   ACTIVE        --(pump: nova_exit via UI)-----------------> PENDING_EXIT  (só arma)
   ACTIVE        --(pump a cada 20ms)----------------------> ACTIVE         (tick+handler+ui)
   PENDING_EXIT  --(pump: teardown)------------------------> PARKED
   PARKED        --(pump: página!=10)----------------------> OFF
   PARKED        --(PreTask: msg)--> encaminha a sl_page10_process (stock)
   (qualquer)    --(PreTask: magic/pump/range inválidos)---> reset -> OFF
```

## Transições e quem as executa (invariante de contexto)
| De → Para | Executor | Ação | Observações de segurança |
|---|---|---|---|
| OFF→PENDING_START | **PreTask** | `strb state` + inserção única guardada do timer + `DMB` | única escrita cross-context; 8-bit atômico |
| PENDING_START→{ACTIVE,PARKED,OFF} | **ViewTask** | `crt_init`+`start` | decide após `start()`; `ACTIVE` só se página==10 |
| ACTIVE→ACTIVE | ViewTask | `tick`/`lv_timer_handler`/`nova_ui_process` | sem checagens de inanição |
| ACTIVE→PENDING_EXIT | ViewTask (UI) | `nova_exit` só marca | teardown adiado ao próximo tick (não libera dentro da UI) |
| PENDING_EXIT→PARKED | ViewTask | `teardown` (free heap, f_close, invalidate, unpause) | dono único → sem UAF concorrente |
| PARKED→OFF | ViewTask | detecta saída da página 10 | |
| PARKED + msg | PreTask | `sl_page10_process` (stock) | |

## Reset frio vs. quente, resíduo `.noinit`
- Assinatura/validação: `magic==ST_MAGIC` **e** `NOVA_IN_SRAM(pump)` **e** `*(pump+8)==pump` **e** `state<=PARKED`. Falha em qualquer → `memset(&st,0)`, `magic=ST_MAGIC`, `state=OFF`. 
- Diferencia resíduo de pedido válido: o timer stock vive na `.bss` stock (zerada no boot frio) → `*(pump+8)` de um boot anterior falha a checagem. `NOVA_IN_SRAM` rejeita ponteiro selvagem **antes** de qualquer deref (fecha o contraexemplo `.noinit` da SECURITY-A08).
- Reset parcial: se `start()` falhar, vai a PARKED; o timer dormente só verifica estado e retorna (custo desprezível). Reentrada posterior refaz `crt_init`+`start`.

## Regras honradas (da operação)
- Sem busy-wait infinito; sem bloquear tarefa de alta prioridade esperando outra. 
- Não se destrói um timer em execução: o timer é apenas desarmado via estado (nunca removido da lista enquanto possa estar executando a própria callback). 
- `lv_timer_handler()` da NOVA (`0xDB794C`) **não** é o handler stock (`0xD590B4`) — sem recursão no handler stock. 
- `volatile` não é tratado como prova de sincronização; a única publicação cross-context usa `DMB` + ordenação `state` depois do nó.
- Não se desabilitam interrupções.

## Cobertura de ciclo de vida (checklist da operação)
primeiro boot ✓ · reset quente ✓ (validação `.noinit`) · entrada ✓ · entrada duplicada ✓ (idempotente: `state!=OFF`→return) · init incompleta ✓ (`start()!=0`→PARKED) · falha de alocação ✓ (timer ou `start`) · falha display/input ✓ (`start` faz `lv_deinit` e volta a stock) · falha de criar timer ✓ (fica stock) · tecla durante bootstrap ✓ (ignorada até ACTIVE; NOVA indev assume depois) · saída durante bootstrap ✓ (cancelamento → OFF) · suspensão/retomada ✓ (pump pausa quando não-ACTIVE) · encerramento ✓ · cancelamento pendente ✓ · destruição de objetos — parcial (buffers reusados; ver 08) · timer atrasado ✓ (checa estado) · reentrada ✓ · retorno ao stock ✓.
