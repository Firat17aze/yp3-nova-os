# Relatório Técnico — Integração do Teclado Físico (Smartlink SL6801)

**Status do Teclado:** `PASS (APROVADO OFFLINE - 137/137 CHECKS)`
**Status Físico:** `NOT VERIFIED` em dispositivo físico (sem acesso USB/SCSI ou escrita na flash).

---

## 1. Escopo e Mapeamento de Hardware

O hardware Smartlink SL6801 possui 4 teclas físicas principais de navegação:
- Raw `0x42`: Tecla ESQUERDA (`PREV`)
- Raw `0x43`: Tecla DIREITA (`NEXT`)
- Raw `0x25`: Tecla ENTER / MENU
- Raw `0x45`: Tecla VOLTAR (`BACK`)
- Teclas adicionais: Power (`0x37`/`0x47`), Keylock (`0x38`), Play/Pause (`0x34`).

### O Problema do LVGL 8.0.2 e a Solução Implementada
No LVGL 8.0.2, os códigos padrão `LV_KEY_NEXT` e `LV_KEY_PREV` são interceptados nativamente pelo sistema de foco de grupo (`lv_group_t`) antes de serem repassados aos manipuladores de eventos (`event_cb`) das telas.
Se as teclas de avanço/retrocesso rápido ou atalhos dependessem de `LV_KEY_RIGHT` e `LV_KEY_LEFT`, a navegação do grupo consumiria os eventos.
A camada de tradução do teclado resolveu esse conflito mapeando eventos de pressão longa (*hold*) para códigos virtuais independentes:
- `NOVA_KEY_HOLD_LEFT  = 0x15`
- `NOVA_KEY_HOLD_RIGHT = 0x16`

Essa solução foi mantida intacta na árvore integrada AG2, assegurando que navegação em listas e atalhos de tela coexistam sem conflitos de foco.

---

## 2. Integração e Resolução de Conflitos na Árvore AG2

A integração seletiva unificou os seguintes componentes:
1. **`src/ui/nova_ui.h` e `src/ui/nova_ui.c`**:
   - `nova_key_translate_stock(uint32_t key, lv_indev_state_t *state)` disponibilizada globalmente e linkada no build ARM.
   - Tratamento de eventos curtos (`0x30`), repetidos (`0x60`), longos (`0x40`) e releases (`0x10`).
2. **`fw/port.c`**:
   - Inicialização defensiva do mailbox em `keypad_read()`:
     ```c
     static void keypad_read(lv_indev_drv_t *drv, lv_indev_data_t *d) {
         d->key = 0;
         d->state = LV_INDEV_STATE_RELEASED;
         sl_key_read(drv, d);
         d->key = nova_key_translate_stock(d->key, &d->state);
     }
     ```
   - Resolução na linkagem ARM comprovada sem símbolos indefinidos.
3. **Navegação nas 9 Telas**:
   - `scr_home`: navegação em carrossel/grid de opções principais.
   - `scr_tracks`: navegação por foco, salto de página (`+5` / `-5`), seleção de reprodução.
   - `scr_now`: controle de volume (`+10` / `-10`), play/pause, seek com `HOLD_LEFT` e `HOLD_RIGHT`.
   - `scr_favorites`: inserção e remoção de favoritos.
   - `scr_groups`: navegação por artistas e álbuns indexados.
   - `scr_search`: busca incremental com foco em teclado virtual.
   - `scr_settings`: seleção de opções e equalizador (7 presets).
   - `scr_clock`: ajuste de hora/minuto por teclas físicas.
   - `scr_bt`: lista de pareamento, descoberta e atalhos `NOVA_BT_KEY_FORGET` / `NOVA_BT_KEY_FORGET_ALT`.

---

## 3. Validação com a Suíte Host (`test_keypad_nav.c`)

A suíte completa de navegação física foi compilada e executada no host:
- `test_translation_table`: 37 verificações aprovadas (tabela de decodificação de eventos curtos, longos, repetidos e de release).
- `test_end_to_end_navigation`: 100 verificações aprovadas (simulação completa de navegação e transição de estado entre as 9 telas do NOVA OS).
- **Total:** `137/137 checks aprovados, 0 falhas`.
- **Exit code:** `0`.
