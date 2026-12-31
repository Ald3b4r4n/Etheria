// O tutorial do jogo original (Tutorial.SCN) com as instruções do Etheria: os gatilhos dizem qual texto mostrar,
// e a simulação fica sabendo o que a pessoa tem selecionado e aberto.
#include "game/game.h"

#include <cmath>

using namespace trig;

namespace {
struct Step {
	const char *key, *pt, *en, *es;
};
/// [sel] e [ir] viram "clique" e "clique com o botão direito" no mouse, e "toque" no celular.
const Step kSteps[] = {
	{ "00", "Bem-vindo ao Etheria. Aqui você aprende a mover, lutar, construir e converter. [Sel] no seu herói para selecioná-lo.",
		"Welcome to Etheria. Here you learn to move, fight, build and convert. [Sel] your hero to select him.",
		"Bienvenido a Etheria. Aquí aprendes a mover, luchar, construir y convertir. [Sel] a tu héroe para seleccionarlo." },
	{ "01", "Com o herói selecionado, [ir] no chão perto da estrada, onde está a seta, para ele andar até lá.",
		"With the hero selected, [ir] the ground near the road, where the arrow is, to walk there.",
		"Con el héroe seleccionado, [ir] el suelo cerca del camino, donde está la flecha, para que vaya hasta allí." },
	{ "02", "Continue pela estrada até os dois obeliscos. Quatro Berserkers anões vão se juntar a você ali.",
		"Follow the road to the two obelisks. Four Dwarven Berserkers will join you there.",
		"Sigue el camino hasta los dos obeliscos. Cuatro Berserkers enanos se unirán a ti allí." },
	{ "03", "Agora você tem cinco tropas. [Caixa] em volta delas para selecionar todas.",
		"You now have five troops. [Caixa] around them to select them all.",
		"Ahora tienes cinco tropas. [Caixa] alrededor de ellas para seleccionarlas todas." },
	{ "04", "O grupo se move como uma tropa só. [Ir] mais adiante na estrada, até o cruzamento.",
		"A group moves just like a single unit. [Ir] farther down the road, at the junction.",
		"El grupo se mueve como una sola tropa. [Ir] más adelante en el camino, hasta el cruce." },
	{ "05", "Para erguer castelos e treinar tropas são precisos recursos: ouro, metal, pedra e cristal. Vamos começar a juntá-los. Selecione só o herói.",
		"Keeps and troops cost resources: gold, metal, stone and crystal. Let's start gathering them. Select only the hero.",
		"Los castillos y las tropas cuestan recursos: oro, metal, piedra y cristal. Vamos a empezar a reunirlos. Selecciona solo al héroe." },
	{ "05a", "Há uma mina de ouro ao norte do cruzamento. Leve o herói até perto dela.",
		"There is a gold mine north of the junction. Bring the hero close to it.",
		"Hay una mina de oro al norte del cruce. Lleva al héroe cerca de ella." },
	{ "06", "Agora tome a mina: com o herói selecionado, use o botão Converter (a bandeira), na grade de comandos.",
		"Now take the mine: with the hero selected, use the Convert button (the flag) in the command grid.",
		"Ahora toma la mina: con el héroe seleccionado, usa el botón Convertir (la bandera) de la cuadrícula de órdenes." },
	{ "07", "Há três níveis de mina, e esta é das maiores: três carroças na porta. Quanto maior, mais ela rende. Espere o herói terminar a conversão.",
		"There are three levels of mine, and this is one of the largest: three carts at the door. The higher the level, the more it yields. Wait for the hero to finish converting it.",
		"Hay tres niveles de mina, y esta es de las mayores: tres carretas en la puerta. Cuanto mayor, más rinde. Espera a que el héroe termine de convertirla." },
	{ "08", "A mina já rende ouro: veja o número subir, no alto da tela. Leve o herói de volta às tropas, no cruzamento.",
		"The mine is already yielding gold: watch the number grow at the top of the screen. Bring the hero back to the troops at the junction.",
		"La mina ya da oro: mira cómo sube el número en lo alto de la pantalla. Lleva al héroe de vuelta con las tropas, en el cruce." },
	{ "09", "Há mais três minas à direita. Vá até elas: dá para converter as três de uma vez.",
		"There are three more mines to the right. Go there: you can convert all three at once.",
		"Hay tres minas más a la derecha. Ve hasta ellas: puedes convertir las tres a la vez." },
	{ "10", "Pare entre as três minas e use Converter: o herói converte tudo o que está no raio de comando. O botão do anel[tecla R] mostra esse raio.",
		"Stop between the three mines and use Convert: the hero converts everything inside the command radius. The ring button[tecla R] shows that radius.",
		"Detente entre las tres minas y usa Convertir: el héroe convierte todo lo que está en su radio de mando. El botón del anillo[tecla R] muestra ese radio." },
	{ "11", "Só heróis, generais e castelos convertem. Quase todo prédio pode ser convertido, menos torres e muros. Espere o herói terminar.",
		"Only heroes, generals and keeps can convert. Most buildings can be converted, but not towers or walls. Wait for the hero to finish.",
		"Solo los héroes, los generales y los castillos convierten. Casi cualquier edificio puede convertirse, menos torres y muros. Espera a que el héroe termine." },
	{ "12", "Muito bem. Demolir as minas do inimigo também rende recursos. Por ora, volte ao cruzamento.",
		"Well done. Destroying enemy mines also yields resources. For now, head back to the junction.",
		"Muy bien. Destruir las minas del enemigo también da recursos. Por ahora, vuelve al cruce." },
	{ "13", "Agora vamos construir. Selecione todas as tropas e desça a estrada para o sul, passando pelo mausoléu e pelas ruínas. Em qualquer santuário ou mausoléu, o herói pode receber missões: basta mandá-lo até a porta.",
		"Next, building. Select all your troops and move south down the road, past the mausoleum and the ruins. At any shrine or mausoleum your hero can take quests: just send him to the door.",
		"Ahora, a construir. Selecciona todas las tropas y baja por el camino al sur, pasando el mausoleo y las ruinas. En cualquier santuario o mausoleo el héroe puede recibir misiones: basta con enviarlo a la puerta." },
	{ "14", "Este campo aberto é perfeito para uma base. Selecione só o herói e abra o botão Construir (a bigorna).",
		"This wide-open field is perfect for a base. Select only the hero and open the Build button (the anvil).",
		"Este campo abierto es perfecto para una base. Selecciona solo al héroe y abre el botón Construir (el yunque)." },
	{ "15", "Escolha a Cidadela e depois um pedaço de chão livre. Espere a obra terminar.",
		"Pick the Citadel and then a clear patch of ground. Wait for it to be finished.",
		"Elige la Ciudadela y luego un trozo de suelo libre. Espera a que termine la obra." },
	{ "16", "O herói não é o único que constrói: toda raça tem o seu construtor. O dos anões é o Ferreiro, e ele vem da Fundição. Selecione o herói.",
		"The hero is not the only builder: every race has its own. The dwarven one is the Smith, who comes from the Foundry. Select the hero.",
		"El héroe no es el único que construye: cada raza tiene su constructor. El de los enanos es el Herrero, que sale de la Fundición. Selecciona al héroe." },
	{ "16a", "Só com o herói selecionado, abra Construir de novo.",
		"With only the hero selected, open Build once again.",
		"Con solo el héroe seleccionado, abre Construir otra vez." },
	{ "16b", "Escolha a Fundição e um pedaço de chão livre. Espere a obra terminar.",
		"Pick the Foundry and a clear patch of ground. Wait for it to be finished.",
		"Elige la Fundición y un trozo de suelo libre. Espera a que termine la obra." },
	{ "16c", "A Fundição está pronta. Dela saem tropas, máquinas de cerco e melhorias de armadura. Selecione-a.",
		"The Foundry is ready. It provides troops, siege engines and armour upgrades. Select it.",
		"La Fundición está lista. De ella salen tropas, máquinas de asedio y mejoras de armadura. Selecciónala." },
	{ "17", "A grade de comandos mostra o que ela produz. Vamos treinar dois Ferreiros.",
		"The command grid shows what it makes. Let's train two Smiths.",
		"La cuadrícula de órdenes muestra lo que produce. Vamos a entrenar dos Herreros." },
	{ "18", "[Sel] duas vezes no Ferreiro para pôr dois na fila, e espere os dois ficarem prontos.",
		"[Sel] the Smith twice to queue two of them, and wait until both are ready.",
		"[Sel] dos veces al Herrero para poner dos en la cola y espera a que estén listos." },
	{ "19", "Selecione o primeiro Ferreiro e [ir] numa das minas ao norte: ele entra nela e ela passa a render mais. Cabem até 8 construtores, e cada Ferreiro vale por dois.",
		"Select the first Smith and [ir] one of the mines to the north: he goes inside and it yields more. Up to 8 builders fit, and each Smith counts for two.",
		"Selecciona al primer Herrero y [ir] una de las minas del norte: entra en ella y rinde más. Caben hasta 8 constructores, y cada Herrero vale por dos." },
	{ "20", "O segundo Ferreiro vai construir um Arsenal, de onde saem os guerreiros. Selecione-o.",
		"The second Smith will build an Armory, where the warriors come from. Select him.",
		"El segundo Herrero construirá una Armería, de donde salen los guerreros. Selecciónalo." },
	{ "21", "Como fez com o herói, abra Construir.",
		"Just as you did with the hero, open Build.",
		"Como hiciste con el héroe, abre Construir." },
	{ "22", "Escolha o Arsenal e um pedaço de chão livre. Espere a obra terminar.",
		"Pick the Armory and a clear patch of ground. Wait for it to be finished.",
		"Elige la Armería y un trozo de suelo libre. Espera a que termine la obra." },
	{ "23", "O Arsenal está pronto. Selecione-o.", "The Armory is ready. Select it.", "La Armería está lista. Selecciónala." },
	{ "24", "Veja na grade de comandos os guerreiros que ele treina.", "The command grid shows the warriors it trains.", "La cuadrícula de órdenes muestra los guerreros que entrena." },
	{ "25", "Ponha um Anão do Machado na fila e espere ele ficar pronto.", "Queue one Axeman and wait for him to be ready.", "Pon un Hachero en la cola y espera a que esté listo." },
	{ "26", "Falta quem atire de longe, mas o Besteiro aparece apagado: ele ainda precisa de alguma coisa. Selecione a Cidadela.",
		"You could use some shooters, but the Crossbow is greyed out: it still needs something. Select the Citadel.",
		"Falta quien dispare de lejos, pero el Ballestero aparece apagado: todavía necesita algo. Selecciona la Ciudadela." },
	{ "27", "O Besteiro pede uma Cidadela de nível 2 e uma Oficina. Vamos melhorar a Cidadela.",
		"The Crossbow needs a level 2 Citadel and a Workshop. Let's upgrade the Citadel.",
		"El Ballestero pide una Ciudadela de nivel 2 y un Taller. Vamos a mejorar la Ciudadela." },
	{ "28", "Escolha a melhoria da Cidadela, a que tem uma seta, e espere ela terminar.",
		"Pick the Citadel upgrade, the one with an arrow, and wait for it to finish.",
		"Elige la mejora de la Ciudadela, la que tiene una flecha, y espera a que termine." },
	{ "29", "A Cidadela está no nível 2; ela chega até o 5. Agora selecione o Ferreiro. Se não o achar, use Construtor livre[tecla F2].",
		"The Citadel is now level 2; it goes up to 5. Now select the Smith. If you can't find him, use Idle builder[tecla F2].",
		"La Ciudadela está en el nivel 2; llega hasta el 5. Ahora selecciona al Herrero. Si no lo encuentras, usa Constructor libre[tecla F2]." },
	{ "29a", "Abra Construir.", "Open Build.", "Abre Construir." },
	{ "29b", "Escolha a Oficina e um pedaço de chão livre. Espere a obra terminar.",
		"Pick the Workshop and a clear patch of ground. Wait for it to be finished.",
		"Elige el Taller y un trozo de suelo libre. Espera a que termine la obra." },
	{ "29c", "Com a Oficina, já dá para treinar Besteiros. Selecione o Arsenal de novo.",
		"With the Workshop you can train Crossbowmen. Select the Armory again.",
		"Con el Taller ya puedes entrenar Ballesteros. Selecciona otra vez la Armería." },
	{ "30", "Primeiro, com o Arsenal selecionado, [ir] no chão longe dele: é o ponto de reunião, para onde vão as tropas novas.",
		"First, with the Armory selected, [ir] the ground away from it: that sets the rally point, where new troops go.",
		"Primero, con la Armería seleccionada, [ir] el suelo lejos de ella: es el punto de reunión, adonde van las tropas nuevas." },
	{ "31", "Agora ponha dois Besteiros na fila e espere os dois ficarem prontos.",
		"Now queue two Crossbowmen and wait for both of them.",
		"Ahora pon dos Ballesteros en la cola y espera a que estén listos." },
	{ "32", "Selecione o exército inteiro: use o botão Todo o exército[tecla Ctrl+A], ou a caixa em volta das tropas.",
		"Select your whole army: use the Whole army button[tecla Ctrl+A], or the box around the troops.",
		"Selecciona todo el ejército: usa el botón Todo el ejército[tecla Ctrl+A], o la caja alrededor de las tropas." },
	{ "33", "Leve as tropas para o sul, pela estrada, até os quatro obeliscos. [Fila], as ordens entram na fila, uma depois da outra.",
		"Move your troops south down the road to the four obelisks. [Fila], orders are queued one after another.",
		"Lleva las tropas al sur por el camino hasta los cuatro obeliscos. [Fila], las órdenes entran en cola, una tras otra." },
	{ "34", "Mais adiante, um Homem-escorpião fecha o caminho. Com as tropas selecionadas, [ir] nele para atacar.",
		"A little farther on, a Scorpionman blocks the way. With your troops selected, [ir] him to attack.",
		"Más adelante, un Hombre escorpión cierra el paso. Con las tropas seleccionadas, [ir] a él para atacarlo." },
	{ "35", "Adiante há um bando de Carcaças. Em vez de todos baterem no mesmo, use Atacar e escolha o chão perto deles: as tropas avançam lutando com quem aparecer.",
		"Farther along there is a group of Husks. Instead of all striking the same one, use Attack and pick the ground near them: your troops advance, fighting whoever shows up.",
		"Más adelante hay un grupo de Cascarones. En vez de golpear todos al mismo, usa Atacar y elige el suelo cerca de ellos: las tropas avanzan luchando con quien aparezca." },
	{ "36", "Você já sabe mover, lutar, construir, converter e produzir. Está pronto para a primeira batalha!",
		"You now know how to move, fight, build, convert and produce. You are ready for your first battle!",
		"Ya sabes mover, luchar, construir, convertir y producir. ¡Estás listo para tu primera batalla!" },
};

std::string lessonText(const std::string &file, bool touch)
{
	const std::string key = file.size() > 6 ? lower(file.substr(6)) : "";
	std::string s;
	for (const Step &p : kSteps)
		if (key == p.key) s = tr(p.pt, p.en, p.es);
	auto put = [&](const std::string &what, const std::string &with) {
		for (size_t at; (at = s.find(what)) != std::string::npos;) s.replace(at, what.size(), with);
	};
	put("[sel]", touch ? tr("toque", "tap", "toca") : tr("clique", "click", "haz clic en"));
	put("[Sel]", touch ? tr("Toque", "Tap", "Toca") : tr("Clique", "Click", "Haz clic en"));
	put("[ir]", touch ? tr("toque", "tap", "toca") : tr("clique com o botão direito", "right-click", "haz clic derecho en"));
	put("[Ir]", touch ? tr("Toque", "Tap", "Toca") : tr("Clique com o botão direito", "Right-click", "Haz clic derecho en"));
	put("[Caixa]", touch ? tr("Segure o dedo e arraste uma caixa", "Hold your finger and drag a box", "Mantén el dedo y arrastra una caja") : tr("Clique e arraste uma caixa", "Click and drag a box", "Haz clic y arrastra una caja"));
	put("[Fila]", touch ? tr("Com o botão + ligado", "With the + button on", "Con el botón + activado") : tr("Com Shift apertado", "Holding Shift", "Con Shift pulsado"));
	for (size_t at; (at = s.find("[tecla ")) != std::string::npos;) {
		const size_t end = s.find(']', at);
		const std::string k = s.substr(at + 7, end - at - 7);
		s.replace(at, end - at + 1, touch ? "" : " (" + k + ")");
	}
	return s;
}
} // namespace

void Game::tell(const MapEffect &e, int doer)
{
	const std::string s = lessonText(e.text, s_.touch);
	if (s.empty()) return mapFile_[0] == '@' && !vfs_.has(e.text) ? speak(e, doer) : openScene(e.text);
	if (e.type != eTellFlag) {
		lesson_ = s;
		a_.play("message.wav", 0.6f);
		return;
	}
	lesson_.clear();
	Scene last;
	last.lines.push_back({ s, tr("Tutorial", "Tutorial", "Tutorial"), -1 });
	last.flag = e.p1;
	scenes_.push_back(std::move(last));
	setMode(kNormal);
}

void Game::tellLesson()
{
	bool taught = false;
	for (const MapTrigger &t : world.script.triggers) taught |= t.cond == cPickUnits || t.cond == cPickBuilding || t.cond == cDialog;
	if (!taught || resultShown_) return;
	struct Note {
		int what;
		Code code;
		int n;
	};
	std::vector<Note> notes;
	bool open = false;
	for (EntId id : selection_) {
		const Ent *e = world.get(id);
		if (!e || e->owner != me) continue;
		const int what = e->kind == Kind::Unit ? cPickUnits : cPickBuilding;
		const Code c = world.codeOf(*e);
		auto it = std::find_if(notes.begin(), notes.end(), [&](const Note &n) { return n.what == what && n.code == c; });
		if (it != notes.end()) it->n++;
		else notes.push_back({ what, c, 1 });
		open |= e->kind == Kind::Building && e->built;
	}
	// Os números das janelas do original: 31 é a de construir, 7 a de treinar.
	if (menu_ == kBuildMenu) notes.push_back({ cDialog, {}, 31 });
	if (open) notes.push_back({ cDialog, {}, 7 });
	u32 sum = 1;
	for (const Note &n : notes) sum = (sum ^ (n.code.v + u32(n.what) * 131 + u32(n.n) * 7919)) * 16777619u;
	if (sum == told_) return;
	told_ = sum;
	Cmd c;
	c.type = CmdType::Note;
	issue(c);
	for (const Note &n : notes) c.arg = n.what, c.code = n.code, c.x = n.n, issue(c);
}

void Game::drawLesson()
{
	if (lesson_.empty() || resultShown_) return;
	const bool T = s_.touch;
	const float W = float(r_.width()), side = float(s_.inset) + (T ? 130 : 24) * S, size = (T ? 29 : 25) * S, w = std::min(W - side * 2, 1120 * S), pad = 18 * S;
	const std::vector<std::string> lines = t_.wrap(Font::Body, size, lesson_, w - pad * 2);
	const Rect r { (W - w) / 2, (T ? 78 : 62) * S, w, float(lines.size()) * size * 1.28f + pad * 1.4f };
	frameBox(r);
	float y = r.y + pad * 0.76f;
	for (const std::string &l : lines) t_.draw(Font::Body, size, r.x + r.w / 2, y, l, rgb(0xF6ECD2), Align::Center), y += size * 1.28f;
	lessonEnd_ = r.y + r.h;
}
