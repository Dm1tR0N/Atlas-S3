#include <Adafruit_ST7735.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>
Adafruit_ST7735 lcd(10, 9, 8);
GFXcanvas16 screen(160, 128);
#include "font.h"
Preferences prefs;
WebServer web(80);
String pass, task[8], num = "0";
unsigned done, idx = 0, app = 0, menu = 0;
double acc = 0;
char op = 0;
bool fresh = true, running = false, radio = false;
uint32_t started = 0, elapsed = 0;
const char *names[] = {"КАЛЬКУЛЯТОР", "ЗАДАЧИ",    "СЕКУНДОМЕР",
                       "ПУЛЬТ",       "USB ФАЙЛЫ", "КНОПКИ"};
const char *pad = "789/456*123-0.=+C<~%";
void calc(char k) {
  if (k == 'C') {
    num = "0";
    fresh = true;
    op = 0;
    acc = 0;
    return;
  }
  if (num == "ERR")
    return;
  if (isDigit(k) || k == '.') {
    if (fresh) {
      num = "0";
      fresh = false;
    }
    if (k == '.' && num.indexOf('.') >= 0)
      return;
    if (num == "0" && k != '.')
      num = "";
    if (num.length() < 11)
      num += k;
    return;
  }
  if (k == '<') {
    if (!fresh)
      num.remove(num.length() - 1);
    if (!num.length())
      num = "0";
    return;
  }
  double v = num.toDouble();
  if (k == '~' || k == '%') {
    v = k == '~' ? -v : v / 100;
    fresh = false;
  } else {
    if (op && !fresh) {
      if (op == '/' && v == 0) {
        num = "ERR";
        return;
      }
      if (op == '+')
        v = acc + v;
      if (op == '-')
        v = acc - v;
      if (op == '*')
        v = acc * v;
      if (op == '/')
        v = acc / v;
    } else if (op)
      v = acc;
    acc = v;
    op = k == '=' ? 0 : k;
    fresh = true;
  }
  char buf[24];
  snprintf(buf, sizeof buf, "%.9g", v);
  num = isfinite(v) ? buf : "ERR";
}
void line(int x, int y, String v, uint16_t c) {
  for (unsigned i = 0; i < v.length() && x < 154; x += 6) {
    unsigned char b = v[i++];
    if (b < 128) {
      screen.drawChar(x, y, b, c, c, 1);
      continue;
    }
    if ((b == 208 || b == 209) && i < v.length()) {
      int u = ((b & 31) << 6) | (v[i++] & 63);
      if (u >= 1072 && u <= 1103)
        u -= 32;
      if (u == 1025 || u == 1105)
        u = 1045;
      if (u >= 1040 && u <= 1071) {
        char z[] = {char(208), char(144 + u - 1040), 0};
        ru(x, y, z, c);
      }
    }
  }
}
uint32_t durationMs() { return elapsed + (running ? millis() - started : 0); }
