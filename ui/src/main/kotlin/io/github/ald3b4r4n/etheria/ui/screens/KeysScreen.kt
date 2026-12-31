package io.github.ald3b4r4n.etheria.ui.screens

import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.ui.Modifier
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import io.github.ald3b4r4n.etheria.core.tr
import io.github.ald3b4r4n.etheria.ui.AppState
import io.github.ald3b4r4n.etheria.ui.components.EtheriaCard
import io.github.ald3b4r4n.etheria.ui.components.Muted
import io.github.ald3b4r4n.etheria.ui.components.Page
import io.github.ald3b4r4n.etheria.ui.components.SectionTitle

/** Um comando e o que ele faz. A lista repete a aba Atalhos do jogo (Game::panelKeys, no motor). */
class Hint(val key: String, val what: String)

class HintGroup(val title: String, val hints: List<Hint>)

/** Todos os atalhos: primeiro os do aparelho em uso, depois os do outro. */
@Composable
fun KeysScreen(state: AppState) {
    val desktop = state.platform.isDesktop
    Page(1000.dp) {
        Muted(tr("Durante a partida, a mesma lista está em Opções, na aba Atalhos.", "Durante la partida, la misma lista está en Opciones, en la pestaña Atajos.", "During a game, the same list is in Options, under the Shortcuts tab."))
        (if (desktop) mouseHints() + editorHints() + touchHints() else touchHints() + mouseHints() + editorHints()).forEach { g ->
            SectionTitle(g.title)
            HintCard(g.hints)
        }
    }
}

@Composable
fun HintCard(hints: List<Hint>) {
    EtheriaCard(Modifier.fillMaxWidth()) {
        Column(Modifier.padding(18.dp), verticalArrangement = Arrangement.spacedBy(9.dp)) {
            hints.forEach { h ->
                Row(horizontalArrangement = Arrangement.spacedBy(12.dp)) {
                    Text(h.key, Modifier.weight(0.4f), style = MaterialTheme.typography.bodyMedium, fontWeight = FontWeight.Bold, color = MaterialTheme.colorScheme.primary)
                    Text(h.what, Modifier.weight(0.6f), style = MaterialTheme.typography.bodyMedium)
                }
            }
        }
    }
}

/** O mínimo para começar a jogar, mostrado na tela inicial. */
fun firstHints(desktop: Boolean): List<Hint> = (if (desktop) mouseHints() else touchHints()).flatMap { it.hints }.take(if (desktop) 7 else 6)

private fun mouseHints() = listOf(
    HintGroup(
        tr("Mouse", "Ratón", "Mouse"),
        listOf(
            Hint(tr("Botão esquerdo", "Botón izquierdo", "Left button"), tr("seleciona; arrastando, seleciona a área; duplo, todas do mesmo tipo", "selecciona; arrastrando, selecciona el área; doble, todas las del mismo tipo", "selects; dragging selects an area; double-click, every one of its kind")),
            Hint(tr("Botão direito", "Botón derecho", "Right button"), tr("move, ataca, converte, repara ou entra, conforme o alvo", "mueve, ataca, convierte, repara o entra, según el objetivo", "moves, attacks, converts, repairs or enters, depending on the target")),
            Hint(tr("Botão direito numa tropa da grade", "Botón derecho en una tropa de la cuadrícula", "Right-click a troop in the grid"), tr("o prédio a treina sem parar; de novo, para", "el edificio la entrena sin parar; otra vez, se detiene", "the building trains it nonstop; again, it stops")),
            Hint(tr("Roda", "Rueda", "Wheel"), tr("aproxima e afasta", "acerca y aleja", "zooms in and out")),
            Hint(tr("Setas, bordas da tela, botão do meio", "Flechas, bordes de la pantalla, botón central", "Arrows, screen edges, middle button"), tr("movem a câmera", "mueven la cámara", "move the camera")),
            Hint(tr("Minimapa", "Minimapa", "Minimap"), tr("clicar ou arrastar nele leva a câmera até lá; o botão direito manda as tropas", "clic o arrastrar en él lleva la cámara hasta allí; el botón derecho envía las tropas", "click or drag on it to move the camera there; right-click sends the troops")),
        ),
    ),
    HintGroup(
        tr("Teclado: ordens", "Teclado: órdenes", "Keyboard: orders"),
        listOf(
            Hint("R", tr("mostra o raio de comando do herói; construindo, gira o prédio ou troca a peça do muro", "muestra el radio de mando del héroe; al construir, gira el edificio o cambia la pieza del muro", "shows the hero's command radius; while building, turns the building or changes the wall piece")),
            Hint("Ctrl + C", tr("o herói converte tudo o que está no raio de comando", "el héroe convierte todo lo que está en el radio de mando", "the hero converts everything inside the command radius")),
            Hint("G", tr("guarda: o grupo acompanha a tropa ou o prédio escolhido e luta por ele", "proteger: el grupo acompaña a la tropa o edificio elegido y lucha por él", "guard: the group follows the chosen troop or building and fights for it")),
            Hint("H · M", tr("o herói bebe a poção de vida ou a de mana", "el héroe bebe la poción de vida o la de maná", "the hero drinks the life or the mana potion")),
            Hint("I · J", tr("inventário do herói e a missão em curso", "inventario del héroe y la misión en curso", "the hero's inventory and the current quest")),
            Hint("Shift", tr("enfileira ordens, soma à seleção e treina de 5 em 5", "encola órdenes, suma a la selección y entrena de 5 en 5", "queues orders, adds to the selection and trains five at a time")),
            Hint("QWETYUI · ASDFGHJ · ZXCVBNM", tr("botões da grade de comandos, na ordem em que aparecem", "botones de la cuadrícula de órdenes, en el orden en que aparecen", "command grid buttons, in the order they appear")),
            Hint("Delete", tr("dispensa tropas ou demole o prédio selecionado", "despide tropas o demuele el edificio seleccionado", "dismisses troops or demolishes the selected building")),
            Hint("Esc", tr("cancela a ordem ou abre o menu", "cancela la orden o abre el menú", "cancels the order or opens the menu")),
        ),
    ),
    HintGroup(
        tr("Teclado: seleção e partida", "Teclado: selección y partida", "Keyboard: selection and game"),
        listOf(
            Hint("F1 · F2 · F3", tr("herói, construtor parado, exército inteiro", "héroe, constructor libre, todo el ejército", "hero, idle builder, whole army")),
            Hint("Ctrl + A", tr("seleciona o exército inteiro", "selecciona todo el ejército", "selects the whole army")),
            Hint("Ctrl + 0…9", tr("cria um grupo; o número chama de volta; duas vezes, centraliza", "crea un grupo; el número lo llama; dos veces, lo centra", "makes a group; the number calls it back; twice, centres on it")),
            Hint(tr("Espaço", "Espacio", "Space"), tr("vai até o último ataque sofrido; nas cenas, passa a fala", "va al último ataque sufrido; en las escenas, pasa el texto", "jumps to the last attack on you; in scenes, next line")),
            Hint("P · + · −", tr("pausa e velocidade do jogo", "pausa y velocidad del juego", "pause and game speed")),
            Hint("F4", tr("objetivos da batalha", "objetivos de la batalla", "battle objectives")),
            Hint("F6 · F7", tr("ficha do herói e livro de magias", "ficha del héroe y libro de hechizos", "hero sheet and spellbook")),
            Hint("F5 · F9", tr("salvar e carregar rápido", "guardado y carga rápida", "quick save and quick load")),
            Hint("Enter", tr("em rede, conversa: com Ctrl fala só aos aliados, com Shift aos inimigos", "en red, conversación: con Ctrl habla solo a los aliados, con Shift a los enemigos", "online, chat: with Ctrl only allies hear it, with Shift the enemies")),
            Hint("F10 · F11", tr("trapaças e tela cheia", "trucos y pantalla completa", "cheats and full screen")),
        ),
    ),
)

/** O editor também mostra a lista dele no menu, em "Como usar". */
private fun editorHints() = HintGroup(
    tr("Editor de mapas", "Editor de mapas", "Map editor"),
    listOf(
        Hint(tr("Botões do mouse", "Botones del ratón", "Mouse buttons"), tr("o esquerdo usa a ferramenta, o direito apaga ou copia o que está ali, o do meio arrasta a vista", "el izquierdo usa la herramienta, el derecho borra o copia lo que hay ahí, el central arrastra la vista", "left uses the tool, right erases or picks up what is there, middle drags the view")),
        Hint("1…9 · 0 · [ ]", tr("a ferramenta e o tamanho do pincel", "la herramienta y el tamaño del pincel", "the tool and the brush size")),
        Hint("Ctrl + Z · Y · S", tr("desfaz, refaz e grava", "deshace, rehace y guarda", "undo, redo and save")),
        Hint("G · T", tr("mostra onde não se passa; testa o mapa numa partida", "muestra por dónde no se pasa; prueba el mapa en una partida", "shows where nobody can walk; tests the map in a match")),
    ),
)

private fun touchHints() = listOf(
    HintGroup(
        tr("Toque: gestos", "Toque: gestos", "Touch: gestures"),
        listOf(
            Hint(tr("Tocar", "Tocar", "Tap"), tr("seleciona; com tropas escolhidas, dá a ordem: mover, atacar, converter ou entrar", "selecciona; con tropas elegidas, da la orden: mover, atacar, convertir o entrar", "selects; with troops chosen, gives the order: move, attack, convert or enter")),
            Hint(tr("Tocar num baú, santuário ou loja", "Tocar un cofre, santuario o tienda", "Tap a chest, shrine or shop"), tr("o herói vai até lá: abre o baú, ouve a missão ou faz compras", "el héroe va hasta allí: abre el cofre, oye la misión o compra", "the hero goes there: opens the chest, hears the quest or shops")),
            Hint(tr("Toque duplo", "Doble toque", "Double tap"), tr("pega todas as tropas do mesmo tipo na tela", "toma todas las tropas del mismo tipo en pantalla", "takes every unit of that kind on screen")),
            Hint(tr("Arrastar com um dedo", "Arrastrar con un dedo", "Drag with one finger"), tr("move a câmera", "mueve la cámara", "moves the camera")),
            Hint(tr("Minimapa", "Minimapa", "Minimap"), tr("tocar ou arrastar nele leva a câmera até lá", "tocar o arrastrar en él lleva la cámara hasta allí", "tap or drag on it to move the camera there")),
            Hint(tr("Segurar e arrastar", "Mantener y arrastrar", "Hold and drag"), tr("seleciona as tropas da área", "selecciona las tropas del área", "selects the troops in the area")),
            Hint(tr("Pinça com dois dedos", "Pellizcar con dos dedos", "Two-finger pinch"), tr("aproxima e afasta", "acerca y aleja", "zooms in and out")),
        ),
    ),
    HintGroup(
        tr("Toque: botões", "Toque: botones", "Touch: buttons"),
        listOf(
            Hint(tr("Botões da esquerda", "Botones de la izquierda", "Left-side buttons"), tr("herói, construtor parado, exército e seleção", "héroe, constructor libre, ejército y selección", "hero, idle builder, army and selection")),
            Hint(tr("Poções e bolsa", "Pociones y bolsa", "Potions and bag"), tr("acima do minimapa: beber, abrir o inventário e ver a missão em curso", "sobre el minimapa: beber, abrir el inventario y ver la misión en curso", "above the minimap: drink, open the inventory and see the current quest")),
            Hint(tr("Formação e Atitude", "Formación y Actitud", "Formation and Attitude"), tr("como o grupo se arruma ao chegar, como reage ao inimigo e quem ele guarda", "cómo se ordena el grupo al llegar, cómo reacciona al enemigo y a quién protege", "how the group lines up on arrival, how it reacts to the enemy and whom it guards")),
            Hint(tr("Espiral", "Espiral", "Spiral"), tr("o prédio treina a tropa escolhida sem parar", "el edificio entrena la tropa elegida sin parar", "the building trains the chosen troop nonstop")),
            Hint("+", tr("ligado, cada toque soma tropas à seleção em vez de trocá-la, e as ordens entram em fila", "encendido, cada toque suma tropas a la selección en vez de cambiarla, y las órdenes entran en cola", "while on, each tap adds troops to the selection instead of replacing it, and orders are queued")),
            Hint("X", tr("no canto do painel de seleção, solta o herói ou as tropas; o botão voltar do Android faz o mesmo", "en la esquina del panel de selección, suelta al héroe o las tropas; el botón atrás de Android hace lo mismo", "in the corner of the selection panel, lets go of the hero or the troops; Android's back button does the same")),
            Hint(tr("Raio", "Rayo", "Lightning"), tr("as magias do herói; o livro mostra o custo, a chance e o que falta aprender", "los hechizos del héroe; el libro muestra el coste, el acierto y lo que falta aprender", "the hero's spells; the book shows cost, chance and what is left to learn")),
            Hint(tr("Anel", "Anillo", "Ring"), tr("mostra o raio de comando do herói", "muestra el radio de mando del héroe", "shows the hero's command radius")),
            Hint(tr("Converter", "Convertir", "Convert"), tr("o herói converte tudo o que está no raio de comando", "el héroe convierte todo lo que está en el radio de mando", "the hero converts everything inside the command radius")),
            Hint(tr("Girar", "Girar", "Turn"), tr("vira o prédio antes de construir; no muro, troca a peça", "gira el edificio antes de construir; en el muro, cambia la pieza", "turns the building before placing it; on walls, changes the piece")),
            Hint(tr("Balão", "Globo", "Speech bubble"), tr("em rede, abre a conversa, com frases prontas que cada um lê na sua língua", "en red, abre la conversación, con frases listas que cada uno lee en su idioma", "online, opens the chat, with ready-made phrases everyone reads in their own language")),
            Hint(tr("Segurar um botão", "Mantener un botón", "Hold a button"), tr("mostra o que ele faz e quanto custa", "muestra qué hace y cuánto cuesta", "shows what it does and its cost")),
        ),
    ),
)
