# Matriz dos 17 Achados da Auditoria Codex (Revisão Integrada AG2)

**Critérios de Estado:**
- `PASS`: Corrigido e demonstrado por teste automatizado host/adversarial reproduzível.
- `FAIL`: Defeito reproduzido e não corrigido.
- `INCONCLUSIVE`: Falta de evidência estática conclusiva.
- `BLOCKED`: Bloqueado por depender de hardware físico ou experimento em bancada física.
- `NOT_RUN`: Não executado.

---

| ID | Severidade | Descrição do Achado | Evidência Original | Implementação Corretiva AG2 | Teste Executado | Resultado Baseline | Resultado AG2 | Pendências Técnicas | Status Final |
|---|---|---|---|---|---|---|---|---|---|
| **A-01** | Crítico | Gate Thumb-2 corrompe argumento de entrada `r0 = msg` | `test_gate_abi.py` falha com `r0 = 0x00DA4001` (NOVA) e `0x00D01729` (Stock) | Gate Thumb-2 de 124 bytes com `push {r0, r1}` no prólogo e restauração antes de `bx r3` | `test_gate_abi.py` e `test_gate_and_update.py` | FAIL | **PASS** | Nenhuma no host; validado em binário real | **PASS** |
| **A-02** | Crítico | `--bump-timestamp` altera `0xE004` sem recalcular CRC16 da partição FIRM | `test_bump_timestamp_crc.py` falha (CRC mismatch `0xAF50 != 0xCFE9`) | `mkupdate.py` localiza entrada FIRM e recalcula CRC16 de 16 bits na tabela | `test_bump_timestamp_crc.py` e `validate_image.py` | FAIL | **PASS** | Nenhuma no host; 100% verificado | **PASS** |
| **A-03** | Alto | Linker script `nova_fw.ld` com risco de sobreposição de partições flash | Seção `.text` sem limite superior explícito antes de PSMP | Linker script alinha imagem em `0x00DA4000` com limite estrito antes de PSMP (`0x00DFC000`) | `validate_image.py` (check 12 e 38) e `inspect` do ELF | PASS | **PASS** | Nenhuma; margem de 111 KiB livres | **PASS** |
| **A-04** | Médio | Volume de atenuação A2DP sem clamp adequado | Riscos de overflow em escala de atenuação | Clamp defensivo de volume em `fw/port.c` (0..100) e escala percentual | `test_player.c` e `test_keypad_nav.c` | PASS | **PASS** | Depende de teste acústico em hardware real | **PASS (Host)** |
| **A-05** | Médio | Duração e progresso de áudio com representação imprecisa | Leitura de `info+24` confundida com progresso em segundos | Leitura de `info+12` (segundos reais) multiplicada por 1000 ms; fallback em stop | `test_stream.c` e `test_player.c` | PASS | **PASS** | Unidade física de `info+52` requer bancada | **PASS (Host)** |
| **A-06** | Alto | Retorno ao firmware stock sem desarmar estado na página 10 | Reabertura indevida do NOVA ao transicionar de página | Lógica de park/unpark em `st.parked`: desativa quando `STOCK_PAGE_ID != 10` | `test_gate_and_update.py` e simulação host | PASS | **PASS** | Observação de ciclo de vida no display físico | **PASS (Host)** |
| **A-07** | Alto | Manipulação de arquivo FatFs (`fil`) sem zerar ponteiro | Ponteiro pendente após fechamento causando use-after-free | Inicialização e invalidação estrita de `fil` e `fil_pos = 0xFFFFFFFF` | `test_stream.c` e `test_dbroot.c` | PASS | **PASS** | Nenhuma no host | **PASS** |
| **A-08** | Crítico | Concorrência entre PreTask (11) e ViewTask (3); core-id falso `0x40000024` | `probe_coreid_evidence.py` prova ausência de `0x40000024` no dump | Remoção de `0x40000024`; preservação de `render_inflight` e `timer_iterator_inflight`; trava `lvgl_busy` | `probe_coreid_evidence.py` e auditoria de código | INCONCLUSIVO | **BLOCKED / INCONCLUSIVO** | Requer análise de preempção física em osciloscópio/JTAG | **BLOCKED** |
| **M-01** | Baixo | Snapshot inconsistente de BDADDR de dispositivos Bluetooth | Leituras concorrentes do struct do Bluetooth manager | Cópia atômica local com snapshot de 6 bytes de BDADDR e campos | `test_avrcp.c` e `validate_image.py` | PASS | **PASS** | Teste de rádio físico | **PASS (Host)** |
| **M-02** | Baixo | Lista de dispositivos pareados esparsa corrompe índice de seleção | Dispositivos apagados deixam buracos na lista | Compactação defensiva de lista em `bt_snap_cnt` pulando entradas vazias | `test_avrcp.c` | PASS | **PASS** | Teste de rádio físico | **PASS (Host)** |
| **M-03** | Baixo | Validação incorreta do estado de conexão Bluetooth (`state >= 4`) | Estado conectado no SmartLink é 3, não >= 4 | Verificação estrita `paired[i].state == NOVA_BT_CONNECTED` (3) | `scr_bt.c` e `test_avrcp.c` | PASS | **PASS** | Teste com fone real | **PASS (Host)** |
| **M-04** | Baixo | Chamada de seek no áudio passa argumento incorreto ao stock | Falta do parâmetro de modo `arg2 = 1` | `au_seek` passa comando padronizado `media(MC_SEEK, ms / 1000u)` | `test_player.c` | PASS | **PASS** | Verificação de buffer decoder físico | **PASS (Host)** |
| **M-05** | Baixo | Parser do LIKE DBROOT com grupo e delimitação incorretos | Registros LIKE de 510 bytes lidos sem delimitação de NUL | Buffer de 510 B, busca de grupo 0 e `memchr` seguro | `test_dbroot.c` (oráculo 8/8) | PASS | **PASS** | Persistência física em NV | **PASS (Host)** |
| **M-06** | Alto | Ausência de mitigação contra gravação de payload corrompido | Se o gate falhar, o chip executa código inválido | Mitigado por A-01 (gate de 124 bytes com validação CRC16 antes de saltar) | `test_gate_abi.py` e `test_gate_and_update.py` | FAIL | **PASS** | Condicionado à integridade física do gate | **PASS (Offline)** |
| **B-01** | Baixo | Ferramenta `mkupdate.py` não reporta faixa de apagamento do bootloader | Falta de visibilidade dos blocos que o bootloader apagará | Impressão explícita de `erases 00d000..1e2000 (469 x 4096 B)` | Execução direta de `mkupdate.py` | PASS | **PASS** | Nenhuma | **PASS** |
| **B-02** | Baixo | Documentação divergente sobre limites de RAM e Flash | Documentos citavam 84 KB de RAM e endereços obsoletos | Unificação formal em `FIRMWARE_MAP.md` e `nova_fw.ld` | Auditoria de documentação e `validate_image.py` | PASS | **PASS** | Nenhuma | **PASS** |
| **C-01** | Crítico | Atualizador não atômico e ausência de caminho de recuperação física | Queda de energia durante escrita do bootloader inutiliza o chip | Proteção lógica pelo gate A-01 e verificação CRC; ferramenta de diagnóstico offline | Análise de protocolo SCSI e `sl_recovery_diag.py` | BLOCKED | **BLOCKED** | Gravação física de bootloader/SPI requer hardware externo | **BLOCKED** |

---

## Síntese dos 17 Achados:
- **PASS (Aprovados Offline / Host):** 15 achados (`A-01`, `A-02`, `A-03`, `A-04`, `A-05`, `A-06`, `A-07`, `M-01`, `M-02`, `M-03`, `M-04`, `M-05`, `M-06`, `B-01`, `B-02`).
- **BLOCKED (Bloqueados para Instalação Física):** 2 achados (`A-08`, `C-01`).
- **FAIL:** 0 achados.
- **Veredito Global:** A candidata integrada AG2 é a mais avançada e tecnicamente verificada até hoje, mas **permaneceu estritamente BLOQUEADA para instalação no aparelho físico** devido a A-08 e C-01.
