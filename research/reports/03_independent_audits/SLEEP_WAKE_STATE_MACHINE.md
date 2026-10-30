# Máquina de Estados de Suspensão e Retomada (Sleep/Wake)

**Documento Técnico:** `SLEEP_WAKE_STATE_MACHINE.md`  
**Agente Especializado:** 05 — Operação Power & Hardware Lifecycle  
**Data:** 24/10/2026  
**Subsistema:** YP3 NOVA OS & Smartlink SL6801 PMU / ViewTask  

---

## 1. Definição Formal da Máquina de Estados

A máquina de estados de energia do sistema é governada pelos valores da variável de controle em `0x0081BC30` combinada com o estado do subsistema de áudio (`0x0081CF4C`) e a camada de renderização do NOVA OS (`fw/port.c`).

```mermaid
stateDiagram-v2
    [*] --> STATE_0_BOOT
    STATE_0_BOOT --> STATE_1_ACTIVE : Init Concluído (0xCFC378)
    
    STATE_1_ACTIVE --> STATE_2_SCREEN_OFF : Inatividade 10s (backlight_stimer)
    STATE_1_ACTIVE --> STATE_2_SCREEN_OFF : Power Curto (0x47 / 0x30)
    STATE_1_ACTIVE --> STATE_7_POWEROFF : Power Longo >= 740ms (0x47 / 0x40)
    
    STATE_2_SCREEN_OFF --> STATE_1_ACTIVE : Power Curto (0x47 / 0x10)
    STATE_2_SCREEN_OFF --> STATE_3_SLEEP_WAIT : sleep_stimer 30s [Guard: Áudio IDLE]
    STATE_2_SCREEN_OFF --> STATE_2_SCREEN_OFF : sleep_stimer [Guard: Áudio ATIVO]
    STATE_2_SCREEN_OFF --> STATE_7_POWEROFF : Power Longo >= 740ms
    
    STATE_3_SLEEP_WAIT --> STATE_4_DEEP_SLEEP : Timeout 10 ticks (0x00CFD54C)
    
    STATE_4_DEEP_SLEEP --> STATE_1_ACTIVE : Interrupção PMU / Power Press
    STATE_4_DEEP_SLEEP --> STATE_7_POWEROFF : Bateria Crítica (< 3.0V)
    
    STATE_7_POWEROFF --> [*]
```

### Especificação dos Estados

1. **`STATE_0_BOOT` (0x00):**
   - Inicialização de clocks (192 MHz), pilha do MSP (`0x86AE98`), tabela de vetores em RAM (`0x804800`) e periféricos.
   - Guard: Tensão de bateria verificada `>= 3200 mV`. Se inferior, aborta para desligamento.
2. **`STATE_1_ACTIVE` (0x01):**
   - Display GC9106 ativo e com PWM de retroiluminação ligado (`duty > 0`).
   - Teclado físico ativo (varredura ADC e GPIO entregando eventos a `0xD21374`).
   - NOVA OS `pump()` executando a cada 20 ms via timer da `ViewTask` (Task 3).
   - Temporizador de inatividade `backlight_stimer` armado para 10 segundos.
3. **`STATE_2_SCREEN_OFF` (0x02):**
   - Retroiluminação desligada (`duty = 0` via `0x00D40584(0)`).
   - Bit 0 de `0x0081BC30 + 0x3c` = 0 (tela inativa).
   - Teclas físicas de navegação (`0x42`, `0x43`, `0x25`, `0x45`) suprimidas por `watch_key_work_process`.
   - Temporizador `sleep_stimer` armado para 30 segundos.
   - **Áudio:** Se `MS_SPKPLAY` ou `MS_BTPLAY`, reprodução e decodificação por hardware prosseguem normalmente.
4. **`STATE_3_SLEEP_WAIT` (0x03):**
   - Estado transitório de preparação para suspensão profunda.
   - Timer de handshake de 10 ticks (`0x00CFD54C`) aguarda esvaziamento de filas de tarefas e flush de caches.
5. **`STATE_4_DEEP_SLEEP` (0x04):**
   - CPU entra em modo WFI (Wait For Interrupt) / baixo consumo da PMU (`-pmu sleepa ....`).
   - Display GC9106 colocado em comando de suspensão (`lcd_enter_sleep`, `0x0082BBB6`).
   - Transceptor Bluetooth fechado via `sl_bt_close()` (`0x00D923E4`) se ocioso.
   - Consumo de corrente reduzido ao patamar de standby.
6. **`STATE_7_POWEROFF` (0x07):**
   - Desligamento ordenado do sistema: flush final de parâmetros NV (`sl_vol_nv_save`), corte de alimentação dos barramentos de periféricos e interrupção de clock.

---

## 2. Guardas e Ações das Transições

| Transição | Guarda (Condição Lógica) | Ações Associadas | Pós-Condição Garantida |
|---|---|---|---|
| **1 -> 2** | `(tempo_sem_tecla >= timeout) \|\| (key == 0x47 && act == 0x30)` | `FUN_00cfc67c(1)` (PWM=0), `FUN_00cfc194(1)` (Bit0=0), armar `sleep_stimer`. | Backlight apagado, `*0x81BC30 = 2`. |
| **2 -> 1** | `key == 0x47 && (act == 0x10 \|\| act == 0x30)` | `FUN_00cfc67c(0)` (PWM=level), `FUN_00cfc180(1)` (Bit0=1), desarmar `sleep_stimer`. | Backlight aceso, `*0x81BC30 = 1`. |
| **2 -> 3** | `sleep_stimer_expirou && (MediaTask_State == MS_IDLE)` | Notificar ViewTask, iniciar timer de handshake de 10 ticks. | `*0x81BC30 = 3`. |
| **2 -> 2** | `sleep_stimer_expirou && (MediaTask_State != MS_IDLE)` | Re-armar `sleep_stimer` por mais 30s. Áudio permanece ativo. | Permanece no Estado 2. |
| **3 -> 4** | `handshake_10_ticks_expirou` | `lcd_enter_sleep()`, `sl_bt_close()`, PMU sleep command. | CPU em WFI, PMU em sleep. |
| **4 -> 1** | `Interrupção externa PMU / Power` | PMU wakeup, `lcd_exit_sleep()`, restaurar backlight e PWM. | Dispositivo acordado e ativo. |
| **Qualquer -> 7** | `key == 0x47 && (act == 0x40 \|\| act == 0x60)` | Flush de NV, desligar display, desligar PMU. | Alimentação cortada. |

---

## 3. Investigação de Cenários de Borda Críticos

### 3.1. Suspensão Durante Animação LVGL
- **Cenário:** O usuário está rolando um carrossel de menus ou transição de tela com animação ativa no momento em que a tela apaga ou o dispositivo suspende.
- **Comportamento AG2:** Como o NOVA AG2 não verifica o estado de energia no `pump()`, a animação continua sendo calculada e os quadros continuam sendo renderizados em memória para um display apagado, consumindo CPU.
- **Mitigação AG3:** A checagem de `STOCK_SCREEN_ACTIVE` no início de `pump()` congela a execução de animações durante a tela apagada, retomando exatamente de onde parou quando o display for religado.

### 3.2. Suspensão com Overlay Aberto (Volume ou Opções)
- **Cenário:** O menu de opções da faixa (`opt_open == 1`) ou o pop-up de volume (`vol_until > lv_tick_get()`) está visível no instante do screen-off.
- **Comportamento AG2:** O temporizador de volume expira na memória (`s.vol_until = 0`, flag `LV_OBJ_FLAG_HIDDEN`), gerando dirty rectangles que são desenhados sem backlight.
- **Mitigação AG3:** O overlay permanece congelado ou é fechado defensivamente no wake sem corrupção gráfica.

### 3.3. Suspensão Durante Reprodução de Áudio
- **Cenário:** O usuário inicia uma lista de reprodução e coloca o MP3 no bolso (tela apaga automaticamente aos 10s).
- **Contrato Demonstrado:** O hardware continua decodificando áudio através do MediaTask (Task 8). O sleep profundo (State 4) é bloqueado pelo guarda de reprodução ativa.
- **Falha AG2:** A tela `scr_now` continua calculando o avanço do ponteiro de milissegundos e invalidando áreas retangulares da barra de progresso a cada 100 ms.
- **Mitigação AG3:** Gating da renderização reduz o consumo de CPU em segundo plano durante a reprodução com tela apagada a zero processamento gráfico.

### 3.4. Retomada (Wake) Após Longo Período de Inatividade
- **Cenário:** Dispositivo acorda após várias horas em suspensão.
- **Risco Identificado:** O clock de software (`sw_clock_minutes` em `fw/port.c:484`) depende do `sl_dwt_cyccnt` (DWT cycle counter do ARM Cortex-M4). Durante o deep sleep, se o clock do núcleo for desacelerado ou interrompido para economizar energia, o DWT não avança na mesma cadência de tempo real.
- **Conclusão:** Como o hardware não possui RTC dedicado (`docs/NOVA_FINAL_STATUS.md`), o relógio de software inevitavelmente sofre atraso proporcional ao tempo em deep sleep. Essa limitação é intrínseca ao hardware (`PHYSICAL LIMITATION`).

---

## 4. Invariantes Comprovadas do Sistema de Energia

1. **Invariante de Exclusão Mútua da Tela:** O LVGL do NOVA e o LVGL stock nunca desenham no display simultaneamente porque os timers do stock estão pausados (`stock_gui_pause(1)`) enquanto o NOVA está ativo.
2. **Invariante de Continuidade de Áudio:** O desligamento da tela (State 2) não interrompe o canal DMA de áudio do MediaTask.
3. **Invariante de Isolamento de Desligamento:** O desligamento longo (Power >= 740ms) tem prioridade absoluta em hardware sobre qualquer tela ou estado de software do NOVA OS.
