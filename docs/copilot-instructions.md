# Regras de UI do MaXXXtudio

- Todo plugin usa a biblioteca src/ui/MxUi. Nunca desenhar knob, painel,
  LED, botão ou medidor à mão dentro de um plugin.
- Nenhuma cor fixa: usar apenas tokens da MxSkin e do tema atual.
- Tamanho de knob: enum S/M/L.
- Glow, sombra e textura sempre cacheados em juce::Image.
- Imagens de knob e painel nunca são rotacionadas; só o indicador gira.
- Nunca mudar DSP, IDs de parâmetro nem estado salvo ao mexer na UI.
- Um plugin por vez; compilar antes de seguir para o próximo.
- Ao criar um plugin novo, seguir docs/ui-guidelines.md.