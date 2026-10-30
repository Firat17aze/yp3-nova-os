# YP3 NOVA — Plano de recuperação SPI externa (SL6801)

Status: **PLANO. Todas as operações físicas BLOQUEADAS. Nada foi executado no aparelho.**
Leitura externa: não comprovada. Escrita externa: não comprovada. Recuperação integral: não comprovada.
O defeito crítico C-01 **continua aberto** (ver §11): backup e leitura não o resolvem.

Legenda: **[F]** fato comprovado · **[I]** inferência estática · **[H]** hipótese a validar.

---

## 0. Por que SPI externo

- [F] O gatilho de PC-update da FIRM (página 51) é inalcançável neste hardware (NOVA_RECOVERY §10.2).
- [F] `update pc` só existe no shell de `/dev/uart2`.
- [F] O bootloader decide só pela PMU. O modo ROM 301a:2800 depende de uma tecla lida pela ROM, fora do dump; nunca foi observado.
- [F] O modo card-reader (301a:2801) lê a flash inteira (READ 0x07), mas não está provado que escreva.
- [I] Um programador externo fala direto com a NOR: não depende de FIRM, bootloader, ROM nem USB. É o único caminho de recuperação cujo funcionamento pode ser provado antes de qualquer gravação.

---

## 1. Identificação da memória

| Item | Situação |
|---|---|
| READID observado | [F] `85 14 85 14`, resposta do comando **proprietário** SmartLink (CDB vendor 0xC0, cmd 0x00) repassada pela ROM/FIRM. Não é a resposta JEDEC (0x9F) da memória; o formato lembra o REMS (0x90), mas **o comando SPI que a ROM emite não é conhecido**. |
| JEDEC ID (0x9F) | [H] **nunca lido.** Só o programador externo vai obtê-lo (§4). |
| Fabricante | [I] 0x85 é o código Puya, se o primeiro byte for o ID de fabricante. Confirmar pelo JEDEC e pela marcação. |
| Densidade | [F] 2 MiB pelo espelhamento no dump (READ em 2 MiB = 0). [I] 0x14 coerente com 16 Mbit. |
| Modelo exato | [H] **desconhecido.** Esses quatro bytes **não** identificam o modelo nem a variante. |
| Tensão | [H] **desconhecida e não deduzível do READID.** Ex. na família Puya 16 Mbit: H/SH = 2,3–3,6 V; sufixo **L = 1,65–2,0 V**. Só a marcação + a medida de VCC decidem. |
| Encapsulamento | [H] SOP-8 150/208 mil, TSSOP-8, WSON/USON-8 ou die no módulo. Só a placa responde. |
| Pinagem (se SOP/WSON-8 padrão) | 1 CS# · 2 SO/IO1 · 3 WP#/IO2 · 4 GND · 5 SI/IO0 · 6 SCLK · 7 HOLD#/IO3 · 8 VCC |
| Modo de barramento | [H] a SoC pode ler em Quad/XIP (0xC00000). Nesse caso o bit **QE** do status pode estar ligado e precisa ser preservado. |

### 1.1 Fotos e medidas necessárias (sem energia, salvo a medida de VCC)
1. Placa inteira, frente e verso, com luz difusa e sem reflexo.
2. Macro da flash, legível, com **todas as linhas** da marcação (ex.: `P25Q16H` / `SSH` / lote / data). Uma foto reta e uma a 30° (o laser costuma ser fraco).
3. Foto lateral do chip: com pernas (SOP/TSSOP) ou sem pernas (WSON/USON).
4. Marca do pino 1 e a orientação em relação à SoC.
5. Distância livre ao redor do chip (cabe uma garra?) e componentes altos vizinhos.
6. Conector da bateria e como desconectá-la.
7. Pads de teste próximos (UART TX/RX/GND, SPI) e o tamanho aproximado deles.
8. Medida de VCC: tensão entre o pino 8 e o pino 4 com o aparelho **ligado normalmente** (multímetro, ponta isolada, sem curto). Só leitura de tensão.

### 1.2 Decisão pela identificação
- Marcação legível com sufixo H/SH/SU **e** VCC medido em 3,0–3,4 V → programador de 3,3 V.
- Sufixo L/LE **ou** VCC medido em 1,7–2,0 V → **somente** com adaptador de 1,8 V. Um programador de 3,3 V pode danificar a flash.
- Marcação ilegível **e** VCC não medido → **PARAR**. Não conectar o programador.
- WSON/USON (sem pernas) → garra SOIC não serve: sondas pogo para WSON ou dessoldar. Reavaliar o risco antes.

---

## 2. Ferramentas e materiais

- Programador com tensão de I/O correta e suporte confirmado ao chip:
  - CH341A **versão 3,3 V corrigida** (a "preta" clássica põe ~5 V nas linhas de dados: proibida), ou CH347 / FT2232H / Raspberry Pi (spidev, 3,3 V).
  - Para variante 1,8 V: adaptador de 1,8 V **com tradução de nível nas linhas de dados**. Não basta só um regulador.
- Garra SOIC-8 de qualidade (Pomona 5250 ou equivalente) **ou** sondas WSON, conforme a §1.
- Software: `flashrom` (versão recente com suporte a Puya; senão usar o JEDEC lido com `-c` compatível só para leitura) ou NeoProgrammer/AsProgrammer.
- Multímetro, pulseira antiestática, lupa ou microscópio.
- Este repositório, com `evidence/flash_dump/readback_pre_20261023.bin` (SHA-256 `<sha256 of private full-chip dump>`).

---

## 3. Compatibilidade elétrica e riscos com o chip soldado

| Risco | Efeito | Mitigação |
|---|---|---|
| Programador alimenta VCC do chip, que também alimenta a SoC | Corrente alta, SoC acorda e disputa o barramento, leitura instável | Bateria desconectada e USB fora. Se a leitura for instável: SoC em reset (se houver pad) ou levantar o pino 8 / dessoldar |
| SoC dirige CS/CLK/IO | Leituras diferentes entre execuções | Exigir 2 leituras idênticas **e** iguais ao backup (§4). Se falhar, isolar |
| Tensão errada (5 V ou 3,3 V em chip de 1,8 V) | Dano permanente à flash ou à SoC | §1.2. Medir o I/O do programador antes de conectar |
| Garra mal assentada | ID 00/FF, dados lixo | Verificar o JEDEC antes de ler; reassentar; nunca gravar com conexão duvidosa |
| WP#/HOLD# presos pela placa | Escrita bloqueada ou leitura interrompida | Só leitura nesta fase; registrar o comportamento |
| Escrita de status register (BP/QE/SRP) | Chip protegido ou SoC sem boot (QE) | **Nunca gravar status.** Ler e registrar SR1/SR2/SR3 antes e depois |
| Dessoldagem | Placa ou pads danificados | Só se a leitura in-circuit falhar. Ar quente controlado, por quem tem prática |

---

## 4. Procedimento A — somente leitura (comprova a leitura externa)

Pré-condições: §1.2 aprovada, aparelho desligado, **bateria desconectada**, USB fora.

1. Medir o I/O do programador sem o chip (deve ser a tensão decidida na §1.2).
2. Conectar a garra (pino 1 alinhado). Conferir a continuidade da garra até os pinos, se possível.
3. **Ler o JEDEC ID (0x9F)** e o REMS (0x90) e registrar os bytes exatos. Não há valor JEDEC esperado comprovado.
   - Aprovado só se: fabricante = 0x85, a capacidade codificada = 16 Mbit, o resultado é igual em 3 leituras e coerente com a marcação do chip (§1.1).
   - ID 00/FF, instável ou incoerente com a marcação → **PARAR**, reassentar, no máximo 3 vezes. Persistindo → isolar (§3).
   - Se o JEDEC indicar uma variante de tensão diferente da decidida na §1.2 → **PARAR** e desconectar.
4. Ler SR1/SR2/SR3 e registrar (BP, QE, SRP). Não alterar.
5. Leitura completa nº 1 → `evidence/spi/spi_read1.bin`.
6. Desconectar e reconectar a garra. Leitura completa nº 2 → `spi_read2.bin`.
7. `sha256(spi_read1) == sha256(spi_read2)` **e** os dois `== readback_pre_20261023.bin`.
   - Se diferirem só em PSMP 0x1FC000–0x200000 e o aparelho foi ligado entre a leitura USB e a SPI: aceitar como NV novo. Gravar o novo backup como referência e repetir o passo 7 com ele.
   - Qualquer diferença fora de PSMP → **PARAR** (conexão ou contenção). Não seguir para escrita.
8. Guardar as leituras como somente leitura, com o `.sha256` e um log (data, programador, garra, tensão, IDs, SR).

**Resultado:** "leitura externa comprovada". Isto **não** prova que a escrita funciona.

## 5. Procedimento B — escrita limitada de teste (BLOQUEADO)

Só com autorização explícita, depois do Procedimento A. **Não executado.**

**Escopo:** prova apenas que o programador consegue apagar um setor de 4 KiB e programar páginas **naquele setor**, neste chip e nesta ligação. **Não** prova a recuperação integral da flash, nem apagamento de bloco/chip, nem escrita nas regiões de bootloader, FIRM, TONE ou PSMP.

Setor: **0x1F0000–0x1F0FFF**. [F] Está todo `FF` no backup e no candidato. Fica entre o fim do NOVA (0x1E0703) e a PSMP (0x1FC000).
**Proibido:** apagamento de bloco de 32/64 KiB aqui. O bloco de 64 KiB 0x1F0000–0x1FFFFF **contém a PSMP**. Só o comando de apagamento de setor de 4 KiB, com o endereço conferido antes.

Como o setor já está vazio, um "erase" sem efeito é indistinguível de um erase real. Por isso a prova é pela programação:
1. Ler o setor: precisa ser 4096 × `FF` (estado inicial registrado com SHA-256).
2. Programar um padrão **sem nenhum byte `FF`** e com bits 0 e 1 em todas as posições, dependente do endereço. Ex.: `byte[i] = (i * 0x5B + 0x3C) & 0xFF`, substituindo todo resultado `FF` por `0x00`. Registrar o SHA-256 do padrão.
3. Ler o setor de novo (leitura independente, depois de reconectar a garra). Aprovado só se for **byte a byte igual ao padrão**. Uma operação sem efeito deixaria `FF` e falharia aqui.
4. Apagar o setor (4 KiB) → ler → precisa voltar a 4096 × `FF`. Como agora havia dados, isso prova que o erase funcionou.
5. Ler a flash inteira duas vezes: as duas idênticas e iguais ao backup (fora de PSMP, a que mudar só por uso normal antes do teste). **0 bytes diferentes** em 0x000000–0x1FBFFF.
6. Ligar o aparelho normalmente: boot de fábrica OK, Bluetooth ainda pareado.

**Resultado aprovado:** "erase de setor e programação de páginas comprovados no setor 0x1F0000". Continua **não comprovado**: recuperação integral, escrita sobre dados existentes (bits 0 → 1 só via erase), regiões críticas e restauração do NOVA.

### 5.1 Quando a recuperação integral conta como comprovada
Só depois de um ciclo em que **o conteúdo de verdade muda e volta**, verificado por leitura completa:
- gravar setores cujo conteúdo difere do backup (no Procedimento C: 0xD000, 0xE000, 0x10F000 e a região NOVA);
- ler e confirmar a imagem nova (0 diferenças);
- restaurar esses setores a partir do backup;
- ler a flash inteira 2× → idêntica ao backup (fora de PSMP) → boot de fábrica OK.

Gravar o backup em cima dele mesmo **não prova nada** (operação sem efeito). Até o ciclo acima passar, a recuperação integral é **planejada, não comprovada**.

## 6. Procedimento C — instalação e restauração do NOVA (futuro)

Só depois de A e B e dos critérios da §8.

- Imagem de instalação: **gerada de novo depois das correções do Antigravity**, a partir do backup atual (bootloader, TONE e **PSMP atuais**). Nunca de `flash_run1.bin` nem de `flash_nova_candidate.bin` (esse tem PSMP antiga: 302 bytes de diferença).
- Gravação mínima por setores (só os setores que diferem do backup):
  - 0xD000 (CRC da tabela de partições: bytes 0xD01C–0xD01D)
  - 0xE000 (timestamp 0xE004)
  - 0x10F000 (stub BL 0x10F0E6–0x10F0E9)
  - 0x1A4000–0x1E0FFF (região NOVA; hoje 0x1A4000–0x1E0703)
  Nunca 0x0000–0xCFFF (bootloader) nem 0x1FC000–0x1FFFFF (PSMP).
- Depois de gravar: ler a flash inteira e verificar contra a imagem → 0 diferenças.
- Restauração: gravar os mesmos setores a partir do backup atual (ou a imagem inteira do backup) → ler e verificar → 0 diferenças contra o backup.

---

## 7. Preservação das configurações (verificado offline, 2026-10-23)

Referência: `readback_pre_20261023.bin` (SHA-256 `<sha256 of private full-chip dump>`, confere com o `.sha256`).

| Imagem | bootloader | ptable | FIRM | TONE | NOVA/livre | PSMP |
|---|---|---|---|---|---|---|
| `flash_run1.bin` | 0 | 0 | 0 | 0 | 0 | **302** (NV antiga) |
| `flash_nova_candidate.bin` | 0 | 2 | 5 | 0 | 236003 | **302** → **proibida para SPI** |
| `flash_nova_candidate_spi_current.bin` (`F5908034…`) | 0 | 2 | 5 | 0 | 236003 | **0** |

Todas as diferenças do candidato fora da região NOVA são as esperadas: 0xD01C–0xD01D (CRC), 0xE004 (timestamp) e 0x10F0E6–0x10F0E9 (stub).
Regra: toda imagem para SPI tem que ter `PSMP == backup mais recente` e `bootloader == backup`, verificados por script antes de gravar. As configurações e pareamentos Bluetooth vivem em PSMP.
O candidato atual é **pré-correções** do Antigravity: precisa ser refeito depois.

---

## 8. Alternativa ROM (smartlink_flash)

- [F] Documentação pública: modo bootloader 301a:2800 "SMTLINK DEVICE 2.00", entrada **com o aparelho desligado, segurando a tecla de boot ao conectar o USB**. A tecla "varia de aparelho para aparelho". Sair: pressão longa no power. O `init` só deve ser usado em modo bootloader (trava no card-reader).
- [F] O protocolo (CDB vendor 0xC0, READID 0x00, READ 0x07, CRC 0x82, ERASE 0x03–0x06, WRITEPAGE 0x02) bate com o que já funcionou aqui em leitura no modo 2801.
- Limitações que ainda impedem o método ROM:
  1. [H] A tecla de boot é desconhecida, e a ROM não está no dump.
  2. [F] O modo 2800 nunca foi observado neste aparelho.
  3. [H] A semântica de escrita/erase da ROM nunca foi testada neste chip (erase de setor vs bloco, status, proteção).
  4. [I] Mesmo funcionando, depende de USB e ROM; o SPI externo não.
- Decisão: não testar teclas aleatórias. O ROM fica como canal secundário; o SPI externo é o primário.

---

## 9. Critérios de autorização do primeiro flash do NOVA

Todos obrigatórios:

1. [ ] Chip identificado (marcação + VCC medido) e programador eletricamente compatível (§1.2).
2. [ ] Procedimento A aprovado: JEDEC OK, SR registrados, 2 leituras SPI idênticas e iguais ao backup.
3. [ ] Procedimento B aprovado: escrita, erase e verificação do setor 0x1F0000, flash íntegra e boot de fábrica OK.
4. [ ] Correções do Antigravity concluídas: 17 defeitos do Codex e mapeamento de teclas. **C-01 tratado conforme a §11**: correção estrutural comprovada **ou** mitigação externa testada (aprovação B + recuperação integral conforme a §5.1 aceita como pré-requisito explícito). Backup sozinho não conta.
5. [ ] Imagem NOVA regenerada a partir do backup atual; `tools/validate_image.py` 100% PASS; diff por região = só ptable CRC + timestamp + stub + região NOVA; PSMP e bootloader idênticos.
6. [ ] Teclas: o mapeamento usa só códigos que o hardware gera (LEFT/RIGHT, 0x81, 0xA0, 0x92), conferido contra §10.2 do NOVA_RECOVERY, e há um caminho de saída do NOVA para a UI de fábrica.
7. [ ] Imagem de restauração (backup atual) pronta, com SHA conferido, e a restauração por setores ensaiada no Procedimento B.
8. [ ] Bateria carregada; plano de interrupção escrito.

### Riscos que permanecem mesmo com programador
- Falha no boot do NOVA (travamento, tela preta): **recuperável** pelo SPI se A e B passaram.
- Dano elétrico por tensão errada ou curto na garra: **não recuperável** pelo SPI. Mitigado só pela §1.
- Pads ou pinos danificados ao dessoldar: risco físico.
- Status/QE alterado por engano: aparelho sem boot até restaurar o SR. Mitigação: não gravar status e registrar os valores.
- O NOVA pode gastar a NV (PSMP) de forma diferente: o backup precisa ser refeito antes de cada sessão de testes.

### Como saber que a restauração é real
- O Procedimento B prova só operações limitadas no setor 0x1F0000.
- A restauração integral só é real depois do ciclo da §5.1 (conteúdo diferente gravado → restaurado → flash inteira igual ao backup → boot OK).
- Para o **primeiro** flash do NOVA, isso implica aceitar que o próprio Procedimento C seja o primeiro ciclo real. O risco residual é aceito só se A e B passarem e a restauração por setores estiver escrita, conferida e ensaiada a seco (comandos e endereços revisados, sem executar).

---

## 10. Checklist sequencial

1. [ ] Tirar as fotos e medir o VCC (§1.1) → decidir a tensão e a garra (§1.2). **PARAR** se houver incerteza.
2. [ ] Conseguir o programador e a garra compatíveis (§2). Medir o I/O do programador.
3. [ ] Procedimento A (§4). **PARAR** em qualquer diferença fora de PSMP.
4. [ ] Atualizar a referência de backup se PSMP mudou. Refazer o `.sha256`.
5. [ ] Autorização explícita → Procedimento B (§5).
6. [ ] Aguardar as correções do Antigravity → regenerar a imagem a partir do backup → validar (§9.4–9.6).
7. [ ] Autorização explícita → Procedimento C (§6), com a restauração pronta.
8. [ ] Após o teste: ler a flash, guardar o estado, e restaurar a de fábrica quando decidido.

Critérios gerais de interrupção: ID incoerente, leituras diferentes entre si, diferença fora de PSMP, tensão fora do previsto, aquecimento do chip ou do programador, qualquer dúvida sobre a orientação do pino 1.

---

## 11. C-01 — três coisas diferentes

| Nível | O que é | Fecha o C-01? | Critério de aprovação |
|---|---|---|---|
| **Correção estrutural** | A instalação passa a ser atômica ou equivalente comprovado: uma falha em qualquer ponto (energia, reset, erro de escrita) nunca deixa um estado sem boot. Ex.: imagem ativa intacta até a nova estar verificada, troca por um único registro verificado, ou fallback automático validado. | **Sim** | Desenho documentado + teste de falha injetada em cada passo (offline/simulado e depois físico) mostrando boot em todos os casos. |
| **Mitigação por recuperação externa** | O C-01 continua existindo, mas qualquer estado sem boot é revertido por um canal independente da FIRM (SPI externo). | **Não fecha**; reduz a consequência. | Procedimento A + B aprovados **e** recuperação integral comprovada (§5.1), com o mesmo programador, garra e ligação que serão usados. |
| **Preservação de backup** | Ter `readback_pre_20261023.bin` com SHA conferido. | **Não**, e sozinha **não comprova recuperação nenhuma**. | Só é pré-requisito das outras duas. |

Situação em 2026-10-23: correção estrutural **não feita**; mitigação externa **não testada**; backup **preservado**.

---

## 12. Checkpoint 2026-10-23

- Operações físicas: **todas bloqueadas**. Nenhuma leitura, escrita ou erase SPI foi executada; nenhum comando foi enviado ao aparelho nesta fase.
- Verificado offline:
  - `readback_pre_20261023.bin` SHA-256 `<sha256 of private full-chip dump>` confere com o `.sha256`;
  - `flash_nova_candidate_spi_current.bin` (`F5908034…`) preserva bootloader, TONE e PSMP;
  - 0x1E1000–0x1FBFFF todo `FF` no backup e no candidato;
  - o bloco de 64 KiB 0x1F0000 contém a PSMP → só erase de setor.
- Abertos: identificação da memória (fotos + VCC), JEDEC nunca lido, A/B/C não executados, C-01 sem correção estrutural, candidato NOVA pré-correções do Antigravity.
- Próximo passo permitido: fotos e medida de VCC (§1.1). Nada mais até nova autorização.
