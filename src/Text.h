#ifndef __TEXT_H__
#define __TEXT_H__

#include <string>
using namespace std;

class Text;
class InputStream;

// -------------------
// Localization Class
// -------------------

class Localization
{
private:

public:
	static constexpr int MAXBUFFERS = 16;	// (7: up to 16 help messages wait with a text of their own, and without a free one the game crashed)
	static constexpr int MAXTEXT = 15;
	static constexpr int MAX_STRING_ARGS = 50;
	static constexpr uint8_t HYPHEN = '-';

    bool enableSDLTTF;
    bool enableMachineTextTranslation;
    Text* scratchBuffers[Localization::MAXBUFFERS];
	int bufferFlags;
	Text* dynamicArgs;
	int16_t argIndex[Localization::MAX_STRING_ARGS];
	int numTextArgs;
	bool selectLanguage;
	int defaultLanguage;
	int textSizes[Localization::MAXTEXT];
	int textCount[Localization::MAXTEXT];
	char** text;
	uint16_t** textMap;
	int* textIndex;
	int textLastType;
	int textCurChunk;
	int textCurOffset;
	InputStream* textChunkStream;

	// [LOC] The Russian translation (EmbeddedAssets.cpp: font and strings, in an encoding of its own: 0xBC to 0xFF are
	// the letters). Its bytes become Unicode as they enter a Text, so the picture font, SDL_ttf and the case functions
	// all see letters. Off: the IPA's English text, as it was.
	static bool useRussian();
	static const char* pick(const char* english, const char* russian) { return useRussian() ? russian : english; }
	static char32_t toChar32(char c);

	// Constructor
	Localization();
	// Destructor
	~Localization();

	bool startup();
	static bool isSpace(char32_t c);
	static bool isDigit(char32_t c);
	static char32_t toLower(char32_t c);
	static char32_t toUpper(char32_t c);
	Text* getSmallBuffer();
	Text* getFatalErrorBuffer();
	Text* getLargeBuffer();
	void freeAllBuffers();
	void allocateText(int index);
	void unloadText(int index);
	void setLanguage(int language);
	void beginTextLoading();
	void finishTextLoading();
	void loadTextFromIndex(int i, int textLastType);
	void loadText(int index);
	void resetTextArgs();
	void addTextArg(char c);
	void addTextArg(int i);
	void addTextArg(Text* text, int i, int i2);
	void addTextArg(Text* text);
	void addTextIDArg(int16_t i);
	void addTextArg(int16_t i, int16_t i2);
	static constexpr int STRINGID(int16_t i, int16_t i2) {
		return i << 10 | i2;
	};
	void composeText(int i, Text* text);
	void composeText(int16_t n, int16_t n2, Text* text);
	void composeTextField(int i, Text* text);
	bool isEmptyString(int16_t i, int16_t i2);
	bool isEmptyString(int i);
	void getCharIndices(char32_t c, int* i, int* i2);
};

// -----------
// Text Class
// -----------

class Text
{
private:
    bool containsValidChars();
    void char_to_char32(const char* utf8_str);
public:
    bool isTranslated;
    char32_t *chars;
    int capacity;	// of chars, with its last 0
    void reserve(int length);	// makes room for so many characters: the buffers grow, nothing is written past them
	int _length;
	int stringWidth;

	// Constructor
	Text(int countChars);
	// Destructor
	~Text();

	bool startup();
	int length();
    void translateText();
	void setLength(int i);
	Text* deleteAt(int i, int i2);
    char32_t charAt(int i);
	void setCharAt(char c, int i);
	Text* append(char c);
	Text* append(uint8_t c);
	Text* append(const char* c);
	Text* append(int i);
	Text* append(Text* t);
	Text* append(Text* t, int i);
	Text* append(Text* t, int i, int i2);
	Text* insert(char c, int i);
	Text* insert(uint8_t c, int i);
	Text* insert(int i, int i2);
	Text* insert(char* c, int i);
	Text* insert(char* c, int i, int i2, int i3);
	int findFirstOf(char c);
	int findFirstOf(char c, int i);
	int findLastOf(char c);
	int findLastOf(char c, int n);
	int findAnyFirstOf(char* c, int i);
	void substring(Text* t, int i);
	void substring(Text* t, int i, int i2);
	void dehyphenate();
	void dehyphenate(int i, int i2);
	void trim();
	void trim(bool b, bool b2);
	int wrapText(int i);
	int wrapText(int i, char c);
	int wrapText(int i, int i2, char c);
	int wrapText(int i, int i2, int i3, char c);
	int insertLineBreak(int i, int i2, char c);
	int getStringWidth();
	int getStringWidth(bool b);
	int getStringWidth(int i, int i2, bool b);
	int getNumLines();
	bool compareTo(Text* t);
	bool compareTo(char* str);
	void toLower();
	void toUpper();
	void dispose();
};

#endif