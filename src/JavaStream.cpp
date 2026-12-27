#include <stdexcept>
#include <cstdio>

#include "JavaStream.h"
#include "EmbeddedAssets.h"
#include <cstring>
#include <string>
#include <vector>
#include <sys/stat.h>
#include "Text.h"
#include "CAppContainer.h"
#include "App.h"
#include "ZipFile.h"
#ifdef ANDROID
#include <algorithm>
#include <cstdio>
#endif

namespace {
    template<typename T>
    T readData(const uint8_t* data, uint32_t& cursor)
    {
        T value;
        std::memcpy(&value, data, sizeof(T));
        cursor += sizeof(T);
        return value;
    }

    template<typename T>
    void writeData(T data, uint8_t* stream, uint32_t& cursor)
    {
        std::memcpy(stream, &data, sizeof(T));
        cursor += sizeof(T);
    }
}

// ------------------
// InputStream Class
// ------------------

InputStream::InputStream() {
	//printf("InputStream::init\n");
	this->data = nullptr;
	this->field_0x4 = 0;
	this->cursor = 0;
	this->field_0x0 = 0;
	this->file = nullptr;
	this->field_0x28 = 0;
}

InputStream::~InputStream() {
	this->dispose();
}

// (it was called as IS.~InputStream(), and the object destroyed again at the end of its scope: the destructor's
// stores of nullptr are dead to the optimiser, so the second freed the same buffers again)
void InputStream::dispose() {
	if (this->file) {
		std::fclose(this->file);
		this->file = nullptr;
	}

	if (this->data) {
		std::free(this->data);
		this->data = nullptr;
	}
}

void InputStream::offsetCursor(int offset)
{
    this->cursor += offset;
}

const uint8_t* InputStream::getData() {
    return this->data;
}

uint32_t InputStream::getCursor() const {
    return this->cursor;
}

int InputStream::getFileSize() {
    return this->fileSize;
}

std::string gameFolderPath();	// Main.cpp: the IPA's folder
std::string userFolderPath();

// the folders the translation's own files are looked for in: the IPA's, then the user's (the working directory is
// neither on android)
const std::vector<std::string>& InputStream::overlayRoots() {
	static const std::vector<std::string> roots = [] {
		std::vector<std::string> found;
		for (const std::string& root : { gameFolderPath(), userFolderPath() }) {
			if (!root.empty() && (found.empty() || found[0] != root)) {
				found.push_back(root);
			}
		}
		return found;
	}();
	return roots;
}

// those of them with an assets folder, asked once: every resource of the game goes through loadFile
static const std::vector<std::string>& overlayAssetFolders() {
	static const std::vector<std::string> folders = [] {
		std::vector<std::string> found;
		for (const std::string& root : InputStream::overlayRoots()) {
			struct stat info;
			if (stat((root + "/assets").c_str(), &info) == 0 && (info.st_mode & S_IFDIR) != 0) {
				found.push_back(root + "/assets/");
			}
		}
		return found;
	}();
	return folders;
}

bool InputStream::loadResource(const char* fileName)
{
	return loadFile(fileName, LT_RESOURCE);
}

bool InputStream::loadFile(const char* fileName, int loadType) {
	char namePath[2048];
	this->cursor = 0;
	if (fileName == nullptr) {
		return false;
	}

	if (loadType == LT_RESOURCE) {
		// [LOC] The Russian translation: a file given by its path (the comic's pages, ComicBook.cpp), then
		// assets/<name> in an overlay folder (a change without a rebuild), then the assets compiled in
		// (EmbeddedAssets.cpp: the font and the strings). Without it the IPA's own files only.
		if (Localization::useRussian()) {
			FILE* overlay = nullptr;
			if (fileName[0] == '/' || fileName[0] == '.') {
				overlay = std::fopen(fileName, "rb");
			}
			else {
				for (const std::string& folder : overlayAssetFolders()) {
					overlay = std::fopen((folder + fileName).c_str(), "rb");
					if (overlay != nullptr) {
						break;
					}
				}
			}
			if (overlay != nullptr) {
				std::fseek(overlay, 0, SEEK_END);
				const long size = std::ftell(overlay);
				std::fseek(overlay, 0, SEEK_SET);
				this->data = size > 0 ? (uint8_t*)std::malloc((size_t)size) : nullptr;
				const bool whole = this->data != nullptr && std::fread(this->data, 1, (size_t)size, overlay) == (size_t)size;
				std::fclose(overlay);
				if (whole) {
					this->fileSize = (int)size;
					return true;
				}
				std::free(this->data);
				this->data = nullptr;
			}

			const EmbeddedAsset* embedded = FindEmbeddedAsset(fileName);
			if (embedded != nullptr) {
				this->data = (uint8_t*)std::malloc(embedded->size);
				if (this->data != nullptr) {
					this->fileSize = (int)embedded->size;
					std::memcpy(this->data, embedded->data, embedded->size);
					return true;
				}
			}
		}

		strncpy(namePath, "Payload/Doom2rpg.app/Packages/", sizeof(namePath));
		strncat(namePath, fileName, sizeof(namePath) - strlen(namePath) - 1);
		//printf("namePath %s\n", namePath);

		this->data = CAppContainer::getInstance()->zipFile->readZipFileEntry(namePath, &this->fileSize);
		if (this->data) {
			return true;
		}
	}
	else if (loadType == LT_SOUND_RESOURCE) { // [GEC]
		strncpy(namePath, "Payload/Doom2rpg.app/Packages/sounds2/", sizeof(namePath));
		strncat(namePath, fileName, sizeof(namePath) - strlen(namePath) - 1);
		//printf("namePath %s\n", namePath);

		this->data = CAppContainer::getInstance()->zipFile->readZipFileEntry(namePath, &this->fileSize);
		if (this->data) {
			return true;
		}
	}
	else if (loadType == LT_FILE) {
		std::strcpy(namePath, dir);
		std::strcat(namePath, "/");
		std::strcat(namePath, fileName);

		this->file = std::fopen(namePath, "rb");

		if (this->file != nullptr) {
			std::fseek(this->file, 0, SEEK_END);
			this->fileSize = ftell(this->file);
			std::fseek(this->file, 0, SEEK_SET);
			this->data = (uint8_t*)std::malloc(this->fileSize);
			std::fread(this->data, sizeof(uint8_t), this->fileSize, this->file);

			if (std::ferror(this->file)) {
				CAppContainer::getInstance()->app->Error( "Error Reading File!\n");
				return false;
			}

			std::fclose(this->file);
			this->file = nullptr;
			return true;
		}
		else {
			//CAppContainer::getInstance()->app->Error("Error Openeing File: %s\n", namePath);
		}
	}
	else {
		CAppContainer::getInstance()->app->Error("File does not exist\n");
	}

	return false;
}

void InputStream::close() {
	if (this->file) {
		std::fclose(this->file);
		this->file = nullptr;
	}
}

uint8_t* InputStream::getTop() {
    return &this->data[this->cursor];
};

// (bounded: a file shorter than its reader expects - an older or cut short config or save - was read on past
// its end, into whatever the heap had there; past it, reads give zeroes)
const uint8_t* InputStream::readBytes(int n) {
    static const uint8_t zeroes[8] = {0};
    if (this->data && n >= 0 && (int64_t)this->cursor + n <= (int64_t)this->fileSize) {
        return &this->data[this->cursor];
    }
    return zeroes;
}

int InputStream::readInt()
{
    return readData<int32_t>(this->readBytes(sizeof(int32_t)), this->cursor);
}

int InputStream::readShort()
{
    return readData<int16_t>(this->readBytes(sizeof(int16_t)), this->cursor);
}

bool InputStream::readBoolean()
{
    return readData<uint8_t>(this->readBytes(sizeof(uint8_t)), this->cursor) != 0;
}

uint8_t InputStream::readByte()
{
    return readData<uint8_t>(this->readBytes(sizeof(uint8_t)), this->cursor);
}

uint8_t InputStream::readUnsignedByte()
{
    return readData<uint8_t>(this->readBytes(sizeof(uint8_t)), this->cursor);
}

int InputStream::readSignedByte()
{
    return (int)readData<int8_t>(this->readBytes(sizeof(int8_t)), this->cursor);
}

void InputStream::read(uint8_t* dest, int off, int size) {
	for (int i = 0; i < size; i++) {
		if (this->cursor >= this->fileSize) {
			break;
		}
		dest[off + i] = this->data[this->cursor];
		this->cursor++;
	}
}


// -------------------
// OutputStream Class
// -------------------

OutputStream::OutputStream() {
	//printf("OutputStream::init\n");
	this->buffer = nullptr;
	this->writeBuff = nullptr;
	this->file = nullptr;
	this->App = CAppContainer::getInstance()->app;;
	this->field_0x24_ = -1;
	this->written = 0;
	this->flushCount = 0;
	this->isOpen = false;
	this->noWrite = false;
}

OutputStream::~OutputStream() {
	this->dispose();
}

// (it was called as IS.~OutputStream(), and the object destroyed again at the end of its scope: the destructor's
// stores of nullptr are dead to the optimiser, so the second freed the same buffers again)
void OutputStream::dispose() {
	this->close();

	if (this->writeBuff) {
		std::free(this->writeBuff);
		this->writeBuff = nullptr;
	}

	if (this->buffer != nullptr) {
		std::free(this->buffer);
		this->buffer = nullptr;
	}
}

#include <sys/stat.h>

int OutputStream::openFile(const char* fileName, int openMode) {
	char namePath[2060];

	if (fileName == nullptr) {
		return 0;
	}

	struct stat sb;
	if (stat(dir, &sb)) {
		char command[64];
		std::strcpy(command, "mkdir ");
		std::strcat(command, "\"");
		std::strcat(command, dir);
		std::strcat(command, "\"");
		//printf("command %s\n", command);
		std::system(command);
	}

	std::strcpy(namePath, dir);
	std::strcat(namePath, "/");
	std::strcat(namePath, fileName);

	//printf("output file: %s\n", namePath);
	this->buffer = (uint8_t*)std::malloc(512);
	std::memset(this->buffer, 0, 512);

	if (this->file != nullptr) {
		this->isOpen = true;
		return 0;
	}

	this->isOpen = false;
	if (this->noWrite != false) {
		return 1;
	}

	// Written beside the old file, which it replaces when it is whole (close): a game that was closed in the middle of saving
	// left a save cut short, and the old one was gone
	this->savedPath.clear();
	if (openMode == 1 || openMode == 3) {
		this->savedPath = namePath;
		std::strcat(namePath, ".tmp");
	}

	switch (openMode)
	{
	case 1:
		this->file = std::fopen(namePath, "wb");
		break;
	case 2:
		this->file = std::fopen(namePath, "rb");
		break;
	case 3:
		this->file = std::fopen(namePath, "w+b");
		break;
	default:
		return 0;
	}

	if (this->file != nullptr) {
		std::fseek(this->file, 0, SEEK_END);
		this->fileSize = std::ftell(this->file);
		std::fseek(this->file, 0, SEEK_SET);
		this->writeBuff = (uint8_t*)std::malloc(this->fileSize);
		return 1;
	}

	return 0;
}

uint8_t* OutputStream::getTop()
{
    return &this->buffer[this->written];
}

bool OutputStream::canWrite(int typeSizeof)
{
    if ((256U - this->written) < typeSizeof) {
        if (this->flush() == 0) {
            return false;
        }
    }
    return true;
}

void OutputStream::discard()
{
	this->discarded = true;
	this->close();
}

void OutputStream::close()
{
	const bool flushed = this->flush() != 0 && !this->discarded;
	this->discarded = false;
	this->written = 0; // (what could not be written is not for the next file)
	if (this->file != nullptr) {
		const bool whole = std::ferror(this->file) == 0 && flushed;
		const bool closed = std::fclose(this->file) == 0;
		this->file = nullptr;
		if (!this->savedPath.empty()) {
			const std::string temporary = this->savedPath + ".tmp";
			if (whole && closed) {
#ifdef _WIN32
				std::remove(this->savedPath.c_str()); // (there rename does not replace)
#endif
				std::rename(temporary.c_str(), this->savedPath.c_str());
			}
			else { // (no space: the old one stays)
				std::remove(temporary.c_str());
			}
			this->savedPath.clear();
		}
	}

	if (this->buffer != nullptr) {
		std::free(this->buffer);
		this->buffer = nullptr;
	}
}

int OutputStream::flush()
{
	if (this->written == 0) {
		return 1;
	}

	this->flushCount += this->written;

	if (!this->noWrite && this->file != nullptr) {
		if (std::fwrite(this->buffer, sizeof(uint8_t), this->written, this->file) <= 0) {
			return 0;
		}
	}

	this->written = 0;
	return 1;
}

void OutputStream::writeInt(int i)
{
    if(!this->canWrite(sizeof(i))) {
        return;
    }
    
    writeData(i, this->getTop(), this->written);
}

void OutputStream::writeShort(int16_t i)
{
    if(!this->canWrite(sizeof(i))) {
        return;
    }

    writeData(i, this->getTop(), this->written);
}

void OutputStream::writeByte(uint8_t i)
{
    if(!this->canWrite(sizeof(i))) {
        return;
    }

    writeData(i, this->getTop(), this->written);
}

void OutputStream::writeBoolean(bool b)
{
    if(!this->canWrite(sizeof(uint8_t))) {
        return;
    }
    writeData((uint8_t)b, this->getTop(), this->written);
}

void OutputStream::write(uint8_t* buff, int off, int size)
{
	if ((uint32_t)(this->written + size) >= 256) {
		int count = 256 - this->written;
		std::memcpy(&this->buffer[this->written], &buff[off], count);
		this->written += count;
		size -= count;
		off += count;
		if (this->flush() == 0) {
			return;
		}
	}

	// (at the start of the emptied buffer: it was copied to where the first part had been)
	std::memcpy(&this->buffer[this->written], &buff[off], size);
	this->written += size;
}
