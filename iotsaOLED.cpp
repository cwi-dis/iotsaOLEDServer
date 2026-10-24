#include "iotsa.h"
#include "iotsaOLED.h"


#include <Wire.h>

unsigned long clearTime;  // time at which to turn off backlight

void IotsaOLEDMod::setup() {
  IFDEBUG IotsaSerial.printf("oledSetup %d %d %d %d", pin_sda, pin_scl, width, height);
  Wire.begin(pin_sda, pin_scl);
  display = new Adafruit_SSD1306(width, height, &Wire, -1);
  if (!display->begin(SSD1306_SWITCHCAPVCC, 0x3c, false, false)) {
    IFDEBUG IotsaSerial.println("OLED init failed");
    return;
  }
  display->clearDisplay();
  display->setTextSize(1);
  display->setTextWrap(false);  // printString() wraps, per character cell
  display->setTextColor(WHITE, BLACK);  // opaque, so a character replaces the one in its cell
  display->setCursor(0, 0);
  display->print("iotsaOLED ");
  display->print(iotsaConfig.hostName);
  display->display();
  delay(500);
  display->clearDisplay();
  display->display();
  IFDEBUG IotsaSerial.println(" done");
#ifdef IOTSA_WITH_BLE
  bleApi.setup(serviceUUID, this);
  // Explain to clients what the message characteristic looks like
  bleApi.addCharacteristic(messageUUID, bleApi.BLE_WRITE, NimBLE2904::FORMAT_UTF8, 0x2700, "Message");
#endif

}

// On the page an empty field means "not given": the cursor stays where it
// is, the timeout gets its default. The API leaves the field out instead.
#ifdef IOTSA_WITH_WEB
static bool _empty(IotsaWebContext& ctx, const char *name) {
  String value;
  return ctx.argPeek(name, value) && value == "";
}
#endif
static bool _empty(IotsaApiContext& ctx, const char *name) { return false; }

// msg, x, y, clear and backlight, the same on the page and in the API, and
// the same as iotsaDisplayServer's. An OLED has no backlight: here backlight
// is the seconds until the screen is cleared, 0 (the default) never. Commands
// only: nothing is saved, and everyone on the network may use them.
template<class Ctx> void IotsaOLEDMod::_args(Ctx& ctx) {
  String msg;
  int newX = -1;
  int newY = -1;
  bool clear = false;
  float backlight = -1;
  bool any = ctx.arg("msg", msg, IotsaContext::Transient);
  bool pos = false;
  if (!_empty(ctx, "x")) pos |= ctx.arg("x", newX, IotsaContext::Transient);
  if (!_empty(ctx, "y")) pos |= ctx.arg("y", newY, IotsaContext::Transient);
  any |= ctx.arg("clear", clear, IotsaContext::Transient);
  bool light = !_empty(ctx, "backlight") && ctx.arg("backlight", backlight, IotsaContext::Transient);
  if (pos && newX != -1 && (newX < 0 || newX >= cols)) ctx.error(400, "x: 0 to " + String(cols-1));
  if (pos && newY != -1 && (newY < 0 || newY >= rows)) ctx.error(400, "y: 0 to " + String(rows-1));
  if (light && backlight < 0) ctx.error(400, "backlight: seconds until cleared, 0 is never");
  if (ctx.failed() || !(any || pos || light)) return;

  if (clear) {
    display->clearDisplay();
    if (!pos) x = y = 0;
  }
  if (newX != -1) x = newX;
  if (newY != -1) y = newY;
  printString(msg);
  if (!light) backlight = 0;
  clearTime = backlight > 0 ? millis() + (unsigned long)(backlight*1000) : 0;
}

#ifdef IOTSA_WITH_WEB
void IotsaOLEDMod::formHandler_args(IotsaWebContext& ctx) {
  _args(ctx);
}

void IotsaOLEDMod::formHandler_fields(IotsaWebContext& ctx) {
  if (!ctx.includesEveryday()) return;
  IotsaWebContext::Form form(ctx, "Show");
  ctx.showField("Message", "msg", "", IotsaWebContext::Transient);
  String where = "empty: where the cursor is (" + String(x) + "," + String(y) + ")";
  ctx.showField("Position X", "x", "", IotsaWebContext::Transient, where.c_str());
  ctx.showField("Position Y", "y", "", IotsaWebContext::Transient);
  ctx.showCheckbox("Clear", "clear", false, IotsaWebContext::Transient, "also moves the cursor to 0,0, unless a position is given");
  ctx.showField("Clear after (seconds)", "backlight", "", IotsaWebContext::Transient, "empty or 0: never");
}
#endif // IOTSA_WITH_WEB

String IotsaOLEDMod::info() {
  return "<p>See <a href='/display'>/display</a> to display messages or <a href='/api/display'>/api/display</a> for REST interface.</p>";
}

void IotsaOLEDMod::getHandler(IotsaApiContext& ctx) {
  ctx.show("x", x);
  ctx.show("y", y);
  ctx.show("width", cols);
  ctx.show("height", rows);
  unsigned long now = millis();
  ctx.show("backlight", clearTime > now ? (int)((clearTime - now + 999) / 1000) : 0);
}

void IotsaOLEDMod::putHandler(IotsaApiContext& ctx) {
  _args(ctx);
}

#ifdef IOTSA_WITH_BLE
bool IotsaOLEDMod::blePutHandler(UUIDstring charUUID) {
  if (charUUID == messageUUID) {
      std::string _message = bleApi.getAsString(messageUUID);
      String message(_message.c_str());
      home();
      printString(message);
      return true;
  }
  IotsaSerial.println("OLEDMod: ble: write unknown uuid");
  return false;
}

bool IotsaOLEDMod::bleGetHandler(UUIDstring charUUID) {
  IotsaSerial.println("OLEDMod: ble: read unknown uuid");
  return false;
}
#endif // IOTSA_WITH_BLE

void IotsaOLEDMod::loop() {
  if (clearTime && millis() > clearTime) {
    clearTime = 0;
    home();
    display->display();
  }
}

// Clear the screen and put the cursor at 0,0.
void IotsaOLEDMod::home() {
  display->clearDisplay();
  x = 0;
  y = 0;
}

void IotsaOLEDMod::lateSetup() {
  // /display (the module's page) is registered by api.setup().
  api.setup("display", true, true, true);
  name = "display";
}


// Print at the cursor, wrapping per character cell like iotsaDisplayServer,
// and show the result.
void IotsaOLEDMod::printString(String &src) {
  for (size_t i=0; i<src.length(); i++) {
    display->setCursor(x * cellWidth, y * cellHeight);
    display->print(src.charAt(i));
    x++;
    if (x >= cols) {
      x = 0;
      y++;
      if (y >= rows) y = 0;
    }
  }
  display->display();
}
