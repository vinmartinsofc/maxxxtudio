# MaXXXtudio — Especificação, Estado Atual e Plano

> **Documento mestre para Spec-Driven Development (SDD).**
> Pensado para ser entregue a *qualquer* modelo de IA (ou pessoa) que vá continuar o projeto **sem ter visto a conversa original**.
> Tudo que importa está aqui: objetivo, restrições, arquitetura, o que já existe, o que falta, e tarefas com critérios de aceite.
> Salve como `docs/MAXXXTUDIO_SPEC.md` na raiz do repositório e mantenha-o atualizado (ver §0.3).

- **Versão do documento:** 1.69 (editor de áudio MVP finalizado)
- **⚠️ Ordem de trabalho vigente:** fila de pendências do usuário no §4.3. O documento `PLANO_DE_ACAO_FASE_4.md`, citado em versões antigas, não está presente no repositório. O §4.3 prevalece sobre o roadmap legado do §14.
- **Código-fonte:** ~4.800 linhas de C++20 (core + app + testes)
- **Idioma da conversa com o dono do projeto:** Português (Brasil)

---

## 0. Como usar este documento

### 0.1 Fluxo SDD (obrigatório para cada tarefa)

1. **Ler** a próxima tarefa aberta em §4.3; consultar §14 somente para contexto arquitetural legado.
2. **Ler** as seções de arquitetura (§5–§7) e as regras de tempo real (§10) relevantes.
3. **Escrever os testes primeiro** quando a lógica couber no `core/` (ver §11).
4. **Implementar** com o menor diff possível; não refatorar o que não faz parte da tarefa.
5. **Compilar e rodar os testes** (§3). Nunca declarar "pronto" sem compilar.
6. **Atualizar este documento:** ajustar o status em §4.3 e na matriz §4; atualizar o changelog.
7. **Entregar** o diff (ou um `.zip`), explicando em linguagem simples o que mudou e **o que não foi testado**.

### 0.2 Regras de ouro para quem for implementar

- **Honestidade sobre testes:** diga explicitamente o que foi verificado (compilou? testes passaram? rodou a UI?) e o que **não** foi (som real, plugins reais).
- **Não invente APIs do JUCE.** A versão fixada é **JUCE 8.0.15**. Confira a assinatura no código-fonte em `build/_deps/juce-src/modules/` antes de usar.
- **O thread de áudio é sagrado** (§10): nada de alocação, locks bloqueantes, I/O nem `std::function` pesado dentro de `processBlock`.
- **Lógica musical pura vai no `core/`** (sem JUCE, testável). A UI e o áudio ficam em `app/`.
- **Sem acentos** em nomes de arquivos, pastas e **nomes de testes Catch2** (quebra o `ctest` no Windows).

### 0.3 Manutenção deste arquivo

Ao concluir uma tarefa: troque `- [ ]` por `- [x]` em §14, atualize a matriz de §4 e adicione uma linha ao **Changelog** (§17). Se descobrir um bug/pegadinha nova, registre em §12 ou §13.

### 0.4 Prompt de abertura para colar em outro modelo

```text
Você vai continuar o desenvolvimento do "MaXXXtudio", um DAW open source em C++20 + JUCE 8 + CMake,
com fluxos familiares a usuários de DAWs, identidade e interface próprias (somente Arrangement View). O documento docs/MAXXXTUDIO_SPEC.md é a fonte
da verdade: leia-o inteiro antes de qualquer coisa. Siga o fluxo SDD da seção 0.1.
Trabalhe UMA tarefa por vez, começando pela primeira pendência aberta em §4.3, a menos que o dono indique outra.
Responda em português (Brasil), em linguagem simples: o dono está aprendendo C++ (vem de Java/OOP).
Dê comandos exatos de terminal (Windows PowerShell). Diga sempre o que foi e o que NÃO foi testado.
Antes de codar, me mostre um plano curto (arquivos que vai tocar + testes que vai escrever).
```

---

## 1. Visão, objetivos e restrições

### 1.1 O que é

**MaXXXtudio** é um DAW (Digital Audio Workstation) minimalista, gratuito e open source, focado em **produção MIDI com instrumentos/efeitos VST3 de terceiros**. Tem **interface, identidade visual e implementação próprias** e adota convenções familiares de DAWs de produção. O Ableton Live 10/11 pode servir como referência pontual para verificar comportamentos funcionais, sem objetivo de reproduzir sua apresentação visual ou seus materiais.

### 1.2 Por que existe

O dono do projeto produz música há 13+ anos no Ableton Live e estuda programação. Quer **um único ambiente** para produzir e desenvolver, com um DAW **que ele controle** (código aberto, sem dependência de software proprietário). O projeto também serve como **peça de portfólio** (projeto real, usado no dia a dia, com testes e arquitetura limpa — não um protótipo descartável).

### 1.3 Escopo — o que o dono realmente usa (e portanto é prioridade)

- **Somente Arrangement View** (nunca usa Session View).
- **Piano roll** com: inserção/edição de notas, atalhos consistentes e navegação fácil; convenções conhecidas podem ser adotadas quando fizerem sentido, sem exigir equivalência exata com outro produto.
- **Técnica de escala:** escolher a escala/campo harmônico, **Fold** para mostrar só as linhas da escala, destaque das notas da escala. (Foi elogiada como "espetacular": **preservar**.)
- **Hospedar plugins VST3 de terceiros** (instrumentos e efeitos). **Não usa** sons, bibliotecas, instrumentos ou efeitos nativos do Live.
- Várias trilhas, vários plugins por trilha, mixer básico.

### 1.4 Não-objetivos (por enquanto)

Session View, instrumentos/efeitos nativos, Max for Live, warping/time-stretch de áudio, gravação de áudio, gravação de automação em tempo real, VST2, AU, CLAP, suporte a macOS (o código é portável, mas **não é testado** lá).

### 1.5 Restrições

| Tema | Regra |
|---|---|
| Linguagem | C++20, CMake ≥ 3.22 |
| Framework | JUCE **8.0.15** (fixado em `CMakeLists.txt`) + Catch2 **v3.16.1** |
| Plataforma-alvo | **Windows 10/11 (MSVC, Visual Studio 2026)** primeiro; Linux compila e roda (usado para verificação automatizada) |
| Custo | O projeto deve ser compilável **só com ferramentas gratuitas** |
| Legal | Ver §16. Implementação, interface e identidade próprias; observar direitos autorais, marcas e licenças de terceiros |
| UI | Tema próprio, escuro, **cinza grafite (não preto puro)**. Hoje `app/Theme.h` usa uma paleta provisória (acento verde-água); a paleta oficial está em §19 e deve substituí-la (tarefa V2) |

---

## 2. Contexto do dono do projeto (para adequar a comunicação)

- Apelido: **rjc**. Fala português (Brasil); entende inglês técnico.
- Vem de **Java / POO**; **não conhece C++** — explique conceitos novos quando aparecerem e evite jargão sem definição.
- Trabalha no **Windows** (PowerShell). Já tem Visual Studio 2026 Community com a carga "Desenvolvimento para desktop com C++".
- Prefere receber **o projeto completo como `.zip`** para sobrescrever a pasta, com instruções exatas de build.
- Dá feedback em listas curtas após testar; valorize **usabilidade** e consistência dos comportamentos funcionais.
- Cuida **pessoalmente da identidade visual**: o ícone usa o monograma `MX` e um teclado MIDI frontal, centralizado, com fundo escuro e acento ciano; a imagem fornecida é referência de estilo, não deve ser recortada como fotografia.
- Tem acesso ao **Ableton Live** instalado, então pode conferir comportamentos funcionais duvidosos por conta própria — quando houver ambiguidade, peça para ele testar e relatar; não reproduza a interface nem materiais do produto.
- Possui uma cópia pessoal do **manual do Live 12** (mesmo com nome de arquivo "live11"). Pode consultá-la como referência funcional, sem copiar conteúdo para o projeto; diferenças em relação ao Live 10/11 devem ser confirmadas com o dono.
- Tem uso limitado de modelos de IA (limites de uso), por isso este documento existe: **cada sessão deve render o máximo possível** — seja objetivo, entregue incrementos compiláveis.

---

## 3. Ambiente, build e verificação

### 3.1 Windows (ambiente do dono)

Abrir **Developer PowerShell for VS** (menu Iniciar). O CMake do MSYS2/UCRT64 **não serve**.

```powershell
cd C:\path\to\maxxxtudio                # raiz do repositório (a pasta com CMakeLists.txt)
Remove-Item -Recurse -Force build            # só quando a estrutura de CMake/grafo mudou
cmake -S . -B build -G "Visual Studio 18 2026"
cmake --build build --config Release
.\build\tests\Release\roll_tests.exe          # testes do core
ctest --test-dir build -C Release             # (opcional)
.\build\app\MaXXXtudio_artefacts\Release\"MaXXXtudio.exe"
```

- Primeiro build baixa JUCE e Catch2 (alguns minutos).
- Se o gerador não for reconhecido: `cmake --help` e usar o nome exato listado em "Visual Studio ...".
- O produto é **MaXXXtudio**; execute os comandos na raiz do repositório.

### 3.2 Linux (usado para verificação automatizada)

```bash
sudo apt install build-essential cmake ninja-build pkg-config libasound2-dev libfreetype-dev \
  libfontconfig1-dev libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxext-dev libgl1-mesa-dev
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build -j2          # JUCE usa MUITA RAM: -j8 mata o compilador (OOM). Use -j2.
./build/tests/roll_tests
```

Opções úteis do CMake: `-DROLL_BUILD_APP=OFF` (só core + testes, build em segundos), `-DROLL_BUILD_TESTS=OFF`.

### 3.3 Verificação visual headless (sem monitor)

Útil para um agente de IA validar a UI:

```bash
apt install xvfb imagemagick xdotool
Xvfb :77 -screen 0 1500x900x24 &            # em processo separado (use setsid)
DISPLAY=:77 "build/app/MaXXXtudio_artefacts/Release/MaXXXtudio" &
DISPLAY=:77 import -window root shot.png    # captura
DISPLAY=:77 xdotool mousemove X Y click --repeat 2 --delay 90 1   # duplo clique
```

**Pegadinhas dessa técnica:**
- Se a captura for **reduzida** ao ser exibida (ex.: 1500x900 → 1400x840), as coordenadas lidas na imagem precisam ser **multiplicadas pelo fator de escala** antes de ir ao `xdotool`. (Já causou falsos "bugs" de clique.)
- Sem gerenciador de janelas não há barra de título; sem placa de som aparece `ALSA lib ... seq_hw` (inofensivo).
- Processo de build em segundo plano com `nohup ... &` pode morrer junto com o shell; use `setsid`.
- **Nunca** use `pkill -f "MaXXXtudio"` dentro do mesmo comando de shell (o padrão casa com a própria linha de comando); use `pkill -x`.
- **O ambiente de verificação não tem placa de som nem plugins VST3**: áudio e hospedagem real **não podem ser testados** lá.

---

## 4. Estado atual (matriz de funcionalidades)

Legenda: ✅ implementado e verificado (compila + comportamento visto) · 🟡 implementado mas **não verificado com áudio/plugins reais** · ⬜ não implementado

### 4.1 Núcleo (`core/`, testado automaticamente)

| Funcionalidade | Estado |
|---|---|
| Modelo `Note` / `Clip` com ids estáveis | ✅ |
| Regra de sobreposição de notas do Live (`Clip::resolveOverlaps`) | ✅ |
| Escalas (9 modos) e `Scale::contains` | ✅ |
| Desfazer/refazer por snapshot **das notas de um clip** (`History`) | ✅ |
| Relógio de transporte com loop (`TransportClock`) | ✅ |
| Gerador de eventos MIDI por trilha com note-off correto (`Sequencer`) | ✅ |
| Arranjo: `Track`, `Placement`, `flatten()`, anti-sobreposição de clips | ✅ |
| **Assume compasso 4/4 fixo** (1 compasso = 4 beats) | ⚠️ limitação |

### 4.2 Aplicação (`app/`)

| Área                  | Funcionalidade                                                                                                                                                                                                                                                                                                                                           | Estado                                                                                                                                               |
| --------------------- | -------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | ---------------------------------------------------------------------------------------------------------------------------------------------------- |
| Plugins               | Scan automático VST3 em segundo plano + lista persistida em XML                                                                                                                                                                                                                                                                                          | ✅ (lista) / 🟡 (scan em Windows real)                                                                                                                |
| Plugins               | Navegador com busca e filtros Todos/Instrumentos/Efeitos/Favoritos; Favoritos agrupa plugins por cor; estrela e menu de contexto gerenciam favoritos persistidos; duplo clique carrega                                                                                                                                                                   | ✅ UI / 🟡 carregamento e QA manual                                                                                                                   |
| Plugins               | Cadeia por trilha (1 instrumento + N efeitos), UI do plugin em janela (minimizar+fechar; janelas permanecem à frente enquanto o app está ativo)                                                                                                                                                                                                          | 🟡                                                                                                                                                   |
| Plugins               | Favoritos de plugins                                                                                                                                                                                                                                                                                                                                     | Implementado: estrela/menu de contexto, categorias por cor e persistência por identificador VST3; falta QA manual                                    |
| Arranjo               | Cores customizáveis para trilhas MIDI/áudio e Master                                                                                                                                                                                                                                                                                                     | Implementado: paleta nos menus dos cabeçalhos, cor salva no `.std`, undo/redo e clips acompanham a trilha; falta QA manual                           |
| Plugins               | Host e scan VST3                                                                                                                                                                                                                                                                                                                                         | ✅                                                                                                                                                    |
| Plugins               | Pastas de busca customizadas VST3, persistidas e editáveis pelo navegador                                                                                                                                                                                                                                                                                | 🟡                                                                                                                                                   |
| Áudio                 | Grafo (`AudioProcessorGraph`): TrackSource → dispositivos → TrackMixer → saída                                                                                                                                                                                                                                                                           | 🟡                                                                                                                                                   |
| Sampler               | Drum Rack com 15 pads mapeados às teclas A/W/S/E/D/F/T/G/Y/H/U/J/K/O/L; arrastar samples do navegador/favoritos e arrastar o card nativo para um canal MIDI; feedback visual dos pads, Delete limpa somente o selecionado, undo/redo e confirmação para limpar o rack; Espaço controla play/pause/resume do Arrangement mesmo com a janela do rack ativa | 🟡 (build/testes; faltam slicing, envelopes ADSR, cadeias de dispositivos por pad e QA manual)                                                       |
| Áudio                 | O primeiro sample com BPM estimado define o BPM do projeto; samples posteriores mantêm o BPM master e são sincronizados pelo Warp. O editor também oferece Auto-Warp manual com o BPM estimado                                                                                                                                                           | 🟡 (BPM, marcadores, fades e Re-Pitch implementados; modos de time-stretch usam transposição independente em MVP)                                    |
| Arranjo               | Follow alternável por `Ctrl+Shift+F`; durante o playback, o Arrangement acompanha o playhead quando ele alcança a borda visível                                                                                                                                                                                                                          | Implementado; inicia desligado                                                                                                                       |
| Áudio                 | Mixer por trilha: volume, pan, mute, medidor; Solo exclusivo, por seleção múltipla e Ctrl+clique aditivo                                                                                                                                                                                                                                                 | 🟡 (build/testes; falta validação manual na UI)                                                                                                      |
| Áudio                 | Grupos planos como barramentos reais: faixas-filhas → mixer/efeitos do grupo → Master ou Ext. Out; Solo respeita grupo e filhos                                                                                                                                                                                                                          | 🟡 (build/testes; falta validação manual com plugins)                                                                                                |
| Automação             | Modo `A`, escolha de volume/pan/mute ou parâmetro VST3 por slot, edição de breakpoints no Arrangement, atualização dos controles de mixer durante playback e persistência `.std`                                                                                                                                                                         | Implementado; falta QA manual com plugins reais                                                                                                      |
| Arranjo               | Selecionar múltiplas faixas com Shift/Ctrl+clique, com destaque visual                                                                                                                                                                                                                                                                                   | Shift-clique seleciona o intervalo entre a âncora e a faixa clicada; Ctrl/Cmd-clique continua aditivo. Build/testes passaram; falta QA manual na UI. |
| Arranjo               | Excluir simultaneamente as faixas selecionadas e identificar visualmente faixas-filhas de grupo                                                                                                                                                                                                                                                          | Delete/Backspace remove todas as faixas selecionadas; o conector colorido indica a relação com o grupo. O projeto mantém ao menos uma faixa.         |
| Arranjo               | Clique seleciona o clip inteiro; arrastar seleção múltipla MIDI/áudio move o conjunto, Ctrl+arrastar copia                                                                                                                                                                                                                                               | Prévia mostra todos os destinos; posições relativas são preservadas e regiões ocupadas são substituídas. Falta QA manual na UI.                      |
| Arranjo               | Agrupar seleção com Ctrl+G e desagrupar com Ctrl+Shift+G; menu de contexto; grupos sem clips e sem nesting                                                                                                                                                                                                                                               | 🟡                                                                                                                                                   |
| Arranjo               | Duplicar faixa MIDI/áudio com clips, mixer e cadeia de plugins, via Ctrl+D sem clip selecionado ou menu de contexto                                                                                                                                                                                                                                      | 🟡 (build/testes; falta validação manual com VST3)                                                                                                   |
| Transporte            | Play/Pause (Espaço), inicia no começo do clip inteiro selecionado, no ponto clicado no conteúdo ou no começo do intervalo; clique no fundo define o ponto de inserção; Shift+Espaço retoma da posição pausada/Stop, Home, Ctrl+L alterna loop na seleção, BPM, posição                                                                                   | 🟡 (falta teste manual)                                                                                                                              |
| Arranjo               | Várias trilhas, clips (criar/mover/redimensionar/copiar/duplicar/apagar); mover/copiar sobre conteúdo substitui apenas a região sobreposta; prévia visual no arraste                                                                                                                                                                                     | ✅ (build/testes; falta QA manual na UI)                                                                                                              |
| Arranjo               | Ctrl+C/X/V em clips de áudio/MIDI, incluindo colar em outra trilha do mesmo tipo; Ctrl+D duplica a seleção e substitui clips no destino sem deslocar outras faixas                                                                                                                                                                                       | 🟡 (build/testes; falta teste manual na UI)                                                                                                          |
| Arranjo               | Tecla `0` ativa/desativa o clip selecionado                                                                                                                                                                                                                                                                                                              | ✅                                                                                                                                                    |
| Arranjo               | Clique no fundo posiciona o cursor na grade; arrastar seleciona intervalo e Espaço inicia do começo da seleção                                                                                                                                                                                                                                           | 🟡                                                                                                                                                   |
| Arranjo               | Grade adaptativa acompanha o zoom e mantém o snap ativo; Ctrl+5 alterna para grade fixa                                                                                                                                                                                                                                                                  | 🟡 (build/testes; falta validação manual na UI)                                                                                                      |
| Arranjo               | Visão geral no topo, navegação horizontal e cores customizáveis por trilha                                                                                                                                                                                                                                                                               | 🟡 visão geral implementada nesta versão / ⬜ cores customizáveis                                                                                     |
| Arranjo               | Recolher/expandir trilhas individualmente; recolher um grupo também oculta as trilhas-filhas; estado salvo no projeto                                                                                                                                                                                                                                    | 🟡 (build/testes; falta validação manual na UI)                                                                                                      |
| Arranjo               | Visão geral com zoom vertical e enquadramento do arrangement; bandeiras de locator destacadas e botão Del remove o mais recente sem seleção                                                                                                                                                                                                              | 🟡                                                                                                                                                   |
| Piano roll            | Notas, seleção, mover/redimensionar, rubber band, copiar/colar, duplicar, quantizar                                                                                                                                                                                                                                                                      | ✅                                                                                                                                                    |
| Piano roll            | Escala: Scale mode, Destacar (K), Fold, Fold escala, tônica enfatizada                                                                                                                                                                                                                                                                                   | ✅                                                                                                                                                    |
| Piano roll            | Régua, teclas (C3 = nota 60) que **acendem** ao clicar e durante playback, velocity lane                                                                                                                                                                                                                                                                 | ✅                                                                                                                                                    |
| Piano roll            | Zoom H/V (botões, Ctrl+roda, Alt+roda, arrastar régua, +/−), grade 1/64–1 compasso + tripleto                                                                                                                                                                                                                                                            | ✅                                                                                                                                                    |
| Piano roll            | Marcador de inserção (clique no fundo), Preview on/off                                                                                                                                                                                                                                                                                                   | ✅                                                                                                                                                    |
| Piano roll            | Tecla `0` ativa/desativa as notas selecionadas sem removê-las                                                                                                                                                                                                                                                                                            | 🟡 (build/testes; falta teste manual na UI)                                                                                                          |
| Projeto               | **Salvar/abrir** (`.std`, progresso global)                                                                                                                                                                                                                                                                                                              | ✅                                                                                                                                                    |
| Projeto               | **Autosave de recuperação** a cada 2 min em `%APPDATA%\MaXXXtudio\autosave`, com duas gerações e oferta de restauração na próxima inicialização                                                                                                                                                                                                          | ✅                                                                                                                                                    |
| Projeto               | **Desfazer global** (arranjo/mixer/dispositivos)                                                                                                                                                                                                                                                                                                         | ⬜                                                                                                                                                    |
| Entrada               | Teclado do computador: modo M; notas A–L com teclas pretas; Z/X oitava; C/V velocidade                                                                                                                                                                                                                                                                   | ✅ (pendente teste sonoro manual)                                                                                                                     |
| Entrada               | MIDI de teclado/controlador, gravação                                                                                                                                                                                                                                                                                                                    | ⬜                                                                                                                                                    |
| Exportação            | Master em WAV 24-bit, offline, com cauda configurável e progresso/cancelamento                                                                                                                                                                                                                                                                           | ✅                                                                                                                                                    |
| Arranjo               | Consolidar seleção de áudio em WAV 24-bit com os plugins da faixa, sem incluir Master/mixer                                                                                                                                                                                                                                                              | 🟡 (build e teste offline; falta validação manual com VST3 real)                                                                                     |
| Exportação            | Clip MIDI como arquivo Standard MIDI (`.mid`) pelo menu de contexto; andamento do projeto e notas audíveis incluídos                                                                                                                                                                                                                                     | ✅                                                                                                                                                    |
| Exportação            | MIDI de trilha ou projeto inteiro                                                                                                                                                                                                                                                                                                                        | ⬜                                                                                                                                                    |
| Config.               | Preferências com seleção de dispositivo/canais de entrada e saída, taxa de amostragem e buffer; configurações persistidas                                                                                                                                                                                                                                | 🟡 (driver real requer QA manual)                                                                                                                    |
| Acessibilidade        | Anel de foco, F6 alterna painéis, setas selecionam trilha                                                                                                                                                                                                                                                                                                | 🟡 parcial                                                                                                                                           |
| Tarefas em background | `TaskRegistry`/`TaskScope`, indicador por target e barra global; carregamento por faixa; scan com progresso/cancelamento; progresso ao abrir/salvar projetos                                                                                                                                                                                             | ✅ etapas a–b e d / 🟡 etapa c (falta QA com plugins reais)                                                                                           |

### 4.3 Fila atual de features do usuário (2026-11-29)

Esta tabela substitui a ordem do roadmap legado do §14. Status considera o pedido explícito do usuário e o código atual; “parcial” significa que existe uma base, mas o pedido ainda não está completamente atendido.

**Concluído — não reimplementar sem novo relato de falha**

| Feature | Estado / escopo confirmado |
|---|---|
| Organização de plugins por pasta/fabricante, filtros de instrumento/efeito e bypass individual | Concluído; carregamento real de VST3 ainda requer QA manual |
| Navegador de áudio, pré-escuta e drag/drop de áudio | Concluído |
| Canais, grupos/barramentos, roteamento e comportamento de solo/Ctrl | Concluído |
| Ctrl+D de regiões substitui o destino sem deslocar outras faixas; copiar/colar entre faixas e seleção múltipla | Concluído |
| Abrir `.std` por duplo clique; Ctrl+L para alternar loop; Shift+Espaço para retomar | Concluído |
| Consolidar áudio após a cadeia de dispositivos da faixa e antes do mixer/Master | Implementado; falta QA com VST3 real |
| Grade adaptativa (“narrow”) e recolhimento individual de trilhas; recolher grupo oculta suas filhas | Implementado; falta QA visual manual |
| Excluir várias faixas selecionadas com Delete/Backspace | Implementado; mantém ao menos uma faixa no projeto; falta QA manual |
| Indicador visual de faixas-filhas pertencentes a um grupo | Implementado com conector colorido alinhado ao recuo das filhas; falta QA manual |
| Seleção de clip inteiro versus foco/seleção de tempo | Clique na faixa superior seleciona o clip inteiro; clique no conteúdo posiciona o playhead naquele ponto; arrastar no conteúdo seleciona um intervalo que pode atravessar vários clips/faixas, incluindo fragmentos de áudio. O indicador diferencia clip inteiro, região e playhead; Play inicia conforme esse estado. |
| Menu de preferências | Botão Opções na barra superior, menu Projeto ou `Ctrl+,`; abas Áudio, Plugins VST3 e Record/Warp/Launch; permite configurar dispositivo/buffer/canais, adicionar/remover pastas VST3, reescanear plugins e habilitar fades de borda de 4 ms em novos áudios importados. |
| Recuperação de sessão | Autosave a cada 2 minutos em `%APPDATA%\MaXXXtudio\autosave`; mantém duas cópias completas, pergunta na inicialização e remove os snapshots ao salvar ou fechar normalmente. |
| Groove MIDI | **Concluído**: suporte a importação de `.agr`, carregamento de grooves da biblioteca do Ableton, pré-escuta, aplicação ao clip MIDI selecionado e persistência no projeto. Verificados em `GrooveLibraryTests` e pela integração em `MainComponent`/`core/Groove.h`. |
| Gravação de áudio em tempo real, importação MIDI por menu e exportação de trilha/projeto | Implementadas; aguardam validação ponta a ponta em uma produção completa. |

**Pendências — ordem original do usuário, com duplicatas agrupadas**

| Ordem | Feature | Estado / nota para evitar ambiguidade |
|---:|---|---|
| 1 | Posicionamento e snap de clips MIDI/áudio | Snap em beats já existe; mover clips agora substitui somente a região ocupada, preservando as partes restantes. Ainda falta QA manual para os casos de encaixe reportados. |
| 2 | Arrastar clips selecionados; Ctrl+arrastar copia | Arrastar um clip ou seleção múltipla move todos os selecionados; Ctrl+arrastar copia. A prévia mostra cada destino, mantém posições relativas e substitui regiões ocupadas ao soltar. Clique simples destaca o clip inteiro. Falta QA manual na UI. |
| 3 | Popups de pitch/velocity interferindo com atalhos no Arrangement | Teclado MIDI só captura teclas sem modificadores; Ctrl/Cmd+C/V seguem para os atalhos do Arrangement. Indicador continua visual, sem foco de teclado ou mouse. Ainda falta QA manual na UI. |
| 4 | Mostrar minutos/tempo do projeto na parte inferior do Arrangement | Régua inferior exibe marcações mm:ss conforme BPM/zoom; leitura fixa mostra o tempo atual. |
| 5 | Auto-scroll/expansão do Arrangement enquanto se arrasta além da borda visível | Ao mover/copiar clips ou selecionar intervalo, aproximar o ponteiro das bordas rola a vista; ao alcançar o fim, a linha do tempo cresce em incrementos visíveis. |
| 6 | Drag/drop de MIDI/áudio sobre conteúdo existente para substituí-lo | Ao mover/copiar clips e soltar arquivos de áudio em trilhas de áudio, só a região sobreposta é substituída e o restante é preservado. Arquivos `.mid`/`.midi` podem ser arrastados para o Arrangement e importados como clips MIDI. |
| 7 | Grade sincronizada ao BPM | A grade musical do Arrangement e do editor de áudio já usa beats e o BPM do projeto; falta confirmar se o pedido significa outro comportamento. |
| 8 | Favoritos de plugins | Implementado no navegador VST; falta QA manual com plugins reais. |
| 9 | Cores customizáveis para trilhas MIDI/áudio e Master | Implementado com paleta nos menus dos cabeçalhos e persistência no `.std`; falta QA manual. |
| 10 | Reprodução local de trechos do Piano Roll | Clicar na régua reposiciona o playhead e inicia a reprodução do Arrangement nesse ponto. A reprodução isolada de um trecho do Piano Roll não tem aceite confirmado; validar se é necessária. |
| 11 | Automação de parâmetros (tecla A, plugins, volume e efeitos) | `A` exibe os parâmetros automatizáveis e seus valores atuais; todas as curvas salvas ficam visíveis, com o parâmetro ativo destacado. Os controles de volume, pan e mute do mixer acompanham os valores automatizados; o AudioEngine aplica parâmetros VST3 durante a reprodução, restaura o valor manual ao parar e protege bindings ao remover/reordenar plugins. Persistido no `.std`; falta QA manual com plugins reais. |
| 12 | Editor de áudio: BPM, Warp e pitch | MVP implementado: BPM de origem, Auto-Warp, Re-Pitch, transposição semitons/cents, ganho, reverso, fades e marcadores manuais; modos avançados têm comportamento adaptado no engine e aguardam QA real. |
| 13 | Groove MIDI (8th/16th e ritmos não quantizados) | **Concluído** no código atual: `GrooveLibrary`/`GrooveBrowser` importam `.agr`, reproduzem automaticamente por padrão ao navegar e aplicam grooves sem alterar as notas originais; qualquer revisão futura deve validar o comportamento manual real em UI. |
| Nova | Ferramentas de sampler e efeitos nativos | Drum Rack limitado às 15 notas do teclado do computador. Volume Master reúne ganho, largura/balanço, modos de canal, mono, inversão de fase, Auto Pan, Bass Mono, mute e DC; controles expostos à automação. |
| QA atual | Produção musical ponta a ponta | Próxima validação manual do usuário: criar uma faixa completa e exercitar gravação de áudio, importação MIDI por menu, salvar/reabrir e exportar trilha/projeto; registrar falhas e também validar samples reais e Warp. |

**Próxima tarefa:** executar a validação ponta a ponta acima. Os modos de Warp e a integração com plugins VST3 continuam precisando de QA manual com material real.

---

## 5. Arquitetura

### 5.1 Camadas

```
┌───────────────────────────── app/ (JUCE) ─────────────────────────────┐
│ UI (message thread)                                                     │
│  MainComponent ── TransportBar ── BrowserPanel ── ArrangementView       │
│       │                │               │                │               │
│       │                │               │          PianoRollEditor       │
│  ProjectModel ◄──── RollModel ─────────┘          (NoteGrid, KeyColumn,  │
│  (tracks, clips,     (estado do piano roll:        RulerBar, Velocity)  │
│   seleção, loop)      clip atual, grade, escala)   DeviceView           │
│       │                                                                 │
│  AudioEngine ── SequencerGraph (AudioProcessorGraph + TransportClock)   │
│       │            └─ por trilha: TrackSource → [plugins] → TrackMixer  │
│  PluginScanner (thread de scan)                                         │
└───────────────┬─────────────────────────────────────────────────────────┘
                │ usa (sem dependência de JUCE)
┌───────────────▼──────────────────── core/ ──────────────────────────────┐
│ Note, Clip, Scale, History, Sequencer (+TransportClock), Arrangement    │
└─────────────────────────────────────────────────────────────────────────┘
```

**Regra de dependência:** `core/` não inclui nada do JUCE. `app/` depende de `core/`. Testes dependem só de `core/`.

### 5.2 Threads

| Thread | O que roda | Regras |
|---|---|---|
| **Message thread** (UI) | Toda a UI, estado/listeners do `TaskRegistry`, `ProjectModel`, `RollModel`, `AudioEngine` (API pública), criação/remoção de nós do grafo | Pode alocar e bloquear brevemente |
| **Thread de áudio** | `SequencerGraph::processBlock` → `TrackSource::processBlock` → plugins → `TrackMixer::processBlock` | **Tempo real** (§10) |
| **Thread de scan** | `PluginScanner::run` | Comunica com a UI via `MessageManager::callAsync` + flag `alive` |
| **Workers de tarefas** | Operações demoradas fora da UI | Atualizam o registry, que encaminha mutações/listeners à message thread; nunca usar no áudio |
| **Worker de arquivos de projeto** | Parse e serialização XML/cópia de samples | Um worker; snapshot e aplicação do projeto ficam na message thread; encerrado antes do `TaskRegistry` |

### 5.3 Fluxo de dados das notas (UI → áudio)

1. Usuário edita notas no piano roll → `RollModel` altera o `roll::Clip` (que pertence a um `Placement` no `ProjectModel`).
2. `RollModel::notify()` → `onNotesChanged` → `MainComponent` chama `project.notifyTrackNotes(trackId)`.
3. `ProjectModel::onTrackNotes` → `roll::flatten(track)` (notas em **tempo absoluto**, cortadas ao fim do clip) → `AudioEngine::publishNotes(trackId, notes)`.
4. `TrackSource::publishNotes` copia para `pendingNotes` sob `SpinLock` e incrementa `notesVersion`.
5. No áudio, `TrackSource::processBlock` faz **try-lock**; se obtiver e a versão mudou, copia para `localNotes` (capacidade pré-reservada, **sem alocar**). Se não obtiver o lock, usa a cópia antiga (nunca bloqueia).

### 5.4 Fluxo do transporte

- `SequencerGraph::processBlock` (1× por bloco): lê flags atômicas (`playing`, `rewind`, `seek`, `bpm`, `loop`, `loopStart/End`), usa `TransportClock::plan()` para produzir um `BlockPlan` (até 8 `Segment`s — o loop pode dividir o bloco) e guarda em `BlockShared`.
- Cada `TrackSource` lê `BlockShared` (mesmo thread) e chama `Sequencer::process(notes, plan, events)`.
- `flush` (pausa/stop/seek): todos os `Sequencer`s soltam as notas ativas (note-off) no início do bloco.
- A posição atual sai por `positionAtomic` (UI lê a 30 Hz).

### 5.5 Grafo de áudio

```
TrackSource(MIDI) ──midi──► [instrumento] ──audio──► [efeito 1] ──► ... ──► TrackMixer ──► Output(0,1)
```
- Cada trilha: 1 `TrackSource`, 0..1 instrumento (sempre na posição 0), 0..N efeitos, 1 `TrackMixer`. Saídas das trilhas **somam** na saída (o grafo soma conexões no mesmo canal).
- `AudioEngine::rewire(track)` remove e refaz **todas** as conexões da trilha sempre que a cadeia muda.
- Assume **estéreo** (2 canais) em toda a cadeia. Plugin com 1 saída é duplicado nos dois canais.
- `TrackSource` produz MIDI (`producesMidi() = true`, sem canais de áudio). Ele também mistura o MIDI de **pré-escuta** (`MidiMessageCollector`) vindo do piano roll.

---

## 6. Especificação por módulo

### 6.1 `core/` (puro, testado)

| Arquivo | Responsabilidade | Pontos de atenção |
|---|---|---|
| `Note.h` | `struct Note {pitch, startBeats, lengthBeats, velocity, muted, id}` | Tempo em **beats** (semínimas). Ordem dos campos permite `{60, 1.0, 2.0, 100}` |
| `Clip.h/.cpp` | Lista de notas + `length()` em beats; `addNote` atribui id; `find`, `noteAt`, `removeNote`; `setNotes`; `resolveOverlaps(ids)`; `snapToGrid` | Ids nunca reaproveitados (`nextId`) |
| `Scale.h/.cpp` | `Scale(root 0..11, Mode)`, `contains(midiNote)`, 9 modos | Raiz é normalizada |
| `History.h/.cpp` | Pilhas de snapshots `vector<Note>` (máx. 200) | Hoje só cobre **notas de um clip** (ver M5) |
| `Sequencer.h/.cpp` | `TransportClock` (1 por projeto) e `Sequencer` (1 por trilha), `BlockPlan`, `Segment`, `MidiEvent`, `activeMask()` | **Sem alocação** no caminho normal (`active` reservado 1024; `events` reservado 4096 no app) |
| `Arrangement.h/.cpp` | `Placement`, `Track` (clips em `unique_ptr`), `flatten(track)`, `isFree`, `take/put` | `put()` atribui **novo id de clip** na trilha destino |

**Invariantes importantes**
- Clips da mesma trilha **não se sobrepõem** (encostar é permitido).
- `flatten` descarta notas com `start >= clip.length` e corta `length` ao fim do clip.
- Nota com `lengthBeats <= 1e-6` ou `muted` **não toca**.
- Em empate de offset, **note-off vem antes de note-on** (evita nota presa em notas repetidas).
- O loop corta notas que ultrapassam `loopEnd` (note-off no ponto do wrap) e dispara de novo na volta.

### 6.2 `app/` — Motor de áudio (`AudioEngine.h/.cpp`)

- `TrackSource`, `TrackMixer`, `SequencerGraph`, `AudioEngine` (ver §5).
- `AudioEngine` é dono do `AudioDeviceManager` (`initialiseWithDefaultDevices(0, 2)`), `AudioPluginFormatManager` (VST3), `AudioProcessorGraph`, `AudioProcessorPlayer`.
- API pública (message thread): `addTrack/removeTrack`, `publishNotes`, `setMixer`, `previewNote`, `activeMask`, `peak`, `addDevice(trackId, desc, cb(error, deviceId))`, `removeDevice`, `devices(trackId)`, `createDeviceEditor`.
- Regras de cadeia: instrumento novo **substitui** o anterior; efeito vai **ao fim**.
- Peak do mixer: máximo do bloco com decaimento suave (`*0.92`).
- `TrackMixer`: ganho com rampa linear dentro do bloco; pan linear simples (não *constant-power*).

### 6.3 `app/` — Projeto (`ProjectModel.h/.cpp`)

- Dono de `std::vector<std::unique_ptr<roll::Track>>`, seleção (`selectedTrackId`, `selectedClipId`), região de loop, `totalBeats` (cresce com os clips).
- Callbacks: `onTrackAdded/Removed/Notes`, `onMixerChanged`, `onSelectionChanged`, `onLoopChanged`.
- Garantias: sempre resta ao menos **1 trilha**; ao apagar clip/trilha selecionados, `onSelectionChanged` é disparado **antes** da destruição (para o piano roll soltar o ponteiro).
- `moveClip` entre trilhas **mantém o mesmo objeto `Placement`** (o ponteiro do `Clip` continua válido) mas muda o id do clip.

### 6.4 `app/` — Piano roll (`RollModel`, `PianoRollEditor`)

- `RollModel` guarda: ponteiro para o `Clip` atual (`clip()`; há um `dummyClip` quando nada está selecionado — `hasClip()` é falso), seleção (`std::set<int>` de ids), grade (`baseGrid`, `triplet`, `gridBeats` efetivo), `snap`, `drawMode`, `previewOn`, escala (`scaleOn`, `highlight`, `fold`, `foldScale`), zoom (`pixelsPerBeat`, `rowHeight`), `insertBeat`, clipboard, teclas acesas (`pressedPitch`, `activeLo/Hi`).
- Todas as edições passam pelo modelo: `beginEdit()` (snapshot) → mutação → `notify(rebuildRows)` (publica no engine + `sendChangeMessage`).
- `PianoRollEditor` compõe: `NoteGrid` (dentro de `SyncViewport`), `KeyColumn`, `RulerBar`, `VelocityLane`, com "holders" para sincronizar rolagem (padrão: componente-filho dentro de um `Component` pai que recorta).
- Linhas visíveis (`rows()`): todas (0–127), ou só as com notas (**Fold**), ou escala + notas (**Fold escala**, exige Scale mode).
- Posição do playhead no roll é **local ao clip**: `global - clipStartBeats`.

### 6.5 `app/` — Arranjo (`ArrangementView`)

- Classes internas: `Lanes` (clips + mouse), `Ruler` (régua + brace de loop + seek), `Header` (nome, M/S, volume, medidor, menu de contexto).
- `ppb` (pixels por beat) padrão 22; rolagem sincronizada por *polling* a 30 Hz (ver dívida técnica §13).
- Criar clip: duplo clique em trilha vazia → **1 compasso (4 beats)**, alinhado ao compasso.

### 6.6 `app/` — Demais

- `PluginScanner`: thread própria; `PluginDirectoryScanner` com locais padrão e pastas VST3 customizadas; arquivo *dead-man's pedal* `scan-crash-guard.txt` bloqueia automaticamente plugins que travam o scan; lista e pastas customizadas salvas em `%APPDATA%\MaXXXtudio` (`userApplicationDataDirectory/MaXXXtudio`).
- `BrowserPanel`: plugins VST3 agrupados por pasta; menu `Pastas` para adicionar/remover locais customizados; filtros; marca roxa nos efeitos; Enter/duplo clique carrega.
- `DeviceView`: caixas de dispositivos com Abrir/remover.
- `TransportBar`: `IconButton` desenhado à mão (sem fontes/emoji); posição em "compasso . beat . 16avo".
- `MainComponent`: monta tudo; atalhos globais; divisor arrastável entre arranjo e detalhe; abas Clip/Dispositivos; mapeia posição global ↔ local do clip.
- `TaskRegistry`/`TaskScope`: tarefas identificadas por target, progresso opcional, cancelamento e fim RAII; a coleção/listeners são exclusivos da message thread. `ActivityIndicator` e `TaskStatusBar` observam o registry sem conhecer a operação.
- `DeviceView`: observa targets de plugin da faixa visível e posiciona o indicador no slot de inserção; `MainComponent` registra o carregamento assíncrono do plugin.
- No Debug, `Ctrl+Alt+F10` inicia uma tarefa simulada cancelável para conferir visualmente a barra e o indicador.

---

## 7. Modelo de dados e invariantes (resumo)

```
Project
 ├─ bpm (hoje: atômico no SequencerGraph; NÃO está no ProjectModel)
 ├─ loop {enabled (no TransportBar/graph), start, end}   // em beats
 └─ Track[]  {id, name, volume(0..1.5), pan(-1..1), mute, solo}
      ├─ Devices[] (no AudioEngine, não no ProjectModel!)  // instrumento primeiro
      └─ Placement[] {id, start, name, Clip}
            └─ Clip {length, Note[] {id,pitch,start,length,velocity,muted}}
```

> **Atenção para a tarefa de salvar/abrir (M4):** hoje parte do estado vive **fora** do `ProjectModel` (BPM e "loop ligado" no `SequencerGraph`/`TransportBar`; dispositivos no `AudioEngine`). M4 deve **unificar** isso em um modelo serializável.

- Tempo: **sempre em beats** (double). BPM só converte beats↔amostras no relógio.
- Pitch: 0–127, **C3 = 60** (convenção do Live; rótulo = `pitch/12 - 2`).
- Velocity: 1–127.
- Ids: únicos por clip (notas), por trilha (clips), por projeto (trilhas); ids de dispositivo são do engine.

---

## 8. Comportamento do piano roll e do arranjo (implementado)

### 8.1 Global shortcuts
| Shortcut | Action |
|---|---|
| Space | Play/Pause (buttons do **not** take focus on click, so Space keeps working) |
| Shift+Space | Resumes from the exact paused/stopped position without applying the selection or locator start |
| Home | Returns to the beginning of the project (outside the Piano Roll) |
| Ctrl+Shift+T | Adds a MIDI track |
| Tab | Toggles the focused browser (Ctrl+B remains available as an alias) |
| F1 | Opens the shortcuts page in Preferences |
| Ctrl+' or Ctrl+` | Shows or hides the Piano Roll |
| Shift+Tab or F12 | Toggles Clip and Devices |
| F6 | Cycles focus through the plugin list, Arrangement, and Piano Roll |
| F11 | Toggles the main window's full-screen mode |

### 8.2 Arranjo
| Ação | Como |
|---|---|
| Criar clip | Duplo clique numa trilha vazia |
| Mover / mudar de trilha | Arrastar (snap 1 beat; **Alt** = sem snap) |
| Redimensionar | Arrastar a borda direita (mín. 1 beat) |
| Copiar / recortar / colar | Ctrl+C / Ctrl+X / Ctrl+V; cola no playhead e na trilha selecionada, mantendo espaçamento relativo |
| Copiar por arrasto | Ctrl + arrastar |
| Duplicar / apagar | Com clips/intervalo selecionados, Ctrl+D duplica no destino, substituindo clips sobrepostos apenas nas faixas selecionadas; sem seleção de clips, duplica a faixa MIDI/áudio ativa; Delete ou Backspace apaga |
| Trilha acima/abaixo | ↑ / ↓ |
| Zoom | Ctrl+roda, `+` / `-` |
| Loop | Arrastar bordas/corpo do brace (faixa fina no topo da régua) |
| Seek | Clique na régua |
| Zoom na régua | Arrastar para baixo aproxima; para cima afasta, mantendo o ponto de ancoragem |
| Visão geral no topo | Mostra clips e região visível; clique/arraste para navegar horizontalmente |
| Cabeçalho | Duplo clique no nome = renomear; M, S, slider de volume (duplo clique = 0.8); clique direito = nova/apagar trilha |

### 8.3 Piano roll
| Atalho | Ação |
|---|---|
| Duplo clique (vazio / nota) | Criar / apagar nota (comprimento = grade) |
| Clique no fundo | Define o **marcador de inserção** (parado: o play começa ali) |
| Arrastar no vazio | Seleção retangular (Shift soma) |
| Arrastar nota | Move (tempo e altura); **Alt** = sem snap; **Ctrl** = copia |
| Arrastar borda direita | Redimensiona (todas as selecionadas) |
| Ctrl+A / C / X / V | Selecionar tudo / copiar / recortar / colar no marcador |
| Ctrl+D | Duplicar seleção (estende o clip em compassos inteiros se passar do fim) |
| Delete / Backspace | Apagar seleção |
| ↑ ↓ | Transpor 1 semitom (**Shift** = oitava) |
| ← → | Mover pela grade (**Shift** = alongar/encurtar) |
| `0` | Ativar/desativar notas selecionadas sem removê-las (quando o Piano Roll tem foco) |
| Ctrl+U | Quantizar início das notas à grade |
| `B` | Modo desenho (cria nota ao clicar e arrastar estica) |
| `K` | Destacar escala |
| Ctrl+1 / Ctrl+2 / Ctrl+3 / Ctrl+4 | Grade mais fina / mais larga / tripleto / snap |
| Esc | Desselecionar |
| Home / End | Marcador de inserção no início / fim |
| `+` / `-` | Zoom horizontal |
| Page Up/Down (+Ctrl = horizontal) | Rolar |
| Ctrl+roda / Alt+roda | Zoom H / V |
| Arrastar régua | Vertical = zoom, horizontal = rolar; clique = seek |
| Ctrl+Z / Ctrl+Y (Ctrl+Shift+Z) | Desfazer / refazer (**apenas notas do clip atual**) |

**Regra de sobreposição (igual ao Live):** nota nova/movida sobre outra do **mesmo pitch** → a coberta pelo início **some**; a coberta pela cauda é **encurtada** até o início da nova.

**Escala (como no manual do Live):** *Scale* liga o modo escala (raiz+tipo); *Destacar* (K) pinta linhas da escala e a tônica; *Fold* mostra só linhas com notas; *Fold escala* mostra linhas da escala + linhas com notas.

---

## 9. Referência funcional para validação

- Para investigar comportamentos funcionais, o dono pode consultar sua cópia do manual do Live (Live 12) ou testar no Live 10/11. O produto não busca equivalência exata; confirme com o dono quando uma diferença de versão afetar um requisito.
  - ⚠️ Não copie texto, imagens ou outros materiais do manual para o repositório. Registre requisitos e resultados com palavras e exemplos próprios.
- **Ambiguidades do manual que só o Live real resolve** (peça ao dono para testar e relatar):
  1. `Alt + ← →`: o texto diz "nudge sem snap"; a tabela de atalhos diz "selecionar nota anterior/seguinte na mesma linha".
  2. Atalhos com `Ctrl + setas` para navegar entre notas: texto e tabela divergem.
  3. Modo desenho: o manual descreve "pincel melódico" (várias notas acompanhando o mouse); o projeto hoje só **estica** a nota.
- **Itens do manual ainda não implementados:** ver §14 (M7/M8): grade adaptativa (Ctrl+5), diálogo de quantização, edição de velocity (Alt+arrastar, digitar valor), seleção por intervalo de tempo e comandos "…Time", seleção entre notas por teclado, botões da seção **Notes** do clip (÷2, ×2, Reverse, Invert, Legato, Duplicate Loop), *loop selection* (Ctrl+L), dividir/consolidar (Ctrl+E/Ctrl+J), renomear (Ctrl+R).

---

## 10. Regras de tempo real (checklist de revisão)

Dentro de qualquer função chamada pelo thread de áudio (`processBlock`, `Sequencer::process`, `TransportClock::plan`):

- [ ] **Sem `new`/`malloc`/`std::vector` crescendo** (use capacidade pré-reservada; ver `reserve` nos construtores).
- [ ] **Sem `std::mutex`/locks bloqueantes**; só `SpinLock::ScopedTryLock` com *fallback* (usar dado antigo).
- [ ] **Sem I/O, logs, `DBG` pesado, nem chamadas à UI**.
- [ ] Comunicação UI→áudio por **atômicos** (`std::atomic`) ou **cópia sob try-lock** (padrão `publishNotes`).
- [ ] Comunicação áudio→UI por **atômicos** lidos por *timer* (`positionAtomic`, `maskLo/Hi`, `peakLevel`).
- [ ] Offsets de eventos MIDI dentro de `[0, numSamples-1]`.
- [ ] Toda mudança de topologia do grafo (add/remove/connect) ocorre na **message thread**.
- [ ] Destruir plugin **somente depois** de fechar sua janela/editor.

---

## 11. Convenções de código e estratégia de testes

### 11.1 Código
- C++20, `#pragma once`, namespaces: `roll::` no core; sem namespace no app (classes `PascalCase`, métodos `camelCase`, membros sem prefixo).
- Warnings tratados com seriedade (`juce_recommended_warning_flags`): o build **atual não tem warnings** — mantenha assim.
- Comentários em português, claros, explicando o **porquê**.
- UI strings com acento: `theme::ui("...")`.
- Tempo em beats; nunca misturar com amostras fora de `Sequencer`/`TransportClock`.

### 11.2 Testes (Catch2 v3)
- Hoje: **20 casos / ~194 asserções** (`ScaleTests`, `ClipTests`, `SequencerTests`, `ArrangementTests`).
- **Regra:** toda lógica nova que possa viver no `core/` ganha teste **antes** da implementação.
- Nomes de teste: **sem acentos**. Descrições em português simples.
- Testes de `Sequencer` usam o helper `run()` (relógio + sequenciador em blocos de 512, devolvendo eventos com tempo absoluto em amostras; tolerância de ±2 amostras).
- **Não há testes de UI/áudio automatizados.** Para essas partes: checklist manual (§15) + verificação headless (§3.3).

---

## 12. Pegadinhas conhecidas (já custaram tempo)

1. **JUCE exige `C` em `LANGUAGES`** (`project(... LANGUAGES C CXX)`), senão o CMake falha.
2. **JUCE compila com muita RAM**: usar `-j2` em máquinas modestas.
3. **Nomes de teste com acento quebram o `ctest` no Windows** (a linha de comando muda a codificação). Rodar o `roll_tests.exe` direto sempre funciona.
4. **Strings com acento na UI** viravam "dÃª": usar `theme::ui()` / `juce::String::fromUTF8`.
5. **Gerador do CMake** depende da versão do Visual Studio (`"Visual Studio 18 2026"`); usar o **Developer PowerShell**, não o terminal MSYS2.
6. **Botões roubam o foco do teclado** e passam a consumir **Espaço**. Todos os botões da toolbar usam `setMouseClickGrabsKeyboardFocus(false)`.
7. **Não destruir um `DocumentWindow` dentro do próprio `closeButtonPressed`**: usar `MessageManager::callAsync` para apagar (feito em `MainComponent::openDeviceEditor`).
8. **Componentes-filho vazam para fora do pai se não houver recorte**: o padrão "holder" (Component pai que recorta + filho deslocado) é usado para régua/teclas/velocity sincronizados com o scroll.
9. **`setPlayConfigDetails(0, 2, ...)` do grafo deve vir antes de adicionar os nós de E/S**; o projeto assume **2 canais de saída**.
10. **JUCE 9.x existe** (tags `9.0.x`), mas o projeto está **fixado em 8.0.15**. Atualizar exige revalidar APIs (não foi testado).
11. **Em `AudioProcessor` derivados**, adicionar `using juce::AudioProcessor::processBlock;` evita o warning de overload escondido (`double`).
12. **Captura de tela reduzida** → coordenadas do `xdotool` erradas (ver §3.3).
13. **O parser de SVG do JUCE não entende `currentColor`** (verificado no código-fonte: `juce_SVGParser.cpp` não trata esse valor). SVGs que usam `currentColor` precisam ter o texto substituído por uma cor explícita (`#RRGGBB`) **antes** de `Drawable::createFromImageData`/`createFromSVG`. `stroke-width`, `stroke-linecap` e `stroke-linejoin` **são** suportados.

---

## 13. Dívida técnica e bugs conhecidos

| # | Item | Impacto | Sugestão |
|---|---|---|---|
| D1 | `ArrangementView::timerCallback` usa `static juce::Point<int> last` local para detectar rolagem (frágil) | Baixo | Trocar por `Viewport` derivado com `visibleAreaChanged` (como `SyncViewport`) |
| D2 | Escala (raiz/modo/Scale/Fold) é **global no `RollModel`**, não por clip (no Live é por clip) | Médio | Mover para `Clip` + salvar (M7) |
| D3 | BPM, loop ligado e dispositivos fora do `ProjectModel` | Alto p/ M4 | Unificar no modelo serializável |
| D4 | Desfazer cobre só notas do clip atual; histórico zera ao trocar de clip | Médio | M5 |
| D5 | Compasso 4/4 fixo em toda a UI e no relógio | Médio | M8 (assinatura de tempo) |
| D6 | Pan sem UI; lei de pan linear | Baixo | M8/M9 |
| D7 | `Placement::name` sem UI de renomear | Baixo | M8 |
| D8 | Plugins rodam **no mesmo processo** — plugin instável derruba o programa; scan também (só mitigado pelo guard file) | Alto (robustez) | M9 |
| D9 | Sem seleção de dispositivo/buffer de áudio; usa o padrão do sistema | Médio | M9 |
| D10 | Chain/áudio **nunca testados com plugins reais** (ambiente de dev sem som/VST) | **Alto** | Rodar o checklist §15 no Windows e corrigir |
| D11 | Notas pré-escuta: `MidiMessageCollector::reset(sampleRate)` só em `prepareToPlay` do `TrackSource` — verificar que o grafo chama `prepareToPlay` ao adicionar o nó com o dispositivo já aberto | Médio | Validar no checklist |
| D12 | Sem limitador/volume no master; soma de trilhas pode clipar | Médio | M9 |
| D13 | Sem *plugin delay compensation* | Médio | M9 |
| D14 | Plugin em trilha **sem instrumento** (só efeito) não recebe áudio de entrada | Baixo (esperado) | Documentar |
| D15 | Redimensionar clip menor corta notas na reprodução mas **mantém** as notas no clip (não apaga) | Baixo (igual ao Live) | Manter |
| D16 | `lengthBox` do clip só tem 1/2/4/8/16/32 compassos; tamanhos intermediários mostram vazio | Baixo | Campo numérico |
| D17 | Versão no `CMakeLists.txt` ainda `0.2.0`; nome da pasta do projeto `rolldaw` | Cosmético | Atualizar para `0.3.0`; renomear pasta quando conveniente |

---

## 14. Roadmap legado — tarefas especificadas

> Esta seção preserva o roadmap técnico antigo. A ordem atual de trabalho e o status das solicitações do usuário estão em §4.3; use aquela fila em caso de conflito.

### Concluído na fila atual do usuário

- [x] Favoritos de plugins VST, com filtro e persistência nas configurações do usuário.
- [x] Cores customizáveis para trilhas MIDI/áudio e Master, com persistência no `.std` e inclusão em undo/redo.

### Trilha paralela V — Identidade visual e ícones (independente dos marcos de funcionalidade)

> Pode ser feita a qualquer momento (inclusive por outro modelo, em paralelo), pois quase não toca no `core/` nem no áudio.
> **Entrada do dono:** biblioteca de ícones SVG (24 ícones: transporte, edição, mixer), paleta de referência e logo F/R/E/E. Ver §19.

- [ ] **V1 — Carregador de ícones SVG (`app/Icons.h/.cpp`)**
  - Embutir os SVGs no executável com `juce_add_binary_data` (CMake), a partir de `assets/icons/**/*.svg`; **sem arquivos soltos** em tempo de execução.
  - API sugerida: `Icons::get(IconId, juce::Colour, int sizePx) -> std::unique_ptr<juce::Drawable>` com **cache** por (ícone, cor).
  - Como o JUCE **não suporta `currentColor`** (§12.13), substituir o texto `currentColor` pela cor do estado antes de parsear.
  - Ícone ausente/inválido → desenhar um "?" visível (nunca crashar) e logar em modo debug.
  - **Aceite:** todos os 24 ícones renderizam nítidos em 16, 18, 24 e 32 px (em tela com escala 100% e 150%); trocar a cor muda o ícone; teste de fumaça que carrega todos os ids.
- [ ] **V2 — Paleta oficial em `Theme.h`** (valores em §19.1)
  - Substituir as cores provisórias; manter **funções por papel** (`background()`, `panel()`, `control()`, `iconPrimary()`, `textSecondary()`, `active()`, `record()`, `warning()`...), nunca cores soltas pela UI.
  - Ajustar o que hoje usa o acento verde-água (botões ligados, notas, brace de loop, anel de foco) para **azul `#66A3FF`** (ativo) — e **vermelho** só para gravação, **amarelo** só para alerta.
  - **Aceite:** nenhum literal `0xff......` fora de `Theme.h` (exceto cores de trilha geradas por HSV); captura de tela comparada com a paleta.
- [ ] **V3 — Substituir os botões desenhados à mão** (`IconButton` do transporte: play/pause/stop/rewind) e os textos "M", "S", "x", "+ Trilha MIDI" etc. por ícones **mantendo tooltip e rótulo acessível** (não depender só de cor — regra do design).
  - Estados obrigatórios: normal, hover, pressed, disabled, **ativo/ligado** (cor + forma/fundo, nunca só cor). Valores em §19.2.
  - Área clicável **≥ 36 px** mesmo com ícone de 24 px (ou 28–32 px em controles de destaque).
- [ ] **V4 — Ícones que faltam** (pedir ao dono em nova rodada; lista em §19.3). Enquanto não existirem, manter o texto.
- [ ] **V5 — Logo e ícone do aplicativo**
  - O logo atual (`first_logo.jpg`) é **escuro sobre fundo claro texturizado**; a UI é escura → solicitar ao dono: (a) versão **vetorial/PNG transparente** do monograma, (b) **versão clara** (para fundo grafite), (c) ícone **`.ico` multi-tamanho** (16, 24, 32, 48, 64, 128, 256) para janela/instalador/barra de tarefas.
  - Aplicar: ícone da janela (`DocumentWindow::setIcon`), tela "Sobre", e (futuro) instalador.
- [ ] **V6 — Verificação de acessibilidade visual:** contraste mínimo 4,5:1 para texto e 3:1 para ícones/controles (ver tabela em §19.1) e navegação por teclado com anel de foco visível.

### Marco 4 — Persistência de projeto (PRIORIDADE MÁXIMA)

**Por quê:** hoje fechar o programa perde tudo. Sem isso, o DAW não é usável.

- [ ] **T4.1 — Unificar o estado no modelo** (resolve D3)
  - Mover `bpm`, `loopEnabled` e a lista de dispositivos por trilha (descrição do plugin + estado) para uma estrutura serializável acessível pelo `ProjectModel`.
  - O `AudioEngine` passa a **refletir** o modelo (e não ser a fonte da verdade).
  - **Aceite:** nenhuma regressão de UI; testes existentes passam.
- [ ] **T4.2 — Formato de arquivo `.pfp` (JSON, versionado)** — *no `core/`, testável*
  - Biblioteca: **nlohmann/json** via `FetchContent` (header-only) no `core/`.
  - Esquema (v1):
    ```json
    {
      "app": "MaXXXtudio", "formatVersion": 1,
      "bpm": 120.0, "loop": { "enabled": true, "start": 0.0, "end": 16.0 },
      "tracks": [{
        "id": 1, "name": "1 MIDI", "volume": 0.8, "pan": 0.0, "mute": false, "solo": false,
        "devices": [{ "format": "VST3", "name": "Nexus", "pluginXml": "<PLUGIN .../>", "state": "<base64>" }],
        "clips": [{ "id": 1, "start": 0.0, "length": 4.0, "name": "",
          "notes": [{ "id": 1, "pitch": 60, "start": 0.0, "length": 1.0, "velocity": 100, "muted": false }] }]
      }]
    }
    ```
  - Funções: `std::string serialize(const ProjectData&)` / `ProjectData parse(const std::string&)` com **erros descritivos** (campo ausente, versão futura).
  - **Testes:** *round-trip* (serializar → parsear → igual), arquivo corrompido, versão desconhecida, campos opcionais ausentes (usar padrões).
- [ ] **T4.3 — Salvar/abrir na UI**
  - Ctrl+S / Ctrl+Shift+S / Ctrl+O / Ctrl+N (padrão do Live/Windows); `FileChooser` assíncrono; extensão `.pfp`.
  - Título da janela: `MaXXXtudio - nome.pfp *` (asterisco = alterações não salvas); confirmação ao fechar/abrir/novo com alterações.
  - Estado do plugin: `AudioPluginInstance::getStateInformation` → `MemoryBlock::toBase64Encoding()`; restaurar com `setStateInformation` **após** o plugin carregar.
  - Plugin ausente ao abrir: manter um dispositivo "plugin ausente" **preservando o estado** e avisar; não perder dados.
  - **Aceite:** salvar, fechar, abrir → mesmas trilhas, clips, notas, loop, BPM, mixer e **sons dos plugins** (preset recuperado).
- [x] **T4.4 — Cópia de segurança / autosave**
  - A cada 2 minutos grava uma sessão completa em `%APPDATA%\MaXXXtudio\autosave`, publica o snapshot só depois de concluir a gravação, mantém duas gerações e oferece recuperar na inicialização após falha. Snapshots são removidos após salvamento ou fechamento normal.

### Marco 5 — Desfazer/refazer global

- [ ] **T5.1 — Histórico de projeto** (resolve D4)
  - Substituir `roll::History` por um histórico no nível de `ProjectModel` (snapshot profundo de tracks/clips/mixer/loop **ou** padrão Command; escolher e justificar no PR). Limite 100 passos; **agrupar** gestos contínuos (arrastar = 1 passo).
  - Requer `Track`/`Placement` clonáveis (hoje `unique_ptr`; criar `clone()`).
  - Restaurar seleção **por ids**; o `RollModel` deve reapontar o clip sem crashar.
  - **Aceite:** desfazer/refazer de: criar/mover/apagar/duplicar clip, editar notas, mudar volume/mute/solo, mover loop, adicionar/remover trilha. Não cobre estado de plugins.
  - **Testes (core):** sequência de operações + undo/redo restaura estado idêntico.

### Marco 6 — Entrada MIDI e gravação

- [ ] **T6.1 — Entrada MIDI de hardware:** listar dispositivos (`MidiInput::getAvailableDevices`), habilitar/desabilitar em diálogo simples; MIDI vai para a **trilha armada** (padrão: selecionada).
- [ ] **T6.2 — Teclado do computador como MIDI (tecla `M`, como no Live):** mapa A W S E D F T G Y H U J K…; Z/X = oitava; C/V = velocity. (Confirmar mapa exato no manual do Live; não copiar o texto.)
- [ ] **T6.3 — Armar trilha + botão Gravar:** ao gravar com play, cria clip na trilha armada a partir da posição atual; notas com *timestamp* convertido para beats pelo relógio; note-off fechados ao parar; undo do take inteiro como 1 passo. Respeita loop (gravação em loop = sobrescreve/mescla; decidir e documentar).
- [ ] **T6.4 — Metrônomo e pré-contagem:** clique gerado no áudio (sem arquivo externo); on/off; 1–2 compassos de contagem.
- [ ] **T6.5 — Tap tempo** e campo de BPM com arrastar.
- **Aceite:** tocar teclado MIDI → ouvir o instrumento; gravar 4 compassos → notas aparecem no clip, alinhadas (±1 amostra de erro do relógio, sem deslocamento sistemático).

### Marco 7 — Paridade do piano roll com o Live

- [ ] **T7.1 — Escala por clip** (D2): raiz/modo/Scale/Destacar/Fold salvos no `Clip` e no `.pfp`; trocar de clip troca a escala exibida.
- [ ] **T7.2 — Botões "Notes" do clip:** `÷2`, `×2` (esticar/encolher tempo da seleção ou do clip), `Reverse`, `Invert`, `Legato`, `Duplicate Loop`. Lógica **no `core/`** com testes.
- [ ] **T7.3 — Grade adaptativa ao zoom** (Ctrl+5 alterna fixa/adaptativa) e grade em tripleto consistente.
- [ ] **T7.4 — Diálogo de quantização** (Ctrl+Shift+U): grade, quantizar fim, intensidade (%), sem limite de oitava; Ctrl+U usa as últimas opções.
- [ ] **T7.5 — Velocity:** Alt+arrastar a nota para mudar velocity; digitar valor + Enter; rampas arrastando linha; Ctrl+↑/↓ ±10 (confirmar no Live).
- [ ] **T7.6 — Modo desenho melódico** (pincel que cria notas ao arrastar). **Confirmar comportamento no Live 10/11 com o dono antes de implementar.**
- [ ] **T7.7 — Seleção por teclado entre notas** e por intervalo de tempo. **Resolver a ambiguidade de `Alt+←→` (§9) com o dono antes.**
- [x] **T7.8 — Auto-scroll "Follow"** (`Ctrl+Shift+F` alterna o acompanhamento do playhead no Arrangement; inicia desligado).
- **Aceite geral:** cada item com testes de `core/` quando aplicável e comparação manual com o Live feita pelo dono.

### Marco 8 — Paridade do arranjo

- [ ] **T8.1 — Renomear clip/trilha** (Ctrl+R) e cor de clip.
- [ ] **T8.2 — Dividir (Ctrl+E) e consolidar (Ctrl+J) clips;** *loop selection* (Ctrl+L).
  - Consolidação de seleção de áudio implementada: renderiza a cadeia de plugins da própria faixa e substitui os clips no trecho; falta validação manual com plugin VST3 real.
- [ ] **T8.3 — Seleção por tempo** arrastando em área vazia; comandos "Duplicar tempo", etc.
- [ ] **T8.4 — Reordenar trilhas** (arrastar cabeçalho); altura de trilha; "zoom para caber".
  - Recolhimento/expansão individual de trilhas pelo cabeçalho foi implementado; altura compacta persiste no `.std`. Ajuste de altura e "zoom para caber" continuam pendentes.
- [ ] **T8.5 — Pan na UI** (knob/slider); lei de pan *constant-power*; medidor com *clip indicator*.
- [ ] **T8.6 — Assinatura de compasso** (D5): `numerador/denominador` no projeto; régua, grade e relógio parametrizados (testes de `core/`).
- [ ] **T8.7 — Marcadores/localizadores** (opcional).

### Marco 9 — Robustez do áudio e dos plugins

- [ ] **T9.1 — Configuração de áudio:** diálogo com `AudioDeviceSelectorComponent` (dispositivo, tamanho de buffer, taxa); persistir; reagir a mudanças de taxa (re-`prepare`).
- [ ] **T9.2 — Master:** trilha master com volume e **limitador** simples; medidor.
- [ ] **T9.3 — Dispositivos:** bypass, reordenar por arrastar, restaurar estado, janelas de plugin **redimensionáveis** quando o plugin permitir.
- [ ] **T9.4 — Compensação de atraso de plugins (PDC)** via `getLatencySamples()`.
- [ ] **T9.5 — Isolamento de crash:** scan **em processo separado** (executável auxiliar) e, se viável, hospedagem fora de processo. Documentar a decisão (custo/benefício).
- [ ] **T9.6 — Indicador de CPU** e proteção contra *denormals* (`juce::ScopedNoDenormals`).
- [ ] **T9.7 — Pastas extras de plugins** (além do padrão) e botão "Procurar de novo" completo.
- **Aceite:** plugin que trava no scan não impede o programa de abrir; mudar buffer/taxa sem reiniciar.

### Marco 10 — Exportação

- [x] **T10.1a — Exportar clip MIDI** como Standard MIDI (`.mid`) pelo menu de contexto, com PPQ 960, andamento do projeto e notas não silenciadas.
- [ ] **T10.1b — Exportar trilha ou projeto inteiro** como MIDI.
- [x] **T10.2 — Renderizar áudio (offline):** processar o grafo em blocos sem tempo real, do início ao fim (+ cauda configurável), escrever WAV 24-bit (`WavAudioFormat`); barra de progresso; respeitar mute/solo.
- **Aceite:** o WAV exportado soa igual ao tempo real (comparar pico/RMS aproximado).

### Marco 11 — Distribuição e qualidade (portfólio)

- [ ] **T11.1 — CI no GitHub Actions:** `windows-latest`: configurar, compilar (Release) e rodar `roll_tests.exe`; cache do `_deps`; badge no README.
- [ ] **T11.2 — Instalador** (Inno Setup, instalador `.exe`): ícone, atalhos, desinstalador; versão vinda do CMake. Publicar na aba **Releases**.
- [ ] **T11.3 — Licenciamento:** **verificar os termos atuais do JUCE** (há licença livre com condições e opção comercial; projetos open source normalmente usam GPL/AGPL) e escolher a licença do repositório de forma compatível; adicionar `LICENSE`, `THIRD_PARTY_NOTICES.md` (JUCE, Catch2, nlohmann/json, SDK do VST3 usado pelo JUCE).
- [ ] **T11.4 — Documentação de portfólio:** README com GIF/captura, arquitetura resumida, decisões técnicas (por que `core` separado, regras de tempo real), `CHANGELOG.md`, `CONTRIBUTING.md`.
- [x] **T11.5 — Ícone e *branding* próprio**: ícone frontal de controlador escuro, teclado ampliado e assinatura `MX` no canto superior esquerdo; cinco teclas completas e sem fundo branco externo.
- [ ] **T11.6 — Assinatura de código** (opcional, quando houver certificado; **nunca** commitar certificados/chaves — já cobertos pelo `.gitignore`).

### Backlog legado (sem prioridade definida)

Para as features atuais de áudio, Arrangement, automação, groove e MIDI, consulte §4.3. Os demais itens deste backlog antigo não têm prioridade definida.

---

## 15. Checklist de QA manual (executar no Windows com plugins reais)

Obrigatório após qualquer mudança em áudio/plugins (D10). Registre o resultado no PR.

**Plugins**
- [ ] A lista mostra todos os plugins encontrados (compare `N plugins encontrados` com o número visível em **Todos**).
- [ ] Filtros Instrumentos/Efeitos separam corretamente; busca por nome e por fabricante funciona.
- [ ] Favoritos mostra somente plugins favoritados, agrupados pelas categorias coloridas, sem hierarquia VST/fabricante; cores e favoritos persistem após reiniciar.
- [ ] Em Favoritos, Ctrl/Shift+clique seleciona vários plugins; o menu de contexto altera ou remove todos sem retrair as categorias abertas.
- [ ] A árvore Favoritos agrupa plugins nas sete categorias coloridas, e mover um favorito para outra cor atualiza a categoria.
- [ ] bx_oberhausen e bx_meter abrem com a interface completa, sem cortes.
- [ ] Rescan não duplica entradas; abrir de novo mostra a lista instantaneamente (cache XML).

**Cadeia e áudio**
- [ ] Duplo clique em instrumento carrega, abre a UI e **toca ao clicar nas teclas do piano roll** (pré-escuta).
- [ ] Segundo instrumento em **outra trilha** toca simultaneamente.
- [ ] Instrumento novo na mesma trilha **substitui** o anterior (e a janela antiga fecha).
- [ ] Efeito adicionado **altera** o som da trilha; remover o efeito restaura.
- [ ] Mute/Solo/Volume por trilha funcionam; medidor reage.
- [ ] Escolher e redefinir a cor de trilhas MIDI/áudio e Master atualiza seus indicadores e persiste após salvar/reabrir; undo/redo restaura a cor.

**Transporte**
- [ ] Espaço toca/pausa **sem notas presas**; Home/botão voltam ao início; Stop volta ao início.
- [ ] Loop: Ctrl+L alterna o loop da seleção; a nota que cruza o fim do loop é cortada e recomeça sem estalo; arrastar o brace muda o loop em tempo real.
- [ ] Clique na régua move o playhead, tocando ou parado.
- [ ] BPM altera o andamento; valores inválidos são limitados (20–999).

**Piano roll**
- [ ] Teclas acendem durante o playback das notas e ao clicar.
- [ ] Criar/mover/redimensionar/copiar/colar/duplicar/quantizar; sobreposição de mesmo pitch segue a regra.
- [ ] Scale + Fold escala: só linhas da escala (+ linhas com notas fora da escala).
- [ ] Zoom (botões, Ctrl+roda, Alt+roda, arrastar régua).

**Janelas e foco**
- [ ] Janela do plugin tem **minimizar e fechar**; fechar não derruba o programa.
- [ ] Ao voltar ao MaXXXtudio, janelas abertas de plugins ficam à frente da janela principal; janelas minimizadas continuam minimizadas.
- [ ] Espaço e Shift+Espaço controlam play/pause/retomada mesmo com o foco dentro da janela de um plugin.
- [ ] Espaço funciona depois de clicar em qualquer botão; F6 alterna painéis.

---

## 16. Legal e licenças

- Ideias, métodos de operação e funcionalidades, em geral, não são protegidos por direito autoral **como tais**; isso não significa que qualquer forma de reprodução seja automaticamente permitida. Código, textos, imagens, ícones e outros materiais originais podem ser protegidos, e marcas, apresentação visual distintiva, concorrência desleal e outros direitos podem depender dos fatos e da jurisdição. Esta especificação não substitui aconselhamento jurídico.
- Implementar requisitos funcionais de forma independente. Criar e manter próprios o código, a interface, a identidade, os textos, os ícones e os materiais promocionais; não copiar nem adaptar elementos distintivos do Live. O objetivo é compatibilidade de conceitos funcionais úteis, não imitação visual ou equivalência integral.
- Não incluir no repositório trechos do manual, capturas de tela, ícones, fontes, temas ou outros materiais do Live. Não usar "Live"/"Ableton" como nome, marca ou elemento de identidade do produto. Menções factuais e limitadas em documentação podem ser necessárias para contextualizar uma referência ou compatibilidade; não usar logotipos nem sugerir afiliação, endosso ou parceria.
- **Dependências:** JUCE (verificar licença vigente — §14 T11.3), Catch2 (BSL-1.0), nlohmann/json (MIT, quando adicionado). O suporte a VST3 do JUCE traz o SDK da Steinberg — conferir os termos ao distribuir.
- **ASIO:** o SDK é da Steinberg e tem licença própria; **não** incluir sem verificar. Usar WASAPI/DirectSound ou drivers genéricos (ex.: FlexASIO) como alternativa.
- Certificados, chaves e `.env` **nunca** vão para o Git (`.gitignore` já cobre).

---

## 17. Changelog

| Versão | Conteúdo |
|---|---|
| **Doc 1.69** | Finaliza o MVP do editor de áudio: Re-Pitch separado de time-stretch, pitch em semitons/cents, persistência do modo Warp e controles desativados no modo Re-Pitch |
| **Doc 1.68** | Corrige IDs de notas sem identidade/duplicados em `Clip::setNotes`, para seleção múltipla e transposição por oitava funcionarem após importação MIDI |
| **Doc 1.67** | Exportação de clips MIDI pelo menu de contexto, com andamento e notas audíveis; importação de arquivos `.mid`/`.midi` pelo Arrangement |
| **Doc 1.66** | Teclado ampliado e assinatura `MX` reposicionada no canto superior esquerdo do ícone |
| **Doc 1.65** | Ícone redesenhado de frente e centralizado; substitui o recorte fotográfico e mantém as duas teclas pretas completas |
| **Doc 1.64** | Ícone do aplicativo alinhado à referência fornecida, com fundo branco removido e cores ciano preservadas em todos os temas |
| **Doc 1.63** | Ícone refinado: assinatura `MX` + `Studio`, símbolo de teclas branca/preta/branca com sustenido e formas nítidas |
| **Doc 1.62** | Follow alternável no Arrangement; primeiro sample pode definir o BPM e os seguintes sincronizam ao master; Auto-Warp manual; corrige a aba Mixer e atualiza README e ícone Neonwave |
| **Doc 1.61** | Esclarece a referência funcional ao Live e reforça a implementação, interface e identidade próprias, com cautelas sobre direitos e marcas |
| **Doc 1.60** | Marca atualizada para MaXXXtudio; identidade do ícone `MX` + `DAW` em preto/laranja; nome exibido e executáveis atualizados, preservando IDs e dados legados |
| **Doc 1.59** | Seleção múltipla de favoritos para aplicar cores/remover em lote; restauração da expansão e seleção da árvore após alterações |
| **Doc 1.58** | Favoritos de plugins usam a mesma paleta e árvore de categorias coloridas do navegador de arquivos |
| **Doc 1.56** | Favoritos de plugins exibidos em lista plana; canal Master agora permite escolher e salvar uma cor |
| **Doc 1.55** | Favoritos VST com filtro/persistência; paleta de cores por trilha salva em `.std`, aplicada aos clips e integrada a undo/redo |
| **Doc 1.54** | Volume Master: ganho ampliado a +24 dB; Amount/Rate/Phase/Shape contínuos, modulação L/R com fase estéreo e visualização em tempo real |
| **Doc 1.53** | Volume Master: ganho de -60 a +12 dB com migração de automações antigas; indicador de balanço centralizado; controle Bass Freq removido |
| **Doc 1.52** | Volume Master unificado com Auto Pan e recursos Utility; Pan Master removido como efeito separado, projetos e automações legados migrados |
| **Doc 1.51** | Volume Master e Pan Master nativos no navegador/banner; parâmetros editáveis e automatizáveis, estado persistente em projetos e duplicação entre trilhas |
| **Doc 1.50** | Drum Rack arrastável para canais MIDI, com undo/redo, limpeza individual por Delete, confirmação de limpeza total, feedback visual e transporte com Espaço ao focar o plugin; autoplay padrão no navegador de grooves |
| **Doc 1.49** | Drum Rack restrito às 15 notas do teclado, pads com as teclas correspondentes e cards nativos com banner |
| **Doc 1.48** | Drum Rack com 128 notas MIDI em bancos de 16, seleção/edição de pad, One-Shot e Classic com loop sustentado, e migração de estado legado |
| **Doc 1.47** | Autosave de sessão completa a cada 2 minutos, duas gerações em AppData, recuperação oferecida na inicialização e remoção após saída normal |
| **Doc 1.46** | Fade de segurança curto (4 ms) no início dos clips de áudio; controles de mixer acompanham em tempo real os valores automatizados de volume, pan e mute |
| **Doc 1.45** | Monitor ao vivo de automação e curvas simultâneas; atualização segura de parâmetros VST3 e restauração de valores ao parar; roteamento de áudio tolerante a plugins sem canais de áudio |
| **Doc 1.44** | Automação por breakpoints no Arrangement para mixer e parâmetros VST3; atalho A, edição com snap e persistência de envelopes em `.std` |
| **Doc 1.43** | Menu de preferências com dispositivo/buffer/canais de áudio, pastas e scan VST3, e opção persistente de fades curtos nas bordas de áudio importado |
| **Doc 1.42** | Clique na parte superior seleciona o clip inteiro; clique no conteúdo MIDI/áudio posiciona o playhead no ponto, e arraste seleciona tempo através de vários clips/faixas; indicadores distintos para clip, região e playhead |
| **Doc 1.41** | Ao selecionar um clip MIDI/áudio, Play inicia do seu começo, em vez da posição arbitrária do clique dentro dele |
| **Doc 1.40** | Arrastar uma seleção múltipla move todos os clips; Ctrl+arrastar copia o conjunto; clique simples redesenha o destaque do clip selecionado |
| **Doc 1.39** | Ctrl+arrastar copia seleção múltipla de clips MIDI/áudio como conjunto; preview de cada destino e cópia com substituição por snapshots |
| **Doc 1.38** | Delete/Backspace remove simultaneamente as faixas selecionadas; conector colorido identifica as faixas-filhas e o grupo a que pertencem |
| **Doc 1.37** | Shift-clique em cabeçalho seleciona todas as faixas entre a âncora e o destino; Ctrl/Cmd+Shift adiciona o intervalo à seleção |
| **Doc 1.36** | Auto-scroll nas bordas do Arrangement durante movimento/cópia de clips e seleção por intervalo; expande a linha do tempo ao atingir o fim |
| **Doc 1.35** | Régua inferior do Arrangement exibe tempo em mm:ss e leitura de posição, sincronizada ao BPM, zoom e rolagem horizontal |
| **Doc 1.34** | Teclado MIDI do computador ignora teclas com Shift/Ctrl/Cmd/Alt, evitando interferir com atalhos; indicador permanece sem foco e sem interceptar mouse |
| **Doc 1.33** | Ctrl+arrastar pode substituir a própria origem no destino final; o trecho sobreposto é substituído sem alterações durante o gesto |
| **Doc 1.32** | Arraste de clips usa prévia sem aplicar substituições durante o gesto; Ctrl+cópia preserva a origem e recusa sobreposição dela mesma na mesma trilha |
| **Doc 1.31** | Ctrl+arrastar copia clips sobre conteúdo ocupado com substituição parcial; inclui prévia visual de destino e aplica substituição parcial a drops de áudio |
| **Doc 1.30** | Movimento de clips MIDI/áudio substitui apenas a região sobreposta e preserva as partes restantes; documenta que drops de arquivos externos ainda precisam ser tratados |
| **Doc 1.29** | Fila de features do usuário consolidada em §4.3; documenta itens concluídos, parciais e pendentes e substitui a referência a um plano ausente |
| **Doc 1.28** | Recolher/expandir trilhas individualmente; ao recolher grupo, ocultar as trilhas-filhas; estado persistido em `.std` |
| **Doc 1.27** | Ctrl+D com clips/intervalo selecionados substitui o conteúdo no destino sem deslocar clips em outras faixas |
| **Doc 1.26** | Grade adaptativa do Arrangement acompanha o zoom; Ctrl+5 alterna entre grade adaptativa e fixa |
| **Doc 1.25** | Ctrl+D sem clips selecionados duplica a faixa MIDI/áudio com clips, mixer, roteamento e plugins; opção adicionada ao menu de contexto |
| **Doc 1.24** | Grupos planos de faixas implementados como barramentos reais com mixer/efeitos, roteamento e persistência compatível; Ctrl+G / Ctrl+Shift+G e menu de contexto |
| **Doc 1.23** | Seleção múltipla de faixas pelo cabeçalho; Solo aplica-se às faixas selecionadas e Ctrl+clique permite solos aditivos |
| **Doc 1.22** | Consolidar seleção de áudio renderiza a faixa após seus plugins e antes do mixer/Master; inclui progresso, cancelamento e teste offline |
| **Doc 1.21** | Ctrl+L desativa o loop quando já está ligado; quando desligado, define o loop pelo clip/trilha selecionado e o ativa |
| **Doc 1.20** | Janelas de plugins ficam no topo enquanto o MaXXXtudio está ativo, sem restaurar minimizadas; Espaço e Shift+Espaço controlam o transporte mesmo com o foco no editor de plugin |
| **Doc 1.19** | Janelas abertas de plugins voltam à frente da janela principal ao ativar o MaXXXtudio; janelas minimizadas não são restauradas |
| **Doc 1.18** | Shift+Espaço retoma diretamente da posição capturada ao pausar ou pressionar Stop, inclusive com loop e seleção |
| **Doc 1.17** | Atalho `0` no Piano Roll aceita teclado numérico e encaminha a ação para as notas selecionadas quando a grade tem foco |
| **Doc 1.16** | Ctrl+C/X/V para clips de áudio e MIDI, com colagem em outra trilha compatível |
| **Doc 1.15** | Exportação offline do Master em WAV 24-bit com cauda configurável e progresso/cancelamento |
| **Doc 1.14** | Zoom vertical e enquadramento pela visão geral; bandeiras de locator mais visíveis; Del remove o locator mais recente quando nenhum está selecionado |
| **Doc 1.13** | Ao pressionar Espaço com um intervalo temporal selecionado, a reprodução inicia no começo da seleção |
| **Doc 1.12** | Clique no fundo do Arrangement posiciona o cursor na grade; arrastar seleciona um intervalo com feedback visual, conforme o manual do Live |
| **Doc 1.11** | Teclado MIDI do computador conforme Live: modo M, notas A–L, oitava Z/X e velocidade C/V; removida a configuração incorreta de caminhos customizados VST3 |
| **Doc 1.10** | Visão geral navegável no topo do Arrangement; a configuração de caminhos VST3 customizados desta versão foi retirada na 1.11 por estar fora do requisito |
| **Doc 1.9** | Visão geral navegável no topo do Arrangement, rolagem inferior removida, gesto vertical de zoom com direção revisada e marcador de locator com ícone de bandeira |
| **Doc 1.6 / Etapa c** | Escaneamento VST3 em `ThreadPool`, progresso no registry, cancelamento e encerramento seguro do worker |
| **Doc 1.7 / Etapa d** | Parse/serialização de projeto no worker, progresso global e tarefa mantida até restaurar áudio/plugins |
| **Doc 1.8** | Zoom e navegação por arrasto nas réguas do Arrangement e Piano Roll; sessões salvas como `.std` |
| **Doc 1.5 / Etapa b** | Carregamento assíncrono de plugin usa `TaskScope` e mostra indicador no slot da faixa; `DeviceView` dá cursor de cópia durante o drag |
| **Doc 1.4 / Etapa a** | `TaskRegistry`/`TaskScope`, indicadores por target, barra global cancelável e simulação em worker; gestos de edição não geram avisos centrais |
| **Marco 1** | Host VST3 mínimo + piano roll básico + modo escala; núcleo com testes |
| **Marco 2** | Transporte (play/pause/stop/loop/BPM), clip tocando no plugin, scanner automático de VST3, navegador, atalhos do Live (copiar/colar, marcador de inserção, tripleto, K, etc.), regra de sobreposição de notas |
| **Doc 1.3** | Recebidas as 3 imagens de referência do Live; **DEC-4 revisada** (plugins agrupados por **pasta**, não por fabricante), menu de contexto do piano roll especificado (F1.8), Pitch Lock no modo desenho, estrutura do navegador (Collections/Categories/Places) — tudo no plano, seção 13 |
| **Doc 1.2** | Criado `PLANO_DE_ACAO_FASE_4.md` (Fases 0–6) a partir do feedback do Marco 3; o plano define a ordem vigente e antecipa itens dos Marcos 7/8 (grade, locators, seleção de região, quantize) |
| **Doc 1.1** | Adicionada a trilha V (identidade visual) e a §19 (paleta, estados, ícones, logo) com base nos materiais do dono; nova pegadinha sobre `currentColor` no JUCE |
| **Marco 3** | Vista de arranjo com várias trilhas e clips, cadeia de plugins por trilha (instrumento + efeitos), mixer básico (volume/mute/solo/medidor), filtros Todos/Instrumentos/Efeitos, teclas que acendem, zoom do piano roll (botões/Alt+roda/arrastar régua), botão voltar ao início, F6/Shift+Tab/F12, janela de plugin com minimizar |

---

## 18. Apêndices

### 18.1 Estrutura de pastas

```
maxxxtudio/                   (raiz do repositório)
├─ CMakeLists.txt             (JUCE 8.0.15 + Catch2 v3.16.1 via FetchContent)
├─ README.md   .gitignore
├─ docs/MAXXXTUDIO_SPEC.md    (este documento)
├─ core/                      (C++ puro)
│   ├─ Note.h  Clip.h/.cpp  Scale.h/.cpp  History.h/.cpp
│   ├─ Sequencer.h/.cpp       (TransportClock + Sequencer)
│   └─ Arrangement.h/.cpp     (Placement, Track, flatten)
├─ tests/                     (Catch2: Scale, Clip, Sequencer, Arrangement)
└─ app/                       (JUCE)
    ├─ Main.cpp  MainComponent.*  Theme.h
    ├─ AudioEngine.*          (SequencerGraph, TrackSource, TrackMixer, AudioEngine)
    ├─ ProjectModel.*         RollModel.*
    ├─ ArrangementView.*      PianoRollEditor.*   DeviceView.*   BrowserPanel.*   TransportBar.*
    └─ PluginScanner.*
```

### 18.2 Tamanhos aproximados (linhas)
`PianoRollEditor.cpp` 729 · `ArrangementView.cpp` 604 · `MainComponent.cpp` 479 · `AudioEngine.cpp` 350 · `RollModel.cpp` 240 · demais < 160.
> Se algum arquivo crescer demais (> ~800 linhas), **dividir por responsabilidade** (ex.: separar `NoteGrid`, `KeyColumn`, `RulerBar`, `VelocityLane` em arquivos próprios).

### 18.3 Glossário rápido
- **Beat:** semínima. **Compasso (bar):** 4 beats (4/4 fixo hoje). **Grade:** subdivisão para encaixe (snap). **Fold:** esconder linhas do piano roll. **Insert marker:** marcador de inserção (onde cola/onde o play começa quando parado). **Placement:** clip posicionado numa trilha. **Flatten:** converter clips em notas de tempo absoluto. **Block plan:** divisão do bloco de áudio em trechos de tempo (por causa do loop).

### 18.4 Contrato de entrega de cada sessão de trabalho (copiar na resposta final)

```text
✔ O que foi feito:        (lista curta)
✔ Arquivos alterados:     (lista)
✔ Testes automáticos:     (quantos, passaram?)
✔ Compilou? (SO/ferram.): sim/não
✔ Verificado visualmente: sim/não (como)
✘ NÃO testado:            (áudio real, plugins, Windows, etc.)
→ Próximo passo sugerido: (tarefa do §14)
→ Como atualizar:         (comandos exatos)
```

---

## 19. Identidade visual (especificação do dono)

> Fonte: imagem de referência do ícone fornecida pelo dono. **Tratar como requisito.**

### 19.1 Paleta de referência

| Papel | Cor | Hex | Contraste do ícone/texto sobre o fundo `#343638` | sobre painel `#292B2D` |
|---|---|---|---|---|
| Fundo principal | Cinza grafite | `#343638` | — | — |
| Painéis | Grafite profundo | `#292B2D` | — | — |
| Botões/controles | Grafite escuro | `#242628` | — | — |
| Ícones principais | Cinza-claro | `#E6E6E6` | 9,7:1 | 11,4:1 |
| Texto secundário | Cinza médio | `#A5A7A8` | 5,0:1 | 5,9:1 |
| Reprodução/ativo | Azul | `#66A3FF` | 4,8:1 | 5,6:1 |
| Tarefa em background | Verde | `#55C982` | — (indicador, não texto) | — (indicador, não texto) |
| Gravação | Vermelho | `#E85B5B` | **3,5:1** | 4,1:1 |
| Alertas | Amarelo | `#F2BD50` | 7,0:1 | 8,2:1 |

Observações de acessibilidade: o **vermelho** passa no mínimo de 3:1 para **ícones**, mas **não** atinge 4,5:1 como **texto** sobre `#343638` — usar vermelho em ícones/indicadores, e texto vermelho só sobre os painéis mais escuros ou em negrito/maior. **Não comunicar estado só por cor** (combinar com forma, fundo, tooltip ou texto).

### 19.2 Estados dos controles (proposta a validar com o dono)

| Estado | Ícone | Fundo do botão |
|---|---|---|
| Normal | `#E6E6E6` | `#242628` |
| Hover | `#FFFFFF` | `#2C2E31` (um passo mais claro) |
| Pressed | `#E6E6E6` | `#1D1F21` (um passo mais escuro) |
| Disabled | `#A5A7A8` a ~40% de opacidade | `#242628` |
| Ligado/ativo | `#66A3FF` **+** fundo/contorno distinto | `#242628` com borda `#66A3FF` |
| Gravando | `#E85B5B` **+** forma preenchida | `#242628` |

### 19.3 Biblioteca entregue (28 ícones, viewBox 24×24, traço 1,8, `currentColor`)

- **Transporte:** play, stop, pause, record, rewind, fast-forward, loop, metronome
- **Edição:** pointer, pencil, eraser, cut, copy, move, select-region, split
- **Mixer/produção:** mixer, volume, mute, pan, level-meter, automation, keyboard, waveform
- **Marcadores:** flag (locator)

**Ícones que a UI atual precisa e ainda não existem (pedir na próxima rodada):** solo; armar gravação (arm); adicionar trilha; apagar; plugin/dispositivo; instrumento vs efeito; bypass; zoom in / zoom out; escala (scale); fold; destacar escala; grade/snap; quantizar; pré-escuta (preview); desfazer / refazer; abrir / salvar / novo; configurações; buscar; atualizar/rescan; setas/chevrons (expandir/recolher); minimizar / fechar; ir ao início (go-to-start: pode reaproveitar `rewind` com barra).

### 19.4 Diretrizes de uso (do dono)

1. 24 px é o tamanho-base; 16–18 px em botões compactos; 28–32 px em destaque.
2. Área clicável maior que o desenho (botão de 36–40 px).
3. O controlador deve ser visto de frente, sem perspectiva lateral, e ficar centralizado no canvas quadrado. O teclado deve ocupar a maior parte do ícone; `MX` é uma assinatura pequena no canto superior esquerdo. Manter três teclas brancas e as duas pretas completas e visíveis, com contorno ciano luminoso na primeira tecla preta.
4. Usar a imagem fornecida como referência de estilo, não como recorte fotográfico. Manter a silhueta escura e fundo transparente; não acrescentar a palavra `Studio`.
5. Se o renderizador não herdar cor: gerar variantes com `stroke`/`fill` explícitos (é o caso do JUCE — ver §12.13).

### 19.5 Logo

**MaXXXtudio** combina “Max” e “Studio” e é pronunciado “maks-túdio”. A assinatura visual curta é `MX`; o ícone do DAW combina essa assinatura com o teclado MIDI frontal. A grafia da marca não deve ser confundida com seus identificadores internos legados (`MaXXXtudio`).
