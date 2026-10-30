# Relatório Técnico — Resolução e Validação de A-01 (Gate Thumb-2 ABI)

**Status de A-01:** `PASS (APROVADO OFFLINE)`
**Escopo:** Thumb-2 ABI, preservação de `r0 = msg`, verificação de integridade CRC16 e salvamento de callee-saved registers.

---

## 1. Descrição do Defeito Original (AG1)

Na entrega AG1, o gate de entrada (`nova_entry_gate`) em `tools/mkpatch.py` possuía 116 bytes (92 bytes de código + 24 bytes de literal pool).
O teste adversarial independente do Claude (`test_gate_abi.py`) revelou que o gate sobrescrevia o registrador `r0` (que transporta o ponteiro para o objeto de mensagem `msg` despachado pela PreTask) durante o cálculo do CRC e salto.
- No caminho de sucesso (NOVA): `r0` recebia o endereço do salto (`0x00DA4001`) em vez de preservar `msg`.
- No caminho de fallback (Stock): `r0` recebia o endereço de retorno stock (`0x00D01729`).
- Como `sl_page10_process` e `nova_page_process` esperam receber `r0 = msg`, essa violação de ABI corrompia o acesso aos campos da mensagem (tipo de evento, ID de tela, tecla pressionada).

---

## 2. A Correção Integrada do GPT (124 Bytes)

O patch do GPT adotou o layout de 124 bytes (100 bytes de instruções Thumb-2/alinhamento + 24 bytes de literal pool):
- **Prólogo**: `push {r0, r1}` preserva o ponteiro da mensagem original e alinha a pilha em 8 bytes (conforme AAPCS).
- **Cálculo de Integridade**: Compara o trailer de 16 bytes no final do binário NOVA e calcula o CRC16-CCITT sobre todo o payload em flash.
- **Epílogo**:
  - Caminho NOVA (`success`): `ldr r3, entry_literal; pop {r0, r1}; bx r3`
  - Caminho Fallback (`fallback`): `ldr r3, fallback_literal; pop {r0, r1}; bx r3`
  - Alinhamento de literais: `nop (0xBF00)` garante alinhamento de 4 bytes para as 6 palavras literais.

### Disassembly Verificado do Gate (124 Bytes)
```assembly
00000000 <nova_entry_gate>:
   0: b403      push  {r0, r1}
   2: 4819      ldr   r0, [pc, #100]  @ base_literal
   4: 4919      ldr   r1, [pc, #100]  @ length_literal
   6: 4a1a      ldr   r2, [pc, #104]  @ crc_literal
   8: 1843      adds  r3, r0, r1
   a: f8d3 c000 ldr.w ip, [r3]
   e: 4b15      ldr   r3, [pc, #84]   @ magic_literal (0x41564F4E = "NOVA")
  10: 459c      cmp   ip, r3
  12: d123      bne.n 5c <fallback>
  14: 1843      adds  r3, r0, r1
  16: f8d3 c004 ldr.w ip, [r3, #4]
  1a: 458c      cmp   ip, r1
  1c: d11e      bne.n 5c <fallback>
  1e: f8d3 c008 ldr.w ip, [r3, #8]
  22: fa1f fc8c uxth.w ip, ip
  26: 4594      cmp   ip, r2
  28: d118      bne.n 5c <fallback>
  2a: f64f 73ff movw  r3, #65535      @ 0xffff
  2e: 1841      adds  r1, r0, r1

00000030 <crc_loop>:
  30: 4288      cmp   r0, r1
  32: d20e      bcs.n 52 <crc_done>
  34: f810 cb01 ldrb.w ip, [r0], #1
  38: ea8c 2c13 eor.w ip, ip, r3, lsr #8
  3c: ea8c 1c1c eor.w ip, ip, ip, lsr #4
  40: 021b      lsls  r3, r3, #8
  42: ea83 030c eor.w r3, r3, ip
  46: ea83 134c eor.w r3, r3, ip, lsl #5
  4a: ea83 330c eor.w r3, r3, ip, lsl #12
  4e: b29b      uxth  r3, r3
  50: e7ee      b.n   30 <crc_loop>

00000052 <crc_done>:
  52: 4293      cmp   r3, r2
  54: d102      bne.n 5c <fallback>

00000056 <success>:
  56: 4b07      ldr   r3, [pc, #28]   @ entry_literal (0x00DA4001)
  58: bc03      pop   {r0, r1}
  5a: 4718      bx    r3

0000005c <fallback>:
  5c: 4b06      ldr   r3, [pc, #24]   @ fallback_literal (0x00D01729)
  5e: bc03      pop   {r0, r1}
  60: 4718      bx    r3
  62: bf00      nop

00000064 <magic_literal>:     .word 0x41564F4E
00000068 <base_literal>:      .word 0x00DA4000
0000006c <length_literal>:    .word [tamanho do binário]
00000070 <crc_literal>:       .word [CRC16 calculado]
00000074 <entry_literal>:     .word 0x00DA4001
00000078 <fallback_literal>:  .word 0x00D01729
```

---

## 3. Evidências Binárias de Validação

### 3.1. Teste Adversarial do Claude (`test_gate_abi.py`)
Executado contra a candidata real local `source/build/fw/flash_nova_candidate.bin`:
- `valid_target_is_nova_entry`: `true` (`0x00DA4001`)
- `valid_r0_preserved_msg`: `true` (`r0 == 0x86C0DE00`)
- `valid_sp_restored`: `true` (`sp == 0x20000FC0`)
- `corrupt_target_is_stock_page10`: `true` (`0x00D01729`)
- `corrupt_r0_preserved_msg`: `true` (`r0 == 0x86C0DE00`)
- `corrupt_sp_restored`: `true` (`sp == 0x20000FC0`)
- `callee-saved registers (r4-r11)`: 100% intactos nos dois caminhos.
- **Veredito**: `PASS` (código de saída 0).

### 3.2. Simulação de Queda de Energia / Corrupção Progressiva (`test_gate_and_update.py`)
- Saltos inseguros para NOVA incompleto durante a gravação: `0` (contra 1026 na baseline desprotegida).
- Fallback seguro para firmware stock enquanto a imagem está incompleta ou corrompida: `1032` estados verificados.
- Salto autorizado para NOVA somente após 100% da imagem e trailer gravados: `3` estados finais.
- **Veredito**: `PASS` (código de saída 0).
