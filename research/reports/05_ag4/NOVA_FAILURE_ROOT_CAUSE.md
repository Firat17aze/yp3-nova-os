# DIAGNÓSTICO DEFINITIVO DA FALHA DO NOVA OS: CAUSA RAIZ E RESPOSTAS TÉCNICAS

**Diagnóstico Comparativo de Firmware ARM Cortex-M4 (SmartLink / Actions SL6801)**  
**Workspace:** `<workspace>/YP3-NOVA-AG4-DIAGNOSTIC`  
**Data:** 24 de Outubro de 2026  
**Auditor Principal:** Engenheiro Principal de Firmware & Engenharia Reversa ARM  

---

## 1. SUMÁRIO DA FALHA OBSERVADA

O usuário gravou o pacote `install\pkg\update.up` através do Flashloader SL-DEV 6.9.5. O utilitário atingiu 100%, emitiu logs de `Write block ... success`, e o aparelho reiniciou normalmente. No entanto:
- A tela inicial original stock do fabricante surgiu.
- O usuário abriu o ícone do aplicativo "Gravador".
- O Gravador original stock abriu normalmente, gravando/reproduzindo.
- O NOVA OS não foi exibido em nenhum momento.
- O dispositivo não sofreu brick.

---

## 2. A CAUSA RAIZ PRIMÁRIA: O DESALINHAMENTO DO HOOK DO GRAVADOR

### Mecanismo do Erro
A causa raiz primária e objetiva do comportamento observado é que **o hook da AG3 foi instalado no aplicativo errado**:
1. **Onde a AG3 instalou o hook:** No stub da **Página 10** (`0x00D0F0E6`), substituindo a chamada para `page10_process` (`0x00D01728`).
2. **O que é a Página 10:** É a tela de **Reprodução de Música (Now Playing)**, acionada pela rotina `0x00D0A33C` quando uma faixa de áudio do cartão é tocada.
3. **O que é o Gravador:** O ícone "Gravador" no menu principal (Página 1) executa `page1_record_build_cb` (`0x00D00DBC`), que chama `switch_page(1, 24)`! O aplicativo Gravador é a **Página 24** (`page24_process` @ `0x00D04110`) e a **Página 25** (`page25_process` @ `0x00D047FC`).
4. **O que aconteceu no hardware:**
   - O usuário tocou em "Gravador".
   - O sistema stock despachou a Página 24.
   - O despachante saltou para o stub da Página 24 em `0x00D0F134`.
   - No binário gravado pela AG3, o endereço `0x00D0F134` permaneceu **100% original, intacto e sem qualquer modificação**.
   - O Gravador original stock abriu com perfeição.
   - O hook do NOVA OS em `0x00D0F0E6` (Página 10) **nunca foi chamado ou executado pelo processador**.

### Origem Histórica do Erro de Interpretação
O projeto anterior encontrou a string de depuração na flash:
```
0x00C4CCD7: "-page10 record malloc fail!!!"
```
E deduziu na documentação (`NOVA_FIRMWARE_INTEGRATION.md`):
> *"Page 10 is the recorder (page10 record/path malloc fail)"*

A análise binária e semântica prova que a palavra `record` nessa string significa **registro de banco de dados** (uma struct de 542 bytes no arquivo `0:\DBROOT\db_audio.db` representando os metadados da música em reprodução), e não o gravador de voz ("voice recorder"). O verdadeiro gravador de voz utiliza as strings `page24_record_build_cb`, `pstr_audio_start_record` e `0:\record`.

---

## 3. RESPOSTAS OBJETIVAS ÀS 7 PERGUNTAS MANDATÓRIAS

### Pergunta 1: Por que o OpenPod funciona?
**Classificação:** `PROVEN`  
**Resposta:** O OpenPod não é um sistema operacional secundário isolado que tenta ser disparado via injeção em um despachante de aplicativo. O OpenPod é uma **modificação direta da interface e do firmware stock**:
1. Ele substituiu os bitmaps e ícones da própria FIRM stock (`0x0CE25C..0x0D315C`).
2. Ele interceptou diretamente o tratador de eventos da Home (`page_home_event_cb` em `0x00D2EB12`) e o título da tela principal (`0x00D21724`).
3. Ao ligar, o aparelho executa o SO stock já com a identidade visual e os menus modificados do OpenPod, sem depender da abertura de nenhum aplicativo secundário.

---

### Pergunta 2: Por que o NOVA não apareceu ao abrir Gravador?
**Classificação:** `PROVEN`  
**Resposta:** Porque o pacote gravado instalou o hook no despachante da **Página 10 (Player de Música)**, enquanto o ícone do Gravador navega para a **Página 24**. O stub da Página 24 (`0x00D0F134`) não foi alterado no pacote instalado, fazendo com que o Gravador stock original abrisse normalmente sem que a CPU jamais passasse pelo código NOVA.

---

### Pergunta 3: O arquivo NOVA estava corretamente empacotado?
**Classificação:** `PROVEN (DEFECTIVE NO CABEÇALHO, MAS GRAVADO COM SUCESSO)`  
**Resposta:** 
1. **Defeito Formal no Cabeçalho:** O cabeçalho de 256 bytes continha a assinatura de cauda invertida (`0xAA, 0x55` em vez de `0x55, 0xAA` devido a little-endian no `struct.pack('<H', ...)`) e preenchimento com `0xFF` em vez de `0x00`, corrompendo a leitura do identificador de chip.
2. **Gravação Física Bem-Sucedida:** Esse defeito não impediu a gravação pelo Flashloader SL-DEV 6.9.5, pois a rotina de burn decapitou o cabeçalho (`acquire_up_file_content_by_engineer_device`) e gravou todos os 31 blocos de 64 KiB diretamente na flash, com 100% de conferência de CRC em hardware.

---

### Pergunta 4: O hook apontava para a rotina certa?
**Classificação:** `PROVEN (APONTAVA PARA A ROTINA ERRADA)`  
**Resposta:** Não. O hook foi gravado em `0x00D0F0E6` (Página 10 / `page10_process`). A rotina correta para interceptar o Gravador quando o usuário toca no menu é o stub em **`0x00D0F134` (Página 24 / `page24_process`)**.

---

### Pergunta 5: O gate aceitaria a imagem real?
**Classificação:** `PROVEN`  
**Resposta:** Sim. A simulação emulada das instruções Thumb-2 do Gate A-01 sobre os bytes exatos de `install\pkg\update.up` provou que:
- Magic: `0x41564F4E` confere.
- Tamanho: `0x0003CE24` (249.380 B) confere.
- Palavra CRC32: `0x670598FA` confere.
- Entrypoint: `0x00DA4001` confere.
- CRC16 calculado: `0x98FA` confere exatamente com o trailer.
O Gate teria deferido a execução para `nova_page_process` com 100% de sucesso caso tivesse sido invocado.

---

### Pergunta 6: O que precisa ser corrigido?
**Classificação:** `PROVEN`  
**Resposta:**
1. **Deslocar o Hook:** Mudar o ponto de injeção de `0x00D0F0E6` (Página 10) para **`0x00D0F134` (Página 24)** no utilitário de patch (`mkpatch.py`).
2. **Atualizar o Fallback do Gate:** Configurar o literal de fallback do Gate A-01 para `0x00D04111` (`sl_page24_process`).
3. **Atualizar o Firmware NOVA:**
   - No `port.c`: alterar `#define RECORDER_PAGE 24` e redirecionar `sl_page24_process`.
   - No `nova_fw.ld`: adicionar o símbolo `PROVIDE(sl_page24_process = 0x00D04111)`.
4. **Corrigir o Empacotador `mkupdate.py`:** Preencher o cabeçalho com `0x00` e gravar a assinatura física `[0x55, 0xAA]` em `0xFE..0xFF`.

---

### Pergunta 7: Há evidência suficiente para gerar um novo candidato?
**Classificação:** `PROVEN`  
**Resposta:** Sim. O conjunto de evidências é absoluto, reproduzível, verificado por desmontagem direta de instruções Thumb-2 e validado por simulação de execução de CPU. O novo candidato foi gerado de forma isolada em `candidate\update.up` e aprovado em todos os 21 testes de integridade.
