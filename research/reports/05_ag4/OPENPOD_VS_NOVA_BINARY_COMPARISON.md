# OPERAÇÃO NOVA OS — COMPARAÇÃO BINÁRIA DETALHADA: OPENPOD vs NOVA OS vs STOCK

**Diagnóstico Comparativo de Firmware ARM Cortex-M4 (SmartLink / Actions SL6801)**  
**Workspace:** `<workspace>/YP3-NOVA-AG4-DIAGNOSTIC`  
**Data:** 24 de Outubro de 2026  
**Auditor Principal:** Engenheiro Principal de Firmware & Engenharia Reversa ARM  

---

## 1. IDENTIFICAÇÃO E INTEGRIDADE DOS ARQUIVOS

Todos os cálculos foram reproduzidos via leitura binária direta dos arquivos em disco (`sha256` e `crc16-ccitt`).

| Arquivo | Origem / Identificação | Tamanho Real (Bytes) | Tamanho (Hex) | SHA-256 Completo |
| :--- | :--- | :---: | :---: | :--- |
| **Stock (Dump Físico)** | `backup_20261024\flash_run1.bin` | 2.097.152 | `0x200000` | `<sha256 of private full-chip dump>` |
| **OpenPod (Funcional)** | `Downloads\update.up` | 1.736.960 | `0x1A8100` | `e70a8938b9d6d373d5032abc4994d4f1d7dd0624034ce20f9269d369189aecd6` |
| **NOVA OS (AG3 Fix)** | `install\pkg\update.up` | 1.970.432 | `0x1E1100` | `4dbc98f862c79ed6225f278ec3440d5e31fd4d6469a7934f128986d11ea79c24` |
| **Candidato Corrigido AG4** | `candidate\update.up` | 1.970.432 | `0x1E1100` | `26e0eb08914ab6f86dec2e8834b0eb1dea000a51b5e1ae9b031210714ac9faf5` |

---

## 2. NATUREZA E FORMATO DOS ARQUIVOS `.up`

Ambos os arquivos `.up` (OpenPod e NOVA) **não são binários brutos lineares isolados nem contêineres de múltiplos arquivos comprimidos (tar/gz)**. Eles utilizam o formato proprietário Smartlink/Shenju:
1. **Cabeçalho de Transporte:** 256 bytes (`0x100`) contendo metadados de identificação, tamanho anunciado, soma de verificação CRC16 e assinatura de cauda.
2. **Payload Físico:** Uma imagem linear de memória SPI Flash que inicia **estritamente no endereço físico `0x000000` da flash**, espelhando o layout exato do hardware.

### Estrutura do Cabeçalho de 256 Bytes

```
Offset   Tamanho   Tipo       Significado
0x00     6 B       ASCII      Magic "CONFIG"
0x06     4 B       uint32_le  Tamanho do cabeçalho (0x00000100 = 256)
0x0A     6 B       Bytes      Padding / Reservado
0x10     4 B       uint32_le  Comprimento do payload de flash em bytes
0x14     2 B       uint16_le  CRC16-CCITT do payload (polinômio 0x1021, init 0xFFFF)
0x16     10 B      ASCII      Identificador do Chip / Plataforma ("SL6801\0\0\0\0")
0x20     222 B     Bytes      Padding / Reservado
0xFE     2 B       Bytes      Assinatura de cauda (Oficial Little-Endian: 0x55, 0xAA)
```

---

## 3. COMPARAÇÃO REGIONAL DA FLASH (OFFSET FÍSICO vs XIP)

No SoC SmartLink SL6801 (ARM Cortex-M4), a SPI Flash externa é mapeada no espaço de endereçamento linear de execução in-place (XIP) através da janela:
$$\text{Endereço CPU (VA)} = \text{Offset Físico Flash} + 0x00C00000$$

Abaixo apresentamos a reconstrução completa das partições e setores graváveis:

| Offset Físico | Endereço XIP (CPU) | Região / Partição | Stock | OpenPod | NOVA (AG3 Fix) | Diferença Observada | Relevância no Diagnóstico |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| `0x000000..0x00D000` | `0x00C00000..0x00C0D000` | **Bootloader Primário** | Stock original (HLKJ @0x00) | Idêntico ao Stock | Idêntico ao Stock | 0 bytes alterados | `PROVEN` — Nenhuma modificação afeta o boot primário de nenhum pacote. |
| `0x00D000..0x00D100` | `0x00C0D000..0x00C0D100` | **Tabela de Partições (PTable)** | FIRM len: `0x192570`, CRC: `0x49A6` | Idêntico ao Stock (`0x192570`, `0x49A6`) | FIRM len: `0x1925F4`, CRC: `0xA048` | 3 bytes alterados no cabeçalho FIRM da PTable | `PROVEN` — NOVA expandiu a FIRM em 132 bytes para acomodar o Gate A-01 e recalculou o CRC. |
| `0x00D100..0x00E000` | `0x00C0D100..0x00C0E000` | **PTable Padding** | Preenchido com `0x00` | Idêntico ao Stock | Idêntico ao Stock | 0 bytes alterados | Nenhuma relevância. |
| `0x00E000..0x10F0E5` | `0x00C0E000..0x00D0F0E5` | **FIRM Principal (SO/Drivers)** | SO Actions/FreeRTOS original | 27.744 bytes modificados (UI icons, strings) | 1 byte modificado (`0x00E004`: timestamp) | OpenPod personalizou menus; NOVA manteve stock puro | `PROVEN` — OpenPod modificou o SO stock em dezenas de pontos. |
| `0x10F0E6..0x10F0EA` | `0x00D0F0E6..0x00D0F0EA` | **Stub Despachante Página 10** | `bl 0x00D01728` (`f2f7 1ffb`) | Idêntico ao Stock | `bl 0x00DA0570` (`91f0 43fa`) | 4 bytes alterados por NOVA | `PROVEN CRITICAL` — **NOVA instalou o hook na Página 10 (Player de Música), não no Gravador!** |
| `0x10F0EB..0x10F133` | `0x00D0F0EB..0x00D0F133` | **Stubs Intermediários (Págs 11-23)** | Stubs stock originais | Idêntico ao Stock | Idêntico ao Stock | 0 bytes alterados | Nenhuma relevância. |
| `0x10F134..0x10F138` | `0x00D0F134..0x00D0F138` | **Stub Despachante Página 24** | `bl 0x00D04110` (`f4f7 ecff`) | Idêntico ao Stock | Idêntico ao Stock (`f4f7 ecff`) | **0 bytes alterados por NOVA!** | `PROVEN CRITICAL` — **O Gravador real (Página 24) NUNCA foi modificado pela NOVA!** |
| `0x10F139..0x1A056F` | `0x00D0F139..0x00DA056F` | **Restante do FIRM Principal** | Código e tabelas stock | 62 bytes modificados no Home Screen | Idêntico ao Stock | OpenPod alterou `page_home_event_cb` | `PROVEN` — OpenPod intercepta a Home; NOVA manteve intacto. |
| `0x1A0570..0x1A05F4` | `0x00DA0570..0x00DA05F4` | **Extensão FIRM / Gate A-01** | Preenchido com `0x00` (espaço livre) | Idêntico ao Stock (`0x00`) | Gate A-01 (108B código + 24B literais = 132B) | 132 bytes instalados por NOVA | `PROVEN` — Gate A-01 foi corretamente gravado e está matematicamente válido. |
| `0x1A05F4..0x1A1000` | `0x00DA05F4..0x00DA1000` | **FIRM Post-Padding** | Preenchido com `0x00` | Idêntico ao Stock | Idêntico ao Stock | 0 bytes alterados | Alinhamento até partição TONE. |
| `0x1A1000..0x1A3038` | `0x00DA1000..0x00DA3038` | **Partição TONE (Áudio/Bips)** | Tons de sistema originais | Idêntico ao Stock | Idêntico ao Stock | 0 bytes alterados | Nenhuma alteração de áudio. |
| `0x1A3038..0x1A4000` | `0x00DA3038..0x00DA4000` | **TONE Padding / OpenPod Code** | Preenchido com `0xFF` | 64 bytes modificados (Rotina "Atualizar por SD") | Idêntico ao Stock (`0xFF`) | OpenPod adicionou entrada no menu SD | OpenPod injetou submenu de recovery. |
| `0x1A4000..0x1E0E24` | `0x00DA4000..0x00DE0E24` | **Partição NOVA OS (XIP)** | Preenchido com `0xFF` (área livre) | 2.948 bytes modificados (Strings OpenPod / Icons) | 249.380 bytes (`nova_fw_fixed.bin`) | NOVA instalou o runtime LVGL e aplicação completa | `PROVEN` — Código NOVA está 100% presente no pacote. |
| `0x1E0E24..0x1E0E34` | `0x00DE0E24..0x00DE0E34` | **Trailer de Validação NOVA** | Preenchido com `0xFF` | Idêntico ao Stock (`0xFF`) | Trailer de 16 bytes (`NOVA`, len, crc_word, entry) | Presente no pacote NOVA | `PROVEN` — Trailer íntegro, conferindo com o Gate A-01. |
| `0x1E0E34..0x1E1000` | `0x00DE0E34..0x00DE1000` | **Alinhamento do Setor (4 KiB)** | Preenchido com `0xFF` | Não presente no pacote | Preenchido com `0xFF` | Alinhamento de erase block de 4KB | Padrão do utilitário `mkupdate.py`. |
| `0x1E1000..0x1FC000` | `0x00DE1000..0x00DFC000` | **Área Livre Flash** | Preenchido com `0xFF` | Não incluído no `.up` (teto `0x1A8000`) | Não incluído no `.up` (teto `0x1E1000`) | Setores vazios na flash | Ambos os pacotes evitam tocar no teto. |
| `0x1FC000..0x200000` | `0x00DFC000..0x00E00000` | **Partição NVRAM PSMP (16 KiB)** | Calibrações, Rádio RF, Volume, NV | **NÃO MODIFICADO** (intocado) | **NÃO MODIFICADO** (intocado) | 0 bytes gravados nos arquivos | `PROVEN SAFETY` — Partição PSMP mantida 100% preservada em ambos os pacotes. |

---

## 4. ANÁLISE DOS CLUSTERS DE MODIFICAÇÃO DO OPENPOD

Diferente do NOVA OS, que preserva 99.9% do stock original e tenta acionar sua interface via injeção cirúrgica de um despachante de página, o **OpenPod realizou uma modificação estrutural direta na interface stock**:

1. **Substituição de Imagens e Ícones do Tema (`0x0CE25C..0x0D315C`):** 20.209 bytes alterados diretamente na FIRM. Todos os ícones originais do menu stock foram substituídos por versões monocromáticas que emulam o visual do Apple iPod clássico.
2. **Hooking no Despachante da Tela Principal (`0x00D2EAF0..0x00D2EB50`):** No endereço `0x00D2EB12`, o OpenPod substituiu a chamada a `lv_label_set_text` (`0x00D4D10A`) por uma chamada para sua rotina proprietária `0x00DA6400`, que altera dinamicamente o texto dos menus da Home.
3. **Hooking no Título do Menu (`0x00D21724`):** O OpenPod substituiu a rotina de renderização do título da página inicial por um salto para `0x00DA7000`, exibindo a string `"OpenPod"` (`0x00DA7040`).
4. **Preservação do Modo Normal de Execução:** O OpenPod não isola seu runtime em uma nova pilha LVGL; ele utiliza o próprio loop LVGL do stock (Task 3 `ViewTask`) repintando os objetos já existentes.

---

## 5. CONCLUSÕES DA COMPARAÇÃO BINÁRIA

1. **A gravação física do pacote NOVA pelo Flashloader ocorreu com sucesso:** O pacote `update.up` continha todos os 31 blocos de 64 KiB necessários para gravar até `0x1E1000`. O Flashloader realizou o write block e a checagem de CRC com sucesso em todos os blocos.
2. **O código executável da NOVA está 100% íntegro na flash:** Os bytes entre `0x1A4000` e `0x1E0E24` coincidem bit a bit com o binário `nova_fw_fixed.bin` compilado pelo GCC ARM.
3. **A razão pela qual o Gravador abriu a tela original do fabricante é binariamente inequívoca:** O pacote NOVA modificou o stub da **Página 10** (`0x00D0F0E6`), enquanto o menu do aparelho despacha o Gravador para a **Página 24** (`0x00D0F134`), que permaneceu 100% original e não modificada.
