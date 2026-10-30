# FLASH RISK MATRIX — SL6801 (2 MiB, fim exclusivo)

## Regiões

| Região | Faixa | Conteúdo | Pode apagar/gravar? |
|---|---|---|---|
| Bootloader | `[0x000000,0x00D000)` | boot, `sd_update` | **NUNCA** |
| Tabela de partições | `[0x00D000,0x00E000)` | CRCs FIRM | só setor inteiro, a partir de imagem validada (bytes `0xD01C–0xD01D` mudam) |
| FIRM | `[0x00E000,0x1A0570)` | firmware stock + header | só setores necessários (`0xE000` timestamp, `0x10F000` stub) |
| TONE | `[0x1A1000,0x1A3038)` | sons | não alterar |
| NOVA | `[0x1A4000,0x1E0704)` | código NOVA | sim, setor a setor, com verificação |
| Livre | `[0x1E1000,0x1FC000)` | `FF` (verificado) | candidato a ensaio: **somente erase de 4 KiB** em `0x1F0000` |
| PSMP | `[0x1FC000,0x200000)` | NV, pareamentos BT | **NUNCA**. Bloco 64 KiB `0x1F0000` contém PSMP → erase de bloco 32/64 KiB e chip-erase proibidos |
| Status registers | SR1/SR2/SR3 | BP/QE/SRP | **NUNCA gravar**; só ler e registrar |

Regra: toda imagem para SPI deve ter bootloader == backup e PSMP == backup **mais recente**, verificado por script antes de qualquer gravação. `flash_run1.bin` e `flash_nova_candidate.bin` estão proibidos para gravação SPI (PSMP antiga).

## Falhas de instalação (C-01 e correlatos)

| Falha | Origem | Estados no modelo* | Recuperação hoje | Recuperação após SPI comprovado |
|---|---|---|---|---|
| Corte com tabela/header apagados | C-01 | 485 | **nenhuma comprovada** | SPI (planejada) |
| Corte com FIRM CRC inválido | C-01 | 6.437 | **nenhuma comprovada** | SPI |
| FIRM válida, NOVA incompleto (Gravador salta para lixo) | A-01 | 1.026 | SD restore se menu abrir (plausível) | SPI |
| Retry com mesmo timestamp ignorado | A-02 | 7.463 / 6.480 | pacote com timestamp novo (não validado) | SPI |
| Pacote corrompido no cartão aceito | M-06 | — | nenhuma comprovada | SPI |
| Futuro pacote apagando 4 KiB de PSMP | A-03 | aritmético | perda de NV (backup só via SPI) | SPI com PSMP do backup recente |
| Tensão errada / curto na garra | físico | — | **irrecuperável** | **irrecuperável** — mitigação só pela identificação |
| SR/QE alterado | operador | — | sem boot | SPI, se SR originais registrados |
| Dano de pad/dessoldagem | físico | — | risco físico | risco físico |

\* Estados discretos simulados, **não probabilidades**.

## Etapas C–F (critérios objetivos)

**C. Leitura externa** (pré: HARDWARE checklist aprovado). JEDEC ID igual em 3 leituras e igual ao datasheet; SR1–3 registrados; 2 leituras completas com reconexão da garra.
**D. Comparação criptográfica.** `sha256(read1)==sha256(read2)` **e** `== <sha256 of private full-chip dump>`. Única exceção: diferenças exclusivamente em `[0x1FC000,0x200000)` se o aparelho foi usado após 2026-10-23 → nova leitura vira referência (novo `.sha256`). Qualquer diferença fora da PSMP → PARAR.
**E. Ensaio controlado** (BLOQUEADO; exige autorização explícita): setor `0x1F0000` (4 KiB) — padrão sem `FF` → readback igual → erase 4 KiB → readback 4096×`FF` → flash inteira 2× igual à referência → boot de fábrica e BT pareado OK. **Prova apenas erase/programação naquele setor.** Não prova recuperação integral.
**F. Recuperação integral** (só após E): ciclo em que conteúdo real muda e volta — gravar setores que diferem (`0xD000`, `0xE000`, `0x10F000`, região NOVA) → readback 0 diferenças contra a imagem → restaurar do backup → leitura completa 2× igual à referência → boot de fábrica OK. Gravar o backup sobre si mesmo **não conta**. Somente após F a mitigação externa de C-01 é "comprovada"; C-01 continua aberto até haver correção estrutural.
