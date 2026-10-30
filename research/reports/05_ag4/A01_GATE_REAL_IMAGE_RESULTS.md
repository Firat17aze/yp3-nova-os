# RESULTADOS DA SIMULAÇÃO DETERMINÍSTICA DO GATE A-01 NA IMAGEM REAL

**Diagnóstico Comparativo de Firmware ARM Cortex-M4 (SmartLink / Actions SL6801)**  
**Workspace:** `<workspace>/YP3-NOVA-AG4-DIAGNOSTIC`  
**Data:** 24 de Outubro de 2026  
**Auditor Principal:** Engenheiro Principal de Firmware & Engenharia Reversa ARM  

---

## 1. OBJETIVO DA AUDITORIA DO GATE

Verificar se o **Gate A-01** (guardião de integridade pré-boot do NOVA OS instalado em `0x00DA0570` / flash `0x1A0570`) aceitaria ou rejeitaria o binário efetivamente empacotado no arquivo `install\pkg\update.up` gravado no hardware pelo Flashloader.

A análise foi conduzida **sobre os bytes reais extraídos do arquivo**, instrução por instrução, descartando fixtures sintéticas.

---

## 2. DESMONTAGEM E RASTREAMENTO DO GATE A-01 NA IMAGEM REAL

O Gate A-01 ocupa 132 bytes na flash física (`0x1A0570..0x1A05F4` / XIP `0x00DA0570..0x00DA05F4`):
- **Código Executável:** 108 bytes (`0x00DA0570..0x00DA05DB`)
- **Tabela de Literais:** 24 bytes (`0x00DA05DC..0x00DA05F3`)

```assembly
; === ENTRADA DO GATE A-01 (XIP 0x00DA0570) ===
0x00DA0570:  push     {r0, r1}                  ; Preserva ponteiro de msg original (r0) e r1
0x00DA0572:  ldr      r0, [pc, #0x6c]           ; r0 = Base XIP da NOVA (0x00DA4000)
0x00DA0574:  ldr      r1, [pc, #0x6c]           ; r1 = Comprimento anunciado (0x0003CE24 = 249.380 B)
0x00DA0576:  ldr      r2, [pc, #0x70]           ; r2 = Palavra CRC32 esperada (0x670598FA)
0x00DA0578:  adds     r3, r0, r1                ; r3 = Endereço do Trailer (0x00DE0E24)
0x00DA057A:  ldr.w    ip, [r3]                  ; ip = Trailer[0..3] (Magic Lido)
0x00DA057E:  ldr      r3, [pc, #0x5c]           ; r3 = 0x41564F4E (ASCII 'NOVA')
0x00DA0580:  cmp      ip, r3                    ; Compara Magic
0x00DA0582:  bne      #0xda05d4                 ; [FALLBACK se magic incorreto]
0x00DA0584:  adds     r3, r0, r1                ; r3 = Endereço do Trailer
0x00DA0586:  ldr.w    ip, [r3, #4]              ; ip = Trailer[4..7] (Comprimento Lido)
0x00DA058A:  cmp      ip, r1                    ; Compara Comprimento
0x00DA058C:  bne      #0xda05d4                 ; [FALLBACK se tamanho divergente]
0x00DA058E:  ldr.w    ip, [r3, #8]              ; ip = Trailer[8..11] (Palavra CRC Lida)
0x00DA0592:  cmp      ip, r2                    ; Compara Palavra CRC (~CRC:CRC)
0x00DA0594:  bne      #0xda05d4                 ; [FALLBACK se CRC adulterado]
0x00DA0596:  ldr.w    ip, [r3, #0xc]             ; ip = Trailer[12..15] (Entrypoint Lido)
0x00DA059A:  ldr      r3, [pc, #0x50]           ; r3 = Entrypoint Esperado (0x00DA4001)
0x00DA059C:  cmp      ip, r3                    ; Compara Entrypoint
0x00DA059E:  bne      #0xda05d4                 ; [FALLBACK se entrypoint adulterado]

; === CÁLCULO DE CRC16 EM HARDWARE THUMB-2 (0x00DA05A0) ===
0x00DA05A0:  movw     r3, #0xffff               ; Acumulador CRC = 0xFFFF
0x00DA05A4:  adds     r1, r0, r1                ; r1 = Fim da imagem (0x00DE0E24)
0x00DA05A6:  cmp      r0, r1                    ; Fim do buffer atingido?
0x00DA05A8:  bhs      #0xda05c8                 ; Se sim, vai para validação final
0x00DA05AA:  ldrb     ip, [r0], #1              ; ip = *r0++
0x00DA05AE:  eor.w    ip, ip, r3, lsr #8
0x00DA05B2:  eor.w    ip, ip, ip, lsr #4
0x00DA05B6:  lsls     r3, r3, #8
0x00DA05B8:  eor.w    r3, r3, ip
0x00DA05BC:  eor.w    r3, r3, ip, lsl #5
0x00DA05C0:  eor.w    r3, r3, ip, lsl #12
0x00DA05C4:  uxth     r3, r3                    ; Trunca para 16 bits
0x00DA05C6:  b        #0xda05a6                 ; Próximo byte

; === CONFERÊNCIA FINAL E DISPATCH ===
0x00DA05C8:  uxth     r2, r2                    ; r2 = CRC esperado (0x98FA)
0x00DA05CA:  cmp      r3, r2                    ; CRC Calculado == Esperado?
0x00DA05CC:  bne      #0xda05d4                 ; [FALLBACK se CRC calculado divergir]
0x00DA05CE:  ldr      r3, [pc, #0x1c]           ; r3 = Entrypoint (0x00DA4001)
0x00DA05D0:  pop      {r0, r1}                  ; Restaura r0 e r1 originais
0x00DA05D2:  bx       r3                        ; SALTO COM SUCESSO PARA nova_page_process!

; === ROTA DE FALLBACK SILENCIOSO (0x00DA05D4) ===
0x00DA05D4:  ldr      r3, [pc, #0x18]           ; r3 = Fallback Stock (0x00D01729 em AG3)
0x00DA05D6:  pop      {r0, r1}                  ; Restaura r0 e r1 originais
0x00DA05D8:  bx       r3                        ; Retorna para rotina original stock
0x00DA05DA:  nop
```

---

## 3. COMPARAÇÃO DOS CAMPOS LITERAIS vs TRAILER REAL

Extração direta de `install\pkg\update.up`:

| Campo de Segurança | Valor Armazenado no Gate | Valor Lido no Trailer (`0x1E0E24`) | Status da Comparação |
| :--- | :---: | :---: | :---: |
| **Magic de Identificação** | `0x41564F4E` (`'NOVA'`) | `0x41564F4E` (`'NOVA'`) | **EXACT MATCH** |
| **Comprimento da Imagem** | `0x0003CE24` (249.380 B) | `0x0003CE24` (249.380 B) | **EXACT MATCH** |
| **Palavra CRC32 (`~CRC:CRC`)** | `0x670598FA` | `0x670598FA` | **EXACT MATCH** |
| **Entrypoint (com Thumb bit)** | `0x00DA4001` | `0x00DA4001` | **EXACT MATCH** |
| **CRC16 Calculado sobre 249.380 B** | `0x98FA` | `0x98FA` | **EXACT MATCH** |

---

## 4. RESULTADO DA SIMULAÇÃO DETERMINÍSTICA

Executado pelo script reproduzível `scripts/verify_gate.py`:

```
======================================================================
SIMULAÇÃO ESTATÍSTICA E DETERMINÍSTICA DO GATE A-01 (IMAGEM REAL)
======================================================================

[TESTE 1: IMAGEM REAL INTACTA]
  Resultado:      SUCCESS_ENTRY
  Destino Branch: 0x00DA4001 (Thumb bit: 1)
  Preservação R0: 0x0081ABCD | R1: 0x00123456
  Veredito:       PASS (EXECUÇÃO DEFERIDA PARA NOVA)

----------------------------------------------------------------------
SUÍTE ADVERSARIAL DE REJEIÇÃO DO GATE (6 MUTAÇÕES)
----------------------------------------------------------------------
  Mutação Magic no Trailer              : FALLBACK_MAGIC_MISMATCH      -> Fallback 0x00D01729 | Rejeitado: True
  Mutação Tamanho no Trailer            : FALLBACK_LEN_MISMATCH        -> Fallback 0x00D01729 | Rejeitado: True
  Mutação Palavra CRC no Trailer        : FALLBACK_CRC_WORD_MISMATCH   -> Fallback 0x00D01729 | Rejeitado: True
  Mutação Entrypoint no Trailer         : FALLBACK_ENTRY_MISMATCH      -> Fallback 0x00D01729 | Rejeitado: True
  Mutação 1º byte de Código NOVA        : FALLBACK_CRC_CALC_MISMATCH   -> Fallback 0x00D01729 | Rejeitado: True
  Mutação Último byte de Código NOVA    : FALLBACK_CRC_CALC_MISMATCH   -> Fallback 0x00D01729 | Rejeitado: True

Veredito Geral Adversarial: PASS (100% REJEIÇÃO CONFIRMADA)
```

---

## 5. CONCLUSÕES DA AUDITORIA DO GATE

1. **O Gate A-01 NÃO foi a causa da falha:**
   - Na imagem real gerada pela AG3, o Gate A-01 é 100% matematicamente válido.
   - Se o caminho de execução tivesse alcançado o endereço `0x00DA0570`, o Gate teria aprovado a validação e saltado imediatamente para `0x00DA4001` (`nova_page_process`).
2. **O Gate A-01 nunca foi executado:**
   - Como o hook foi gravado no stub da Página 10 e o usuário testou o aplicativo Gravador (Página 24), a CPU nunca atingiu o Gate A-01 durante o teste físico.
3. **Classificação Oficial:** `PROVEN PASS`.
