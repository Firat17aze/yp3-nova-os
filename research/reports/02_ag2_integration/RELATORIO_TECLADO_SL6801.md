# Auditoria, Reconstrução e Camada de Tradução de Teclado do NOVA OS (Smartlink SL6801 — YP3 2.0.43)

**Status de Verificação Física**: `NOT VERIFIED` em hardware real (nenhum acesso USB/SCSI ou gravação no MP3 foi executado). Todas as evidências de firmware foram extraídas estaticamente do dump `evidence/flash_dump/flash_run1.bin` e validadas em host com `tests/test_keypad_nav.c` (137 checks, 0 falhas) e `tools/validate_image.py` (38/38 PASS).

---

## 1. Isolamento de Workspace, Preservação de Versões e Conflitos

Para garantir isolamento total em relação ao projeto principal (`<workspace>/YP3-NOVA`) e à sessão paralela que trabalha nas 17 correções do Codex (`<workspace>/YP3-NOVA-ANTIGRAVITY`), todo o trabalho desta missão foi isolado em:

- **Workspace exclusivo do teclado**: `<workspace>/YP3-NOVA-KEYPAD`
- **Manifesto de hashes e conflitos**: `<workspace>/YP3-NOVA-KEYPAD\CONFLICT_AND_HASH_MANIFEST.json`
- **Versões preservadas sem merge destrutivo**: `<workspace>/YP3-NOVA-KEYPAD\preserved_versions\`
  - `snapshot_baseline/`: estado base original do repositório antes de ambas as sessões.
  - `other_session_pre_keypad/`: versões dos 3 arquivos modificados pela outra sessão que também foram tocados pela implementação de teclado (`fw/port.c`, `src/ui/nova_bt.h`, `src/ui/scr_bt.c`).
  - `other_session_1854_concurrent/`: cópia preservada do `fw/port.c` no instante da detecção de concorrência.
  - `keypad_session_1857/`: cópia integral dos 12 arquivos desta sessão no momento do isolamento.

### Arquivos com sobreposição entre as duas sessões
| Arquivo | Hash Baseline (`snapshot_baseline`) | Hash Outra Sessão (`other_session_pre_keypad`) | Hash Final Isolado (`YP3-NOVA-KEYPAD`) | Natureza da Sobreposição |
|---|---|---|---|---|
| `fw/port.c` | `c87d4fa2754cf6e8a400fa1f787d76cf2e4dc088dbafdc763cfac166ff1db640` | `4e97dd1bc946c5d0d3c63c758a8b66c49bb5ad70e05cfe708daee57b2220b1e5` | `bf13550c4e34adb814937bcce2f9029be7f6f81d9caeb314e1e6bfe67c60e609` | A outra sessão corrigiu `A-04..A-08`/`M-01..M-05`; esta sessão substituiu `keypad_read()` (linhas 77–85) para inicializar `d->key=0; d->state=RELEASED;` e chamar `nova_key_translate_stock()`, preservando integralmente as correções `A-04..A-08`. |
| `src/ui/nova_bt.h` | `1a272ff2186ac47329d5789167056a7141f2a15f0edeb472dfaa4cf7585dc6e5` | `e5b6ff843698cc2c71aa4cba33b9fc147049572e53436a3c3c385c92e33f6f4a` | `e5b6ff843698cc2c71aa4cba33b9fc147049572e53436a3c3c385c92e33f6f4a` | Mantida integralmente a versão da outra sessão (`NOVA_BT_CONNECTED = 3` + `bt_snap_addr`). |
| `src/ui/scr_bt.c` | `5105a155052f59fa78ca827756903f444834168aa9bfae2317a4d6bc3a4c3e8e` | `cb8cc0587666b8afeb51ab6f79fd0c7fd822ddb5481e738ddb931cea21a31fd0` | `8db8bf0dc49ce516c4981ad478e284c96070bdbfdd07ecac7b5dc873369ba73a` | Preservada a verificação `paired[i].state == NOVA_BT_CONNECTED` (`M-03`) e adaptado o atalho de "Esquecer dispositivo" de `LV_KEY_RIGHT` (que colidia com navegação para baixo no hardware de 4 botões) para pressão longa (`LV_KEY_HOME` / `NOVA_KEY_HOLD_RIGHT` / `LV_KEY_DEL`). |

---

## 2. Reconstrução Completa da Camada de Entrada do Firmware Original (`flash_run1.bin`)

### 2.1. Drivers Físicos Registrados em `0xCFC378`
A inicialização de periféricos de entrada em `0xCFC378` registra três subsistemas:

1. **GPIO `/dev/key_io` (`0x819BCC`, flash `0x463FC`)**:
   - Lê 2 pinos GPIO ativos em nível baixo via `0xD68214`.
   - Tabela em `0x81A0BC`:
     - Pino 0 -> `raw 0x42` (`left`, `mode = 0`)
     - Pino 1 -> `raw 0x43` (`right`, `mode = 0`)
2. **ADC `/dev/kadc_ch1` (`0x819B0C`, flash `0x4633C`)**:
   - Lê o canal ADC 1 (12 bits, repouso `>= 0xF50 = 3920`) e varre 15 faixas na tabela `0x81A044` (8 bytes por entrada: `{uint16_t threshold, uint16_t raw_code, uint32_t mode}`):
     - Índices `0..6` (`adc < 80, 272, 464, 672, 864, 1152, 1472`) -> `raw 0x45` (`back`, `mode = 0`)
     - Índices `7..12` (`adc < 1824, 2112, 2400, 2672, 2944, 3216`) -> `raw 0x25` (botão de ação/modo, `mode = 0`)
     - Índice `13` (`adc < 3552`) -> `raw 0x00` (zona morta)
     - Índice `14` (`adc < 3920`) -> `raw 0x38` (`mode = 1`, habilita duplo clique)
3. **PMU `/dev/key_onoff` (`0xD6432C`)**:
   - Entrega `raw 0x37` (`onoff`) e `raw 0x47` (`power`).

> **Evidência negativa importante**: Os códigos `raw 0x21` (`LV_KEY_ENTER`), `raw 0x22` (`LV_KEY_UP`), `raw 0x20` (`LV_KEY_DOWN`) e `raw 0x34` (`0x92`) **não existem** nas tabelas físicas de `/dev/kadc_ch1`, `/dev/key_io` nem `/dev/key_onoff` deste modelo. Eles permanecem em `0xD21110` apenas como código herdado do SDK Smartlink.

### 2.2. Máquina de Estados de 20 ms (`0x8125C4`, flash `0x3EDFC`)
Executada por timer a cada **20 ms** (`0x14` ms), recebe `(raw_code, mode)` e emite pacotes de 3 bytes `{type=2, action, raw_code}` para a fila de eventos:

| `action` | Condição Exata no Disassembly (`0x8125C4..0x81271A`) | Semântica |
|---|---|---|
| `0x10` | `hold_ticks == 2` (**40 ms**) | `KEY_DOWN` (início de pressão confirmado após debounce) |
| `0x30` | Soltura após `2 <= hold_ticks < 37` (**40 ms .. 720 ms**), sem janela de duplo clique pendente | `SHORT_CLICK` (soltura de pressão curta) |
| `0x20` | Segunda pressão em `raw` com `mode == 1` (`raw 0x38`) dentro de `15` ticks (**300 ms**) após soltura curta | `DOUBLE_CLICK` (exclusivo de `raw 0x38`) |
| `0x40` | `hold_ticks == 37` (**740 ms**) | `LONG_PRESS_START` (início de pressão longa) |
| `0x60` | `hold_ticks == 50` (**1000 ms**) e depois a cada `13` ticks (**+260 ms**), somente quando `mode != 1` | `LONG_PRESS_REPEAT` (repetição de pressão longa) |
| `0x50` | Soltura após `hold_ticks >= 37` (**>= 740 ms**) | `LONG_PRESS_RELEASE` (soltura após pressão longa) |

### 2.3. Filtro Central `watch_key_work_process` (`0xCFC7A8`) e Mailbox `0xD21374`
Em `watch_key_work_process` (`0xCFC7A8`), quando o aparelho está ativo (`*(uint8_t *)0x81BC30 == 1`):
1. **`raw 0x37` (`onoff`) e `raw 0x47` (`power`)**: Interceptados antes de `0xCFCD84` para controle de backlight, bloqueio de tela e desligamento (em `hold_ticks` longos). **Nunca chegam a `0xD21374` (`sl_key_read`)**.
2. **`raw 0x38` (`mode = 1`)**: Interceptado em `0xCFCDD0..0xCFCE1C`, chamando `0xCFE604` (bloqueio/desbloqueio de teclado, `"keylock status:%d"`). Quando o keylock está ativo (`*(uint8_t *)(0x81BC30 + 2) == 1`), `watch_key_work_process` bloqueia as demais teclas e redesenha o ícone de cadeado. **`raw 0x38` nunca chega a `0xD21374`**.
3. **`raw 0x45` (`back`)**:
   - No estado de trabalho `1`, o trecho `0xCFCE84` intercepta `action == 0x40`, `0x60` e `0x50` (pressão longa em `0x45`) e retorna sem chamar `0xD21374`.
   - Portanto, **apenas `action == 0x10` (press) e `action == 0x30` (short release) de `raw 0x45` chegam a `0xD21374`**. Pressão longa em `raw 0x45` **não é distinguível nem entregue à UI** no estado `1`.
4. **`raw 0x42` (`left`), `raw 0x43` (`right`) e `raw 0x25` (`action/mode`)**:
   - Todos os eventos (`0x10`, `0x30`, `0x40`, `0x60`, `0x50`) são encaminhados para `0xD21374(raw_code, action)`.
5. **Mailbox `0xD21374`**:
   - Grava `*(uint8_t *)0x823D7A = raw_code`, `*(uint8_t *)0x823D7B = action`, `*(uint8_t *)0x823D7C = 1`.

### 2.4. `sl_key_read` (`0xD21110`) — Códigos Entregues ao LVGL
`sl_key_read(drv, data)` verifica `*(uint8_t *)0x823D7C == 1`.
- **Detalhe crítico do driver original**: Quando `*(uint8_t *)0x823D7C == 0`, `sl_key_read` retorna imediatamente **sem escrever** em `data->key` ou `data->state`! Quando `0x823D7C == 1`, zera `0x823D7C = 0` e escreve o evento por **1 único tick**:
  - `action == 0x10` (40 ms press) -> grava `data->state = 0` (`LV_INDEV_STATE_RELEASED`).
  - `action == 0x30` (short release < 740 ms) -> `data->state = 1` (`PRESSED`) com:
    - `raw 0x42` -> `0x14` (`LV_KEY_LEFT`)
    - `raw 0x43` -> `0x13` (`LV_KEY_RIGHT`)
    - `raw 0x25` -> `0xA0`
    - `raw 0x45` -> `0x81`
  - `action == 0x40` (740 ms long start) -> `data->state = 1` (`PRESSED`) com:
    - `raw 0x42` -> `0x85`
    - `raw 0x43` -> `0x88`
    - `raw 0x25` -> `0xA1`
  - `action == 0x60` (1000 ms + 260 ms repeat) -> `data->state = 1` (`PRESSED`) com:
    - `raw 0x42` -> `0x87`
    - `raw 0x43` -> `0x8A`
    - `raw 0x25` -> `0xA3`
  - `action == 0x50` (long release >= 740 ms) -> **também grava `data->state = 1` (`PRESSED`)** com:
    - `raw 0x42` -> `0x86`
    - `raw 0x43` -> `0x89`
    - `raw 0x25` -> `0xA2`

---

## 3. Como os Eventos Chegam ao Hook da Página Gravador vs. Loop LVGL do NOVA

1. **Hook `nova_page_process(msg)` (`0xD0F0E6` -> `nova_entry_gate` `0xDA0570` -> `0xDA4000`)**:
   - Substitui `bl page10_process` no dispatcher `0xD0EF08`, que lê a página ativa em `sl_page_state[10]` (`0x00823D0F`, base `0x00823D05`).
   - É invocado na entrada da página 10 (Gravador). Na primeira execução válida em `CTX_VIEW` fora de renderização (`!render_inflight && !timer_iterator_inflight`), pausa os timers LVGL do stock (`stock_gui_pause(1)`), inicializa a instância LVGL do NOVA (`start()`) e cria o timer `st.pump` de 20 ms via `sl_lv_timer_create(pump, 20, NULL)` (`0xD59020`).
2. **Loop de Entrada de Teclas (`pump` -> `lv_timer_handler` -> `keypad_read` -> `sl_key_read`)**:
   - Enquanto `st.active == 1`, os eventos de tecla **não** passam por `nova_page_process(msg)`; `watch_key_work_process` escreve diretamente no mailbox `0x823D7A..0x823D7C` e o timer `pump()` do NOVA (executado a cada 20 ms pela `ViewTask`) chama `lv_timer_handler()` -> `keypad_read()` -> `sl_key_read()`.
   - Como `sl_key_read` não toca `d->state` nem `d->key` quando `0x823D7C == 0`, `keypad_read()` em `fw/port.c` inicializa explicitamente `d->key = 0; d->state = LV_INDEV_STATE_RELEASED;` antes de invocar `sl_key_read(drv, d)` e em seguida traduz via `nova_key_translate_stock(d->key, &d->state)`.

---

## 4. Camada de Tradução e Navegação Funcional com 4 Botões Reais

### 4.1. Tradução `nova_key_translate_stock(stock_key, &state)` (`src/ui/nova_ui.c`)
| Botão Físico | Evento Stock (`sl_key_read`) | Código Traduzido NOVA | Ação Lógica (`nova_action_t`) | Comportamento |
|---|---|---|---|---|
| `raw 0x42` (GPIO Left) | `0x14` (`action 0x30`, curto) | `LV_KEY_LEFT` (`20`) | `NOVA_ACT_NAV_PREV` | Item anterior / esquerda / faixa anterior |
| `raw 0x42` (GPIO Left) | `0x85` (`0x40` hold 740 ms), `0x87` (`0x60` repeat 260 ms) | `NOVA_KEY_HOLD_LEFT` (`0x15`) | `NOVA_ACT_PAGE_PREV` | Salto de página `-5` em listas / Volume `-5%` em Now Playing / `-6` letras na Busca |
| `raw 0x42` (GPIO Left) | `0x86` (`0x50` long release) | `0` + `RELEASED` | `NOVA_ACT_NONE` | Suprimido (evita disparo duplo ao soltar tecla após hold) |
| `raw 0x43` (GPIO Right) | `0x13` (`action 0x30`, curto) | `LV_KEY_RIGHT` (`19`) | `NOVA_ACT_NAV_NEXT` | Próximo item / direita / próxima faixa |
| `raw 0x43` (GPIO Right) | `0x88` (`0x40` hold 740 ms), `0x8A` (`0x60` repeat 260 ms) | `NOVA_KEY_HOLD_RIGHT` (`0x16`) | `NOVA_ACT_PAGE_NEXT` | Salto de página `+5` em listas / Volume `+5%` em Now Playing / `+6` letras na Busca / `+5` min no Relógio |
| `raw 0x43` (GPIO Right) | `0x89` (`0x50` long release) | `0` + `RELEASED` | `NOVA_ACT_NONE` | Suprimido (evita disparo duplo ao soltar tecla após hold) |
| `raw 0x25` (ADC Action) | `0xA0` (`action 0x30`, curto) | `LV_KEY_ENTER` (`10`) | `NOVA_ACT_CONFIRM` | Confirmar / abrir / reproduzir / pausar |
| `raw 0x25` (ADC Action) | `0xA1` (`0x40` hold 740 ms) | `LV_KEY_HOME` (`2`) | `NOVA_ACT_OPTIONS` | Menu de opções em Now Playing / alternar teclado↔resultados na Busca / esquecer BT / salvar Relógio / Play-Pause global |
| `raw 0x25` (ADC Action) | `0xA3` (`0x60` repeat), `0xA2` (`0x50` long release) | `0` + `RELEASED` | `NOVA_ACT_NONE` | Suprimido (impede que segurar `0x25` abra e feche o menu de opções repetidamente a cada 260 ms) |
| `raw 0x45` (ADC Back) | `0x81` (`action 0x30`, curto) | `LV_KEY_ESC` (`27`) | `NOVA_ACT_BACK` | Fechar overlay / voltar tela / sair para o firmware stock na Home |

### 4.2. Mapa de Operação nas 9 Telas do NOVA OS
1. **Home (`scr_home.c`)**: `0x42`/`0x43` curtos percorrem o grid 2×4 com wrap-around (`0..7`); `0x42`/`0x43` longos saltam verticalmente (`±2`, linha acima/abaixo); `0x25` curto abre o item selecionado; `0x25` longo alterna Play/Pause da música em reprodução; `0x45` curto sai com segurança para o firmware stock (`nova_exit`).
2. **Músicas (`scr_tracks.c`), Artistas/Álbuns (`scr_groups.c`) e Favoritos (`scr_favorites.c`)**: `0x42`/`0x43` curtos movem o cursor em `-1`/`+1` (`nova_vlist_key`); `0x42`/`0x43` longos/repetidos saltam `-5`/`+5` itens por evento; `0x25` curto abre o grupo ou inicia a reprodução; `0x25` longo alterna Play/Pause; `0x45` curto volta à tela anterior.
3. **Tocando Agora (`scr_now.c`)**:
   - Modo normal: `0x42`/`0x43` curtos trocam de faixa (anterior/próxima); `0x42`/`0x43` longos/repetidos ajustam o volume em `-5%`/`+5%` com overlay visual; `0x25` curto alterna Play/Pause; `0x25` longo (`0xA1`) abre o menu de opções da faixa; `0x45` curto volta à tela anterior.
   - Menu de opções aberto (`opt_open == 1`): `0x42`/`0x43` curtos percorrem as 4 opções (`Favoritar`, `Aleatório`, `Repetir`, `Volume -/+`); `0x25` curto (ou `0x25` longo) aciona a opção selecionada (e na opção `Volume -/+`, `0x25` curto soma `+5%` e `0x25` longo subtrai `-5%`); `0x45` curto fecha o menu de opções sem sair de `scr_now`.
4. **Buscar (`scr_search.c`)**:
   - Modo seletor de caracteres (`mode == 0`): `0x42`/`0x43` curtos percorrem `a..z0..9 <\r`; `0x42`/`0x43` longos saltam `±6` caracteres; `0x25` curto insere o caractere (ou apaga em `[<-]` / vai para resultados em `[OK]`); `0x25` longo (`0xA1`) alterna diretamente para a lista de resultados (`mode = 1`).
   - Modo lista de resultados (`mode == 1`): `0x42`/`0x43` curtos/longos navegam na lista de artistas e faixas encontradas; `0x25` curto abre o artista (`scr_tracks`) ou reproduz a faixa (`scr_now`); `0x25` longo (`0xA1`) retorna ao seletor de caracteres (`mode = 0`); `0x45` curto sai para a Home.
5. **Ajustes (`scr_settings.c`)**: `0x42`/`0x43` curtos movem entre as 9 linhas (`Tema`, `Idioma`, `Aleatório`, `Repetir`, `Equalizador`, `Bluetooth`, `Relógio`, `Sobre`, `Sair para original`); `0x25` curto avança a opção da linha atual ou abre a sub-tela; `0x25` longo recua a opção ciclicamente (`-1`); `0x45` curto volta à Home.
6. **Bluetooth (`scr_bt.c`)**: `0x42`/`0x43` curtos/longos navegam na lista (`Bluetooth Ligado/Desligado`, dispositivos pareados, `Buscar dispositivos`, dispositivos encontrados); `0x25` curto alterna energia, conecta/desconecta ou inicia/para busca; `0x25` longo (`0xA1`) ou `0x43` longo (`0x88`) sobre um dispositivo pareado executa **Esquecer (`forget`)**; `0x45` curto volta para Ajustes.
7. **Relógio (`scr_clock.c`)**: `0x42`/`0x43` curtos decrementam/incrementam `-1`/`+1` no campo selecionado (Hora ou Minuto); `0x42`/`0x43` longos saltam `-5`/`+5`; `0x25` curto alterna entre Hora (`sel = 0`) e Minuto (`sel = 1`); `0x25` longo (`0xA1`) **salva o horário e volta para Ajustes**; `0x45` curto também salva e volta.

---

## 5. Investigação das 7 Falhas Iniciais do Teste de Navegação (Defeitos Reais vs. Modelo de Teste)

Na primeira execução de `tests/test_keypad_nav.c`, ocorreram 7 falhas em 130 verificações. A investigação separou rigorosamente defeitos reais de código de erros na fixture sintética do teste:

1. **6 falhas eram um DEFEITO REAL na integração com o LVGL 8.0.2** (`scr_tracks` page jump `+5`, `scr_now` volume `+10`, `scr_now` volume `-5`, `scr_now` shuffle toggle, `scr_now` repeat toggle, `scr_clock` minutos `+5`):
   - **Causa raiz**: Inicialmente, `nova_key_translate_stock` traduziu `0x85`/`0x87` (hold left) para `LV_KEY_PREV` (`18`) e `0x88`/`0x8A` (hold right) para `LV_KEY_NEXT` (`17`). Porém, em `third_party/lvgl-v8.0.2/src/core/lv_indev.c` (linhas 425–439, `indev_keypad_proc`), o núcleo do LVGL intercepta `LV_KEY_NEXT` e `LV_KEY_PREV` para mover o foco do `lv_group_t` e **faz `return` antes de enviar `LV_EVENT_KEY` ao objeto focado (`sink`)**!
   - Consequentemente, nenhum evento de pressão longa em `0x42`/`0x43` chegava a `on_key` em `nova_ui.c`! Além disso, em `scr_now`, como o volume por hold não havia aberto o overlay de volume, o evento subsequente de `0x45` (`LV_KEY_ESC`) fechou a tela `scr_now` em vez de fechar o menu de opções, causando em cascata as falhas de `shuffle` e `repeat`.
   - **Correção real no código**: Definidos `NOVA_KEY_HOLD_LEFT = 0x15` (21) e `NOVA_KEY_HOLD_RIGHT = 0x16` (22) em `src/ui/nova_ui.h` (valores `< 0x20` que não colidem com texto ASCII nem são interceptados por `indev_keypad_proc`), roteados em `nova_ui.c`, `nova_vlist.c`, `scr_home.c`, `scr_now.c`, `scr_bt.c`, `scr_clock.c` e `scr_search.c`.
2. **1 falha era erro na fixture sintética `build_test_db` do teste** (`scr_groups` cursor step):
   - **Causa raiz**: A função auxiliar `build_test_db` em `tests/test_keypad_nav.c` havia gravado strings em offsets `351`/`447` em vez dos offsets reais do formato `db_audio.db` (`src/core/nova_dbroot.h`: `NOVA_DB_TITLE_OFF = 255`, `NOVA_DB_ALBUM_OFF = 510`, `NOVA_DB_ARTIST_OFF = 526`). Por isso, todas as 10 faixas sintéticas ficaram com artista vazio (`""`), gerando apenas `1` grupo de artista (`artist_count == 1`), onde o cursor não podia avançar para `1`.
   - **Correção na fixture**: Gravados os campos ASCII/UTF-8 nos offsets reais `255`, `510` e `526` de cada registro de 542 bytes em `build_test_db`, e testados na busca tanto os resultados de artista (`idx < s.na` -> `nova_scr_tracks`) quanto os de faixa (`idx >= s.na` -> `nova_scr_now`), aumentando o rigor do teste para **137 verificações com 0 falhas**.

---

## 6. Verificação de Interações com `A-08`, `A-06` e Saída Segura (`nova_exit`)

1. **`A-08` (Concorrência LVGL entre tasks)**:
   - `nova_page_process` verifica `if (ctx != CTX_VIEW || render_inflight || timer_iterator_inflight) return;` (`0x40000024` bit 0, `0x00823E9D`, `0x0081D2D0`).
   - `keypad_read` só é chamado de dentro de `lv_timer_handler()` do NOVA, que por sua vez só roda dentro de `pump()` no timer de 20 ms da própria `ViewTask` enquanto os timers `refr_timer` (`sl_disp_def + 4`) e `read_timer` (`sl_indev_drv + 20`) do LVGL stock estão pausados (`stock_gui_pause(1)`). Portanto, não há leitura concorrente do mailbox `0x823D7A..0x823D7C` entre o LVGL stock e o LVGL do NOVA.
2. **`A-06` (Estado da página em `0x00823D05`, página ativa em `+10 = 0x00823D0F`)**:
   - Enquanto o usuário navega no NOVA usando `0x42`, `0x43`, `0x25` e `0x45` (curto), `watch_key_work_process` encaminha todas as teclas para `0xD21374` sem alterar `sl_page_state[10]` (`0x00823D0F`), que permanece igual a `10` (`RECORDER_PAGE`).
   - Quando o usuário pressiona `0x45` curto na Home do NOVA (ou escolhe "Sair para original" em Ajustes), `nova_exit()` grava `st.active = 0; st.parked = 1;`, fecha o arquivo `db_audio.db`, libera os 3 blocos do heap da ROM, invalida toda a tela stock (`stock_invalidate_all()`) e reativa os timers do LVGL stock (`stock_gui_pause(0)`).
   - Em `nova_ui_process()`, após `nova_app.exit_request()`, a fila `kq_n` é zerada e a função retorna imediatamente (`return;`), sem tocar em nenhum objeto LVGL após o teardown.
   - Enquanto o usuário permanece na página 10 stock (`STOCK_PAGE_ID == RECORDER_PAGE`), `st.parked == 1` encaminha `nova_page_process(msg)` para `sl_page10_process(msg)`. Assim que o usuário sai da página 10 no menu stock (`STOCK_PAGE_ID != RECORDER_PAGE`), `pump()` limpa `st.parked = 0`, rearmando o NOVA para a próxima entrada no Gravador.

---

## 7. Limitações Físicas Pendentes de Verificação em Hardware (`NOT VERIFIED`)

1. **Rótulo serigráfico / posição física de `raw 0x25` vs `raw 0x45` vs `raw 0x38`**:
   - O disassembly prova sem ambiguidade os canais ADC e os códigos entregues (`raw 0x45` -> `0x81`, `raw 0x25` -> `0xA0`/`0xA1`, `raw 0x38` -> duplo clique keylock em `0xCFE604`, `raw 0x42` -> `0x14`/`0x85`/`0x87`, `raw 0x43` -> `0x13`/`0x88`/`0x8A`), mas a correspondência visual com a serigrafia do gabinete (ex.: qual botão físico está soldado na malha resistiva das faixas `0..6` vs `7..12` do `kadc_ch1`) depende de observação no aparelho físico (`NOT VERIFIED`).
2. **Interceptação de pressão longa em `raw 0x45` pelo firmware stock (`0xCFCE84`)**:
   - No estado de trabalho `1`, o firmware stock consome `action 0x40/0x60/0x50` de `raw 0x45` em `0xCFCE84` antes de `0xD21374`. Por isso, o NOVA OS foi projetado para exigir **apenas clique curto** em `raw 0x45` (`0x81`).
3. **Tempo de repetição física e conforto ergonômico (740 ms hold / 260 ms repeat)**:
   - Os tempos de `740 ms` (`37 × 20 ms`) para início de pressão longa e `260 ms` (`13 × 20 ms`) para repetição são impostos pela máquina de estados em ROM/RAM do driver original (`0x8125C4`); sua ergonomia real só pode ser avaliada fisicamente (`NOT VERIFIED`).
