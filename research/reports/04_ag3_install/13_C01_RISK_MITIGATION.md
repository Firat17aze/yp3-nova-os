# 13 — C-01: MITIGAÇÃO DE RISCO

Veredito: **OPEN — MITIGATION IMPROVED** (só no plano de software/processo; a recuperação física continua não demonstrada).

## 1. Mitigações comprovadas (offline)
- Pacote SD não toca a PSMP nem o bootloader/ptable (`14`, PROVEN_BINARY para as regiões; INFERRED para o bootloader quanto ao loop de escrita).
- Gate A-01 rejeita payload NOVA incompleto/corrompido (magic/len/CRC/byte) e preserva ABI (`10`); só protege o caso FIRM íntegra.
- Gerador recusa combinação com PSMP divergente (`ValueError: PSMP differs`, reproduzido pelo Codex).
- **Reduz a superfície de atualização necessária**: o protótipo A-08 (`06`) cabe no mesmo layout, sem mover regiões.

## 2. Mitigações propostas (não implementadas no aparelho)
- Validação prévia completa do pacote antes da escrita (CRC do arquivo inteiro e de cada região), executada no PC e registrada — reduz o risco de gravar um pacote ruim, **não** o de queda de energia.
- Minimizar a janela destrutiva: só gravar a partir do primeiro setor efetivamente diferente. *Limitação:* o atualizador stock é quem decide o intervalo (`parition_start` da ptable) — não controlável pelo pacote sem alterar o bootloader. Classe: INFERRED quanto à viabilidade.
- Procedimento operacional: bateria cheia + alimentação externa durante a atualização (reduz probabilidade, não elimina).
- Estratégia transacional (A/B) **não é viável** com 2 MiB e o layout atual: FIRM ≈1,6 MiB não cabe duas vezes.

## 3. Hipóteses ainda não verificadas
Modo "update from pc" aceita escrita e recupera; leitura/gravação SPI externa com SoC presente; part number e tensão da flash.

## 4. Evidências físicas necessárias (para alguém autorizado, fora desta operação)
Ver `SECURITY-C01/PHYSICAL_PREREQUISITES_CHECKLIST.md` — concordo com ele: identificar chip e tensão; leitura externa com hash igual a `readback_pre`; teste de apagar/restaurar um setor não crítico e reboot de fábrica; autorização explícita do usuário.

## 5. Riscos não mitigáveis offline
Queda de energia na janela de erase/gravação da FIRM. **C-01 permanece OPEN até existir comprovação independente do mecanismo de recuperação.** Não declaro o aparelho pronto para instalação.
