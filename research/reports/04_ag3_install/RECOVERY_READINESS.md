# RECOVERY READINESS — SL6801 / NOVA OS (C-01)

Data: 2026-10-23. Escopo: análise documental + verificação offline de hashes. **Nenhuma operação USB/SCSI, SPI, escrita ou erase foi executada.**
Fontes: `codex_audit/AUDITORIA_FINAL.md`, `codex_audit/update/RELATORIO_UPDATE.md`, `docs/NOVA_SPI_RECOVERY_PLAN.md`, `docs/NOVA_RECOVERY.md`, `codex_audit/claude_review/RELATORIO_FINAL.md`.

## Veredito

**NÃO PRONTO.** Não existe hoje nenhum caminho de recuperação comprovado capaz de regravar a flash se a FIRM não inicializar. C-01 continua **ABERTO**.

## Verificação offline feita nesta missão (reprodutível)

| Arquivo | SHA-256 | Resultado |
|---|---|---|
| `evidence/flash_dump/readback_pre_20261023.bin` | `<sha256 of private full-chip dump>` | confere com `.sha256` |
| `flash_run1.bin` = `flash_run2.bin` | `<sha256 of private full-chip dump>` | idênticos (PSMP antiga) |
| `build/fw/flash_nova_candidate_spi_current.bin` | `F5908034…AD25964` | confere com a auditoria (pré-correções) |
| backup `[0x1E1000,0x1FC000)` | — | 100% `FF` (confirmado) |
| backup PSMP `[0x1FC000,0x200000)` | — | 9.300 bytes ≠ `FF` (dados NV reais) |

## Classificação por mecanismo

| # | Mecanismo | Classe | Evidência / motivo |
|---|---|---|---|
| 1 | Bootloader `0x000000–0x00CFFF` sobrevive ao `update.up` | **COMPROVADO** (estático + simulação) | atualizador grava a partir de `0xD000`; 18.786 estados simulados preservam o bootloader. Físico não testado. |
| 2 | PSMP sobrevive aos pacotes atuais | **COMPROVADO** (estático/simulação) | erase termina em `0x1E2000`. Risco futuro A-03 (limite do gerador). |
| 3 | Fallback automático "FIRM falha → modo USB" | **NÃO COMPROVADO**; tratar como **DESCARTADO para planejamento** | `blx r6` em `0x8204D0` sem teste de CRC que desvie para modo PC. `NOVA_RECOVERY.md §2/§7` afirmam o contrário e estão **desatualizados**. |
| 4 | ROM USB 301A:2800 via tecla segurada ao conectar | **NÃO COMPROVADO** | só documentação pública (smartlink_flash); tecla lida pela ROM, fora do dump; nunca observado neste aparelho. |
| 5 | ROM 2800 acessível **após** falha da FIRM | **NÃO COMPROVADO** | depende de (4) e de a ROM decidir antes de saltar para a flash. Se (4) for provado com a FIRM boa, passa a **PLAUSÍVEL**, nunca comprovado sem teste com FIRM inválida. |
| 6 | Escrita/erase pelo protocolo ROM (0x02–0x06) | **NÃO COMPROVADO** | nunca testado; semântica de erase (setor/bloco) desconhecida. |
| 7 | Card-reader 301A:2801 (FIRM) — leitura | **COMPROVADO** | readback completo de 2 MiB em 2026-10-23. Exige FIRM funcional → inútil após falha. |
| 8 | Card-reader 2801 — escrita | **NÃO COMPROVADO** | não demonstrado; depende da FIRM. |
| 9 | Página 51 (segurar ENTER 4,64 s) → flag PC | **DESCARTADO** | raw 0x21/0x8D nunca gerados neste hardware (`NOVA_RECOVERY §10.2`). |
| 10 | Shell UART `update pc` → flag PMU 7 → ROM | **PLAUSÍVEL** | caminho estático provado; exige FIRM funcional + pads UART não localizados. Útil só para provar o modo ROM **antes** do flash. |
| 11 | Restore pelo SD (`update_restore_stock.up`) | **PLAUSÍVEL só se a FIRM ainda abre o menu** | byte-perfeito no modelo; A-02: timestamp igual pode ser ignorado após corte; inexistente se não houver boot. |
| 12 | SPI externo — leitura | **NÃO COMPROVADO** | chip não identificado; JEDEC nunca lido. |
| 13 | SPI externo — escrita/restauração integral | **NÃO COMPROVADO** | depende de 12 + ensaio controlado (FLASH_RISK_MATRIX). |

## Alternativas mais seguras ainda não documentadas como estratégia

1. **Instalar pelo SPI, não pelo SD.** C-01 é propriedade do `sd_update` (apaga 469 setores antes de programar). Uma instalação por programador externo, gravando só os setores diferentes (`0xD000`, `0xE000`, `0x10F000`, `0x1A4000–0x1E0FFF`), nunca apaga a FIRM inteira e é verificável por leitura completa. **Condição:** SPI A+B aprovados e ciclo integral (§5.1 do plano SPI). Isso **contorna** C-01, não o corrige.
2. **Provar a ROM 2800 enquanto a FIRM está boa**, via UART `update pc` (mecanismo 10), sem procurar teclas às cegas. Requer localizar pads UART e autorização. Mesmo provado, não demonstra entrada ROM com FIRM inválida.
3. **Gate NOVA** (A-01) e pacote de reparo com timestamp distinto (A-02) reduzem estados ruins, mas **não** eliminam a janela de erase do `sd_update`.

## Inconsistências documentais a corrigir (pelo dono do projeto; não editado aqui)

- `docs/NOVA_RECOVERY.md §2/§7`: "fallback automático para modo USB" — não comprovado.
- `docs/NOVA_RECOVERY.md §4`: rollback `flashrom -w flash_run1.bin` — **apagaria a PSMP atual (302 B)** e é escrita de chip inteiro sem identificação. Usar o backup mais recente, por setores.
- `docs/NOVA_RECOVERY.md §4`: "P25Q16SH é 1,8 V" contradiz `NOVA_SPI_RECOVERY_PLAN §1` (SH = 2,3–3,6 V; L = 1,65–2,0 V). **Resolver pelo datasheet da marcação real.** Até lá, tensão = desconhecida.

## Ponto de parada

Toda conclusão adicional depende de identificar fisicamente a memória (HARDWARE_IDENTIFICATION_CHECKLIST.md). **PARAR aqui.**
