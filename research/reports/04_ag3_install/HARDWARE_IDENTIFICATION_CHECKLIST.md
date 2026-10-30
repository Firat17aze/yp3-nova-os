# HARDWARE IDENTIFICATION CHECKLIST (Etapas A e B)

Nenhuma etapa aqui escreve na flash. Cada item tem critério de aprovação. Qualquer item **FALHA → PARAR**.

## Dados conhecidos (não identificam o chip)

- READID proprietário via SmartLink: `85 14 85 14` (comando SPI emitido pela ROM desconhecido; **não** é JEDEC 0x9F).
- 0x85 = código Puya (inferência). Densidade 2 MiB (espelhamento do dump).
- **Modelo, sufixo de tensão e encapsulamento: DESCONHECIDOS.**

## A. Identificação visual (aparelho desligado, bateria desconectada)

| # | Item | Registro | Aprovação |
|---|---|---|---|
| A1 | Foto da placa frente/verso, luz difusa | arquivo + data | SoC, flash, bateria e conectores visíveis |
| A2 | Macro da flash, reta e a 30° | texto transcrito de **todas** as linhas | nome de peça completo legível (ex. `P25Q16xx` + sufixo) |
| A3 | Foto lateral | SOP-8 150/208 mil, TSSOP-8, WSON/USON-8, ou integrado no SoC/módulo | tipo determinado sem ambiguidade |
| A4 | Pino 1 | marca + orientação relativa ao SoC | marca visível |
| A5 | Espaço para garra / altura de vizinhos | medida em mm | garra encaixa sem tocar componentes |
| A6 | Conector de bateria | foto | desconexão possível sem ferramenta de solda |
| A7 | Pads UART/SPI/RESET próximos | foto + rótulos | registrar (útil para isolar SoC e para mecanismo 10) |
| A8 | Datasheet do part number exato | PDF, faixa VCC, pinagem, JEDEC ID esperado, comandos de SR | faixa VCC e JEDEC ID constam do datasheet |

Se a flash não for um chip separado (integrada no SoC/SiP) → **SPI externo DESCARTADO**; PARAR.

## Medida de VCC (única medida energizada)

| # | Item | Aprovação |
|---|---|---|
| A9 | Aparelho ligado normalmente; multímetro entre pino VCC e GND (pinos conforme datasheet, não presumidos) | leitura estável, sem curto, registrada com 2 casas |

## B. Compatibilidade elétrica do programador

Decisão (todas as condições da linha):

| Datasheet (A8) | VCC medido (A9) | Decisão |
|---|---|---|
| faixa 2,3/2,7–3,6 V | 3,0–3,4 V | programador **3,3 V** com I/O 3,3 V |
| faixa 1,65–2,0 V | 1,7–2,0 V | **somente** adaptador 1,8 V com conversão de nível nas linhas de dados |
| datasheet e medida discordam | — | **PARAR** |
| marcação ilegível ou VCC não medido | — | **PARAR** |

| # | Verificação do programador (sem chip conectado) | Aprovação |
|---|---|---|
| B1 | Modelo do programador e software com suporte ao part number | listado no software ou JEDEC ID suportado |
| B2 | Medir VCC de saída e nível alto de CS/CLK/MOSI | dentro da faixa decidida ±0,1 V; **CH341A "preto" sem modificação = proibido** |
| B3 | Encapsulamento ↔ garra/sonda | SOIC → garra SOIC-8; WSON → sondas pogo/dessoldagem (reavaliar risco) |
| B4 | Alimentação in-circuit | bateria fora, USB fora; plano para segurar SoC em reset ou isolar pino VCC se leituras divergirem |

**Não recomendar tensão antes de A2, A8 e A9 aprovados.**
