// Uma partida em andamento: simulação, câmera, desenho, comandos e interface.
#pragma once
#include "data/items.h"
#include "game/art.h"
#include "game/effects.h"
#include "game/lang.h"
#include "game/match.h"
#include "hal/audio.h"
#include "hal/text.h"
#include "sim/world.h"

union SDL_Event;
class Online;

/// Resoluções oferecidas para desenhar o mundo, em linhas; 0 = a da tela.
constexpr int kLines[] = { 0, 360, 480, 540, 720, 900, 1080, 1440, 2160, 4320 };

struct Settings {
	VideoOptions video;
	float effects = 0.8f, voices = 0.9f, music = 0.45f;
	float uiScale = 1;
	bool touch = false;       // botões grandes e gestos
	bool dragSelects = false; // no toque: arrastar com um dedo seleciona em vez de rolar
	bool edgeScroll = true, healthBars = false, cheatsAllowed = true, showFps = false;
	bool remade = true; // heróis recriados; desligado = os originais
	bool newEffects = true; // fogo, raios e explosões por fórmula; desligado = os desenhos do jogo
	int scrollSpeed = 100;
	int inset = 0; // furo da câmera: pixels livres nas laterais
	void load(const Ini &i);
	void save(Ini &i) const;
};

struct Rect {
	float x = 0, y = 0, w = 0, h = 0;
	bool has(float px, float py) const { return px >= x && py >= y && px < x + w && py < y + h; }
};

/// Botão da interface: refeito a cada quadro, clicado no quadro seguinte.
struct Button {
	Rect r;
	int id = 0, arg = 0;
	Code code;
	std::string tipTitle, tipText;
	int hotkey = 0;
	bool enabled = true;
};

// book.cpp
const char *spellSheet(int spell); // o desenho original que combina com a magia
const char *spellSound(int spell);

enum class Exit { None, Quit, Restart };
enum Panel { kNoPanel, kMenu, kOptions, kCheats, kResult, kSpawn, kHero, kHelp, kSave, kLoad, kTrade, kScene, kGoals, kBagPanel, kShop, kQuest, kAllies, kBook, kChat };

class Game {
public:
	Game(const Vfs &vfs, const Rules &rules, Renderer &r, Text &text, Audio &audio, Settings &settings, const std::string &userDir);
	~Game();
	bool startMatch(const MatchConfig &m);
	bool loadSlot(const std::string &slot);
	bool saveSlot(const std::string &slot);
	void keep() { saveSlot(slotName("auto")); } // o aplicativo vai fechar ou sair da frente
	void event(const SDL_Event &e);
	void frame(double dt); // simula e desenha
	Exit exit = Exit::None;
	bool canRestart = true;
	int portrait = -1; // o retrato que o jogador escolheu para o herói; -1 = o da raça
	bool demo = false;
	World world;
	int me = 0; // jogador desta tela
	Mission quest; // vazia fora da campanha
	bool guest = false; // o herói é só desta partida
	int prize = 0;      // experiência a mais na vitória
	Online *net = nullptr; // a sala, na partida em rede
	bool online() const;   // com a sala ainda de pé: sem pausa, trapaça nem jogo salvo
	void netReady();
	void netStep(double dt);

	// Usados pelos testes.
	void select(const std::vector<EntId> &ids) { selection_ = ids; }
	void openPanel(int p) { panel_ = p % 100, tab_ = p / 100; }
	void hold(int mode, Code item, int turns, int from = -1) { placing_ = item, turned_ = turns & 1, wallPiece_ = turns % 3, setMode(Mode(mode)), wallFrom_ = from; }
	void showRadius() { radius_ = true; }
	void showBuild() { menu_ = kBuildMenu; }
	Effects &effects() { return effects_; }
	bool over() const { return resultShown_; }
	bool busy() const { return panel_ != kNoPanel; }
	void issue(Cmd c);
	void centerOn(float px, float py);
	void setSpeed(float s) { speed_ = s; }
	void preload(const std::function<void(float)> &progress);
	std::function<void()> onSettings; // opções mudaram: gravar
	std::function<void()> onResolution; // a resolução mudou: a janela acompanha

private:
	
	enum Mode { kNormal, kAimMove, kAimAttack, kAimPatrol, kAimRepair, kAimConvert, kAimEnter, kAimRally, kPlace, kAimSpawn, kAimWall, kAimGuard };
	enum Menu { kNoMenu, kBuildMenu, kSpellMenu, kChoiceMenu, kFormMenu, kMoodMenu }; // o que a grade de comandos mostra
	struct Fx {
		std::string sheet;
		int fw, fh, hx, hy, frames, col = 0;
		i32 x, y;
		double age = 0, life = 1;
		int row = 0, team = 8, mode = 2;
		bool ground = false, hold = false;
		float fps = 14;
	};
	struct Message {
		std::string text;
		Color color;
		double age = 0;
		i32 x = -1, y = -1;
	};
	struct Look { // o que a tela lembra de cada entidade
		EntId id = 0;
		bool seen = false;
		float flash = 0;
	};

	// Mundo na tela
	void layout();
	float zoom() const; // pixels da tela por pixel do mapa
	float baseZoom() const; // sem a roda nem os dedos
	float farthest() const; // a vista não passa do mapa nem do que a placa desenha
	void zoomTo(float z, float sx, float sy); // o ponto (sx, sy) da tela fica parado
	void setLines(int lines);
	void clampCamera();
	void screenToWorld(float sx, float sy, float &wx, float &wy) const;
	void worldToScreen(float wx, float wy, float &sx, float &sy) const;
	EntId pick(float sx, float sy, bool friendlyFirst) const;
	void drawWorld(double dt);
	void drawEntity(const Ent &e, float alpha);
	void drawOverlay();
	void drawFog(double dt);
	void drawMarks();
	void addFx(const std::string &code, i32 x, i32 y, bool ground = false, int mode = 2, int row = 0, float fps = 14);
	void consumeEvents();
	void voice(Code c, const char *kind, int variants, EntId who = 0);
	void soundAt(const std::string &name, i32 x, i32 y, float vol = 1);
	void say(const std::string &s, Color c = {}, i32 x = -1, i32 y = -1);

	// Comandos
	void smart(float sx, float sy, bool queued);
	void aimAt(float sx, float sy, bool queued);
	void setMode(Mode m) { mode_ = m, wallFrom_ = -1; }
	void boxSelect(Rect r, bool add);
	void clickSelect(float sx, float sy, bool add, bool twice);
	void cleanSelection();
	void deselect();
	void selectArmy();
	void selectIdleBuilder();
	void selectHero(bool center);
	void press(const Button &b);
	bool pressUi(float x, float y, bool longPress);
	bool solid(float x, float y) const;
	void ghostCell(int &cx, int &cy) const;
	void place(bool keep);
	void unitOrder(Act a, EntId target, int cx, int cy, bool queued);
	void bindMap();
	void miniClick(float x, float y, bool order);
	void fingerDown(i64 id, float x, float y);
	void fingerMove(i64 id, float x, float y);
	void fingerUp(i64 id, float x, float y);
	void scrollStep(double dt);
	float *sliderValue(int id, float &lo, float &hi);

	void key(int sym, int mods);
	struct Piece {
		Code code;
		int x, y;
	};
	std::vector<Piece> wallLine(int cx, int cy) const; // do começo marcado até (cx, cy)
	void turn(); // vira a construção que está sendo colocada
	void convertHere();
	void drawBuilding(const SpriteSheet &s, const AnimInfo &a, const BuildDef &b, int cx, int cy, int col, int row, int team, Color c, bool turned);
	Ent *lead(); // quem manda na grade de comandos
	bool ownUnits() const;

	// Interface
	void drawHud(double dt);
	void drawTop();
	void drawMinimap();
	void drawSelection();
	void drawCommands();
	void drawTouchKeys();
	void drawMessages(double dt);
	void drawTooltip();
	void drawPanels();
	void panelMenu(Rect r);
	void panelOptions(Rect r);
	void panelCheats(Rect r);
	void panelResult(Rect r);
	void panelSpawn(Rect r);
	void panelKeys(Rect r);
	void panelTrade(Rect r);
	void panelSlots(Rect r, bool save);
	void frameBox(Rect r, bool strong = false);
	void bar(Rect r, float k, Color c);
	bool button(Rect r, int id, const std::string &label, bool on = false, bool enabled = true, int arg = 0);
	Button &iconButton(Rect r, int id, int arg, bool enabled, bool on = false);
	void slider(Rect r, int id, const std::string &label, float value, float lo, float hi, const std::string &shown);
	void toggle(Rect r, int id, const std::string &label, bool on);
	void costLine(float x, float y, float size, const Cost &c, bool check);
	void drawIcon(Code item, Rect r, bool enabled);
	void drawHeroFace(Rect r, Color tint = {});
	void drawActionIcon(int icon, Rect r, bool enabled);
	void drawBelt(); // poções, bolsa e missão do herói

	// Magias e ficha do herói (book.cpp)
	std::string spellName(int spell) const;
	std::string skillName(int skill) const;
	std::string skillText(int skill, int points) const;
	std::string callingName(const HeroSetup &h) const; // classe e raça
	std::string choiceName(int spell, int choice) const;
	void drawChoice(int spell, int choice, Rect r);
	void drawSchool(int school, Rect r, bool enabled);
	void drawSpell(int spell, Rect r, bool enabled);
	Code heroCode(const Player &p) const { return rules_.heroOf(p.heroSetup.race >= 0 ? p.heroSetup.race : p.race); }
	std::vector<int> knownSpells() const;
	void describeSpell(Button &b, int spell) const;
	void cast(int spell, int choice = -1);
	float spellWait() const;
	void drawBlessings(const Ent &e, Rect over);
	void panelBook(Rect r);
	void panelHero(Rect r);

	// Inventário, lojas e missões (bag.cpp)
	void panelBag(Rect r);
	void panelShop(Rect r);
	void panelQuest(Rect r);
	void panelAllies(Rect r);
	void drawItem(int item, Rect r, Color tint = {});
	void drawBagIcon(Rect r);
	void drawPotion(int potion, Rect r, bool enabled = true);
	void itemSlot(Rect r, int slot, int item, const std::string &label, int price = 0, const char *hollow = nullptr);
	void itemCard(Rect r, int item);
	int itemAt(int slot) const; // o item daquele espaço das janelas; 0 = nenhum
	void pressBag(const Button &b);
	bool hasAllies() const;
	void packOrder(int act, int x, int y = -1);
	void drink(int potion);
	void questNews(const Event &e);
	void openQuest();
	std::string questSummary(const QuestDef &q) const;
	std::string payText(const QuestDef &q) const;
	std::string questWords(const std::string &text, const QuestDef &q, const std::string &leader) const;
	std::string itemText(int item) const;
	std::string powerList(const Powers &p) const;
	void drawChest(const Chest &c, float alpha);
	const Chest *chestNear(float wx, float wy) const;
	void resIcon(int res, float x, float y, float size);
	std::string whyText(Why w, Code missing) const;
	void describe(Button &b, Code item, Why why, Code missing);
	void finish(bool won);
	void saveHero(bool won);
	void adjust(int id, float t); // controle deslizante
	void quickSave();
	void quickLoad();
	std::string slotName(const std::string &slot) const { return quest.on() ? quest.slot + "-" + slot : slot; }

	// Partida em rede (online.cpp)
	bool cheats() const { return s_.cheatsAllowed && !online(); }
	void netOver();
	void netCopy();
	void hear();
	void drawWait();
	void startTyping();
	void sendChat(int scope);
	void sendPhrase(int i);
	bool typeEvent(const SDL_Event &e);
	void drawTyping();
	void panelChat(Rect r);

	// Cenas e objetivos do cenário
	struct Line {
		std::string text, name;
		int portrait = -1; // -1: o herói do jogador
	};
	struct Scene {
		std::vector<Line> lines;
		int flag = -1; // marca do cenário que vale quando a cena acaba
	};
	void openScene(const std::string &file);
	void nextLine(bool skip);
	void panelScene();
	void panelGoals(Rect r);
	void drawWeather(double dt);
	void drawClock();
	void drawLesson();
	void tell(const MapEffect &e); // uma instrução do tutorial, ou uma cena
	void tellLesson(); // conta à simulação o que está selecionado e aberto
	std::string goalText() const;
	std::string titleName(const Ent &e) const;

	const Vfs &vfs_;
	const Rules &rules_;
	Renderer &r_;
	Text &t_;
	Audio &a_;
	Settings &s_;
	std::string user_;
	std::unique_ptr<Art> art_;
	Scenario map_;
	std::string mapFile_;
	std::unordered_map<Code, TexId> tiles_;
	std::vector<std::pair<int, int>> tileSize_;
	TexId fogTex_ = 0, waterTex_ = 0, miniTex_ = 0;
	std::vector<float> fogV_, fogE_;
	std::vector<Look> looks_;
	std::vector<Fx> fx_;
	Effects effects_;
	std::vector<Message> messages_;

	double clock_ = 0, acc_ = 0, fps_ = 60, sinceFog_ = 1, real_ = 0;
	float speed_ = 1;
	bool paused_ = false;
	float camX_ = 0, camY_ = 0, zoomUser_ = 0; // canto da vista, em pixels do mapa
	float S = 1;                               // escala da interface

	std::vector<EntId> selection_;
	std::array<std::vector<EntId>, 10> groups_;
	Mode mode_ = kNormal;
	HeroNames names_;
	int choosing_ = -1, bookSchool_ = -1, waited_ = 1; // magia à espera da escolha; escola aberta; a última espera, em passos
	Code placing_, spawnCode_;
	int wallFrom_ = -1, wallPiece_ = 0; // peça: 0 canto, 1 deitada, 2 em pé
	bool turned_ = false, radius_ = false; // construção virada; raio de comando à mostra
	Menu menu_ = kNoMenu;
	bool addMode_ = false, boxMode_ = false, loopPick_ = false; // loopPick_: a próxima tropa escolhida se repete sem parar
	Form form_ = Form::Block;
	u8 formTurn_ = 0; // em oitavos de volta
	bool together_ = true;
	int slot_ = -1; // espaço escolhido no inventário ou na loja (kSlot*, em bag.cpp)
	struct Talk { // o que a janela da missão mostra
		int quest = -1, news = 0;
		EntId house = 0;
		std::string leader;
	} talk_;
	std::string lesson_; // a instrução do tutorial que está na tela
	u32 told_ = 0;       // o que tellLesson contou por último
	float lessonEnd_ = 0; // até onde vai a caixa da instrução
	Rect belt_;
	int panel_ = kNoPanel, tab_ = 0, page_ = 0, spawnCount_ = 1, spawnRace_ = 0;
	int dropAsk_ = -1; // posição salva à espera da confirmação para apagar
	bool resultShown_ = false, won_ = false, heroSaved_ = false;
	std::vector<Button> buttons_, live_;
	Rect worldView_, mini_, cmdBox_, selBox_;
	std::vector<Rect> solid_; // partes da interface que seguram o clique

	// Ponteiros
	float mx_ = -1, my_ = -1; // negativo: o mouse ainda não se mexeu nesta partida
	bool leftDown_ = false, dragging_ = false, middle_ = false, miniDrag_ = false;
	float downX_ = 0, downY_ = 0;
	double lastClick_ = -10;
	float lastX_ = 0, lastY_ = 0;
	int sliderId_ = 0;
	Rect sliderRect_;
	struct Finger {
		i64 id;
		float x, y, x0, y0;
		double t0;
	};
	std::vector<Finger> fingers_;
	enum Gesture { gNone, gTap, gPan, gBox, gPinch, gUi, gMini, gSlider, gPlace } gesture_ = gNone;
	float pinch0_ = 0, zoom0_ = 1;
	bool longFired_ = false;
	Button tip_;
	double tipUntil_ = 0;
	bool keys_[8] {};
	i32 alarmX_ = -1, alarmY_ = -1;
	struct Mark {
		float x, y;
		double age;
		Color c;
	};
	std::vector<Mark> marks_;
	double autoSave_ = 0;
	u32 pickSeed_ = 1;
	int lastTap_ = 0;
	Code lastTapCode_;
	bool pressed_ = false; // dedo em cima de um botão
	Button candidate_;
	std::vector<Scene> scenes_; // a primeira está na tela
	size_t line_ = 0;
	double lineAt_ = 0, flash_ = 0, thunder_ = 4, rainAt_ = 0;
	double themeIn_ = 0; // o tema entra quando a vinheta do resultado acaba
	int ending_ = 0; // 1 venceu, 2 perdeu: o resultado espera as cenas acabarem
	struct Said {
		int from = 0;
		std::string text;
	};
	std::vector<Said> talks_; // a conversa inteira, para a janela
	std::array<u8, kMaxPlayers> seats_ {};
	std::string draft_;
	bool typing_ = false, netGone_ = false;
	int chatTo_ = 0, left_ = 0; // left_: passos que faltam no turno em curso
	u32 turn_ = 0;
	double dry_ = 0; // há quanto tempo a sala não manda turno
	int lastGroup_ = -1;
	double lastGroupAt_ = -10;
};
