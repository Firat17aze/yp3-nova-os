# 12 — C-01: LIMITES DE RECUPERAÇÃO

**Estado: OPEN — UNRESOLVED.** Nenhuma operação física foi feita (sem USB/UART/SCSI/SPI, sem flashing, sem manipulação de alimentação).

## O que sabemos (com classe)
| Fato | Classe | Fonte |
|---|---|---|
| O atualizador SD apaga setores de 4 KiB a partir de `0xD000` antes de gravar (não atômico) | PROVEN_BINARY (relatado) | `sd_update` 0x827850, FIRMWARE_MAP; SECURITY-C01 |
| O bootloader (0x0–0xD000) não é reescrito pelo `update.up` | INFERRED-forte | NOVA_FIRMWARE_INTEGRATION (loop 0x827AF0 não 100% traçado) |
| O pacote SD para antes da PSMP | PROVEN_BINARY | `14` (FIRM..TONE idênticos; erase ≤ 0x1FB000) |
| O gate NOVA só faz fallback se a FIRM estiver íntegra | PROVEN_BINARY | `10` (o gate vive dentro da FIRM) |
| Falha de carga da FIRM → modo "update from pc" | PROVEN_SOURCE (decisão 0x8204EC, documentada) | FIRMWARE_MAP |
| Protocolo USB desse modo, tecla de entrada e caminho de escrita | UNKNOWN | handlers em ROM de máscara não presentes no dump |
| Gravação SPI externa da Puya 2 MiB | não demonstrada fisicamente | — |

## Contradição entre relatórios (registrada)
`SECURITY-C01/C01_FINAL_VERDICT.md` afirma que "o bootloader não possui fallback automático para modo USB", enquanto `docs/FIRMWARE_MAP.md` afirma "on failure → PC update mode". Os dois não podem estar ambos certos. A decisão em `0x8204EC` sugere que existe o desvio para o modo PC; o que **não** está provado é que esse modo aceite escrita e recupere o aparelho. Classe correta: *desvio para modo PC* = PROVEN_SOURCE; *recuperação por esse modo* = UNKNOWN.

O mesmo relatório C01 lista "uso de mutexes em software (`lvgl_busy`)" como risco eliminado — isso é **REFUTED** por A08-01 (`02`).

## O que não se pode concluir
- Fallback do gate ≠ recuperação de FIRM destruída.
- String USB no dump ≠ recuperação USB autônoma.
- Não achar função no dump ≠ inexistência na ROM interna.
- Recuperação por SPI possível em teoria ≠ demonstrada.

## Riscos não mitigáveis offline
Queda de energia durante o erase/gravação da FIRM com bootloader incapaz de recuperar sozinho; tensão/part number da flash; estabilidade do barramento ao ler com clip SPI com o SoC presente.
