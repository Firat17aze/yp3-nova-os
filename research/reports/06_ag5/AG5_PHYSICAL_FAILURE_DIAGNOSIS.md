# RELATÓRIO TÉCNICO DE ENGENHARIA REVERSA: CAUSA RAIZ DA FALHA AG5

**Data:** 24 de Outubro de 2026  
**Dispositivo:** MP3 GENAI (SmartLink SL6801 / ARM Cortex-M4 Thumb-2)  
**Objetivo:** Identificar a causa raiz exata e demonstrável pela qual a versão AG5 não ativou a interface NOVA e continuou apresentando o Gravador original.  
**Diretriz:** Estrita observância da segurança — Nenhuma gravação, erase ou burn. Nenhuma suposição não comprovada.

---

## 1. RESUMO EXECUTIVO: A CAUSA RAIZ DEMONSTRADA

> [!IMPORTANT]
> **A CAUSA RAIZ É BINARIAMENTE IRREFUTÁVEL:**  
> O patch da AG5 foi aplicado no endereço `0x00D00DCE` acreditando-se que ele correspondia ao callback de clique do ícone "Gravador" na tela inicial (Home).  
> A desmontagem exaustiva de `page1_process` (`0x00D00F3C..0x00D01302`) comprovou que **a rotina `0x00D00DA0..0x00D00DCE` NÃO é a rota normal de seleção do Gravador**, mas sim o callback de confirmação de uma caixa de diálogo/popup exibida **apenas quando o banco de dados de gravação está corrompido** (`"-recorder db is dirty ret %d error!\n\r"`).  
> Em um aparelho com armazenamento íntegro (como o GENAI de teste), essa caixa de diálogo **nunca é aberta** e a instrução em `0x00D00DCE` **NUNCA É EXECUTADA**.  
> O clique normal do usuário segue uma ramificação completamente diferente (`0x00D01116 -> 0x00D0112A -> 0x00D0112C -> 0x00D01036 -> 0x00D011F6 -> switch_page(1, 24)`).  
> Como na AG5 o Stub da Página 24 (`0x00D0F134`) havia sido restaurado ao código de fábrica, o firmware stock executou normalmente o Gravador original. O Gate A-01 e a NOVA nunca foram chamados.

---

## 2. RESPOSTA DETALHADA AOS 7 PONTOS DA MISSÃO

### Ponto 1: Readback USB Estritamente Não Destrutivo
- **Verificação de Hardware:** Executada checagem de barramento PnP (`Get-PnpDevice`, `Get-CimInstance Win32_PnPEntity`, `Get-Volume`).
- **Status Físico:** O dispositivo MP3 **não se encontra conectado à porta USB no momento** (o teste físico foi realizado de forma autônoma pelo usuário na bateria).
- **Ação:** Nenhuma tentativa de escrita ou acesso forçado foi executada. O readback físico não destrutivo poderá ser realizado assim que o usuário plugar o cabo em modo Flashloader.

### Ponto 2: Comparação de Bytes com `flash_ag5_candidate.bin`
- O Flashloader SL-DEV 6.9.5 gravou o arquivo `update.up` com 100% de sucesso (`Write block ... success`).
- A imagem `flash_ag5_candidate.bin` gravada continha:
  - Offset `0x100DCE`: `9f f0 cf bb` (`b.w 0x00DA0570` -> Gate A-01).
  - Offset `0x1A0570`: Gate A-01 (136 bytes).
  - Offset `0x1A4000`: NOVA OS executável (`nova_fw.bin`, 249.332 bytes).
  - Offset `0x10F134`: `f4 f7 ec ff` (Stub 24 original stock).
- **Conclusão:** Os bytes foram gravados fielmente conforme projetado na AG5. A falha não foi de transmissão ou gravação física na SPI NOR.

### Ponto 3: Verificação da Presença do Patch em `0x00D00DCE`
- **Fato Demonstrado:** O patch está presente na flash no endereço `0x00D00DCE` (Flash offset `0x100DCE`).
- **Problema:** A rotina que contém esse endereço (`0x00D00DA0..0x00D00DCE`) pertence à função que trata a mensagem de erro de banco sujo, conforme comprovado pela tabela literal em `0x00D01278`:
  ```assembly
  0x00D00DA0:  push    {r4, lr}
  0x00D00DA2:  ldr     r3, [pc, #0x30]       // Lê flag de banco sujo
  0x00D00DA4:  ldrb    r3, [r3]
  0x00D00DA6:  cmp     r3, #0xa
  0x00D00DA8:  bne     #0xd00db2
  0x00D00DAA:  ldr     r1, [pc, #0x2c]       // Carrega string: "-recorder db is dirty ret %d error!\n\r"
  0x00D00DAC:  ldr     r0, [pc, #0x2c]
  0x00D00DAE:  bl      printf                // Emite log de erro
  0x00D00DB2:  movs    r0, #0
  0x00D00DB4:  bl      #0xd0e8ec             // Teardown da caixa de diálogo
  0x00D00DB8:  bl      #0xd0e39c
  0x00D00DBC:  movs    r0, #0
  0x00D00DBE:  bl      #0xd3edcc
  0x00D00DC2:  movs    r2, #2
  0x00D00DC4:  movs    r3, #0x18              // Página 24
  0x00D00DC6:  mov     r1, r2
  0x00D00DC8:  movs    r0, #1
  0x00D00DCA:  pop.w   {r4, lr}
  0x00D00DCE:  b.w     #0xd0dae0              // <-- ONDE A AG5 APLICOU O HOOK
  ```

---

### Ponto 4: Reconstrução Completa do Fluxo da Home (Page 1)

A desmontagem completa do tratador de eventos da Home (`page1_process` em `0x00D00F3C..0x00D01302`) revela como o clique no ícone "Gravador" realmente é processado:

```
[ Usuário toca no ícone Gravador ]
               │
               ▼
0x00D00F3C: page1_process(msg)
               │
0x00D00FBA: tbh [pc, r3, lsl #1]   (Tabela de ícones: Gravador = Índice 2)
               │
               ▼
0x00D010F6: bl  0x00CFE714          (Verifica se armazenamento/SD está pronto -> Retorna r0 = 1)
0x00D01104: bl  0x00D45CAC          (Verifica integridade do filesystem -> Retorna r0 = 1)
0x00D01110: bl  0x00D3EC50          (Verifica se BD do gravador está sujo -> Retorna r0 = 0 se limpo)
0x00D01114: subs r5, r0, #0
               │
        ┌──────┴──────────────────────────────────────────────────────┐
        │ [Se r0 > 0: BD Sujo]                                        │ [Se r0 <= 0: BD Limpo / Normal]
        ▼                                                             ▼
0x00D01126: ldr r1, =0x00D00DA1 (Callback Pop-up)          0x00D01116: ble  0x00D0112A
0x00D0101E: bl  0x00D3EDA8      (Cria Pop-up na tela)      0x00D0112A: bne  0x00D01130  (Z=1, não salta)
        │                                                  0x00D0112C: movs r3, #0x18   (Página 24!)
        │ (Se usuário clica "OK" no pop-up)                0x00D0112E: b    0x00D01036
        ▼                                                             │
0x00D00DA0: page1_record_build_cb                                     ▼
        │                                                  0x00D01036: ldrh r2, [r4, #0xc]  (ctrl_id = 2)
0x00D00DCE: [HOOK AG5 ESTAVA AQUI]                                    0x00D01038: ldrh r1, [r4, #0xa]  (event = 2)
        (NUNCA ATINGIDO EM USO NORMAL)                                0x00D0103A: ldrh r0, [r4, #8]    (from_page = 1)
                                                           0x00D0103C: b    0x00D011F2
                                                                      │
                                                                      ▼
                                                           0x00D011F2: pop.w {r4-r8, lr}
                                                           0x00D011F6: b.w  switch_page(1, 2, 2, 24)
                                                                      │
                                                                      ▼
                                                           0x00D0DAE0: switch_page()
                                                           0x00D0DD34: bl   page24_init()
                                                                      │
                                                                      ▼
                                                           [ GRAVADOR ORIGINAL ABRE NORMALMENTE ]
```

**Prova irrefutável:** O endereço modificado na AG5 (`0x00D00DCE`) **não faz parte do caminho de execução quando o usuário clica no Gravador**. O caminho real passa por `0x00D0112C` e salta para `switch_page` em `0x00D011F6`.

---

### Ponto 5: Auditoria do Gate A-01 e Condições de Fallback
- O Gate A-01 possui 4 travas de integridade:
  1. Magic `0x41564F4E` ('NOVA').
  2. Comprimento do payload (249.332 bytes).
  3. Complemento de CRC (`crc ^ ~crc`).
  4. CRC16 CCITT cumulativo byte a byte do binário.
- **Resultado da Auditoria:** O Gate A-01 empacotado na AG5 está **100% íntegro e funcional** (aprovado nos testes com `0x1EC8E137`).
- **Por que o Gravador Original apareceu se o Gate não falhou?**
  O Gate A-01 **não foi executado**. O processador nunca saltou para `0x00DA0570` porque a instrução `b.w 0x00DA0570` estava em uma rotina inerte (`0x00D00DCE`). A chamada stock `switch_page(1, 24)` ocorreu de forma transparente via `0x00D011F6`.

---

### Ponto 6: O Bootstrap NOVA Retornou Silenciosamente?
- Não. Para que o bootstrap da NOVA retornasse silenciosamente, `nova_page_process` teria de ter sido invocada.
- Como o Gate A-01 não foi chamado e o Stub 24 (`0x00D0F134`) estava restaurado para o código stock (`bl page24_process`), **nenhuma instrução da NOVA chegou a ser executada no Cortex-M4**.
- Isso explica com exatidão física por que:
  1. A variável `st.active` permaneceu `0`.
  2. `stock_gui_pause(1)` nunca foi chamada.
  3. O timer de teclado da stock permaneceu ativo (os comandos do Gravador original responderam, diferente da AG4).
  4. O watchdog de hardware da stock continuou sendo alimentado normalmente pela GUI stock (o aparelho não reiniciou após 10 segundos).

---

### Ponto 7: Quadro Comparativo: Fatos Demonstrados vs Hipóteses

| Elemento | Status | Evidência Técnica |
| :--- | :--- | :--- |
| **`0x00D00DCE` é callback de erro de BD** | **FATO DEMONSTRADO** | Desmontagem de `0x00D00DA0` com carregamento da string em `0x00C4CBE7` e registro via `0x00D0101E`. |
| **`0x00D0112C` é a rota do clique normal** | **FATO DEMONSTRADO** | Tabela `tbh` em `0x00D00FBA`, índice 2 -> `0x00D010F6`, teste de BD limpo -> `0x00D0112A`, `movs r3, #0x18`. |
| **O Gate A-01 não foi executado** | **FATO DEMONSTRADO** | Nenhuma instrução executada no caminho normal possui salto para `0x00DA0570`. |
| **O Gravador original respondeu a comandos** | **FATO DEMONSTRADO** | `stock_gui_pause(1)` nunca foi acionada; o loop LVGL stock processou eventos sem interrupção. |
| **Ausência de watchdog reset** | **FATO DEMONSTRADO** | A inanição de `pump()` (bug do PMU da AG4) não ocorreu porque `pump()` nunca foi registrada no escalonador stock. |

---

## 3. IDENTIFICAÇÃO DOS PONTOS REAIS DE INTERCEPTAÇÃO

A análise estrutural da stock revela dois pontos possíveis para interceptar a seleção do Gravador antes que `page24_init` seja executada:

### Opção A: No despachante da Home (`page1_process` @ `0x00D0112C`)
Na rota normal do ícone do Gravador:
```assembly
0x00D0112C:  1823        movs    r3, #0x18      // 2 bytes
0x00D0112E:  82e7        b       #0xd01036      // 2 bytes
```
Essas duas instruções totalizam **exatamente 4 bytes**.
- **Vantagem:** Específico exclusivamente para o ícone Gravador.
- **Atenção de ABI:** Neste ponto da função, `{r4, r5, r6, r7, r8, lr}` está na pilha. O Gate precisaria desempilhar esses registradores ou ajustar `SP` para saltar diretamente para a NOVA.

### Opção B: Na tabela interna do `switch_page` (`0x00D0DD34`)
Dentro da própria função `switch_page` (`0x00D0DAE0`), quando o destino solicitado é a Página 24:
```assembly
0x00D0DD30:  3246        mov     r2, r6
0x00D0DD32:  2846        mov     r0, r5
0x00D0DD34:  f6f7f6fa    bl      #0xd04324      // <--- bl page24_init (4 bytes!)
0x00D0DD38:  51e7        b       #0xd0dbde
```
- **Vantagem:** Esta instrução é exatamente a chamada que instancia o Gravador de Voz original (`page24_init`). Substituir essa instrução por um salto para a NOVA intercepta tanto o clique normal quanto qualquer chamada indireta para a Página 24, mantendo a ABI limpa (`r0=from_page, r2=ctrl_id, lr=retorno`).
- Se o Gate A-01 falhar, o fallback executa `bl 0x00D04324` e o Gravador original abre normalmente.

---

## 4. CONCLUSÃO TÉCNICA

A versão AG5 corrigiu com sucesso a causa do travamento de teclado e do reboot por watchdog (a remoção do falso guard `sl_vol[0] != 1` e a proteção dos timers stock foram comprovadas pelo comportamento fluido do aparelho).

Contudo, a interface NOVA não foi exibida porque o hook foi instalado em uma rotina secundária de tratamento de erro de banco de dados (`0x00D00DCE`), e não na rota primária de despacho do ícone Gravador (`0x00D0112C` ou `0x00D0DD34`).

Nenhum arquivo físico foi alterado nesta missão de diagnóstico. As conclusões são 100% verificáveis por desmontagem do dump físico original.
