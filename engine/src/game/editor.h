// O editor de mapas: pinta o terreno, põe enfeites, construções e tropas, escreve os acontecimentos e grava em SCN
// (docs/FORMATOS.md). O mapa fica em <user>/maps; o que não foi gravado, num rascunho ao lado dele.
#pragma once
#include "data/terrain.h"
#include "game/art.h"
#include "game/lang.h"
#include "game/match.h"
#include "game/skin.h"
#include "hal/audio.h"

#include <deque>

union SDL_Event;

/// O que o aplicativo pede, nas chaves edit* do match.ini.
struct EditOrder {
	std::string file;  // "@NOME.SCN"
	std::string from;  // de onde ele parte, se ainda não existe: outro mapa ou a receita de um sorteado; vazio = em branco
	std::string title;
	int cells = 128;
	char ground = 'G';
	bool on() const { return file.size() > 5 && file[0] == '@'; }
	static EditOrder read(const Ini &match);
};

class Editor : Skin {
public:
	enum class Leave { No, Quit, Test };
	Editor(const Vfs &vfs, const Rules &rules, Renderer &r, Text &text, Audio &audio, Settings &settings, const std::string &userDir);
	~Editor();
	bool open(const EditOrder &o);
	/// Prepara as imagens; também depois de um teste, que solta as da placa.
	void wake();
	void preload(const std::function<void(float)> &progress);
	void event(const SDL_Event &e);
	void frame(double dt);
	void keep(); // guarda o rascunho: o aplicativo vai sair da frente
	/// A partida que experimenta o mapa, com o herói do jogador emprestado.
	MatchConfig trial(const HeroSetup &hero) const;
	const Scenario &map() const { return map_; }
	void back() { leave = Leave::No, panel_ = eNone; } // voltou do teste
	Leave leave = Leave::No;

	// Usados pelos testes e pelas capturas.
	enum Tool { kGround, kRoad, kWall, kPiece, kDecor, kHouse, kTroop, kChest, kSpot, kPick, kErase, kTools };
	enum Pane { eNone, eMenu, eProps, eSides, eEvents, eEvent, eCode, eCheck, eHelp, eLeave };
	void use(int tool, int group = 0, int item = 0);
	void openPane(int pane, int event = 0);
	void centerOn(float px, float py);
	void click(int cx, int cy, bool erase = false); // na célula dada
	bool save();
	Scenario &scenario() { return map_; }
	void changed() { groundChanged(); }

private:
	enum Kind { kNone = -1, kFeature, kBuilding, kArmy, kBox, kStart }; // o que há no mapa além do chão
	struct Ref {
		int kind = kNone, i = 0;
		bool operator==(const Ref &) const = default;
	};
	struct Step { // para desfazer
		Scenario map;
		std::string corners;
	};
	struct Entry { // um lugar da paleta
		Code code;
		std::string name;
	};
	struct Tile {
		TexId tex = 0;
		int w = 0, h = 0;
	};
	struct Problem {
		std::string text;
		int cx = -1, cy = -1;
		bool grave = false;
	};

	// Mapa (editor.cpp)
	void begin(); // começo de uma mudança: o que há agora fica guardado para desfazer
	void finish(); // fim dela: se nada mudou, não conta
	void cancel(); // a mudança em curso não vale
	void undo(bool again);
	void groundChanged();
	bool sweeps();
	void stroke(float sx, float sy, bool first);
	void sweep(float x, float y, float dx, float dy, bool erase); // o caminho desde o último ponto, sem pular pedaços
	void place(float sx, float sy);
	void wipe(float sx, float sy, bool first);
	void sample(float sx, float sy); // conta-gotas
	bool put(int cx, int cy);
	void sprinkle(float wx, float wy);
	bool fits(Code building, int cx, int cy, const std::vector<u8> &taken) const;
	std::vector<u8> taken(int except = -1) const; // células das construções do mapa
	Ref pick(float sx, float sy, int kinds) const;
	MapObject *object(Ref r);
	void remove(Ref r);
	void setSides(int n);
	void moveTo(Ref r, int cx, int cy);
	std::vector<Problem> check() const;
	bool startFits(int side, int &bx, int &by) const;
	std::string path(const char *tail) const;
	bool own(const std::string &file, Scenario &out);
	void dropDraft();
	void press(const Button &b);
	bool pressUi(float x, float y);
	void down(float x, float y, bool now);
	void drag(float x, float y, float dx, float dy);
	void miniClick(float x, float y);
	void fingerDown(i64 id, float x, float y);
	void fingerMove(i64 id, float x, float y);
	void fingerUp(i64 id, float x, float y);
	bool arrow(int sym, bool on);
	void key(int sym, int mods);
	void pan(double dt);
	void entries(); // refaz a paleta
	/// As tropas ou as construções de um grupo: os que não são de raça nenhuma e, depois deles, um por raça.
	std::vector<Entry> roster(bool troops, int g) const;
	static std::string rosterName(bool troops, int g);
	int groups() const;
	std::string groupName(int g) const;
	std::string setName(const char *set) const;
	int sideCount() const { return int(map_.starts.size()); }
	std::string sideName(int side, bool any = false) const;
	void say(const std::string &s, Color c = rgb(0xF0E4C8)) { note_ = s, noteColor_ = c, noteAt_ = real_; }
	void startTyping(int what);
	void stopTyping();
	bool typeEvent(const SDL_Event &e);
	std::string *typed();

	// Tela (editor_view.cpp)
	void layout();
	float zoom() const;
	float farthest() const;
	void zoomTo(float z, float sx, float sy);
	void clampCamera();
	void toWorld(float sx, float sy, float &wx, float &wy) const { wx = camX_ + sx / zoom(), wy = camY_ + sy / zoom(); }
	void cellAt(float sx, float sy, int &cx, int &cy) const;
	const Tile &tile(Code c);
	TexId thumb(Code c);
	const AnimSet &anims(Code c);
	void drawWorld();
	void drawObject(Kind k, const MapObject &m, Color c);
	void drawGhost();
	void drawMarks(); // nomes e lugares por cima do mundo
	void drawTools();
	void drawTop();
	void drawPalette();
	void drawMini();
	void drawNote();
	void drawPicture(Kind k, Code c, Rect r, Color tint = {});
	int colorOf(int side) const { return side >= 0 && side < sideCount() ? side : 8; }
	void refreshMini();
	bool solid(float x, float y) const;

	// Janelas (editor_panels.cpp)
	void drawPanes();
	void paneMenu(Rect r);
	void paneProps(Rect r);
	void paneSides(Rect r);
	void paneEvents(Rect r);
	void paneEvent(Rect r);
	void paneCode(Rect r);
	void paneCheck(Rect r);
	void paneHelp(Rect r);
	void paneLeave(Rect r);
	void pressPane(const Button &b);
	std::string summary(const MapTrigger &t) const;
	std::string codeName(Code c) const;
	/// Um número ajustável: menos, valor, mais. `slot` diz qual (fieldValue).
	void field(Rect r, const std::string &label, int slot, const std::string &shown, bool wide = false);
	int fieldValue(int slot) const;
	void setField(int slot, int value);
	void step(int slot, int by);

	const Vfs &vfs_;
	const Rules &rules_;
	Audio &a_;
	std::string user_;
	std::unique_ptr<Art> art_;
	Pieces pieces_;
	Terrain terrain_;
	GroundTones tones_;
	Rng rng_;

	EditOrder order_;
	Scenario map_;
	std::string corners_;
	std::deque<Step> undo_, redo_;
	bool dirty_ = false, stroking_ = false, moved_ = false;
	double draftAt_ = 0, real_ = 0, clock_ = 0;

	// Ferramenta em uso
	int tool_ = kGround;
	std::array<int, kTools> group_ {}, item_ {};
	std::vector<Entry> entries_;
	float scroll_ = 0, most_ = 0; // da paleta, em pixels
	int size_ = 1, amount_ = 1;   // pincel; quantos enfeites por vez
	bool spread_ = false, mixed_ = true;
	int side_ = kNoSide;
	int grid_ = 0; // 0 nada, 1 as peças, 2 onde não se passa
	int lastTile_ = -1;
	float sprinkled_[2] {};
	u8 wipes_ = 31; // o que a borracha leva, um bit por Kind, e as estradas no quinto
	Ref sel_;
	int grabX_ = 0, grabY_ = 0;
	bool grabbed_ = false;

	// Tela
	std::unordered_map<Code, Tile> tiles_;
	std::unordered_map<Code, TexId> thumbs_;
	int thumbsLeft_ = 0; // quantas miniaturas ainda se faz neste quadro
	std::unordered_map<Code, AnimSet> anims_;
	TexId waterTex_ = 0, miniTex_ = 0;
	int waterSide_ = 0;
	double miniAt_ = -1;
	float camX_ = 0, camY_ = 0, zoomUser_ = 0;
	Rect tools_, top_, palette_, list_, mini_;
	std::vector<Rect> solid_;
	std::string note_;
	Color noteColor_;
	double noteAt_ = -100;

	// Janelas
	int panel_ = eNone, event_ = 0, page_ = 0;
	int codeSlot_ = 0, codeGroup_ = 0, codeBack_ = eNone, codeEffect_ = 0; // a escolha em curso, e para onde ela volta
	int aim_ = 0; // campo de lugar à espera de um clique no mapa
	int typing_ = 0;
	std::vector<Problem> problems_;

	// Ponteiros
	bool leftDown_ = false, middle_ = false, miniDrag_ = false, rightDown_ = false, listDrag_ = false;
	struct Finger {
		i64 id;
		float x, y, x0, y0;
	};
	std::vector<Finger> fingers_;
	enum Gesture { gNone, gWait, gDraw, gPinch, gUi, gList, gMini, gSlider } gesture_ = gNone;
	float pinch0_ = 1, zoom0_ = 1;
	Button candidate_;
	bool keys_[4] {};
};
