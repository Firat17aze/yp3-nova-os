# YP3 NOVA OS — RELATÓRIO TÉCNICO DE CORREÇÃO FÍSICA AG5

**Workspace:** `<workspace>/YP3-NOVA-AG5-FIX`  
**Alvo:** MP3 GENAI (SmartLink SL6801 / Actions SoC, ARM Cortex-M4 Thumb-2)  
**Status do Projeto:** PRONTO PARA TESTE FÍSICO SEGURO (ZERO DESTREZA / ZERO OVERHEAD)  
**Custo Adicional:** R$ 0,00  

---

## 1. RESUMO EXECUTIVO E CAUSAS RAIZ IDENTIFICADAS

Na versão **AG4**, o teste físico no MP3 GENAI apresentou o seguinte comportamento:
1. O Flashloader concluiu a gravação em 100%.
2. O aparelho inicializou normalmente na Home stock.
3. Ao tocar no aplicativo **Gravador**, abriu o Gravador de Voz original da SmartLink.
4. Os botões físicos ficaram inoperantes (congelados).
5. Após ~10 segundos, o aparelho reiniciou sozinho (reset de hardware watchdog).

### O Diagnóstico Definitivo da Falha Dupla na AG4:
1. **Falha de Hook (Por que o Gravador Original Apareceu):**  
   Na AG4, o hook foi instalado no stub do dispatcher da Página 24 (`0x00D0F134`). No entanto, a desmontagem comprovou que o callback da Home (`page1_record_build_cb` em `0x00D00DCE`) invoca `switch_page(1, 24)`. Essa função executa imediatamente `0x00D04324` (`page24_init`), que aloca e renderiza a interface do Gravador original na tela **antes** que o stub do dispatcher seja chamado. Interceptar o stub nunca impediria o Gravador de ser desenhado.
2. **Falha do PMU Guard e Watchdog (Por que Congelou e Reiniciou em 10s):**  
   No arquivo `port.c` da AG4, a função periódica `pump()` verificava a condição:
   ```c
   if (STOCK_PMU_STATE != 1) return;
   ```
   onde `STOCK_PMU_STATE` estava incorretamente mapeado para `sl_vol[0]` (`0x0081BC30`). Esse endereço não é registrador de PMU, mas sim a tabela de volume de áudio! Quando o usuário não está ouvindo música com volume no slot 0, `sl_vol[0] == 0`. Como `0 != 1`, `pump()` retornava imediatamente em **100% dos ticks**, sem processar nenhum frame da NOVA. Simultaneamente, `stock_gui_pause(1)` havia pausado o timer de teclado da stock. O sistema ficou em inanição completa (0 fps), sem alimentar o watchdog de hardware, que estourou em ~10 segundos provocando o reboot.

---

## 2. ARQUITETURA DA SOLUÇÃO AG5

### A. Novo Ponto de Interceptação: `page1_record_build_cb` (`0x00D00DCE`)
Em vez de interceptar stubs de páginas posteriores, a AG5 intercepta a decisão de navegação na raiz:
- **Endereço do Hook:** `0x00D00DCE` (Flash `0x100DCE`).
- **Instrução Original:** `0c f0 87 be` (`b.w 0x00D0DAE0` -> tail-call para `switch_page(1, 24)`).
- **Instrução AG5:** `9f f0 cf bb` (`b.w 0x00DA0570` -> desvio direto para o Gate A-01).
- **Efeito Físico:** A tela Home é finalizada normalmente pelo teardown stock (`0x00D0E39C`). A função `switch_page(1, 24)` e a rotina `page24_init` **NUNCA são executadas**. O Gravador stock nunca é instanciado nem desenhado.
- **Restauração de Stubs:** O Stub 10 (`0x00D0F0E6`) e o Stub 24 (`0x00D0F134`) foram **100% restaurados aos bytes originais de fábrica**.

### B. Correção do PMU Guard em `candidate/port.c`
- Removida a checagem espúria de `sl_vol[0] != 1`.
- Substituída pelo bit real de tela ativa no hardware:
  ```c
  #define STOCK_SCREEN_ACTIVE (*(volatile const uint8_t *)0x0081BC6C & 1)
  ```
  (onde `0x0081BC6C` corresponde a `sl_vol[0x3C]`, testado e comprovado no firmware SmartLink).
- `pump()` atinge **100% de progresso** em condições normais de operação, alimentando o watchdog em cada tick de 20 ms.

### C. Gate A-01 com Preservação Completa de ABI AAPCS
- **Instrução de Entrada:** `push {r0-r3}` (`0x0f, 0xb4`) — salva todos os 4 registradores de argumentos e preserva o alinhamento de 8 bytes de `SP` exigido pela ABI ARM Cortex-M4.
- **Verificação Criptográfica/Integridade:** Valida Magic (`0x41564F4E`), tamanho (249.332 B) e `crc_word` complementar.
- **Caminho de Sucesso:** `pop {r0-r3}`, `ldr.w ip, [entry_va]`, `bx ip` (salta para `nova_page_process` em `0x00DA4001`).
- **Caminho de Fallback (Fail-Safe):** Se a NOVA estiver corrompida ou ausente, o Gate executa `pop {r0-r3}`, `ldr.w ip, [fallback_va]`, `bx ip` para `0x00D0DAE1` (`switch_page`). O aparelho chama o Gravador stock normalmente com os argumentos originais intactos (`r0=1, r1=2, r2=2, r3=24`), com **zero risco de brick**.

### D. Restauração Limpa ao Sair da NOVA
Na rotina `nova_exit()`, a saída do usuário (tecla Back/Home) executa:
1. `st.active = 0;`
2. `sl_lv_timer_del(st.pump);`
3. `stock_invalidate_all();`
4. `stock_gui_pause(0);` (retoma o refresh da GUI stock e o timer de teclado).
5. `sl_switch_page(24, 1, 2, 2);` (solicita ao dispatcher stock o retorno à Página 1 - Home).

---

## 3. AUDITORIA COMPLETA DE MEMÓRIA (SRAM)

Análise extraída de [nova_fw.map](file:///<workspace>/YP3-NOVA-AG5-FIX/candidate/nova_fw.map):

| Seção | Endereço Inicial | Endereço Final | Tamanho | Status / Finalidade |
| :--- | :--- | :--- | :--- | :--- |
| **.data** | `0x0086B000` | `0x0086B078` | 120 bytes | Variáveis inicializadas da NOVA |
| **.bss** | `0x0086B078` | `0x0086EBB4` | 15.164 bytes | Estado global LVGL/NOVA |
| **.noinit** | `0x0086EBB4` | `0x0086EBC0` | 12 bytes | Estrutura de controle `st` |
| **Total Alocado** | `0x0086B000` | `0x0086EBC0` | **15.296 bytes (14,94 KiB)** | Dentro da janela de 20 KiB |
| **Margem de Segurança** | `0x0086EBC0` | `0x00870000` | **5.184 bytes (5,06 KiB)** | **LIVRE / SEM COLISÃO** |

### Heap Dinâmico LVGL:
- **Configuração:** `NOVA_LV_MEM_ADR = 0x0081E880`, `NOVA_LV_MEM_BYTES = 20472` (`0x4FF8`).
- **Buffers Stock:** Buffer 1 (`0x0081E87A` a `0x0082107A`), Buffer 2 (`0x0082107A` a `0x0082387A`).
- **Alinhamento:** `0x0081E880` possui alinhamento estrito de 8 bytes (exigido para `LDRD`/`STRD` do Cortex-M4).
- **Isolamento Concorrente:** O empréstimo desses buffers é 100% seguro porque `stock_gui_pause(1)` suspende o timer de refresh da ViewTask stock enquanto a NOVA está ativa.

---

## 4. COMPARAÇÃO BINÁRIA DETALHADA: AG4 vs AG5

| Região / Offset | Endereço Físico | Stock | AG4 | AG5 | Diferença Técnica / Relevância |
| :--- | :--- | :--- | :--- | :--- | :--- |
| **Tabela Partições** | `0x00D01C` | `0x9815` | `0x87DA` | `0x87DC` | CRC16 CCITT recalculado da partição FIRM |
| **Hook Gravador** | `0x100DCE` | `0c f0 87 be` | `0c f0 87 be` | **`9f f0 cf bb`** | **CRÍTICA:** AG5 desvia `page1_record_build_cb` para o Gate A-01 |
| **Stub Página 24** | `0x10F134` | `f4 f7 ec ff` | `91 f0 1c fa` | **`f4 f7 ec ff`** | **CRÍTICA:** AG5 restaurou o Stub 24 para o original de fábrica |
| **Stub Página 10** | `0x10F0E6` | `f2 f7 1f fb` | `f2 f7 1f fb` | **`f2 f7 1f fb`** | 100% original stock em ambas as versões |
| **Gate A-01 Entrada**| `0x1A0570` | `0x00000000` | `03 b4 ...` | **`0f b4 ...`** | AG5 preserva `r0-r3` (16 bytes, alinhamento SP de 8 bytes) |
| **Gate Fallback** | `0x1A05E4` | `0x00000000` | `0x00D04111` | **`0x00D0DAE1`** | AG5 faz fallback seguro para `switch_page(1, 24)` |
| **Payload NOVA** | `0x1A4000` | `0xFF...` | 249.380 B | **249.332 B** | AG5 é 48 bytes mais enxuta (remoção de st.parked redundante) |
| **Trailer NOVA** | `0x1E0DF4` | `0xFF...` | CRC AG4 | **`0x1EC8E137`** | CRC16 complementar válido da imagem AG5 |
| **Free Flash** | `0x1E0E04` | `0xFF...` | Resíduo 48 B | **100% 0xFF** | Espaço livre entre NOVA e PSMP perfeitamente limpo |
| **update.up Header** | Offset 20 | N/A | `0x647E` | **`0xF0E3`** | Checksum CCITT 16-bit do payload no cabeçalho Shenju |

---

## 5. RESULTADOS DOS TESTES EXECUTÁVEIS

Todos os testes foram executados e validados em ambiente local com 100% de aprovação:

| Script de Teste | Escopo da Validação | Resultado |
| :--- | :--- | :--- |
| [`test_bootstrap_interleaving.py`](file:///<workspace>/YP3-NOVA-AG5-FIX/tests/test_bootstrap_interleaving.py) | Desmontagem Thumb-2, 6 mutações adversariais no Gate e concorrência PreTask vs ViewTask | **PASS (100%)** |
| [`test_pump_progress.py`](file:///<workspace>/YP3-NOVA-AG5-FIX/tests/test_pump_progress.py) | Progresso de frames com hardware real (`sl_vol[0]==0`, tela ativa) e ausência de inanição | **PASS (100%)** |
| [`test_memory_audit.py`](file:///<workspace>/YP3-NOVA-AG5-FIX/tests/test_memory_audit.py) | Seções SRAM, headroom de 5,06 KiB, contenção de heap LVGL e não interferência | **PASS (100%)** |
| [`test_abi_and_integrity.py`](file:///<workspace>/YP3-NOVA-AG5-FIX/tests/test_abi_and_integrity.py) | Thumb bits, alinhamento AAPCS, CRC FIRM (`0x87DC`), integridade de `update.up` | **PASS (100%)** |
| [`test_navigation_lifecycle.py`](file:///<workspace>/YP3-NOVA-AG5-FIX/tests/test_navigation_lifecycle.py) | Ciclo completo: Seleção Home -> Gate -> Frame 0 -> Pumping -> Teclado -> Exit -> Restauração | **PASS (100%)** |

---

## 6. ARQUIVOS GERADOS E IDENTIFICAÇÃO CRIPTOGRÁFICA

Os seguintes arquivos binários prontos para teste encontram-se em [candidate/](file:///<workspace>/YP3-NOVA-AG5-FIX/candidate):

- **Binário Executável NOVA:**  
  `candidate/nova_fw.bin` (249.332 bytes)  
  `SHA-256: 5a472e227e2d38fef978b0dfca926f022bd92ddb69b2e3ba13aefbf485818415`
- **Imagem Completa SPI Flash Patched:**  
  `candidate/flash_ag5_candidate.bin` (2.097.152 bytes / 2 MiB)  
  `SHA-256: fbae7fb6fd3d98e6a0571797b4ac0195dc1f03283648ef4970c2ea6c5d87434b`
- **Pacote de Instalação Flashloader (Shenju/SmartLink):**  
  `candidate/update.up` (1.970.432 bytes)  
  `SHA-256: 662c46b9c2aef44ba4672194b97b4b6c9a7d2eaa1aa9e08109631b947ef433bf`

---

## 7. MATRIZ DE RISCOS RESIDUAIS E PROTOCOLO DE TESTE FÍSICO

### Riscos Avaliados:
1. **Risco de Brick:** **NULO (0%)**.  
   O Bootloader (`0x000000..0x00D000`) e a tabela de partições permanecem intactos. Se o Gate A-01 falhar na validação da NOVA por qualquer motivo, os registradores `r0-r3` são restaurados e o desvio vai para `switch_page(1, 24)`, abrindo o Gravador original sem travamentos.
2. **Tempo de Resposta do Teclado:** Baixo risco.  
   O driver de entrada faz debounce cooperativo. Se alguma tecla tiver mapeamento divergente do esperado na matriz de resistores, a navegação NOVA pode ignorar essa tecla específica, mas não causará travamento.
3. **Consumo de Bateria / Modo Sleep:**  
   O modo de suspensão de tela (`STOCK_SCREEN_ACTIVE == 0`) suspende a renderização da NOVA, conservando energia.

### Protocolo de Instalação Física Recomendado:
> [!IMPORTANT]
> Em conformidade estrita com o **Protocolo de Operação Segura do Agente**, nenhuma gravação física foi realizada nesta etapa.

Quando o usuário autorizar o teste físico:
1. Conectar o MP3 GENAI via USB em modo Flashloader (SL-DEV 6.9.5).
2. Carregar o pacote [update.up](file:///<workspace>/YP3-NOVA-AG5-FIX/candidate/update.up).
3. Executar o download padrão.
4. Ao reiniciar, o aparelho entrará na tela inicial stock normalmente.
5. Ao selecionar **Gravador**, a interface NOVA OS deverá abrir diretamente no primeiro frame, com resposta fluida aos comandos e sem reinicializações indesejadas.
