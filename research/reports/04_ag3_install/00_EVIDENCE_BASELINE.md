# 00 — EVIDENCE BASELINE (Operação CLAUDE FINAL BARRIER)

Data: 2026-10-24 · America/Sao_Paulo · Custo externo adicional: **R$ 0,00** (só toolchains já presentes: ARM GNU 14.2, Python 3.14, capstone 5.0.6, unicorn 2.1.4).

Workspace de escrita exclusivo: `<workspace>/YP3-NOVA-CLAUDE-FINAL-BARRIER`. Nenhuma fonte somente-leitura foi alterada; nenhum merge; nenhum pacote `update.up`; nenhuma operação física no MP3.

## Classes de evidência (usadas em todos os relatórios)
`PROVEN_BINARY` (bytes ARM/Thumb-2 ou estruturas binárias) · `PROVEN_SOURCE` (fluxo do código-fonte) · `PROVEN_HOST` (teste host pertinente) · `MODEL_ONLY` (modelo sintético) · `INFERRED` · `UNKNOWN` · `REFUTED`.

## Candidata examinada (identidade confirmada por SHA-256 próprio)
| Arquivo | SHA-256 | Classe |
|---|---|---|
| AG2 `source/fw/port.c` | `9a64f316ae9fb6be4b18dfd1ed0816813c20158593ceb7f5086060a7bc7d8ebd` | entrada |
| AG2 `artifacts/nova_fw.elf` | `c25d7a6e384ecd214919c5015068d9b87bb3c2e8ae7cdff6b2154c349f7146c2` | entrada |
| AG2 `artifacts/nova_fw.bin` | `a91a0f06d5438c2291fabce2e52f95ab4077ddae95c22562e8fd7337e7bde1c2` | entrada |
| AG2 `artifacts/port.o` | `1f099dc5957c95918c09da45572d85f14a803007daaa82636e6ef36eb33f95bb` | entrada |
| stock dump `flash_run1.bin` | `<sha256 of private full-chip dump>` | entrada |
| `readback_pre_20261023.bin` | `<sha256 of private full-chip dump>` | entrada |

`flash_run1.bin` == `flash_run2.bin` (SHA idêntico). `readback_pre` difere do histórico (ver `14_PSMP_PROVENANCE.md`).

## Premissas dos agentes anteriores — conferidas de forma independente
| Premissa anterior | Veredito desta operação | Evidência |
|---|---|---|
| A08-01: `lvgl_busy` em `.bss`, apagada por `crt_init()` | **CONFIRMED** | `nova_fw.nm` (`0086d8a4 b lvgl_busy`, `_sbss..=_ebss`); disassembly `da406a strb`→`da407a memset`; emulação Unicorn (abaixo) |
| A08-02: `pump()` inanição dentro do handler stock | **CONFIRMED** | ROM `0xD590B4` grava `already_running`/`timer_act`; `pump` lê e retorna; emulação Unicorn mostra 0 progresso |
| A-01: mutações de complemento-CRC e `entry` do trailer aceitas | **CONFIRMED como comportamento de projeto, NÃO falha de segurança** | gate (`0xDA0570`) só lê sua própria cópia de crc/entry (pool em FIRM); ver `10_A01_TRAILER_CONTRACT.md` |
| "SL6801 é uniprocessador; não há SMP/AMP; núcleos não executam simultaneamente" (SECURITY-A08 §2) | **REFUTED / UNVERIFIED** | existe registrador de contexto em `0x4000000C` lido por `0x804EDC`; mailbox de hardware em `0x40070000`; ViewTask é tarefa *remota* (tipo 1, contexto 2); ver `02`/`04` |
| Single-Owner GUI é a direção correta | **CONFIRMED (princípio)**; sketch anterior insuficiente no bootstrap | ver `04_A08_ARCHITECTURE_DECISION.md` |
| C-01 (recuperação física / atomicidade) | **permanece OPEN/BLOCKED** | ver `12`/`13` |

## Mapa de tarefas stock (PROVEN_BINARY — `tools/task_inventory.py` decodifica cada `task_create` 0xD6ACAC)
| Nome | id | tipo | contexto | entry | prio | stack |
|---|---|---|---|---|---|---|
| MainTask | 1 | 0 local | 0 | 0xCF7E75 | 1 | 1024 |
| TransmitTask | 2 | 0 | 0 | 0xD40451 | 4 | 512 |
| **ViewTask** | **3** | **1 remota** | **2** | 0xCF8211 | — | 4096 |
| bt_host_task | 4 | 0 | 0 | 0xD92121 | 3 | 2048 |
| Master_CPU_Recv_Task | 5 | 0 | 0 | 0xD40171 | 4 | 512 |
| MediaTask | 8 | 0 | 0 | 0xD4027D | 3 | 2048 |
| MgrTask | 9 | 0 | 0 | 0xD3FF8D | 3 | 1024 |
| DbsTask | 10 | 0 | 0 | 0xD3F949 | 1 | 4096 |
| **PreTask** | **11** | **0 local** | **0** | 0xCF8101 | 3 | 2048 |

Consequência central: **`nova_page_process` roda na PreTask (contexto 0); `pump` roda na ViewTask (contexto 2)** — contextos distintos com mailbox de hardware entre eles. A concorrência PreTask↔ViewTask é real (preempção e, muito provavelmente, execução paralela).

## Ferramentas próprias (workspace `tools/`)
- `sldis.py` — desmontador Thumb-2 read-only do dump (mapeamentos XIP/FIRM/overlay de `FIRMWARE_MAP.md`).
- `slxref.py` — varredura de call-sites BL/B.W e de literais (decodifica todo halfword; confirmar cada hit com `sldis.py`).
- `task_inventory.py` — inventário estático de `task_create`.

## Arquivos ausentes / não reconstruídos
Nenhum conteúdo foi inventado. O `probe_coreid_evidence.py` citado pela AG2 (que teria "provado" ausência de `0x40000024`) não foi localizado como fonte; a análise aqui usa `0x4000000C` (presente) e não depende daquele script.
