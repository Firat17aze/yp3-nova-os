# NEXT PHYSICAL PREREQUISITES

Ordem obrigatória. Cada passo depende do anterior. Itens marcados **[AUT]** exigem autorização explícita do usuário.

| # | Pré-requisito | Evidência exigida | Estado |
|---|---|---|---|
| 1 | Fotos + transcrição da marcação + datasheet (Checklist A1–A8) | fotos, PDF, part number | **PENDENTE — próximo passo** |
| 2 | VCC medido (A9) e decisão de tensão concordante (B) | valor registrado | PENDENTE |
| 3 | Programador/garra compatíveis, I/O medido (B1–B4) | medidas sem chip | PENDENTE |
| 4 | **[AUT]** Etapa C: leitura externa (JEDEC, SR, 2 leituras) | logs + `.bin` | NÃO EXECUTADO |
| 5 | Etapa D: hashes iguais à referência | SHA-256 | NÃO EXECUTADO |
| 6 | **[AUT]** Etapa E: ensaio setor `0x1F0000` | readbacks + boot OK | BLOQUEADO |
| 7 | Correções de firmware dos outros agentes concluídas; imagem regenerada do backup mais recente; `validate_image.py` PASS; diff só ptable CRC + timestamp + stub + NOVA | relatórios dos outros agentes | fora deste escopo |
| 8 | **[AUT]** Etapa F: primeiro ciclo real muda→restaura (pode coincidir com a instalação por SPI, risco aceito explicitamente) | leituras completas | BLOQUEADO |
| 9 | Bateria carregada, plano de interrupção escrito, restauração revisada a seco | checklist | PENDENTE |

## Condições que hoje impedem o primeiro flash

1. Chip sem identificação (modelo, tensão, encapsulamento).
2. Nenhum caminho de escrita independente da FIRM comprovado (SPI e ROM não testados).
3. Fallback automático para modo USB não comprovado.
4. Firmware NOVA com defeitos abertos (auditoria) — tratado por outros agentes.
5. C-01 sem correção estrutural.

## Evidência mínima para autorizar um teste experimental de instalação

- Passos 1–6 aprovados **e** passo 7 concluído.
- Instalação preferencialmente **pelo SPI, por setores** (evita o erase-tudo do `sd_update`). Usar `update.up` pelo SD só se a mitigação F estiver comprovada.
- Risco residual aceito por escrito: dano elétrico e C-01 estrutural permanecem.

## Opcional (reduz incerteza, não é pré-requisito)

- **[AUT]** Localizar pads UART e provar o modo ROM via `update pc` com FIRM íntegra (identidade USB e protocolo). Não prova entrada ROM com FIRM inválida.
- Não testar teclas aleatórias nem comandos de escrita ROM.

**Parada:** esta missão termina no passo 1. Nada além disso sem as fotos/medidas e nova autorização.
