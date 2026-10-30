# 14 — PSMP E PROVENIÊNCIA DAS IMAGENS

Evidência: `tests`/`evidence/psmp_diff.json` (diff byte-a-byte próprio). Nenhuma imagem gravável completa foi produzida; a PSMP não foi alterada.

## Matriz de proveniência
| Imagem | SHA-256 | Papel |
|---|---|---|
| `flash_run1.bin` = `flash_run2.bin` | `<sha256 of private full-chip dump>` | dump histórico (origem declarada da AG2) |
| `readback_pre_20261023.bin` | `<sha256 of private full-chip dump>` | readback atual do dispositivo |

## Diferença: exatamente 302 bytes, TODA dentro da PSMP (PROVEN_BINARY)
| Região | Faixa | Bytes diferentes |
|---|---|---:|
| bootloader | 0x0–0xD000 | **0** |
| ptable | 0xD000–0xE000 | **0** |
| FIRM | 0xE000–0x1A1000 | **0** |
| TONE | 0x1A1000–0x1A3038 | **0** |
| **PSMP** | 0x1FC000–0x200000 | **302** (primeiro em `0x1FE264`) |
| **Total na imagem** | 0–0x200000 | **302** |

## Interpretação
- A divergência de 302 B é **exclusivamente** de dados de configuração/NV (PSMP: `bt_addr`, níveis de volume, preferências) — exatamente o que muda legitimamente entre uma imagem de fábrica e o readback de um aparelho usado. Não é código.
- Bootloader, partition table, FIRM e TONE são **byte-idênticos** entre as duas referências → nenhuma afirmação de preservação de **código** é invalidada.
- O pacote SD existente encerra o erase antes da PSMP (`NOVA_MAX_END = 0x1FB000 < 0x1FC000`; pacote existente para em `0x1E2000`). Portanto a atualização **não reescreve** esses 302 bytes.

## Conclusão
É **inconsistência documental de proveniência**, não risco de sobrescrita: "divergência de 302 bytes" = o aparelho tem configurações próprias na PSMP. Recomendação à AG3: declarar explicitamente qual referência é a base (a histórica `<sha256 of private full-chip dump>` deu origem à AG2) e que qualquer afirmação de preservação vale para bootloader/ptable/FIRM/TONE (idênticos) e **não** para a PSMP (dados do usuário, nunca tocados pelo pacote SD). Classe: INCONCLUSIVE quanto a "qual referência é canônica" (escolha de processo), mas PROVEN_BINARY quanto a onde e quanto diferem. Não escolhi a referência que faz testes passarem; apenas medi.
