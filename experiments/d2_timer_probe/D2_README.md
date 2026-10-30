# Probe D2 — teste do agendamento do timer `pump` (diagnóstico; NÃO é a NOVA)

Construído **offline**. **NÃO gravei o aparelho** (você ainda não autorizou a gravação).
Base: o D1 (que pintou uma tela sólida no hardware). Mesma imagem AG6 — mesmo hook
`0x00D0DD34`, mesmo Gate, `fallback = page24_init` — com o payload NOVA substituído por
um stub de 216 bytes em `0x00DA4000`. O Gate foi revalidado para o probe.

## Estados visuais
| Cor | Significado |
|---|---|
| **AZUL** (`0xF800`, azul neste painel BGR) | marcador inicial, **antes** de registrar o timer. |
| **VERDE** (`0x07E0`, verde em RGB565 **e** BGR565) | o callback do timer executou **e** completou a escrita no LCD. |
| **BRANCO** (`0xFFFF`) | defensivo: só se `sl_lv_timer_create` retornasse NULL. |

**Contrato real (desmontado):** `void* sl_lv_timer_create(void(*cb)(void*), u32 period, void* ud)`
(`0x00D59020`); callback `void cb(void* timer)`; timer tem `period@0, cb@8, repeat@16, flags@20(bit0=paused)`.
**Em falha de alocação a função NÃO retorna erro — entra em loop infinito (`0x00D5904C`).**
Logo não há indicador de erro seguro: o sinal real de "create falhou" é o **travamento**
(azul congelado), não branco. A checagem NULL→branco é só defensiva e, pelo contrato, não dispara.

O callback **pausa o próprio timer** (`flags|bit0`, exatamente o que o `lv_timer_handler`
checa em `0x00D5911C` para pular o timer) e **então** pinta verde **uma vez** — não mexe na
lista encadeada (sem reentrância/starvation) e **não** faz flush contínuo de 20 ms.

## Validação (tudo OK)
- `probe_entry` em `0x00DA4000`; ELF só com `.text` (216 B) — **sem `.data`/`.bss`** (não há crt para
  zerar; o buffer em `0x0086B000` é escrito antes de usar).
- Gate: `entry=0x00DA4001` (probe), `fallback=0x00D04325` (page24_init), `len=216`,
  `crc_word=0x9E9E == crc16(payload)`, trailer íntegro.
- Hook `0x00D0DD34 = 92f01cfc` **idêntico** ao AG6/D1; `0x00D00DCE` stock (`0cf087be`).
- FIRM `crc=0xA46A` confere e cobre o Gate. `update.up`: `CONFIG`/`SL6801`/footer `55AA`, CRC do payload confere.
- SRAM: buffer `0x0086B000..0x0086C000` (4 KiB) dentro de `0x86B000..0x870000`.
- D1 × D2 byte a byte: **230 bytes / 11 regiões** (payload do probe + `len/crc` do Gate + CRC FIRM); hook e código do Gate idênticos.
- AAPCS verificada na desmontagem (prólogo/epílogo, `lr`/SP preservados; callback com tail-call limpo).

## Arquivos (SHA-256 completo)
- **`diag_d2/update.up`** (1.724.672 bytes)
  `cc9d812fb9745ae73c7b310c6ee5cc85f447bed61d18c570da3fa9e18563f14e`
- `diag_d2/flash_d2_candidate.bin`
  `cdaf41044e72023bd77d5fbccda180da671a26e351bd4daa735f9e6b0c33ba63`
- Fonte: `diag_d2/probe2.c`, `probe2.ld`, `build_d2.py`

## Interpretação quando VOCÊ gravar (ao selecionar Gravador)
| Observado | Leitura |
|---|---|
| **Verde** | O timer `pump` É agendado e executado (mesmo com a GUI stock pausada) e o LCD responde desse contexto → **descarta #2 (agendamento)**. A falha da AG6 está no LVGL (init/flush) → próximo probe D3. |
| **Azul (fica azul)** | **Inconclusivo**: ou o timer não disparou, ou disparou mas a escrita verde não apareceu. **Não** conclua que o timer não executou. |
| **Branco** | `create` retornou NULL (não esperado pelo contrato). |
| **Trava (azul congelado)** | Possível falha de alocação do `create` (loop em `0x00D5904C`) **ou** HardFault. |
| **Reinicia em ~s** | Algo prende a CPU → watchdog. |

Observações honestas: o resultado AZUL do D1 **não** provou "retorno normal" nem "ausência de
HardFault" — provou apenas que uma escrita de LCD sólida chegou ao painel. O D2 acrescenta o
único grau de liberdade do timer.

## Riscos e recuperação (não é risco zero de brick)
- Gravar firmware tem risco inerente (queda de energia no erase/write).
- O probe pausa timers da GUI stock e escreve no LCD a partir da PreTask (azul) e da ViewTask
  (verde) — risco pequeno de concorrência/HardFault. Se travar/reiniciar, restaure.
- **Recuperação:** grave `…\CLAUDE-FINAL-BARRIER\install\pkg\update_restore_stock.up`
  (SHA-256 começa `7F6FC5F8…`), que reescreve `0x00D000..0x1E1000` com o firmware de fábrica
  (bootloader e PSMP intactos). Backups físicos preservados (`readback_pre`, `backup_20261024`).
