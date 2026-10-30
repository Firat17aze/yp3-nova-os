# AG5 — CAUSA-RAIZ POR EVIDÊNCIA FÍSICA ATUAL

**Dispositivo:** MP3 GENAI — SmartLink SL6801 (ARM Cortex-M4, Thumb-2), SPI NOR Puya 0x85/0x14, 2 MiB.
**Data:** 2026-10-24. **Diretriz:** somente leitura; nenhuma gravação/erase/exec no aparelho.
**Autor da leitura:** esta sessão (leitura física feita agora, não backups anteriores).

---

## 0. O que é OBSERVADO vs INTERPRETADO

- **OBSERVADO** = bytes lidos agora do chip e desmontagem desses bytes.
- **INTERPRETADO** = leitura de fluxo de controle a partir da desmontagem (não executei o código no aparelho).

---

## 1. Leitura física (OBSERVADO)

Mecanismo: SCSI pass-through (`IOCTL_SCSI_PASS_THROUGH_DIRECT`) pelo driver **USBSTOR já presente**, em `\\.\PhysicalDrive1`, opcodes vendor **somente leitura** `INIT(0x81)`/`READID(0x00)`/`READ(0x07)`. Sem troca de driver, sem payload, sem escrita. Exigiu Administrador (UAC).

- `flash_id = 85 14 85 14` (Puya 0x85/0x14), confere com `dump_log.json`.
- Duas leituras independentes de 2 MiB, **idênticas**:
  - runA/runB SHA-256 `<sha256 of private full-chip dump>`
  - 0 blocos de 64 KiB divergentes entre as duas passagens.
- Arquivos: `flash_phys_runA_20261024T161710.bin`, `flash_phys_runB_20261024T161714.bin`.

### 1.1 Estado atual do chip vs referências (OBSERVADO)

| offset | chip (agora) | stock | AG3 | AG4 | AG5 |
|---|---|---|---|---|---|
| hook `0x100DCE` | `9f f0 cf bb` | `0c f0 87 be` | `0c f0 87 be` | `0c f0 87 be` | `9f f0 cf bb` |
| stub24 `0x10F134` | `f4 f7 ec ff` | `f4 f7 ec ff` | `f4 f7 ec ff` | `91 f0 1c fa` | `f4 f7 ec ff` |
| gate `0x1A0570` | `0f b4 1c 48` | `00 00 00 00` | `03 b4 1b 48` | `03 b4 1b 48` | `0f b4 1c 48` |
| nova `0x1A4000` | `2d e9 f0 4f` | `ff ff ff ff` | `2d e9 f0 4f` | `2d e9 f0 4f` | `2d e9 f0 4f` |
| trailer `0x1E0DF4` | `4e 4f 56 41` | `ff ff ff ff` | `24 0a de 00` | `24 0a de 00` | `4e 4f 56 41` |

Diferença total do chip para cada referência: stock 246.205 B; AG3 234.721 B; AG4 234.721 B; **AG5 10.893 B, primeira diferença em `0x1FC0F2`**.

**Interpretação:** a primeira diferença chip↔AG5 em `0x1FC0F2` significa que **`0x000000..0x1FC0F2` do chip é byte-idêntico à imagem AG5** — toda a região executável (bootloader, FIRM, hook, Gate, payload NOVA, trailer). Os 10.893 bytes restantes ficam todos em `0x1FC0F2..0x200000` = partição **PSMP/configuração** (estado do usuário), diferença esperada.

### A. A imagem AG5 está realmente gravada?
**SIM (OBSERVADO).** Hook, Gate, payload NOVA e trailer "NOVA" estão fisicamente presentes e idênticos à candidata AG5. A falha **não é de gravação**.

---

## 2. Causa-raiz (desmontagem dos bytes físicos)

### 2.1 Rotina do hook `0x00D00DA0` — `page1_record_build_cb` (OBSERVADO)

```
D00DA0 push {r4,lr}
D00DA2 ldr  r3,[pc,#48]      ; flag "recorder db dirty"
D00DA4 ldrb r3,[r3]
D00DA6 cmp  r3,#0x0A
D00DA8 bne  D00DB2
D00DAA ldr  r1,[pc,#44]      ; "-recorder db is dirty ..."
D00DAC ldr  r0,[pc,#44]
D00DAE bl   <printf veneer>
D00DB2 movs r0,#0
D00DB4 bl   D0E8EC           ; teardown de diálogo/popup
D00DB8 bl   D0E39C
D00DBC movs r0,#0
D00DBE bl   D3EDCC
D00DC2 movs r2,#2
D00DC4 movs r3,#0x18         ; página 24
D00DC6 mov  r1,r2
D00DC8 movs r0,#1
D00DCA ldmia.w sp!,{r4,lr}   ; pop {r4,lr}
D00DCE b.w  0xDA0570         ; <-- HOOK AG5 (stock: b.w 0xD0DAE0 switch_page)
```

### 2.2 Caminho normal de seleção do Gravador (ctrl_id = 2) (OBSERVADO)

```
D00FBA tbh [pc,r3,lsl#1]     ; despacho por ctrl_id (0..11); índice 2 -> D010F6
D010F6 bl  CFE714            ; armazenamento pronto?
D01102 bl  D45CAC            ; integridade do filesystem?
D01110 bl  D3EC50            ; "recorder db dirty?" -> r0
D01114 subs r5,r0,#0
D01116 ble  D0112A           ; db LIMPO (r0==0) -> D0112A
D0112A bne  D01130           ; Z=1 -> NÃO salta
D0112C movs r3,#0x18         ; página 24  <-- rota real do clique
D0112E b    D01036
D01036 ldrh r2,[r4,#12] / r1,[r4,#10] / r0,[r4,#8]   ; ctrl_id,event,from_page
D0103C b    D011F2
D011F2 ldmia.w sp!,{r4,r5,r6,r7,r8,lr}   ; EPÍLOGO (restaura frame)
D011F6 b.w  0xD0DAE0         ; switch_page -> abre página 24 (Gravador stock)
```

Rota do **db sujo** (r0>0): `D01118…D0101C bl D3EDA8` cria o popup cujo callback de OK é justamente `page1_record_build_cb` (`0x00D00DA0/..A1`).

### B. O hook físico corresponde ao candidato compilado?
**SIM (OBSERVADO).** `0x100DCE = 9f f0 cf bb = b.w 0xDA0570`, precedido de `pop {r4,lr}`.

### C. Os bytes do gate e do entrypoint estão presentes?
**SIM (OBSERVADO).** Gate em `0x1A0570` (`push {r0-r3}`), payload NOVA em `0x1A4000` (`push {r4-r11,lr}`, idêntico ao `nova_fw.bin`), trailer "NOVA"+tamanho em `0x1E0DF4`.

### D. O pacote sofreu transformação inesperada pelo Flashloader?
**NÃO na região executável (OBSERVADO).** Chip == AG5 em `0..0x1FC0F2`. Só a PSMP difere.

### E. Há falha demonstrável na instrução de desvio / ABI / fallback?
**A falha demonstrável é de ENDEREÇAMENTO DO HOOK (INTERPRETADO, com base na desmontagem):** `0x00D00DCE` pertence a `page1_record_build_cb`, o callback do popup de "banco sujo". O clique normal do Gravador com banco limpo segue `tbh→D010F6→…→D0112C→D01036→D011F2(epílogo)→D011F6(switch_page)` e **nunca passa por `0x00D00DCE`**. Logo o `b.w 0xDA0570` nunca executa, o Gate/NOVA nunca é chamado, e o Gravador stock abre por `0xD011F6`. Isso é consistente com o sintoma físico (Gravador normal, sem NOVA, sem travar/reiniciar).

### F. O que ainda depende de observar o código em execução?
- Não executei a NOVA; **não está provado** que o Gate valida a imagem, que o bootstrap/LVGL/teclado/watchdog funcionam quando alcançados. Corrigir o hook é **necessário mas não suficiente**.

---

## 3. Pontos corretos de interceptação (para AG6 — INTERPRETADO)

- **Opção A — `0x00D0112C`** (`movs r3,#24; b D01036`, 4 bytes): específico do Gravador, mas **o frame ainda está na pilha** (push em `D00F3C`, pop só em `D011F2`). Exige trampolim que restaure/ajuste SP antes de ir ao Gate, e fallback que retome o fluxo sem vazar frame nem navegar duas vezes.
- **Opção B — dentro de `switch_page`, no `bl page24_init` (≈`0x00D0DD34`)**: ABI limpa (frame já desfeito). Intercepta a instanciação da página 24 por qualquer rota. Precisa confirmar o endereço exato nos bytes físicos antes de usar.
- `0x00D011F6` **não** serve isolado: é a convergência de vários ícones (páginas 2/12/19/24/26/55…) e interceptaria todos.

## 4. Veredito do diagnóstico físico
**A AG5 está fisicamente instalada e íntegra; a causa da ausência da NOVA é o hook em rotina fora do caminho normal (callback de popup de banco sujo).** Gravação, Gate presente e payload presente estão descartados como causa. Pendente de prova em execução: Gate/bootstrap/LVGL.
