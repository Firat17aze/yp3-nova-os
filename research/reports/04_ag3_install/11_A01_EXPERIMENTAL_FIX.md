# 11 — A-01: FIX EXPERIMENTAL (OPCIONAL, DEFESA-EM-PROFUNDIDADE)

Artefato: `patches/02_a01_gate_hardened.S`. Monta com `arm-none-eabi-as -mcpu=cortex-m4 -mthumb` (rc 0). **Não** substitui o gate stock na imagem; é opcional. Nenhum `update.up` gerado.

## O que muda
Mantém todas as validações do gate stock e **acrescenta**, antes de saltar para `entry`:
- `crc_word` completo de 32 bits: `low16 == crc` **e** `high16 == (~crc)&0xFFFF` (valida o complemento);
- `trailer[12] == entry` (literal do gate) — exige que o `entry` do trailer coincida com o destino FIRM.

Assim os dois asserts do laboratório passam **sem remover nenhum assert** e **sem enfraquecer** o gate (as checagens só restringem; nunca ampliam o que é aceito).

## ABI e orçamento (verificados)
- Preserva r0, r1 (salvos/restaurados) e **r4, r5** (agora empilhados: `push {r0,r1,r4,r5}` / `pop`), pois o código endurecido usa r4 como scratch. Scratch: r2, r3, ip. Isto corrige um erro da minha própria primeira versão (que clobberava r4 — violação de AAPCS), pego pela emulação (`r4_preserved`).
- Tamanho: 144 B (gate stock = 124 B) → +20 B, dentro do espaço de padding pós-FIRM (`0x1A0570..0x1A1000`); FIRM CRC16 seria recalculado por `mkpatch` como já faz.

## Emulação (PROVEN_BINARY) — `logs/emu_a01_gate.json`
| caso | gate stock | gate endurecido |
|---|---|---|
| imagem válida | entry | **entry** (r0/r1/r4 preservados) |
| complemento do CRC mutado | entry (ignora) | **fallback** (detecta) |
| `entry` do trailer mutado | entry (ignora) | **fallback** (detecta) |
| crc-baixo mutado | fallback | **fallback** |

`emu_a01_gate.py` retorna exit 0: stock reproduz os dois "FAIL" como design; endurecido detecta ambos e mantém a imagem válida saltando para `entry` com r0/r1/r4 preservados.

## Recomendação
A correção de segurança **não é necessária** (o contrato real não exige os campos — `10`). Se a AG3 quiser alinhar o teste do laboratório ao gate, as opções são: (a) ajustar a expectativa do teste para "campos redundantes não validados" com a fundamentação de `10`; ou (b) adotar este gate endurecido (defesa-em-profundidade), reavaliando o orçamento de bytes e recalculando o CRC16 da FIRM. Recomendo (a) por simplicidade; (b) fica disponível e comprovado.
