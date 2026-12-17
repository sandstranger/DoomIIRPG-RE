#ifndef __KEYNAMES_H__
#define __KEYNAMES_H__

#include <SDL.h>

// Russian names for keys shown on the bindings screens.
// Cyrillic bytes 0xBC-0xFF are mapped to glyph cells by Text.cpp.
inline const char* LocalizedScancodeName(SDL_Scancode sc) {
    switch (sc) {
    case SDL_SCANCODE_RETURN:
    case SDL_SCANCODE_KP_ENTER:     return "\xBE\xDE\xEA\xE0";                     // Ввод
    case SDL_SCANCODE_ESCAPE:       return "\xBE\xF7\xF1\xEA\xE0";                 // Выход
    case SDL_SCANCODE_SPACE:        return "\xCB\xEC\xEA\xDD\xE1\xE7";             // Пробел
    case SDL_SCANCODE_BACKSPACE:    return "\xCF\xE0\xDC\xE7\xE1\xE9\xE4\xE1";     // Удаление
    case SDL_SCANCODE_DELETE:       return "\xCF\xE0\xDC\xE7\xE1\xE9\xE4\xE1";     // Удаление
    case SDL_SCANCODE_INSERT:       return "\xBE\xED\xEE\xDC\xDE\xE6\xDC";         // Вставка
    case SDL_SCANCODE_HOME:         return "\xC0\xEA\xE8\xEA\xE5";                 // Домой
    case SDL_SCANCODE_END:          return "\xC6\xEA\xE9\xE1\xF2";                 // Конец
    case SDL_SCANCODE_PAGEUP:       return "\xCD\xEE\xEC. \xDE\xDE\xE1\xEC\xF1";   // Стр. вверх
    case SDL_SCANCODE_PAGEDOWN:     return "\xCD\xEE\xEC. \xDE\xE9\xE4\xE3";       // Стр. вниз
    case SDL_SCANCODE_UP:           return "\xBE\xDE\xE1\xEC\xF1";                 // Вверх
    case SDL_SCANCODE_DOWN:         return "\xBE\xE9\xE4\xE3";                     // Вниз
    case SDL_SCANCODE_LEFT:         return "\xBE\xE7\xE1\xDE\xEA";                 // Влево
    case SDL_SCANCODE_RIGHT:        return "\xBE\xEB\xEC\xDC\xDE\xEA";             // Вправо
    case SDL_SCANCODE_PAUSE:        return "\xCB\xDC\xEF\xE3\xDC";                 // Пауза
    case SDL_SCANCODE_MENU:
    case SDL_SCANCODE_APPLICATION:  return "\xC8\xE1\xE9\xFA";                     // Меню
    case SDL_SCANCODE_PRINTSCREEN:  return "\xCB\xE1\xF3\xDC\xEE\xF8 \xF9\xE6\xEC\xDC\xE9\xDC"; // Печать экрана
    default:                        return SDL_GetScancodeName(sc);
    }
}

// Russian names for controller inputs shown on the bindings screens.
inline const char* LocalizedGamepadName(int index) {
    switch (index) {
    case 0:  return "\xBF\xE1\xE5\xE8\xEB\xDC\xE0 A";               // Геймпад A
    case 1:  return "\xBF\xE1\xE5\xE8\xEB\xDC\xE0 B";               // Геймпад B
    case 2:  return "\xBF\xE1\xE5\xE8\xEB\xDC\xE0 X";               // Геймпад X
    case 3:  return "\xBF\xE1\xE5\xE8\xEB\xDC\xE0 Y";               // Геймпад Y
    case 4:  return "\xC9\xDC\xE3\xDC\xE0";                          // Назад
    case 5:  return "\xBF\xE1\xE5\xE8\xEB\xDC\xE0";                  // Геймпад (Guide)
    case 6:  return "\xCD\xEE\xDC\xEC\xEE";                          // Старт
    case 7:  return "\xC7\xE1\xDE\xF7\xE5 \xED\xEE\xE4\xE6";         // Левый стик
    case 8:  return "\xCB\xEC\xDC\xDE\xF7\xE5 \xED\xEE\xE4\xE6";     // Правый стик
    case 9:  return "\xC7\xE1\xDE\xF7\xE5 \xDD\xDC\xE8\xEB\xE1\xEC"; // Левый бампер
    case 10: return "\xCB\xEC\xDC\xDE\xF7\xE5 \xDD\xDC\xE8\xEB\xE1\xEC"; // Правый бампер
    case 11: return "D-Pad \xDE\xDE\xE1\xEC\xF1";                    // D-Pad вверх
    case 12: return "D-Pad \xDE\xE9\xE4\xE3";                        // D-Pad вниз
    case 13: return "D-Pad \xDE\xE7\xE1\xDE\xEA";                    // D-Pad влево
    case 14: return "D-Pad \xDE\xEB\xEC\xDC\xDE\xEA";                // D-Pad вправо
    case 15: return "\xCA\xED\xF8 X \xED\xE7\xE1\xDE\xDC";           // Ось X слева
    case 16: return "\xCA\xED\xF8 Y \xED\xE7\xE1\xDE\xDC";           // Ось Y слева
    case 17: return "\xCA\xED\xF8 X \xED\xEB\xEC\xDC\xDE\xDC";       // Ось X справа
    case 18: return "\xCA\xED\xF8 Y \xED\xEB\xEC\xDC\xDE\xDC";       // Ось Y справа
    case 19: return "\xC7\xE1\xDE\xF7\xE5 \xEE\xEC\xE4\xDF\xDF\xE1\xEC"; // Левый триггер
    case 20: return "\xCB\xEC\xDC\xDE\xF7\xE5 \xEE\xEC\xE4\xDF\xDF\xE1\xEC"; // Правый триггер
    case 21: return "\xC7. \xED\xEE\xE4\xE6 \xDE\xDE\xE1\xEC\xF1";   // Л. стик вверх
    case 22: return "\xC7. \xED\xEE\xE4\xE6 \xDE\xE9\xE4\xE3";       // Л. стик вниз
    case 23: return "\xC7. \xED\xEE\xE4\xE6 \xDE\xE7\xE1\xDE\xEA";   // Л. стик влево
    case 24: return "\xC7. \xED\xEE\xE4\xE6 \xDE\xEB\xEC\xDC\xDE\xEA"; // Л. стик вправо
    case 25: return "\xCB. \xED\xEE\xE4\xE6 \xDE\xDE\xE1\xEC\xF1";   // П. стик вверх
    case 26: return "\xCB. \xED\xEE\xE4\xE6 \xDE\xE9\xE4\xE3";       // П. стик вниз
    case 27: return "\xCB. \xED\xEE\xE4\xE6 \xDE\xE7\xE1\xDE\xEA";   // П. стик влево
    case 28: return "\xCB. \xED\xEE\xE4\xE6 \xDE\xEB\xEC\xDC\xDE\xEA"; // П. стик вправо
    default: return "";
    }
}

#endif
