# Capacidades reais da conexão USB — SL6801 (relatório)

**Data:** 2026-10-24. Baseado em: `Get-PnpDevice`, código de `smtlink_dump.c`, e execução real do leitor desta sessão.

## 1. Estado observado do barramento
- Bootloader: `USB\VID_301A&PID_2800\<usb-serial-redacted>`, inquiry `SMTLINK DEVICE`, ligado ao driver **USBSTOR** da Microsoft (classe 08/06/50 = Mass Storage, SCSI transparente, Bulk-Only). Aparece como `Disk 1` "SMTLINK DEVICE", **No Media**.
- Card reader: `PID_2801` (interface presente/desabilitada quando em bootloader).

## 2. Mecanismo de leitura confirmado (OBSERVADO, funcionando)
Comandos vendor via **SCSI pass-through** (`IOCTL_SCSI_PASS_THROUGH_DIRECT`) sobre o **driver USBSTOR atual** — CDB de 16 bytes: `cdb[0]=0xC0|idx, cdb[1]=cmd, cdb[2..5]=len(LE), cdb[6..9]=addr(LE)`.
- **Não exige** troca de driver (nada de WinUSB/libusb/Zadig).
- **Não exige** payload em SRAM nem execução de código.
- **Exige Administrador** (abrir `\\.\PhysicalDriveN` com acesso R/W → UAC). Sem elevação: `CreateFile` falha com erro 5.
- Provado nesta sessão: `init`+`flash_id`(=`85148514`) e duas leituras de 2 MiB idênticas em ~3 s cada.

## 3. Classificação de risco dos comandos (de `smtlink_dump.c`)
| Comando | Opcode | Classe | Usado aqui? |
|---|---|---|---|
| READID | 0x00 | leitura (ID) | sim |
| READ (`read_flash`) | 0x07 | **leitura SPI** | sim |
| CRC (`check_flash`) | 0x82 | leitura (CRC16) | disponível |
| INIT | 0x81 | prep. do controlador (bootloader) | sim |
| WRITEPAGE | 0x02 | **escreve flash** | **proibido** |
| ERASE 4K/32K/64K/CHIP | 0x03/04/05/06 | **apaga flash** | **proibido** |
| WRITERAM | 0x09 | carrega SRAM | **proibido** |
| RUNRAM / `exec` | 0x0A | **executa código** | **proibido** |

**Atenção (confirmado por leitura do código):** `read_mem`/`read_mem2` do `smtlink_dump` **NÃO são passivos** — eles fazem `WRITERAM`+`RUNRAM` (carregam e executam um tiny-payload em SRAM). Por isso **não** são usados aqui; o `hardware_monitor.py` só contém `READID/READ/CRC/INIT` e tem whitelist que rejeita qualquer outro opcode antes de tocar no aparelho.

## 4. O que requer sua autorização (parar e explicar)
- **Trocar o driver** para WinUSB/libusb (necessário para o caminho libusb do `smtlink_dump` original). Não feito.
- **Carregar/executar payload** em SRAM (`read_mem`, qualquer `exec`). Não feito.
- **Qualquer escrita/erase** na SPI, e **Burn** no Flashloader. Não feito.

## 5. Telemetria / depuração da NOVA em execução (Fase 6 — honesto)
- **Canal confirmado:** apenas o bootloader SCSI (leitura estática da flash). Não dá para observar a NOVA rodando por aqui.
- **UART de debug / SWD/JTAG:** **não investigados fisicamente** nesta sessão (exigiriam acesso a pads/test-points do PCB e hardware de debug; fora do escopo somente-USB). Não afirmo presença nem ausência.
- **Canal USB durante o firmware normal:** em uso normal o aparelho não está em bootloader; não há canal de depuração USB conhecido exposto pelo firmware stock.
- **Registros de falha/reset:** poderiam residir na PSMP; não identificados.
- **Instrumentação futura:** só com firmware experimental dedicado (gravação), o que está fora desta missão somente-leitura.

## 6. Entregáveis desta fase
`hardware_monitor.py`, `hardware_events.jsonl`, `hardware_session.log`,
`flash_phys_runA_*.bin`, `flash_phys_runB_*.bin`,
`physical_flash_comparison.json`, `physical_flash_comparison.md`,
`AG5_HARDWARE_ROOT_CAUSE.md`, este relatório.
