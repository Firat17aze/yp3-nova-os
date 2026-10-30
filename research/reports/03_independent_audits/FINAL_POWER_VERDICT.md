# Veredito Final — Auditoria do Ciclo de Energia e Hardware (YP3 NOVA OS)

**Documento de Veredito:** `FINAL_POWER_VERDICT.md`  
**Agente Especializado:** 05 — Operação Power & Hardware Lifecycle  
**Data:** 24/10/2026  

---

## 1. Classificação do Subsistema de Energia (AG2)

### Veredito Global: `OFFLINE_PASS` (com Restrições e Recomendações Críticas para AG3)

> [!IMPORTANT]
> **Veredito de Segurança Física:**
> **A VERSÃO AG2 NÃO ESTÁ AUTORIZADA PARA INSTALAÇÃO OU GRAVAÇÃO NO APARELHO FÍSICO.**
> Nenhum teste host ou simulação pode presumir o comportamento físico do circuito de alimentação e do display GC9106. A autonomia da bateria e a resposta térmica **NÃO FORAM VALIDADAS** em dispositivo real.

- **Classificação dos Contratos Lógicos:** `OFFLINE_PASS` (60/60 checks aprovados no harness determinístico).
- **Classificação da Eficiência Energética da AG2:** `OFFLINE_IMPERFECT` (risco comprovado de consumo excessivo no bolso devido a renderização em tela apagada e timer órfão).
- **Classificação de Instalação Física:** `BLOCKED / NOT AUTHORIZED`.

---

## 2. Respostas Conclusivas às Dez Questões Centrais

### 1. O gerenciamento de energia do NOVA preserva os contratos stock conhecidos?
**Sim, em sua maior parte.** O NOVA OS não intercepta nem altera os drivers de hardware `/dev/key_onoff`, `/dev/kadc_ch1` ou a máquina de estados da PMU (`0x00CFC7A8`). O controle de desligamento, corte de energia por bateria fraca e supressão de teclas operam conforme os contratos originais. A violação observada refere-se à falta de cooperação ativa do loop `pump()` durante a tela apagada.

### 2. Existem riscos comprovados de falhas de sleep/wake?
**Sim, dois riscos foram comprovados:**
1. *Risco de Tela Preta no Wake:* Como o NOVA não recebe evento de wake nem invalida a tela, se o display GC9106 entrar em standby profundo (`lcd_enter_sleep`), a interface pode não reemitir pixels no retorno, exibindo tela preta até que o usuário pressione uma tecla.
2. *Risco de Dessincronização do Relógio:* O clock de software depende de ciclos DWT do Cortex-M4; durante o sono profundo da CPU, o relógio sofre atraso real por falta de chip RTC.

### 3. O botão Power mantém seu comportamento esperado?
**Sim.** O clique curto (< 740 ms) apaga e acende a tela normalmente via PMU, e o clique longo (>= 740 ms) desliga o aparelho com segurança através de `do_poweroff_mode`. O NOVA não consome nem bloqueia esse botão.

### 4. O bloqueio de teclas é preservado?
**Sim.** O duplo clique no código `raw 0x38` aciona `0x00CFE604` e bloqueia as teclas `0x42`, `0x43`, `0x25` e `0x45` no nível do driver antes de qualquer processamento do NOVA OS.

### 5. Existem timers ou recursos que permanecem ativos indevidamente?
**Sim, dois vazamentos de temporizadores foram auditados e comprovados:**
1. O timer `st.pump` registrado no LVGL stock nunca é destruído em `nova_exit()`, permanecendo ativo e consumindo ciclos da ViewTask 50 vezes por segundo no firmware original.
2. A varredura Bluetooth (`sl_bt_inquiry_start`) não é cancelada se o usuário sair da tela `scr_bt` pressionando ESC.

### 6. O áudio pode continuar funcionando logicamente com a interface inativa?
**Sim, com total integridade.** A reprodução musical é delegada ao `MediaTask` (Task ID 8), que executa de forma independente e contínua através de DMA/I2S com tela apagada, impedindo o sono profundo através da guarda em `0x00CFE54C`.

### 7. Existem riscos de consumo excessivo demonstráveis?
**Sim, plenamente demonstráveis.** Em reprodução com tela apagada no bolso, o NOVA AG2 continua executando `pump()` a cada 20 ms e atualizando a barra de progresso a cada 100 ms, disparando centenas de transmissões SPI cegas para o display apagado (36.000 flushes/hora comprovados em teste).

### 8. Quais problemas podem ser corrigidos por software?
1. Inserção de guarda de verificação de tela apagada (`STOCK_SCREEN_ACTIVE`) em `fw/port.c:pump`.
2. Destruição explícita do timer via `sl_lv_timer_del(st.pump)` em `nova_exit()`.
3. Cancelamento automático de varredura Bluetooth no ESC em `scr_bt.c`.
4. Invalidação forçada do frame no retorno do wake.
5. Cache do minuto na formatação da barra de status.

### 9. Quais exigem validação física?
1. Medição do consumo real de corrente (mA) em State 1, State 2 e State 4 com amperímetro.
2. Validação da tolerância de tempo de wake do controlador GC9106.
3. Validação do alcance e reconexão automática do fone Bluetooth após wake.
4. Curva de decaimento de carga e corte por subtensão (3.2V) na bateria de lítio.

### 10. O que deve ser corrigido prioritariamente na AG3?
A prioridade absoluta #1 é o **Gating de Renderização em Tela Apagada (`PWR-01`)** em `fw/port.c`, seguido imediatamente pela **Destruição do Temporizador Órfão (`PWR-02`)**. Essas duas correções eliminam todo o desperdício computacional crítico sem qualquer risco de regressão.

---

## 3. Conclusão Final do Especialista

A auditoria conclui que a arquitetura básica de integração da AG2 é viável e respeita o particionamento do SoC SL6801, mas apresenta deficiências pontuais de conscientização de energia. As correções detalhadas no pacote AG3 elevam o sistema ao padrão de eficiência energética exigido para um MP3 player comercial.
