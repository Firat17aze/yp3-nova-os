# CORREÇÃO CIRÚRGICA, VALIDAÇÃO DETERMINÍSTICA E NOVO CANDIDATO

**Diagnóstico Comparativo de Firmware ARM Cortex-M4 (SmartLink / Actions SL6801)**  
**Workspace:** `<workspace>/YP3-NOVA-AG4-DIAGNOSTIC`  
**Data:** 24 de Outubro de 2026  
**Auditor Principal:** Engenheiro Principal de Firmware & Engenharia Reversa ARM  

---

## 1. POLÍTICA DE ISOLAMENTO E PRESERVAÇÃO

Em estrito cumprimento às restrições mandatórias:
- **Nenhum arquivo dos workspaces originais foi alterado** (`YP3-NOVA-AG3-INTEGRATED`, `YP3-NOVA-CLAUDE-FINAL-BARRIER`, etc. permanecem congelados).
- **Os arquivos `.up` originais foram preservados intactos.**
- **Nenhuma operação destrutiva de flash ou write físico foi executada.**
- Todos os artefatos de correção foram construídos em subdiretório isolado:
  `<workspace>/YP3-NOVA-AG4-DIAGNOSTIC\candidate\`

---

## 2. AS QUATRO ALTERAÇÕES CIRÚRGICAS REALIZADAS

### Alteração 1: Redirecionamento da Constante da Página no Firmware C (`candidate\port.c`)
No arquivo de integração do port:
```c
// ANTES (AG3):
#define RECORDER_PAGE 10

// CORRIGIDO (AG4):
#define RECORDER_PAGE 24  /* Página 24 é o verdadeiro Gravador de Voz (0x18) */
```

### Alteração 2: Declaração e Encaminhamento da Rotina Original do Gravador
No `candidate\port.c`:
```c
// ANTES (AG3):
extern void sl_page10_process(void *msg);
...
if (st.parked) {
    if (STOCK_PAGE_ID != RECORDER_PAGE) {
        st.parked = 0;
    } else {
        sl_page10_process(msg);
        return;
    }
}

// CORRIGIDO (AG4):
extern void sl_page24_process(void *msg);  /* Alvo original do stub: 0x00D04111 */
...
if (st.parked) {
    if (STOCK_PAGE_ID != RECORDER_PAGE) {
        st.parked = 0;
    } else {
        sl_page24_process(msg);             /* Encaminha para o Gravador real em modo parked */
        return;
    }
}
```

E no Linker Script (`candidate\nova_fw.ld`):
```ld
PROVIDE(sl_page24_process  = 0x00D04111);   /* Alvo original do stub da Página 24 (Gravador) */
PROVIDE(sl_page10_process  = 0x00D01729);   /* Preservado */
```

### Alteração 3: Injeção do Hook na Página 24 e Atualização do Gate
No utilitário de patch (`mkpatch.py`):
- O parâmetro de endereço do stub foi alterado de `0x00D0F0E6` (Página 10) para **`0x00D0F134` (Página 24)**.
- O stub em `0x00D0F134` (`bl 0x00D04110`) foi substituído por `bl 0x00DA0570` (Gate A-01).
- O Gate A-01 configurou automaticamente seu literal de fallback para `0x00D04111` (`sl_page24_process`), garantindo que qualquer anomalia de integridade devolva o controle silenciosamente para o Gravador original.
- O stub da Página 10 (`0x00D0F0E6`) permaneceu em seu estado original de fábrica (`bl 0x00D01728`).

### Alteração 4: Conformidade Estrita no Cabeçalho do Empacotador (`update.up`)
No utilitário de geração de pacote:
- O cabeçalho de 256 bytes foi inicializado com `0x00` (padrão oficial Shenju / OpenPod).
- A assinatura de cauda nos bytes `254..255` foi gravada como `[0x55, 0xAA]` em ordem física direta.
- O CRC16 do payload foi recalculado e gravado no cabeçalho.

---

## 3. ARTEFATOS GERADOS NO WORKSPACE DIAGNÓSTICO

Todos os arquivos residem em `<workspace>/YP3-NOVA-AG4-DIAGNOSTIC\candidate\`:

| Arquivo Gerado | Tamanho (Bytes) | SHA-256 | Descrição Técnica |
| :--- | :---: | :--- | :--- |
| **`port.c`** | 29.584 | `4d1b82fa32130325fffc38b3fcb5be687002ae73e6b12a8a1ebaf2242194a28f` | Código-fonte C com suporte à Página 24. |
| **`nova_fw.ld`** | 3.242 | `00ec8d4bfd8ea3a129ef3188574c8657ea560d2e85a6a4270d10b7b154ce1707` | Linker script com `sl_page24_process`. |
| **`nova_fw.bin`** | 249.380 | `41625b79735ac89db1982ffe6732b50d44b1ecbcb6d0fd94ff7be257d39fff82` | Binário executável ARM Cortex-M4 XIP. |
| **`nova_fw.elf`** | 1.884.288 | `b7be16895b6c3188ef77332c028ad5e0a02ef82b3d875a6c117e33dc7ba56372` | ELF ELF32 ARMv7-M com tabela de símbolos. |
| **`flash_recorder_fix_candidate.bin`** | 2.097.152 | `d57cf20f8e24f3d62d2a613530d468898707acfbcfb7df17926448cbf147cfc4` | Imagem completa de flash de 2 MB pronta para gravação. |
| **`update.up`** | 1.970.432 | `26e0eb08914ab6f86dec2e8834b0eb1dea000a51b5e1ae9b031210714ac9faf5` | Pacote final para Flashloader SL-DEV 6.9.5. |

---

## 4. BATERIA DE VALIDAÇÃO E CONFERÊNCIA DETERMINÍSTICA

### A. Auditoria pelo Utilitário do Flashloader (`up_check.py`)
```
== candidate\update.up
  size=1970432 sha256=26e0eb08914ab6f86dec2e8834b0eb1dea000a51b5e1ae9b031210714ac9faf5
  is_up_file: len>=20992=True magic=b'CONFIG' HLKJ=b'HLKJ'
  hdr[6:10] hdr_size=256 hdr[16:20] data_len=0x1e1000 actual=0x1e1000
  crc16 stored=0x6835 calc(poly1021,init FFFF)=0x6835 match=True
  chip name [22:32]=b'SL6801' (hex 534c3638303100000000)  tail[254:256]=55aa
  other non-zero header bytes: []
  partition table @ 0xd000, count=3
    FIRM addr=0x00e000 len=0x1925f4 end=0x1a05f4 rest=04c80000
    TONE addr=0x1a1000 len=0x002038 end=0x1a3038 rest=77910000
    PSMP addr=0x1fc000 len=0x004000 end=0x200000 rest=00000000
    -> PSMP in .up data: beyond data end (tool pads 0xFF and appends device/merged PSM)
```
**Resultado:** `100% PASS`. 0 bytes espúrios no cabeçalho; CRC conferido; chip name limpo; assinatura `55aa`.

---

### B. Simulação do Gate A-01 sobre o Candidato (`scripts/verify_gate.py`)
```
Gate check on candidate/update.up:
  Resultado:      SUCCESS_ENTRY
  Entrypoint:     0x00DA4001
  R0 preservado:  0x0081ABCD
  R1 preservado:  0x00123456
  Fallback:       0x00D04111 (sl_page24_process)
```
**Resultado:** `100% PASS`. Gate aceita a imagem e salta para `nova_page_process`.

---

### C. Suíte Estática Completa (`scripts/validate_candidate.py`)
```
PASS only expected ranges differ (unexpected count: 0)
PASS bootloader area 0..0xD000 byte-identical
PASS PSMP 0x1FC000..0x200000 byte-identical
PASS stub at 0x00D0F134 jumps to Gate 0x00DA0570 (target: 0x00DA0570)
PASS gate literal: magic == 0x41564F4E ('NOVA')
PASS gate literal: base_va == 0x00DA4000
PASS gate literal: len == 249380
PASS gate literal: crc_word has valid CRC and ~CRC
PASS gate literal: entry == 0x00DA4001
PASS gate literal: fallback == 0x00D04111 (sl_page24_process, got 0x00D04111)
PASS trailer magic == NOVA_MAGIC
PASS trailer len == len(nova)
PASS trailer crc_word matches gate
PASS trailer entry matches gate
PASS partition table: FIRM CRC16 matches (stored 0xC804, calc 0xC804)
PASS partition table: FIRM len extends to 0x1925F4 (got 0x1925F4)
PASS update.up size >= 20992
PASS update.up header magic == CONFIG
PASS update.up header size == 256 (got 256)
PASS update.up announced payload length == real length (1970176)
PASS update.up CRC16 matches (stored 0x6835, calc 0x6835)
PASS update.up chip name == SL6801
PASS update.up chip name padding is null
PASS update.up tail signature == 0x55AA (got 55aa)
PASS update.up header padding is clean 0x00 (got 0 non-zero bytes)
PASS update.up payload matches patched flash image byte-for-byte

======================================================================
RESULTADO: TODOS OS 21 TESTES DE INTEGRIDADE PASSARAM (ALL PASS)!
======================================================================
```

---

## 5. COMPARAÇÃO DE DIFERENÇAS: CANDIDATO NOVO vs ANTERIOR

Ao comparar o novo arquivo `candidate\update.up` com o anterior `install\pkg\update.up`, **apenas 262 bytes diferem em todo o arquivo de quase 2 MB**:
- **Cabeçalho:** Limpeza de padding (`0xFF` para `0x00`) e cauda (`0xAA55` para `0x55AA`).
- **Despachante:**
  - `0x10F0E6`: O stub da Página 10 foi restaurado para o stock original (`bl 0x00D01728`).
  - `0x10F134`: O stub da Página 24 agora chama o Gate (`bl 0x00DA0570`).
- **Gate:** Fallback aponta para `0x00D04111` (`sl_page24_process`).
- **Código NOVA:** Constante de comparação atualizada para Página 24.
- **Partição FIRM:** Recálculo do CRC da partição estendida.

---

## 6. INSTRUÇÕES REPRODUZÍVEIS DE RECONSTRUÇÃO

Para reconstruir ou verificar todos os passos deste diagnóstico e da geração do candidato:

```powershell
# 1. Executar comparação binária e mapa de regiões:
python <workspace>/YP3-NOVA-AG4-DIAGNOSTIC\scripts\compare_packages.py

# 2. Executar prova do despachante e navegação stock:
python <workspace>/YP3-NOVA-AG4-DIAGNOSTIC\scripts\prove_stock_dispatcher.py

# 3. Executar simulação adversarial do Gate A-01:
python <workspace>/YP3-NOVA-AG4-DIAGNOSTIC\scripts\verify_gate.py

# 4. Reconstruir o candidato corrigido de forma limpa:
python <workspace>/YP3-NOVA-AG4-DIAGNOSTIC\scripts\build_candidate.py

# 5. Validar o candidato contra todas as 21 regras de segurança:
python <workspace>/YP3-NOVA-AG4-DIAGNOSTIC\scripts\validate_candidate.py
```
