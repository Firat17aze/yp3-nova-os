# Registro de instalação — AG3 + correção de `sl_lv_timer_del` (2026-10-24)

## Dispositivo identificado
USB `VID_301A&PID_2801`, descritor SMTLINK / CARDREADER / 1.00 / serial <usb-serial-redacted>, PhysicalDrive1, volume `D:` FAT32 "NOVO VOLUME" de 31,9 GB, com `DBROOT`.
Flash lida por `sl_flash_read.py` (somente READID/READ/CRC): Puya 0x85/0x14, 2 MiB. Duas leituras idênticas, SHA-256 `<sha256 of private full-chip dump>`, 0 blocos de 64 KiB com CRC divergente.
Em relação ao stock histórico (`<sha256 of private full-chip dump>`), só a PSMP difere (2574 B, configurações). Bootloader, ptable, FIRM, TONE e a área NOVA estão idênticos, ou seja, o aparelho roda stock puro.

## Imagem
- Base: AG3 (`YP3-NOVA-AG3-INTEGRATED`). Relinkar os objetos da AG3 reproduz exatamente o `nova_fw.bin` dela (`7be2d675…`).
- Única mudança: `nova_fw.ld`, `sl_lv_timer_del = 0x00D59091`. A AG3 tinha `0x00D59005`, que no dump é `_lv_timer_core_init` (reinicializa a lista de timers stock inteira). O `lv_timer_del` real fica em `0xD59090` (ll_remove, timer_deleted, lv_mem_free). Diferença no binário: 1 byte (BL em `0xDA4B4C`).
- `nova_fw_fixed.bin`: `055f6d13f05e402b5faf8dd7a09641856ae50bf9c074fd0d2fb1d80d093139d5`. Entry `0xDA4001`. 0 símbolos indefinidos. RAM até `0x86EBC0`.
- Gate AG3 emulado (`tests/emu_ag3_gate.py`): válido → entry; 6 mutações → fallback; r0, r1, r4–r8 e SP preservados.
- `flash_ag3fix_candidate.bin`: `A661FEB89C48FC75D9701493DE03A4B06B51B1AD5B739905E3F13BDAAF237F2B`.
- `update.up`: `4DBC98F862C79ED6225F278EC3440D5E31FD4D6469A7934F128986D11EA79C24`. Apaga `0x00D000..0x1E2000` e grava `0x00D000..0x1E1000`. Bootloader e PSMP não são tocados. `validate_image.py`: ALL PASS (41).
- `update_restore_stock.up`: `7F6FC5F88CBC3A3CE20C349667D934980E1198977D7A579ADD25FFFA131D0C4F`. O payload é igual byte a byte à flash atual em `0..0x1E1000`.

## Operações físicas realizadas
1. Leitura da flash: 2 passagens, só leitura.
2. Cópia de `D:\DBROOT` para `backup_20261024\DBROOT_card`.
3. Escrita de arquivos no cartão: `D:\update.up` e `D:\NOVA_RESTORE\update.up`. Os hashes conferem após o flush.

**Nenhuma escrita na flash foi feita.** A gravação só acontece quando o bootloader do stock executa a atualização por SD, e isso precisa ser acionado no menu do aparelho. Não tenho como acionar daqui.

## Riscos que permanecem
- C-01: queda de energia durante o apagamento/gravação, com recuperação não demonstrada.
- Dois contextos de execução: o `pump` (ViewTask) chama serviços do core 0 (FatFs, heap, filas). Não está provado que isso seja seguro.
- Inserção do timer e `stock_gui_pause` são feitos pela PreTask (TOCTOU).
- O gate de energia `sl_vol[0]==1` vem do relatório de energia e não foi verificado por mim.
