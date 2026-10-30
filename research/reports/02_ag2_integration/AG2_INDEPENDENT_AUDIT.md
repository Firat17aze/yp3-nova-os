# YP3 NOVA OS — auditoria independente AG2

**Veredito final: OFFLINE_FAIL.** Data: 24/10/2026, America/Sao_Paulo.

O laboratório existente foi reutilizado integralmente. Seus arquivos src/tests/originals/fixtures e entrypoint conferiram com o manifesto anterior antes e depois da execução. Nenhum teste original foi alterado para obter PASS. A candidata original e a exportação congelada terminaram sem alterações nos hashes conferidos. Não houve operação no MP3 nem geração de uma candidata de instalação.

## Resultado principal

A regressão histórica de r0 no gate está corrigida, e o bump A-02 recalcula CRC16 corretamente no código integrado real. As oito suítes host reproduziram **90.923 checks sem falhas**, inclusive os 137 do teclado. BT/FatFs passou 26/26, áudio/favoritos passou 69/69 e o build ARM independente reproduziu o conteúdo carregável da entrega.

A-08, entretanto, apresenta problemas verificáveis offline: a guarda volatile está dentro da BSS zerada durante a própria entrada; pump recusa execução durante as condições normais da callback stock. O critério de único proprietário também falhou. Dois critérios prévios de rejeição de trailer falharam e as contagens publicadas estão inconsistentes. Esses resultados impedem OFFLINE_PASS; não dependem de inferir recuperação ou uma corrida física observada.

## Recebimento, identidade e congelamento

Origem somente leitura: `<workspace>/YP3-NOVA-AG2-INTEGRATED`.

A declaração humana de conclusão foi corroborada por manifesto de entrega final e duas observações completas dos arquivos selecionados, com intervalo de dez segundos: **1.106 arquivos / 81.777.320 bytes, hashes idênticos**. Os **25 itens publicados** (12 relatórios/documentos, 7 artefatos e 6 patches) bateram tamanho/SHA-256. Esse manifesto do produtor não lista toda source, a imagem flash completa nem update.up; o manifesto independente cobre os arquivos selecionados, incluindo esses artefatos.

Não foi obtido lock de escrita nem uma confirmação direta do processo Antigravity. A estabilidade por hashes com declaração de conclusão é a evidência usada; não uma garantia de impossibilidade de escrita futura. Nova conferência após a auditoria encontrou zero mudanças.

Foram excluídos `.git`, caches, Ghidra/arquivos compactados de ferramentas e LVGL 8.1/8.3 não usados. A tentativa inicial de inventário encontrou um ZIP Ghidra de 569 MB e recusou copiá-lo; a exclusão foi então registrada. Não foram recopiados backups de vários gigabytes. O LVGL 8.0.2 C/H da candidata coincide integralmente com o vendor fixado no laboratório.

A release selecionada está preservada em `work/ag2_independent_20261024/release`; a API do pipeline exige fw/src/tests/tools na raiz, por isso source/ foi exportado para `work/ag2_independent_20261024/frozen`. Só nessa cópia foram acrescentados qa_profile.json, a referência readback prévia e FROZEN_QA.json, com proveniência explícita. O entrypoint recusa a árvore AG2 original e não foi contornado: recebeu a exportação separada conforme README/interface consultados antes da execução.

- Manifesto produtor SHA-256: `dc4d59a92c2a735a9cacae2996d829692ff2540d71cbb42f74a4cc08acfc28ab`.
- Manifesto da exportação congelada SHA-256: `9944c0b3c0dad9b2946bb18c8962bae3fa34438d5bc8ddde8776f7168a2aeedc`.
- Identidades e conferência final: `AG2_CANDIDATE_SHA256.json`.
- Procedência de execução e scripts: `work/ag2_independent_20261024/`.

## Build e dependências

A toolchain local compilou 149 unidades, linkou sem indefinidos e resolveu nova_key_translate_stock. Entry Thumb: **00DA4001**. Seções: text=249076 B, data=120 B, bss=15168 B e noinit=12 B. RAM utilizada=15300 B, até 0086EBC4, com 5180 B livres no perfil. Conteúdo XIP carregável=249196 B, compatível com os relatórios AG2.

As seções `.text` e `.data` são byte a byte idênticas à entrega, e os símbolos não apresentam diferenças. SHA-256 do conteúdo carregável independente, calculado em RAM: **a91a0f06d5438c2291fabce2e52f95ab4077ddae95c22562e8fd7337e7bde1c2**, igual ao nova_fw.bin fornecido. ELF independente: `19bb9baa910f3113a57cfd50795b574baf7f4261d442850d18befd52cfcd2c79`; ELF fornecido: `c25d7a6e384ecd214919c5015068d9b87bb3c2e8ae7cdff6b2154c349f7146c2`. A diferença global vem de seções de debug/path; não foi chamada divergência de firmware. MAP contém caminhos de objetos diferentes; layout, endereços e símbolos foram comparados, sem exigir igualdade textual do MAP.

Não foi executado Makefile/hook da candidata nem objcopy para emitir novo binário. O build usa o perfil existente; o Makefile coincide com ele. Patches cumulativo e sequência 01–05 aplicam limpos e reproduzem os arquivos tocados da fonte integrada. O 02 sozinho depende das interfaces de teclado/Bluetooth de 03/04, demonstrado em compilação ARM, sem dependência externa oculta na árvore completa.

## Referência histórica versus estado atual

A imagem fornecida preserva bootloader e PSMP do flash_run1 histórico (`<sha256 of private full-chip dump>`). Ela preserva o bootloader, mas difere em **302 bytes de PSMP** do readback_pre atual (`<sha256 of private full-chip dump>`). O pipeline, cujo perfil independente selecionou o readback atual, registra FAIL de preservação/diff; o gerador recusa essa combinação por PSMP diferente. Isso não é um defeito de recálculo de CRC A-02.

O teste A-02 real foi então executado adicionalmente com o stock histórico da imagem, explicitamente identificado: PASS, timestamp C3→C4 e CRC 31AD. O validador integrado teve 40 PASS nessa referência. Não se reescreveu a entrada congelada nem se apagaram os FAILs do primeiro perfil. O pacote SD existente encerra erase em 1E2000, antes de PSMP; portanto não se afirma que ele sobrescreva os 302 bytes. A divergência exige correção da declaração de proveniência/compatibilidade, principalmente para qualquer uso da imagem flash completa.

## Evidência, escopo e encerramento

Relatórios complementares: `AG2_TEST_RESULTS.md`, `AG2_A08_CRITICAL_REVIEW.md`, `AG2_17_FINDINGS_MATRIX.md` e `AG2_RELEASE_BLOCKERS.md`. JSONs preservam comandos, stdout/stderr, perfis, hashes, erros do harness, controles e resultados negativos. O resultado original do pipeline permanece `REPROVADO_OFFLINE`.

A-01: r0/SP/LR/r4..r11 e destinos corretos PASS; rejeição de complemento CRC e entry no trailer FAIL. Esses campos redundantes ignorados não causaram redirecionamento, porque o destino usado é um literal coberto por FIRM. A-02: fonte/bytes reais e mutantes confirmam a correção no alcance demonstrado. A-08: FAIL offline com segurança física ainda bloqueada. C-01: **aberto/BLOCKED**, sem validação por inferência host.

A contagem 91.996 não é reproduzível como total uniforme: a tabela soma 92.006, e o validador emitido tem 40, não 38 linhas PASS. Estados de interrupção não são assertions independentes ou simulação física.

Custo adicional externo: **R$ 0,00**. Nenhuma instalação de dependência, cobrança, upgrade ou compra de créditos; nenhuma modificação dos projetos originais ou workspaces de outros agentes; nenhum merge, USB/UART/SPI ou escrita/erase de firmware. Nenhuma autorização de instalação, mesmo se alguns itens forem aprovados offline. Execução encerrada após entrega, sem aguardar nem monitorar o Antigravity.


## Atualização prioritária: confirmação cruzada A-08 e proposta AG3

**A08-01 CONFIRMED; A08-02 CONFIRMED; A-08 continua FAIL offline.** A reprodução adicional executou instruções ARM inalteradas em Unicorn 2.1.4 já instalado: busy=1 após DA406A e busy=0 após o memset em DA407E. O pump real retornou antes de tick/UI nos três cenários de guardas ativos testados, coerentes com o callback do dispatcher stock. Não houve execução em hardware.

Os 14 hashes publicados do agente de segurança conferiram e o hash de port.c coincide com esta captura. A proposta Single-Owner concreta não foi aceita: cria timer LVGL na PreTask, não recupera estado residual inválido, inicia após cancelamento de página e publica ACTIVE após falha simulada de startup. Quatro contraexemplos novos falharam, com um controle favorável aprovado; um ponteiro .noinit inválido provocou access violation no modelo host, sem alegar fault físico.

A crítica completa e as classificações CONFIRMED/REFUTED/INCONCLUSIVE estão em `AG2_SINGLE_OWNER_PROPOSAL_REVIEW.md` e `work/ag2_independent_20261024/a08_security_followup/SECURITY_COMPARISON.json`. O princípio Single-Owner é plausível; o bootstrap, ownership de todas as chamadas, validação do controle, sincronização e rollback do sketch ainda não satisfazem a auditoria. C-01 permanece BLOCKED separado.
