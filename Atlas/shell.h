#include "online.h"
int focusHome = 0, mx = 80, my = 60;
bool showMouse = false;
void present() {
  if (showMouse) {
    screen.fillTriangle(mx, my, mx + 1, my + 13, mx + 10, my + 9, 0);
    screen.fillTriangle(mx + 1, my + 2, mx + 2, my + 11, mx + 8, my + 8, white);
    screen.drawLine(mx + 5, my + 9, mx + 8, my + 14, 0);
    screen.drawLine(mx + 4, my + 9, mx + 7, my + 14, white);
  }
  lcd.drawRGBBitmap(0, 0, screen.getBuffer(), 160, 128);
}
bool cityClock(tm &t) {
  time_t now = time(nullptr);
  if (now < 1700000000)
    return false;
  now += city.offset;
  gmtime_r(&now, &t);
  return true;
}
String temperature() { return hasWeather ? String(degrees) + " C" : "-- C"; }
void home() {
  tm now = {};
  bool valid = cityClock(now);
  for (int y = 0; y < 108; y++)
    screen.drawFastHLine(0, y, 160,
                         lcd.color565(13 + y / 4, 18 + y / 3, 52 + y / 2));
  screen.fillCircle(132, 67, 48, 0x2431);
  screen.fillCircle(130, 70, 43, 0x2BB0);
  screen.fillTriangle(0, 82, 52, 48, 132, 107, 0x41F1);
  screen.fillTriangle(0, 94, 105, 58, 160, 109, 0x19B0);
  screen.fillTriangle(46, 109, 159, 61, 159, 110, 0x1109);
  line(6, 5, "ATLAS", aqua);
  if (volume)
    line(55, 5, "USB", white);
  if (showMouse)
    line(84, 5, "HID", gold);
  line(115, 5, WiFi.isConnected() ? "WI-FI" : "OFF", dull);
  char buf[28] = "--:--";
  if (valid)
    strftime(buf, sizeof buf, "%H:%M", &now);
  txt(6, 23, buf, white, 2);
  if (valid)
    strftime(buf, sizeof buf, "%d.%m.%Y", &now);
  line(6, 46, valid ? String(buf) : String("ЖДЕМ NTP"), aqua);
  if (focusHome == 4)
    screen.drawRoundRect(2, 17, 75, 43, 6, aqua);
  screen.fillRoundRect(81, 18, 75, 42, 6, 0x1109);
  screen.fillCircle(94, 31, 6, gold);
  if (!hasWeather || sky > 0) {
    screen.fillCircle(99, 34, 5, dull);
    screen.fillRoundRect(88, 34, 17, 5, 2, white);
  }
  line(110, 29, temperature(), white);
  line(86, 46, clip(city.name, 11), aqua);
  if (focusHome == 5)
    screen.drawRoundRect(81, 18, 75, 42, 6, aqua);
  const char *names[] = {"МЕНЮ", "ФАЙЛЫ", "WI-FI", "СИСТЕМА"};
  for (int i = 1; i <= 3; i++) {
    int x = 4 + (i - 1) * 52;
    box(x, 70, 48, 32, focusHome == i);
    if (focusHome == i)
      screen.drawRoundRect(x, 70, 48, 32, 5, aqua);
    if (i == 1) {
      screen.fillRect(x + 17, 76, 8, 4, gold);
      screen.fillRoundRect(x + 17, 78, 15, 8, 2, gold);
    }
    if (i == 2) {
      for (int j = 0; j < 4; j++)
        screen.fillRect(x + 16 + 4 * j, 83 - 2 * j, 3, 3 + 2 * j, aqua);
    }
    if (i == 3) {
      for (int j = 0; j < 3; j++) {
        screen.drawFastHLine(x + 16, 76 + 4 * j, 16, pink);
        screen.fillCircle(x + 19 + (j % 2) * 9, 76 + 4 * j, 2, white);
      }
    }
    line(x + 24 - 3 * (i == 3 ? 7 : 5), 90, names[i], white);
  }
  screen.fillRect(0, 106, 160, 22, bg);
  screen.fillRoundRect(3, 108, 54, 18, 5, focusHome == 0 ? aqua : 0x29f0);
  for (int j = 0; j < 4; j++)
    screen.fillRect(9 + j % 2 * 5, 113 + j / 2 * 5, 4, 4,
                    focusHome == 0 ? bg : white);
  line(23, 114, names[0], focusHome == 0 ? bg : white);
  line(62, 114, usbApps ? clip(labels[0], 14) : String("ATLAS  ") + versionText,
       usbApps ? gold : dull);
}
void calendarPage() {
  tm now = {};
  if (!cityClock(now)) {
    line(6, 48, "НУЖЕН WI-FI / NTP", gold);
    return;
  }
  tm m = now;
  m.tm_mday = 1;
  m.tm_mon += monthShift;
  m.tm_isdst = 0;
  time_t stamp = mktime(&m);
  gmtime_r(&stamp, &m);
  char b[20];
  strftime(b, sizeof b, "<  %m / %Y  >", &m);
  line(37, 18, b, aqua);
  const char *days[] = {"ПН", "ВТ", "СР", "ЧТ", "ПТ", "СБ", "ВС"};
  for (int j = 0; j < 7; j++)
    line(8 + j * 22, 31, days[j], j > 4 ? gold : dull);
  int start = (m.tm_wday + 6) % 7;
  for (int d = 1; d <= 31; d++) {
    tm day = {};
    time_t value = stamp + (d - 1) * 86400;
    gmtime_r(&value, &day);
    if (day.tm_mon != m.tm_mon)
      break;
    int n = start + d - 1, x = 7 + n % 7 * 22, y = 44 + n / 7 * 12;
    bool today = !monthShift && d == now.tm_mday;
    if (today)
      screen.fillRoundRect(x - 2, y - 2, 18, 11, 3, aqua);
    line(x, y, String(d), today ? bg : white);
  }
}
String specialPage() {
  if (app == 14) {
    calendarPage();
    return "OK  СЕГОДНЯ";
  }
  if (app == 15) {
    if (choices.count) {
      for (int i = 0; i < choices.count; i++)
        row(i, idx,
            String(choices.list[i].name) + " " + choices.list[i].region);
      return "OK  ВЫБРАТЬ  MENU  НАЗАД";
    }
    line(5, 24, clip(city.name, 24), aqua);
    txt(6, 42, temperature(), white, 2);
    line(5, 68, weatherStatus, dull);
    line(5, 89, "OK  СМЕНИТЬ ГОРОД", gold);
    return ">  ОБНОВИТЬ";
  }
  line(5, 24, String("ATLAS ") + versionText, aqua);
  line(5, 42, "GitHub / Atlas-S3", dull);
  line(5, 62, releaseStatus, gold);
  line(5, 88, "УСТАНОВКА ЧЕРЕЗ USB", white);
  return "OK  ПРОВЕРИТЬ";
}
