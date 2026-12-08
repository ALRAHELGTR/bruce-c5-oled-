// Bruce board interface: ESP32-C5 + OLED 0.96" SSD1306 (I2C) + analog joystick (KY-023)
// Joystick -> Bruce 5-button navigation:
//   Left = Prev, Right = Next, Up = Up, Down = Down
//   Short press on the stick = Select (OK)
//   Long press on the stick  = Back (Esc)

#include "core/powerSave.h"
#include <interface.h>

#ifndef JOY_X_PIN
#define JOY_X_PIN 4
#endif
#ifndef JOY_Y_PIN
#define JOY_Y_PIN 5
#endif
#ifndef JOY_SW_PIN
#define JOY_SW_PIN 3
#endif
#ifndef JOY_SWAP_XY
#define JOY_SWAP_XY 0
#endif
#ifndef JOY_INVERT_X
#define JOY_INVERT_X 0
#endif
#ifndef JOY_INVERT_Y
#define JOY_INVERT_Y 0
#endif
#ifndef JOY_THRESHOLD
#define JOY_THRESHOLD 1100 // how far from center (0..4095 ADC) counts as a press
#endif
#ifndef JOY_REPEAT_DELAY
#define JOY_REPEAT_DELAY 450 // ms holding before auto-repeat starts
#endif
#ifndef JOY_REPEAT_RATE
#define JOY_REPEAT_RATE 160 // ms between repeats while held
#endif
#ifndef JOY_LONG_PRESS
#define JOY_LONG_PRESS 700 // ms on the stick button = Back
#endif

enum JoyDir { JOY_NONE, JOY_UP, JOY_DOWN, JOY_LEFT, JOY_RIGHT };

static int joyCenterX = 2048;
static int joyCenterY = 2048;

static void joystickCalibrate() {
    long sx = 0, sy = 0;
    for (int i = 0; i < 16; i++) {
        sx += analogRead(JOY_X_PIN);
        sy += analogRead(JOY_Y_PIN);
        delay(5);
    }
    int cx = sx / 16;
    int cy = sy / 16;
    // If the stick was held or not connected at boot, keep the ideal center
    joyCenterX = (cx > 1000 && cx < 3100) ? cx : 2048;
    joyCenterY = (cy > 1000 && cy < 3100) ? cy : 2048;
}

static JoyDir readJoyDir() {
    int dx = analogRead(JOY_X_PIN) - joyCenterX;
    int dy = analogRead(JOY_Y_PIN) - joyCenterY;
#if JOY_SWAP_XY
    int t = dx;
    dx = dy;
    dy = t;
#endif
#if JOY_INVERT_X
    dx = -dx;
#endif
#if JOY_INVERT_Y
    dy = -dy;
#endif
    if (abs(dx) < JOY_THRESHOLD && abs(dy) < JOY_THRESHOLD) return JOY_NONE;
    if (abs(dx) > abs(dy)) return dx > 0 ? JOY_RIGHT : JOY_LEFT;
    return dy > 0 ? JOY_DOWN : JOY_UP;
}

/***************************************************************************************
** Function name: _setup_gpio()
** Description:   initial setup for the device
***************************************************************************************/
void _setup_gpio() {
    analogReadResolution(12);
    pinMode(JOY_SW_PIN, INPUT_PULLUP);
    joystickCalibrate();

    // External I2C shares the OLED pins (the C5 has one main I2C controller)
    bruceConfigPins.i2c_bus = {(gpio_num_t)8, (gpio_num_t)9}; // sda, scl

    // Shared SPI bus for future modules (CC1101 / SD). Can be changed later in:
    // Config > Device Pins
    bruceConfigPins.CC1101_bus = {
        (gpio_num_t)6, (gpio_num_t)2, (gpio_num_t)7, (gpio_num_t)10, (gpio_num_t)26, GPIO_NUM_NC
    }; // sck, miso, mosi, cs, gdo0, gdo2
    bruceConfigPins.SDCARD_bus = {
        (gpio_num_t)6, (gpio_num_t)2, (gpio_num_t)7, (gpio_num_t)23
    }; // sck, miso, mosi, cs

    bruceConfigPins.irTx = 0;
    bruceConfigPins.irRx = 1;
    bruceConfigPins.rfTx = 0;
    bruceConfigPins.rfRx = 1;
    bruceConfigPins.rotation = ROTATION;

    bruceConfig.colorInverted = 0;
}

/***************************************************************************************
** Function name: _post_setup_gpio()
** Description:   display and storage are up
***************************************************************************************/
void _post_setup_gpio() {
    // Monochrome OLED: Bruce's default purple can look dim/dotted, so use white UI
    bruceConfig.priColor = TFT_WHITE;
    bruceConfig.secColor = TFT_WHITE;
    bruceConfig.bgColor = TFT_BLACK;
}

/*********************************************************************
** Function: _setBrightness
** OLED has no backlight pin - nothing to do
**********************************************************************/
void _setBrightness(uint8_t brightval) { (void)brightval; }

/*********************************************************************
** Function: InputHandler
** Runs in its own task about every 10ms. Must not block.
**********************************************************************/
void InputHandler(void) {
    static JoyDir lastDir = JOY_NONE;
    static unsigned long dirSince = 0;
    static unsigned long lastRepeat = 0;
    static bool swDown = false;
    static bool longFired = false;
    static unsigned long swSince = 0;

    unsigned long now = millis();

    // ---------- Stick direction ----------
    JoyDir dir = readJoyDir();
    bool fireDir = false;
    if (dir != lastDir) {
        lastDir = dir;
        dirSince = now;
        lastRepeat = now;
        fireDir = (dir != JOY_NONE);
    } else if (dir != JOY_NONE && now - dirSince > JOY_REPEAT_DELAY && now - lastRepeat > JOY_REPEAT_RATE) {
        lastRepeat = now;
        fireDir = true;
    }

    if (fireDir && !wakeUpScreen()) {
        AnyKeyPress = true;
        switch (dir) {
            case JOY_UP:
                UpPress = true;
                PrevPagePress = true;
                break;
            case JOY_DOWN:
                DownPress = true;
                NextPagePress = true;
                break;
            case JOY_LEFT: PrevPress = true; break;
            case JOY_RIGHT: NextPress = true; break;
            default: break;
        }
    }

    // ---------- Stick button ----------
    bool sw = digitalRead(JOY_SW_PIN) == LOW;
    if (sw && !swDown) {
        swDown = true;
        swSince = now;
        longFired = false;
    } else if (sw && swDown && !longFired && now - swSince > JOY_LONG_PRESS) {
        longFired = true;
        if (!wakeUpScreen()) {
            AnyKeyPress = true;
            EscPress = true;
        }
    } else if (!sw && swDown) {
        swDown = false;
        if (!longFired && now - swSince > 30) { // 30ms debounce
            if (!wakeUpScreen()) {
                AnyKeyPress = true;
                SelPress = true;
            }
        }
    }
}

/*********************************************************************
** Function: powerOff
**********************************************************************/
void powerOff() {}

/*********************************************************************
** Function: checkReboot
**********************************************************************/
void checkReboot() {}
