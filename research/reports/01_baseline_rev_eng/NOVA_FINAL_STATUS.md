# NOVA OS — Estado final consolidado (SL6801 / YP3)

Categorias: **IMPL** (código integrado e compila) · **ESTÁTICO** (endereços/estruturas comprovados no dump, sem execução no aparelho) · **FÍSICO** (observado no MP3 real) · **BLOQUEADO** (evidência insuficiente/risco).
Nenhuma funcionalidade está **FÍSICO** — nada foi gravado nem executado no aparelho.

## Funcionalidades
| Função | Estado | Evidência / observação |
|---|---|---|
| Biblioteca DBROOT (streaming, sem carregar 1,7 MB) | IMPL + testes host | `nova_lib_build_stream`, cache 8 registros; test_stream 3293 checks |
| Busca (música/artista, acento/maiúscula) | IMPL + testes | test_search |
| Shuffle com histórico reversível | IMPL + testes | test_shuffle 70898 checks |
| Repeat off/all/one | IMPL + testes | test_player |
| Temas Obsidian/Aurora/Signal, fontes Latin-1 | IMPL | render no simulador |
| Player nativo: tocar faixa por índice, play/pause/resume, próxima/anterior, seek | IMPL / runtime FÍSICO pendente | MediaTask tarefa 8; `sl_media_cmd` 0xCFEBC8, cmds play0/stop1/pause2/resume3/seek10 |
| Progresso e duração reais (segundos) | IMPL / unidade ESTÁTICO | duração info+12; tempo corrente 0x81CF4C+24 (escritor 0xD41C00, segundos). Sem tempo fictício na build do aparelho |
| Troca automática de faixa respeitando a fila NOVA | IMPL | detecta índice do player stock (0x81BC84+32) mudar → NOVA toca sua próxima |
| Decodificadores nativos mp3/wav/aac/m4a/wma/flac/ape/ogg | preservados (ESTÁTICO) | `crab` 0xD3DF34 |
| Volume real (nível por saída, NV) | IMPL / efeito FÍSICO pendente | 0x81BC30 (+44 cabo/+48 BT/+56 fone); cmd 11 via callback 0xCFE944; NV 0xCFE79C (debounce 2 s) |
| Tela Bluetooth: on/off, inquiry, pareados/encontrados, conectar/desconectar/esquecer | IMPL / rádio FÍSICO pendente | API 0xD923BC/E4/0xD92408/28/48, 0xD9247C/0xD924B0; gerenciador 0x81BC0C |
| Estado "conectado" real | IMPL (ESTÁTICO) | entry+0==3, gravado por "a2dp src open" 0xCF9176 |
| Favoritos (coração em Tocando, toggle+persistência por caminho) | IMPL / persistência FÍSICO pendente | `like_refresh` 0xCFF0A8, `like_toggle` 0xCFF354 → db_like.db; flag player+20 |
| Equalizador (7 presets: Normal/Pop/Rock/Jazz/Clássico/Dance/Country) | IMPL / efeito FÍSICO pendente | MediaTask cmd 8 "eqmode"; nomes de 0xC4AB10, HW EQ 0xCFBC38 |
| Atualização contínua da UI sem botões | IMPL | `pump` em `lv_timer` stock (20 ms), 0xD59020 |
| Saída segura para a UI stock | IMPL | ESC na Home → libera heap, invalida tela, retoma timers; reentrada reinicia LVGL |
| Indicadores: bateria, play/pause, relógio (sim), BT (via ajustes) | IMPL parcial | barra de status; BT em Ajustes |

## Bloqueados (com motivo)
| Função | Motivo |
|---|---|
| **AVRCP SetAbsoluteVolume / volume interno do fone** | Firmware só tem AVRCP **Target** (`spark_bt_avrcp_tg_entry`, `_avrcp_create`); não há Controller nem sender AV/C nem PDU 0x50/evento 0x0D. Implementar um CT novo no caminho crítico do BT, sem poder testar, é proibido pelos requisitos. A escala NOVA atenua o fluxo A2DP (efeito real), mas **não** controla o ganho interno do fone — isso NÃO é sincronização de volume remoto. |
| **Relógio / data-hora** | Nenhuma API de RTC (ler/ajustar) encontrada; provável ausência de RTC persistente. Não inventar. Barra de status mostra "--:--" no aparelho. |
| **Brilho (nível)** | Só há backlight on/off e "Set Backlight Time" (timeout); nenhum setter de nível de brilho comprovado (possível limitação de HW do GC9106). |
| **Tela/filtro "Favoritos"** | O LIKE stock opera só na faixa corrente; enumerar db_like.db exige formato não validado. Coração em Tocando funciona; lista de favoritos adiada. |
| **Eliminar o scanning do boot** | Gatilho é no boot/mount quando um índice DBROOT se marca dirty (flags 0xD3EDFC; guardadas no próprio arquivo via FatFs; funções 0xD6CFF0–0xD6E394). NOVA entra pela página Gravador, depois do boot — otimizar só a UI não remove o scanning. Patch de inicialização seguro ainda não comprovado. Não alterado para não arriscar o DBROOT. |

## Testes aprovados (somente host/simulador — NÃO são teste físico)
- Unitários host: dbroot 9855, lib 6571, shuffle 70898, search 61, player 77, stream 3293 — **0 falhas**.
- Smoke do simulador: navegação completa, sem crash; heap LVGL pico ~16 KB.
- Estabilidade: churn de telas + BT on/off + EQ + ajustes — sem crash, heap estável (frag ~1 %).
- Firmware (estático): ARM compila e linka; validate_image **35/35 PASS** (só área NOVA + stub 0xD0F0E6 + timestamp/CRC FIRM diferem; bootloader e PSMP intactos; CRCs FIRM/TONE e loadCrc válidos; alvos stock começam com `push`; `.bss` 0x86B078–0x86E858 dentro de 0x86B000–0x870000; sem heap newlib; update.up consistente).

## RAM (revalidado)
- `.data/.bss` NOVA: ~13,9 KB em 0x86B000–0x870000 (janela livre entre a stack stock 0x86AE98 e a região reservada 0x870000).
- Pool LVGL: 20 472 B reaproveitando os buffers de desenho stock (0x81E880), com timers stock de display/indev pausados enquanto o NOVA roda.
- Índices da biblioteca: heap do sistema (ROM alloc 0x9D50), com checagem de espaço livre e fallback para biblioteca vazia.

## Recuperação (NÃO garantida)
- `update_restore_stock.up` reverte todos os bytes alterados (NOVA, stub, timestamp/CRC FIRM) **apenas se o aparelho ainda inicializar até o menu de atualização por SD**. O gancho fica na página Gravador (fora do caminho de boot) para preservar esse acesso.
- Modo bootloader USB "update from pc" (0x820448) existe, mas o protocolo de gravação, a tecla de entrada e a gravação de ponta a ponta **não foram comprovados**. A ferramenta USB atual (`tools/sl_flash_read.py`) só lê.
- Recuperação externa da SPI NOR (Puya 2 MiB) não foi verificada no aparelho.
- **BLOQUEIO PARA INSTALAÇÃO SEM RISCO DE BRICK:** não há método de recuperação independente comprovado caso o aparelho deixe de inicializar.

## Próxima ação que exige intervenção física
1. Comprovar uma via de recuperação independente (modo USB do bootloader testado, ou programador SPI externo no chip Puya) **antes** de qualquer gravação.
2. Só então, primeiro teste de bancada pela página Gravador, observando: render 128×160 e ordem de cores; teclas; play real por índice e troca automática; progresso/duração reais; volume; BT (ligar/parear/conectar); favoritos; EQ.

## Arquivos (originais preservados)
- Candidata: `build/fw/nova_fw.elf`, `build/fw/flash_nova_candidate.bin`, `build/fw/update.up`, `build/fw/update_restore_stock.up`.
- Versão anterior preservada: `build/fw/flash_nova_candidate.prev.bin`, `build/fw/update.prev.up`.
- Dumps intactos: `evidence/flash_dump/flash_run1.bin`, `flash_run2.bin` (SHA-256 idênticos).

## VEREDITO
**NÃO PRONTO PARA INSTALAÇÃO.** A imagem passa em toda a validação estática e nos testes de host, mas (1) nenhum comportamento foi observado no aparelho e (2) não há recuperação independente comprovada — risco de brick não resolvido. Pronta para **avaliação de teste físico** somente após comprovar uma via de recuperação.

---
## Atualização 2026-10-23 (novos módulos)
Novas funcionalidades **IMPLEMENTADAS** nesta passada:
| Função | Estado | Evidência |
|---|---|---|
| Favoritos: coração em Tocando + **tela Favoritos** + item na Home | IMPL / persistência e resolução FÍSICO pendente | db_like.db = registros DBROOT 542 B (caminho em +0, slots usados primeiro); backend lê e resolve por caminho contra db_audio.db; toggle via LIKE stock 0xCFF354/0xCFF0A8 |
| Equalizador: seletor 7 presets em Ajustes | IMPL / efeito FÍSICO pendente | nomes reais (0xC4AB10), MediaTask cmd 8 |
| **Relógio de software** + tela de ajuste (sem RTC) | IMPL / não persistente | contador por tick; ajuste HH:MM; default 12:00 |
| **AVRCP Controller — frames SetAbsoluteVolume (0x50) + VolumeChanged (0x0D)** | frames IMPL + testados no host (31 checks) | `src/core/nova_avrcp.c`; AVCTP/PID 0x110E/AV-C vendor 0x001958; mapeamento 0–100↔0–127; parse de notificação |

### AVRCP volume absoluto — estado preciso
- **Feito:** a lógica do Controller (montar o comando SetAbsoluteVolume, registrar/parsear VOLUME_CHANGED, mapear a escala) está implementada e validada por teste unitário no host. Transporte comprovado existente: contexto AVRCP (`_avrcp_get` 0xD8CAC0) com callback de envio em `ctx[16]` sobre o canal AV/C.
- **BLOQUEADO (transmit):** o envio real reutiliza esse callback, mas ele recebe um **objeto-mensagem interno da stack** (buffer de 181 B alocado por 0xD911F0), cujo formato não está comprovado; injetar um frame às cegas nesse callback, num canal BT vivo e sem poder validar com um fone real, é exatamente a "implementação experimental de protocolo no caminho crítico" vedada pelos requisitos. Mantida a atenuação A2DP (efeito real, não é volume interno do fone). Próximo passo (exige HW): reverter o formato do objeto-mensagem e validar o frame aceito por um fone (ex.: <user's earbuds>) via sniffer/HCI log.

### Ainda BLOQUEADO (impedimento específico)
- **Brilho (nível):** só há backlight on/off e timeout; nenhuma API de nível/PWM comprovada no dump → provável ausência de controle de intensidade no HW (GC9106). Não implementado para não inventar registradores.
- **Relógio persistente:** sem RTC comprovado; o relógio de software não sobrevive a desligar (sem NV seguro).
- **Scanning do boot:** gatilho no boot/mount (antes da página Gravador); patch de inicialização seguro e reversível não comprovado. Não alterado.
- **Favoritos — latência/resolução:** a resolução caminho→id lê db_audio.db por faixa (limite 64 favoritos); custo e correção só verificáveis no aparelho.
- **Recuperação USB/SPI:** protocolo de gravação do modo "update from pc" não comprovado; ferramenta atual só lê. Sem método de recuperação independente comprovado → **BLOQUEIO PARA INSTALAÇÃO**.

### Testes (host/sim — não físico)
host 90.786 checks (dbroot/lib/shuffle/search/player/stream/**avrcp 31**), 0 falhas; smoke + estabilidade sem crash; validate_image **35/35 PASS**; RAM .bss 0x86B078–0x86EA30 (~15,6 KB) dentro de 0x86B000–0x870000.

### Veredito (inalterado)
**NÃO PRONTO PARA INSTALAÇÃO** — sem comportamento observado no aparelho e sem recuperação independente comprovada (risco de brick). Pronto para avaliação de teste físico só após comprovar recuperação.
