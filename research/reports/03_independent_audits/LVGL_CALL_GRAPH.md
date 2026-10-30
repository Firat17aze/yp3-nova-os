# YP3 NOVA OS — Operação A-08: Grafo de Chamadas e Ciclo de Vida LVGL

**Agente de Segurança 01 — Análise Adversarial de Firmware**  
**Alvo:** YP3 NOVA OS / SmartLink SL6801 (ARMv7-M / Cortex-M4)  
**Workspace:** `<workspace>/YP3-NOVA-SECURITY-A08`

---

## 1. Grafo de Chamadas Completo

### 1.1. Fluxo de Inicialização e Entrada (PreTask — Task 11)

```mermaid
flowchart TD
    subgraph PreTask["Contexto: PreTask (Task ID 11, Stack 0x800)"]
        A["FUN_00cf8100 (Loop de Eventos)"] --> B["FUN_00d7dade (Recv da Fila +0x28)"]
        B --> C["FUN_00d0ed0c (Dispatcher de Páginas)"]
        C --> D["Switch de Páginas (0x00D0EF64)"]
        D -->|case 10: RECORDER_PAGE| E["0x00D0F0E6: Hook de Entrada"]
        E --> F["nova_page_process(msg) [fw/port.c:588]"]
        
        F --> G{"st.magic != ST_MAGIC || !st.pump?"}
        G -->|Sim| H["memset(&st, 0) + st.magic = ST_MAGIC"]
        G -->|Não| I{"st.parked?"}
        I -->|Sim| J["sl_page10_process(msg) [0x00D01729]"]
        I -->|Não| K{"render_inflight || timer_iterator_inflight || lvgl_busy?"}
        K -->|Sim| L["RETURN IMEDIATO (Mensagem Descartada!)"]
        K -->|Não| M{"!st.active?"}
        M -->|Sim| N["lvgl_busy = 1 [port.c:603]"]
        N --> O["crt_init() [port.c:604]"]
        O -->|FALHA GRAVE: zera .bss| P["lvgl_busy = 0! (Perda da Guarda)"]
        P --> Q["st.active = 1 [port.c:605]"]
        Q --> R["start() [port.c:606]"]
        
        subgraph StartSequence["Sequência start() [port.c:492]"]
            R --> S1["stock_gui_pause(1) [port.c:499]"]
            S1 --> S2["sl_dwt_ctrl |= 1"]
            S2 --> S3["lv_init() [NOVA LVGL Core: 0x00DAAB00]"]
            S3 --> S4["lv_disp_draw_buf_init(&buf, b1, NULL, 2560)"]
            S4 --> S5["lv_disp_drv_register(&disp)"]
            S5 --> S6["lv_indev_drv_register(&kp)"]
            S6 --> S7["lv_group_create() & lv_group_set_default()"]
            S7 --> S8["lib_open() [FatFs, sl_malloc, nova_lib_build_stream]"]
            S8 --> S9["nova_ui_init(&app) [Cria Telas, Objetos, Estilos]"]
        end
        
        S9 --> T{"st.pump configurado?"}
        T -->|Não| U["sl_lv_timer_create(pump, 20, NULL) [0x00D59020]"]
        U --> V["lvgl_busy = 0 [port.c:620]"]
    end
```

---

### 1.2. Fluxo Periódico de UI e Renderização (ViewTask — Task 3)

```mermaid
flowchart TD
    subgraph ViewTask["Contexto: ViewTask (Task ID 3, Stack 0x1000)"]
        W["FUN_00cf8210 (Loop Gráfico Stock)"] --> X["0x00D590B4: lv_timer_handler (Stock LVGL)"]
        
        subgraph StockTimerHandler["lv_timer_handler do Stock (0x00D590B4)"]
            X --> Y1["strb 1, [0x00823E9D] (already_running = 1)"]
            Y1 --> Y2["_lv_timer_act = head(_lv_timer_ll) em 0x0081D2D0"]
            Y2 --> Y3["Itera Timers: lv_timer_exec(timer)"]
            Y3 -->|timer == st.pump| Y4["timer->timer_cb(timer) -> pump(timer)"]
        end
        
        subgraph PumpExecution["pump(void *timer) [fw/port.c:574]"]
            Y4 --> Z1{"st.parked && PAGE != 10?"}
            Z1 -->|Sim| Z2["st.parked = 0"]
            Z1 -->|Não| Z3{"!st.active?"}
            Z3 -->|Sim| Z4["RETURN"]
            Z3 -->|Não| Z5{"render_inflight || timer_iterator_inflight?"}
            Z5 -->|FALHA GRAVE: Stock flags são 1 e != NULL| Z6["RETURN IMEDIATO! (100% de Inanição em AG2)"]
            Z5 -->|Se ignorado| Z7{"lvgl_busy?"}
            Z7 -->|Sim| Z8["RETURN"]
            Z7 -->|Não| Z9["lvgl_busy = 1"]
            Z9 --> ZA["tick() [DWT -> lv_tick_inc]"]
            ZA --> ZB["lv_timer_handler() [NOVA LVGL Core: 0x00DB794C]"]
            
            subgraph NovaLVGLHandler["lv_timer_handler (NOVA)"]
                ZB --> NC1["_lv_disp_refr_timer"]
                NC1 --> NC2["flush_cb [port.c:64] -> sl_lcd_write [0x00D637AA]"]
                ZB --> NC3["indev_read_timer"]
                NC3 --> NC4["keypad_read [port.c:80] -> sl_key_read [0x00D21110]"]
            end
            
            ZB --> ZD["nova_ui_process() [ui/nova_ui.c]"]
            ZD --> ZE["volume_flush(0)"]
            ZE --> ZF["lvgl_busy = 0"]
        end
    end
```

---

## 2. Inventário de Criação e Destruição de Objetos

### 2.1. Onde os Objetos são Criados

1. **Objetos LVGL (Widgets, Estilos, Grupos):**
   * Criados em `nova_ui_init(&app)` (`src/ui/nova_ui.c`) e subfunções `scr_*_init()`.
   * **Contexto de Criação:** **PreTask** (durante `start()`).
   * **Alocação de Memória:** Realizada pelo alocador TLSF interno do LVGL (`lv_mem_alloc`).
   * **Pool de Memória:** Faixa física `[0x81E880, 0x823878)` (20.472 bytes), configurada por `lv_mem_init()`.
   * **Conflito Físico:** Este pool reside **dentro dos buffers de desenho do LVGL stock** (`0x81E87A..0x82387A`).

2. **Descritores de Display e Input:**
   * `lv_disp_drv_t disp` e `lv_indev_drv_t kp` alocados como variáveis `static` locais em `start()`.
   * Registrados na lista do LVGL via `lv_disp_drv_register` e `lv_indev_drv_register`.
   * **Contexto:** **PreTask**.

3. **Buffers de Banco de Dados e Fila do Player:**
   * Alocados via `sl_malloc` (ROM Heap) em `lib_open()`:
     * `storage`: `nova_lib_stream_storage_size(n)` (~16 KiB para 2000 faixas).
     * `queue`: `2 * n` bytes (4 KiB).
     * `order`: `2 * n` bytes (4 KiB).
     * `fil`: Estrutura FatFs de 4608 bytes.
   * **Contexto:** **PreTask**.

4. **Timer Periódico de Bombeamento:**
   * Criado via `sl_lv_timer_create(pump, 20, NULL)` (`0x00D59020`).
   * **Contexto:** **PreTask** (ao concluir `start()`).
   * **Inserção:** Insere `st.pump` diretamente na lista encadeada `_lv_timer_ll` da **ViewTask**.

---

### 2.2. Onde os Objetos são Destruídos

1. **Rotina de Saída (`nova_exit` — `fw/port.c:554`):**
   ```c
   static void nova_exit(void) {
       volume_flush(1);
       st.active = 0;
       st.parked = 1;
       if (fil) sl_f_close(fil);
       for (unsigned i = 0; i < 3; i++) {
           if (heap_blocks[i]) {
               sl_free(heap_blocks[i]);
               heap_blocks[i] = NULL;
           }
       }
       if (fil) {
           sl_free(fil);
           fil = NULL;
       }
       stock_invalidate_all();
       stock_gui_pause(0);
   }
   ```
2. **O que é Destruído:**
   * Arquivo FatFs `fil` fechado e liberado.
   * Blocos do ROM-heap (`storage`, `queue`, `order`) liberados via `sl_free`.
   * Tela inteira invalidada para repintura pelo firmware original.
   * Timers stock despausados (`stock_gui_pause(0)`).
3. **O que NÃO é Destruído (Decisão de Projeto):**
   * **Os objetos gráficos LVGL não são deletados individualmente (`lv_obj_del`), nem `lv_deinit()` é chamado.**
   * **Justificativa Original:** Ao retomar o firmware stock, os buffers de desenho `[0x81E87A, 0x82387A)` voltam a ser usados pelo display driver stock, sobrescrevendo a memória do heap do NOVA. Na próxima entrada em NOVA, `crt_init()` e `lv_init()` reconstroem o heap do zero.
   * **Risco Concorrente Crítico:** Se a ViewTask acordar e disparar `pump()` ou flush stock enquanto `nova_exit()` manipula esses ponteiros, ocorre uso-após-liberação (`use-after-free`) ou corrupção de memória.

---

## 3. Callbacks e Disparos Assíncronos

1. **Callback de LCD (`flush_cb` — `fw/port.c:64`):**
   * Chamado pelo engine de renderização do NOVA (`lv_refr_now` ou timer de refresh) dentro de `pump` na **ViewTask**.
   * Executa `sl_lcd_write(sl_lcd_dev, px, 0, &r)`.
   * Emite comandos de escrita no barramento do display controller GC9106.
   * Se a PreTask interromper a ViewTask durante a transmissão SPI/paralela de pixels para o GC9106, o controlador do display pode dessincronizar frames ou travar o barramento.

2. **Callback de Teclado (`keypad_read` — `fw/port.c:80`):**
   * Invocado pelo `indev_read_timer` na **ViewTask**.
   * Chama `sl_key_read(drv, d)` (`0x00D21110`).
   * A rotina stock `0x00D21110` lê diretamente registradores de hardware e buffers de evento em `0x00823D7C`.

3. **Timers Stock que Continuam Ativos:**
   * `stock_gui_pause(1)` apenas seta o bit `paused` (`+20`) nos timers de refresh do display (`sl_disp_def + 4`) e indev stock (`sl_indev_drv + 20`).
   * **Os demais timers registrados pelo firmware original continuam rodando na ViewTask a cada tick!**
   * O timer de watchdog de software (`0x00D46BBC`) continua sendo alimentado no loop `0x00CF8210`.
   * A MediaTask (Task 8) continua ativa consumindo e gerando eventos assíncronos.
