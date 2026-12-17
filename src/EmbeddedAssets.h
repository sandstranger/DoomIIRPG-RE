#pragma once

struct EmbeddedAsset {
    const char* name;
    const unsigned char* data;
    unsigned int size;
};

// Returns embedded asset by base file name (e.g. "Font.bmp") or nullptr.
const EmbeddedAsset* FindEmbeddedAsset(const char* fileName);