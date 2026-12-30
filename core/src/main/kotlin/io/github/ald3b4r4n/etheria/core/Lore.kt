package io.github.ald3b4r4n.etheria.core

/**
 * A história de cada povo, contada pelo Etheria. Os textos são próprios; os fatos (datas, nomes, lugares)
 * são os da linha do tempo do jogo. A dos Caçadores de Demônios junta Etheria ao mundo de Mistress of Blood.
 */
class Tale(val race: String, private val line: Triple<String, String, String>, private vararg val text: Triple<String, String, String>) {
    /** A frase que resume o povo. */
    val motto: String get() = line.now
    val paragraphs: List<String> get() = text.map { it.now }

    private val Triple<String, String, String>.now get() = tr(first, second, third)
}

object Lore {
    fun of(race: String): Tale? = tales.firstOrNull { it.race == race }

    /** A ordem é a da tela: primeiro a raça que nasceu aqui, depois as dezesseis do jogo. */
    val tales: List<Tale> = listOf(
        Tale(
            "X",
            Triple("Os Ravel não esquecem.", "Los Ravel no olvidan.", "The Ravels do not forget."),
            Triple(
                "Em 1032 Mordaine rasgou o véu entre Etheria e o Reino dos Demônios. Os sábios contaram quatro Cavaleiros saindo pelo rasgo e deram a conta por encerrada. Ninguém perguntou para que outros lados ele abria.",
                "En 1032 Mordaine rasgó el velo entre Etheria y el Reino de los Demonios. Los sabios contaron cuatro Jinetes saliendo por el desgarro y dieron la cuenta por cerrada. Nadie preguntó hacia qué otros lados se abría.",
                "In 1032 Mordaine tore the veil between Etheria and the Realm of Daemons. The sages counted four Horsemen coming through and closed the ledger. Nobody asked where else the tear might lead.",
            ),
            Triple(
                "Um desses lados dava para Noctúmbria, um mundo de noite comprida. Lá, no reino de Aldebaran, a família Ravel caça o que sai do escuro há mais tempo do que existem coroas. O sangue dos Ravel queima de verdade, e queima azul: eles chamam esse fogo de Ardor. Foi com ele que, trezentos anos atrás, ao lado da Ordem da Cruz de Prata, fecharam a porta de Carmilla, a Senhora do Sangue. A mesma linhagem que trancou a porta é a única que pode abri-la.",
                "Uno de esos lados daba a Noctumbria, un mundo de noche larga. Allí, en el reino de Aldebaran, la familia Ravel caza lo que sale de la oscuridad desde antes de que existieran las coronas. La sangre de los Ravel arde de verdad, y arde azul: a ese fuego lo llaman Ardor. Con él, hace trescientos años, junto a la Orden de la Cruz de Plata, cerraron la puerta de Carmilla, la Señora de la Sangre. El mismo linaje que cerró la puerta es el único que puede abrirla.",
                "One of those places was Noctumbria, a world of long nights. There, in the kingdom of Aldebaran, the Ravel family has hunted what comes out of the dark since before there were crowns. Ravel blood truly burns, and it burns blue: they call that fire Ardor. With it, three hundred years ago, beside the Order of the Silver Cross, they shut the door on Carmilla, the Mistress of Blood. The line that locked the door is the only one that can open it.",
            ),
            Triple(
                "Na noite da Lua Rubra o selo afrouxou. A vila de Vera Cruz ardeu, e um demônio de asas negras arrancou Louise dos braços do pai, Antonius Ravel. Antonius foi atrás. Seguiu o rastro até onde o chão acabava, ergueu a Lanterna dos Penitentes e viu, do outro lado da fenda, estrelas que não conhecia.",
                "La noche de la Luna Roja el sello se aflojó. La villa de Vera Cruz ardió, y un demonio de alas negras arrancó a Louise de los brazos de su padre, Antonius Ravel. Antonius fue tras ellos. Siguió el rastro hasta donde se acababa el suelo, alzó el Farol de los Penitentes y vio, al otro lado de la grieta, estrellas que no conocía.",
                "On the night of the Red Moon the seal came loose. The village of Vera Cruz burned, and a black-winged demon tore Louise from the arms of her father, Antonius Ravel. Antonius went after them. He followed the trail to where the ground ended, raised the Lantern of the Penitents and saw, across the rift, stars he did not know.",
            ),
            Triple(
                "Não encontrou Etheria vazia. Havia gente da Cruz de Prata deste lado: capitães da Vigília que tinham atravessado dez invernos antes, atrás de uma ordem que ninguém mais confirmava, e que continuavam de guarda. Os eremitas acenderam as lanternas. Os confessores armaram as bestas. Dos canis saíram cães com brasa no pelo; das torres, corvos que sabem voltar. Com pedra de Etheria ergueram a Basílica da Vera Cruz e puseram um anjo para dormir em cima do altar mais fundo.",
                "No encontró Etheria vacía. Había gente de la Cruz de Plata de este lado: capitanes de la Vigilia que habían cruzado diez inviernos antes, tras una orden que ya nadie confirmaba, y que seguían de guardia. Los ermitaños encendieron los faroles. Los confesores cargaron las ballestas. De las perreras salieron sabuesos con brasas en el pelo; de las torres, cuervos que saben volver. Con piedra de Etheria levantaron la Basílica de la Vera Cruz y pusieron un ángel a dormir sobre el altar más hondo.",
                "He did not find Etheria empty. There were folk of the Silver Cross on this side: captains of the Vigil who had crossed ten winters earlier, following an order no one confirmed any more, and who were still standing guard. The hermits lit their lanterns. The confessors loaded their crossbows. Out of the kennels came hounds with embers in their fur; out of the towers, ravens that know the way back. With Etherian stone they raised the Basilica of the True Cross, and laid an angel to sleep over its deepest altar.",
            ),
            Triple(
                "Os outros povos não sabem o que pensar deles. Os Cavaleiros respeitam a cruz e estranham as sombras. Os Altos Elfos reconheceram no Ardor um fogo mais velho que Ehlariel. Os Elfos Negros oferecem ouro por um frasco daquele sangue azul, e os que foram buscá-lo não voltaram. Os Demônios os conhecem pelo nome, e é só deles que falam baixo.",
                "Los demás pueblos no saben qué pensar de ellos. Los Caballeros respetan la cruz y desconfían de las sombras. Los Altos Elfos reconocieron en el Ardor un fuego más viejo que Ehlariel. Los Elfos Oscuros ofrecen oro por un frasco de esa sangre azul, y los que fueron a buscarlo no volvieron. Los Demonios los conocen por su nombre, y solo de ellos hablan en voz baja.",
                "The other peoples do not know what to make of them. The Knights respect the cross and mistrust the shadows. The High Elves saw in the Ardor a fire older than Ehlariel. The Dark Elves offer gold for a flask of that blue blood, and those who went to fetch it did not return. The Daemons know them by name, and speak of no one else in a whisper.",
            ),
            Triple(
                "Os Caçadores não querem trono nem terra. Contam as fendas, fecham uma por uma e perguntam em cada aldeia por uma menina que desenha pássaros. Quando o último rasgo de Mordaine estiver costurado, vão para casa. Até lá, a lanterna fica acesa.",
                "Los Cazadores no quieren trono ni tierras. Cuentan las grietas, las cierran una por una y preguntan en cada aldea por una niña que dibuja pájaros. Cuando el último desgarro de Mordaine esté cosido, volverán a casa. Hasta entonces, el farol sigue encendido.",
                "The Hunters want neither throne nor land. They count the rifts, close them one by one, and ask in every village about a girl who draws birds. When the last of Mordaine's tears is stitched shut, they will go home. Until then, the lantern stays lit.",
            ),
        ),
        Tale(
            "H",
            Triple("Cinco tribos, cinco ordens, uma bandeira quando é preciso.", "Cinco tribus, cinco órdenes, una bandera cuando hace falta.", "Five tribes, five orders, one banner when it matters."),
            Triple(
                "Cinco tribos subiram do sul e viraram as cinco ordens de cavalaria da Agária. Brigam entre si há tanto tempo que escreveram um Código de Guerra para fazer isso direito, e só os Gildinos o esquecem quando convém.",
                "Cinco tribus subieron del sur y se convirtieron en las cinco órdenes de caballería de Agaria. Llevan tanto tiempo peleando entre ellas que escribieron un Código de Guerra para hacerlo como es debido, y solo los Gildinos lo olvidan cuando les conviene.",
                "Five tribes came up from the south and became the five knightly orders of Agaria. They have fought one another for so long that they wrote a Code of War to do it properly, and only the Gildines forget it when it suits them.",
            ),
            Triple(
                "Quando Lorde Bane marchou em 3459, foram os Sirianos que juntaram todos sob a mesma bandeira. O Cavaleiro da Morte caiu, e desde então cada criança agariana sabe o preço de um exército desunido.",
                "Cuando Lord Bane marchó en 3459, fueron los Sirianos quienes reunieron a todos bajo la misma bandera. El Jinete de la Muerte cayó, y desde entonces cada niño agariano sabe lo que cuesta un ejército desunido.",
                "When Lord Bane marched in 3459, it was the Sirians who gathered them all under a single banner. The Horseman of Death fell, and every Agarian child has known the price of a divided army ever since.",
            ),
        ),
        Tale(
            "D",
            Triple("Um anão não esquece uma dívida nem uma porta trancada.", "Un enano no olvida una deuda ni una puerta cerrada.", "A dwarf forgets neither a debt nor a locked door."),
            Triple(
                "Drak-Dum foi a casa dos anões desde antes de alguém contar os anos, até os gnolls de Sartek os expulsarem dela. Levaram quase dois mil anos para voltar, e voltaram.",
                "Drak-Dum fue el hogar de los enanos desde antes de que alguien contara los años, hasta que los gnolls de Sartek los expulsaron. Tardaron casi dos mil años en volver, y volvieron.",
                "Drak-Dum was the dwarves' home since before anyone counted the years, until Sartek's gnolls drove them out. It took them almost two thousand years to go back, and back they went.",
            ),
            Triple(
                "A Ruptura abriu cavernas novas debaixo do mundo, e nelas eles ergueram treze cidadelas. Poucas ainda têm luz acesa. A Grande Peste esvaziou as outras, e é por isso que um anão bebe calado antes de brindar.",
                "La Ruptura abrió cavernas nuevas bajo el mundo, y en ellas levantaron trece ciudadelas. Pocas conservan una luz encendida. La Gran Plaga vació las demás, y por eso un enano bebe en silencio antes de brindar.",
                "The Sundering opened new caverns beneath the world, and in them they raised thirteen citadels. Few still have a light burning. The Great Plague emptied the rest, which is why a dwarf drinks in silence before the toast.",
            ),
        ),
        Tale(
            "U",
            Triple("Cada batalha perdida lhes deixa mais soldados.", "Cada batalla perdida les deja más soldados.", "Every battle they lose leaves them more soldiers."),
            Triple(
                "São o exército de Lorde Bane, o Cavaleiro da Morte, que se assentou além da tundra, quase no Mar de Gelo. De séculos em séculos ele desce para o sul, e sempre que os vivos descansaram ele estava contando os mortos.",
                "Son el ejército de Lord Bane, el Jinete de la Muerte, que se asentó más allá de la tundra, casi en el Mar de Hielo. Cada varios siglos baja hacia el sur, y siempre que los vivos descansaron, él estaba contando a los muertos.",
                "They are the army of Lord Bane, the Horseman of Death, who settled beyond the tundra, almost on the Sea of Ice. Every few centuries he comes south, and whenever the living rested, he was counting the dead.",
            ),
            Triple(
                "Em 1914 Bane levantou o bando de Gornak, sepultado na neve havia mil anos, e mandou-o terminar o que tinha começado. Um esqueleto não cobra soldo, não deserta e não pergunta por quê.",
                "En 1914 Bane levantó a la horda de Gornak, sepultada en la nieve desde hacía mil años, y la mandó a terminar lo que había empezado. Un esqueleto no cobra, no deserta y no pregunta por qué.",
                "In 1914 Bane raised Gornak's horde, a thousand years buried in the snow, and sent it to finish what it had started. A skeleton draws no pay, never deserts and does not ask why.",
            ),
        ),
        Tale(
            "B",
            Triple("Às vezes a guerra é por terra. Às vezes é só guerra.", "A veces la guerra es por tierras. A veces es solo guerra.", "Sometimes the war is over land. Sometimes it is just war."),
            Triple(
                "As Planícies de Sangue são secas, largas e de ninguém, e as tribos se matam por elas há gerações. Um cavalo bom vale mais do que uma casa, porque a casa não foge com você em cima.",
                "Las Llanuras de Sangre son secas, anchas y de nadie, y las tribus se matan por ellas desde hace generaciones. Un buen caballo vale más que una casa, porque la casa no huye contigo encima.",
                "The Plains of Blood are dry, wide and nobody's, and the tribes have killed each other over them for generations. A good horse is worth more than a house, because a house will not run with you on its back.",
            ),
            Triple(
                "Só em Daros, no meio da planície, vale o Pacto de Sangue: dentro dos muros ninguém ergue a mão. Quem esquece é levado para fora e apedrejado, e a feira continua.",
                "Solo en Daros, en medio de la llanura, rige el Pacto de Sangre: dentro de los muros nadie levanta la mano. A quien lo olvida lo sacan y lo lapidan, y el mercado sigue.",
                "Only in Daros, in the middle of the plain, does the Bloodpact hold: inside the walls no one raises a hand. Whoever forgets is taken outside and stoned, and the market goes on.",
            ),
        ),
        Tale(
            "M",
            Triple("Foram homens. Já não perguntam por isso.", "Fueron hombres. Ya no preguntan por eso.", "They were men once. They no longer ask about it."),
            Triple(
                "Sartek, o Cavaleiro da Guerra, chegou ao nordeste e achou as tribos de lá pequenas demais. Refez cada uma à própria imagem: chifre, casco e fúria.",
                "Sartek, el Jinete de la Guerra, llegó al noreste y encontró demasiado pequeñas a las tribus de allí. Rehízo a cada una a su propia imagen: cuerno, pezuña y furia.",
                "Sartek, the Horseman of War, reached the northeast and found its tribes too small. He remade each one in his own image: horn, hoof and fury.",
            ),
            Triple(
                "Eles lhe oferecem torneios, e quem sobra de pé entra para os K'Varr, os servos pessoais do mestre. Quando Bane cortou Sartek em noventa e nove pedaços e os espalhou por Etheria, os minotauros saíram atrás de cada um.",
                "Le ofrecen torneos, y quien queda en pie entra en los K'Varr, los siervos personales del amo. Cuando Bane cortó a Sartek en noventa y nueve pedazos y los esparció por Etheria, los minotauros salieron a buscarlos uno a uno.",
                "They hold tournaments for him, and whoever is left standing joins the K'Varr, the master's own servants. When Bane cut Sartek into ninety-nine pieces and scattered them across Etheria, the minotaurs set out after every one.",
            ),
        ),
        Tale(
            "O",
            Triple("Roube o chifre deles e perca o seu império.", "Róbales el cuerno y pierde tu imperio.", "Steal their horn and lose your empire."),
            Triple(
                "Em 914 Gornak Comedor de Elfos, metade orc e metade troll, arrasou três cidadelas élficas. Só parou debaixo de uma montanha de neve, e foi preciso o poder de todos os magos para derrubá-la em cima dele.",
                "En 914 Gornak Devoraelfos, mitad orco y mitad troll, arrasó tres ciudadelas élficas. Solo se detuvo bajo una montaña de nieve, e hizo falta el poder de todos los magos para echársela encima.",
                "In 914 Gornak Elfeater, half orc and half troll, razed three elven citadels. He only stopped under a mountain of snow, and it took the might of every mage to bring it down on him.",
            ),
            Triple(
                "Séculos depois, o último imperador da Lísea mandou roubar o Chifre de Kor para ter um herdeiro. Os orcs vieram buscá-lo, em número que ninguém vira antes. Não houve herdeiro. Nem império.",
                "Siglos después, el último emperador de Lisea mandó robar el Cuerno de Kor para tener un heredero. Los orcos vinieron a buscarlo, en un número que nadie había visto. No hubo heredero. Ni imperio.",
                "Centuries later the last Lysean emperor had the Horn of Kor stolen so he might father an heir. The orcs came to get it back, in numbers no one had ever seen. There was no heir. Nor any empire.",
            ),
        ),
        Tale(
            "E",
            Triple("A história começa no Ano 1 porque eles começaram a escrevê-la.", "La historia empieza en el Año 1 porque ellos empezaron a escribirla.", "History begins in Year 1 because they began to write it."),
            Triple(
                "Quando Ehlanna, a Rainha do Gelo, fundou a cidadela de Ehlariel, os elfos do norte abriram o primeiro livro. Ela e o filho Lunarion morreram no mar em 383, e o luto durou quinhentos anos de poesia, até os orcs baterem à porta.",
                "Cuando Ehlanna, la Reina del Hielo, fundó la ciudadela de Ehlariel, los elfos del norte abrieron el primer libro. Ella y su hijo Lunarion murieron en el mar en 383, y el duelo duró quinientos años de poesía, hasta que los orcos llamaron a la puerta.",
                "When Ehlanna, the Ice Queen, founded the citadel of Ehlariel, the northern elves opened the first book. She and her son Lunarion died at sea in 383, and the mourning lasted five hundred years of poetry, until the orcs came knocking.",
            ),
            Triple(
                "Desde então têm a Guarda da Lua para o arco e a Guarda do Gelo para a lança. Reergueram o que puderam depois da Ruptura. O resto deixaram em ruínas, para lembrar.",
                "Desde entonces tienen la Guardia de la Luna para el arco y la Guardia del Hielo para la lanza. Reconstruyeron lo que pudieron tras la Ruptura. El resto lo dejaron en ruinas, para recordar.",
                "Since then they keep the Moonguard for the bow and the Iceguard for the spear. They rebuilt what they could after the Sundering. The rest they left in ruins, to remember.",
            ),
        ),
        Tale(
            "W",
            Triple("Foram procurar paz. Defendem-na a flechadas.", "Fueron a buscar la paz. La defienden a flechazos.", "They went looking for peace. They defend it with arrows."),
            Triple(
                "Doze anos de guerra civil bastaram. Em 943, quando os navios levaram os exilados de Mordaine, muitos elfos embarcaram nas Sete Frotas por vontade própria e desceram onde o mato era mais fechado.",
                "Doce años de guerra civil bastaron. En 943, cuando los barcos se llevaron a los exiliados de Mordaine, muchos elfos embarcaron en las Siete Flotas por voluntad propia y bajaron donde el bosque era más cerrado.",
                "Twelve years of civil war were enough. In 943, when the ships carried off Mordaine's exiles, many elves boarded the Seven Fleets of their own free will and landed where the woods grew thickest.",
            ),
            Triple(
                "Em Solhaven e em Silvermyr as casas crescem em vez de serem construídas. Quem entra pedindo licença ganha sombra e água. Quem entra com machado raramente ouve a corda soltar.",
                "En Solhaven y en Silvermyr las casas crecen en vez de construirse. Quien entra pidiendo permiso recibe sombra y agua. Quien entra con un hacha rara vez oye soltarse la cuerda.",
                "In Solhaven and Silvermyr houses are grown, not built. Those who ask leave to enter are given shade and water. Those who come with an axe seldom hear the bowstring.",
            ),
        ),
        Tale(
            "K",
            Triple("O feitiço saiu errado. A ideia, dizem eles, era boa.", "El hechizo salió mal. La idea, dicen ellos, era buena.", "The spell went wrong. The idea, they say, was sound."),
            Triple(
                "O príncipe Mordaine quis defender os elfos com criaturas de outro plano, e o Conselho Branco lhe disse não. Ele respondeu com uma guerra, perdeu, e foi posto num navio com todos os que ainda o seguiam.",
                "El príncipe Mordaine quiso defender a los elfos con criaturas de otro plano, y el Consejo Blanco le dijo que no. Él respondió con una guerra, la perdió, y lo pusieron en un barco con todos los que aún lo seguían.",
                "Prince Mordaine wished to defend the elves with creatures from another plane, and the White Council told him no. He answered with a war, lost it, and was put on a ship with everyone who still followed him.",
            ),
            Triple(
                "Na ilha que batizou com o próprio nome, estudou por quase um século. Em 1032 chamou um senhor dos demônios e rachou o mundo. Os Elfos Negros não pedem desculpa: refazem as contas.",
                "En la isla que bautizó con su propio nombre estudió durante casi un siglo. En 1032 llamó a un señor de los demonios y partió el mundo. Los Elfos Oscuros no piden perdón: repasan los cálculos.",
                "On the island he named after himself he studied for almost a century. In 1032 he called upon a daemon lord and cracked the world. The Dark Elves do not apologise: they check their figures.",
            ),
        ),
        Tale(
            "F",
            Triple("Ninguém sabe se elas nasceram com a floresta ou se foi o contrário.", "Nadie sabe si nacieron con el bosque o si fue al revés.", "No one knows whether they were born with the forest or the other way round."),
            Triple(
                "As fadas não aparecem na contagem dos elfos porque nunca ficaram paradas para serem contadas. Riem, encantam, trocam as placas da estrada e somem.",
                "Las hadas no figuran en las cuentas de los elfos porque nunca se quedaron quietas para que las contaran. Ríen, encantan, cambian los letreros del camino y desaparecen.",
                "The fey are missing from the elven records because they never stood still long enough to be counted. They laugh, enchant, swap the road signs and are gone.",
            ),
            Triple(
                "Quem as trata como enfeite costuma acordar longe de casa, sem botas e sem saber que ano é. Quando a floresta sangra, a brincadeira acaba, e poucos exércitos voltam de lá para contar como foi.",
                "Quien las trata como un adorno suele despertar lejos de casa, sin botas y sin saber en qué año está. Cuando el bosque sangra se acaba el juego, y pocos ejércitos vuelven para contarlo.",
                "Those who take them for ornaments tend to wake far from home, without boots and unsure of the year. When the forest bleeds the games stop, and few armies come back to tell of it.",
            ),
        ),
        Tale(
            "A",
            Triple("Continuaram anões na teimosia e no ferro.", "Siguieron siendo enanos en la terquedad y en el hierro.", "They stayed dwarves in stubbornness and iron."),
            Triple(
                "Em 1321 fugiam da Grande Peste e não queriam briga com os elfos da tundra. Deram a volta pelo norte, por dentro dos Reinos da Morte, e Bane os encontrou no caminho.",
                "En 1321 huían de la Gran Plaga y no querían pelea con los elfos de la tundra. Dieron la vuelta por el norte, a través de los Reinos de la Muerte, y Bane los encontró por el camino.",
                "In 1321 they were fleeing the Great Plague and wanted no quarrel with the elves of the tundra. They went round by the north, through the Realms of Death, and Bane met them on the way.",
            ),
            Triple(
                "O que saiu do outro lado ainda bebe, ainda xinga e ainda forja melhor do que qualquer um. Só que agora as forjas andam, cospem fogo e obedecem.",
                "Lo que salió del otro lado aún bebe, aún maldice y aún forja mejor que nadie. Solo que ahora las forjas caminan, escupen fuego y obedecen.",
                "What came out the other side still drinks, still curses and still forges better than anyone. Only now the forges walk, spit fire and obey.",
            ),
        ),
        Tale(
            "V",
            Triple("Chamaram um. Vieram todos.", "Llamaron a uno. Vinieron todos.", "One was called. All of them came."),
            Triple(
                "O feitiço de Mordaine pedia um senhor dos demônios. Em vez disso afinou o tecido entre os mundos, e do outro lado havia fila.",
                "El hechizo de Mordaine pedía un señor de los demonios. En vez de eso adelgazó la tela entre los mundos, y al otro lado había cola.",
                "Mordaine's spell asked for one daemon lord. Instead it wore thin the cloth between the worlds, and on the far side there was a queue.",
            ),
            Triple(
                "Preferem um pacto a uma batalha, porque o pacto rende por mais tempo. No império, o culto do Caminho Sombrio assina por eles. Quem lê as letras miúdas descobre tarde que elas estavam se mexendo.",
                "Prefieren un pacto a una batalla, porque el pacto rinde por más tiempo. En el imperio, el culto del Sendero Oscuro firma por ellos. Quien lee la letra pequeña descubre tarde que se estaba moviendo.",
                "They prefer a pact to a battle, because a pact pays for longer. In the empire, the cult of the Dark Path signs on their behalf. Those who read the small print find out too late that it was moving.",
            ),
        ),
        Tale(
            "P",
            Triple("Paciência também conquista.", "La paciencia también conquista.", "Patience conquers too."),
            Triple(
                "O Império Selentino é velho, rico e não tem pressa. Contrata quem luta melhor do que ele, cobra imposto dos dois lados e tem um arquivo para cada derrota.",
                "El Imperio Selentino es viejo, rico y no tiene prisa. Contrata a quien pelea mejor que él, cobra impuestos a los dos bandos y guarda un archivo para cada derrota.",
                "The Selentine Empire is old, rich and in no hurry. It hires whoever fights better than it does, taxes both sides and keeps a file on every defeat.",
            ),
            Triple(
                "Tentou entrar na Agária muitas vezes, e muitas vezes os arqueiros elenianos o mandaram de volta. O império anotou, pagou os mortos e marcou a próxima data.",
                "Intentó entrar en Agaria muchas veces, y muchas veces los arqueros elenianos lo mandaron de vuelta. El imperio tomó nota, pagó por los muertos y fijó la siguiente fecha.",
                "It tried to enter Agaria many times, and many times the Elenian bowmen sent it home. The empire took note, paid for the dead and set the next date.",
            ),
        ),
        Tale(
            "L",
            Triple("Lembram-se dos dragões. Os dragões se lembram deles.", "Recuerdan a los dragones. Los dragones los recuerdan a ellos.", "They remember the dragons. The dragons remember them."),
            Triple(
                "Antes do Ano 1 houve no oeste um império que não sabia escrever, e dele restaram histórias contadas de boca em boca. Os Ssrathi, povo-lagarto da selva, dizem que a boca era a deles.",
                "Antes del Año 1 hubo en el oeste un imperio que no sabía escribir, y de él quedaron historias contadas de boca en boca. Los Ssrathi, pueblo lagarto de la selva, dicen que la boca era la suya.",
                "Before Year 1 there was an empire in the west that had no writing, and all that is left of it are tales passed from mouth to mouth. The Ssrathi, lizard folk of the jungle, say the mouth was theirs.",
            ),
            Triple(
                "Constroem templos em degraus, criam feras do tamanho de casas e medem o tempo pela troca de pele. Os povos novos fazem muito barulho, reclamam eles, para quem chegou ontem.",
                "Construyen templos escalonados, crían fieras del tamaño de casas y miden el tiempo por la muda de piel. Los pueblos nuevos hacen mucho ruido, se quejan, para haber llegado ayer.",
                "They build stepped temples, breed beasts the size of houses and measure time by the shedding of skin. The young peoples make a great deal of noise, they complain, for having arrived yesterday.",
            ),
        ),
        Tale(
            "R",
            Triple("O deserto cresce alguns dedos por ano. Eles vêm por baixo.", "El desierto crece unos dedos por año. Ellos vienen por debajo.", "The desert grows a few inches a year. They come from below."),
            Triple(
                "Melkor, o Cavaleiro da Fome, é o mais paciente dos quatro. Retirou-se para o deserto do oeste com os seus insetos e ficou olhando a areia avançar.",
                "Melkor, el Jinete del Hambre, es el más paciente de los cuatro. Se retiró al desierto del oeste con sus insectos y se quedó mirando avanzar la arena.",
                "Melkor, the Horseman of Famine, is the most patient of the four. He withdrew to the western desert with his insects and has been watching the sand advance.",
            ),
            Triple(
                "O Enxame não faz prisioneiros porque não entende a palavra. Uma aldeia seca o poço, perde a colheita, ouve um arranhar debaixo do assoalho, e no ano seguinte o mapa não a mostra mais.",
                "El Enjambre no hace prisioneros porque no entiende la palabra. Una aldea seca el pozo, pierde la cosecha, oye un rasguño bajo el piso, y al año siguiente el mapa ya no la muestra.",
                "The Swarm takes no prisoners because it does not understand the word. A village's well runs dry, the harvest fails, something scratches under the floor, and by the next year the map no longer shows it.",
            ),
        ),
        Tale(
            "G",
            Triple("Antharg soltou uma doença para ver o que nascia. Nasceu um exército.", "Antharg soltó una enfermedad para ver qué nacía. Nació un ejército.", "Antharg let loose a disease to see what would be born. An army was."),
            Triple(
                "O Cavaleiro da Peste escolheu os pântanos do sudeste, onde tudo já apodrecia sozinho, e ajudou. O que vive lá tem cabeças demais, ou olhos demais, ou nenhum.",
                "El Jinete de la Plaga eligió los pantanos del sureste, donde todo ya se pudría solo, y ayudó. Lo que vive allí tiene demasiadas cabezas, o demasiados ojos, o ninguno.",
                "The Horseman of Plague chose the swamps of the southeast, where everything was already rotting on its own, and lent a hand. What lives there has too many heads, or too many eyes, or none.",
            ),
            Triple(
                "Em 1290 mandou as suas criaturas para dentro da cidadela anã de Khaz-Barak, e a Grande Peste ainda leva duas de cada três crianças anãs. Ele não tinha raiva dos anões. Estava só curioso.",
                "En 1290 envió a sus criaturas al interior de la ciudadela enana de Khaz-Barak, y la Gran Plaga aún se lleva a dos de cada tres niños enanos. No odiaba a los enanos. Solo tenía curiosidad.",
                "In 1290 he sent his creatures into the dwarven citadel of Khaz-Barak, and the Great Plague still takes two of every three dwarven children. He bore the dwarves no malice. He was merely curious.",
            ),
        ),
    )
}
