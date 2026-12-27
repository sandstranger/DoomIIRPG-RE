#include <stdexcept>

#include "LerpSprite.h"
#include "CAppContainer.h"
#include "App.h"
#include "Game.h"
#include "Render.h"
#include "JavaStream.h"
#include "Enums.h"

LerpSprite::LerpSprite() {
}

LerpSprite::~LerpSprite() {
}

void LerpSprite::saveState(OutputStream* OS) {
    Applet* app = CAppContainer::getInstance()->app;
    if (this->hSprite == 0) {
        return;
    }
    OS->writeInt(this->travelTime);
    OS->writeInt(app->gameTime - this->startTime);
    OS->writeShort((int16_t)this->hSprite);
    OS->writeShort((int16_t)app->render->mapSprites[app->render->S_X + this->hSprite - 1]);
    OS->writeShort((int16_t)app->render->mapSprites[app->render->S_Y + this->hSprite - 1]);
    OS->writeShort((int16_t)app->render->mapSprites[app->render->S_Z + this->hSprite - 1]);
    OS->writeShort((int16_t)this->srcX);
    OS->writeShort((int16_t)this->srcY);
    OS->writeShort((int16_t)this->srcZ);
    OS->writeShort((int16_t)this->dstX);
    OS->writeShort((int16_t)this->dstY);
    OS->writeShort((int16_t)this->dstZ);
    OS->writeShort((int16_t)this->height);
    OS->writeByte((uint8_t)this->srcScale);
    OS->writeByte((uint8_t)this->dstScale);
    OS->writeShort((int16_t)this->flags);
    if (this->thread != nullptr) {
        OS->writeByte((uint8_t)this->thread->getIndex());
    }
    else {
        OS->writeByte((uint8_t)-1);
    }
}

void LerpSprite::calcDist() {
	Applet* app = CAppContainer::getInstance()->app;
	this->dist = (int)(app->game->FixedSqrt((this->dstX - this->srcX) * (this->dstX - this->srcX) + (this->dstY - this->srcY) * (this->dstY - this->srcY) << 8) >> 8);
}

void LerpSprite::loadState(InputStream* IS) {
    Applet* app = CAppContainer::getInstance()->app;
    this->travelTime = IS->readInt();
    this->startTime = app->gameTime - IS->readInt();
    this->hSprite = IS->readShort();
    int n = this->hSprite - 1;
    const short x = IS->readShort();
    const short y = IS->readShort();
    const short z = IS->readShort();
    if (n >= 0 && n < app->render->numSprites) {
        app->render->mapSprites[app->render->S_X + n] = x;
        app->render->mapSprites[app->render->S_Y + n] = y;
        app->render->mapSprites[app->render->S_Z + n] = z;
        app->render->relinkSprite(n);
    }
    else { // (a damaged file)
        this->hSprite = 0;
    }
    this->srcX = IS->readShort();
    this->srcY = IS->readShort();
    this->srcZ = IS->readShort();
    this->dstX = IS->readShort();
    this->dstY = IS->readShort();
    this->dstZ = IS->readShort();
    this->height = IS->readShort();
    this->srcScale = (int)IS->readByte();
    this->dstScale = (int)IS->readByte();
    this->flags = IS->readShort();
    int index = IS->readSignedByte();
    if (index < 0 || index >= Game::SCRIPTS_THREADS_SIZE || this->hSprite == 0) {
        this->thread = nullptr;
    }
    else {
        this->thread = &app->game->scriptThreads[index];
    }
    if (this->flags & Enums::LS_FLAG_ANIMATING_EFFECT) {
        ++app->game->animatingEffects;
    }
    this->calcDist();
}