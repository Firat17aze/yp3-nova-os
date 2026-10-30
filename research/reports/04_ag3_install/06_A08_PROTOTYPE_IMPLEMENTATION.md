# 06 — A-08: IMPLEMENTAÇÃO DO PROTÓTIPO

Arquivos: `source_experimental/fw/port.c` (editado só na região A-08; resto idêntico à AG2), `source_experimental/fw/port.c.orig` (cópia AG2), patch `patches/01_fw_port_a08_single_owner.patch` (271 linhas de diff). **Experimental, não instalável; nenhum `update.up` gerado.**

## Mudanças (diff mínimo e rastreável)
1. Removido `static volatile uint8_t lvgl_busy` (`.bss`). Macros `render_inflight`/`timer_iterator_inflight` renomeadas para `stock_handler_running`/`stock_timer_iterating`, usadas **só** no gate da inserção.
2. `struct st` em `.noinit` agora é `{magic, pump, state(8b), reentry(8b)}` (saíram `active`/`parked`; entrou máquina de estados).
3. `start()`: `void`→`int` (0/-1); falhas fazem `lv_deinit()` e voltam a stock sem tocar em `st`.
4. Novas `nova_lifecycle_startup()`/`nova_lifecycle_teardown()` (só ViewTask).
5. `nova_exit()`: só arma `PENDING_EXIT` (não libera no contexto do chamador).
6. `pump()`: máquina de estados; caminho ACTIVE sem as checagens de inanição; guarda de reentrância local da ViewTask.
7. `nova_page_process()`: validação de boot (magic/range-SRAM/`cb==pump`/state), encaminhamento quando PARKED, inserção única guardada + `DMB`, e `state=PENDING_START`. Nenhuma outra chamada LVGL na PreTask.

Inserção guardada (trecho real):
```c
if (!st.pump) {
    if (stock_handler_running || stock_timer_iterating) return;  /* ViewTask mid-handler: defer */
    st.pump = sl_lv_timer_create(pump, 20, NULL);
    dmb();
    if (!st.pump) { sl_page10_process(msg); return; }
}
st.state = NOVA_PENDING_START; dmb();
```

## Build ARM (PROVEN_BINARY) — `logs/arm_build_evidence.txt`
Toolchain: `arm-none-eabi-gcc 14.2`, mesmas flags do Makefile AG2, linkado contra `libnova.a`+`liblvgl.a` da AG2 (read-only) e `nova_fw.ld`.
```
compile port.o: OK            link nova_fw.elf: OK
undefined symbols: NENHUM     (nova_key_translate_stock e demais resolvidos)
lvgl_busy: REMOVED            st: 0086ebb4 (.noinit)
text 249284 (AG2 249076, +208 B)   data 120 (=)   bss 15176 (AG2 15180, -4 B)   .noinit 12 (=)
dmb no binário: 2 ocorrências
```
RAM líquida ≈ **−4 B**; flash **+208 B**. Sem símbolos não resolvidos (resposta à Questão 7: compila em ARM real).

## Reprodutibilidade
```
AG2=.../YP3-NOVA-AG2-INTEGRATED/source ; ART=.../YP3-NOVA-AG2-INTEGRATED/artifacts
arm-none-eabi-gcc <flags do Makefile> -c source_experimental/fw/port.c -o build/port.o
arm-none-eabi-gcc <flags> -nostartfiles --specs=nano.specs --specs=nosys.specs \
   -T source_experimental/fw/nova_fw.ld -Wl,--gc-sections \
   -o build/nova_fw.elf build/port.o $ART/libnova.a $ART/liblvgl.a
arm-none-eabi-nm -u build/nova_fw.elf     # vazio
```
Artefatos preservados em `reports/build_artifacts/` (`port.o`, `nova_fw.elf`, `nova_fw.map`).

## Limites do protótipo
- Não liga `lib_open`/UI reais em host; a prova funcional/concorrência é em modelo host (`07`) + build ARM.
- Não foi gerado pacote instalável nem tocado o dispositivo.
- O resíduo de bancada (TOCTOU da inserção em dois núcleos; pilha; cor; clock) permanece — ver `08` e `18`.
