# 10 — A-01: CONTRATO REAL DO TRAILER

Evidência: disassembly do gate `nova_entry_gate` (`GATE_CODE_PREFIX` de `mkpatch.py`, SHA-256 `36b6b3f2…`) em `0xDA0570`, e emulação Unicorn (`tests/emu_a01_gate.py`, `logs/emu_a01_gate.json`, exit 0).

## O que o gate realmente lê e compara (PROVEN_BINARY)
O gate carrega do **seu próprio pool literal** (que fica dentro da partição FIRM, protegida pelo CRC16 da FIRM recalculado por `mkpatch`): `base`, `len`, `crc`, `entry|1`, `fallback|1`. Depois:
```
trailer@base+len:  [0]=magic  [4]=len  [8]=crc_word  [12]=entry
da057e cmp magic == 0x41564F4E        -> senão fallback
da058a cmp trailer[4] == len(pool)    -> senão fallback
da0592 uxth ip = trailer[8] & 0xFFFF  -> compara com crc(pool)  (só 16 bits baixos!)
da05a0..be: CRC16 sobre [base,base+len)  -> compara com crc(pool)
da05c6 bx entry(pool)                  (NÃO usa trailer[12])
senão  bx fallback(pool)
```

## Conclusão: os dois "FAIL" do Codex são de projeto, não falhas de segurança
1. **Complemento do CRC** (bits 16–31 de `trailer[8]`): o gate faz `uxth` → ignora a metade alta. Mutá-la não muda o salto.
2. **Campo `entry` do trailer** (`trailer[12]`): o gate salta para o `entry` do **seu pool** (literal em FIRM), nunca para o do trailer. Mutá-lo não redireciona nada.

Ambos os campos são **redundância informativa**; o destino efetivo e o CRC efetivo vêm de literais cobertos pelo CRC16 da FIRM. Logo:
- **Violação de contrato de formato / expectativa de teste**: sim (o laboratório esperava rejeição).
- **Violação de segurança (redirecionamento/execução de payload corrompido)**: **não** — concordante com o próprio Codex ("o destino usado é um literal coberto por FIRM").

Emulação (stock gate), `logs/emu_a01_gate.json`:
| caso | alvo | r0/r1 |
|---|---|---|
| imagem válida | **entry** | preservados |
| magic / len / crc-baixo / byte da imagem mutados | **fallback** | preservados |
| complemento do CRC mutado | **entry** (ignorado) | preservados |
| `entry` do trailer mutado | **entry** (ignorado) | preservados |

ABI confirmada: r0, r1 e r4..r11 preservados; só r2/r3/ip são scratch; `push {r0,r1}`/`pop`.

## Respostas às perguntas obrigatórias
1. O campo `entry` é **consumido**? Não — apenas informativo; a execução usa o literal `entry` do gate (FIRM).
2. Outro literal de entrada? Sim, o do pool do gate.
3. O CRC cobre os bytes relevantes? Sim — CRC16 sobre toda a imagem `[base,base+len)`.
4. Complemento é redundância intencional? Sim.
5. O stock depende dessa validação? Não.
6. Alterar esses campos afeta segurança? Não; só coerência de metadados.
7. Resultado esperado dos testes? Ou aceitar que são campos não validados (documentar), ou endurecer o gate (fix opcional em `11`).
8. Precisa mudar o assembly? **Não é necessário** para segurança. Fornecido fix opcional de defesa-em-profundidade.

## Decisão
Não removo asserts do laboratório e não altero o gate stock arbitrariamente. Documento que o **contrato real não exige** esses campos. Para quem quiser defesa-em-profundidade, há um gate endurecido experimental (`11`) que passa os dois asserts **sem** enfraquecer nada.
