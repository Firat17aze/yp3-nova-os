# NOVA OS — Recuperação e primeiro teste físico (SL6801)

Nada aqui grava no aparelho. Ferramentas de escrita NÃO foram construídas; só leitura e planejamento offline.

## 1. O que sobrevive a uma flash ruim (FATO, do dump)
- **Bootloader** (flash 0x000000–0x00D000): o update.up nunca o reescreve (grava só de 0xD000). Intacto.
- **ROM de máscara** do SoC: o modo USB de recuperação roda nela (0x827BDC → ROM 0x4C034/0x58xx), fora da SPI de 2 MiB — não é regravável e não corrompe. É a rede de segurança final.
- **PSMP** (0x1FC000–0x200000): preservado.

## 2. Entrada no modo "update from pc" (USB)
- Decisão de boot (0x8204EC): FIRM carrega; **se a FIRM falhar → o bootloader entra em "update from pc"** (0x820448 → 0x827BDC). Ou seja, uma imagem NOVA que falhe (CRC/entry) cai automaticamente no modo USB de recuperação, com bootloader e ROM intactos.
- Também é possível forçar por flag na PMU (flag 7), mas o gatilho automático por falha da FIRM é o caminho relevante.
- **Protocolo do modo USB:** implementado na ROM de máscara (não visível no dump) → **não reversível a partir das nossas evidências**. É o protocolo proprietário SmartLink. Em modo card-reader normal o aparelho usa CDB vendor `0xC0 cmd len addr`: **READID 0x00, READ 0x07, CRC 0x82 (comprovados, só leitura)**; WRITEPAGE 0x02, ERASE 0x03/04/05, ERASECHIP 0x06 (documentados pelo projeto ilyakurdyukov/smartlink_flash, **NÃO testados neste aparelho**).

## 3. Ferramentas entregues (não destrutivas)
- `tools/sl_recovery_diag.py` — **só leitura**. Confirma que o aparelho enumera (SMTLINK CARDREADER), lê o READID e compara bootloader/partição/FIRM (e, com `--full`, a imagem inteira por SHA) contra um dump bom. Allowlist só READID/READ/CRC; nenhum caminho de escrita existe no arquivo. Rodar elevado.
- `tools/sl_recovery_plan.py` — **offline**. Gera a sequência exata de erase+write (setores de 4 KiB de 0xD000 até o fim) e o manifesto CRC16 por setor para restaurar o stock. Não envia nada. `build/fw/recovery_plan_stock.txt` já gerado (468 setores, 0xD000..0x1E1000, cobrindo a região NOVA).
- Uma ferramenta de **escrita** foi deliberadamente NÃO construída: exige validar o protocolo de escrita neste aparelho antes, para não arriscar brick.


> Nota (2026-10-23): o aparelho enumera como PhysicalDrive1 = SMTLINK / CARDREADER / rev 1.00 / serial <usb-serial-redacted> (mesma identidade do dump). O diagnóstico usa a mesma estrutura SCSI de tools/sl_flash_read.py. Rodar **como Administrador** (sem elevação: erro 5, acesso negado). `--list` mostra todos os discos.

## 4. Recuperação externa por programador SPI
- **Chip:** Puya SPI NOR, ID `85 14` (classe P25Q16, 2 MiB, 16 Mbit), encapsulamento típico SOIC-8/SOP-8.
- ⚠️ **TENSÃO — verificar ANTES de conectar:** a família Puya P25Q16 tem variantes **3,3 V** e **1,8 V** (ex.: P25Q16SH é 1,8 V). Ler a marcação exata do chip e o datasheet correspondente. Aplicar 3,3 V num chip 1,8 V pode danificá-lo.
- **Equipamento a providenciar:**
  - Clipe SOIC-8 (test clip) ou estação de dessoldagem.
  - Programador SPI compatível com a tensão correta. ⚠️ **CH341A comum entrega ~5 V nas linhas** — arriscado; usar um programador 3,3 V/1,8 V apropriado (ou CH341A modificado para 3,3 V + nada de 1,8 V sem adaptação). Alternativa: Raspberry Pi Pico/RPi com `flashrom`.
  - `flashrom` (identifica o chip, faz read/verify/write/verify).
- **In-circuit (clipe):** pode exigir manter o SoC em reset/sem alimentação para não contender o barramento SPI; se não ler de forma estável, dessoldar o chip.
- **Procedimento seguro:** (1) `flashrom -r backup_now.bin` e conferir `sha256` == dump conhecido; (2) só então `flashrom -w flash_nova_candidate.bin`; (3) `flashrom -v` para verificar; rollback = `flashrom -w evidence/flash_dump/flash_run1.bin -V`.

## 5. Pacotes e rollback (revalidados)
- `validate_image`: **35/35 PASS**. Candidata: bootloader/PSMP intactos; só área NOVA + stub (0xD0F0E6) + timestamp/CRC FIRM diferem.
- `update_restore_stock.up` (regenerado com `--cover`): **rollback byte-perfeito** — aplicar sobre a candidata devolve a flash idêntica ao stock (0 diferenças; bootloader e PSMP intactos). Agora também apaga a região NOVA (0x1A4000..) de volta a 0xFF.
- Dumps `flash_run1.bin` e `flash_run2.bin`: SHA-256 idênticos (íntegros, preservados).

## 6. Procedimento de teste de bancada (proposto)
**Pré-condições (todas obrigatórias):**
1. Bateria > 50 %, cabo direto (sem hub).
2. `py -I tools/sl_recovery_diag.py --full readback_pre.bin` → READID OK **e** FULL MATCH com `flash_run1.bin`. (Confirma que lemos e escrevemos de ponta a ponta antes de arriscar.)
3. Backup do cartão SD feito e verificado.
4. **Decisão de recuperação resolvida:** ou (a) uma ferramenta de escrita USB SmartLink validada em leitura/escrita de um setor de teste reversível, ou (b) programador SPI + clipe na tensão correta, prontos e testados num chip equivalente. Sem (a) ou (b) comprovado → **NÃO prosseguir**.

**Instalação (somente após as pré-condições):** gravar `update.up` pelo menu de atualização por SD do firmware stock (copiar para o cartão como `update.up`, inserir, ligar).

**Critérios objetivos:**
- **SUCESSO:** aparelho liga no stock; ao abrir a página Gravador, o NOVA aparece em 128×160; teclas navegam; tocar uma faixa produz áudio; progresso avança; ESC na Home volta ao stock.
- **FALHA recuperável:** tela preta/travada OU NOVA abre mas trava. Ação: desligar; `sl_recovery_diag.py` para ver se enumera; restaurar com `update_restore_stock.up` (menu SD) ou, se não bootar, modo USB/SPI.
- **ABORTAR imediatamente:** qualquer corrupção de cor/tela que impeça navegação, OU o aparelho não enumera em USB após desligar/ligar E não há método de escrita comprovado → parar e usar o programador SPI externo.

## 7. Veredito de segurança
A recuperação é **robusta em princípio** (bootloader + ROM sobrevivem; rollback byte-perfeito; modo USB automático na falha da FIRM), mas a **escrita** (USB ou SPI) **nunca foi testada neste aparelho**. Portanto: **BLOQUEIO PARA INSTALAÇÃO** permanece até que a pré-condição 4 seja satisfeita (um caminho de escrita comprovado). Não instalar antes disso.

## 8. Leitura física 2026-10-23 (primeira operação no aparelho, só leitura)
- `sl_recovery_diag.py --full`: READID `85 14 85 14`, regiões bootloader/partição/FIRM **iguais** ao dump; imagem completa difere em 302 bytes, todos no setor **0x1FE000**.
- 0x1FE000 está **dentro da PSMP** (0x1FC000–0x200000, configurações/NV). Formato: log append-only de registros chave/valor (`profile`, `bt_info`, `pass`, `record`, … + `55 AA` + byte de estado). Registros antigos marcados obsoletos (`FF→FE`) e um novo `bt_info` anexado → uso normal (pareamento BT), não corrupção.
- Fora da PSMP o aparelho é **idêntico** ao `flash_run1.bin` → todos os pacotes continuam válidos.
- `update.up` e `update_restore_stock.up` escrevem só 0xD000–0x1E1000: **não tocam a PSMP**.
- Backup novo preservado (somente leitura): `evidence/flash_dump/readback_pre_20261023.bin` (+ `.sha256`, SHA-256 `<sha256 of private full-chip dump>`).
- **Correção do caminho SPI:** gravar `flash_run1.bin` inteiro reverteria a PSMP (perderia pareamentos/ajustes). Para SPI usar: rollback = `readback_pre_20261023.bin`; candidata = `build/fw/flash_nova_candidate_spi_current.bin` (candidata com a PSMP atual).

## 9. O que ainda bloqueia o primeiro teste e a sequência concreta
O semântico de escrita/apagamento fica na **ROM** (o card-reader do FIRM só registra callbacks na pilha USB da ROM) → **não comprovável estaticamente**. Pela análise do `smartlink_flash`: no modo leitor (`301a:2801`, atual) só há leitura; escrita existe no **modo bootloader da ROM** (`301a:2800`, "SMTLINK DEVICE 2.00", tecla segurada ao conectar), que independe da FIRM.

**Passo A — agora, sem risco (zero comandos):** descobrir a tecla do modo ROM. Para cada botão: desligar o MP3 → segurar o botão → conectar o USB → rodar (como admin) `py -I tools/sl_recovery_diag.py`. Sucesso = `ROM BOOTLOADER MODE DETECTED` (produto `DEVICE`). O tool para na enumeração e não envia nada; desconectar volta ao normal. Alternativa de verificação: `Get-PnpDevice | ? InstanceId -like '*VID_301A*'` mostra `PID_2800`.
**Passo B — requer sua autorização explícita (primeira escrita):** no modo ROM, gravar e reverter um único setor de teste na área **livre** 0x1F0000 (0xFF no stock, na candidata e no aparelho; fora de todas as partições e longe da PSMP): ler (exigir 0xFF) → gravar 1 página → ler/CRC → apagar 4 KiB → ler (exigir 0xFF). Comprova escrita+apagamento sem tocar nada usado.
**Passo C — instalação:** só após B passar, `update.up` pelo menu de atualização por SD. Falha → `update_restore_stock.up`; se não bootar → modo ROM (comprovado em B) com o plano de 468 setores.
Alternativa a A/B: programador SPI externo (tensão do chip confirmada) com `readback_pre_20261023.bin` como rollback.

## 10. Entrada no modo de atualização por PC sem tecla de boot (análise estática, 2026-10-23)

Decisão de boot (bootloader 0x8204EC = XIP 0xC0098C): lê só a PMU (reg 0x23 bits 7:6, reg 0x00 bit 0).
Não lê GPIO, ADC de teclas nem `/dev/key_*` antes de decidir. Ordem:
1. flag 7 (PC) → imprime `update_from_pc_flag_set`, **limpa a flag** (0xC08096) e entra no modo USB de atualização (0xC008E8 → ROM).
2. flag 6 (SD) → limpa e roda `sd_update`.
3. senão carrega a FIRM; falha → o mesmo modo USB de atualização.

Como a flag é limpa antes de entrar, um desligar/ligar volta ao boot normal. Nenhuma escrita em flash.

Quem liga a flag PC (0xD7824C → `HAL_pmu_uart_update_flag_set(1)`: reg0x23 |= 0xC0, reg0x00 |= 1):
- 0xCF9D3C: comando de shell UART `update pc` (exige UART).
- **0xD0A5A0 = `page51_btn_process`**, tela de versão (página 0x33, mostra `yp3_2.0.43`; Ajustes, item 6):
  evento LVGL `LONG_PRESSED_REPEAT` (6) no objeto/índice 2, 15 vezes seguidas → flag PC + `reboot` (0x80CF9E).
  `RELEASED` (8) zera o contador. Ou seja: segurar uma tecla ~2–5 s nessa tela.
  Qual tecla física gera o índice 2 não foi provado estaticamente — testar uma de cada vez.

A identidade USB desse modo vem da ROM (não está no dump). Pode ser 301A:2800 ou outra; usar
`tools/sl_usb_enum.ps1` (só PnP, não abre o dispositivo) para ver o que enumera.

### 10.1 Correção (reconstrução completa, 2026-10-23) — a leitura anterior estava errada
"Segurar qualquer tecla" era falso. Cadeia provada por desmontagem:
1. Driver de teclas (0x8125C4, tick de 20 ms): pressão em 40 ms → 0x10; 740 ms → 0x40; **1000 ms → 0x60, repetido a cada 260 ms** enquanto segura (contador volta a 37); soltar após 740 ms → 0x50. Se o byte de modo do canal = 1 (duplo clique), **não há 0x60**.
2. Gerenciador (0xCFC7A8), estado "work": raw 0x20–0x22 vão direto a `0xD21374` (qualquer ação). Pelo log do próprio firmware, **raw 0x21 = "enter key"**.
3. read_cb (0xD21110): raw 0x21 + 0x60 → código LVGL **0x8D**; + 0x50 → **0x8C**; + 0x40 → 0x8B.
4. Página 51 no renderizador: construtor 0xD36838 (3 linhas; a linha 2 é apagada com `lv_obj_del`), só um callback, 0xD36678, para `LV_EVENT_KEY` (13). KEY 0x8D → `0xD23510(51, 4, 2, 6)`; KEY 0x8C → `(51, 4, 2, 8)`; 0x81 → voltar.
5. Tarefa de lógica: 0xD0A5A0 conta os (4, 2, 6); no **15º** → `0xD7824C` (PMU reg0x23 |= 0xC0, reg0x00 |= 1 = flag 7) → `0x80CF9E` (PMU reg0x20 |= 0x80 = reset). (4, 2, 8) zera o contador.
6. Tempo mínimo: 1,00 + 14 × 0,26 = **4,64 s segurando ENTER sem soltar**, na tela `yp3_2.0.43` (a string só é usada pela página 51).
7. Modo PC: bootloader limpa a flag e chama só a ROM (0x4C034/0x58F2/0x5914/0x590C) e trava em loop. Não há descritor USB no dump, e "SMTLINK DEVICE" não está na flash → identidade vem da ROM. Pode até reaproveitar PID 2801; o produto SCSI ("CARDREADER" vem da FIRM) é o diferenciador. `sl_usb_enum.ps1` agora classifica pelo USBSTOR `PROD_`.

### 10.2 Gatilho da página 51 é inalcançável neste hardware (2026-10-23)
Fontes físicas de raw (init 0xCFC378; tabelas .data 0x819B0C/0x819BCC = flash 0xC4633C/0xC463FC, 16×12 B + GPIO, só lidas pelo init):
- `/dev/kadc_ch1`: 0x45 ("back"), 0x25, 0x38 (modo 1 = duplo clique, sem 0x60);
- `/dev/key_onoff`: 0x37 ("onoff"), 0x47 ("power");
- `/dev/key_io`: 0x42 ("left"), 0x43 ("right").
Injetores sintéticos (0xCFE4AE/504/54C/5EC/784, 0xCFE720): 0x37, 0x80, 0x34, 0x48, 0x82, 0x83.
raw 0x21 só nasce das mensagens especiais 1/2 do gerenciador (ações 0x10/0x30, nunca 0x60/0x50), e só com `[0x68] == 0x5A`.
Logo 0x8D/0x8C nunca são gerados e o contador da página 51 nunca anda: **código morto de outro produto**. Isso explica os dois testes.
`update pc` só existe no shell, registrado junto com `/dev/uart2` (0xCFABB4 → 0xD3EAA4): exige UART.
Única entrada documentada independente da FIRM (smartlink_flash): **aparelho desligado, segurar a tecla de boot ao conectar o USB** → 301a:2800 "SMTLINK DEVICE 2.00"; a tecla varia por aparelho e é lida pela ROM (fora do dump).
Efeito colateral para o NOVA: o read_cb de fábrica nunca entrega LV_KEY_UP/DOWN/ENTER neste hardware (só LEFT/RIGHT, 0x81, 0xA0, 0x92); a UI NOVA usa UP/DOWN/ENTER → precisa remapear antes do 1º teste.
