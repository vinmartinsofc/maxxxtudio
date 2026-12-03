```
Implemente o padrão completo de seleção, edição e navegação estilo Windows Explorer / Desktop na ArrangementView do MaXXXtudio (C++ / JUCE), cobrindo todas as pistas (MIDI e Áudio) simultaneamente:

1. MULTI-SELEÇÃO ESTILO WINDOWS:
- Clique simples seleciona 1 clipe; Ctrl+Clique adiciona/remove clipes individuais em qualquer pista; Shift+Clique seleciona o intervalo entre o clipe âncora e o clicado.
- Arrastar no fundo vazio (Marquee / Rubber-Band) além de marcar a Time Selection deve selecionar TODOS os clipes (MIDI e Áudio) de TODAS as pistas que intersectam o retângulo (com Ctrl+Drag somando à seleção existente).
- Ctrl+A seleciona todos os clipes de todas as pistas; Esc limpa a seleção.

2. DRAG & DROP MULTI-PISTA COM MODIFICADORES DINÂMICOS:
- Arrastar um clipe selecionado move todos os clipes selecionados mantendo suas distâncias relativas de tempo e pista (respeitando o Grid/Snap, com Alt desativando o Snap temporariamente).
- Segurar Ctrl a qualquer momento durante o arraste (mesmo pressionado no meio do movimento) alterna em tempo real para o modo CÓPIA (mantém originais intactos, exibe badge 'COPY' + cursor CopyingCursor, e ao soltar cria clones independentes em todas as pistas envolvidas).
- Segurar Shift durante o arraste trava o eixo (apenas horizontal no tempo ou apenas vertical entre pistas); Esc durante o arraste cancela e devolve tudo à origem.

3. CLIPBOARD E ATALHOS DE TECLADO WINDOWS:
- Implemente Ctrl+C (copiar clipes selecionados ou trecho da Time Selection em todas as pistas preservando offsets relativos de tempo e pista), Ctrl+X (recortar), Ctrl+V (colar na posição do Playhead/cursor mantendo alinhamento multi-pista), Ctrl+D (duplicar imediatamente após a seleção), Delete/Backspace (excluir), Ctrl+E (dividir/split clipes no Playhead), Ctrl+J (consolidar) e F2 (renomear clipe inline com TextEditor).
- Agrupe cada operação em lote em uma única transação do juce::UndoManager para que Ctrl+Z e Ctrl+Y / Ctrl+Shift+Z desfaçam/refaçam tudo atomicamente.

4. MENU DE CONTEXTO (BOTÃO DIREITO):
- Adicione juce::PopupMenu ao clicar com o botão direito na ArrangementView com: Recortar (Ctrl+X), Copiar (Ctrl+C), Colar (Ctrl+V), Duplicar (Ctrl+D), Dividir no Playhead (Ctrl+E), Consolidar (Ctrl+J), Renomear (F2) e Excluir (Del).

Compile com CMake e Ninja ao final e valide que não há erros.
```