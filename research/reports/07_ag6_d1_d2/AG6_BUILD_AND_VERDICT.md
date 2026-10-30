# AG6 — correção do hook + parecer

**Dispositivo:** MP3 GENAI — SL6801 (ARM Cortex-M4, Thumb-2). **Data:** 2026-10-24.
**Regra:** nenhuma gravação física feita por mim. Esta é uma imagem/pacote candidato.

## 1. O que a AG6 corrige
A AG5 está fisicamente no chip e íntegra, mas hooka `0x00D00DCE` — o callback do
popup de "banco sujo", **fora** do caminho normal do Gravador — então a NOVA nunca
é chamada (ver `YP3-NOVA-HARDWARE-DIAGNOSTIC/AG5_HARDWARE_ROOT_CAUSE.md`).

A AG6 move o hook para o **despacho real da página 24 dentro de `switch_page`**:

```
0x00D0DD30  mov r2, r6          ; r2 = ctrl_id
0x00D0DD32  mov r0, r5          ; r0 = from_page
0x00D0DD34  bl  0x00DA0570      ; AG6: bl Gate   (stock: bl 0x00D04324 page24_init)
0x00D0DD38  b   0x00D0DBDE      ; cauda do switch_page (retorno aqui)
```

Esse ponto é alcançado por **toda** rota que abre a página 24 (clique normal do
Gravador **e** confirmação do popup de banco sujo), porque ambas chamam
`switch_page(…, page=24)`, que despacha pela tabela `tbh` (índice 23) para
`0x00D0DD30`. Desmontagem da imagem AG6 (evidência):

```
da0570:  b40f        push {r0, r1, r2, r3}
da0572:  481c        ldr  r0, [pc,#112]   ; base = 0x00DA4000
da0574:  491c        ldr  r1, [pc,#112]   ; len  = 249332
...      valida magic/len/crc_word/entry e CRC16 do payload...
sucesso: pop {r0-r3}; ldr.w ip,[entry];    bx ip  ; -> nova_page_process 0x00DA4001
falha:   pop {r0-r3}; ldr.w ip,[fallback]; bx ip  ; -> page24_init       0x00D04325
```

## 2. ABI / pilha (ponto crítico que você pediu)
- O hook é **`bl`** (não `b.w`): `lr = 0x00D0DD38` é preservado pela chamada.
- O Gate **só** faz `push {r0-r3}` … `pop {r0-r3}` e `bx ip`. **Não altera `lr` nem `sp`**
  além desse par balanceado (16 B). Portanto:
  - **Sucesso:** entra em `nova_page_process` com `r0=from_page, r2=ctrl_id` (como
    `page24_init` esperava) e `lr=0x00D0DD38`. Quando a NOVA inicializa e retorna
    (`bx lr`), volta a `0x00D0DD38` → `switch_page` conclui normalmente. **Nenhum
    frame vaza**; o `switch_page` não navega duas vezes.
  - **Falha do Gate:** entra em `page24_init` com os mesmos `r0-r3` e `lr=0x00D0DD38`
    → o Gravador stock abre **exatamente como no firmware de fábrica**. Fail-safe.
- `0x00D00DCE` permanece **stock** na AG6 (não reusa o hook errado da AG5).

## 3. Resultados dos testes (`tests/test_ag6.py` — todos PASS)
- Hook: `bl` (bit14=1) → Gate `0x00DA0570`; `0x00D00DCE` stock; stubs 10/24 stock.
- Gate: `push {r0-r3}`; magic/base/len/entry corretos; `crc_word` complementar e
  `== crc16(nova)=0xE137`; **fallback = `page24_init 0x00D04325`** (a mudança-chave).
- Payload NOVA idêntico a `nova_fw.bin` (sha `5a472e22…`); trailer válido.
- FIRM: CRC-16/CCITT `0xB55F` confere; partição cobre o Gate.
- `update.up`: header `CONFIG`/`SL6801`/footer `55AA`, CRC do payload confere,
  payload == prefixo da imagem, alinhado e antes da PSMP.
- **Adversarial:** imagem íntegra → NOVA; mutações em magic/len/crc_word/entry/payload
  → **todas** caem no fallback (Gravador stock). 
- **AG6 vs AG5 byte a byte:** diferem em **11 bytes / 5 regiões**, todas intencionais:
  `0xD01C` (CRC FIRM), `0x100DCE` (hook AG5 revertido p/ stock), `0x10DD34` (hook AG6),
  `0x1A05F4` (fallback do Gate). 0 diferenças inesperadas.

## 4. Entregáveis (caminhos + SHA-256)
- Imagem: `YP3-NOVA-AG6-FIX/candidate/flash_ag6_candidate.bin`
  `b601fee69c5ff57c6a83f743b53ee499f0f37f11bd44b69988d4a3f729c6eaf1`
- **Pacote: `YP3-NOVA-AG6-FIX/candidate/update.up` (1.970.432 bytes)**
  **`2dbbce8895ad34e94a119d02e81348fc8ebf4381de2a3ac70da4c6652313af17`**
- Fonte: `scripts/mkpatch_ag6.py`, `scripts/build_ag6.py`, `tests/test_ag6.py`,
  `candidate/gate.s`, `candidate/nova_fw.bin` (reaproveitado, inalterado).

## 5. VEREDITO: **PASS (condicional)**
A correção do hook está **construída, desmontada e verificada**: a AG6 intercepta a
página 24 no ponto certo, com ABI/pilha corretos e fallback limpo para o Gravador
stock. Isso resolve a causa-raiz demonstrada da AG5 (hook fora do caminho).

### Ressalvas honestas (NÃO é risco zero de brick)
1. **Runtime da NOVA não executado (ABI de entrada/retorno VERIFICADA).**
   Confirmei estaticamente (port.c + ELF) que `nova_page_process` cumpre o contrato
   de uma `page_init`: prólogo `stmdb sp!,{r4-r11,lr}` em `0x00DA4000`, inicializa
   (`lv_init`/UI) e **registra** o timer `pump` de 20 ms, e **RETORNA** pelo epílogo
   `ldmia.w sp!,{r4-r11,pc}` em `0x00DA43A8`. Como o Gate chega por `bl` (`lr=0x00D0DD38`)
   e não altera `lr`, o retorno da NOVA volta a `0x00D0DD38` → `switch_page` conclui a
   escrituração normalmente (sem vazar frame, sem navegação dupla). O **caminho de
   sucesso é ABI-correto**. Porém o **comportamento em runtime** (LVGL, teclado,
   cadência do `pump`/watchdog, concorrência PreTask×ViewTask) **não está provado em
   hardware** — o hook correto é necessário, não suficiente para garantir estabilidade.
2. **Aceitação do `update.up` não verificada no aparelho.** Repliquei exatamente o
   processo que gerou a AG5 (que o aparelho aceitou), mas não há prova sem gravar.
3. **Escopo do hook — VERIFICADO:** varredura exaustiva da imagem de 2 MiB
   (`scripts/find_page24_xrefs.py`) encontrou **exatamente 1** branch direto para
   `page24_init (0x00D04324)` — o `BL` em `0x00D0DD34` que a AG6 intercepta — e
   **0** referências por ponteiro (`0x00D04324`/`0x00D04325`). Portanto o hook
   cobre todo o acesso à página 24; não há chamada que o contorne. (O xref
   semântico do REA não rodou neste host: no Windows os provedores do REA —
   Ghidra/Hopper/IDA/Kuna — não aceitam imagem ARM headless. A varredura
   determinística é completa para esse fim: decodifica todo branch Thumb de 32
   bits e busca toda palavra-ponteiro.)
4. **Gravar firmware tem risco inerente** (queda de energia durante erase/write —
   risco C-01 não demonstrado como recuperável). O fallback reduz, não elimina.

## 6. Como testar fisicamente (feito por VOCÊ, não por mim)
O `update.up` grava via o atualizador por SD do stock (como AG3/AG4/AG5): copiar
`update.up` para o cartão e acionar a atualização no menu do aparelho. **Eu não
gravo nada.** Antes disso, recomendo a checagem de xrefs do item 5.3.
