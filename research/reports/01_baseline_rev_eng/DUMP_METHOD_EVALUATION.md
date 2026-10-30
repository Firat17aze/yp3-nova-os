# DUMP_METHOD_EVALUATION — extração e restauração do firmware original

Fonte analisada **como código** (sem compilar nem executar): `ilyakurdyukov/smartlink_flash` @ `49d51d1` (2026-01-27). Arquivos: `smtlink_dump.c`, `payload/*`, `fwhelper/main.c`.

## 1. Protocolo (FATO no código-fonte, HIPÓTESE quanto ao aparelho)

O dumper fala USB Mass Storage Bulk-Only puro: CBW de 31 bytes, CSW de 13. Os comandos de fabricante viajam num **CDB SCSI de 16 bytes** (`smtlink_cmd`, `smtlink_dump.c:450`):

```
cdb[0]   = 0xC0 | flash_idx      (opcode de fabricante; flash_idx = 0)
cdb[1]   = cmd
cdb[2..5]= len  (LE32)
cdb[6..9]= addr (LE32)
```

| cmd | Nome | Efeito | Classificação |
|---|---|---|---|
| 0x00 | READID (`flash_id`) | lê o ID JEDEC/32 bits da flash | **leitura** |
| 0x07 | READ (`read_flash`) | lê `len` bytes da flash a partir de `addr` | **leitura** |
| 0x08 | FASTREAD | leitura rápida, não usada pela ferramenta | leitura (não testada pelo autor) |
| 0x82 | CRC (`check_flash`) | CRC16 de um intervalo, calculado no aparelho | **leitura** |
| 0x02 | WRITEPAGE | grava a flash | ⛔ ESCRITA |
| 0x03/04/05 | ERASE 4K/32K/64K | apaga a flash | ⛔ DESTRUTIVO |
| 0x06 | ERASECHIP | apaga a flash inteira | ⛔ DESTRUTIVO |
| 0x09 | WRITERAM | grava na RAM | ⛔ altera estado |
| 0x0A | RUNRAM | executa código | ⛔ altera estado |
| 0x81 | INIT | só no modo bootloader; **trava** no modo leitor (README) | ⛔ proibido no modo leitor |
| 0x83 | RESET | reinicia (o autor diz que "não funciona bem") | ⛔ altera estado |

## 2. Modos do aparelho

| Modo | ID | Observado aqui? | O que permite |
|---|---|---|---|
| Leitor de cartão (firmware rodando) | `301a:2801` `SMTLINK CARDREADER 1.00` | **SIM** (atual) | segundo o README: `flash_id`, `read_flash` **sem** `init` |
| Bootloader da ROM (tecla segurada ao conectar) | `301a:2800` `SMTLINK DEVICE 2.00` | não | leitura, escrita, apagamento e execução: **é o caminho de recuperação** |

## 3. Opções de transporte no Windows

| Opção | Troca driver? | Toca o cartão? | Avaliação |
|---|---|---|---|
| A. `smtlink_dump` + libusb (MSYS2) | **SIM**: a interface Mass Storage passa para WinUSB via Zadig; o D: some até reverter | não | funciona, mas exige troca de driver e rollback. Risco médio. |
| B. `smtlink_dump` no WSL2 + usbipd | o PC deixa de ver o aparelho enquanto ele estiver anexado ao WSL | não | exige instalar usbipd e uma distro; o driver do host fica intacto. Risco médio-baixo. |
| **C. Pass-through SCSI no Windows** (`IOCTL_SCSI_PASS_THROUGH_DIRECT` em `\\.\PhysicalDrive1`) | **NÃO** (usa o USBSTOR da Microsoft) | não (CDB de fabricante, nenhum READ/WRITE(10) de setores) | **recomendado.** Mesmos CDBs do método A, sem driver novo nem pacote a instalar (Python + ctypes já estão no PC). Exige admin. |

A opção C está implementada como ferramenta **somente leitura** em `tools/sl_flash_read.py`:
- só existe uma tabela de comandos permitidos: `{0x00 READID, 0x07 READ, 0x82 CRC}`. Os comandos de escrita, apagamento, RAM, exec, init e reset **não existem** no código;
- o `cmd` vem sempre de constante interna, nunca de argumento;
- o modo padrão é `--dry-run`, que só imprime os CDBs que seriam enviados;
- confere VID/PID/serial/INQUIRY do disco antes de qualquer envio e aborta se divergir;
- faz duas leituras completas, compara os SHA-256 e cruza com o CRC16 do aparelho (`0x82`) por bloco.

**Não foi executada.** Executar exige a aprovação descrita em `NEXT_ACTIONS.md` (portão 4).

## 4. Restauração (recuperação)

| Item | Status |
|---|---|
| A ROM tem `write_flash`/`erase_flash` no modo bootloader | HIPÓTESE (código + README) |
| A ROM é máscara (não regravável), então o bootloader sobrevive a uma flash corrompida | HIPÓTESE plausível, **não provada** |
| Tecla de boot deste aparelho | **DESCONHECIDO** |
| Já se entrou no modo `2800` neste aparelho | **NÃO** |
| Escrita testada de ponta a ponta | **NÃO** |

**Conclusão:** existe um método **provável** de extração (C) e um método **provável** de restauração (bootloader da ROM). Nenhum dos dois foi validado neste aparelho. A restauração **não** conta como confiável até: (1) ter um dump duplo idêntico; (2) o bootloader `2800` ter sido observado; (3) uma leitura pelo bootloader bater byte a byte com o dump do modo leitor. Até lá: **DEPLOY BLOQUEADO**.

## 5. Pré-condições para executar a leitura (portão 4)

1. O backup do cartão está completo e verificado (`BACKUP_MANIFEST.md`).
2. Bateria acima de 50% e cabo direto, sem hub. Hoje o aparelho está atrás de um hub <host hub>.
3. Fechar o Explorer e não usar D: durante a leitura.
4. Rodar `--dry-run` e você revisar os CDBs.
5. `flash_id` primeiro. Só se a resposta for um JEDEC plausível, ler 4 KiB de amostra; só depois o tamanho deduzido do JEDEC (não "2M" por suposição).
6. Ler duas vezes, comparar os SHA-256 e conferir o CRC16 do aparelho.
