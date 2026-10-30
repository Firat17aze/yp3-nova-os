# Relatório de Mapa de Memória — YP3 NOVA OS (AG2 Integrado)

**Dispositivo Alvo:** Smartlink SL6801 (ARM Cortex-M4, Thumb-2)
**Display:** GC9106 (128×160 RGB565)
**Memória Flash SPI:** 2 MiB (Mapeada em XIP a partir de `0x00C00000`)
**Memória SRAM:** Mapeada a partir de `0x00800000`

---

## 1. Mapa Global de Flash (2 MiB)

| Offset Flash | Endereço XIP | Tamanho | Partição / Região | Descrição / Estado |
|---|---|---|---|---|
| `0x000000..0x00D000` | `0x00C00000..0x00C0D000` | 52 KiB | **BOOTLOADER** | Bootloader proprietário e código de recuperação ROM. **Intacto / Intocado**. |
| `0x00D000..0x00D040` | `0x00C0D000..0x00C0D040` | 64 B | **PARTITION TABLE** | Entradas FIRM (`0xD010`), TONE (`0xD020`), PSMP (`0xD030`). |
| `0x00E000..0x01A0570` | `0x00C0E000..0x00DA0570` | ~1.6 MiB | **FIRM (Stock Code)** | Firmware original stock (RTOS, codecs, drivers, dispatcher). |
| `0x1A0570..0x1A05EC` | `0x00DA0570..0x00DA05EC` | 124 B | **NOVA ENTRY GATE** | Gate Thumb-2 ABI com preservação de `r0=msg` e verificação CRC. |
| `0x1A05EC..0x1A4000` | `0x00DA05EC..0x00DA4000` | ~14.5 KiB | **FIRM PADDING** | Preenchimento nulo garantindo alinhamento e cobertura da partição FIRM. |
| `0x1A4000..0x1E0D6C` | `0x00DA4000..0x00DE0D6C` | 249.196 B | **NOVA OS IMAGE** | Imagem binária do NOVA OS (`nova_fw.bin` = .text + .data). |
| `0x1E0D6C..0x1E0D7C` | `0x00DE0D6C..0x00DE0D7C` | 16 B | **NOVA TRAILER** | Magic `NOVA`, comprimento (249.196) e CRC16-CCITT (`0x28C6`). |
| `0x1E0D7C..0x1FC000` | `0x00DE0D7C..0x00DFC000` | ~108 KiB | **FREE FLASH** | Espaço livre apagado (`0xFF`), antes da partição de configurações. |
| `0x1FC000..0x200000` | `0x00DFC000..0x00E00000` | 16 KiB | **PSMP** | Configurações persistentes do sistema e calibração de fábrica. **Preservado 100%**. |

---

## 2. Mapa de SRAM do Chip (Contexto NOVA)

| Endereço SRAM | Tamanho | Uso no Firmware Stock | Uso no NOVA OS (AG2) |
|---|---|---|---|
| `0x00800000..0x0081E87A` | ~122 KiB | Vetores, RTOS Kernel, TCBs, Stacks das Tarefas | Preservado para serviços do firmware stock. |
| `0x0081E880..0x00823878` | 20.472 B | Buffer de Draw 1 do LCD stock (`0x81E87A`) | **Heap do LVGL 8.0.2 do NOVA** (reutilizado enquanto GUI stock está pausada). |
| `0x00823878..0x0086B000` | ~286 KiB | Fila de mensagens, drivers e buffers do MediaTask | Preservado para reprodução e áudio. |
| `0x0086B000..0x0086B078` | 120 B | Área livre identificada na inicialização stock | **NOVA `.data`** (variáveis estáticas inicializadas). |
| `0x0086B078..0x0086EBB8` | 15.168 B | Área livre identificada na inicialização stock | **NOVA `.bss`** (telas, modelos de dados, buffers de busca). |
| `0x0086EBB8..0x0086EBC4` | 12 B | Área livre identificada na inicialização stock | **NOVA `.noinit`** (estrutura de estado persistente entre reentradas `st`). |
| `0x0086EBC4..0x00870000` | 5.180 B | Área livre identificada na inicialização stock | **Margem de Segurança Livre na RAM**. |
| `0x00870000..0x00876000` | 24 KiB | Alocado pela chamada `0xD66504` no boot stock | Não tocado pelo NOVA para evitar colisão de heap do stock. |

---

## 3. Conformidade das Seções ELF

Comandos de inspeção `objdump -h` e `nm`:
- `.text`: Base `0x00DA4000`, Tamanho `0x0003CCF4` (249.076 B)
- `.data`: VMA `0x0086B000`, LMA `0x00DE0CF4`, Tamanho `0x00000078` (120 B)
- `.bss`: VMA `0x0086B078`, LMA `0x00DE0D6C`, Tamanho `0x00003B40` (15.168 B)
- `.noinit`: VMA `0x0086EBB8`, LMA `0x00DE0D6C`, Tamanho `0x0000000C` (12 B)
- **Total RAM:** 15.300 B / 20.480 B (74,7% utilizado, 25,3% livre).
- **Total Flash:** 249.196 B / 360.448 B (69,1% utilizado, 30,9% livre).
