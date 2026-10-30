# Probe D1 — experimento diagnóstico (descartável; NÃO é a NOVA)

**Para que serve:** separar, com uma única gravação reversível, três causas possíveis
da falha da AG6 ("nada abre"): falha do **Gate**, falha do **bootstrap** da NOVA, ou
falha de **render/contexto**. A imagem é **idêntica à AG6** (mesmo hook em `0x00D0DD34`,
mesmo Gate, mesmo `fallback = page24_init`), exceto que o alvo de **sucesso** do Gate é
um stub de 152 bytes (`probe_entry` em `0x00DA4000`) que **pinta a tela de vermelho** e
retorna limpo a `0x00D0DD38`. O Gate foi revalidado para o probe (len/crc/trailer).

**Eu NÃO gravei nada.** Você grava e pode restaurar.

## Arquivos
- Pacote p/ gravar: `YP3-NOVA-AG6-FIX/diag_d1/update.up` (1.724.672 bytes)
  SHA-256 `0f8200fd044446227b98633445b85cd412a921a10070440bd466999eb9350fff`
- Imagem: `flash_d1_candidate.bin` SHA-256 `a31899ed182271e37082ae3b6dc13546af922158acf7bfc63fcccc3fbade4958`
- Fonte: `diag_d1/probe.c`, `probe.ld`, `build_d1.py`

## Como gravar (sua ação, via atualizador por SD do stock)
1. Copie `diag_d1/update.up` para o cartão e acione a atualização no menu, como AG5/AG6.
2. Reinicie e selecione **Gravador**.

## Como restaurar o stock (reverter)
Grave `YP3-NOVA-CLAUDE-FINAL-BARRIER/install/pkg/update_restore_stock.up`
(SHA-256 começa `7F6FC5F8…`) pelo mesmo processo. Ele reescreve `0x00D000..0x1E1000`
com o firmware de fábrica (bootloader e PSMP intactos), apagando inclusive o probe.

## Interpretação do resultado (ao selecionar Gravador)
| O que você vê | Conclusão |
|---|---|
| **Tela vermelha** | Gate valida + caminho de sucesso + flush do LCD **funcionam**. A falha da AG6 está **dentro do bootstrap/UI da NOVA** (`start()`/`lv_init`/`nova_ui_init`), não no Gate/hook/LCD. |
| **Gravador stock abre** | Em runtime o Gate caiu no **fallback** (validação falhou no aparelho) — contradiz o CRC estático; apontaria diferença de leitura/execução na flash. |
| **Nada / tela em branco** | Nem um LCD trivial sai no caminho de sucesso → problema de **contexto de execução/ABI** (ex.: rodar na PreTask) ou **hardfault** antes do flush. |
| **Reinicia após alguns segundos** | O caminho de sucesso rodou, mas algo prende a CPU e **mata o watchdog** (contexto/concorrência). |

Anote qual dos casos ocorreu — é o bit que falta para projetar a correção certa
(sem chutar outra AG).

## Riscos residuais (não é risco zero de brick)
- Gravar firmware tem risco inerente (queda de energia durante erase/write).
- O probe **pausa timers da GUI stock** e **dirige o LCD a partir da PreTask** — há risco
  pequeno de concorrência de SPI/hardfault; se travar/reiniciar, restaure o stock.
- O `update.up` do D1 reescreve `0x00D000..~0x1A5000` (bootloader e PSMP intactos); os
  bytes da NOVA antiga além disso ficam inertes (o Gate só referencia o probe) e são
  apagados na restauração.
