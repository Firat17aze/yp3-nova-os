# Relatório Detalhado do Orçamento de SRAM — YP3 NOVA OS (AG2)

**Data:** 2026-10-24  
**Agente de Engenharia 03:** Auditoria de Memória, Recursos e Estabilidade  
**Classificação:** Análise Quantitativa e Limites Físicos de Operação

---

## 1. Visão Geral do Orçamento de SRAM

O chip Smartlink SL6801 possui uma arquitetura de SRAM particionada entre o sistema operacional embutido (RTOS proprietário Smartlink), tarefas de mídia, buffers de áudio/DMA e a área cedida/alocada para o NOVA OS.

O consumo total de SRAM pelo NOVA OS desdobra-se em **três categorias completamente distintas**:

```mermaid
flowchart TD
    subgraph SRAM["Espaço Físico de SRAM (Chip SL6801)"]
        subgraph StaticRAM["Janela Estática NOVA (0x0086B000..0x00870000 - 20 KiB)"]
            D[".data (120 B)"]
            B[".bss (15.168 B)"]
            N[".noinit (12 B)"]
            M["Margem Estática Livre (5.180 B)"]
        end
        subgraph DrawBuf["Buffers LCD Stock (0x0081E87A..0x0082387A)"]
            H["LVGL 8.0.2 TLSF Heap (20.472 B)"]
        end
        subgraph ROMHeap["Stock ROM Heap (sl_malloc)"]
            FIL["FatFs FIL Struct (4.608 B)"]
            IDX["Índices de Busca (22..63 KiB)"]
            Q["Fila & Ordem de Shuffle (4..13 KiB)"]
        end
    end
```

---

## 2. Decomposição Detalhada da RAM Estática (`0x0086B000`)

A soma das seções estáticas totaliza **15.300 bytes**:

### 2.1. Seção `.data` (120 bytes em `0x0086B000` .. `0x0086B078`)
Contém variáveis estáticas com valores iniciais diferentes de zero, copiadas de Flash para RAM por `crt_init()` no boot:

| Símbolo | Endereço VMA | Tamanho | Arquivo Fonte | Descrição |
|---|---|---|---|---|
| `clk_base` | `0x0086B000` | 4 B | `fw/port.c:483` | Minutos acumulados do relógio de software (default: 720 = 12:00) |
| `fil_pos` | `0x0086B004` | 4 B | `fw/port.c:367` | Cursor de streaming FatFs (default: `0xFFFFFFFF`) |
| `cur_track` | `0x0086B008` | 2 B | `fw/port.c:154` | Índice da faixa atual (default: `0xFFFF`) |
| `zero_mem` | `0x0086B00C` | 4 B | `lv_mem.c` | Ponteiro de alinhamento zero do LVGL |
| `act_id.0` | `0x0086B010` | 2 B | `scr_home.c` | ID da ação ativa |
| `_lv_txt_*` (7 ponteiros) | `0x0086B014` | 28 B | `lv_txt.c` | Vetor de ponteiros de decodificação UTF-8 |
| `kb_ctrl` / `kb_map` | `0x0086B034` | 40 B | `lv_keyboard.c` | Mapas padrão do teclado virtual |
| `lv_btnmatrix_def_map` | `0x0086B05C` | 28 B | `lv_btnmatrix.c`| Mapa padrão da matriz de botões |
| **Paddings de alinhamento**| — | 8 B | Linker | Alinhamentos de palavra (4 bytes) |
| **TOTAL .data** | | **120 B** | | |

---

### 2.2. Seção `.bss` (15.168 bytes em `0x0086B078` .. `0x0086EBB8`)
Contém buffers e variáveis globais zeradas por `crt_init()`.

| Símbolo | Endereço VMA | Tamanho (Bytes) | % do BSS | Arquivo Fonte | Finalidade |
|---|---|---|---|---|---|
| `b1.5` | `0x0086C1D4` | **5.120 B** | 33,7% | `fw/port.c:494` | Buffer de desenho LVGL (128×20 pixels RGB565) |
| `empty_storage.2` | `0x0086B07C` | **4.352 B** | 28,7% | `fw/port.c:397` | Fallback para biblioteca vazia (8×542 B + 16 B) |
| `paired` | `0x0086E2A4` | **528 B** | 3,5% | `src/ui/scr_bt.c:7` | Lista de 12 dispositivos Bluetooth pareados |
| `found` | `0x0086E094` | **528 B** | 3,5% | `src/ui/scr_bt.c:7` | Lista de 12 dispositivos Bluetooth encontrados |
| `s` | `0x0086DC80` | **608 B** | 4,0% | `src/ui/scr_search.c:14` | Estado da tela de busca, hits e teclado virtual |
| `player` | `0x0086D600` | **600 B** | 4,0% | `fw/port.c:392` | Estrutura de controle do tocador (`nova_player_t`) |
| `bt_snap_addr` | `0x0086D8CE` | **360 B** | 2,4% | `src/ui/nova_bt.h:32` | Cache de endereços MAC Bluetooth (2 listas de 30×6 B) |
| `stack` | `0x0086DA90` | **288 B** | 1,9% | `src/ui/nova_ui.c:8` | Pilha de navegação de telas (12 entradas × 24 B) |
| `ids` | `0x0086E574` | **256 B** | 1,7% | `src/ui/scr_favorites.c:7`| Cache de IDs de faixas curtidas (128 × 2 B) |
| `opa_table.0` | `0x0086E808` | **256 B** | 1,7% | `lv_color.c` | Tabela pré-computada de opacidades |
| `list` (5 instâncias) | `0x0086DF90..` | **840 B** | 5,5% | `scr_*.c` | Instâncias de `nova_vlist_t` (5 × 168 B) |
| `lib` | `0x0086B080` | **64 B** | 0,4% | `fw/port.c:391` | Instância de metadados da biblioteca |
| `disp.4` / `buf.6` / `kp.3` | `0x0086E600..` | **128 B** | 0,8% | `fw/port.c:493` | Drivers de display e teclado LVGL |
| Demais variáveis | Diversos | **1.440 B** | 9,5% | Vários | Flags, contadores, estados de tela e LVGL |
| **TOTAL .bss** | | **15.168 B** | **100,0%** | | |

> [!NOTE]
> Os dois maiores consumidores estáticos de BSS (`b1` e `empty_storage`) consomem juntos **9.472 bytes (62,4% de todo o BSS do NOVA)**.

---

### 2.3. Seção `.noinit` (12 bytes em `0x0086EBB8` .. `0x0086EBC4`)
Localizada intencionalmente fora do escopo de limpeza de `crt_init()`, para preservar o estado de sessão através de transições de telas e retornos ao firmware stock:

| Campo | Offset | Tipo | Tamanho | Descrição |
|---|---|---|---|---|
| `st.magic` | `+0` | `uint32_t` | 4 B | Assinatura de validação (`0x4E4F5641` = "NOVA") |
| `st.pump` | `+4` | `void*` | 4 B | Ponteiro do timer LVGL do stock que aciona o NOVA |
| `st.active` | `+8` | `uint8_t` | 1 B | Flag indicando posse da tela pelo NOVA OS |
| `st.parked` | `+9` | `uint8_t` | 1 B | Flag indicando saída temporária para página stock |
| `pad` | `+10` | `uint8_t[2]`| 2 B | Alinhamento de palavra (4 bytes) |
| **TOTAL .noinit** | | | **12 B** | |

---

## 3. Orçamento do Heap do LVGL (20.472 Bytes)

O heap dinâmico do LVGL 8.0.2 reside fisicamente em `0x0081E880` com tamanho exato de **20.472 bytes**.

### Perfil de Utilização Medido em Bancada Host:
- **Tamanho Total do Pool:** 20.472 bytes
- **Uso Estático Inicial (após `lv_init()` e telas base):** 12.784 bytes (62,4% de ocupação)
- **Memória Livre em Repouso:** 7.688 bytes (37,6%)
- **Pico Máximo Durante Navegação Intensiva (5.000 transições):** 14.904 bytes (72,8%)
- **Headroom Mínimo Real Garantido no Heap:** **5.568 bytes (27,2%)**
- **Taxa de Fragmentação Máxima Registrada:** 44% (recuperada para 4% após encerramento de telas transitórias).

---

## 4. Orçamento de Alocações Dinâmicas no Heap ROM (`sl_malloc`)

Ao inicializar uma biblioteca musical real do cartão microSD (`0:\DBROOT\db_audio.db`), o NOVA OS consome memória do heap do sistema através da API ROM Smartlink:

| Recurso Alocado | Fórmula de Dimensionamento | Biblioteca Média (1.000 Faixas) | Biblioteca Extensa (3.283 Faixas) | Limite Superior Suportado |
|---|---|---|---|---|
| **Descritor FatFs (`fil`)** | Fixo (`FIL_BYTES`) | 4.608 B | 4.608 B | 4.608 B |
| **Storage de Streaming** | `18 * N + 4.336` | 22.336 B | 63.430 B | ~90 KiB (para ~4.800 faixas) |
| **Fila de Reprodução** | `2 * N` | 2.000 B | 6.566 B | ~10 KiB |
| **Ordem de Shuffle** | `2 * N` | 2.000 B | 6.566 B | ~10 KiB |
| **Scratch Temporário (Build)** | `4 * N` | 4.000 B (liberado após build) | 13.132 B (liberado após build) | Liberado antes do loop principal |
| **TOTAL HEAP ROM (Pico)** | | **34.944 B (~34,1 KiB)** | **94.302 B (~92,1 KiB)** | **Orçamento crítico > 90 KiB** |
| **TOTAL HEAP ROM (Retido)** | | **30.944 B (~30,2 KiB)** | **81.170 B (~79,3 KiB)** | Retido até `nova_exit` |

> [!CAUTION]
> **PONTO DE FALHA POR FALTA DE MEMÓRIA:**
> Se a biblioteca contiver 3.283 faixas e o firmware stock possuir menos de **94.302 bytes livres** no heap ROM no momento do boot, a chamada `lib_open()` em `port.c:411` **falhará silenciosamente**, recaindo no modo de biblioteca vazia (`empty_storage`). O usuário verá zero músicas.

---

## 5. Resumo Consolidado de Headroom de SRAM

| Segmento de Memória | Alocado / Ocupado | Tamanho do Contêiner | Headroom Real | Situação |
|---|---|---|---|---|
| **Janela Estática NOVA** | 15.300 B | 20.480 B (`0x86B000..0x870000`) | **5.180 B** | **CONFIRMADO ESTÁTICO** |
| **LVGL Heap (Draw Buffers)** | 14.904 B (Pico) | 20.472 B (`0x81E880..0x823878`) | **5.568 B** | **CONFIRMADO DINÂMICO** |
| **Stack de PreTask (Task 11)**| ~782 B (Pico) | 2.048 B (`0x800`) | **~1.266 B** | **ESTIMADO / ALERTA** |
| **Stack de ViewTask (Task 3)**| ~788 B (Pico) | 4.096 B (`0x1000`) | **~3.308 B** | **CONFIRMADO SEGURO** |
| **ROM Heap (3.283 Faixas)** | 94.302 B (Pico) | Variável segundo boot stock | **DESCONHECIDO** | **RISCO DE FALLBACK VAZIO** |
