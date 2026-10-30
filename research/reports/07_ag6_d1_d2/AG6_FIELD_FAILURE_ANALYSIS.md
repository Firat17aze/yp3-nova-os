# AG6 — falha física em campo: análise por evidência

**Sintoma (relatado):** após gravar a AG6, selecionar "Gravador" **não abre nada** — nem
o Gravador stock, nem a NOVA. Diferente da AG5 (que abria o Gravador stock).

## 1. OBSERVADO (evidência física, readback 2026-10-24)
- Leitura não destrutiva do chip (SCSI pass-through, 2 passagens idênticas),
  SHA-256 `<sha256 of private full-chip dump>`.
- Chip == candidato AG6 em **toda a região executável** (`0x0..0x1FC088`); diferem só
  10.834 bytes a partir de `0x1FC088` (PSMP/config). **A AG6 está gravada como construída.**
  - `0xD0DD34 = 92 f0 1c fc` (bl Gate), `0x1A05F4 = 25 43 d0 00` (fallback=page24_init),
    Gate/NOVA/trailer presentes, `0x100DCE` stock.
- Lendo o **pool do Gate do próprio chip**: `magic=0x41564F4E`, `base=0x00DA4000`,
  `len=249332`, `crc_word=0x1EC8E137`, `entry=0x00DA4001`, `fallback=0x00D04325`.
  `crc16(payload do chip)=0xE137` == `crc_word` == trailer. **O Gate valida.**

## 2. INFERÊNCIA (sustentada, mas não observada em runtime)
Como o Gate valida nos bytes reais, em runtime ele toma o **caminho de sucesso**
(`bx nova_page_process`), **não** o fallback `page24_init`. Isso explica a ausência do
Gravador stock (o Gate corretamente não chama o construtor stock). A falha está
**depois do Gate**, dentro da NOVA — ainda **não** observada diretamente (ver §4).
Não se conclui "o Gate executou" só porque o stock não apareceu; a base é o
casamento de CRC/trailer acima, não o sintoma.

## 3. CAUSA DE PROJETO (demonstrável de port.c + desmontagem) — erro da AG6
`nova_page_process` foi **projetada como handler de *process* por-dispatch**:
`port.c` (cabeçalho e linha 603) — "replaces the bl page1_process/page10_process stub
of the stock page dispatcher, so it runs on the stock GUI task **once per dispatch**".
A AG6 a colocou no lugar do **`page24_init` (construtor, chamado UMA vez)**. Daí:

1. **Guarda de entrada pressupõe reentrância.** `nova_page_process` começa com
   `if (render_inflight || timer_iterator_inflight || st.busy) return;`. No modelo
   por-dispatch, uma chamada que desiste é seguida por outra. Como construtor
   one-shot, **se essa única chamada desistir, a NOVA nunca inicia** (`st.active=0`,
   sem `pump`), e não há Gravador stock de reserva → tela sem nada.
2. **`page24_process` stock roda sobre estado não inicializado.** `page24_init`
   (`0xD04324`) grava a struct de controle da página 24 (ptr ~`0x008238F9`:
   `from_page/event/ctrl_id/page=24` + `bl 0xD0D818/0xD0D880`). O `switch_page`
   marca a página atual = 24 **depois** do construtor. Com o construtor pulado, o
   despachante ainda roteia eventos da página 24 ao `page24_process` (`0xD04110`,
   via stub `0xD0F134` que a AG6 deixou stock), que lê essa struct **não inicializada**.
3. **Caminho de render é frágil entre duas instâncias LVGL / duas tasks.** A NOVA tem
   LVGL próprio (.bss em `0x86B000`); o `pump` é timer stock servido pela ViewTask e
   chama o `lv_timer_handler` da NOVA. O start roda na PreTask (via `switch_page`).
   Esse acoplamento não foi validado para o ponto de hook da AG6.

## 4. O que falta para fechar a causa exata
Distinguir, com observação real, entre: (a) `nova_page_process` desiste no guarda e não
inicia; (b) inicia mas o render/flush nunca ocorre; (c) falha/hardfault no bootstrap.
Isso exige um experimento físico — proposto abaixo, **mínimo e reversível**. Nenhuma
suíte sintética prova qual dos três ocorre no aparelho.

## 5. Experimento mínimo e reversível proposto (NÃO executado; sua decisão)
**Probe de estágio ("D1"):** imagem idêntica à AG6, exceto o **alvo de sucesso do Gate**,
que passa a apontar para um stub de ~15 instruções (na área livre junto ao Gate) que
**pinta o LCD com uma cor sólida** via a rotina de LCD do stock e **retorna** a
`0x00D0DD38` (mesmo retorno limpo). Fallback do Gate continua `page24_init`.
Restauração: `update_restore_stock.up` (já existe) devolve o stock.
Leitura do resultado após VOCÊ gravar:
- **Cor sólida na tela** → Gate válido + caminho de sucesso + flush do LCD **funcionam**;
  a falha está **dentro do bootstrap/UI da NOVA** (não no Gate/hook/LCD).
- **Gravador stock aparece** → em runtime o Gate caiu no fallback (contradiria o CRC
  estático; apontaria diferença de leitura/execução).
- **Nada (em branco)** → nem um LCD trivial sai no caminho de sucesso → aponta
  contexto de execução/ABI (ex.: PreTask) ou hardfault, não o bootstrap da UI.

Esse único probe separa falha-do-Gate × falha-de-bootstrap × falha-de-render.
Só depois do resultado faria sentido projetar a correção (não automaticamente uma AG7).
