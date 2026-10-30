# FLASH UPDATE FAILURE MATRIX — MATRIZ EXAUSTIVA DE FALHAS DE ATUALIZAÇÃO
## Análise Sistemática dos 13 Cenários de Risco em Firmware Embarcado (SL6801 / NOVA OS)

**Operação:** YP3 NOVA OS — Agente de Segurança 02  
**Data:** 2026-10-24  
**Classificação do Risco Global:** `ALTO / CRÍTICO`  
**Escopo:** Ciclos de vida de atualização via `update.up`, gravação SPI NOR e procedimentos de recuperação física.

---

## Metodologia de Avaliação

Cada cenário de falha é analisado com base em evidências verificáveis extraídas da engenharia reversa do bootloader stock (`0x000000..0x00D000`), dumps de memória física (`readback_pre_20261023.bin`), relatórios de auditoria e modelos de simulação matemática.

As estimativas de probabilidade **não utilizam números arbitrários ou inventados**; baseiam-se estritamente na contagem de estados discretos no modelo de transição do atualizador, na janela temporal de exposição e em fatores físicos intrínsecos de bancada.

---

### Cenário 1: Interrupção da Alimentação Durante a Atualização

- **Causa:** Desconexão acidental do cabo USB, esgotamento súbito de bateria não monitorada ou falha do circuito PMU durante a fase de apagamento ou gravação.
- **Consequência:** Perda completa ou parcial da tabela de partições (`0x00D000`), cabeçalho da FIRM (`0x00E000`) ou corpo executável da FIRM (`0x00E030..0x1A0570`). O aparelho não inicializa o menu stock nem o sistema operacional (Hard Brick).
- **Severidade:** `CRÍTICA`
- **Evidência Existente:** Disassembly do bootloader em `0x8279A0..0x827A92` demonstra que o atualizador apaga em massa 469 setores (setor 13 ao 481) antes de gravar a primeira página. No modelo discreto de 7.958 estados do atualizador, existem **485 estados** com tabela/cabeçalho incompletos e **6.437 estados** com FIRM corrompida (`codex_audit/update/RELATORIO_UPDATE.md`).
- **Probabilidade:** Condicionada à janela temporal. O apagamento de 469 setores NOR SPI leva de 15 a 45 segundos dependendo do tempo de ciclo do chip ($t_{SE} \approx 30\text{--}100\text{ ms}$ por setor). Sem fonte de alimentação externa estabilizada, a probabilidade física de corte é real.
- **Mecanismos de Detecção:** Leitura externa via SPI NOR (verificação de setores preenchidos com `0xFF` ou checksums truncados).
- **Mitigações Existentes:** Nenhuma no bootloader stock. No pacote AG2: gate Thumb-2 A-01 protege **apenas** a janela tardia (1.026 estados onde a FIRM já foi gravada com sucesso).
- **Mitigações Ainda Necessárias:** Bateria carregada em 100% com cabo de alimentação conectado diretamente ao computador; caminho de recuperação independente comprovado (SPI externo) pronto antes de iniciar a atualização.
- **Dependência de Testes Físicos:** Sim. Teste em hardware sob alimentação controlada.
- **Risco Residual:** `CRÍTICO`. A vulnerabilidade estrutural de C-01 no bootloader stock não pode ser eliminada por software.

---

### Cenário 2: Erro de Gravação na Flash SPI

- **Causa:** Setor de flash defeituoso, desgaste de ciclos de escrita/apagamento (endurance limit), subtensão durante escrita ($V_{CC} < V_{min}$) ou instabilidade no barramento SPI interno entre SoC e memória NOR.
- **Consequência:** Bytes gravados incorretamente (bit flipping de 1 para 0 ou falha na transição para 0). Se ocorrer na partição FIRM ou na tabela, causa rejeição no bootloader ou HardFault na CPU ARM.
- **Severidade:** `ALTA`
- **Evidência Existente:** Disassembly em `0x827B98..0x827BB4` revela que a rotina `sd_update` compara os bytes lidos com os dados transmitidos após a escrita de cada página. Se houver falha, o atualizador para a gravação, deixando a flash no estado intermediário.
- **Probabilidade:** Baixa em chips SPI novos (típico $> 100.000$ ciclos), porém desconhecida para o chip em questão devido ao histórico de uso e falta de part number exato.
- **Mecanismos de Detecção:** Rotina interna de readback do atualizador stock; conferência de CRC16 de partições no boot; leitura integral externa por programador SPI.
- **Mitigações Existentes:** Algoritmo de verificação de página no atualizador stock.
- **Mitigações Ainda Necessárias:** Leitura completa do chip com gravador externo para certificar integridade dos setores livres antes de gravar.
- **Dependência de Testes Físicos:** Sim. Verificação de integridade física dos setores.
- **Risco Residual:** `MÉDIO`. Se a gravação falhar no meio do processo, o dispositivo fica preso em estado corrompido sem recuperação automática.

---

### Cenário 3: Corrupção Silenciosa de Dados no Cartão microSD

- **Causa:** Bloco corrompido no cartão de memória, ejeção forçada no PC sem sincronização (bit dirty no sistema de arquivos FAT32) ou erro na controladora SD do player.
- **Consequência:** O arquivo `update.up` é lido com dados inválidos e gravado na memória SPI NOR.
- **Severidade:** `ALTA`
- **Evidência Existente:** Análise em `codex_audit/update/RELATORIO_UPDATE.md` (achado M-UP-01): o atualizador stock verifica apenas que os bytes lidos do SD conferem com os bytes gravados na flash (readback check). Ele **não** valida o CRC do cabeçalho `CONFIG` (+0x14) contra os dados em voo. Um arquivo corrompido no cartão é gravado na íntegra.
- **Probabilidade:** Desconhecida, mas historicamente frequente em mídias microSD genéricas (a unidade `D:` do player já apresentava status "Warning" na auditoria inicial de hardware).
- **Mecanismos de Detecção:** Hash SHA-256 do arquivo copiado para o SD antes da inserção no player; validação offline pelo script `tools/validate_image.py`.
- **Mitigações Existentes:** O validador offline AG2 `validate_image.py` testa 38 regras de integridade estática no arquivo local.
- **Mitigações Ainda Necessárias:** Protocolo rigoroso de conferência criptográfica (`sha256sum`) do arquivo `update.up` diretamente na mídia montada antes da desconexão segura do computador.
- **Dependência de Testes Físicos:** Não. Procedimento de checagem puramente procedural no host.
- **Risco Residual:** `BAIXO`, desde que o procedimento de verificação de hash seja seguido rigorosamente.

---

### Cenário 4: Incompatibilidade Estrutural do Firmware

- **Causa:** Offset de partição incorreto, sobreposição de seções de memória (`FIRM`, `TONE`, `NOVA`, `PSMP`), ou tabelas de vetores de interrupção desalinhadas.
- **Consequência:** Colisão de dados em runtime, sobrescrita de funções críticas do sistema, travamento imediato ao acessar recursos de áudio ou tela.
- **Severidade:** `ALTA`
- **Evidência Existente:** Análise de layout de memória AG2 (`MEMORY_MAP_REPORT.md` e `ARM_BUILD_REPORT.md`). A partição FIRM termina em `0x1A05EC`, TONE ocupa `0x1A1000..0x1A3038`, e NOVA inicia em `0x1A4000` até `0x1E0660`. Existe uma folga de segurança de 2.580 bytes entre FIRM e TONE, e 3.976 bytes entre TONE e NOVA.
- **Probabilidade:** Nula na candidata AG2 integrada atual (validada formalmente).
- **Mecanismos de Detecção:** Linker script `source/fw/link.ld` com `ASSERT` estático de limites de memória; `tools/validate_image.py`.
- **Mitigações Existentes:** 38/38 checks aprovados em `validate_image.py`. O script bloqueia builds que ultrapassem os limites de cada partição.
- **Mitigações Ainda Necessárias:** Manter os scripts de validação no pipeline de build.
- **Dependência de Testes Físicos:** Não. Verificado estaticamente.
- **Risco Residual:** `QUASE NULO`.

---

### Cenário 5: FIRM com Metadados Válidos, mas Código Incompleto

- **Causa:** Atualização interrompida após o término da gravação da partição FIRM, mas com código incompleto ou corrompido em áreas adjacentes; ou stub da página 10 apontando para endereço inválido com CRC da FIRM já atualizado.
- **Consequência:** A CPU inicializa a FIRM com sucesso, mas ao entrar no aplicativo modificado (página 10 do Gravador), salta para memória não programada (`0xFF`), executando instruções indefinidas ou entrando em HardFault.
- **Severidade:** `ALTA`
- **Evidência Existente:** Achado histórico A-UP-01: existiam 1.026 estados no modelo onde o CRC da FIRM era válido, o hook `0x00D0F0E6` estava ativo para `0x00DA4000`, mas o código do NOVA estava incompleto (`codex_audit/update/RELATORIO_UPDATE.md`).
- **Probabilidade:** Eliminada na candidata AG2 através da correção A-01.
- **Mecanismos de Detecção:** O gate Thumb-2 de 124 bytes inspeciona o trailer de 16 bytes e o CRC16-CCITT de todo o payload NOVA antes de autorizar o salto.
- **Mitigações Existentes:** Gate `nova_entry_gate` (124 bytes) implementado em `source/tools/mkpatch.py` e validado por `test_gate_abi.py` e `test_gate_and_update.py`. Em caso de falha de integridade do NOVA, desvia transparentemente para a rotina original stock da página 10 (`0x00D01729`).
- **Mitigações Ainda Necessárias:** Nenhuma adicional no software da AG2.
- **Dependência de Testes Físicos:** Validação em hardware do comportamento do menu sob fallback.
- **Risco Residual:** `BAIXO`.

---

### Cenário 6: Falha de Inicialização (Boot Failure)

- **Causa:** Ponteiro de pilha inicial (`MSP`) incorreto, vetor de reset inválido, ou falha de inicialização de barramentos básicos de clock/SRAM pelo bootloader.
- **Consequência:** A CPU Cortex-M4 trava na instrução de reset; tela permanece preta sem qualquer reação visual ou consumo de corrente dinâmico.
- **Severidade:** `CRÍTICA`
- **Evidência Existente:** Disassembly do bootloader (`0x820000..0x8204D0`). O vetor de reset da FIRM fica em `0x00E000` (cabeçalho com `loadAddr` e `entryPoint`). A candidata AG2 não altera o vetor de reset primário da FIRM nem o bootloader stock (`0x000000..0x00D000`).
- **Probabilidade:** Baixa sob instalação completa e íntegra; Crítica sob interrupção durante a escrita de `0x00E000`.
- **Mecanismos de Detecção:** Monitoramento de corrente na alimentação e osciloscópio na linha de clock SPI/cristal do SoC.
- **Mitigações Existentes:** Preservação estrita dos primeiros 48 KiB do dump original de fábrica.
- **Mitigações Ainda Necessárias:** Gravação externa de recuperação preparada antes de testar.
- **Dependência de Testes Físicos:** Sim.
- **Risco Residual:** `ALTO` se associado à atualização via SD; `BAIXO` se gravado por SPI com verificação completa.

---

### Cenário 7: Travamento Durante o Boot (Hang / Deadlock)

- **Causa:** Condição de corrida entre PreTask (Task 11) e ViewTask (Task 3) na inicialização de periféricos compartilhados (LCD GC9106, I2C da PMU, DMA de áudio), gerando contenção de barramento ou loop infinito de espera ativa.
- **Consequência:** O dispositivo liga, exibe logotipo ou tela congelada e não responde aos botões físicos.
- **Severidade:** `ALTA`
- **Evidência Existente:** Auditoria A-08 em `RELATORIO_A08.md`. O RTOS proprietário é preemptivo por prioridades. Embora o guarda `lvgl_busy` tenha sido introduzido, não há confirmação temporal em osciloscópio da comutação de contexto.
- **Probabilidade:** Desconhecida no hardware real até a instrumentação de bancada.
- **Mecanismos de Detecção:** Linha serial UART de depuração do SoC (`0x000002b0`); pino de heartbeat em GPIO.
- **Mitigações Existentes:** Remoção do registrador fantasma `0x40000024`; implementação de mutex defensivo `lvgl_busy` e checagem de flags em voo (`render_inflight`, `timer_iterator_inflight`).
- **Mitigações Ainda Necessárias:** Instrumentação em bancada (osciloscópio / analisador lógico) com gravação monitorada.
- **Dependência de Testes Físicos:** Sim, absoluta (motivo pelo qual A-08 permanece BLOCKED).
- **Risco Residual:** `ALTO` para estabilidade em execução; não destrói a flash, mas impede o uso.

---

### Cenário 8: Bootloop Contínuo

- **Causa:** O watchdog de hardware do SoC reinicia o sistema periodicamente devido a um travamento recorrente na inicialização da FIRM ou do RTOS; ou uma exceção HardFault dispara reset cíclico.
- **Consequência:** O aparelho liga e desliga ciclicamente, impossibilitando a operação e dificultando a enumeração USB estável.
- **Severidade:** `ALTA`
- **Evidência Existente:** Rotina de watchdog stock em `0x00D46BBC` chamada pela ViewTask. A taxa de alimentação do watchdog depende do processamento das tarefas normais do RTOS.
- **Probabilidade:** Desconhecida para o código integrado em execução física.
- **Mecanismos de Detecção:** Comportamento visual cíclico do display e oscilação periódica do consumo de corrente na fonte de alimentação.
- **Mitigações Existentes:** Tratamento defensivo de exceções e preservação da cadeia stock fora da página 10.
- **Mitigações Ainda Necessárias:** Plano de recuperação independente por gravador SPI que permita regravar a flash a frio (com alimentação externa e chip desenergizado/isolado).
- **Dependência de Testes Físicos:** Sim.
- **Risco Residual:** `MÉDIO`.

---

### Cenário 9: Impossibilidade de Acessar o Atualizador Stock

- **Causa:** Falha na inicialização da FIRM que impede o sistema operacional de carregar o menu de configurações onde reside a opção de "Atualização por SD"; ou timestamp de pacote igual que faz o bootloader ignorar o arquivo `update.up` (achado A-02).
- **Consequência:** O usuário não consegue iniciar um novo processo de restauração utilizando o cartão microSD.
- **Severidade:** `CRÍTICA`
- **Evidência Existente:** Análise em `codex_audit/update/RELATORIO_UPDATE.md` (achado A-UP-02). O bootloader compara o timestamp antes de gravar. Se o timestamp gravado na flash em `0x00E004` já for igual ao do pacote, retorna `0xFC` e ignora o cartão.
- **Probabilidade:** Certeza absoluta caso a FIRM seja corrompida antes de carregar o menu stock; Alta em retentativas com o mesmo pacote sem a correção de timestamp.
- **Mecanismos de Detecção:** Aparelho ignora o arquivo `update.up` inserido no cartão.
- **Mitigações Existentes:** Correção A-02 implementada na ferramenta `mkupdate.py` (`--bump-timestamp`), garantindo que pacotes de recuperação tenham timestamp incrementado e CRC16 da partição devidamente recalculado.
- **Mitigações Ainda Necessárias:** Ter gravador SPI físico preparado, pois o instalador SD depende da inicialização bem-sucedida do menu stock ou da ação do bootloader primário.
- **Dependência de Testes Físicos:** Sim.
- **Risco Residual:** `CRÍTICO` sem ferramenta SPI externa.

---

### Cenário 10: Perda de Configurações Persistentes (Partição PSMP)

- **Causa:** Pacote de atualização com tamanho excessivo cujo cálculo de apagamento no bootloader alcance a região de parâmetros não-voláteis (`[0x1FC000, 0x200000)`); ou comando de apagamento de bloco (32 KiB ou 64 KiB) englobando o setor `0x1FC000`.
- **Consequência:** Destruição irreversível de chaves de pareamento Bluetooth, calibrações de áudio e configurações persistentes do usuário.
- **Severidade:** `ALTA`
- **Evidência Existente:** Achado A-UP-03 (`RELATORIO_UPDATE.md`). A fórmula do bootloader `n = ((filesize - 0xD000) >> 12) + 1` adiciona 1 setor extra de apagamento. O dump recente `readback_pre_20261023.bin` confirmou que a PSMP contém 9.300 bytes úteis e 302 bytes modificados recentemente (`0x1FE000..0x1FE476`).
- **Probabilidade:** Eliminada para os pacotes atuais (AG2 ocupa até `0x1E1000`, e o apagamento atinge `0x1E2000`, muito antes de `0x1FC000`).
- **Mecanismos de Detecção:** Auditoria estática em `tools/validate_image.py` que testa se `erase_end <= 0x1FC000`.
- **Mitigações Existentes:** Guarda de validação implementada no gerador `mkupdate.py` e validação obrigatória no build. Regra de banimento total de comandos *Block Erase* (32k/64k) ou *Chip Erase* em procedimentos de regravação SPI.
- **Mitigações Ainda Necessárias:** Procedimento operacional de backup da PSMP antes de qualquer intervenção em bancada.
- **Dependência de Testes Físicos:** Não para prevenção; Sim para recuperação se apagado.
- **Risco Residual:** `BAIXO`.

---

### Cenário 11: Restauração Utilizando Backup Incompatível

- **Causa:** Gravação integral de imagem antiga (`flash_run1.bin`) sobre o chip atual, ignorando as alterações de estado ocorridas na PSMP em 2026-10-23 (`readback_pre_20261023.bin`).
- **Consequência:** Regressão das configurações persistentes, perda de dados de emparelhamento Bluetooth criados recentemente e divergência de hashes de integridade.
- **Severidade:** `MÉDIA`
- **Evidência Existente:** Análise criptográfica em `RECOVERY_READINESS.md §Verificação offline`: `flash_run1.bin` possui SHA-256 `<sha256 of private full-chip dump>`, enquanto `readback_pre_20261023.bin` possui SHA-256 `<sha256 of private full-chip dump>`, com exatamente 302 bytes diferentes no setor `0x1FE000`.
- **Probabilidade:** Alta caso operadores utilizem scripts genéricos de restauração sem checagem de hash de referência.
- **Mecanismos de Detecção:** Comparação criptográfica estrita contra o hash canônico do dump mais recente.
- **Mitigações Existentes:** Proibição formal documentada em `FLASH_RISK_MATRIX.md` do uso dos arquivos `flash_run1.bin` e `flash_nova_candidate.bin` para gravação SPI direta.
- **Mitigações Ainda Necessárias:** Bloqueio procedural exigindo o uso exclusivo de `flash_nova_candidate_spi_current.bin` e `readback_pre_20261023.bin`.
- **Dependência de Testes Físicos:** Não. Controle estrito de arquivos.
- **Risco Residual:** `BAIXO`.

---

### Cenário 12: Erro de Identificação do Chip de Memória Flash

- **Causa:** Conectar gravador externo configurado para um part number genérico sem leitura e validação do identificador JEDEC (`0x9F`); ou assumir parâmetros incorretos de tamanho de página ou comandos de Status Register.
- **Consequência:** Erro de temporização na escrita, corrupção dos registradores de proteção de status (SR1/SR2/SR3, bits BP/QE), deixando o chip bloqueado contra gravação ou em modo Quad-SPI inconsistente.
- **Severidade:** `ALTA`
- **Evidência Existente:** `HARDWARE_IDENTIFICATION_CHECKLIST.md`. O comando SmartLink READID reporta `85 14 85 14` (código de fabricante Puya, 2 MiB), mas o part number exato (ex.: P25Q16SH vs P25Q16SL) é desconhecido.
- **Probabilidade:** Alta se for tentada gravação sem a aprovação do checklist físico de identificação.
- **Mecanismos de Detecção:** Leitura do JEDEC ID padrão de 3 bytes via comando `0x9F` repetida 3 vezes antes de qualquer comando de gravação.
- **Mitigações Existentes:** Regra mandatória de proibição de escrita até a identificação visual macro do encapsulamento e obtenção do datasheet oficial.
- **Mitigações Ainda Necessárias:** Executar Etapas A e B do checklist físico com registro fotográfico e conferência de datasheet.
- **Dependência de Testes Físicos:** Sim, absoluta.
- **Risco Residual:** `ALTO` se desrespeitado o checklist; `BAIXO` se aprovado.

---

### Cenário 13: Risco Elétrico em Procedimentos Físicos Futuros

- **Causa:** Aplicação de nível lógico ou tensão de alimentação incorreta (ex.: alimentar com 3.3V ou 5V uma memória flash projetada para 1.8V); ou curto-circuito mecânico provocado pelo encaixe inadequado de garra jacaré / clipe SOIC-8 em componentes vizinhos.
- **Consequência:** Destruição física irreversível da memória flash NOR por sobretensão (queima da camada de óxido de porta) ou queima do SoC através de injeção de corrente parasita nas linhas de I/O (diodos de clamping internos).
- **Severidade:** `CATASTRÓFICA (DANO IRREVERSÍVEL)`
- **Evidência Existente:** Advertência técnica em `NOVA_RECOVERY.md §4` e `HARDWARE_IDENTIFICATION_CHECKLIST §B`: memórias da série Puya P25Q16 possuem variantes de 1.8V (P25Q16SL, 1.65–2.0V) e 3.3V (P25Q16SH, 2.3–3.6V). Programadores comuns de baixo custo (ex.: gravador CH341A modelo "preto" sem modificação de circuito) entregam 5V nas linhas de dados SPI mesmo quando o jumper está em 3.3V.
- **Probabilidade:** Crítica em operações amadoras; nula se respeitado o protocolo de interrupção e medição de bancada.
- **Mecanismos de Detecção:** Medição prévia de $V_{CC}$ com multímetro de precisão na placa ligada (Item A9 do checklist) e medição dos sinais do programador em vazio com osciloscópio/voltímetro (Item B2).
- **Mitigações Existentes:** Proibição explícita do uso de programadores sem verificação de nível lógico; exigência de adaptador de nível para 1.8V se aplicável.
- **Mitigações Ainda Necessárias:** Execução de todas as medições elétricas em bancada com bateria desconectada antes de qualquer acoplamento de ferramenta física.
- **Dependência de Testes Físicos:** Sim, fundamental e inegociável.
- **Risco Residual:** `MÉDIO` (mitigável exclusivamente por disciplina rigorosa de laboratório).

---

## 5. Tabela Comparativa Resumida dos 13 Cenários

| # | Cenário de Risco | Severidade | Probabilidade Base | Mitigação Existente | Risco Residual | Depende de Teste Físico? |
|---|---|---|---|---|---|---|
| 1 | Interrupção de Energia no Update | **CRÍTICA** | Média/Alta (469 setores apagados) | Nenhuma no stock; A-01 (tardia) | **CRÍTICO** | Sim |
| 2 | Erro de Gravação na Flash SPI | **ALTA** | Baixa/Desconhecida | Readback check no stock | **MÉDIO** | Sim |
| 3 | Corrupção de Dados no microSD | **ALTA** | Média (mídia Warning) | `validate_image.py` no host | **BAIXO** | Não |
| 4 | Incompatibilidade Estrutural FW | **ALTA** | Nula (aprovada no build) | Linker script + `validate_image` | **QUASE NULO** | Não |
| 5 | FIRM Válida com Código Incompleto | **ALTA** | Mitigada por A-01 | Gate Thumb-2 de 124 B (fallback) | **BAIXO** | Sim (teste visual) |
| 6 | Falha de Inicialização (Boot Failure) | **CRÍTICA** | Baixa (completo) / Alta (corte) | Bootloader original preservado | **ALTO** (no SD) | Sim |
| 7 | Travamento Durante Boot (Deadlock) | **ALTA** | Desconhecida no hardware | Guarda `lvgl_busy` / sem fantasma | **ALTO** | Sim (osciloscópio) |
| 8 | Bootloop Contínuo | **ALTA** | Desconhecida no hardware | Handlers defensivos de falha | **MÉDIO** | Sim |
| 9 | Impossibilidade de Acessar Atualizador | **CRÍTICA** | Alta se FIRM corromper | Correção A-02 (`--bump-timestamp`)| **CRÍTICO** (no SD) | Sim |
| 10 | Perda de Parâmetros PSMP | **ALTA** | Nula no pacote atual | Guarda A-03 no `mkupdate.py` | **BAIXO** | Não |
| 11 | Restauração com Backup Incompatível | **MÉDIA** | Alta por erro humano | Pinagem de SHA-256 canônico | **BAIXO** | Não |
| 12 | Erro de Identificação do Chip | **ALTA** | Alta sem inspeção física | Checklist A1–A8 obrigatório | **ALTO** (se ignorado)| Sim |
| 13 | Risco Elétrico em Procedimento Físico| **CATASTRÓFICA**| Alta com programador genérico | Proibição de CH341A não modificado | **MÉDIO** (com bancada)| Sim |
