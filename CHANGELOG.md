# Mudanças

## [0.18.3]

**Alarme falso de antivírus no Windows**

- Os antivírus que usam o motor da BitDefender marcavam o `etheria-engine.exe` com um nome genérico
  (`Gen:Variant.Lazy`). O programa tinha 4 MB, e a arte comprimida dentro dele, 54: parecia um vírus empacotado.
- A arte agora fica em dois arquivos ao lado do motor, `heroes.pack` e `files.pack`, e o motor mostra nome, versão e
  autor nas propriedades do arquivo. O jogo é o mesmo.
- Se um desses arquivos faltar, o aplicativo avisa e pede para reinstalar.

Em rede é preciso que todos tenham a 0.18.3.

## [0.18.2]

**Poções do herói**

- O cinto acima do minimapa foi refeito: uma moldura da largura do minimapa, botões maiores e a quantidade em número
  grande. Os frascos são novos, um de cura e um de mana, e ficam vazios quando acabam.
- Uma barra embaixo de cada frasco mostra a vida e a mana do herói, para saber a hora de beber. Com menos de 35% da vida,
  o botão da cura pulsa em vermelho.
- As teclas aparecem nos botões: H, M, I e J. O inventário e a loja usam os mesmos frascos.

**Som**

- O tambor que não parava em **Retomar a fenda** e **Defender a fenda** era o trovão da tempestade: o mapa o pede a cada
  segundo, ele dura dez, e as cópias se empilhavam. Agora ele só volta depois de terminar, mais baixo e com um intervalo
  sorteado. O clarão na tela acompanha o trovão, em vez de piscar a cada segundo.
- Nenhum efeito longo toca mais de duas vezes ao mesmo tempo, em qualquer mapa.

Em rede é preciso que todos tenham a 0.18.2.

## [0.18.1]

**Batalhas rejogáveis da campanha**

- Cada batalha diz se é **Rejogável** ou **Só uma vez**, na lista do lugar e na janela antes da luta. A rejogável fica
  aberta, e cada vitória paga a recompensa de novo. A outra não volta depois da vitória.
- No mapa, a seta azul marca os lugares com batalhas rejogáveis, e o losango dourado, os que ainda têm uma de uma vez
  só. A legenda fica no canto. As marcas só aparecem nos lugares por onde você já passou.
- O cartão **Batalhas rejogáveis** junta todas, com o lugar e a recompensa. Tocar numa mostra o lugar no mapa ou, se
  você já está lá, abre a batalha.
- Ao escolher um lugar visitado, o painel mostra as batalhas de lá sem precisar viajar.
- São 26 em toda a campanha, mais o torneio de Bartonia, que recomeça depois da última rodada.

Em rede é preciso que todos tenham a 0.18.1.

## [0.18.0]

**Baús como no jogo original**

- O herói encosta num baú e o inventário abre com o que há dentro: até quatro itens. Você escolhe o que vestir, o que
  guardar na mochila e o que deixar, e pode trocar um item seu por um do baú. Antes, o herói levava tudo sem perguntar.
- Os espaços onde o item cabe ficam verdes. Dois cliques, ou dois toques, vestem ou guardam de uma vez.
- O baú vazio fica aberto no mapa, e dá para deixar itens nele ou num baú novo ao lado do herói.
- Arte nova, fechado e aberto. Com os heróis originais escolhidos em **Ajustes**, aparece o baú original.
- Quando o herói morre, as poções ficam com ele; só a mochila cai no baú.

**Partidas salvas**

- **Carregar**, dentro da partida, mostra todas as partidas salvas: as avulsas, as do tutorial e as de cada campanha.
  Antes, só as da mesma partida apareciam. Ao abrir outra, a atual fica guardada no automático.
- A campanha e o tutorial também têm **Salvar** e **Carregar** no menu, com seis posições para cada campanha.
- O automático e o rápido de uma partida não apagam mais os de outra.

**Arte**

- 21 retratos dos personagens da história refeitos. Os originais continuam a um toque, em **Ajustes** ou no menu da
  partida.
- As flechas e os outros projéteis apontam para onde voam, nas 16 direções. Antes, muitos voavam de lado.
- O herói recriado não volta mais ao modelo antigo quando fica parado ou converte uma construção.

**Editor de mapas**

- Um espaço no começo ou no fim de uma mensagem não muda mais o arquivo do mapa quando ele é reaberto.

Em rede é preciso que todos tenham a 0.18.0.

## [0.17.0]

**Editor de mapas**

- Tela **Mapas**: comece de um campo vazio, de um mapa sorteado ou de um mapa do jogo, no celular ou no PC. Há quatro
  tamanhos, de 64 a 256 células.
- 15 terrenos, com as bordas acertadas sozinhas, e mais estradas, muretas, pontes, montanhas e ruínas.
- Enfeites, construções, tropas de todas as raças, feras e baús. Cada lado tem raça, time, recursos e a máquina no nível
  que você quiser.
- **Acontecimentos**: uma condição (tempo, chegada a um lugar, morte, construção…) e até quatro efeitos, como
  mensagens, reforços, contagens, vitória e derrota. São os mesmos dos mapas da campanha.
- **Conferir o mapa** aponta o que impede ou atrapalha a partida, e **Testar** joga nele e volta ao editor.
- Desfazer e refazer, cópia automática a cada minuto e a lista de atalhos em **Atalhos**.
- Os mapas ficam em arquivos `.SCN`, o formato do jogo original. Dá para trazer e levar mapas entre aparelhos.
- Seus mapas aparecem na batalha avulsa e em rede. Quem entra na sala sem o mapa o recebe do anfitrião.

**Partida**

- A neve mostra o desenho dela: antes, o brilho das luzes a deixava quase toda em branco puro.
- A partida salva num mapa seu guarda uma cópia dele, e abre mesmo que o mapa mude ou seja apagado.
- Um lado que já tem castelo no mapa não ganha outro. Isso muda duas batalhas da campanha, Kalpaxotl e Lunarion, que
  tinham um castelo repetido.
- Em rede é preciso que todos tenham a 0.17.0.

## [0.16.0]

**Jogo em rede**

- Até oito jogadores, entre celulares e PCs, na mesma rede ou pela internet. Um abre a sala na tela **Em rede** e os
  outros a encontram sozinhos na rede local, ou entram pelo endereço.
- O anfitrião escolhe o mapa e as regras, fecha lugares, põe a máquina onde quiser, tira quem atrapalha e pode pôr
  senha. Cada um escolhe raça, time, cor, recursos e lugar, e marca quando está pronto.
- Cada jogador leva o próprio herói, que ganha experiência e itens como nas outras partidas. Quem enfrenta um herói de
  nível maior começa com mais tropas; dá para desligar, ou usar heróis emprestados do mesmo nível.
- Conversa na sala e na partida (`Enter`, ou o balão no toque), para todos, aliados ou inimigos, com frases prontas que
  cada um lê na sua língua.
- Quem cai é substituído pela máquina e pode voltar. Se a sala acabar, a partida segue contra a máquina.
- Em rede não há pausa, salvamento nem trapaças, e todos precisam da mesma versão, das mesmas regras e do mesmo mapa.

**Capturar a bandeira**

- A condição de vitória que faltava, em rede ou contra a máquina: cada lado tem uma bandeira, que o herói ou o general
  converte, e vence o time que tiver todas.

## [0.15.0]

**Classes e habilidades**

- As 28 classes do jogo original, em quatro grupos: guerreiros, ladinos, sacerdotes e magos. Raça e classe mudam os
  atributos, a vida, o mana e a armadura do herói.
- Cada herói tem até dez habilidades, cinco da raça e cinco da classe, que abrem com o nível. São 102 no total.
- A cada nível, 1 ponto de atributo e 1 de habilidade, no aplicativo ou durante a batalha. **Distribuir por mim** gasta
  todos de uma vez.
- Ficha do herói na partida (`F6`, ou o botão Pontos).
- Os heróis que você já tem ficam no nível em que estão: basta escolher a raça e a classe, e o que foi gasto volta em
  pontos. Isso vale também para as campanhas em andamento.

**Magias**

- As 130 magias do original, das 13 escolas, no lugar das 18 de antes, cada uma com efeito visual.
- Livro de magias (`F7`), com o custo, a chance e os pontos que faltam para aprender cada uma.
- O custo, a chance, o alcance e a espera seguem o original. As magias saem em volta do herói, até o raio de comando.
- As bênçãos aparecem ao lado do retrato, com o tempo que falta.
- A máquina escolhe uma classe que combina com a raça dela e conjura conforme a situação.

**Itens, missões e campanha**

- Os itens e as bênçãos que dão habilidades agora dão essas habilidades, em vez de um bônus parecido.
- Os santuários ensinam habilidades, como no original.
- As trapaças da campanha e da tela Herói mudam a classe, cada habilidade e os pontos, ou liberam todas as magias.

**Mudanças que você vai notar**

- Carisma agora rende raio de comando mais devagar (1 célula a cada 4 pontos), e a conversão depende da destreza, como
  no original.
- Partidas salvas nas versões anteriores abrem, e o herói delas recebe a classe que combina com o atributo mais alto
  dele, com os pontos para distribuir.

## [0.14.0]

**Vídeos do jogo original**

- O logotipo, a abertura e os oito episódios da campanha tocam no aplicativo, com a narração e legendas nas três
  línguas. Eles saem da pasta `Video` da sua cópia; nada vem no Etheria.
- O logotipo e a abertura passam quando o programa abre. Um toque pula, e **Ajustes** desliga.
- A tela História tem a lista completa, para rever quando quiser.

**Tutorial**

- O tutorial do jogo original está no Início: da primeira mina à vitória, com seta no mapa e os textos adaptados
  ao teclado e ao toque. O herói é emprestado, e o seu não muda.

**Itens, missões e lojas dentro da batalha**

- O herói tem mochila, 11 lugares para vestir itens e poções de vida e de mana. Baús, missões, lojas e chefes de
  covil dão itens dos 225 do jogo, e o que ele carrega fica para a próxima batalha.
- Santuários e mausoléus oferecem as missões do original, com recompensas em recursos, tropas, itens, pesquisas e
  magias. É o primeiro jeito de aprender as 12 magias sem trapaça.
- Os covis soltam feras atrás de quem estiver por perto. Destruí-los chama o chefe, que leva um item.
- Na campanha, os itens em uso vão para a batalha, e o que o herói achar volta com ele.

**Batalha avulsa**

- 12 condições de vitória: padrão, assassinato, fortaleza, rei do castelo, mercadores, arrasar tudo, matar todos,
  festa da demolição, festa da pancadaria, contra a horda, batalha dos titãs e batalha campal.
- Mapas sorteados: tamanho, dez terrenos, minas, templos, feras, lugares e torres no começo.
- A máquina tem os seis níveis do original, de Escudeiro a Imperador.
- Opções novas: tropas no começo, recursos por lado, herói emprestado do nível 4 ao 50, névoa, missões, baús, tempo
  que muda, nível máximo do castelo ou nenhum castelo, torres reforçadas, rendição da máquina, proibições e o
  desafio "Eu sou o maior!".

**Comando das tropas**

- Oito formações, sete atitudes, guarda e o grupo no passo do mais lento.
- Botão direito numa tropa da grade, ou o botão da espiral no toque, faz o prédio treiná-la sem parar.
- O herói também constrói, menos torres e muros. Prédios podem se consertar sozinhos.
- Dá para mandar recursos a um aliado, e a gente guardada numa torre soma ao ataque dela.

**Correções**

- Melhorar uma construção agora conta para os objetivos do cenário.
- Os templos destruídos voltam a ser neutros, em vez de sumir.
- A barra de conversão de uma mina não aparece mais no escuro.

## [0.13.1]

- No Windows, clicar ou arrastar no minimapa agora leva a câmera para aquela região. Antes, só o botão direito
  funcionava nele, para mandar as tropas.
- O minimapa entrou na lista de atalhos.
- Todas as raças têm suas tropas em **Trapaças → Criar tropas**, inclusive o Império e os Senhores da Peste, que
  apareciam vazios, e os Anões Negros, que só tinham uma. Máquinas, dragões e titãs agora ficam na raça que os treina,
  e os elementais e os bichos do mapa, na aba Outras.
- A mesma falha deixava essas raças sem tropas para escolher com os pontos de exército da campanha, e a máquina sem
  tropas iniciais quando jogava com elas. Também está corrigido.

## [0.13.0]

**Efeitos novos**

- Fogo, raios, explosões, fumaça e ondas de choque foram refeitos e saem na resolução da tela. Antes eram os
  desenhos pequenos do jogo, ampliados.
- As 18 magias têm visual próprio. Construções muito feridas e tropas em chamas queimam de verdade, e prédios
  desabam em poeira e destroços.
- Os efeitos originais continuam em **Ajustes → Imagem → Efeitos** e nas opções da partida.

**Magias**

- 12 magias novas para o herói: Anel de Fogo, Tempestade de Gelo, Nuvem de Veneno, Rajada Psíquica, Assombro,
  Chama da Alma, Poder da Terra, Tomar Minas, Portão Demoníaco, Chamado das Pedras, Chamado de Kargoth e
  Armagedom. Por enquanto o herói as aprende pelas trapaças.

**Trapaças fora da partida**

- Na campanha, o botão da varinha, ao lado das coroas, abre um painel com dinheiro, pontos de exército, todos os
  itens e conjuntos do jogo, magias, a amizade de cada povo e o herói: nome, raça, nível e atributos.
- O herói das batalhas avulsas também pode ser editado, na tela Herói.
- O painel some junto com o das caveiras, em **Ajustes → Durante o jogo → Painel de trapaças**.

**Seleção**

- Um X no canto do painel de seleção solta o herói ou as tropas. No Android, o botão voltar faz o mesmo.
- O botão + avisa o que faz ao ser ligado, e segurar qualquer botão da coluna da esquerda mostra para que ele serve.

## [0.12.0]

**Escolha do herói**

- A tela Herói mostra os 17 heróis, um por raça, e o escolhido luta na próxima batalha avulsa. Antes só aparecia
  o da última partida.
- Os 90 retratos do jogo original podem ser usados pelo herói das batalhas avulsas e pelo da campanha. O retrato
  aparece no aplicativo e na partida.

**Viagem pelo mapa, como no original**

- O herói da sua raça anda pela estrada, e um barco faz os trechos de mar, com os sons de viagem do jogo e os
  anéis vermelhos do marcador.
- Durante a viagem o mapa ocupa a tela, a câmera acompanha e os dias passam um a um. Um toque no mapa apressa a
  chegada.
- Numa emboscada o herói para no meio do caminho.
- Batalhas, conversas, tavernas, lojas, séquito e treinos tocam os sons do original ao abrir.

**Correções**

- Android: a barra de navegação e o relógio do sistema seguem as cores do aplicativo, e sumiu a faixa vazia acima
  da barra de baixo.
- O mapa da campanha não interrompe mais o gesto de aproximar com dois dedos.
- O botão Continuar da lista de campanhas não quebra mais a palavra em telas estreitas.

## [0.11.0]

**Caçadores de Demônios**, a 17ª raça, feita para o Etheria.

- Antonius Ravel, de Mistress of Blood, é o herói. Sete tropas próprias, sete construções com castelo de cinco
  níveis, torre, retratos e história. Joga em batalha avulsa, com ou contra a máquina.
- Vozes em português, inglês e espanhol, e sons próprios para tropas e construções. Em espanhol, o eremita e o
  capitão ainda falam em inglês.

**Heróis recriados.** As 17 raças têm herói novo em alta resolução, no retrato e na partida, com todas as animações
e a cor do time. Os originais continuam disponíveis em Ajustes, no aplicativo ou durante a partida.

**História.** Tela nova com um texto para cada povo e a linha do tempo do jogo original.

**Três línguas de verdade.** Tropas, construções, magias, itens, missões, conversas e história do jogo aparecem em
português, espanhol ou inglês, sem mistura. A narração gravada da campanha continua em inglês.

**Campanha**

- **The Rift (fase 2) ficou jogável.** Os reforços do inimigo, que deviam vir de tempos em tempos, vinham todos de
  uma vez e sem parar.
- Dá para apagar a campanha atual e começar outra.

**Câmera.** No Windows, com o mouse parado na hora em que a partida abria, a câmera corria para o canto do mapa.

**Partidas e herói**

- Partidas salvas podem ser apagadas, uma a uma ou todas.
- O herói das batalhas avulsas pode ser apagado e refeito do zero.

**Mods:** chaves novas para raças e tropas (`walls`, `versus`, `abilities`, `general`, `info`) e vozes por idioma.

## [0.10.1]

- **Música na abertura.** O tema do jogo toca nos menus do aplicativo, no Android e no Windows, com o volume
  de Ajustes, e fica mais baixo durante as narrações. Também volta na tela de vitória e na de derrota.
- **Música da partida mais audível.** As passagens baixas são levantadas e, no celular, o volume geral da
  música é maior. Se a pasta `Music` não veio na cópia do jogo, o aplicativo e a partida avisam.
- **A resolução muda a vista do mapa**, como no original: escolher 1440p mostra 1440 linhas do mapa, com
  tropas menores e mais campo à vista; 480p aproxima. Antes ela só mudava a qualidade do desenho, quase sem
  diferença na tela. Vale na hora, e em janela o tamanho dela acompanha.
- A roda e a pinça agora também afastam, até metade do tamanho original da arte.
- **Capturas de tela funcionam em tela cheia no Windows.** Saíam pretas.
- **Sombras sem manchas roxas** nos magos, no lich, na guarda negra, na fênix, no elemental da terra e em outras
  tropas.
- **Cor do jogador** nos magos, espectros, liches, fênix, arcontes e elementais, que apareciam sempre em verde.

## [0.10.0]

**Campanha.** A história do jogo original, do prólogo ao último episódio, lida da sua cópia.

- Mapa de Etheria com 42 lugares, estradas e rotas de mar, dias que passam, emboscadas e dicas de para
  onde a história aponta.
- Batalhas da história nos mapas do jogo, com conversas, objetivos e acontecimentos, e batalhas em mapas
  montados na hora a partir dos blocos do jogo.
- Herói da campanha com itens, conjuntos, bênçãos e coroas; séquito que ganha experiência e morre de
  verdade; mercenários, lojas, treino e escolhas.
- Relação com as 16 raças, que abre ou fecha lojas, tavernas e missões.
- Diário, narração das cenas e três campanhas guardadas ao mesmo tempo, em quatro dificuldades.
- Uma batalha interrompida pode ser retomada do último salvamento.

**Durante a partida**

- **Conversão pelo raio.** O herói converte de uma vez todas as construções dentro do raio de comando, que
  cresce com o carisma, e continua até acabar o que houver nele. `Ctrl+C` ou o botão Converter.
- **Raio de comando à vista.** `R` mostra o anel em volta do herói, como no original, e destaca o que ele pode
  converter. No toque há um botão para isso.
- **Girar construções.** `R` (ou o botão Girar) vira o prédio antes de construir. A arte do jogo tem um só
  ângulo por prédio, então são duas direções, uma o espelho da outra.
- **Muros por peça.** A linha de muro usa a peça certa em cada trecho: cantos, deitada e em pé.
- **Resolução de 360p a 8K**, em Ajustes e nas opções da partida. Acima da resolução da tela a imagem é
  desenhada maior e reduzida; no Windows, em janela, ela também define o tamanho da janela.
- **Aba Atalhos**, no aplicativo e nas opções da partida.
- A tecla `R` saiu da grade de comandos, que agora é `QWETYUI`, `ASDFGHJ`, `ZXCVBNM`.

**Também nesta versão**

- Ícone novo.
- A tela inicial leva direto à campanha e diz qual versão e qual formato do jogo são precisos.
- README em português, inglês e espanhol.

As partidas salvas na 0.9.x continuam abrindo.

A história e os nomes aparecem no idioma da sua cópia do jogo. Onde a campanha difere da original está em
[docs/REGRAS.md](https://github.com/Ald3b4r4n/Etheria/blob/main/docs/REGRAS.md#campanha).

Os mapas, as regras e o ciclo aplicativo → batalha → aplicativo foram conferidos por testes automáticos no
Windows. Ninguém jogou a história inteira à mão ainda, e no Android esta versão só foi compilada: se algo
falhar, **Ajustes → Copiar o registro** ajuda a relatar.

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
