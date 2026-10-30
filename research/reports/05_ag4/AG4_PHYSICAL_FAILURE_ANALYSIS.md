# Diagnóstico da Falha Física da AG4 no Hardware Real (MP3 GENAI SL6801)

**Data:** 24 de Outubro de 2026  
**Status da Operação:** SUSPENSÃO DE GRAVAÇÃO FÍSICA CONFIRMADA  
**Alvo:** SoC SmartLink SL6801 (ARM Cortex-M4 Thumb-2)  
**Ambiente de Diagnóstico:** `<workspace>/YP3-NOVA-AG4-DIAGNOSTIC`  

---

## 1. O Sintoma Físico Observado

Após a gravação bem-sucedida do pacote `candidate\update.up` via Flashloader SL-DEV 6.9.5:
1. O aparelho iniciou normalmente na tela inicial de fábrica.
2. Ao tocar no ícone "Gravador", a interface original do Gravador de Voz apareceu no display.
3. Os botões físicos para operar ou sair do Gravador não responderam (UI travada/congelada).
4. Após aproximadamente 10 segundos, o aparelho reiniciou sozinho (reset de hardware).
5. Após o reinício, o aparelho voltou à tela inicial de fábrica sem sofrer brick.

---

## 2. A Causa Raiz Demonstrada da Falha Física

A análise binária e a desmontagem das rotinas de transição de tela do firmware stock revelaram uma cadeia de quatro fatores determinantes que explicam perfeitamente todos os comportamentos observados:

```
[Usuário toca no Gravador no Menu Principal]
       │
       ▼
0x00D00DBC: page1_record_build_cb
       │
       ▼
0x00D0DAE0: switch_page(1, 24)
       │
       ├────────────────────────────────────────────────────────────────────────┐
       │                                                                        │
       ▼                                                                        ▼
0x00D0DD30: Rota da Página 24 no switch_page                      Atualiza STOCK_PAGE_ID = 24
       │                                                                        │
       ▼                                                                        │
0x00D04324: page24_init / page24_build_view                                    │
       │                                                                        │
       ▼                                                                        │
[DESENHA A INTERFACE ORIGINAL DO GRAVADOR NO LCD!]                              │
       │                                                                        │
       └────────────────────────────────┬───────────────────────────────────────┘
                                        │
                                        ▼
                  [PreTask recebe primeiro evento na Página 24]
                                        │
                                        ▼
                  0x00D0EF54: Despachante de eventos da página
                                        │
                                        ▼
                  0x00D0F134: Stub da jump table [HOOK DA AG4 ESTÁ AQUI!]
                                        │
                                        ▼
                  0x00DA0570: Gate A-01 (Valida Magic/CRC -> Sucesso)
                                        │
                                        ▼
                  0x00DA4001: nova_page_process (PreTask)
                                        │
                                        ├─> 1. Executa stock_gui_pause(1):
                                        │      Congela os timers do display e do teclado stock!
                                        │      (POR ISSO OS COMANDOS DE SAIR NÃO FUNCIONAM)
                                        │
                                        ├─> 2. start() inicializa LVGL da NOVA na memória,
                                        │      mas NUNCA desenha o 1º frame no display!
                                        │      Depende 100% do pump() na ViewTask.
                                        │
                                        └─> 3. ViewTask tenta executar pump(timer):
                                               Linha 587: if (STOCK_PMU_STATE != 1) return;
                                               sl_vol[0] == 0 (tabela de volume, NÃO é PMU!)
                                               pump() ABORTA 100% DAS VEZES EM TODAS AS ITERAÇÕES!
                                               NENHUM FRAME DA NOVA É RENDERIZADO!
                                               
[RESULTADO]: O display fica preso com o Gravador original;
             O teclado stock está pausado;
             O loop principal não alimenta o cão de guarda;
             Após 10 segundos: WATCHDOG RESET DO HARDWARE SL6801!
```

---

## 3. Respostas aos 7 Itens de Investigação Prioritária

### Item 1: O hook da Página 24 (`0x00D0F134`) e preservação do fluxo original
- **Diagnóstico:** O hook foi gravado e atingido, mas interceptar `0x00D0F134` **não intercepta a transição de tela**.
- **Evidência Binária:** A criação e o desenho da tela ocorrem em `switch_page(1, 24)` (`0x00D0DAE0`), que chama `page24_init` (`0x00D04324`) antes de qualquer despacho de mensagem. O stub `0x00D0F134` é chamado apenas para despachar eventos subsequentes. Como a AG4 colocou o hook no stub de eventos, o Gravador de fábrica já estava desenhado e ativo no frame buffer antes da NOVA ser chamada.

### Item 2: O Gate A-01 e o destino da transferência
- **Diagnóstico:** O Gate A-01 executou com sucesso total (`SUCCESS_ENTRY`) e transferiu o controle para `0x00DA4001` (`nova_page_process`).
- **Evidência Binária:** O Gate **não** caiu no fallback para `page24_process`, pois os 4 campos de integridade (Magic `NOVA`, Tamanho 249.380 B, CRC `0x98FA`, Checkword `0x670598FA`) coincidiam rigorosamente.

### Item 3: Preservação de LR, SP, ABI e semântica de retorno
- **Diagnóstico:** Em nível de registradores CPU, o Gate e a rotina preservam a ABI ARM (salvam e restauram `r4-r11` e `lr`).
- **Problema de Semântica:** A semântica funcional foi rompida porque `start()` invocou `stock_gui_pause(1)`. Essa função desativou os timers do driver de entrada (`sl_indev_drv` em `0x0081CDF8 + 20`), tornando o hardware incapaz de processar eventos stock a partir daquele instante.

### Item 4: Fallback para `page24_process`
- **Diagnóstico:** O fallback físico do gate não foi atingido. No entanto, se o modo `st.parked` em `port.c` tentasse repassar chamadas para `sl_page24_process(msg)` enquanto os drivers de entrada do stock estavam pausados, os eventos eram sumariamente descartados.

### Item 5: A NOVA começa a inicializar antes de a interface original aparecer?
- **Diagnóstico:** **NÃO.** É exatamente o oposto: a interface do Gravador de fábrica é montada e gravada no LCD **antes** que a NOVA seja invocada. Quando `nova_page_process` roda, o Gravador de fábrica já está visível na tela.

### Item 6: O reinício após ~10 segundos (Watchdog vs Deadlock vs RTOS)
- **Diagnóstico:** O reinício após 10 segundos é um **Watchdog Reset de Hardware**.
- **Mecanismo:** No SoC SL6801, o temporizador de cão de guarda do hardware possui período típico de 8 a 10 segundos. Como a PreTask e a ViewTask entraram em inanição mútua (stock pausado, `pump` abortando no falso guard de energia e operações de arquivo concorrentes em `lib_open`), a rotina de alimentação do watchdog parou de ser executada, forçando o reset automático do chip.

### Item 7: Incompatibilidade de Concorrência da AG3 e Contextos Reais
- **Diagnóstico:** Três erros críticos de concorrência e mapeamento de memória foram identificados:
  1. **Falso registrador de PMU:** Em `port.c`, `#define STOCK_PMU_STATE (sl_vol[0])`. No firmware real, `0x0081BC30` (`sl_vol`) é a **tabela de volume de áudio**, e o byte 0 é o tipo de saída/mudo. Como nenhum áudio tocava, `sl_vol[0] == 0`. O guard `if (STOCK_PMU_STATE != 1) return;` abortou 100% das chamadas ao `pump()`.
  2. **Ausência de Flush Inicial:** `start()` inicializa a árvore de UI do LVGL na memória, mas nunca chama `lv_refr_now()` nem faz um flush inicial para sobrepor o display original.
  3. **Colisão de Heap no Draw Buffer:** A AG3 configurou o heap do LVGL (`-DNOVA_LV_MEM_ADR=0x0081E880`, 20.472 B) exatamente sobre os buffers de desenho originais do stock (`0x0081E87A` e `0x0082107A`, cada um com 10.240 B). Ao mesmo tempo em que a ViewTask stock rodava, a NOVA tentava gerenciar a mesma região como heap livre.

---

## 4. Por que o OpenPod não sofre desse problema?

A comparação com o pacote `OpenPod` funcional comprova a diferença de arquitetura:
1. **O OpenPod não usa jump tables de páginas:** Ele intercepta diretamente `page_home_event_cb` (`0x00D2EB12`) e o renderizador de títulos da Home (`0x00D21724`).
2. **O OpenPod substitui os assets gráficos da flash:** Os ícones e bitmaps de fábrica foram substituídos na própria partição de recursos (`0xCE25C`–`0xD315C`). Ele não precisa concorrer em tempo de execução com o desenho de telas de fábrica.
3. **O OpenPod não injeta um segundo motor LVGL sobreposto:** Ele utiliza o próprio motor de renderização da ROM e do firmware stock, apenas redirecionando callbacks de alto nível.

---

## 5. Diretrizes para Correção Sem Risco Físico

Qualquer nova tentativa deve resolver:
1. **Ponto de Interceptação:** Em vez de esperar pelo stub de eventos `0x00D0F134` (que roda tarde demais), o hook deve interceptar o despachante de clique da Home (`0x00D00DCE` em `page1_record_build_cb`), impedindo `switch_page(1, 24)` de desenhar o Gravador original.
2. **Remoção do falso PMU Guard:** Eliminar `STOCK_PMU_STATE != 1` em `pump()`.
3. **Desenho Imediato no Bootstrap:** Executar `lv_refr_now()` no término de `start()` para forçar a pintura imediata de tela cheia.
4. **Isolamento de Memória SRAM:** Alocar a heap do LVGL da NOVA dentro da janela livre de SRAM (`0x0086B000`–`0x00870000`), sem invadir os buffers de tela da ViewTask stock em `0x0081E87A`.
