#include <SFML/Graphics.hpp>
#include <SFML/Audio.hpp>
#include <vector>
#include <string>
#include <iostream>
#include <fstream>
#include <sstream>
#include <functional>
#include <memory>
#include <cmath>
#include <algorithm>
#include <map>
#include <cstdlib>

// =========================================================================
// PHAN 1: CAU HINH HE THONG - VIP PRO 3D THEME & NEON PURPLE
// =========================================================================
namespace Config {
	const unsigned int WIN_W = 1300;
	const unsigned int WIN_H = 800;
	const float PIANO_Y = 450.f;

	const sf::Color BG_COLOR(0, 0, 0, 0); // Trong suốt để thấy ảnh nền

	const sf::Color KEY_WHITE = sf::Color(255, 255, 255);
	const sf::Color KEY_BLACK(2, 2, 5);

	// Tông Tím Neon cho tương tác & đỏ đậm cho mục tiêu (Target)
	const sf::Color PRESSED_COLOR(250, 0, 255);
	const sf::Color TARGET_COLOR(250,0, 255);
	const sf::Color FELT_COLOR(20, 0, 40);

	const sf::Color UI_ACCENT(200, 50, 255); // Viền sáng Tím Neon
	const sf::Color UI_PANEL(20, 15, 35, 150); // Giữ nguyên độ mờ cửa sổ phụ
	const sf::Color TEXT_COLOR(255, 255, 255);
}

sf::View getLetterboxView(sf::View view, int windowWidth, int windowHeight) {
	float windowRatio = (float)windowWidth / (float)windowHeight; float viewRatio = view.getSize().x / view.getSize().y;
	float sizeX = 1.f, sizeY = 1.f, posX = 0.f, posY = 0.f;
	if (windowRatio < viewRatio) { sizeY = windowRatio / viewRatio; posY = (1.f - sizeY) / 2.f; }
	else { sizeX = viewRatio / windowRatio; posX = (1.f - sizeX) / 2.f; }
	view.setViewport(sf::FloatRect(posX, posY, sizeX, sizeY)); return view;
}

void drawProPanel(sf::RenderWindow& win, sf::RectangleShape& panel) {
	win.draw(panel);
	sf::RectangleShape inner = panel; inner.setSize({ panel.getSize().x - 2.f, panel.getSize().y - 2.f });
	inner.setPosition(panel.getPosition().x + 1.f, panel.getPosition().y + 1.f); inner.setFillColor(sf::Color::Transparent);
	inner.setOutlineThickness(1.f); inner.setOutlineColor(sf::Color(200, 50, 255, 80));
	win.draw(inner);
	sf::VertexArray grad(sf::Quads, 4);
	grad[0].position = panel.getPosition(); grad[1].position = { panel.getPosition().x + panel.getSize().x, panel.getPosition().y };
	grad[2].position = { panel.getPosition().x + panel.getSize().x, panel.getPosition().y + 50.f }; grad[3].position = { panel.getPosition().x, panel.getPosition().y + 50.f };
	grad[0].color = sf::Color(255, 255, 255, 30); grad[1].color = sf::Color(255, 255, 255, 30);
	grad[2].color = sf::Color(255, 255, 255, 0); grad[3].color = sf::Color(255, 255, 255, 0); win.draw(grad);
}

// =========================================================================
// HỆ THỐNG THÔNG BÁO SIÊU MƯỢT (TEXT ONLY - FIXED TOP RIGHT)
// =========================================================================
class NotificationSystem {
public:
	struct Notification { std::string text; float timer; };
	std::vector<Notification> notifs; sf::Font& font;
	const size_t MAX_VISIBLE_NOTIFS = 2;

	NotificationSystem(sf::Font& f) : font(f) {}
	void add(std::string msg) {
		notifs.push_back({ msg, 3.0f });
		if (notifs.size() > MAX_VISIBLE_NOTIFS) notifs.erase(notifs.begin());
	}
	void update(float dt) {
		for (int i = 0; i < notifs.size(); i++) {
			notifs[i].timer -= dt;
			if (notifs[i].timer <= 0) { notifs.erase(notifs.begin() + i); i--; }
		}
	}
	void draw(sf::RenderWindow& win) {
		float y = 15.f;
		for (auto it = notifs.rbegin(); it != notifs.rend(); ++it) {
			sf::Text t(it->text, font, 16); t.setStyle(sf::Text::Bold);
			t.setFillColor(sf::Color::White);
			t.setOutlineThickness(1.5f); t.setOutlineColor(Config::UI_ACCENT);

			float w = t.getGlobalBounds().width;
			t.setPosition(Config::WIN_W - w - 20.f, y);

			float alpha = std::min(255.f, it->timer * 255.f);
			sf::Color fill = t.getFillColor(); fill.a = (int)alpha; t.setFillColor(fill);
			sf::Color out = t.getOutlineColor(); out.a = (int)alpha; t.setOutlineColor(out);

			win.draw(t); y += 30.f;
		}
	}
};
NotificationSystem* g_notifier = nullptr;

class SoundManager {
public:
	static sf::SoundBuffer& getBuffer(const std::string& filename) {
		static std::map<std::string, sf::SoundBuffer> buffers;
		if (buffers.find(filename) == buffers.end()) buffers[filename].loadFromFile(filename);
		return buffers[filename];
	}
};

struct NoteEvent { sf::Keyboard::Key key; bool pressed; sf::Time time; };
struct RecordTrack { std::string name; std::vector<NoteEvent> events; };

class RecordSystem {
public:
	bool isRecording = false, isReplaying = false; std::vector<NoteEvent> currentBuffer;
	std::vector<RecordTrack> savedRecords; int selectedRecordIdx = -1;
	sf::Clock recordClock, replayClock; size_t replayIndex = 0;
	RecordSystem() { loadFromFile("records.txt"); }
	void toggleRecord() {
		if (isReplaying) return; isRecording = !isRecording;
		if (isRecording) { currentBuffer.clear(); recordClock.restart(); if (g_notifier) g_notifier->add("RECORDING STARTED..."); }
		else if (!currentBuffer.empty()) {
			savedRecords.push_back({ "Track " + std::to_string(savedRecords.size() + 1), currentBuffer });
			selectedRecordIdx = (int)savedRecords.size() - 1; if (g_notifier) g_notifier->add("TRACK SAVED!");
		}
		else { if (g_notifier) g_notifier->add("RECORDING STOPPED (EMPTY)"); }
	}
	void startReplay() {
		if (isRecording || savedRecords.empty() || selectedRecordIdx < 0) return;
		isReplaying = true; replayIndex = 0; replayClock.restart(); if (g_notifier) g_notifier->add("REPLAYING: " + savedRecords[selectedRecordIdx].name);
	}
	void recordInput(sf::Keyboard::Key key, bool pressed) { if (isRecording && !isReplaying) currentBuffer.push_back({ key, pressed, recordClock.getElapsedTime() }); }
	void saveToFile(const std::string& filename) {
		std::ofstream out(filename);
		for (auto& track : savedRecords) {
			out << "TRACK|" << track.name << "\n";
			for (auto& ev : track.events) out << ev.key << " " << ev.pressed << " " << ev.time.asMilliseconds() << "\n";
		}
	}
	void loadFromFile(const std::string& filename) {
		std::ifstream in(filename); if (!in.is_open()) return;
		savedRecords.clear(); std::string line;
		while (std::getline(in, line)) {
			if (line.substr(0, 6) == "TRACK|") savedRecords.push_back({ line.substr(6), {} });
			else {
				std::istringstream iss(line); int k; bool p; int t;
				if (iss >> k >> p >> t && !savedRecords.empty()) savedRecords.back().events.push_back({ (sf::Keyboard::Key)k, p, sf::milliseconds(t) });
			}
		}
		if (!savedRecords.empty()) selectedRecordIdx = 0;
	}
};

class Metronome {
private:
	sf::SoundBuffer buffer; sf::Sound tickSound; sf::Clock clock; bool isRunning = false; int bpm = 120;
public:
	Metronome() { if (buffer.loadFromFile("metronome.wav")) tickSound.setBuffer(buffer); }
	void toggle() { isRunning = !isRunning; if (isRunning) clock.restart(); if (g_notifier) g_notifier->add(isRunning ? "METRONOME: ON" : "METRONOME: OFF"); }
	void changeBPM(int delta) { bpm = std::max(30, std::min(300, bpm + delta)); if (g_notifier) g_notifier->add("BPM SET TO: " + std::to_string(bpm)); }
	int getBPM() const { return bpm; } bool getIsRunning() const { return isRunning; }
	void update() { if (!isRunning) return; if (clock.getElapsedTime().asSeconds() >= 60.0f / bpm) { tickSound.play(); clock.restart(); } }
};

class ChordPlayer {
public:
	std::string chromaticScale[48] = {
		"sounds/17.wav", "sounds/b12.wav", "sounds/18.wav", "sounds/b13.wav", "sounds/19.wav", "sounds/20.wav", "sounds/b14.wav", "sounds/21.wav", "sounds/b15.wav", "sounds/22.wav", "sounds/b16.wav", "sounds/23.wav",
		"sounds/24.wav", "sounds/b17.wav", "sounds/25.wav", "sounds/b18.wav", "sounds/26.wav", "sounds/27.wav", "sounds/b19.wav", "sounds/28.wav", "sounds/b20.wav", "sounds/29.wav", "sounds/b21.wav", "sounds/30.wav",
		"sounds/31.wav", "sounds/b22.wav", "sounds/32.wav", "sounds/b23.wav", "sounds/33.wav", "sounds/34.wav", "sounds/b24.wav", "sounds/35.wav", "sounds/b25.wav", "sounds/36.wav", "sounds/b26.wav", "sounds/37.wav",
		"sounds/38.wav", "sounds/b27.wav", "sounds/39.wav", "sounds/b28.wav", "sounds/40.wav", "sounds/41.wav", "sounds/b29.wav", "sounds/42.wav", "sounds/b30.wav", "sounds/43.wav", "sounds/b31.wav", "sounds/44.wav"
	};
	sf::Sound activeSounds[24]; int soundIndex = 0;
	int rootNotes[14] = { 0, 2, 4, 5, 7, 9, 11, 0, 2, 4, 5, 7, 9, 11 }; int chordTypes[14] = { 0, 1, 1, 0, 0, 1, 2, 0, 1, 1, 0, 2, 1, 3 };
	int baseOctave = 4; std::string lastPlayedStr = "None";
	const std::string noteNames[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
	const std::string type3Names[4] = { "Maj", "Min", "Dim", "Sus4" }; const std::string type4Names[4] = { "Maj7", "Min7", "Dom7", "m7b5" };
	void playSlot(int slot, float volume) {
		int root = rootNotes[slot], type = chordTypes[slot]; bool is4Note = slot >= 7; std::vector<int> intervals;
		if (!is4Note) {
			if (type == 0) intervals = { 0, 4, 7 }; else if (type == 1) intervals = { 0, 3, 7 };
			else if (type == 2) intervals = { 0, 3, 6 }; else intervals = { 0, 5, 7 };
		}
		else {
			if (type == 0) intervals = { 0, 4, 7, 11 }; else if (type == 1) intervals = { 0, 3, 7, 10 };
			else if (type == 2) intervals = { 0, 4, 7, 10 }; else intervals = { 0, 3, 6, 10 };
		}
		int startIdx = (baseOctave - 3) * 12 + root;
		for (int offset : intervals) {
			int noteIdx = startIdx + offset;
			if (noteIdx >= 0 && noteIdx < 48) {
				activeSounds[soundIndex].setBuffer(SoundManager::getBuffer(chromaticScale[noteIdx]));
				activeSounds[soundIndex].setVolume(volume); activeSounds[soundIndex].play(); soundIndex = (soundIndex + 1) % 24;
			}
		}
		lastPlayedStr = "F" + std::to_string((slot % 7) + 1) + (is4Note ? " (S): " : ": ") + noteNames[root] + " " + (is4Note ? type4Names[type] : type3Names[type]);
	}
};

struct PlaybackNote { std::vector<sf::Keyboard::Key> keys; std::string noteName; int durationMs = 500; };
struct SongData { std::string title; std::vector<PlaybackNote> sequence; };

class UIButton {
private:
	sf::RectangleShape shape; sf::VertexArray gradient; sf::Text label; std::function<void()> onClick; bool isVisible = true;
	sf::Color defFill, hoverFill, outCol;
public:
	UIButton(float x, float y, float w, float h, std::string text, sf::Font& font, std::function<void()> callback) {
		defFill = Config::UI_PANEL; hoverFill = sf::Color(150, 0, 255, 240); outCol = Config::UI_ACCENT;
		shape.setSize({ w, h }); shape.setPosition(x, y); shape.setFillColor(defFill); shape.setOutlineThickness(1.5f); shape.setOutlineColor(outCol);
		gradient.setPrimitiveType(sf::Quads); gradient.resize(4);
		gradient[0].position = { x, y }; gradient[1].position = { x + w, y }; gradient[2].position = { x + w, y + h }; gradient[3].position = { x, y + h };
		gradient[0].color = sf::Color(255, 255, 255, 40); gradient[1].color = sf::Color(255, 255, 255, 40);
		gradient[2].color = sf::Color(0, 0, 0, 60); gradient[3].color = sf::Color(0, 0, 0, 60);
		label.setFont(font); label.setString(text); label.setCharacterSize(13); label.setFillColor(sf::Color::White); label.setStyle(sf::Text::Bold);
		sf::FloatRect bounds = label.getLocalBounds();
		label.setOrigin(bounds.left + bounds.width / 2.f, bounds.top + bounds.height / 2.f); label.setPosition(x + w / 2.f, y + h / 2.f);
		onClick = callback;
	}
	bool getVisible() const { return isVisible; } sf::Vector2f getPosition() const { return shape.getPosition(); } sf::Vector2f getSize() const { return shape.getSize(); }
	void update(sf::Vector2f mPos) {
		if (isVisible) { bool hover = shape.getGlobalBounds().contains(mPos); shape.setFillColor(hover ? hoverFill : defFill); shape.setOutlineColor(hover ? sf::Color::White : outCol); }
	}
	bool checkClick(sf::Vector2f mPos) { if (isVisible && shape.getGlobalBounds().contains(mPos)) { onClick(); return true; } return false; }
	void draw(sf::RenderWindow& win) { if (isVisible) { win.draw(shape); win.draw(gradient); win.draw(label); } }
	void setText(std::string text) {
		label.setString(text); sf::FloatRect b = label.getLocalBounds();
		label.setOrigin(b.left + b.width / 2.f, b.top + b.height / 2.f); label.setPosition(shape.getPosition().x + shape.getSize().x / 2.f, shape.getPosition().y + shape.getSize().y / 2.f);
	}
	void overrideColor(sf::Color c, sf::Color textCol, sf::Color hFill) { defFill = c; hoverFill = hFill; shape.setFillColor(defFill); shape.setOutlineColor(c); label.setFillColor(textCol); }
};

class StatusManager {
private:
	sf::RectangleShape box; sf::Text scoreText, octaveText, volSusText, recMetroText, chordText, noteDisplay;
public:
	StatusManager(sf::Font& font) {
		box.setSize({ 220.f, 350.f }); box.setPosition(20.f, 80.f); box.setFillColor(Config::UI_PANEL); box.setOutlineThickness(1.5f); box.setOutlineColor(Config::UI_ACCENT);
		scoreText.setFont(font); scoreText.setCharacterSize(20); scoreText.setFillColor(sf::Color(255, 215, 0)); scoreText.setStyle(sf::Text::Bold); scoreText.setPosition(35.f, 90.f);
		octaveText.setFont(font); octaveText.setCharacterSize(13); octaveText.setFillColor(sf::Color(255,255,255)); octaveText.setPosition(35.f, 125.f);
		volSusText.setFont(font); volSusText.setCharacterSize(13); volSusText.setFillColor(sf::Color(255, 255, 255)); volSusText.setPosition(35.f, 165.f);
		recMetroText.setFont(font); recMetroText.setCharacterSize(13); recMetroText.setFillColor(sf::Color(255, 255, 255)); recMetroText.setPosition(35.f, 205.f);
		chordText.setFont(font); chordText.setCharacterSize(16); chordText.setStyle(sf::Text::Bold); chordText.setFillColor(sf::Color(255, 0, 255)); chordText.setPosition(35.f, 245.f);
		noteDisplay.setFont(font); noteDisplay.setCharacterSize(16); noteDisplay.setStyle(sf::Text::Bold); noteDisplay.setFillColor(sf::Color(0, 255, 200)); noteDisplay.setPosition(35.f, 300.f);
	}
	void update(float targetOffset, const std::vector<std::string>& activeNotes, float vol, bool isSus, bool isRec, bool isMetro, int bpm, int score, std::string chordMode, int chordOctave) {
		scoreText.setString("SCORE: " + std::to_string(score));
		octaveText.setString("P. OCTAVE: " + std::to_string((int)(targetOffset / 420.f) + 1) + " (Up/Dn/[/])\nC. OCTAVE: " + std::to_string(chordOctave) + " (F8/F9)");
		volSusText.setString("VOLUME: " + std::to_string((int)vol) + "%\nSUSTAIN: " + std::string(isSus ? "ON" : "OFF"));
		recMetroText.setString("RECORD: " + std::string(isRec ? "ON" : "OFF") + "\nMETRO: " + std::string(isMetro ? "ON" : "OFF") + " (" + std::to_string(bpm) + ")");
		chordText.setString("LAST CHORD:\n" + chordMode);
		std::string text = "NOTES:\n"; for (size_t i = 0; i < activeNotes.size(); ++i) { text += activeNotes[i] + " "; if ((i + 1) % 4 == 0) text += "\n"; } noteDisplay.setString(text);
	}
	void draw(sf::RenderWindow& win) { drawProPanel(win, box); win.draw(scoreText); win.draw(octaveText); win.draw(volSusText); win.draw(recMetroText); win.draw(chordText); win.draw(noteDisplay); }
};

class PlaylistMenu {
public:
	sf::RectangleShape panel; bool isVisible = false; float scrollOffset = 0; float itemHeight = 35.f;
	PlaylistMenu() { panel.setSize({ 400.f, 210.f }); panel.setFillColor(sf::Color(25, 25, 35, 250)); panel.setOutlineThickness(2.f); panel.setOutlineColor(Config::UI_ACCENT); panel.setPosition(430.f, 120.f); }
	void processScroll(float delta, int maxItems) {
		if (!isVisible) return; scrollOffset -= delta; if (scrollOffset < 0) scrollOffset = 0;
		int maxVisible = (int)(panel.getSize().y / itemHeight); int maxScroll = std::max(0, maxItems - maxVisible); if (scrollOffset > maxScroll) scrollOffset = maxScroll;
	}
	int checkClick(sf::Vector2f mPos, int maxItems) {
		if (!isVisible || !panel.getGlobalBounds().contains(mPos)) return -1;
		float localY = mPos.y - panel.getPosition().y; int clickedIdx = (int)scrollOffset + (int)(localY / itemHeight);
		if (clickedIdx >= 0 && clickedIdx < maxItems) { isVisible = false; return clickedIdx; } return -1;
	}
	void draw(sf::RenderWindow& win, const std::vector<SongData>& playlist, sf::Font& font, int currentIdx) {
		if (!isVisible) return; drawProPanel(win, panel); int maxVisible = (int)(panel.getSize().y / itemHeight);
		for (int i = 0; i < maxVisible; i++) {
			int songIdx = (int)scrollOffset + i; if (songIdx >= (int)playlist.size()) break;
			sf::Text t; t.setFont(font); t.setCharacterSize(16); t.setString((songIdx == currentIdx ? ">> " : "   ") + playlist[songIdx].title);
			t.setFillColor(songIdx == currentIdx ? Config::TARGET_COLOR : Config::TEXT_COLOR); t.setPosition(panel.getPosition().x + 10.f, panel.getPosition().y + 8.f + i * itemHeight); win.draw(t);
		}
	}
};

class RecordListMenu {
public:
	sf::RectangleShape panel; bool isVisible = false; float scrollOffset = 0; float itemHeight = 35.f;
	RecordListMenu() { panel.setSize({ 300.f, 250.f }); panel.setFillColor(sf::Color(25, 25, 35, 250)); panel.setOutlineThickness(2.f); panel.setOutlineColor(Config::UI_ACCENT); panel.setPosition(680.f, 55.f); }
	void processScroll(float delta, int maxItems) {
		if (!isVisible) return; scrollOffset -= delta; if (scrollOffset < 0) scrollOffset = 0;
		int maxVisible = (int)((panel.getSize().y - 40.f) / itemHeight); int maxScroll = std::max(0, maxItems - maxVisible); if (scrollOffset > maxScroll) scrollOffset = maxScroll;
	}
	void checkClick(sf::Vector2f mPos, RecordSystem& rs) {
		if (!isVisible || !panel.getGlobalBounds().contains(mPos)) return;
		sf::FloatRect saveBtnRect(panel.getPosition().x + 10, panel.getPosition().y + panel.getSize().y - 35, panel.getSize().x - 20, 25);
		if (saveBtnRect.contains(mPos)) { rs.saveToFile("records.txt"); if (g_notifier) g_notifier->add("ALL RECORDS SAVED TO FILE!"); return; }
		int clickedIdx = (int)scrollOffset + (int)((mPos.y - panel.getPosition().y) / itemHeight); int maxVisible = (int)((panel.getSize().y - 40.f) / itemHeight);
		if (clickedIdx >= scrollOffset && clickedIdx < scrollOffset + maxVisible && clickedIdx < (int)rs.savedRecords.size()) {
			if ((mPos.x - panel.getPosition().x) > panel.getSize().x - 40.f) { rs.savedRecords.erase(rs.savedRecords.begin() + clickedIdx); if (g_notifier) g_notifier->add("TRACK DELETED!"); if (rs.selectedRecordIdx >= (int)rs.savedRecords.size()) rs.selectedRecordIdx = (int)rs.savedRecords.size() - 1; }
			else { rs.selectedRecordIdx = clickedIdx; isVisible = false; }
		}
	}
	void draw(sf::RenderWindow& win, RecordSystem& rs, sf::Font& font) {
		if (!isVisible) return; drawProPanel(win, panel); int maxVisible = (int)((panel.getSize().y - 40.f) / itemHeight);
		for (int i = 0; i < maxVisible; i++) {
			int idx = (int)scrollOffset + i; if (idx >= (int)rs.savedRecords.size()) break;
			float yPos = panel.getPosition().y + 5.f + i * itemHeight;
			sf::Text t; t.setFont(font); t.setCharacterSize(14); t.setString((idx == rs.selectedRecordIdx ? ">> " : "   ") + rs.savedRecords[idx].name);
			t.setFillColor(idx == rs.selectedRecordIdx ? Config::TARGET_COLOR : Config::TEXT_COLOR); t.setPosition(panel.getPosition().x + 10.f, yPos + 8.f); win.draw(t);
			sf::RectangleShape delBtn({ 20.f, 20.f }); delBtn.setPosition(panel.getPosition().x + panel.getSize().x - 30.f, yPos + 5.f); delBtn.setFillColor(sf::Color(180, 40, 40)); win.draw(delBtn);
			sf::Text tx("X", font, 12); tx.setFillColor(sf::Color::White); tx.setPosition(delBtn.getPosition().x + 6.f, delBtn.getPosition().y + 2.f); win.draw(tx);
		}
		sf::RectangleShape saveBtn({ panel.getSize().x - 20.f, 25.f }); saveBtn.setPosition(panel.getPosition().x + 10.f, panel.getPosition().y + panel.getSize().y - 35.f); saveBtn.setFillColor(sf::Color(0, 120, 80)); win.draw(saveBtn);
		sf::Text st("SAVE TO FILE", font, 14); sf::FloatRect bounds = st.getLocalBounds();
		st.setOrigin(bounds.left + bounds.width / 2.f, bounds.top + bounds.height / 2.f); st.setPosition(saveBtn.getPosition().x + saveBtn.getSize().x / 2.f, saveBtn.getPosition().y + saveBtn.getSize().y / 2.f); st.setFillColor(sf::Color::White); win.draw(st);
	}
};

class ChordConfigMenu {
public:
	sf::RectangleShape panel; bool isVisible = true; int currentAutoKey = 0;
	ChordConfigMenu() { panel.setSize({ 260.f, 350.f }); panel.setPosition(1020.f, 80.f); panel.setFillColor(sf::Color(25, 25, 35, 150)); panel.setOutlineThickness(2.f); panel.setOutlineColor(Config::UI_ACCENT); }
	void applyAutoMap(ChordPlayer& chordPlayer) {
		int majorScaleIntervals[] = { 0, 2, 4, 5, 7, 9, 11 }; int triadTypes[] = { 0, 1, 1, 0, 0, 1, 2 }; int seventhTypes[] = { 0, 1, 1, 0, 2, 1, 3 };
		for (int i = 0; i < 7; i++) { int note = (currentAutoKey + majorScaleIntervals[i]) % 12; chordPlayer.rootNotes[i] = note; chordPlayer.rootNotes[i + 7] = note; chordPlayer.chordTypes[i] = triadTypes[i]; chordPlayer.chordTypes[i + 7] = seventhTypes[i]; }
	}
	void handleMouseClick(sf::Vector2f mPos, ChordPlayer& chordPlayer) {
		if (!isVisible || !panel.getGlobalBounds().contains(mPos)) return;
		if (mPos.y >= 100.f && mPos.y <= 145.f) {
			if (mPos.x >= 1050.f && mPos.x <= 1085.f) { chordPlayer.baseOctave = std::max(3, chordPlayer.baseOctave - 1); if (g_notifier) g_notifier->add("CHORD OCTAVE: " + std::to_string(chordPlayer.baseOctave)); }
			if (mPos.x >= 1090.f && mPos.x <= 1125.f) { chordPlayer.baseOctave = std::min(6, chordPlayer.baseOctave + 1); if (g_notifier) g_notifier->add("CHORD OCTAVE: " + std::to_string(chordPlayer.baseOctave)); }
			if (mPos.x >= 1140.f && mPos.x <= 1180.f) { currentAutoKey = (currentAutoKey + 11) % 12; applyAutoMap(chordPlayer); if (g_notifier) g_notifier->add("AUTO KEY: " + chordPlayer.noteNames[currentAutoKey]); }
			if (mPos.x >= 1200.f && mPos.x <= 1245.f) { currentAutoKey = (currentAutoKey + 1) % 12; applyAutoMap(chordPlayer); if (g_notifier) g_notifier->add("AUTO KEY: " + chordPlayer.noteNames[currentAutoKey]); }
		}
		for (int i = 0; i < 7; i++) {
			float rowY = 155.f + i * 26.f;
			if (mPos.y >= rowY - 4.f && mPos.y <= rowY + 26.f) {
				if (mPos.x >= 1040.f && mPos.x <= 1080.f) { chordPlayer.rootNotes[i] = (chordPlayer.rootNotes[i] + 1) % 12; chordPlayer.rootNotes[i + 7] = chordPlayer.rootNotes[i]; }
				else if (mPos.x >= 1085.f && mPos.x <= 1155.f) chordPlayer.chordTypes[i] = (chordPlayer.chordTypes[i] + 1) % 4;
				else if (mPos.x >= 1160.f && mPos.x <= 1250.f) chordPlayer.chordTypes[i + 7] = (chordPlayer.chordTypes[i + 7] + 1) % 4;
			}
		}
	}
	void draw(sf::RenderWindow& win, sf::Font& font, ChordPlayer& chordPlayer) {
		if (!isVisible) return; drawProPanel(win, panel);
		sf::Text t("CHORD SETTINGS", font, 16); t.setPosition(1080.f, 90.f); t.setFillColor(Config::UI_ACCENT); win.draw(t);
		sf::Text octText("OCT:", font, 12); octText.setPosition(1030.f, 116.f); octText.setFillColor(Config::TEXT_COLOR); win.draw(octText);
		sf::RectangleShape btnDec({ 15.f, 15.f }); btnDec.setPosition(1065.f, 115.f); btnDec.setFillColor(sf::Color(60, 60, 70)); win.draw(btnDec); sf::Text tDec("<", font, 12); tDec.setPosition(1068.f, 115.f); win.draw(tDec);
		sf::Text octVal(std::to_string(chordPlayer.baseOctave), font, 13); octVal.setPosition(1085.f, 116.f); win.draw(octVal);
		sf::RectangleShape btnInc({ 15.f, 15.f }); btnInc.setPosition(1100.f, 115.f); btnInc.setFillColor(sf::Color(60, 60, 70)); win.draw(btnInc); sf::Text tInc(">", font, 12); tInc.setPosition(1103.f, 115.f); win.draw(tInc);
		sf::Text keyText("KEY(L/R):", font, 12); keyText.setPosition(1120.f, 116.f); keyText.setFillColor(sf::Color(100, 200, 255)); win.draw(keyText);
		sf::RectangleShape btnKeyDec({ 15.f, 15.f }); btnKeyDec.setPosition(1175.f, 115.f); btnKeyDec.setFillColor(sf::Color(0, 100, 150)); win.draw(btnKeyDec); sf::Text tKeyDec("<", font, 12); tKeyDec.setPosition(1178.f, 115.f); win.draw(tKeyDec);
		sf::Text keyVal(chordPlayer.noteNames[currentAutoKey], font, 13); keyVal.setPosition(1198.f, 116.f); win.draw(keyVal);
		sf::Text keyValSuffix("M", font, 11); keyValSuffix.setPosition(1216.f, 118.f); keyValSuffix.setFillColor(sf::Color(150, 150, 150)); win.draw(keyValSuffix);
		sf::RectangleShape btnKeyInc({ 15.f, 15.f }); btnKeyInc.setPosition(1235.f, 115.f); btnKeyInc.setFillColor(sf::Color(0, 100, 150)); win.draw(btnKeyInc); sf::Text tKeyInc(">", font, 12); tKeyInc.setPosition(1238.f, 115.f); win.draw(tKeyInc);
		sf::Text hdrText("Root", font, 11); hdrText.setPosition(1050.f, 138.f); hdrText.setFillColor(sf::Color(150, 150, 150)); win.draw(hdrText);
		sf::Text hdr3("3-Note", font, 11); hdr3.setPosition(1100.f, 138.f); hdr3.setFillColor(sf::Color(150, 150, 150)); win.draw(hdr3);
		sf::Text hdr4("4-Note (Shift)", font, 11); hdr4.setPosition(1165.f, 138.f); hdr4.setFillColor(sf::Color(150, 150, 150)); win.draw(hdr4);

		for (int i = 0; i < 7; i++) {
			float rowY = 155.f + i * 26.f;
			sf::Text fText("F" + std::to_string(i + 1), font, 14); fText.setPosition(1025.f, rowY + 2.f); fText.setFillColor(sf::Color(180, 180, 180)); win.draw(fText);
			sf::RectangleShape rootBox({ 35.f, 22.f }); rootBox.setPosition(1045.f, rowY); rootBox.setFillColor(sf::Color(40, 40, 50)); rootBox.setOutlineThickness(1.f); rootBox.setOutlineColor(sf::Color(80, 80, 80)); win.draw(rootBox);
			sf::Text rootText(chordPlayer.noteNames[chordPlayer.rootNotes[i]], font, 13); rootText.setPosition(1055.f, rowY + 3.f); win.draw(rootText);
			sf::RectangleShape type3Box({ 70.f, 22.f }); type3Box.setPosition(1085.f, rowY); type3Box.setFillColor(sf::Color(40, 40, 50)); type3Box.setOutlineThickness(1.f); type3Box.setOutlineColor(sf::Color(80, 80, 80)); win.draw(type3Box);
			sf::Text type3Text(chordPlayer.type3Names[chordPlayer.chordTypes[i]], font, 12); type3Text.setPosition(1095.f, rowY + 4.f); win.draw(type3Text);
			sf::RectangleShape type4Box({ 90.f, 22.f }); type4Box.setPosition(1160.f, rowY); type4Box.setFillColor(sf::Color(40, 40, 50)); type4Box.setOutlineThickness(1.f); type4Box.setOutlineColor(sf::Color(80, 80, 80)); win.draw(type4Box);
			sf::Text type4Text(chordPlayer.type4Names[chordPlayer.chordTypes[i + 7]], font, 12); type4Text.setPosition(1170.f, rowY + 4.f); win.draw(type4Text);
		}
	}
};

class VisualEffectsManager {
public:
	struct Spark { sf::RectangleShape shape; sf::Vector2f vel; float alpha = 255.f; sf::Color color; float lifeTime = 30.f; };
	std::vector<Spark> sparks;
	void addSpark(float x, float y, float w, sf::Color c) {
		Spark s; float size = (float)(rand() % 4 + 2); s.shape.setSize({ size, size });
		float randX = x + (rand() % (int)std::max(1.f, w)); s.shape.setPosition(randX, y);
		s.vel = { ((rand() % 100) - 50) / 40.f, -((rand() % 100) + 150) / 30.f };
		s.alpha = 255.f; s.color = c; s.lifeTime = (float)(rand() % 20 + 30); s.shape.setFillColor(c);
		sparks.push_back(s);
	}
	void update() {
		for (int i = 0; i < sparks.size(); i++) {
			sparks[i].shape.move(sparks[i].vel); sparks[i].alpha -= 255.f / sparks[i].lifeTime;
			if (sparks[i].alpha <= 0) { sparks.erase(sparks.begin() + i); i--; }
			else { sf::Color c = sparks[i].color; c.a = static_cast<sf::Uint8>(sparks[i].alpha); sparks[i].shape.setFillColor(c); }
		}
	}
	void draw(sf::RenderWindow& win) { for (auto& s : sparks) win.draw(s.shape); }
};

class PianoKey {
private:
	sf::RectangleShape body, shadow, redLine; sf::VertexArray overlay; sf::Text label; sf::Color baseCol;
	float x, y, w, h; bool isBlack, currentIsTarget = false;
	bool isKeybPressed = false, isMousePressedFlag = false;
	sf::Keyboard::Key triggerKey = sf::Keyboard::Unknown; std::string noteName; sf::Sound sound;
	sf::RectangleShape gloss;
public:
	PianoKey(float _x, float _y, float _w, float _h, bool _black, sf::Font& font, std::string soundFile, std::string _noteName) : x(_x), y(_y), w(_w), h(_h), isBlack(_black), noteName(_noteName) {
		baseCol = isBlack ? sf::Color(0, 0, 0) : Config::KEY_WHITE;
		body.setSize({ w, h }); body.setFillColor(baseCol); body.setOutlineThickness(1.5f); body.setOutlineColor(sf::Color(0, 0, 0));
		shadow.setFillColor(sf::Color(0, 0, 0, 0)); if (isBlack) { gloss.setSize({ w - 8.f, 12.f }); gloss.setFillColor(sf::Color(255, 255, 255, 55)); }
		overlay.setPrimitiveType(sf::Quads); overlay.resize(4);
		if (!isBlack) { redLine.setSize({ w, 6.f }); redLine.setFillColor(Config::FELT_COLOR); }
		label.setFont(font); label.setCharacterSize(13); label.setFillColor(isBlack ? sf::Color(220, 220, 220) : sf::Color(100, 100, 100)); label.setLineSpacing(1.1f);
		sound.setBuffer(SoundManager::getBuffer(soundFile));
	}
	bool getIsPressed() const { return isKeybPressed || isMousePressedFlag; }
	void forceRelease() { isKeybPressed = false; isMousePressedFlag = false; sound.stop(); }
	void handleKeyboardInput(bool pressed, bool isSustain) {
		if (pressed && !isKeybPressed) { if (!isMousePressedFlag) sound.play(); isKeybPressed = true; }
		else if (!pressed) { isKeybPressed = false; if (!isSustain && !isMousePressedFlag) sound.stop(); }
	}
	void handleMouseInput(bool pressed, bool isSustain) {
		if (pressed && !isMousePressedFlag) { if (!isKeybPressed) sound.play(); isMousePressedFlag = true; }
		else if (!pressed) { isMousePressedFlag = false; if (!isSustain && !isKeybPressed) sound.stop(); }
	}
	void setMapping(sf::Keyboard::Key key, std::string text) { triggerKey = key; if (!text.empty()) label.setString(text + "\n" + noteName); else label.setString(""); isKeybPressed = false; isMousePressedFlag = false; }
	bool contains(sf::Vector2f pos, float offset) { return sf::FloatRect(x - offset, y, w, h).contains(pos); }

	// Đồ họa phím 3D VIP: Lún xâu, Inner Shadow, Tím Neon khi nhấn
	void updateVisuals(float offset, bool isTarget) {
		currentIsTarget = isTarget; float curX = x - offset;
		bool pressed = getIsPressed();
		float curY = pressed ? y + 8.f : y; // Khi bấm lún sâu 8 pixel
		body.setPosition(curX, curY);

		sf::Color currentColor = baseCol;
		if (isTarget) currentColor = Config::TARGET_COLOR;
		else if (pressed) currentColor = Config::PRESSED_COLOR;

		body.setFillColor(currentColor);
		shadow.setSize({ w, pressed ? 2.f : 8.f }); // Bóng chân phím rút ngắn khi bấm
		shadow.setPosition(curX, y + h);
		if (!isBlack) redLine.setPosition(curX, curY); label.setPosition(curX + w / 2 - 12, curY + h - 45);

		overlay[0].position = { curX, curY }; overlay[1].position = { curX + w, curY };
		overlay[2].position = { curX + w, curY + h }; overlay[3].position = { curX, curY + h };
		if (!isBlack) {
			// Bevel 3D Phím Trắng
			overlay[0].color = sf::Color(255, 255, 255, pressed ? 80 : 180); overlay[1].color = sf::Color(255, 255, 255, pressed ? 80 : 180);
			overlay[2].color = sf::Color(0, 0, 0, pressed ? 120 : 60); overlay[3].color = sf::Color(0, 0, 0, pressed ? 120 : 60);
		}
		else {
			// KHÔNG highlight trắng nữa
			overlay[0].color = sf::Color(0, 0, 0, 0);
			overlay[1].color = sf::Color(0, 0, 0, 0);

			// giữ chút shadow dưới cho có depth
			overlay[2].color = sf::Color(0, 0, 0, 160);
			overlay[3].color = sf::Color(0, 0, 0, 160);
		}
	}
	void drawBeam(sf::RenderWindow& win, float offset) {
		if (!getIsPressed()) return;
		float curX = x - offset; sf::VertexArray beam(sf::Quads, 4);
		sf::Color bottomColor = currentIsTarget ? Config::TARGET_COLOR : Config::PRESSED_COLOR; bottomColor.a = 180;
		sf::Color topColor = bottomColor; topColor.a = 0; float beamHeight = 250.f;
		beam[0].position = sf::Vector2f(curX, y - beamHeight); beam[0].color = topColor; beam[1].position = sf::Vector2f(curX + w, y - beamHeight); beam[1].color = topColor;
		beam[2].position = sf::Vector2f(curX + w, y); beam[2].color = bottomColor; beam[3].position = sf::Vector2f(curX, y); beam[3].color = bottomColor;
		win.draw(beam);
	}
	void draw(sf::RenderWindow& win) { win.draw(body); win.draw(overlay); win.draw(shadow); if (!isBlack) win.draw(redLine); if (triggerKey != sf::Keyboard::Unknown) win.draw(label); }
	std::string getNoteName() const { return noteName; } float getX() const { return x; } float getW() const { return w; } sf::Keyboard::Key getTriggerKey() const { return triggerKey; }
};

class PianoBoard {
private:
	std::vector<PianoKey> whites, blacks; std::string wNotes[7] = { "C", "D", "E", "F", "G", "A", "B" }; float whiteKeyCount = 52.f;
public:
	float targetOffset = 0.f; float viewOffset = 0.f; VisualEffectsManager fxManager;
	void init(sf::Font& font) {
		targetOffset = 1380.f; viewOffset = 1380.f; whites.clear(); blacks.clear();
		float wW = 58.f, wH = 350.f, bW = 38.f, bH = 220.f; bool hasBlackNext[] = { true, true, false, true, true, true, false };
		for (int i = 0; i < (int)whiteKeyCount; i++) {
			float xPos = i * (wW + 2); int octave = (i + 5) / 7; int noteIndex = (i + 5) % 7; std::string wName = wNotes[noteIndex] + std::to_string(octave);
			whites.emplace_back(xPos, Config::PIANO_Y, wW, wH, false, font, "sounds/" + std::to_string(i + 1) + ".wav", wName);
			if (hasBlackNext[noteIndex] && i < whiteKeyCount - 1) {
				float bxPos = xPos + (wW + 2) - (bW / 2 + 1); std::string bName = wNotes[noteIndex] + "#" + std::to_string(octave);
				blacks.emplace_back(bxPos, Config::PIANO_Y, bW, bH, true, font, "sounds/b" + std::to_string(blacks.size() + 1) + ".wav", bName);
			}
		}
	}
	void updateMapping() {
		if (whites.empty()) return;
		for (auto& k : whites) k.setMapping(sf::Keyboard::Unknown, ""); for (auto& k : blacks) k.setMapping(sf::Keyboard::Unknown, "");
		int calcIndex = (int)std::round(targetOffset / 60.f); int firstW = std::max(0, std::min((int)whites.size() - 1, calcIndex));
		sf::Keyboard::Key wK[] = { sf::Keyboard::Q, sf::Keyboard::W, sf::Keyboard::E, sf::Keyboard::R, sf::Keyboard::T, sf::Keyboard::Y, sf::Keyboard::U, sf::Keyboard::I, sf::Keyboard::O, sf::Keyboard::P, sf::Keyboard::Z, sf::Keyboard::X, sf::Keyboard::C, sf::Keyboard::V, sf::Keyboard::B, sf::Keyboard::N, sf::Keyboard::M, sf::Keyboard::Comma, sf::Keyboard::Period, sf::Keyboard::Slash };
		std::string wL[] = { "Q","W","E","R","T","Y","U","I","O","P","Z","X","C","V","B","N","M",",",".","/" };
		for (int i = 0; i < 20 && (firstW + i) < (int)whites.size(); i++) whites[firstW + i].setMapping(wK[i], wL[i]);
		int bIdx = 0; while (bIdx < (int)blacks.size() && blacks[bIdx].getX() < whites[firstW].getX()) bIdx++;
		sf::Keyboard::Key bK[] = { sf::Keyboard::Num2, sf::Keyboard::Num3, sf::Keyboard::Num5, sf::Keyboard::Num6, sf::Keyboard::Num7, sf::Keyboard::Num9, sf::Keyboard::Num0, sf::Keyboard::S, sf::Keyboard::D, sf::Keyboard::F, sf::Keyboard::H, sf::Keyboard::J, sf::Keyboard::L, sf::Keyboard::SemiColon };
		std::string bL[] = { "2","3","5","6","7","9","0","S","D","F","H","J","L",";" };
		for (int i = 0; i < 14 && (bIdx + i) < (int)blacks.size(); i++) blacks[bIdx + i].setMapping(bK[i], bL[i]);
	}
	void shiftOctave(int dir) {
		if (dir < 0) targetOffset = (targetOffset <= 120.f) ? 0.f : targetOffset - 420.f;
		else if (dir > 0) targetOffset = (targetOffset == 0.f) ? 120.f : targetOffset + 420.f;
		if (targetOffset > 2220.f) targetOffset = 2220.f; updateMapping();
		if (g_notifier) g_notifier->add("PIANO OCTAVE CHANGED");
	}
	void handleInput(sf::Keyboard::Key key, bool pressed, bool isSustain) {
		for (auto& k : whites) { if (k.getTriggerKey() == key) k.handleKeyboardInput(pressed, isSustain); }
		for (auto& k : blacks) { if (k.getTriggerKey() == key) k.handleKeyboardInput(pressed, isSustain); }
	}
	void handleMousePress(sf::Vector2f mPos, bool isSustain) {
		bool hit = false;
		for (auto& k : blacks) { if (k.contains(mPos, viewOffset)) { k.handleMouseInput(true, isSustain); hit = true; break; } }
		if (!hit) { for (auto& k : whites) { if (k.contains(mPos, viewOffset)) { k.handleMouseInput(true, isSustain); break; } } }
	}
	void handleMouseRelease(bool isSustain) {
		for (auto& k : blacks) k.handleMouseInput(false, isSustain); for (auto& k : whites) k.handleMouseInput(false, isSustain);
	}
	void stopAllSounds() { for (auto& k : whites) k.forceRelease(); for (auto& k : blacks) k.forceRelease(); }
	std::vector<std::string> getActiveNoteNames() {
		std::vector<std::string> actives; for (auto& k : whites) if (k.getIsPressed()) actives.push_back(k.getNoteName()); for (auto& k : blacks) if (k.getIsPressed()) actives.push_back(k.getNoteName()); return actives;
	}
	void updateVisuals(sf::Keyboard::Key targetKey) {
		viewOffset += (targetOffset - viewOffset) * 0.12f;
		for (auto& k : whites) {
			bool isTarget = (k.getTriggerKey() == targetKey && targetKey != sf::Keyboard::Unknown); k.updateVisuals(viewOffset, isTarget);
			if (k.getIsPressed() && rand() % 100 < 35) fxManager.addSpark(k.getX() - viewOffset, Config::PIANO_Y, k.getW(), isTarget ? Config::TARGET_COLOR : Config::PRESSED_COLOR);
		}
		for (auto& k : blacks) {
			bool isTarget = (k.getTriggerKey() == targetKey && targetKey != sf::Keyboard::Unknown); k.updateVisuals(viewOffset, isTarget);
			if (k.getIsPressed() && rand() % 100 < 35) fxManager.addSpark(k.getX() - viewOffset, Config::PIANO_Y, k.getW(), isTarget ? Config::TARGET_COLOR : Config::PRESSED_COLOR);
		}
		fxManager.update();
	}
	void draw(sf::RenderWindow& win) {
		for (auto& k : whites) k.drawBeam(win, viewOffset); for (auto& k : blacks) k.drawBeam(win, viewOffset);
		for (auto& k : whites) k.draw(win); for (auto& k : blacks) k.draw(win); fxManager.draw(win);
	}
};

class InteractiveGame {
private:
	sf::RectangleShape box; sf::Text titleText, targetNoteText, upcomingText, instructionText, noteLabelText, finalScoreText;
	int currentSongIdx = 0; size_t currentStep = 0, autoPlayStep = 0;
	bool isFinished = false, isActive = false, isAutoPlaying = false, noteActive = false, restActive = false; sf::Clock autoPlayClock, manualRestClock;
	std::vector<std::string> split(const std::string& s, char delimiter) { std::vector<std::string> tokens; std::string token; std::istringstream tokenStream(s); while (std::getline(tokenStream, token, delimiter)) tokens.push_back(token); return tokens; }
	sf::Keyboard::Key charToKey(char c) { c = std::toupper(c); if (c >= 'A' && c <= 'Z') return static_cast<sf::Keyboard::Key>(c - 'A'); if (c >= '0' && c <= '9') return static_cast<sf::Keyboard::Key>(sf::Keyboard::Num0 + (c - '0')); return sf::Keyboard::Unknown; }
	std::string keyToStr(sf::Keyboard::Key k) { if (k >= sf::Keyboard::A && k <= sf::Keyboard::Z) return std::string(1, (char)('A' + (k - sf::Keyboard::A))); if (k >= sf::Keyboard::Num0 && k <= sf::Keyboard::Num9) return std::string(1, (char)('0' + (k - sf::Keyboard::Num0))); return "?"; }
	void centerText(sf::Text& t, float x, float y) { sf::FloatRect b = t.getLocalBounds(); t.setOrigin(b.left + b.width / 2.f, b.top + b.height / 2.f); t.setPosition(x, y); }
	void loadPlaylistFromFile(const std::string& filename) {
		std::ifstream file(filename); if (!file.is_open()) { playlist.push_back({ "Sample Song", {{{sf::Keyboard::Q}, "C4", 500}} }); return; }
		std::string line; SongData currentSong;
		while (std::getline(file, line)) {
			if (line.empty()) continue; line.erase(0, line.find_first_not_of(" \t\r\n")); size_t endpos = line.find_last_not_of(" \t\r\n"); if (endpos != std::string::npos) line.erase(endpos + 1); if (line.empty()) continue;
			if (line[0] == '[') { if (!currentSong.title.empty() && !currentSong.sequence.empty()) playlist.push_back(currentSong); currentSong = SongData(); currentSong.title = line.substr(1, line.size() - 2); }
			else {
				std::istringstream iss(line); std::string keyGroup, noteStr; int duration = 500;
				if (iss >> keyGroup >> noteStr) {
					if (!(iss >> duration)) duration = 500; PlaybackNote pn; pn.noteName = noteStr; pn.durationMs = duration;
					std::vector<std::string> keys = split(keyGroup, ','); for (auto& ks : keys) { sf::Keyboard::Key k = (ks == "-") ? sf::Keyboard::Unknown : charToKey(ks[0]); pn.keys.push_back(k); } currentSong.sequence.push_back(pn);
				}
			}
		}
		if (!currentSong.title.empty() && !currentSong.sequence.empty()) playlist.push_back(currentSong);
	}
public:
	std::vector<SongData> playlist; PlaylistMenu playlistMenu; int score = 100;
	InteractiveGame(sf::Font& font) {
		box.setSize({ 740.f, 350.f }); box.setPosition(260.f, 80.f); box.setFillColor(Config::UI_PANEL); box.setOutlineThickness(1.5f); box.setOutlineColor(Config::UI_ACCENT);
		titleText.setFont(font); titleText.setCharacterSize(22); titleText.setFillColor(Config::TEXT_COLOR); titleText.setStyle(sf::Text::Bold);
		instructionText.setFont(font); instructionText.setCharacterSize(14); instructionText.setFillColor(sf::Color(150, 150, 150)); instructionText.setString("Press targeted key or press SPACE to manually pass Rest Note (-)");
		targetNoteText.setFont(font); targetNoteText.setCharacterSize(70); targetNoteText.setFillColor(Config::TARGET_COLOR); targetNoteText.setStyle(sf::Text::Bold);
		noteLabelText.setFont(font); noteLabelText.setCharacterSize(22); noteLabelText.setFillColor(sf::Color(180, 200, 220)); noteLabelText.setStyle(sf::Text::Bold);
		upcomingText.setFont(font); upcomingText.setCharacterSize(30); upcomingText.setFillColor(sf::Color(100, 120, 130));
		finalScoreText.setFont(font); finalScoreText.setCharacterSize(45); finalScoreText.setFillColor(sf::Color::Yellow); finalScoreText.setStyle(sf::Text::Bold);
		loadPlaylistFromFile("songs.txt"); updateDisplay();
	}
	void toggleActive(PianoBoard* board = nullptr) { isActive = !isActive; if (!isActive) { playlistMenu.isVisible = false; isAutoPlaying = false; noteActive = false; restActive = false; if (board) board->stopAllSounds(); } score = 100; if (g_notifier) g_notifier->add(isActive ? "PRACTICE MODE: ON" : "PRACTICE MODE: OFF"); }
	void handleListClick(sf::Vector2f mPos, PianoBoard* board = nullptr) {
		if (!isActive) return; int selected = playlistMenu.checkClick(mPos, (int)playlist.size());
		if (selected != -1) { currentSongIdx = selected; currentStep = 0; autoPlayStep = 0; isAutoPlaying = false; isFinished = false; noteActive = false; restActive = false; score = 100; if (board) board->stopAllSounds(); updateDisplay(); if (g_notifier) g_notifier->add("PLAYING: " + playlist[currentSongIdx].title); }
	}
	void toggleAutoPlay(PianoBoard* board) {
		if (!isActive || playlist.empty()) return; isAutoPlaying = !isAutoPlaying;
		if (isAutoPlaying) { autoPlayStep = 0; currentStep = 0; isFinished = false; noteActive = false; restActive = false; autoPlayClock.restart(); updateDisplay(); }
		else { noteActive = false; if (board) board->stopAllSounds(); }
		if (g_notifier) g_notifier->add(isAutoPlaying ? "AUTOPLAY: ON" : "AUTOPLAY: OFF");
	}
	bool getActive() const { return isActive; } void togglePlaylist() { if (isActive) playlistMenu.isVisible = !playlistMenu.isVisible; } void hidePlaylist() { playlistMenu.isVisible = false; } void handleScroll(float delta) { if (isActive) playlistMenu.processScroll(delta, (int)playlist.size()); }
	bool isPlaylistVisible() const { return isActive && playlistMenu.isVisible; } sf::Keyboard::Key getCurrentTargetKey() { if (!isActive || isFinished || playlist.empty() || currentStep >= playlist[currentSongIdx].sequence.size()) return sf::Keyboard::Unknown; return playlist[currentSongIdx].sequence[currentStep].keys[0]; }
	void processInput(sf::Keyboard::Key key) {
		if (!isActive || isFinished || playlist.empty() || isAutoPlaying) return;
		if (key == sf::Keyboard::Left || key == sf::Keyboard::Right || key == sf::Keyboard::Up || key == sf::Keyboard::Down || key == sf::Keyboard::LBracket || key == sf::Keyboard::RBracket || key == sf::Keyboard::PageUp || key == sf::Keyboard::PageDown || key == sf::Keyboard::LShift || key == sf::Keyboard::RShift || key == sf::Keyboard::F8 || key == sf::Keyboard::F9) return;
		PlaybackNote& currentNote = playlist[currentSongIdx].sequence[currentStep];
		if (currentNote.keys[0] == sf::Keyboard::Unknown) { if (key == sf::Keyboard::Space) { currentStep++; restActive = false; if (currentStep >= playlist[currentSongIdx].sequence.size()) isFinished = true; updateDisplay(); } else { score = std::max(0, score - 5); } return; }
		bool hit = false; for (auto k : currentNote.keys) if (key == k) hit = true;
		if (hit) { currentStep++; if (currentStep >= playlist[currentSongIdx].sequence.size()) isFinished = true; updateDisplay(); }
		else { score = std::max(0, score - 5); }
	}
	void updateDisplay() {
		if (playlist.empty()) return; float cx = 630.f; titleText.setString((isAutoPlaying ? "[AUTO] " : "PLAYING: ") + playlist[currentSongIdx].title); centerText(titleText, cx, 120.f); centerText(instructionText, cx, 150.f);
		if (isFinished) {
			targetNoteText.setString("FINISHED"); targetNoteText.setFillColor(sf::Color(100, 255, 100)); centerText(targetNoteText, cx, 200.f);
			finalScoreText.setString("FINAL SCORE: " + std::to_string(score)); centerText(finalScoreText, cx, 250.f);
			noteLabelText.setString(""); upcomingText.setString("Select a song from PLAYLIST to continue."); upcomingText.setCharacterSize(18); centerText(upcomingText, cx, 310.f);
		}
		else {
			targetNoteText.setFillColor(Config::TARGET_COLOR); auto& currentPN = playlist[currentSongIdx].sequence[currentStep]; std::string keyStr = "";
			if (currentPN.keys[0] == sf::Keyboard::Unknown) keyStr = "REST [SPACE]"; else { keyStr = "[ "; for (size_t i = 0; i < currentPN.keys.size(); i++) keyStr += keyToStr(currentPN.keys[i]) + (i == currentPN.keys.size() - 1 ? "" : ","); keyStr += " ]"; }
			targetNoteText.setString(keyStr); noteLabelText.setString(currentPN.noteName); centerText(noteLabelText, cx, 180.f); centerText(targetNoteText, cx, 230.f);
			std::string nextKeys = ""; size_t limit = std::min(currentStep + 6, playlist[currentSongIdx].sequence.size());
			for (size_t i = currentStep + 1; i < limit; ++i) { sf::Keyboard::Key nk = playlist[currentSongIdx].sequence[i].keys[0]; nextKeys += (nk == sf::Keyboard::Unknown ? "-" : keyToStr(nk)) + "  "; }
			upcomingText.setCharacterSize(30); upcomingText.setString(nextKeys); centerText(upcomingText, cx, 290.f);
		}
	}
	void updateEngine(PianoBoard& board) {
		if (!isActive || playlist.empty() || isFinished) return;
		if (currentStep >= playlist[currentSongIdx].sequence.size()) { isFinished = true; updateDisplay(); return; }
		if (isAutoPlaying) {
			if (autoPlayStep >= playlist[currentSongIdx].sequence.size()) { isAutoPlaying = false; board.stopAllSounds(); noteActive = false; return; }
			PlaybackNote& currentNote = playlist[currentSongIdx].sequence[autoPlayStep];
			if (!noteActive) { for (auto k : currentNote.keys) if (k != sf::Keyboard::Unknown) board.handleInput(k, true, false); noteActive = true; autoPlayClock.restart(); }
			if (autoPlayClock.getElapsedTime().asMilliseconds() >= currentNote.durationMs) {
				for (auto k : currentNote.keys) if (k != sf::Keyboard::Unknown) board.handleInput(k, false, false);
				autoPlayStep++; noteActive = false; currentStep = autoPlayStep;
				if (currentStep >= playlist[currentSongIdx].sequence.size()) { isFinished = true; isAutoPlaying = false; } updateDisplay();
			}
		}
		else {
			PlaybackNote& currentNote = playlist[currentSongIdx].sequence[currentStep];
			if (currentNote.keys[0] == sf::Keyboard::Unknown) {
				if (!restActive) { restActive = true; manualRestClock.restart(); }
				if (manualRestClock.getElapsedTime().asMilliseconds() >= currentNote.durationMs) { currentStep++; restActive = false; if (currentStep >= playlist[currentSongIdx].sequence.size()) isFinished = true; updateDisplay(); }
			}
			else { restActive = false; }
		}
	}
	void draw(sf::RenderWindow& win, sf::Font& font) {
		if (!isActive) return; drawProPanel(win, box); win.draw(titleText); win.draw(instructionText); win.draw(noteLabelText); win.draw(targetNoteText); win.draw(upcomingText);
		if (isFinished) win.draw(finalScoreText); playlistMenu.draw(win, playlist, font, currentSongIdx);
	}
};

class PianoApp {
private:
	sf::RenderWindow window; sf::View view; sf::Font font;
	RecordSystem recorder; Metronome metronome; ChordPlayer chordPlayer; ChordConfigMenu chordMenu; RecordListMenu recordMenu;
	sf::Texture bgTexture; sf::Sprite bgSprite; bool hasBgImage = false;
	std::unique_ptr<PianoBoard> board; bool isSustain = false; float currentVol = 100.f;
	StatusManager* status; InteractiveGame* gameMode; std::vector<UIButton*> buttons;
	sf::RectangleShape topBar; sf::Text topTitle, topTitleShadow;
	bool showVolConfig = false, showMetroConfig = false; UIButton* btnVolMain, * btnMetroMain, * btnTrackSelect;
	bool keyStates[sf::Keyboard::KeyCount] = { false };

public:
	PianoApp() {
		window.create(sf::VideoMode(Config::WIN_W, Config::WIN_H), " Piano Studio ", sf::Style::Default); window.setFramerateLimit(60); window.setKeyRepeatEnabled(false);
		view.setSize(Config::WIN_W, Config::WIN_H); view.setCenter(Config::WIN_W / 2.f, Config::WIN_H / 2.f); window.setView(view);

		if (!font.loadFromFile("C:/Windows/Fonts/arial.ttf")) std::cout << "Khong tim thay Arial.\n";
		g_notifier = new NotificationSystem(font);

		if (bgTexture.loadFromFile("background.jpg") || bgTexture.loadFromFile("background.png")) {
			bgTexture.setSmooth(true); bgSprite.setTexture(bgTexture); bgSprite.setScale(Config::WIN_W / (float)bgTexture.getSize().x, Config::WIN_H / (float)bgTexture.getSize().y); hasBgImage = true;
		}

		topBar.setSize({ (float)Config::WIN_W, 70.f }); topBar.setFillColor(Config::UI_PANEL);
		topTitleShadow.setFont(font); topTitleShadow.setString("PIANO STUDIO"); topTitleShadow.setCharacterSize(22); topTitleShadow.setFillColor(sf::Color(0, 0, 0, 180)); topTitleShadow.setStyle(sf::Text::Bold); topTitleShadow.setPosition(32.f, 24.f);
		topTitle.setFont(font); topTitle.setString("PIANO STUDIO "); topTitle.setCharacterSize(22); topTitle.setFillColor(Config::UI_ACCENT); topTitle.setStyle(sf::Text::Bold); topTitle.setPosition(30.f, 22.f);

		board = std::make_unique<PianoBoard>(); board->init(font); board->updateMapping();
		status = new StatusManager(font); gameMode = new InteractiveGame(font);

		auto btnPower = new UIButton(1210.f, 20.f, 70.f, 30.f, "POWER", font, [this]() { window.close(); }); btnPower->overrideColor(sf::Color(180, 40, 40), sf::Color::White, sf::Color(220, 60, 60)); buttons.push_back(btnPower);
		float startX = 220.f;
		buttons.push_back(new UIButton(startX, 20.f, 100.f, 30.f, "PRACTICE", font, [this]() { gameMode->toggleActive(board.get()); }));
		buttons.push_back(new UIButton(startX + 110.f, 20.f, 90.f, 30.f, "PLAYLIST", font, [this]() { gameMode->togglePlaylist(); showVolConfig = false; showMetroConfig = false; recordMenu.isVisible = false; }));
		buttons.push_back(new UIButton(startX + 210.f, 20.f, 95.f, 30.f, "AUTOPLAY", font, [this]() { gameMode->toggleAutoPlay(board.get()); }));
		buttons.push_back(new UIButton(startX + 315.f, 20.f, 85.f, 30.f, "SUSTAIN", font, [this]() { isSustain = !isSustain; if (!isSustain) board->stopAllSounds(); if (g_notifier) g_notifier->add(isSustain ? "SUSTAIN: ON" : "SUSTAIN: OFF"); }));
		btnVolMain = new UIButton(startX + 410.f, 20.f, 80.f, 30.f, "VOLUME", font, [this]() { showVolConfig = !showVolConfig; showMetroConfig = false; gameMode->hidePlaylist(); recordMenu.isVisible = false; }); buttons.push_back(btnVolMain);
		btnMetroMain = new UIButton(startX + 500.f, 20.f, 80.f, 30.f, "METRO", font, [this]() { showMetroConfig = !showMetroConfig; showVolConfig = false; gameMode->hidePlaylist(); recordMenu.isVisible = false; }); buttons.push_back(btnMetroMain);
		buttons.push_back(new UIButton(startX + 590.f, 20.f, 80.f, 30.f, "RECORD", font, [this]() { recorder.toggleRecord(); }));
		btnTrackSelect = new UIButton(startX + 680.f, 20.f, 90.f, 30.f, "RECORDS", font, [this]() { recordMenu.isVisible = !recordMenu.isVisible; showVolConfig = false; showMetroConfig = false; gameMode->hidePlaylist(); }); buttons.push_back(btnTrackSelect);
		buttons.push_back(new UIButton(startX + 780.f, 20.f, 80.f, 30.f, "REPLAY", font, [this]() { recorder.startReplay(); }));
	}
	~PianoApp() { delete status; delete gameMode; for (auto* b : buttons) delete b; delete g_notifier; }

	void run() {
		sf::Clock deltaClock;
		while (window.isOpen()) {
			float dt = deltaClock.restart().asSeconds();
			if (g_notifier) g_notifier->update(dt);

			sf::Event event;
			while (window.pollEvent(event)) {
				if (event.type == sf::Event::Closed) window.close();
				if (event.type == sf::Event::Resized) { view = getLetterboxView(view, event.size.width, event.size.height); window.setView(view); }

				if (event.type == sf::Event::KeyPressed) {
					if (event.key.code == sf::Keyboard::Escape) window.close();
					if (event.key.code == sf::Keyboard::Unknown) continue;
					gameMode->hidePlaylist(); recordMenu.isVisible = false;

					if (event.key.code >= 0 && event.key.code < sf::Keyboard::KeyCount) { if (keyStates[event.key.code]) continue; keyStates[event.key.code] = true; }

					if (event.key.code == sf::Keyboard::Down || event.key.code == sf::Keyboard::LBracket || event.key.code == sf::Keyboard::PageDown) board->shiftOctave(-1);
					if (event.key.code == sf::Keyboard::Up || event.key.code == sf::Keyboard::RBracket || event.key.code == sf::Keyboard::PageUp) board->shiftOctave(1);

					if (event.key.code == sf::Keyboard::F8) { chordPlayer.baseOctave = std::max(3, chordPlayer.baseOctave - 1); if (g_notifier) g_notifier->add("CHORD OCTAVE: " + std::to_string(chordPlayer.baseOctave)); }
					if (event.key.code == sf::Keyboard::F9) { chordPlayer.baseOctave = std::min(6, chordPlayer.baseOctave + 1); if (g_notifier) g_notifier->add("CHORD OCTAVE: " + std::to_string(chordPlayer.baseOctave)); }
					if (event.key.code == sf::Keyboard::Left) { chordMenu.currentAutoKey = (chordMenu.currentAutoKey + 11) % 12; chordMenu.applyAutoMap(chordPlayer); if (g_notifier) g_notifier->add("AUTO KEY: " + chordPlayer.noteNames[chordMenu.currentAutoKey]); }
					if (event.key.code == sf::Keyboard::Right) { chordMenu.currentAutoKey = (chordMenu.currentAutoKey + 1) % 12; chordMenu.applyAutoMap(chordPlayer); if (g_notifier) g_notifier->add("AUTO KEY: " + chordPlayer.noteNames[chordMenu.currentAutoKey]); }

					bool isShiftPressed = sf::Keyboard::isKeyPressed(sf::Keyboard::LShift) || sf::Keyboard::isKeyPressed(sf::Keyboard::RShift);
					int fKeyRoot = -1;
					if (event.key.code == sf::Keyboard::F1) fKeyRoot = 0; else if (event.key.code == sf::Keyboard::F2) fKeyRoot = 1; else if (event.key.code == sf::Keyboard::F3) fKeyRoot = 2;
					else if (event.key.code == sf::Keyboard::F4) fKeyRoot = 3; else if (event.key.code == sf::Keyboard::F5) fKeyRoot = 4; else if (event.key.code == sf::Keyboard::F6) fKeyRoot = 5;
					else if (event.key.code == sf::Keyboard::F7) fKeyRoot = 6;
					if (fKeyRoot != -1) chordPlayer.playSlot(isShiftPressed ? (fKeyRoot + 7) : fKeyRoot, currentVol);

					board->handleInput(event.key.code, true, isSustain); gameMode->processInput(event.key.code); recorder.recordInput(event.key.code, true);
				}

				if (event.type == sf::Event::KeyReleased) {
					if (event.key.code == sf::Keyboard::Unknown) continue;
					if (event.key.code >= 0 && event.key.code < sf::Keyboard::KeyCount) keyStates[event.key.code] = false;
					board->handleInput(event.key.code, false, isSustain); recorder.recordInput(event.key.code, false);
				}

				if (event.type == sf::Event::MouseButtonPressed) {
					if (event.mouseButton.button == sf::Mouse::Left) {
						sf::Vector2f mPos = window.mapPixelToCoords(sf::Mouse::getPosition(window), view);
						bool isBtnClicked = false; for (auto* btn : buttons) { if (btn->checkClick(mPos)) { isBtnClicked = true; break; } }
						if (!isBtnClicked) {
							bool clickHandled = false;
							if (gameMode->isPlaylistVisible() && gameMode->playlistMenu.panel.getGlobalBounds().contains(mPos)) { gameMode->handleListClick(mPos, board.get()); clickHandled = true; }
							if (!clickHandled && recordMenu.isVisible && recordMenu.panel.getGlobalBounds().contains(mPos)) { recordMenu.checkClick(mPos, recorder); clickHandled = true; }
							if (!clickHandled && chordMenu.isVisible && chordMenu.panel.getGlobalBounds().contains(mPos)) { chordMenu.handleMouseClick(mPos, chordPlayer); clickHandled = true; }
							if (!clickHandled && showVolConfig) {
								sf::Vector2f p = btnVolMain->getPosition(); sf::Vector2f s = btnVolMain->getSize(); sf::FloatRect dropBounds(p.x, p.y + s.y, 160.f, 40.f);
								if (dropBounds.contains(mPos)) { currentVol = std::max(0.f, std::min(100.f, (mPos.x - (p.x + 10.f)) / 140.f * 100.f)); sf::Listener::setGlobalVolume(currentVol); if (g_notifier) g_notifier->add("VOLUME: " + std::to_string((int)currentVol) + "%"); clickHandled = true; }
							}
							if (!clickHandled && showMetroConfig) {
								sf::Vector2f p = btnMetroMain->getPosition(); sf::Vector2f s = btnMetroMain->getSize(); sf::FloatRect dropBounds(p.x, p.y + s.y, 160.f, 70.f);
								if (dropBounds.contains(mPos)) { if (mPos.y < dropBounds.top + 40.f) metronome.changeBPM((int)(30.f + (mPos.x - (p.x + 10.f)) / 140.f * 270.f) - metronome.getBPM()); else metronome.toggle(); clickHandled = true; }
							}
							if (!clickHandled) {
								showVolConfig = false; showMetroConfig = false; gameMode->hidePlaylist(); recordMenu.isVisible = false;
								board->handleMousePress(mPos, isSustain);
							}
						}
					}
				}

				if (event.type == sf::Event::MouseButtonReleased) {
					if (event.mouseButton.button == sf::Mouse::Left) {
						board->handleMouseRelease(isSustain);
					}
				}

				if (event.type == sf::Event::MouseWheelScrolled) {
					gameMode->handleScroll(event.mouseWheelScroll.delta); recordMenu.processScroll(event.mouseWheelScroll.delta, (int)recorder.savedRecords.size());
				}
			}

			if (recorder.isReplaying && recorder.selectedRecordIdx >= 0 && recorder.selectedRecordIdx < recorder.savedRecords.size()) {
				auto& track = recorder.savedRecords[recorder.selectedRecordIdx].events;
				while (recorder.replayIndex < track.size() && recorder.replayClock.getElapsedTime() >= track[recorder.replayIndex].time) {
					NoteEvent note = track[recorder.replayIndex]; board->handleInput(note.key, note.pressed, isSustain); recorder.replayIndex++;
				}
				if (recorder.replayIndex >= track.size()) { recorder.isReplaying = false; board->stopAllSounds(); if (g_notifier) g_notifier->add("REPLAY FINISHED!"); }
			}

			if (recorder.isRecording) btnTrackSelect->setText("RECORDING.."); else if (recorder.savedRecords.empty()) btnTrackSelect->setText("RECORDS");
			else btnTrackSelect->setText("TRK " + std::to_string(recorder.selectedRecordIdx + 1) + "/" + std::to_string(recorder.savedRecords.size()));

			sf::Vector2f mouseHoverPos = window.mapPixelToCoords(sf::Mouse::getPosition(window), view);
			for (auto* btn : buttons) btn->update(mouseHoverPos);

			metronome.update(); gameMode->updateEngine(*board); board->updateVisuals(gameMode->getCurrentTargetKey());
			status->update(board->targetOffset, board->getActiveNoteNames(), currentVol, isSustain, recorder.isRecording, metronome.getIsRunning(), metronome.getBPM(), gameMode->score, chordPlayer.lastPlayedStr, chordPlayer.baseOctave);

			window.clear(sf::Color::Black); window.setView(view);
			sf::RectangleShape bgRect(sf::Vector2f(Config::WIN_W, Config::WIN_H)); bgRect.setFillColor(Config::BG_COLOR); window.draw(bgRect);
			if (hasBgImage) window.draw(bgSprite);

			gameMode->draw(window, font); board->draw(window);
			drawProPanel(window, topBar); window.draw(topTitleShadow); window.draw(topTitle);
			for (auto* btn : buttons) btn->draw(window); status->draw(window);

			if (showVolConfig) {
				sf::Vector2f p = btnVolMain->getPosition(); sf::Vector2f s = btnVolMain->getSize();
				sf::RectangleShape bg({ 160.f, 40.f }); bg.setPosition(p.x, p.y + s.y); bg.setFillColor(Config::UI_PANEL); bg.setOutlineThickness(1.f); bg.setOutlineColor(Config::UI_ACCENT); drawProPanel(window, bg);
				sf::Text t("VOL: " + std::to_string((int)currentVol) + "%", font, 12); t.setPosition(p.x + 10, p.y + s.y + 5); t.setFillColor(Config::TEXT_COLOR); window.draw(t);
				sf::RectangleShape bar({ 140.f, 5.f }); bar.setPosition(p.x + 10, p.y + s.y + 25); bar.setFillColor(sf::Color(80, 80, 80)); window.draw(bar);
				sf::RectangleShape fill({ currentVol / 100.f * 140.f, 5.f }); fill.setPosition(p.x + 10, p.y + s.y + 25); fill.setFillColor(Config::UI_ACCENT); window.draw(fill);
			}

			if (showMetroConfig) {
				sf::Vector2f p = btnMetroMain->getPosition(); sf::Vector2f s = btnMetroMain->getSize();
				sf::RectangleShape bg({ 160.f, 70.f }); bg.setPosition(p.x, p.y + s.y); bg.setFillColor(Config::UI_PANEL); bg.setOutlineThickness(1.f); bg.setOutlineColor(Config::UI_ACCENT); drawProPanel(window, bg);
				sf::Text t("BPM: " + std::to_string(metronome.getBPM()), font, 12); t.setPosition(p.x + 10, p.y + s.y + 5); t.setFillColor(Config::TEXT_COLOR); window.draw(t);
				sf::RectangleShape bar({ 140.f, 5.f }); bar.setPosition(p.x + 10, p.y + s.y + 25); bar.setFillColor(sf::Color(80, 80, 80)); window.draw(bar);
				sf::RectangleShape fill({ std::max(0.f, std::min(140.f, ((metronome.getBPM() - 30.f) / 270.f) * 140.f)), 5.f }); fill.setPosition(p.x + 10, p.y + s.y + 25); fill.setFillColor(Config::UI_ACCENT); window.draw(fill);
				sf::RectangleShape toggleBtn({ 140.f, 20.f }); toggleBtn.setPosition(p.x + 10, p.y + s.y + 40); toggleBtn.setFillColor(metronome.getIsRunning() ? Config::UI_ACCENT : sf::Color(60, 60, 60)); window.draw(toggleBtn);
				sf::Text tt(metronome.getIsRunning() ? "ON" : "OFF", font, 12); tt.setPosition(p.x + 65, p.y + s.y + 42); tt.setFillColor(Config::TEXT_COLOR); window.draw(tt);
			}

			chordMenu.draw(window, font, chordPlayer); recordMenu.draw(window, recorder, font);
			if (g_notifier) g_notifier->draw(window);
			window.display();
		}
	}
};

int main() { 
	PianoApp app; 
	app.run(); 
	return 0;
} 
