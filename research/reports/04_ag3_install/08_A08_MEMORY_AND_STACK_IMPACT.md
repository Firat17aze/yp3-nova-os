# 08 — A-08: IMPACTO EM MEMÓRIA E PILHA

## RAM estática (PROVEN_BINARY — `readelf -S`, `size`)
| Seção | AG2 | Protótipo | Δ |
|---|---:|---:|---:|
| `.text` (flash/XIP) | 249076 | 249284 | **+208 B** |
| `.data` (RAM) | 120 | 120 | 0 |
| `.bss` (RAM) | 15180 | 15176 | **−4 B** (saiu `lvgl_busy` + padding) |
| `.noinit` (RAM) | 12 | 12 | 0 (struct reorganizada, mesmo tamanho) |
| **RAM total** | 15312 | 15308 | **−4 B** |

Perfil AG2: 5180 B livres até `0x0086EBC4`. O protótipo usa ligeiramente menos RAM. Flash +208 B cabe folgado na área NOVA (`0x1A4000..0x1FB000`).

## Pilha (parcial — INFERRED onde indicado)
- O `pump` do protótipo tem a **mesma profundidade de chamada** do caminho ACTIVE da AG2 (`tick`→`lv_timer_handler`→`nova_ui_process`), mais o ramo de bootstrap `nova_lifecycle_startup`→`start`→`lib_open`/`nova_ui_init`, que na AG2 rodava na PreTask. **Mudança relevante:** essa cadeia profunda (`lib_open` com FatFs, `nova_ui_init` com LVGL) agora executa na **pilha da ViewTask (4096 B)** em vez da PreTask (2048 B). Isso é favorável (pilha maior) — PROVEN_SOURCE da realocação de contexto; a margem absoluta é UNKNOWN sem bancada.
- Guarda de reentrância (`st.reentry`) impede aninhar `pump` dentro de `pump`, limitando a profundidade a uma passagem.
- O `start()` em falha chama `lv_deinit()` (novo) — profundidade comparável a `lv_init`, já contabilizada no perfil de pico (15.4 KB citado pela AG2 no simulador).

## Lifetime de objetos e UAF (melhoria qualitativa)
- Teardown agora roda **no dono** (ViewTask), eliminando a corrida `nova_exit` vs `pump`/flush da AG2 (RC-06). PROVEN_SOURCE + PROVEN_HOST (INV_UAF no `07`).
- Decisão preservada da AG2: objetos LVGL não são deletados individualmente; `crt_init`+`lv_init` reconstroem na reentrada e os buffers stock são devolvidos por `stock_gui_pause(0)`. Isto é seguro **porque** nenhum consumidor concorrente existe durante o teardown (dono único). Risco residual: um flush por DMA iniciado antes do teardown — mitigado por rodar no dono, mas a drenagem do DMA do LCD não é comprovável offline (bancada; RC-05/RC-08 herdados).
- Ponteiro `.noinit` validado com range SRAM antes de deref (fecha o AV host do contraexemplo da SECURITY-A08).

## Itens que exigem bancada (declarados, não comprováveis offline)
1. Marca d'água de pilha (`0xDEADBEEF`) nas pilhas de PreTask (0x800) e ViewTask (0x1000) após navegação longa com 2000 faixas — folga mínima alvo 512 B.
2. Drenagem do flush/DMA do LCD no teardown (sem UAF físico).
3. Comportamento do heap TLSF (sem fragmentação cumulativa) em 1000 ciclos entra/sai — modelável em host com o LVGL real num passo futuro, mas aqui ficou MODEL_ONLY no contrato.
