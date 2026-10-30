# Comparacao da flash FISICA (estado atual) vs referencias

- Sessao: `20261024T165707`  gerado: 2026-10-24T16:57:16.401
- runA `flash_phys_runA_20261024T165712.bin` sha256 `<sha256 of private full-chip dump>`
- runB `flash_phys_runB_20261024T165716.bin` sha256 `<sha256 of private full-chip dump>`
- Duas leituras identicas: **True**
- Blocos de 64 KiB divergentes entre as duas leituras: **0**

## Bytes nos offsets diagnosticos

| offset | chip (phys) | stock | ag3 | ag4 | ag5 |
|---|---|---|---|---|---|
| hook@100DCE | `0c f0 87 be` | `0c f0 87 be` | `0c f0 87 be` | `0c f0 87 be` | `9f f0 cf bb` |
| stub24@10F134 | `f4 f7 ec ff` | `f4 f7 ec ff` | `f4 f7 ec ff` | `91 f0 1c fa` | `f4 f7 ec ff` |
| gate@1A0570 | `0f b4 1c 48` | `00 00 00 00` | `03 b4 1b 48` | `03 b4 1b 48` | `0f b4 1c 48` |
| nova@1A4000 | `2d e9 f0 4f` | `ff ff ff ff` | `2d e9 f0 4f` | `2d e9 f0 4f` | `2d e9 f0 4f` |
| trailer@1E0DF4 | `4e 4f 56 41` | `ff ff ff ff` | `24 0a de 00` | `24 0a de 00` | `4e 4f 56 41` |

## Diferenca total vs cada referencia

| ref | bytes diferentes | 1o diff |
|---|---|---|
| stock | 246147 | 0xD018 |
| ag3 | 234663 | 0xD018 |
| ag4 | 234663 | 0xD018 |
| ag5 | 10845 | 0xD01C |

## AG5 fisicamente instalada? **False**
(True apenas se hook@100DCE, gate@1A0570, nova@1A4000 e trailer@1E0DF4 do chip baterem com a AG5.)
