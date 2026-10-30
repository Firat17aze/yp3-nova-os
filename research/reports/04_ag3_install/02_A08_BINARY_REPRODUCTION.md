# 02 — A-08: REPRODUÇÃO BINÁRIA INDEPENDENTE

Ferramentas: emulação Unicorn 2.1.4 dos **bytes reais** (`tests/emu_a08_ag2.py`, log `logs/emu_a08_ag2.json`, exit 0) + disassembly próprio do ELF entregue e do dump stock. Nenhuma execução física.

## A08-01 — a guarda `lvgl_busy` é apagada por `crt_init()` (CONFIRMED, PROVEN_BINARY)
Símbolos do ELF entregue (`nova_fw.nm`): `_sbss=0086B078`, `lvgl_busy=0086D8A4`, `_ebss=0086EBB8` → `lvgl_busy` ∈ `.bss` estritamente.

Disassembly de `nova_page_process` (`objdump` do ELF entregue):
```
da406a: f88b 7000  strb.w r7,[fp]        ; lvgl_busy = 1   (fp = 0x86D8A4)
da406e: bl memcpy                         ; .data init
da407a: bl memset                         ; memset(_sbss,0, _ebss-_sbss)  -> ZERA lvgl_busy
da4084: strb r7,[r5,#8]                    ; st.active = 1 (AG2)
```
Emulação executando de `0xDA404E` com `crt_init`/`memset` REAIS:
```
busy_after_store (da406e) = 1
busy_after_bss_memset (da407e) = 0     => guarda destruída dentro do start()
```
`reproduced: true`. A guarda não protege nada durante `start()`.

## A08-02 — `pump()` não progride dentro do handler stock (CONFIRMED, PROVEN_BINARY)
ROM `lv_timer_handler` em `0xD590B4` (dump stock): grava `already_running` (`0x00823E9D`←1 em `0xD590C6`) e `_lv_timer_act` (`0x0081D2D0`, em `0xD59108`) e os mantém **durante** a chamada do callback em `0xD59170`.

`pump` do ELF entregue:
```
da49d0: ldrb r3,[r3,#157]  ; lê 0x00823E9D (already_running)
da49d6: bne  da4a46         ; !=0 -> RETORNA
da49da: ldr  r3,[r3,#720]  ; lê 0x0081D2D0 (timer_act)
da49e0: bne  da4a46         ; !=NULL -> RETORNA
```
Emulação chamando `pump` (0xDA49B4) e observando se alcança o `lv_timer_handler` da NOVA (`0xDB794C`):
```
both_active (ambos set)      -> reached = false   (inanição)
already_running_only         -> reached = false
timer_act_only               -> reached = false
control_both_zero            -> reached = true     (progride só fora do handler)
```
`reproduced: true`. No caminho periódico stock real, ambos os marcadores estão sempre ativos → 100% de inanição, como a AG2.

## Contexto de execução (PROVEN_BINARY / INFERRED) — correção de premissa
`0x804EDC`: `ldr r3,=0x4000000C; ldr r0,[r3]; and r0,#1; bx lr` — lê um **id de contexto/núcleo**. Usado para:
- selecionar o escalonador (`0x80CD04`: coreid≠0 → `0x80DAE0`; senão `0xB548`) — PROVEN_BINARY;
- indexar o **mailbox de hardware** `0x40070000` em send/recv (`0x80CED8`/`0x80CEA4`, `(coreid+2)<<5`) — PROVEN_BINARY.

`task_create` (`0xD6ACAC`) ramifica por `cfg[0]` (tipo): tipo 0 → `0xCF7AD4` (tarefa local); tipo 1 → `0xCF76EC` → `0xCF77DC: movs r0,#2; bl 0x80D580` (**inicia/sinaliza contexto 2**). ViewTask tem tipo=1 (`task_inventory.json`), PreTask tipo=0.

Conclusões:
- PROVEN_BINARY: há dois contextos de execução selecionados por `0x4000000C`, com mailbox de hardware; ViewTask é criada como tarefa do contexto 2; PreTask no contexto 0.
- INFERRED: os dois contextos são dois núcleos executando em paralelo real (AMP). Alternativa não descartada offline: um núcleo com dois domínios de escalonamento.
- **REFUTED/UNVERIFIED**: a afirmação da SECURITY-A08 de que "não existem múltiplos núcleos executando simultaneamente" e de que o registrador de núcleo "sequer existe". O endereço que ela probou (`0x40000024`) difere do real (`0x4000000C`).

Impacto em A-08: paralelo ou preemptivo, a concorrência PreTask↔ViewTask é real; a arquitetura Single-Owner continua correta e **a inserção única do timer exige barreira de memória (DMB)** — tratada no protótipo (`03`,`06`).

## Reprodutibilidade
```
python -B tests/emu_a08_ag2.py        # exit 0; logs/emu_a08_ag2.json
python -B tools/sldis.py D590B4 D59180
python -B tools/task_inventory.py      # evidence/task_inventory.json
```
