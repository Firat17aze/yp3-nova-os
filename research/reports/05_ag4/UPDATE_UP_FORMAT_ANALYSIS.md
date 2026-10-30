# ANÁLISE DO FORMATO `.up` (SMARTLINK / SHENJU) E DO FLASHLOADER SL-DEV 6.9.5

**Diagnóstico Comparativo de Firmware ARM Cortex-M4 (SmartLink / Actions SL6801)**  
**Workspace:** `<workspace>/YP3-NOVA-AG4-DIAGNOSTIC`  
**Data:** 24 de Outubro de 2026  
**Auditor Principal:** Engenheiro Principal de Firmware & Engenharia Reversa ARM  

---

## 1. ESPECIFICAÇÃO TÉCNICA DO CONTÊINER `.up`

O formato `.up` utilizado pela família de chips SmartLink / Actions Micro (SL6801 e SL6806) consiste em um envelope de transporte padronizado de 256 bytes (`0x100`) seguido pela projeção física exata da SPI NOR flash a partir do offset `0x00000000`.

### Estrutura de Campos do Cabeçalho (256 Bytes)

```
+0x0000: [0x00..0x05]  b'CONFIG'               (Magic string ASCII de 6 bytes)
+0x0006: [0x06..0x09]  uint32_le hdr_size       (Tamanho do cabeçalho = 0x00000100)
+0x000A: [0x0A..0x0F]  Padding de 6 bytes       (Oficial: 0x00 | NOVA AG3: 0xFF)
+0x0010: [0x10..0x13]  uint32_le data_len       (Comprimento do payload de flash em bytes)
+0x0014: [0x14..0x15]  uint16_le payload_crc16  (CRC16-CCITT poly 0x1021, init 0xFFFF)
+0x0016: [0x16..0x1F]  b'SL6801\0\0\0\0'        (Identificador do SoC, ASCII de 10 bytes)
+0x0020: [0x20..0xFD]  Padding de 222 bytes     (Oficial: 0x00 | NOVA AG3: 0xFF)
+0x00FE: [0xFE..0xFF]  Assinatura de cauda      (Oficial Little-Endian: 0x55, 0xAA)
+0x0100: [Início dos dados de flash física: 0x00000000 = Bootloader com magic 'HLKJ']
```

---

## 2. COMPARAÇÃO CABEÇALHO A CABEÇALHO: OPENPOD vs NOVA (AG3 FIX) vs OFICIAL

| Campo / Offset | Padrão Oficial SmartLink | OpenPod (`Downloads\update.up`) | NOVA AG3 (`install\pkg\update.up`) | Candidato Corrigido AG4 | Conformidade |
| :--- | :---: | :---: | :---: | :---: | :---: |
| **Magic (`0x00..0x05`)** | `43 4f 4e 46 49 47` (`CONFIG`) | `43 4f 4e 46 49 47` (`CONFIG`) | `43 4f 4e 46 49 47` (`CONFIG`) | `43 4f 4e 46 49 47` (`CONFIG`) | `PASS` |
| **Tamanho Cabeçalho (`0x06..0x09`)** | `00 01 00 00` (256 B) | `00 01 00 00` (256 B) | `00 01 00 00` (256 B) | `00 01 00 00` (256 B) | `PASS` |
| **Padding Inicial (`0x0A..0x0F`)** | `00 00 00 00 00 00` | `00 00 00 00 00 00` | `ff ff ff ff ff ff` | `00 00 00 00 00 00` | `DEFECT EM AG3` |
| **Comprimento Payload (`0x10..0x13`)** | Tamanho real do payload | `00 80 1a 00` (`0x1A8000` = 1.736.704) | `00 10 1e 00` (`0x1E1000` = 1.970.176) | `00 10 1e 00` (`0x1E1000` = 1.970.176) | `PASS` |
| **CRC16 Payload (`0x14..0x15`)** | CRC16-CCITT dos dados | `4d a6` (`0xA64D`) | `76 3d` (`0x3D76`) | `35 68` (`0x6835`) | `PASS` |
| **Identificador Chip (`0x16..0x1F`)** | `53 4c 36 38 30 31 00 00 00 00` | `53 4c 36 38 30 31 00 00 00 00` | `53 4c 36 38 30 31 ff ff ff ff` | `53 4c 36 38 30 31 00 00 00 00` | `DEFECT EM AG3` |
| **Padding Longo (`0x20..0xFD`)** | 222 bytes zerados (`0x00`) | 222 bytes `0x00` | 222 bytes `0xFF` | 222 bytes `0x00` | `DEFECT EM AG3` |
| **Assinatura Cauda (`0xFE..0xFF`)** | `55 aa` (`b'U\xaa'`) | `55 aa` (`b'U\xaa'`) | `aa 55` (`b'\xaaU'`) | `55 aa` (`b'U\xaa'`) | `DEFECT EM AG3` |

### Raiz Técnica do Defeito de Empacotamento na AG3
No utilitário de empacotamento `source/tools/mkupdate.py`:
```python
# CÓDIGO DA AG3 (mkupdate.py, linha 89 e 95):
hdr = bytearray(b"\xff" * 0x100) # Preenchimento impróprio com 0xFF
...
struct.pack_into("<H", hdr, 0xFE, 0x55AA) # Gera bytes [0xAA, 0x55] devido a Little-Endian!
```
- A especificação oficial da Shenju/Flashloader (`up_parser.py`, linha 126) exige expressamente:
  ```python
  up_header.add((254, b"U\xaa"))  # bytes [0x55, 0xAA]
  ```
- O script anterior empacotou a constante numérica `0x55AA` em formatação little-endian (`<H`), invertendo a ordem física para `0xAA, 0x55`.
- Além disso, preencheu a memória com `0xFF` em vez de `0x00`, gerando lixo binário no identificador de chip (`b'SL6801\xff\xff\xff\xff'`).

---

## 3. COMPORTAMENTO DO FLASHLOADER SL-DEV 6.9.5 DURANTE A GRAVAÇÃO

A desmontagem do executável do Flashloader (`burn_service.flash_loader`) revela o fluxo exato executado durante a atualização USB:

```mermaid
flowchart TD
    A["Arquivo update.up carregado"] --> B["up_parser.is_up_file()"]
    B -->|Verifica len >= 20992, 'CONFIG' @0, 'HLKJ' @256| C["PASS"]
    C --> D["flash_usb.download_only()"]
    D --> E["acquire_up_file_content_by_engineer_device()"]
    E -->|PSMP está além do fim do arquivo| F["Descarta cabeçalho de 256B:\nretorna up_file_content[256:]"]
    F --> G["_download_only(bin_data)"]
    G --> H["Divide em blocos de 64 KiB\n(31 blocos para 0x1E1000)"]
    H --> I["Loop reverso: do Bloco 30 ao Bloco 0"]
    I --> J["write_block(addr = i * 65536, data)"]
    J --> K["erase_64K(addr)"]
    K --> L["write_page_2(data, addr, length)"]
    L --> M["Hardware get_crc_16(addr) == datacrc?"]
    M -->|Sim| N["Log: 'Write block 0x... success'"]
    N -->|Próximo bloco| I
    I -->|Bloco 0 concluído| O["Flashloader atinge 100%"]
```

### Explicação da Gravação Bem-Sucedida a 100%
1. **O Flashloader ignora a assinatura `0x55AA` e o identificador de chip no cabeçalho:**
   - A rotina de validação inicial `is_up_file()` consulta unicamente os primeiros 6 bytes (`b'CONFIG'`), o comprimento mínimo e os 4 bytes do cabeçalho de boot (`b'HLKJ'` no offset `0x100`).
   - Todos esses requisitos estavam presentes no pacote da AG3.
2. **O cabeçalho de 256 bytes é decapitado antes de tocar na flash:**
   - A rotina `acquire_up_file_content_by_engineer_device()` extrai `up_file_content[256:]`.
   - As anomalias de padding `0xFF` e a inversão `0xAA55` sequer foram transmitidas para a SPI flash física.
3. **Cada bloco de 64 KiB foi apagado, gravado e auditado via CRC de hardware:**
   - O SoC calculou o CRC16 de cada bloco internamente via comando USB CDB e confirmou compatibilidade com o buffer do host.
   - Assim, a partição FIRM estendida (`0x00E000..0x1A05F4`), o Gate A-01 (`0x1A0570`), o código NOVA (`0x1A4000`) e o Trailer (`0x1E0E24`) foram **efetivamente e comprovadamente gravados na flash física do aparelho**.

---

## 4. VEREDITO SOBRE A HIPÓTESE DE FALHA DE GRAVAÇÃO / EMPACOTAMENTO

| Pergunta Técnica | Veredito | Evidência Binária |
| :--- | :---: | :--- |
| **O Flashloader gravou o firmware na flash?** | `PROVEN` | O fluxo de `write_block` valida cada 64 KiB com hardware CRC; o Flashloader reportou 100% de sucesso. |
| **O defeito do cabeçalho impediu o boot?** | `PROVEN FALSE` | O aparelho iniciou normalmente, indicando que a flash física estava íntegra e bootável. |
| **O empacotamento da AG3 estava correto com a norma Shenju?** | `DEFECTIVE` | Assinatura de cauda invertida (`aa 55` vs `55 aa`) e padding não zerado no cabeçalho. |
| **O defeito do cabeçalho causou a falha do Gravador?** | `PROVEN FALSE` | O cabeçalho não é gravado na flash; o defeito do Gravador deve-se exclusivamente ao endereço do hook no despachante de páginas. |
