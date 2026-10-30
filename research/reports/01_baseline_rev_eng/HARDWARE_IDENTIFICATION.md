# HARDWARE_IDENTIFICATION — YP3 NOVA

Coleta: 2026-10-22, Windows 11 Pro 10.0.26300, somente leitura (PnP / CIM / Storage cmdlets).
Evidência bruta: `evidence/usb_enumeration_20261022.txt`.

Legenda: **FATO** = observado diretamente aqui · **HIPÓTESE** = inferido de fonte externa ou correlação · **DESCONHECIDO** = sem evidência.

## 1. Identidade USB

| Campo | Valor | Classe | Fonte |
|---|---|---|---|
| VID:PID | `301A:2801` | FATO | `DEVPKEY_Device_HardwareIds` = `USB\VID_301A&PID_2801&REV_0100` |
| bcdDevice | `0x0100` | FATO | idem (`REV_0100`) |
| Descrição reportada | `USB2.0 Device` | FATO | `DEVPKEY_Device_BusReportedDeviceDesc` |
| Número de série USB | `<usb-serial-redacted>` | FATO | InstanceId |
| Classe da interface | `08/06/50` = Mass Storage, SCSI transparente, Bulk-Only | FATO | `CompatibleIds` |
| Driver | `USBSTOR` (usbstor.inf) + `disk` (disk.inf), da Microsoft | FATO | `DriverInfPath` |
| SCSI INQUIRY (vendor/produto/rev) | `SMTLINK` / `CARDREADER` / `1.00` | FATO | `USBSTOR\DISK&VEN_SMTLINK&PROD_CARDREADER&REV_1.00` |
| Interfaces adicionais (HID, MTP, áudio) | nenhuma | FATO | só a função USBSTOR aparece sob `VID_301A` |
| Porta | <host USB hub redacted> | FATO | `LocationInfo`, `Parent` |

## 2. Armazenamento

| Campo | Valor | Classe |
|---|---|---|
| Capacidade | 31 914 086 400 B (~29,7 GiB) | FATO |
| Setor lógico/físico | 512 / 512 | FATO |
| Tabela | MBR, 1 partição, offset 1 MiB, tipo 0x0C (FAT32 LBA) | FATO |
| Volume | `D:` "NOVO VOLUME", FAT32, 8,05 GB livres | FATO |
| HealthStatus do Windows | **Warning** | FATO (causa provável: bit "dirty" do FAT após remoção sem ejetar; **não** rodar chkdsk sem aprovação) |
| Mídia física | "CARDREADER": provável microSD de 32 GB | HIPÓTESE (o chip expõe o cartão como leitor de cartão) |

**A unidade D: é o cartão de mídia, não a flash do firmware.** O firmware fica numa flash SPI separada, que não aparece no Windows.

## 3. Chipset

| Afirmação | Classe | Evidência |
|---|---|---|
| Chip da família Smartlink/Shenju ("Jointbees MP3", 云P3) | **FATO forte** | VID 301A + INQUIRY `SMTLINK CARDREADER 1.00` + serial `<usb-serial-redacted>` batem com a assinatura **exata** do SL6801 em modo leitor de cartão do `smartlink_flash/README.md` (commit 49d51d1) |
| Modelo = **SL6801** (não SL6806) | HIPÓTESE forte | O SL6806 em modo leitor reporta `301a:2800` / `SSTLINK DDVICE 2.02` / serial `20221008000002`; nenhum desses aparece aqui. O próprio `smtlink_dump.c:433` usa este serial para escolher 6801. Também bate com o "YP3 2.0.43" na tela. |
| CPU ARMv7-M (Thumb-2), little-endian | HIPÓTESE | Payload de terceiros compilado com `-march=armv7-m -mthumb` e executado em `addr+1`. Falta confirmar no dump. |
| Boot ROM em 0x0, ~0x5C000 B (SL6801) | HIPÓTESE | `payload/README.md`, `sl6801_sys.h` (funções de ROM em 0x2b0…0x5914) |
| RAM a partir de ~0x800000; área livre para código em 0x820000 (64 KiB) | HIPÓTESE | `simple.ld`, `USB_DESC 0x800de8` |
| Flash SPI de 2 MiB | HIPÓTESE fraca | O README cita "2M" como exemplo; **o tamanho real é DESCONHECIDO** (o comando `flash_id` diria) |
| Modo bootloader da ROM: `301a:2800`, `SMTLINK DEVICE 2.00`, ativado segurando uma tecla ao conectar | HIPÓTESE | README; **não testado** neste aparelho, tecla desconhecida |
| Tela (tipo, resolução, cor), botões, bateria, Bluetooth, DAC | DESCONHECIDO | Precisa de observação manual (ver `NEXT_ACTIONS.md`) |
| Clock da CPU, tamanho da RAM | DESCONHECIDO | |

## 4. Conteúdo relevante do cartão

- `D:\DBROOT\db_*.db` (17 arquivos, 16,2 MB): **bancos de dados da biblioteca gerados pelo firmware original** (áudio, artista, álbum, tag, pastas, favoritos, playlist). Isso é evidência direta de como o firmware atual indexa músicas. Cópia com hash: `evidence/dbroot_orig/`.
- `D:\record\`: gravações do usuário (detalhes removidos na publicação).
- `D:\MUSICAS\`: biblioteca de músicas do usuário, quase toda em MP3 (detalhes removidos na publicação).

## 5. Conclusão

Confiança **alta** de que este é um player Smartlink SL6801 em modo leitor de cartão. Isso põe o aparelho no escopo do `smartlink_flash`. Arquitetura, memória e periféricos continuam como hipótese até existir um dump legítimo.
