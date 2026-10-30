# Arquitetura de Armazenamento e Modelo de Dados do YP3 NOVA OS

**Auditoria:** Agente Especializado 04 — Data Integrity & Resilience  
**Versão Alvo:** YP3 NOVA OS (Integração AG2)  
**Workspace:** `<workspace>/YP3-NOVA-DATA-INTEGRITY`  
**Status da Auditoria:** CONFIRMADO / BASEADO EM EVIDÊNCIA DE CÓDIGO FONTE

---

## 1. Visão Geral do Subsistema de Armazenamento

O firmware YP3 NOVA OS opera sobre um SoC Smartlink SL6801 (ARMv7-M Cortex-M4/Thumb-2) munido de memória Flash SPI NOR de 2 MiB e cartão/armazenamento FAT (FatFs). A integração com o sistema operacional stock é realizada em modo "coexistente/hospedado", onde o NOVA OS assume os buffers de tela e despacha rotinas enquanto reaproveita chamadas de baixo nível da ROM do firmware de fábrica.

A arquitetura de dados divide-se rigorosamente em três camadas:
1. **Armazenamento Persistente Externo (FAT/FatFs via ROM):** Arquivos estruturados contendo a base indexada pelo firmware stock sob `0:\DBROOT\`.
2. **Armazenamento Persistente Interno (NV Records na Flash NOR):** Registros NV proprietários gerenciados pela ROM stock (ex.: Volume no NV record 26).
3. **Memória Volátil e Caches (SRAM):** Estruturas reconstruídas a quente na RAM do NOVA OS a partir dos dados do DBROOT, sem persistência própria em disco.

---

## 2. Inventário de Dados, Origem e Ciclo de Vida

| Entidade de Dados | Local de Armazenamento | Módulo Criador / Escritor | Módulo Leitor | Momento da Persistência | Validação de Integridade | Comportamento se Ausente/Corrompido |
|---|---|---|---|---|---|---|
| **Biblioteca de Áudio (`db_audio.db`)** | FAT: `0:\DBROOT\db_audio.db` | Firmware Stock (indexador nativo) | `fw/port.c` (`lib_open`), `nova_lib.c` | Nunca pelo NOVA (somente-leitura) | `nova_dbroot.c` valida comprimento e múltiplos de 542 bytes | Se ausente: roda modo biblioteca vazia (`nova_lib_build` vazio). Se corrompido: crash ou metadados nulos/truncados |
| **Agrupamentos de Artistas (`db_artist.db`)** | FAT: `0:\DBROOT\db_artist.db` | Firmware Stock | `nova_dbroot.c` (`nova_db_group_get`) / Não usado pelo UI NOVA | Nunca pelo NOVA | Checagem de bounds offset/count | Não é aberto pelo `port.c` no dispositivo; NOVA reconstrói dinamicamente na RAM |
| **Agrupamentos de Álbuns (`db_album.db`)** | FAT: `0:\DBROOT\db_album.db` | Firmware Stock | `nova_dbroot.c` (`nova_db_group_get`) / Não usado pelo UI NOVA | Nunca pelo NOVA | Checagem de bounds offset/count | Não é aberto pelo `port.c` no dispositivo; NOVA reconstrói dinamicamente na RAM |
| **Favoritos / Curtidas (`db_like.db`)** | FAT: `0:\DBROOT\db_like.db` | Firmware Stock via rotina ROM `sl_like_toggle()` | `fw/port.c` (`fav_list`), `sl_like_refresh()` | Síncrono ao comando da ROM `sl_like_toggle` | Nenhuma soma de checagem. Apenas busca linear por NUL terminator | Se arquivo ausente: lista de favoritos vazia (0 itens) |
| **Volume de Áudio** | Flash NOR (NV Record 26) via ROM | `fw/port.c` (`volume_set`, `volume_flush`) | `fw/port.c` (`volume_get` na inicialização) | Temporizador de debounce (2 segundos sem interação) ou saída (`nova_exit`) | Gerenciada pela ROM (`sl_vol_nv_save`) | Retorna valor default do hardware/ROM |
| **Configuração de Equalizador** | RAM volátil (`nova_app.eq_preset`) / ROM hardware | UI (`scr_settings.c`) -> `port.c` (`eq_set`) | UI (`scr_settings.c`) | **NÃO PERSISTIDO** entre reboots | Limitado a `preset % 7` (0..6) | Reinicia no padrão após reinicialização |
| **Configuração de Shuffle / Repeat** | RAM volátil (`nova_player_t.shuffle`, `.repeat`) | UI (`scr_settings.c`, `scr_now.c`) | UI e `nova_player.c` | **NÃO PERSISTIDO** | Nenhuma | Reinicia em `shuffle=0`, `repeat=0` (Desligado) |
| **Tema Visual** | RAM volátil (`nova_theme.c`) | UI (`scr_settings.c`) | `nova_theme.c`, LVGL widgets | **NÃO PERSISTIDO** | Limitado aos temas compilados | Reinicia no tema padrão (Dark / Cyberpunk) |
| **Relógio do Sistema** | RAM volátil (`clk_base` + `lv_tick_get()`) | `fw/port.c` (`sw_clock_set`) | `fw/port.c` (`sw_clock_minutes`) | **NÃO PERSISTIDO** (hardware sem RTC) | Nenhuma (módulo 1440) | Reinicia em 12:00 |
| **Fila e Histórico de Reprodução** | RAM volátil (`nova_player_t.queue`, `.q_pos`) | `nova_ui.c` (`nova_ui_play`), `scr_tracks.c` | `nova_player.c` | **NÃO PERSISTIDO** | Nenhuma | Fila perdida ao desligar ou alternar para stock |
| **Caches de Streaming** | RAM volátil (`nova_lib_t.cache[8]`) | `nova_lib.c` (`record()`) | `nova_lib.c` (`tag()`, `nova_lib_title()`) | Memória volátil descartada na saída | Tag comparativa simples `cache_tag[8]` | Se falha na leitura FatFs: preenche buffer com zeros (`memset 0`) |

---

## 3. Fluxo de Leitura e Montagem de Dados

```
[FAT Storage / SD Card]
       │
       ├─► 0:\DBROOT\db_audio.db ──(sl_f_open/sl_f_read)──► fw/port.c: lib_open()
       │                                                         │
       │                                                         ├─► db_count() (busca binária de tamanho)
       │                                                         │
       │                                                         ▼
       │                                                  nova_lib_build_stream()
       │                                                         │
       │                                 ┌───────────────────────┴───────────────────────┐
       │                                 ▼                                               ▼
       │                          Order Tables (RAM)                            Direct-Mapped Cache (RAM)
       │                       (by_title, by_artist, by_album,                 (8 slots x 542 B = 4336 B)
       │                        artists[], albums[])
       │
       ├─► 0:\DBROOT\db_like.db ───(sl_f_open/sl_f_read)──► fw/port.c: fav_list()
       │                                                         │
       │                                                         ▼ (Scan linear até 64 registros)
       │                                                Resolução O(N*M) comparando caminhos contra db_audio.db
       │
[Flash NOR / NV RAM]
       │
       └─► NV Record 26 ───────────(sl_vol_nv_save)◄──────── fw/port.c: volume_flush() (Debounce 2000ms)
```

---

## 4. Dependência Crítica dos Contratos Stock

1. **DBROOT proprietário:** O NOVA OS não varre o sistema de arquivos FAT procurando por arquivos `.mp3`, `.wav` ou `.flac`. Ele depende 100% de o firmware de fábrica já ter indexado o cartão SD e gerado `0:\DBROOT\db_audio.db`.
2. **Formato rígido de 542 bytes:** Cada registro de áudio possui exatamente 542 bytes:
   - Caminho: 255 bytes (offset 0)
   - Nome do arquivo: 255 bytes (offset 255)
   - Álbum: 16 bytes (offset 510) — truncado em 15 caracteres pelo stock
   - Artista: 16 bytes (offset 526) — truncado em 15 caracteres pelo stock
3. **Persistência de Favoritos Delegada:** O NOVA OS não grava `0:\DBROOT\db_like.db` diretamente através de rotinas FatFs; ele delega a escrita à função da ROM `sl_like_toggle()` (0xCFF354).
4. **Persistência de Preferências Ausente:** Nenhuma preferência de UI (Tema, Shuffle, Repeat, Posição da faixa) possui backend de gravação em NVRAM ou FatFs no NOVA OS AG2.
