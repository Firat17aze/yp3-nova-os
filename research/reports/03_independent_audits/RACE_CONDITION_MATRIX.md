# YP3 NOVA OS — Operação A-08: Matriz Adversarial de Condições de Corrida

**Agente de Segurança 01 — Análise Adversarial de Firmware**  
**Alvo:** YP3 NOVA OS / SmartLink SL6801 (ARMv7-M / Cortex-M4)  
**Workspace:** `<workspace>/YP3-NOVA-SECURITY-A08`

---

## 1. Matriz Consolidada de Riscos e Corridas Concorrentes

| ID | Cenário de Interleaving / Corrida | Probabilidade / Condição | Impacto Técnico | Causa Raiz | Status de Demonstração |
|---|---|---|---|---|---|
| **RC-01** | **PreTask `start()` vs ViewTask `pump()`**<br>PreTask executa `lv_init()` e `nova_ui_init()` enquanto ViewTask roda `pump()`. | **Alta** (se `pump()` não estivesse com inanição; garantida em reentrada). | Corrupção do heap TLSF, colisão de listas encadeadas do LVGL, HardFault. | `crt_init()` zera `lvgl_busy` no `.bss`; PreTask seta `st.active = 1` antes de concluir `start()`. | **PROVADO ESTATICAMENTE** (Disassembly de `port.o`) e **REPRODUZIDO EM HOST** (`test_a08_adversarial.exe`). |
| **RC-02** | **Inanição Total de `pump()`**<br>ViewTask chama `pump()` a cada 20 ms, mas aborta na linha 577. | **Determinística (100%)** em toda execução da AG2. | UI completamente congelada; nenhum tick avança, nenhuma tela redesenhada. | Adição incorreta de `render_inflight` e `timer_iterator_inflight` dentro do callback do próprio timer stock. | **PROVADO ESTATICAMENTE** (Disassembly da ROM `0xD590B4`) e **REPRODUZIDO EM HOST** (`test_a08_adversarial.exe`). |
| **RC-03** | **Corrida de Aquisição Check-Then-Act em `lvgl_busy`**<br>Preempção entre leitura (`LDRB`) e escrita (`STRB`). | **Média** (depende da cadência de preempção do RTOS). | Dupla entrada simultânea na biblioteca LVGL; falha do contrato single-thread do LVGL. | Falta de primitivas de exclusão mútua atômicas (`LDREXB/STREXB` ou desativação de preempção). | **PROVADO TEORICAMENTE / MODELADO EM HOST** (`test_a08_adversarial.exe`). |
| **RC-04** | **Perda Silenciosa de Mensagens de Entrada na PreTask**<br>`nova_page_process` retorna silenciosamente se a guarda estiver ocupada. | **Alta** sempre que o usuário interagir durante o bombeamento de frames. | Comandos de usuário ignorados; tela não troca; aplicativo não inicia ao selecionar menu. | Retorno antecipado sem enfileiramento ou protocolo de retry para eventos despachados da PreTask. | **PROVADO ESTATICAMENTE** (`port.c:599-601`) e **REPRODUZIDO EM HOST** (`test_a08_adversarial.exe`). |
| **RC-05** | **Sobreposição de Buffer de Renderização Stock e Heap TLSF**<br>PreTask toma os buffers `0x81E87A` enquanto ViewTask ainda faz flush LCD. | **Média/Alta** na transição de entrada do Gravador. | DMA ou rotina de LCD stock escreve dados de display sobre metadados alocados de NOVA. | `stock_gui_pause(1)` apenas marca flags de timers, sem aguardar dreno de flush ativo ou DMA. | **EVIDÊNCIA ESTÁTICA FORTE** (Mapeamento de buffers no dump); requer instrumentação física para temporização exata. |
| **RC-06** | **Corrida de Teardown (`nova_exit`) vs `pump()`**<br>Usuário pressiona ESC; `nova_exit()` libera ROM-heap enquanto `pump()` consome áudio/UI. | **Média** na saída de NOVA para o firmware original. | Use-after-free em blocos de fila/ordem/FatFs; ponteiro nulo em `fil`. | `nova_exit` roda no contexto do chamador (PreTask ou ViewTask) sem barreira de rendezvous com a outra tarefa. | **PROVADO EM MODELO HOST** (`test_lifecycle.py` / `test_a08_adversarial.c`). |
| **RC-07** | **Reentrada Rápida após Saída Incompleta**<br>Usuário sai de NOVA (ESC) e entra novamente antes do desarme de `st.parked`. | **Baixa/Média** sob repetição deliberada de comandos. | Inicialização sobreposta de `.bss` e corrupção de descritores de timer no stock. | Dependência do polling de `STOCK_PAGE_ID` (`0x00823D0F`) em vez de handshake formal por evento. | **EVIDÊNCIA ESTÁTICA** (Análise do despachante `0xD0ED0C`). |
| **RC-08** | **Colisão no Barramento LCD GC9106 (`sl_lcd_write`)**<br>PreTask interrompe ViewTask durante envio de comando de janela ou pixels. | **Condicionada ao Escalonador** (se PreTask preemptar ViewTask no driver LCD). | Dessincronização do controlador GC9106, cores invertidas, linhas deslocadas ou congelamento de barramento. | Acesso direto sem semáforo ao dispositivo periférico compartilhado `/dev/lcd` (`0x81D3B4`). | **REQUISITO DE EXPERIMENTO FÍSICO** (Necessita analisador lógico em bancada). |

---

## 2. Detalhamento dos Cenários Mais Críticos

### 2.1. Cenário RC-01: A Ilusão da Guarda `lvgl_busy`
1. O usuário aciona a página do Gravador no menu.
2. A PreTask acorda em `0x00CF8100`, recebe a mensagem e pula para `nova_page_process` via hook `0x00D0F0E6`.
3. PreTask executa:
   ```c
   lvgl_busy = 1;
   crt_init(); // ZERA lvgl_busy no .bss!
   st.active = 1;
   start();
   ```
4. Durante `start()`, PreTask executa `lib_open()` que acessa o SD card via FatFs (operação lenta de I/O em flash SPI, dura de 10 a 50 ms).
5. O SysTick interrompe a PreTask. O escalonador passa o controle para a ViewTask.
6. A ViewTask acorda e roda `pump()`:
   * `st.active == 1` (PreTask já setou).
   * `lvgl_busy == 0` (PreTask acabou de zerar via `crt_init`).
   * A ViewTask entra no LVGL e começa a iterar objetos que a PreTask ainda não terminou de criar!
7. **Resultado:** HardFault imediato por dereferência de ponteiro semi-inicializado ou corrupção do heap TLSF.

---

### 2.2. Cenário RC-02: O Congelamento Completo da Candidata AG2
1. Na candidata AG2 integrada, `pump()` contém a guarda:
   ```c
   if (render_inflight || timer_iterator_inflight) return;
   ```
2. `pump()` é registrada no LVGL stock como um timer periódico.
3. Quando o timer expira, `stock_lv_timer_handler` (`0x00D590B4`) executa.
4. Por definição do próprio algoritmo do LVGL:
   * O manipulador grava `1` em `already_running` (`0x00823E9D`).
   * O manipulador grava o ponteiro do timer ativo em `_lv_timer_act` (`0x0081D2D0`).
5. Quando `pump()` é chamada, ela lê essas variáveis globais.
6. Como ambas são verdadeiras, `pump()` retorna na linha 577 sem fazer nada.
7. O loop repete a cada 20 ms; `pump()` é chamada 50 vezes por segundo e **falha 50 vezes por segundo**.
8. **Resultado:** O firmware AG2 jamais atualizaria a tela na prática.
