# Mudanças

## [0.9.1]

- Windows: herói, partidas salvas, mods e opções passam para `%APPDATA%\Etheria`. Na 0.9.0 eles ficavam
  na pasta padrão do instalador, que é apagada ao atualizar ou desinstalar. Os dados são copiados na
  primeira abertura; **quem instalou a 0.9.0 pelo instalador deve abrir antes esta versão pelo `.zip`**.
- Windows: a atualização mantém a pasta escolhida na instalação.

## [0.9.0]

Primeira versão pública, para Android e Windows.

- Motor próprio em C++20 e Vulkan que lê os arquivos do Warlords Battlecry III 1.03.
- Batalha avulsa com as 16 raças, até 8 lados, times, herói persistente e partidas salvas.
- AMD FSR 1.0, contornos suaves, filtros de imagem e qualquer resolução ou formato de tela.
- Controles de toque no Android; mouse e teclado no Windows.
- Painel de trapaças durante a partida.
- Mods de raças, tropas, prédios, mapas e imagens.
- Atualização automática pelo GitHub, com verificação SHA-256.
- Português, inglês e espanhol.

Ainda não há campanha nem jogo em rede. No Windows o jogo foi conferido em execução; no Android, esta é
a primeira versão a ir para um aparelho. Se algo falhar, **Ajustes → Copiar o registro** ajuda a relatar.
