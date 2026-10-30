# YP3 NOVA OS — Operação A-08: Veredito Final de Segurança e Respostas Técnicas

**Agente de Segurança 01 — Análise Adversarial de Firmware**  
**Alvo:** YP3 NOVA OS / Investigação A-08 (SmartLink SL6801 / ARM Cortex-M4)  
**Workspace:** `<workspace>/YP3-NOVA-SECURITY-A08`

---

## 1. Veredito Oficial da Investigação

### Classificação Formal: `SOFTWARE_MITIGATION_PROPOSED`
*(Com classificação de `BLOCKED` mantida e reafirmada com evidências inéditas para a versão AG2).*

### Justificativa Técnica do Veredito
1. **Para a Candidata AG2:** A classificação `BLOCKED` atribuída pelo integrador da AG2 estava correta em seu resultado conservador, porém a auditoria deste Agente de Segurança revelou que o código da AG2 é **pior do que o suposto**:
   * Ele não apenas mantém o risco de corrida, mas introduz uma **auto-destruição da guarda `lvgl_busy`** (zerada por `crt_init` em `.bss`).
   * Ele introduz uma **inanição total de 100% em `pump()`**, tornando a interface completamente inoperante.
   * A AG2 **NÃO PODE**, sob nenhuma hipótese, ser gravada ou testada no hardware físico.
2. **Para a Proposta de AG3:** Este Agente formulou e comprovou em ambiente host a arquitetura **Single-Owner GUI (Contexto Único na ViewTask)**, que elimina matematicamente as corridas no LVGL por design.
3. **Por que NÃO Classificar como `RESOLVED_WITH_EVIDENCE`:**
   * A constituição de segurança do projeto proíbe declarar resolução física com base em modelos teóricos. A verificação da largura de pilha sob chamadas aninhadas da ROM, o comportamento do controlador GC9106 e a confirmação de ausência de jitter no playback de áudio exigem instrumentação física em bancada (Nível 3).

---

## 2. Respostas Técnicas Mandatórias aos 8 Quesitos da Missão

### Quesito 1: Quais condições de corrida permanecem possíveis na AG2?
Permanecem possíveis e ativas:
1. **Corrida entre PreTask e ViewTask na Inicialização:** Como `crt_init()` zera `lvgl_busy` logo no início de `start()`, a ViewTask pode entrar em `pump()` enquanto a PreTask ainda está alocando telas e objetos no LVGL.
2. **Corrida de Aquisição Check-Then-Act:** A ausência de instruções atômicas de exclusão mútua (`LDREXB`/`STREXB`) permite que duas tarefas leiam `lvgl_busy == 0` antes que qualquer uma consiga gravar `1`.
3. **Corrida de Teardown (`nova_exit`):** A PreTask ou a ViewTask podem desalocar blocos do heap e fechar o arquivo FatFs enquanto a outra tarefa tenta descarregar buffers gráficos.
4. **Sobreposição do Heap TLSF com Renderizador Stock:** Se a ViewTask estiver em meio a uma transação de escrita para o display, a inicialização do heap do NOVA pela PreTask sobrescreve a memória de destino do LCD.

---

### Quesito 2: Qual é a fragilidade exata de `lvgl_busy`?
A fragilidade de `lvgl_busy` é tripla:
1. **Localização em Memória Incompatível com o Runtime:** Foi declarada como variável estática comum, sendo alocada pelo compilador na seção `.bss` (`0x0086D8A4`). A função `crt_init()`, chamada imediatamente após `lvgl_busy = 1`, executa `memset(_sbss, 0)` e **apaga a guarda para zero**, deixando o `start()` desprotegido.
2. **Semântica de Acesso Não-Atômica:** Trata-se de um byte em memória manipulado por instruções normais de `LDRB` e `STRB`, suscetível a preempção no intervalo entre a leitura do teste e a escrita da reserva.
3. **Falsa Exclusão sem Barreiras:** O qualificador `volatile` não insere instruções de barreira de memória ARM (`DMB`/`DSB`), permitindo que a escrita demore a se propagar pela matriz de barramento da CPU.

---

### Quesito 3: Há caminhos comprovadamente seguros?
Sim:
1. **Encaminhamento em Modo Estacionado (`parked`):** Quando NOVA está desativado (`st.parked == 1`), o encaminhamento incondicional das mensagens para a rotina original stock (`sl_page10_process` em `0x00D01729`) é comprovadamente seguro e isolado da UI NOVA.
2. **Ciclo Periódico Puro na ViewTask:** Toda a renderização, flush de display, leitura de teclado e avanço de tick que ocorra **estritamente dentro da ViewTask** é segura, desde que nenhuma outra tarefa invoque funções do LVGL em paralelo.

---

### Quesito 4: Qual solução oferece a melhor fundamentação técnica?
A solução de melhor fundamentação técnica é a **Centralização de Toda a Lógica Gráfica na ViewTask (Single-Owner GUI Architecture)**.
* **Justificativa:** Em vez de tentar sincronizar duas tarefas através de locks complexos, primitivas de IPC não documentadas ou seções críticas perigosas, remove-se qualquer invocação do LVGL da PreTask.
* A PreTask passa a atuar como um mero gatilho de sinalização (setando um token `PENDING_START` de 8 bits em `.noinit`).
* A ViewTask executa serialmente o startup, o loop periódico e o teardown. A concorrência deixa de existir por definição arquitetural.

---

### Quesito 5: Podemos reduzir o risco somente por software?
**Sim, substancialmente no âmbito lógico.**
* A adoção da arquitetura Single-Owner na AG3 elimina completamente os riscos de corrupção de heap, colisões de listas encadeadas e HardFault por concorrência de software.
* Contudo, o risco físico residual (exaustão de pilha sob interrupções da ROM, ruído de clock e transientes elétricos) não pode ser eliminado por software sem teste em bancada física.

---

### Quesito 6: Quais experimentos seriam necessários para verificar o que permanece incerto?
1. **Medição de Jitter e Concorrência com Analisador Lógico:** Pulsar pinos GPIO na PreTask e na ViewTask durante a navegação e verificar em analisador lógico se o sinal de CS e WR do display GC9106 mantém integridade temporal sem interrupção.
2. **Watermarking de Pilha (Stack Canaries):** Preencher a memória com `0xDEADBEEF` antes do agendador e verificar a folga residual das pilhas `0x800` (PreTask) e `0x1000` (ViewTask) após navegação estressante de 1 hora com biblioteca de 2.000 músicas.
3. **Teste de Recuperação SPI Física (Bloqueio C-01):** Confirmar leitura e gravação da flash Puya NOR SPI via gravador externo antes de qualquer gravação do bootloader.

---

### Quesito 7: Qual seria a menor alteração recomendada para uma AG3?
A menor alteração cirúrgica recomendada consiste em:
1. **Mover a máquina de estados para `.noinit`:** Estruturar `st.state` (8 bits) dentro da struct `st` na seção `.noinit`, eliminando `lvgl_busy` do `.bss`.
2. **Remover a guarda de inanição de `pump()`:** Deletar `if (render_inflight || timer_iterator_inflight) return;` da linha 577 de `fw/port.c`.
3. **Mudar a PreTask para sinalizador puro:** Em `nova_page_process`, se `st.state == NOVA_STATE_OFF`, setar `st.state = NOVA_STATE_PENDING_START` e retornar imediatamente sem chamar `crt_init()` ou `start()`.
4. **Executar inicialização dentro de `pump()`:** Quando `pump()` detectar `st.state == NOVA_STATE_PENDING_START`, chamar `stock_gui_pause(1)`, `crt_init()`, `start()` e transicionar para `NOVA_STATE_ACTIVE`.

---

### Quesito 8: Quais critérios objetivos permitiriam considerar A-08 resolvido?
1. Demonstração de 100.000 iterações de `pump()` em host sem qualquer inanição.
2. Demonstração de que `crt_init()` não altera a máquina de estados de sincronização.
3. Registro de que zero chamadas LVGL são geradas a partir do contexto da PreTask.
4. Execução física em hardware instrumentado com analisador lógico confirmando ausência de colisão no barramento do display.
5. Verificação física de margem de pilha mínima de 512 bytes em ambas as tarefas.
6. Existência de mecanismo comprovado de restauração física de flash (Unbrick via SPI).
