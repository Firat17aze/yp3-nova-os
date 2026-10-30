# 03 — A-08: PROVA DE BOOTSTRAP LVGL

Critério da operação: exibir a cadeia finita
`EVENTO STOCK → SOLICITAÇÃO → AGENDAMENTO COMPROVADO → CONTEXTO PROPRIETÁRIO → CRT SEGURO → LVGL INIT → TIMER/LOOP → UI ATIVA`.

## O problema de bootstrap, com precisão
O único ponto onde código NOVA pode rodar na ViewTask é um callback na lista de timers LVGL stock (`_lv_timer_ll`), que a ViewTask percorre todo ciclo em `0xD590B4`. Para estar na lista, o timer precisa ser **inserido**; a inserção muta uma estrutura de propriedade da ViewTask. Essa é a única dependência cross-task irredutível.

Investiguei (PROVEN_BINARY) se existe um canal alternativo para "rodar função NOVA na ViewTask" sem inserir na lista:
1. Fila RTOS da ViewTask (`desc+0x28`, recv `0xD7DADE`; a ViewTask drena em `0xCF8286`→`0x80DA06`) — existe e carrega callbacks (`0x80D93E: ldrd r3,_; blx r3`), mas os remetentes conhecidos postam **mensagens stock** (28 B, tipo via `0xD234AC`→`0x80D91C`) despachadas por `0xD242B4`, cujo roteamento só alcança código NOVA através do dispatcher de páginas — que roda na **PreTask**. 
2. "View job ring" `0x81BBC0+8` (`post 0xCF83E4`, drena `0xCF8444`, executor `0xD23E50`): os jobs são objetos de **mensagem stock** interpretados por tipo, não callbacks NOVA arbitrários.

Conclusão (honesta): **não há primitiva comprovada de "execute esta função NOVA na ViewTask" acessível por software sem (a) inserir na lista de timers a partir da PreTask, ou (b) forjar uma mensagem stock cujo despacho alcance a NOVA — o que só ocorre via dispatcher na PreTask.** Portanto a inserção única do timer é a ação mínima necessária.

## Cadeia demonstrada (arquitetura escolhida)
| Etapa | Mecanismo | Classe |
|---|---|---|
| EVENTO STOCK | usuário entra na página 10 (Recorder); dispatcher `0xD0ED0C` chama o stub ganchado `0xD0F0E6`→`nova_page_process` na **PreTask** | PROVEN_BINARY |
| SOLICITAÇÃO | `nova_page_process` arma `st.state=PENDING_START` (strb de 8 bits em `.noinit`) e **não toca em LVGL além da inserção** | PROVEN_SOURCE |
| AGENDAMENTO COMPROVADO | uma única `sl_lv_timer_create(pump,20,NULL)` (`0xD59020`, head-prepend) inserindo `pump` na lista stock, **guardada** por `already_running`/`timer_act` ambos zero (ViewTask fora do handler) + `DMB` | PROVEN_BINARY (API) + INFERRED (ausência de corrida sob a guarda) |
| CONTEXTO PROPRIETÁRIO | ViewTask (contexto 2) executa `0xD590B4` que chama `pump` | PROVEN_BINARY |
| CRT SEGURO | `pump` detecta `PENDING_START` e chama `crt_init()` **na ViewTask**; `st` em `.noinit` sobrevive ao `memset(.bss)` | PROVEN_SOURCE + PROVEN_BINARY (seção `.noinit`) |
| LVGL INIT | `start()` (lv_init/register/lib_open/ui) roda **só na ViewTask** | PROVEN_SOURCE |
| TIMER/LOOP | `pump` a cada 20 ms, **sem** as checagens `render_inflight/timer_iterator_inflight` (pois a ViewTask é a única dona) | PROVEN_SOURCE + PROVEN_HOST (não há inanição) |
| UI ATIVA | `st.state=ACTIVE` publicado **na ViewTask**, após `start()` ok e com página ainda = 10 | PROVEN_SOURCE |

Não há dependência circular: a PreTask só **insere** o timer (não inicializa LVGL); toda a inicialização ocorre depois, na ViewTask, disparada pelo `pump` que esse timer passa a invocar.

## Prova de que `pump()` progride (resposta à Questão 3)
`tests/test_a08_prototype.c` (host, baseline exit 0): no estado ACTIVE o `pump` alcança `lv_timer_handler` (INV_LIVE) em todos os ticks; o mutante `MUT_INFLIGHT_GUARD` (reintroduz as checagens da AG2) é **detectado** (0 progresso). No ARM, o `pump` do protótipo não contém mais as leituras de `0x823E9D`/`0x81D2D0` no caminho ACTIVE (conferível no `objdump`).

## Resíduo honesto (não comprovável offline)
A guarda da inserção (`already_running||timer_act`) é uma leitura seguida de escrita na lista: em um único núcleo com PreTask ≥ ViewTask isso é benigno; em **dois núcleos** há uma janela TOCTOU de uma-vez. Mitigações já no protótipo: a guarda + `DMB ish` após a publicação do nó. O fechamento definitivo exige instrumentação de bancada (ver `VALIDATION_REQUIREMENTS` herdado e `18_INDEPENDENT_CODEX_QA_REQUIREMENTS.md`). Classe do resíduo: INFERRED.
