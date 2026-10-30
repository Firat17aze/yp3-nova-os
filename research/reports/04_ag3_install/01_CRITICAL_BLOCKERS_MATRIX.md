# 01 — MATRIZ DE BLOQUEIOS CRÍTICOS

| ID | Estado inicial | Estado final (esta operação) | Classe | Síntese |
|---|---|---|---|---|
| A08-01 (guarda em `.bss`) | CONFIRMED | **CONFIRMED (AG2) + RESOLVIDO no protótipo** | PROVEN_BINARY + PROVEN_HOST | Guarda apagada por `crt_init` reproduzida por emulação; protótipo elimina `lvgl_busy` e põe estado em `.noinit` |
| A08-02 (inanição do `pump`) | CONFIRMED | **CONFIRMED (AG2) + RESOLVIDO no protótipo** | PROVEN_BINARY + PROVEN_HOST | `pump` 0 progresso com guardas stock ativos; protótipo remove as checagens de `pump` (ownership único) |
| A08 Bootstrap | BLOCKED | **PARTIAL_MITIGATION** | PROVEN_SOURCE + MODEL_ONLY | Sequência finita demonstrada; uma ação cross-task residual (inserção única do timer) guardada; resta prova física |
| A08 Premissa "uniprocessador" | assumida | **REFUTED** | PROVEN_BINARY | Dois contextos (0x4000000C) + mailbox HW (0x40070000); ViewTask é tarefa remota |
| A01 Trailer (complemento/entry) | FAIL | **RESOLVIDO (contrato esclarecido) + fix opcional** | PROVEN_BINARY | Campos redundantes ignorados por projeto (gate usa literais em FIRM); gate endurecido opcional detecta ambos |
| C-01 | OPEN | **OPEN — UNRESOLVED (mitigações propostas)** | — | Recuperação física não demonstrável offline; ver 12/13 |
| PSMP | INCONCLUSIVE | **INCONCLUSIVE — divergência explicada** | PROVEN_BINARY | 302 B diferem readback×histórico; pacote SD para antes da PSMP; ver 14 |
| Secundários (DATA/MEM/POWER/UX) | abertos | **recomendações priorizadas** | variado | ver 15 |

## Ordem de ataque (cumprida)
P0 A-08 (reprodução → arquitetura → protótipo → adversarial) → P1 A-01 + PSMP → P1 C-01 limites → P2 secundários. Checkpoints em `checkpoints/` e logs em `logs/`.

## O que impede OFFLINE_PASS da versão integrada
A candidata AG2 original permanece **OFFLINE_FAIL** (veredito do Codex preservado, não alterado retroativamente). O protótipo desta operação é **experimental** (EXPERIMENTAL_PASS em host + build ARM), não instalável e não submetido à auditoria independente — portanto não concede OFFLINE_PASS a ninguém.
