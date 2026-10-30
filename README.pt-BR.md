# YP3 NOVA OS — introdução em português

> [!WARNING]
> **Pesquisa experimental de firmware — não está pronta para uso.
> Desenvolvimento em pausa. Contribuições são bem-vindas.**
> Instalar qualquer coisa derivada deste repositório altera o firmware do
> aparelho e pode inutilizá-lo. Nenhum método de recuperação de um aparelho
> que não liga foi comprovado. Leia o [SECURITY.md](SECURITY.md) (em inglês)
> antes de tudo.

A documentação técnica completa está em inglês, para alcançar mais gente.
Esta página resume o projeto para quem prefere começar em português.

## O que é

Tocadores de MP3 baratos baseados no SoC **Smartlink SL6801** (ARMv7-M,
flash SPI NOR de 2 MiB, tela SPI de 128×160) vêm com um firmware fechado e
uma interface limitada. O **NOVA** é uma tentativa de rodar uma nova
interface de tocador de música, feita com [LVGL](https://lvgl.io), **dentro**
do firmware original, reaproveitando os drivers, o sistema de arquivos, o
banco de músicas, o decodificador de áudio e o Bluetooth do próprio aparelho.

O aparelho estudado roda o firmware original **YP3 2.0.43**. Todos os
endereços do firmware original usados aqui valem só para essa versão.

O nome "OS" ficou do início do projeto: o NOVA **não** é um sistema
operacional completo.

## Estado atual

* A interface NOVA **chegou a aparecer** na tela do aparelho real (primeiro
  quadro, tela "Músicas").
* **Nenhuma tecla** produziu resposta visível.
* O aparelho **reinicia sozinho cerca de 5 segundos** depois de entrar no NOVA
  e volta para a tela inicial original. A causa não foi confirmada; há
  hipóteses concorrentes.
* Áudio, Bluetooth, favoritos e equalizador estão escritos, mas **nunca foram
  testados** no aparelho.
* Uma última versão ("AG7 Hotfix Final v2") foi gerada e pode ser
  reproduzida bit a bit a partir deste repositório, mas **nunca foi instalada**.

Detalhes, o SHA-256 da última versão testada e por onde começar:
[docs/CURRENT_STATUS.md](docs/CURRENT_STATUS.md).

## Como funciona, em uma frase

Uma única instrução do firmware original (a chamada que monta a tela do
"Gravador") é desviada para um pequeno "Gate" que confere a integridade do
NOVA e, se estiver tudo certo, inicia uma segunda instância de LVGL que
desenha pela própria rotina de LCD do aparelho; se algo não bater, abre o
Gravador original. Mais em
[docs/architecture/ARCHITECTURE.md](docs/architecture/ARCHITECTURE.md).

## Histórico resumido

| Versão | Resultado no aparelho |
|---|---|
| AG3 | Gravador original abriu; o desvio estava na página errada (10 em vez de 24) |
| AG4 | Gravador original travou; reinício após ~10 s |
| AG5 | Gravador original abriu; o desvio estava num diálogo de erro, fora do caminho normal |
| AG6 | Ao escolher "Gravador", nada abria |
| D1 | Teste mínimo: tela azul sólida — primeira escrita própria no LCD |
| D2 | Teste de timer: tela vermelha permanente (sem o verde esperado) |
| AG7 | Primeira interface NOVA na tela, com listras pretas; teclas sem resposta; reinício |
| AG7 Hotfix | Interface estática em "Músicas", sem listras; teclas sem resposta; reinício em ~5 s |
| AG7 Hotfix Final v2 | gerada, **não testada** |

As falhas foram mantidas de propósito: são a parte mais útil do registro.
História completa (em inglês): [docs/history/DEVELOPMENT_HISTORY.md](docs/history/DEVELOPMENT_HISTORY.md).
Os relatórios originais, muitos em português, estão em
[research/reports/](research/reports/) (com dados pessoais removidos).

## Compilar e testar

```text
git clone --recurse-submodules https://github.com/victormrreis/yp3-nova-os.git
cd yp3-nova-os
python tests/run_host_tests.py          # testes no PC, com dados fictícios
python tools/host/build_firmware.py     # payload ARM (arm-none-eabi-gcc 14.2.Rel1)
```

Gerar um pacote instalável exige um dump da flash do **seu próprio**
aparelho; nenhum firmware original é distribuído aqui. Guia completo:
[docs/getting-started/BUILDING.md](docs/getting-started/BUILDING.md).

## Riscos

* O aparelho pode travar, reiniciar em ciclo, corromper o firmware ou não
  ligar mais.
* Validações offline não garantem funcionamento físico: todas as versões que
  falharam tinham passado nelas.
* Voltar para a tela inicial original depois de um reinício **não** significa
  que o firmware original foi restaurado.
* Faça backup do cartão e da flash antes de qualquer coisa.

## Como participar

Issues, melhorias de documentação (inclusive traduções), análises do firmware
e correções são bem-vindas — veja [CONTRIBUTING.md](CONTRIBUTING.md) e o
[roadmap](ROADMAP.md). Escreva em inglês ou português. O projeto está em
pausa, não abandonado: revisões podem demorar.

## Licença

Código: MIT ([LICENSE](LICENSE)). Documentação e capturas: CC BY 4.0
([LICENSE-DOCS](LICENSE-DOCS)). Componentes de terceiros:
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
