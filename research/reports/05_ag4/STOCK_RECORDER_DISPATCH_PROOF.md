# PROVA BINÁRIA: DESPACHANTE DE PÁGINAS STOCK E A IDENTIDADE REAL DO GRAVADOR

**Diagnóstico Comparativo de Firmware ARM Cortex-M4 (SmartLink / Actions SL6801)**  
**Workspace:** `<workspace>/YP3-NOVA-AG4-DIAGNOSTIC`  
**Data:** 24 de Outubro de 2026  
**Auditor Principal:** Engenheiro Principal de Firmware & Engenharia Reversa ARM  

---

## 1. O ENIGMA DO "GRAVADOR QUE ABRIU ORIGINAL"

O teste físico relatado pelo usuário revelou o seguinte comportamento:
> *"O Flashloader chegou a 100%, reportou Write block ... success e o aparelho iniciou normalmente, mas:  
> - A interface original apareceu.  
> - O usuário abriu o aplicativo Gravador.  
> - O Gravador original abriu normalmente.  
> - A interface NOVA não apareceu.  
> - O aparelho não sofreu brick."*

Para determinar com certeza matemática se a falha decorreu de uma rejeição de segurança do Gate, de uma falha de empacotamento ou de um erro de endereçamento do hook, realizamos a desmontagem exaustiva de todo o fluxo de navegação da interface stock no dump físico real do aparelho (`flash_run1.bin`).

---

## 2. PROVA DA NAVEGAÇÃO DO MENU PRINCIPAL (HOME - PÁGINA 1)

Ao ligar o aparelho, o sistema operacional carrega a tela principal (Home / Menu Principal), identificada no binário como **Página 1**.

A desmontagem dos callbacks de cada ícone do menu principal na rotina `page1_build_cb` prova de forma irrefutável para qual número de página cada aplicativo navega:

```
+---------------------+-------------------+-------------------+-------------------+
| Ícone na Interface  | Endereço Callback | Instrução Thumb-2 | Página de Destino |
+---------------------+-------------------+-------------------+-------------------+
| Música              | 0x00D00E4A        | movs r3, #2       | Página 2  (0x02)  |
| Vídeo               | 0x00D00EA6        | movs r3, #0x13    | Página 19 (0x13)  |
| Ebook (Livros)      | 0x00D00F02        | movs r3, #0x0C    | Página 12 (0x0C)  |
| Gravador (Record)   | 0x00D00DBC        | movs r3, #0x18    | Página 24 (0x18)! |
| Fotos / Imagens     | 0x00D0CBD2        | movs r3, #0x15    | Página 21 (0x15)  |
+---------------------+-------------------+-------------------+-------------------+
```

### Desmontagem Detalhada da Callback do Gravador (`page1_record_build_cb` @ `0x00D00DBC`)
```assembly
0x00D00DBC:  movs     r0, #0                    // r0 = 0
0x00D00DBE:  bl       #0xd3edcc                 // Chama rotina de limpeza do display
0x00D00DC2:  movs     r2, #2                    // r2 = 2
0x00D00DC4:  movs     r3, #0x18                 // r3 = 24 (PÁGINA DESTINO: 0x18 = 24!)
0x00D00DC6:  mov      r1, r2                    // r1 = 2
0x00D00DC8:  movs     r0, #1                    // r0 = 1 (página atual: Home = 1)
0x00D00DCA:  pop.w    {r4, lr}                  // Restaura registradores
0x00D00DCE:  b.w      #0xd0dae0                 // SALTO PARA switch_page(from=1, to=24)
```

**Conclusão 1 (`PROVEN`):** Ao tocar ou clicar no ícone "Gravador", o sistema stock chama `switch_page(1, 24)`. O destino é **estritamente a Página 24**, e **nunca a Página 10**.

---

## 3. PROVA DO DESPACHANTE CENTRAL DE PÁGINAS (`0x00D0EF54`)

Quando ocorre uma transição de tela ou evento de interface, o despachante central na `PreTask` executa a função de roteamento:

```assembly
0x00D0EF54:  ldrb     r1, [r5, #0xa]            // Lê STOCK_PAGE_ID (de 0x00823D0F)
0x00D0EF56:  subs     r3, r1, #1                // r3 = page_id - 1 (converte para índice 0-base)
0x00D0EF58:  cmp      r3, #0x52                 // Compara com limite máximo (82 páginas)
0x00D0EF5A:  bhi.w    #0xd0f21e                 // Fallback se página fora do intervalo
0x00D0EF5E:  adr      r2, #4                    // r2 = Endereço base da Jump Table (0x00D0EF64)
0x00D0EF60:  ldr.w    pc, [r2, r3, lsl #2]      // SALTO INDIRETO: PC = JumpTable[r3]
```

### Análise da Jump Table (`0x00D0EF64`)

| `page_id` | Índice (`page_id - 1`) | Entrada na Jump Table | Endereço do Stub Executado | Aplicação Correspondente |
| :---: | :---: | :---: | :---: | :--- |
| **1** | `idx 0` | `0x00D0F0B1` | `0x00D0F0B0: bl 0x00D00670` | Home / Menu Principal |
| **2** | `idx 1` | `0x00D0F0B7` | `0x00D0F0B6: bl 0x00D008B0` | Lista de Músicas |
| **10** | `idx 9` | `0x00D0F0E7` | `0x00D0F0E6: bl 0x00D01728` | **TELA DE REPRODUÇÃO DE MÚSICA (Now Playing)** |
| **12** | `idx 11` | `0x00D0F0F3` | `0x00D0F0F2: bl 0x00D01B6C` | Ebook (Leitor de Texto) |
| **19** | `idx 18` | `0x00D0F11D` | `0x00D0F11C: bl 0x00D02F70` | Vídeo Player |
| **21** | `idx 20` | `0x00D0F129` | `0x00D0F128: bl 0x00D035B0` | Visualizador de Imagens |
| **24** | `idx 23` | `0x00D0F135` | `0x00D0F134: bl 0x00D04110` | **GRAVADOR DE VOZ — INTERFACE PRINCIPAL** |
| **25** | `idx 24` | `0x00D0F13B` | `0x00D0F13A: bl 0x00D047FC` | **GRAVADOR DE VOZ — GRAVAÇÃO ATIVA (WAV/ADPCM)** |

---

## 4. O QUE É REALMENTE A PÁGINA 10?

A auditoria anterior da AG3 assumiu que a Página 10 era o Gravador fundamentando-se no seguinte trecho da documentação (`NOVA_FIRMWARE_INTEGRATION.md`, linha 31):
> *"Page 10 is the recorder (page10 record/path malloc fail)"*

A análise de literais da rotina `0x00D01728` (alvo do stub da Página 10) desmente categoricamente essa premissa:

```
Offset XIP    Literal 32-bit   String ASCII Apontada
0x00D01820    0x00C4CCB3       "pstr_page10_process"
0x00D01828    0x00C4CC79       "page10_scr_process"
0x00D0182C    0x00C4CC23       "-%s no event: %d \r\n"
0x00D01830    0x00C4CC37       "-%s no type: %d \r\n"
0x00D01834    0x00C4CD6B       "-cur_song:%d,path:%s\n\r"       <--- PARÂMETROS DE MÚSICA!
0x00D01838    0x00C4CC9F       "page10_mbox_process"
0x00D0183C    0x00C4CC4A       "-%s no ctrl_grp: %d \r\n"
0x00D01840    0x00C4CC61       "-%s no msgp->cmd: %d \r\n"
...
0x00C4CCD7    ---              "-page10 record malloc fail!!!"  <--- REGISTRO DE BANCO DB!
```

### O Falso Amigo "Record": Gravação vs Registro de Banco de Dados
- Na arquitetura do SmartLink SL6801, as músicas do cartão SD são catalogadas no banco `0:\DBROOT\db_audio.db`.
- Cada música é uma struct de 542 bytes denominada internamente **`record`** (registro de banco de dados).
- A mensagem de depuração `"-page10 record malloc fail!!!"` refere-se à **alocação de memória para o registro da música atual (`cur_song`)**, e **não a uma gravação de microfone!**
- A Página 10 é acionada exclusivamente quando uma faixa de áudio começa a tocar:
  ```assembly
  // Rotina 0x00D0A336 (Player de Áudio Stock)
  0x00D0A33C: movs r3, #0xa             // Seleciona Página 10
  0x00D0A33E: pop.w {r4, r5, r6, lr}
  0x00D0A342: b.w   #0xd0dae0           // switch_page(..., 10)
  ```

---

## 5. O QUE SÃO AS PÁGINAS 24 E 25 (O VERDADEIRO GRAVADOR)?

A rotina `page24_process` (`0x00D04110`) e a rotina `page25_process` (`0x00D047FC`) são as responsáveis exclusivas pelo aplicativo Gravador de Voz:

1. **Página 24 (`0x00D04110`):**
   - Literal `0x00D04108`: `"page24_record_build_cb"`
   - Constrói a tela de menu do Gravador de Voz, qualidade de gravação (WAV/ADPCM) e lista de gravações existentes.
2. **Página 25 (`0x00D047FC`):**
   - Literais: `"page25_init_record_para"`, `"page25_get_record_filename"`, `"0:\record"`, `"pstr_audio_start_record"`.
   - Controla a captura de áudio do microfone, os buffers de codificação e a escrita no diretório `0:\record`.

---

## 6. COMPARAÇÃO DOS STUBS NO PACOTE NOVA INSTALADO PELO USUÁRIO

Ao examinar os bytes exatos do arquivo `<workspace>/YP3-NOVA-CLAUDE-FINAL-BARRIER\install\pkg\update.up` gravado na flash:

```assembly
; STUB DA PÁGINA 10 (Offset Flash 0x10F0E6 / XIP 0x00D0F0E6):
Stock:  0x00D0F0E6: bl #0xd01728    ; Salta para page10_process (Music Player)
NOVA:   0x00D0F0E6: bl #0xda0570    ; Salta para o Gate A-01 -> NOVA OS!
; -> MODIFICADO PELA NOVA: SIM

; STUB DA PÁGINA 24 (Offset Flash 0x10F134 / XIP 0x00D0F134):
Stock:  0x00D0F134: bl #0xd04110    ; Salta para page24_process (Gravador)
NOVA:   0x00D0F134: bl #0xd04110    ; Salta para page24_process (Gravador)
; -> MODIFICADO PELA NOVA: NÃO! 100% CÓDIGO ORIGINAL STOCK PRESERVADO!
```

---

## 7. VEREDITO FINAL DA FALHA

| Ponto de Análise | Situação no Firmware Gravado | Consequência | Veredito |
| :--- | :--- | :--- | :---: |
| **O que o usuário fez?** | Abriu o aplicativo "Gravador" | O SO despachou a Página 24 | `PROVEN` |
| **O que a Página 24 executou?** | O stub `0x00D0F134` (`bl 0x00D04110`) | Abriu a interface original do Gravador stock | `PROVEN` |
| **Onde a NOVA estava instalada?** | No stub da Página 10 (`0x00D0F0E6`) | O hook NOVA nunca foi tocado nem acionado | `PROVEN` |
| **O Gate A-01 rejeitou a NOVA?** | Não. O Gate sequer foi executado. | O Gate nem chegou a ser chamado pelo hardware | `PROVEN` |
| **O aparelho brickou?** | Não, pois todo o código stock permaneceu operacional. | O SO continuou funcionando normalmente | `PROVEN` |

**A CAUSA RAIZ NÚMERO 1 DA FALHA DE EXECUÇÃO DO NOVA OS É UM DESALINHAMENTO DE HOOK: O PROJETO INSTALOU O SALTO NA PÁGINA 10 (PLAYER DE MÚSICA), MAS TESTOU NA PÁGINA 24 (GRAVADOR).**
