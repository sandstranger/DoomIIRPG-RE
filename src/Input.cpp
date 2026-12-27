#include <stdexcept>

#include "CAppContainer.h"
#include "App.h"
#include "Canvas.h"
#include "Input.h"
#include "SDLGL.h"
#include "GLES.h"
#include "TinyGL.h"
#include "MenuSystem.h"
#include "Player.h"
#include "Game.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

char buttonNames[][NUM_GAMEPAD_INPUTS] = {
    "Gamepad A",
    "Gamepad B",
    "Gamepad X",
    "Gamepad Y",
    "Back",
    "Guide",
    "Start",
    "Left Stick",
    "Right Stick",
    "Left Bumper",
    "Right Bumper",
    "D-Pad Up",
    "D-Pad Down",
    "D-Pad Left",
    "D-Pad Right",
    "Axis Left X",
    "Axis Left Y",
    "Axis Right X",
    "Axis Right Y",
    "Left Trigger",
    "Right Trigger",
    "L-Stick Up",
    "L-Stick Down",
    "L-Stick Left",
    "L-Stick Right",
    "R-Stick Up",
    "R-Stick Down",
    "R-Stick Left",
    "R-Stick Right"
};

static std::vector<uint16_t>        gKeyboardKeysPressed;
static std::vector<uint16_t>        gKeyboardKeysJustPressed;
static std::vector<uint16_t>        gKeyboardKeysJustReleased;
static std::vector<GamepadInput>    gGamepadInputsPressed;
static std::vector<GamepadInput>    gGamepadInputsJustPressed;
static std::vector<GamepadInput>    gGamepadInputsJustReleased;

int     gDeadZone;
int     gVibrationIntensity;
float   gBegMouseX;
float   gBegMouseY;
float   gCurMouseX;
float   gCurMouseY;

#if ANDROID
typedef void (*forceLandScapeActivityOrientationDelegate)();
#include <atomic>
static std::atomic<forceLandScapeActivityOrientationDelegate> activityOrientationChangerInstance(nullptr);	// (set on the java side's thread)
#endif

keyMapping_t keyMapping[KEY_MAPPIN_MAX];
keyMapping_t keyMappingTemp[KEY_MAPPIN_MAX];
keyMapping_t keyMappingDefault[KEY_MAPPIN_MAX] = {
        {AVK_UP | AVK_MENU_UP,				{SDL_SCANCODE_UP,SDL_SCANCODE_W,SDL_CONTROLLER_BUTTON_DPAD_UP | IS_CONTROLLER_BUTTON,(int)GamepadInput::BTN_LAXIS_UP | IS_CONTROLLER_BUTTON,-1,-1,-1,-1,-1,-1,-1,-1}},	// Move forward
        {AVK_DOWN | AVK_MENU_DOWN,			{SDL_SCANCODE_DOWN,SDL_SCANCODE_S,SDL_CONTROLLER_BUTTON_DPAD_DOWN | IS_CONTROLLER_BUTTON,(int)GamepadInput::BTN_LAXIS_DOWN | IS_CONTROLLER_BUTTON,-1,-1,-1,-1,-1,-1,-1,-1}},	// Move backward
        {AVK_LEFT | AVK_MENU_PAGE_UP,		{SDL_SCANCODE_LEFT,SDL_CONTROLLER_BUTTON_DPAD_LEFT | IS_CONTROLLER_BUTTON,(int)GamepadInput::BTN_LAXIS_LEFT | IS_CONTROLLER_BUTTON,-1,-1,-1,-1,-1,-1,-1,-1,-1}},	// Turn left/page up
        {AVK_RIGHT | AVK_MENU_PAGE_DOWN,	{SDL_SCANCODE_RIGHT,SDL_CONTROLLER_BUTTON_DPAD_RIGHT | IS_CONTROLLER_BUTTON,(int)GamepadInput::BTN_LAXIS_RIGHT | IS_CONTROLLER_BUTTON,-1,-1,-1,-1,-1,-1,-1,-1,-1}},	// Turn right/page down
        {AVK_MOVELEFT,						{SDL_SCANCODE_A,-1,                                                       -1, -1, -1, -1, -1, -1, -1, -1}},		// Move left
        {AVK_MOVERIGHT,						{SDL_SCANCODE_D,-1,                                                      -1, -1, -1, -1, -1, -1, -1, -1}},		// Move right
        {AVK_NEXTWEAPON,					{SDL_SCANCODE_Z,(int)GamepadInput::AXIS_TRIG_RIGHT | IS_CONTROLLER_BUTTON,             -1, -1, -1, -1, -1, -1, -1, -1, -1}},		// Next weapon
        {AVK_PREVWEAPON,					{SDL_SCANCODE_X,(int)GamepadInput::AXIS_TRIG_LEFT | IS_CONTROLLER_BUTTON,             -1, -1, -1, -1, -1, -1, -1, -1, -1}},		// Prev weapon
        {AVK_SELECT | AVK_MENU_SELECT,		{SDL_SCANCODE_RETURN,SDL_CONTROLLER_BUTTON_A | IS_CONTROLLER_BUTTON,      -1, -1, -1, -1, -1, -1, -1, -1, -1}},  // Attack/Talk/Use
        {AVK_PASSTURN,						{SDL_SCANCODE_C,SDL_CONTROLLER_BUTTON_X | IS_CONTROLLER_BUTTON,           -1, -1, -1, -1, -1, -1, -1, -1, -1}},		// Pass Turn
        {AVK_AUTOMAP,						{SDL_SCANCODE_TAB,SDL_CONTROLLER_BUTTON_BACK | IS_CONTROLLER_BUTTON,       -1, -1, -1, -1, -1, -1, -1, -1, -1}},	    // Automap
        {AVK_MENUOPEN | AVK_MENU_OPEN,		{SDL_SCANCODE_ESCAPE,SDL_CONTROLLER_BUTTON_START | IS_CONTROLLER_BUTTON,  -1, -1, -1, -1, -1, -1, -1, -1, -1}},	// Open menu/back
        {AVK_ITEMS_INFO,                    {SDL_SCANCODE_I,SDL_CONTROLLER_BUTTON_LEFTSHOULDER | IS_CONTROLLER_BUTTON,  -1, -1, -1, -1, -1, -1, -1, -1, -1}},	    // Menu items and info
        {AVK_DRINKS,		                {SDL_SCANCODE_O,SDL_CONTROLLER_BUTTON_RIGHTSHOULDER | IS_CONTROLLER_BUTTON, -1, -1, -1, -1, -1, -1, -1, -1, -1}},	    // Menu Dirnks
        {AVK_PDA,		                    {SDL_SCANCODE_P, SDL_CONTROLLER_BUTTON_B | IS_CONTROLLER_BUTTON,     -1, -1, -1, -1, -1, -1, -1, -1, -1}},	    // Menu PDA
        {AVK_BOTDISCARD,		            {SDL_SCANCODE_B, SDL_CONTROLLER_BUTTON_Y | IS_CONTROLLER_BUTTON,     -1, -1, -1, -1, -1, -1, -1, -1, -1}}	    // Bot discart
};

//--------------------

//------------------------------------------------------------------------------------------------------------------------------------------
// Convert an SDL button to a controller input enum
//------------------------------------------------------------------------------------------------------------------------------------------
GamepadInput sdlButtonToInput(const uint8_t button) noexcept {
    switch (button) {
    case SDL_CONTROLLER_BUTTON_A:               return GamepadInput::BTN_A;
    case SDL_CONTROLLER_BUTTON_B:               return GamepadInput::BTN_B;
    case SDL_CONTROLLER_BUTTON_X:               return GamepadInput::BTN_X;
    case SDL_CONTROLLER_BUTTON_Y:               return GamepadInput::BTN_Y;
    case SDL_CONTROLLER_BUTTON_BACK:            return GamepadInput::BTN_BACK;
    case SDL_CONTROLLER_BUTTON_GUIDE:           return GamepadInput::BTN_GUIDE;
    case SDL_CONTROLLER_BUTTON_START:           return GamepadInput::BTN_START;
    case SDL_CONTROLLER_BUTTON_LEFTSTICK:       return GamepadInput::BTN_LEFT_STICK;
    case SDL_CONTROLLER_BUTTON_RIGHTSTICK:      return GamepadInput::BTN_RIGHT_STICK;
    case SDL_CONTROLLER_BUTTON_LEFTSHOULDER:    return GamepadInput::BTN_LEFT_SHOULDER;
    case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER:   return GamepadInput::BTN_RIGHT_SHOULDER;
    case SDL_CONTROLLER_BUTTON_DPAD_UP:         return GamepadInput::BTN_DPAD_UP;
    case SDL_CONTROLLER_BUTTON_DPAD_DOWN:       return GamepadInput::BTN_DPAD_DOWN;
    case SDL_CONTROLLER_BUTTON_DPAD_LEFT:       return GamepadInput::BTN_DPAD_LEFT;
    case SDL_CONTROLLER_BUTTON_DPAD_RIGHT:      return GamepadInput::BTN_DPAD_RIGHT;

    default:
        return GamepadInput::INVALID;
    }
}

//------------------------------------------------------------------------------------------------------------------------------------------
// Convert an SDL button to a joy controller input enum
//------------------------------------------------------------------------------------------------------------------------------------------
uint32_t sdlJoyButtonToInput(const uint32_t button) noexcept {
    switch (button) {
    case 0: return (int)GamepadInput::BTN_A;
    case 1: return (int)GamepadInput::BTN_B;
    case 2: return (int)GamepadInput::BTN_X;
    case 3: return (int)GamepadInput::BTN_Y;
    case 4: return (int)GamepadInput::BTN_LEFT_SHOULDER;
    case 5: return (int)GamepadInput::BTN_RIGHT_SHOULDER;
    case 6: return (int)GamepadInput::BTN_BACK;
    case 7: return (int)GamepadInput::BTN_START;
    case 8: return (int)GamepadInput::BTN_LEFT_STICK;
    case 9: return (int)GamepadInput::BTN_RIGHT_STICK;
    case 10: return (int)GamepadInput::BTN_GUIDE;
    default:
        return (int)GamepadInput::INVALID;
    }
}

GamepadInput gamepadAxisToInput(const uint8_t axis) noexcept {
    switch (axis) {
        case SDL_CONTROLLER_AXIS_LEFT_DOWN:             return GamepadInput::BTN_LAXIS_DOWN;
        case SDL_CONTROLLER_AXIS_LEFT_UP:             return GamepadInput::BTN_LAXIS_UP;
        case SDL_CONTROLLER_AXIS_LEFT_LEFT:             return GamepadInput::BTN_LAXIS_LEFT;
        case SDL_CONTROLLER_AXIS_LEFT_RIGHT:             return GamepadInput::BTN_LAXIS_RIGHT;
        case SDL_CONTROLLER_AXIS_TRIGGER_LEFT:       return GamepadInput::AXIS_TRIG_LEFT;
        case SDL_CONTROLLER_AXIS_TRIGGER_RIGHT:      return GamepadInput::AXIS_TRIG_RIGHT;

        default:
            return GamepadInput::INVALID;
    }
}

#if ANDROID
extern "C" {
__attribute__((used)) __attribute__((visibility("default")))
void registerForceLandscapeActivityOrientationCallback(forceLandScapeActivityOrientationDelegate instance) {
    activityOrientationChangerInstance = instance;
}
}
#endif

//------------------------------------------------------------------------------------------------------------------------------------------
// Vector utility functions
//------------------------------------------------------------------------------------------------------------------------------------------
template <class T>
static inline bool vectorContainsValue(const std::vector<T>& vec, const T val) noexcept {
    const auto endIter = vec.end();
    const auto iter = std::find(vec.begin(), endIter, val);
    return (iter != endIter);
}

template <class T>
static inline void removeValueFromVector(const T val, std::vector<T>& vec) noexcept {
    auto endIter = vec.end();
    auto iter = std::find(vec.begin(), endIter, val);

    while (iter != endIter) {
        iter = vec.erase(iter);
        endIter = vec.end();
        iter = std::find(iter, endIter, val);
    }
}

template <class T>
static inline void emptyAndShrinkVector(std::vector<T>& vec) noexcept {
    vec.clear();
    vec.shrink_to_fit();
}

//------------------------------------------------------------------------------------------------------------------------------------------
// Convert an SDL axis value to a -1 to + 1 range float.
//------------------------------------------------------------------------------------------------------------------------------------------
static float sdlAxisValueToFloat(const int16_t axis) noexcept {
    if (axis >= 0) {
        return (float)axis / 32767.0f;
    }
    else {
        return (float)axis / 32768.0f;
    }
}

//------------------------------------------------------------------------------------------------------------------------------------------
// The gamepads. Every connected one is open and they play as one: the launcher's on-screen stick is a virtual gamepad next to a real one.
// A raw joystick (one SDL has no mapping for) is read only while there is no gamepad at all.
//------------------------------------------------------------------------------------------------------------------------------------------
struct Pad {
    SDL_GameController* controller;     // null: a raw joystick
    SDL_Joystick* joystick;             // the controller's own (closed with it), or the raw one
    SDL_Haptic* haptic;
    SDL_JoystickID id;
};
static std::vector<Pad> gPads;
static bool gGamepadInputDown[NUM_GAMEPAD_INPUTS];

static void closePad(Pad& pad) noexcept {
    if (pad.haptic) {
        SDL_HapticClose(pad.haptic);
    }
    if (pad.controller) {
        SDL_GameControllerClose(pad.controller);
    }
    else if (pad.joystick) {
        SDL_JoystickClose(pad.joystick);
    }
    pad = {};
}

static bool isRemote(const char* name) noexcept {
    return name && (strstr(name, "remote") || strstr(name, "AOSP") || strstr(name, "TV") || strstr(name, "input"));
}

static void openPad(const int index, const bool asController) noexcept {
    const SDL_JoystickID id = SDL_JoystickGetDeviceInstanceID(index);
    for (const Pad& pad : gPads) {
        if (pad.id == id) {
            return;
        }
    }
    Pad pad{};
    if (asController) {
        pad.controller = SDL_GameControllerOpen(index);
        pad.joystick = pad.controller ? SDL_GameControllerGetJoystick(pad.controller) : nullptr;
    }
    else {
        pad.joystick = SDL_JoystickOpen(index);
        if (pad.joystick && SDL_JoystickIsHaptic(pad.joystick)) {
            pad.haptic = SDL_HapticOpenFromJoystick(pad.joystick);
            if (pad.haptic && SDL_HapticRumbleInit(pad.haptic) < 0) {
                SDL_HapticClose(pad.haptic);
                pad.haptic = nullptr;
            }
        }
    }
    if (!pad.joystick) {
        printf("Warning: Unable to open a gamepad! SDL Error: %s\n", SDL_GetError());
        return;
    }
    pad.id = SDL_JoystickInstanceID(pad.joystick);
    gPads.push_back(pad);
}

// Closes the pads that are gone and opens the new ones. The others stay as they are, and nothing is left held of a lost one:
// the state is made of the open pads anew each frame (updateGamepadInputs)
static void rescanGameControllers() noexcept {
    const int numJoysticks = SDL_NumJoysticks();
    bool haveController = false;

    for (int i = 0; i < numJoysticks; i++) {
        haveController |= (SDL_IsGameController(i) && !isRemote(SDL_GameControllerNameForIndex(i)));
    }
    for (Pad& pad : gPads) {
        if (!SDL_JoystickGetAttached(pad.joystick) || (haveController && !pad.controller)) {
            closePad(pad);
        }
    }
    gPads.erase(std::remove_if(gPads.begin(), gPads.end(), [](const Pad& pad) noexcept { return !pad.joystick; }), gPads.end());

    for (int i = 0; i < numJoysticks; i++) {
        const bool isController = SDL_IsGameController(i);
        if (isController == haveController && !isRemote(isController ? SDL_GameControllerNameForIndex(i) : SDL_JoystickNameForIndex(i))) {
            openPad(i, isController);
        }
    }
}

// A key bind as it is kept in the config: the sticks' directions and the triggers of the default binds had a code of their own
// (IS_CONTROLLER_AXIS), which the bindings menu neither showed nor could take off
int canonicalKeyBind(const int code) noexcept {
    if (code == -1 || !(code & (IS_CONTROLLER_BUTTON | IS_CONTROLLER_AXIS))) {
        return code;
    }
    const int number = code & ~(IS_CONTROLLER_BUTTON | IS_CONTROLLER_AXIS);
    const GamepadInput input = (number < 0 || number >= NUM_GAMEPAD_INPUTS) ? GamepadInput::INVALID :
        (code & IS_CONTROLLER_AXIS) ? gamepadAxisToInput((uint8_t)number) : (GamepadInput)number;
    return (input == GamepadInput::INVALID) ? -1 : ((int)input | IS_CONTROLLER_BUTTON);
}

// The stick as a d-pad: one direction at a time, the one it is pushed to the most, from the menu's dead zone on. A direction holds on
// until the stick is well out of it: on the edge of the dead zone and on a diagonal it would come again and again, a turn each time
static void readStick(const float x, const float y, const GamepadInput up, const bool* wasDown, bool* down) noexcept {
    const float push[4] = { -y, y, -x, x };     // in GamepadInput's order: up, down, left, right
    const float length = std::hypot(x, y);
    const float press = std::clamp((float)gDeadZone / 100.f, 0.1f, 0.95f);
    int held = -1;
    int most = 0;

    for (int i = 0; i < 4; i++) {
        if (wasDown[(int)up + i]) {
            held = i;
        }
        if (push[i] > push[most]) {
            most = i;
        }
    }
    if (held >= 0 && length >= press * 0.75f && push[held] >= push[most] * 0.7f) {
        most = held;
    }
    else if (length < press) {
        return;
    }
    down[(int)up + most] = true;
}

static bool readTrigger(const float value, const bool wasDown) noexcept {
    return value >= (wasDown ? 0.35f : 0.5f);
}

//------------------------------------------------------------------------------------------------------------------------------------------
// The state of all the pads as one, and what of it has changed since the last frame
//------------------------------------------------------------------------------------------------------------------------------------------
void Input::updateGamepadInputs() noexcept {
    Applet* app = CAppContainer::getInstance()->app;
    bool down[NUM_GAMEPAD_INPUTS] = {};
    float leftX = 0.f, leftY = 0.f, rightX = 0.f, rightY = 0.f, leftTrigger = 0.f, rightTrigger = 0.f;

    // of the sticks the one pushed the furthest counts, whole
    const auto furthest = [](float& x, float& y, const float padX, const float padY) noexcept {
        if (std::hypot(padX, padY) > std::hypot(x, y)) {
            x = padX;
            y = padY;
        }
    };

    for (const Pad& pad : gPads) {
        if (pad.controller) {
            const auto axis = [&pad](const SDL_GameControllerAxis which) noexcept {
                return sdlAxisValueToFloat(SDL_GameControllerGetAxis(pad.controller, which));
            };
            for (int button = 0; button < SDL_CONTROLLER_BUTTON_MAX; button++) {
                const GamepadInput input = sdlButtonToInput((uint8_t)button);
                if (input != GamepadInput::INVALID && SDL_GameControllerGetButton(pad.controller, (SDL_GameControllerButton)button)) {
                    down[(int)input] = true;
                }
            }
            furthest(leftX, leftY, axis(SDL_CONTROLLER_AXIS_LEFTX), axis(SDL_CONTROLLER_AXIS_LEFTY));
            furthest(rightX, rightY, axis(SDL_CONTROLLER_AXIS_RIGHTX), axis(SDL_CONTROLLER_AXIS_RIGHTY));
            leftTrigger = std::max(leftTrigger, axis(SDL_CONTROLLER_AXIS_TRIGGERLEFT));
            rightTrigger = std::max(rightTrigger, axis(SDL_CONTROLLER_AXIS_TRIGGERRIGHT));
        }
        else {
            // nobody knows what is where on it: the usual order
            const auto axis = [&pad](const int which) noexcept {
                return (which < SDL_JoystickNumAxes(pad.joystick)) ? sdlAxisValueToFloat(SDL_JoystickGetAxis(pad.joystick, which)) : 0.f;
            };
            for (int button = 0; button < SDL_JoystickNumButtons(pad.joystick); button++) {
                const uint32_t input = sdlJoyButtonToInput((uint32_t)button);
                if (input != (uint32_t)GamepadInput::INVALID && SDL_JoystickGetButton(pad.joystick, button)) {
                    down[input] = true;
                }
            }
            const Uint8 hat = (SDL_JoystickNumHats(pad.joystick) > 0) ? SDL_JoystickGetHat(pad.joystick, 0) : SDL_HAT_CENTERED;
            down[(int)GamepadInput::BTN_DPAD_UP] |= (hat & SDL_HAT_UP) != 0;
            down[(int)GamepadInput::BTN_DPAD_DOWN] |= (hat & SDL_HAT_DOWN) != 0;
            down[(int)GamepadInput::BTN_DPAD_LEFT] |= (hat & SDL_HAT_LEFT) != 0;
            down[(int)GamepadInput::BTN_DPAD_RIGHT] |= (hat & SDL_HAT_RIGHT) != 0;
            furthest(leftX, leftY, axis(0), axis(1));
            furthest(rightX, rightY, axis(3), axis(2));
        }
    }

    readStick(leftX, leftY, GamepadInput::BTN_LAXIS_UP, gGamepadInputDown, down);
    readStick(rightX, rightY, GamepadInput::BTN_RAXIS_UP, gGamepadInputDown, down);
    down[(int)GamepadInput::AXIS_TRIG_LEFT] = readTrigger(leftTrigger, gGamepadInputDown[(int)GamepadInput::AXIS_TRIG_LEFT]);
    down[(int)GamepadInput::AXIS_TRIG_RIGHT] = readTrigger(rightTrigger, gGamepadInputDown[(int)GamepadInput::AXIS_TRIG_RIGHT]);

    for (int i = 0; i < NUM_GAMEPAD_INPUTS; i++) {
        const GamepadInput input = (GamepadInput)i;
        if (down[i] == gGamepadInputDown[i]) {
            continue;
        }
        gGamepadInputDown[i] = down[i];
        if (!down[i]) {
            removeValueFromVector(input, gGamepadInputsPressed);
            removeValueFromVector(input, gGamepadInputsJustPressed);
            gGamepadInputsJustReleased.push_back(input);
        }
        else if (app->menuSystem->setBinding) {
            this->setInputBind(i | IS_CONTROLLER_BUTTON);
            app->menuSystem->setBinding = !app->menuSystem->setBinding;
            app->menuSystem->changeValues = !app->menuSystem->changeValues;
        }
        else {
            removeValueFromVector(input, gGamepadInputsJustReleased);
            gGamepadInputsPressed.push_back(input);
            gGamepadInputsJustPressed.push_back(input);
        }
    }
}

bool isKeyboardKeyPressed(const uint16_t key) noexcept {
    return vectorContainsValue(gKeyboardKeysPressed, key);
}

bool isKeyboardKeyJustPressed(const uint16_t key) noexcept {
    return vectorContainsValue(gKeyboardKeysJustPressed, key);
}

bool isKeyboardKeyReleased(const uint16_t key) noexcept {
    return (!isKeyboardKeyPressed(key));
}

bool isKeyboardKeyJustReleased(const uint16_t key) noexcept {
    return vectorContainsValue(gKeyboardKeysJustReleased, key);
}

bool isGamepadInputPressed(const GamepadInput input) noexcept {
    return vectorContainsValue(gGamepadInputsPressed, input);
}

bool isGamepadInputJustPressed(const GamepadInput input) noexcept {
    return vectorContainsValue(gGamepadInputsJustPressed, input);
}

bool isGamepadInputJustReleased(const GamepadInput input) noexcept {
    return vectorContainsValue(gGamepadInputsJustReleased, input);
}

//----------------------

void controllerVibrate(int duration_ms) noexcept {
    const float intensity = (float)gVibrationIntensity / 100.f;
    for (const Pad& pad : gPads) {
        // Use game controller
        if (pad.controller) {
            const Uint16 frequency = (Uint16)((float)0xFFFF * intensity);
            SDL_GameControllerRumble(pad.controller, 0, 0, 1); // Stop
            SDL_GameControllerRumble(pad.controller, frequency, frequency, duration_ms);
        }
        //Use haptics
        else if (pad.haptic) {
            SDL_HapticRumbleStop(pad.haptic);
            SDL_HapticRumblePlay(pad.haptic, intensity, duration_ms);
        }
    }
}

Input::Input() {
}

Input::~Input() {
    for (Pad& pad : gPads) {
        closePad(pad);
    }
    emptyAndShrinkVector(gPads);

    emptyAndShrinkVector(gGamepadInputsJustReleased);
    emptyAndShrinkVector(gGamepadInputsJustPressed);
    emptyAndShrinkVector(gGamepadInputsPressed);

    emptyAndShrinkVector(gKeyboardKeysJustReleased);
    emptyAndShrinkVector(gKeyboardKeysJustPressed);
    emptyAndShrinkVector(gKeyboardKeysPressed);
}

// Port: set default Binds
void Input::init() {
#ifdef ANDROID
    extern std::string sdlControllerDBPath();
    const std::string pathToSdl2ControllerDbStr = sdlControllerDBPath();   // (set on the java side's thread: a copy)
    const auto *pathToSdl2ControllerDb = pathToSdl2ControllerDbStr.c_str();

    if (SDL_GameControllerAddMappingsFromFile(pathToSdl2ControllerDb) < 0) {
        SDL_Log("Couldn't load mappings: %s\n", SDL_GetError());
    } else{
        SDL_Log("Custom controller db was loaded from: %s", pathToSdl2ControllerDb);
    }
#endif

    std::memcpy(keyMapping, keyMappingDefault, sizeof(keyMapping));
    std::memcpy(keyMappingTemp, keyMappingDefault, sizeof(keyMapping));

    gDeadZone = 50;
    gVibrationIntensity = 80;
    gBegMouseX = -1;
    gBegMouseY = -1;
    gCurMouseX = -1;
    gCurMouseY = -1;

    gKeyboardKeysJustPressed.reserve(32);
    gKeyboardKeysJustReleased.reserve(32);

    gGamepadInputsPressed.reserve(NUM_GAMEPAD_INPUTS);
    gGamepadInputsJustPressed.reserve(NUM_GAMEPAD_INPUTS);
    gGamepadInputsJustReleased.reserve(NUM_GAMEPAD_INPUTS);

    rescanGameControllers();
}

void Input::unBind(int* keyBinds, int index)
{
    int temp[KEYBINDS_MAX], next, i;

    next = 0;
    keyBinds[index] = -1;

    // Reorder the list
    for (i = 0; i < KEYBINDS_MAX; i++) {
        temp[i] = -1;
        if (keyBinds[i] == -1) {
            continue;
        }
        temp[next++] = keyBinds[i];
    }

    std::memcpy(keyBinds, temp, sizeof(temp));
}

void Input::setBind(int* keyBinds, int keycode) {
    int i;

    // Examina si existe anteriormente, si es as�, se desvincular� de la lista
    // Examines whether it exists previously, if so, it will be unbind from the list
    for (i = 0; i < KEYBINDS_MAX; i++) {
        if (keyBinds[i] == keycode) {
            this->unBind(keyBinds, i);
            return;
        }
    }

    // Se guarda el key code en la lista
    // The key code is saved in the list
    for (i = 0; i < KEYBINDS_MAX; i++) {
        if (keyBinds[i] == -1) {
            keyBinds[i] = keycode;
            return;
        }
    }
}

void Input::setInputBind(int scancode) {
    Applet* app = CAppContainer::getInstance()->app;
    int keyMapId = app->menuSystem->items[app->menuSystem->selectedIndex].param;
    if (keyMapId < 0 || keyMapId >= KEY_MAPPIN_MAX) { // (not an item of the bindings' menu)
        return;
    }
    this->setBind(keyMappingTemp[keyMapId].keyBinds, scancode);
}

void Input::handleEvents() noexcept {
    Applet* app = CAppContainer::getInstance()->app;
	SDL_Event sdlEvent;
    SDLGL* sdlGL = CAppContainer::getInstance()->sdlGL;
    Canvas* canvas = CAppContainer::getInstance()->app->canvas;

    int winVidWidth = sdlGL->winVidWidth;
    int winVidHeight = sdlGL->winVidHeight;
    int i, j;

    while (SDL_PollEvent(&sdlEvent) != 0) {
        switch (sdlEvent.type) {
            case SDL_QUIT: {
                printf("handleEvents::SDL_QUIT\n");
                CAppContainer::getInstance()->app->shutdown();
            }   break;

            case SDL_WINDOWEVENT: {
                if (sdlEvent.window.event == SDL_WINDOWEVENT_SIZE_CHANGED) {
                    printf("SDL_WINDOWEVENT_RESIZED\n");
                    SDL_GL_GetDrawableSize(sdlGL->window, &winVidWidth, &winVidHeight);
                    sdlGL->updateWinVid(winVidWidth, winVidHeight);
                }
            }   break;

            case SDL_KEYDOWN: {
                const uint16_t scancode = (uint16_t)sdlEvent.key.keysym.scancode;
                if ((!sdlEvent.key.repeat) && (scancode < SDL_NUM_SCANCODES)) {
                    //printf("%d\n", scancode);

                    if (app->menuSystem->setBinding) {
                        this->setInputBind(scancode);
                        app->menuSystem->setBinding = !app->menuSystem->setBinding;
                        app->menuSystem->changeValues = !app->menuSystem->changeValues;
                        break;
                    }

                    for (int i = SDL_SCANCODE_1; i <= SDL_SCANCODE_0; ++i) {
                        if (scancode == i) {
                            int num = ((i - SDL_SCANCODE_0) + 10) % 10;
                            if (canvas->numEvents != 4) {
                                canvas->events[canvas->numEvents++] = (AVK_0 + num) | AVK_MENU_NUMBER;
                            }
                            break;
                        }
                    }

                    for (int i = SDL_SCANCODE_KP_1; i <= SDL_SCANCODE_KP_0; ++i) {
                        if (scancode == i) {
                            int num = ((i - SDL_SCANCODE_KP_0) + 10) % 10;
                            if (canvas->numEvents != 4) {
                                canvas->events[canvas->numEvents++] = (AVK_0 + num) | AVK_MENU_NUMBER;
                            }
                            break;
                        }
                    }

                    if (scancode == SDL_SCANCODE_F1) {
                        Canvas* canvas = CAppContainer::getInstance()->app->canvas;
                        TinyGL* tinyGL = CAppContainer::getInstance()->app->tinyGL;
                        _glesObj->isInit = !_glesObj->isInit;

                        if (canvas->state == Canvas::ST_CAMERA) {
                            tinyGL->setViewport(canvas->cinRect[0], canvas->cinRect[1], canvas->cinRect[2], canvas->cinRect[3]);
                        }
                        else {
                            tinyGL->resetViewPort();
                        }
                        CAppContainer::getInstance()->app->game->saveConfig();
                        break;
                    }

                    removeValueFromVector(scancode, gKeyboardKeysJustReleased);
                    gKeyboardKeysPressed.push_back(scancode);
                    gKeyboardKeysJustPressed.push_back(scancode);
                }
            }   break;

            case SDL_KEYUP: {
                const uint16_t scancode = (uint16_t)sdlEvent.key.keysym.scancode;

                if ((!sdlEvent.key.repeat) && (scancode < SDL_NUM_SCANCODES)) {
                    removeValueFromVector(scancode, gKeyboardKeysPressed);
                    removeValueFromVector(scancode, gKeyboardKeysJustPressed);
                    gKeyboardKeysJustReleased.push_back(scancode);
                }
            }   break;

            

            // The places and the buttons of the events themselves: SDL's state is already that of the last one, a quick tap was over in it
            case SDL_MOUSEBUTTONDOWN: {
                if (sdlEvent.button.button == SDL_BUTTON_LEFT) {
                    gBegMouseX = gCurMouseX = (float)sdlEvent.button.x / winVidWidth;
                    gBegMouseY = gCurMouseY = (float)sdlEvent.button.y / winVidHeight;
                    CAppContainer::getInstance()->userPressed(gBegMouseX, gBegMouseY);
                }
            }   break;

            case SDL_MOUSEBUTTONUP: {
                if (sdlEvent.button.button == SDL_BUTTON_LEFT) {
                    CAppContainer::getInstance()->userReleased(gCurMouseX, gCurMouseY);
                    CAppContainer::getInstance()->unHighlightButtons();
                    CAppContainer::getInstance()->TestCheatEntry(gCurMouseX, gCurMouseY);
                }
            }   break;

            case SDL_MOUSEMOTION: {
                gCurMouseX = (float)sdlEvent.motion.x / winVidWidth;
                gCurMouseY = (float)sdlEvent.motion.y / winVidHeight;
                if (sdlEvent.motion.state & SDL_BUTTON_LMASK) {
                    CAppContainer::getInstance()->userMoved(gCurMouseX, gCurMouseY);
                }
                CAppContainer::getInstance()->UpdateAccelerometer(gCurMouseX, gCurMouseY, 0.0f, true);
            }   break;

            case SDL_JOYDEVICEADDED:
            case SDL_JOYDEVICEREMOVED:
            case SDL_CONTROLLERDEVICEADDED:
            case SDL_CONTROLLERDEVICEREMOVED:
                rescanGameControllers();
                break;
            
        }
    }

    this->updateGamepadInputs();

    canvas->keyDownCausedMove = false;
    if (canvas->state == Canvas::ST_PLAYING && !app->player->inTargetPractice) {
        for (i = 0; i < 2; ++i) {
            for (j = 0; j < KEYBINDS_MAX; j++) {
                // Controller
                if (keyMapping[i].keyBinds[j] == -1) {
                    break; // (the list ends)
                }
                else if ((keyMapping[i].keyBinds[j] & IS_CONTROLLER_BUTTON) != 0) {
                    const GamepadInput input = (GamepadInput)(keyMapping[i].keyBinds[j] & ~IS_CONTROLLER_BUTTON);

                    if (isGamepadInputJustReleased(input)) {
                        removeValueFromVector(input, gGamepadInputsJustReleased);
                        canvas->clearEvents(0);
                        break;
                    }
                    else if (isGamepadInputJustPressed(input)) {
                        canvas->keyDownCausedMove = true;
                        if (canvas->numEvents == 0 || canvas->events[0] == keyMapping[i].avk_action) {   // (another action waits for the step's end)
                            canvas->addEvents(keyMapping[i].avk_action);
                        }
                        break;
                    }
                }
                // Keyboard
                else if (keyMapping[i].keyBinds[j]) {
                    const uint16_t input = (uint16_t)(keyMapping[i].keyBinds[j] & ~(IS_CONTROLLER_BUTTON | IS_MOUSE_BUTTON));

                    if (isKeyboardKeyJustReleased(input)) {
                        removeValueFromVector(input, gKeyboardKeysJustReleased);
                        canvas->clearEvents(0);
                        break;
                    }
                    else if (isKeyboardKeyJustPressed(input)) {
                        canvas->keyDownCausedMove = true;
                        if (canvas->numEvents == 0 || canvas->events[0] == keyMapping[i].avk_action) {   // (another action waits for the step's end)
                            canvas->addEvents(keyMapping[i].avk_action);
                        }
                        break;
                    }
                }
            }
        }
    }

    {
        // The other actions, walking or not: while forward or back was held they did nothing until it was let go
        const bool walking = canvas->keyDownCausedMove;
        for (i = walking ? 2 : 0; i < (sizeof(keyMapping) / sizeof(keyMapping_t)); ++i) {
            for (j = 0; j < KEYBINDS_MAX; j++) {
                // Controller
                if (keyMapping[i].keyBinds[j] == -1) {
                    break; // (the list ends)
                }
                else if ((keyMapping[i].keyBinds[j] & IS_CONTROLLER_BUTTON) != 0) {
                    const GamepadInput input = (GamepadInput)(keyMapping[i].keyBinds[j] & ~IS_CONTROLLER_BUTTON);

                    if (isGamepadInputPressed(input)) {
                        removeValueFromVector(input, gGamepadInputsPressed);
                        if (walking) {
                            canvas->numEvents = 0;  // in place of the next step
                        }
                        canvas->addEvents(keyMapping[i].avk_action);
                        break;
                    }
                }
                // Keyboard
                else if ((keyMapping[i].keyBinds[j])) {
                    const uint16_t input = (uint16_t)(keyMapping[i].keyBinds[j] & ~(IS_CONTROLLER_BUTTON | IS_MOUSE_BUTTON));
                    if (isKeyboardKeyPressed(input)) {
                        removeValueFromVector(input, gKeyboardKeysPressed);
                        if (walking) {
                            canvas->numEvents = 0;  // in place of the next step
                        }
                        canvas->addEvents(keyMapping[i].avk_action);
                        break;
                    }
                }       
            }
        }
    }
}

//------------------------------------------------------------------------------------------------------------------------------------------
// Discards input events and movements.
// Should be called whenever inputs have been processed for a frame.
//------------------------------------------------------------------------------------------------------------------------------------------
void Input::consumeEvents() noexcept {
    const Canvas* canvas = CAppContainer::getInstance()->app->canvas;
    // Clear all events
    if (!canvas->keyDownCausedMove) {
        gKeyboardKeysJustPressed.clear();
        gKeyboardKeysJustReleased.clear();

        gGamepadInputsJustPressed.clear();
        gGamepadInputsJustReleased.clear();
    }

    // Clear other events
    //gbWindowFocusJustLost = false;
}