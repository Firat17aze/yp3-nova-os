# 07 — A-08: VALIDAÇÃO ADVERSARIAL

Harness: `tests/test_a08_prototype.c` — transcrição 1:1 das quatro funções do protótipo + motor determinístico de duas tarefas (PreTask contexto 0 / ViewTask contexto 2) com preempção nos limites de chamada LVGL/stock. Classe: **MODEL_ONLY** do contrato (o ARM prova a tradução; a prova física é de bancada). Logs: `logs/t_build.txt`; binários em `build/t_*.exe`.

## Invariantes verificados
- **INV_OWNER**: `lv_init`/registro/UI/teardown só na ViewTask (a inserção única do timer é a exceção sancionada).
- **INV_EXCL**: nunca dois contextos dentro do LVGL no mesmo instante modelado.
- **INV_LIVE**: em ACTIVE, `pump` alcança `lv_timer_handler` (sem inanição).
- **INV_PAGE**: ACTIVE nunca publicado com página stock ≠ 10.
- **INV_UAF**: nenhuma chamada toca buffers após o teardown liberá-los.

## Cenários (baseline, exit 0, "failures = 0")
A boot→entrada→pump progride · B saída→park→retorno stock→reentrada · C cancelamento no bootstrap · D `start()` falha→park sem heap · E inserção enquanto a ViewTask itera (gate adia, sem colisão) · F `.noinit` residual com ponteiro selvagem (rejeitado sem deref).

## Mutações adversariais — todas DETECTADAS
Cada mutante é compilado com `-D<nome>`; o harness exige que a regressão seja detectada (exit 0 = "regression detected = YES"). Resultado:

| Mutação (`-D`) | Regressão injetada | Invariante que dispara | Detectada |
|---|---|---|---|
| `MUT_INFLIGHT_GUARD` | reintroduz `if(render||timer) return;` no `pump` (AG2) | INV_LIVE (0 progresso) | **YES** |
| `MUT_PRETASK_START` | PreTask faz `crt_init`+`start` (AG2) | INV_OWNER (LVGL na PreTask) | **YES** |
| `MUT_NO_CANCEL_CHECK` | remove a checagem de página no `startup` | INV_PAGE (ACTIVE na página errada) | **YES** |
| `MUT_SKIP_VALIDATION` | pula validação do `.noinit` | ponteiro residual não rejeitado | **YES** |
| `MUT_UNGUARDED_INSERT` | remove o gate da inserção | INV_EXCL (inserção durante o handler) | **YES** |

Baseline: `[baseline] failures = 0` (exit 0). Mutantes: 5/5 `[mutant] regression detected = YES` (exit 0). Comando:
```
gcc -O1 -Wall -Wextra -o build/t_base.exe tests/test_a08_prototype.c && ./build/t_base.exe
for M in MUT_INFLIGHT_GUARD MUT_PRETASK_START MUT_NO_CANCEL_CHECK MUT_SKIP_VALIDATION MUT_UNGUARDED_INSERT; \
  do gcc -O1 -D$M -o build/t_$M.exe tests/test_a08_prototype.c && ./build/t_$M.exe; done
```

## Mutante que NÃO falha — e por quê (auto-crítica)
Testei mover o estado para `.bss` (zerado por `crt_init`). No design Single-Owner isso **não** produz falha detectável, porque `crt_init` e `start` rodam no mesmo contexto dono (ViewTask) e `ACTIVE` só é publicado após `start()` — não há janela em que outro contexto veja "ativo mas não pronto". Ou seja, a robustez de A08-01 vem do **ownership**, não da seção de memória. Mantenho o estado em `.noinit` apenas pela detecção de reset quente/resíduo, e **registro honestamente** que esse mutante não é uma regressão válida para este design (não o conto entre os detectados). Isso é um ponto onde fui mais crítico com a minha própria proposta do que com a AG2.

## Limitações da validação (declaradas)
- O motor host modela "quem-roda-o-quê" e ownership/estado; não modela renderização LVGL nem o RTOS físico. "Interleaving determinístico ≠ RTOS físico" e "simulador Windows ≠ SL6801" — não se afirma o contrário.
- INV_EXCL/INV_LIVE provam o contrato; a ausência de corrida na inserção sob dois núcleos reais continua INFERRED (bancada).
