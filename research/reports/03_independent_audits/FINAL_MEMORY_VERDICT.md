# Veredito Final de Memória, Desempenho e Estabilidade

**Operação:** MEMORY & STABILITY AUDIT — AGENTE 03  
**Data de Emissão:** 2026-10-24  
**Referência Alvo:** YP3 NOVA OS — Candidata AG2 Integrada  
**Status Oficial:** `OFFLINE_PASS (COM RESTRIÇÕES CRÍTICAS DE BANCADA)`

---

## 1. Classificação de Maturidade do Firmware

```text
===============================================================================
                       CLASSIFICAÇÃO DE MATURIDADE:
                              OFFLINE_PASS
===============================================================================
```

> [!CAUTION]
> **AVISO EXPRESSO DE SEGURANÇA FÍSICA:**
> A classificação `OFFLINE_PASS` atesta exclusivamente que o firmware atende a todos os requisitos matemáticos, estáticos e de simulação em ambiente host (> 95.882 verificações aprovadas, zero memory leaks cumulativos, consumo de stack dentro dos limites calculáveis e conformidade de mapa ELF).
>
> **ESTA CLASSIFICAÇÃO NÃO AUTORIZA A GRAVAÇÃO NO MP3 FÍSICO.**
> A instalação física permanece formalmente bloqueada até que as investigações de concorrência de hardware (A-08) e recuperação física em bancada (C-01) sejam homologadas com instrumentação externa.

---

## 2. Respostas Conclusivas aos Nove Itens Mandatórios

### 1. Margem Real de SRAM Demonstrável
- **Margem Estática Linker Script (Janela `0x86B000..0x870000`):** **5.180 bytes livres**.
  - *Significado Real:* É uma margem estática de alocação de BSS antes de colidir com o pool registrado pelo boot original em `0x00870000`. Não é heap e não é stack utilizável em runtime.
- **Margem Dinâmica no Heap LVGL (`0x81E880..0x823878`):** **5.568 bytes livres no pico de estresse (27,2% de folga)**.
  - Consumo nominal: 12.784 bytes (62,4%).
  - Pico durante 5.000 transições: 14.904 bytes (72,8%).
- **Margem Inferior (Gap Stack Reset Stock `0x86AE98`):** **360 bytes** de separação física.

---

### 2. Margem de Stack Verificável
- **PreTask (Tarefa 11, Orçamento Total: 2.048 B):**
  - Consumo máximo conhecido do NOVA (`nova_page_process` -> `lib_open` -> FatFs): **~932 bytes**.
  - **Margem mínima demonstrável:** **~1.116 bytes livres (54,5% de folga)**.
- **ViewTask (Tarefa 3, Orçamento Total: 4.096 B):**
  - Consumo máximo conhecido do NOVA (`pump` -> `lv_timer_handler` -> render 4x): **~974 bytes**.
  - **Margem mínima demonstrável:** **~3.122 bytes livres (76,2% de folga)**.

---

### 3. Consumo de Heap
- **Heap LVGL (20.472 B):** Estável, sem vazamentos após 5.000 transições (+16 B de deriva residual / coalescência TLSF).
- **Heap ROM Stock (`sl_malloc`):**
  - Biblioteca vazia: 0 bytes.
  - Biblioteca com 1.000 faixas: ~34,1 KiB no pico.
  - Biblioteca com 3.283 faixas: **94.302 bytes (~92,1 KiB no pico)**.
  - Exige que o boot original tenha pelo menos ~95 KiB livres no ROM heap para não acionar o fallback de biblioteca vazia.

---

### 4. Maiores Riscos de Corrupção de Memória
1. **Condição de Corrida na Tomada de Tela (PreTask vs ViewTask):** Se PreTask for preempitada durante `lv_init()` antes de desativar os timers de ViewTask, o heap TLSF em `0x0081E880` pode sofrer escrita concorrente de pixels pelo renderer original.
2. **Desreferência não Sanitizada em Reset Quente (`port.c:591`):** Tentativa de ler `*(void **)((uint8_t *)st.pump + 8)` se `st.pump` for corrompido por instabilidade térmica ou brown-out.
3. **Variáveis Estáticas Declaradas em Header (`src/ui/nova_bt.h`):** Risco de geração de cópias divergentes em BSS.

---

### 5. Defeitos Reproduzidos no Laboratório
1. **HOT-01 (Travamento Severo de I/O em Favoritos):** `fav_list()` executa 8.480 operações de leitura de disco para 64 favoritos em 3.283 faixas, gerando travamento síncrono de **8,5 s a 192 s** na interface física.
2. **HOT-02 (Churn Excessivo de Alocações em Listas):** 24 chamadas a `lv_mem_alloc()` e `lv_mem_free()` a cada evento de scroll no virtual list.
3. **HOT-03 (Flicker e Destruição de Tela no Play/Pause):** Chamada desnecessária a `nova_ui_rebuild()` ao alternar reprodução na tela Home.
4. **BUF-01 (Truncamento de Metadados):** Buffer `line[136]` trunca álbuns longos na tela Now Playing.
5. **BUF-03 (Comportamento Indefinido C11):** Subtração de ponteiros externos em `crt_init()`.

---

### 6. Testes de Estresse Executados
- 8 Suítes Oficiais da AG2: **90.882 checks aprovados com 0 falhas**.
- 5.000 Transições Contínuas de Tela (Screen Churn): **0 falhas, 0 leaks**.
- 1.000 Rotações de Carrossel + 200 Trocas de Tema: **0 falhas**.
- 10.000 Eventos de Scroll no Virtual List: **0 bytes de deriva de memória**.
- 50.000 Ciclos de Wraparound do Anel de Shuffle: **0 corrupções de índice**.
- 15 Cenários Adversariais de Busca e UTF-8: **100% aprovados**.
- Profiling de I/O em Favoritos com Simulação de Hardware SPI.

---

### 7. Otimizações Mais Relevantes Propostas
- **OPT-01:** Redução de 8.480 para 64 leituras em favoritos (elimina congelamento de 8,5 s).
- **OPT-02:** Adoção de `lv_label_set_text_static` no Virtual List (elimina 24 mallocs por scroll).
- **OPT-03:** Atualização local do label do mini-player na Home (elimina destruição de 30+ objetos).
- **OPT-04:** Sanitização defensiva de endereço em `st.pump` contra HardFault.
- **OPT-05:** Centralização formal de variáveis de Bluetooth eliminando cópias em header.
- **OPT-06:** Expansão do buffer `line` para 164 bytes em `scr_now.c`.

---

### 8. O que Permanece Desconhecido (Limitações da Auditoria Offline)
- **Comportamento de Stack das ISRs Proprietárias:** Se alguma interrupção de rádio Bluetooth ou decodificação MP3 rodar na stack de processo (`PSP`) em vez da stack principal (`MSP`).
- **Disponibilidade Real do Heap ROM em Aparelhos com Cartões Grandes:** A quantidade exata de RAM livre retornada por `sl_heap_free()` em um dispositivo real inicializado com cartões microSD de 32 GB ou 64 GB.
- **Contenção no Barramento SPI Compartilhado:** Latência de escrita no display GC9106 enquanto o driver de áudio decodifica simultaneamente faixas FLAC ou MP3 em alta taxa de amostragem.

---

### 9. Mudanças Concretas Recomendadas para a Futura AG3
1. Aplicar o patch auditado `experimental_patches/01_ag3_memory_safety_optimizations.patch`.
2. Substituir a busca linear de `fav_list()` por um mapa indexado em RAM.
3. Configurar os labels de `nova_vlist_t` como estáticos para erradicar a fragmentação durante a navegação.
4. Manter o bloqueio de gravação física até a homologação dos agentes A-08 e C-01.
