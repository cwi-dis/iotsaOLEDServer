#ifndef _IOTSAOLED_H_
#define _IOTSAOLED_H_
#include "iotsa.h"
#include "iotsaApi.h"
#include "iotsaBLEServer.h"
#include <Wire.h>
#include "Adafruit_GFX.h"
#include "Adafruit_SSD1306.h"

class IotsaOLEDMod : public IotsaModule {
public:
  IotsaOLEDMod(IotsaApplication &_app, int _pin_sda, int _pin_scl, int _width, int _height)
  : IotsaModule(_app),
    pin_sda(_pin_sda),
    pin_scl(_pin_scl),
    width(_width),
    height(_height),
    cols(_width / cellWidth),
    rows(_height / cellHeight),
    x(0),
    y(0),
    display(NULL)
  {}
  void setup() override;
  void lateSetup() override;
  void loop() override;
  String info() override;
protected:
  void getHandler(IotsaApiContext& ctx) override;
  void putHandler(IotsaApiContext& ctx) override;
  void postHandler(IotsaApiContext& ctx) override { putHandler(ctx); }
#ifdef IOTSA_WITH_WEB
  String webTitle() override { return "OLED Display"; }
  void formHandler_args(IotsaWebContext& ctx) override;
  void formHandler_fields(IotsaWebContext& ctx) override;
#endif
private:
  template<class Ctx> void _args(Ctx& ctx);
  void home();
  void printString(String &src);
  // Text size 1: a character cell is 6x8 pixels. x, y, cols and rows count
  // cells, as in iotsaDisplayServer, so the two APIs mean the same.
  static constexpr int cellWidth = 6;
  static constexpr int cellHeight = 8;
  int pin_sda;
  int pin_scl;
  int width;
  int height;
  int cols;
  int rows;
  int x;
  int y;
  Adafruit_SSD1306 *display;
#ifdef IOTSA_WITH_BLE
  IotsaBleApiService bleApi;
  bool blePutHandler(UUIDstring charUUID) override;
  bool bleGetHandler(UUIDstring charUUID) override;
  static constexpr UUIDstring serviceUUID = "736980F5-2F5A-4E6C-9509-103271B4AFDE";
  static constexpr UUIDstring messageUUID = "8ABAD996-486D-4074-8919-D41A5D1E96ED";
#endif // IOTSA_WITH_BLE

};
#endif // _IOTSOLED_H_
