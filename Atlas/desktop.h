#include "apps.h"
const uint16_t tones[] = {0x6EFA, 0xFBD3, 0xFE4A, 0xA4DF, 0x64FF, 0x5EF3};
int offsetChar(const String &s, int i) {
  if (i >= s.length())
    return i;
  do {
    i++;
  } while (i < s.length() && (s[i] & 192) == 128);
  return i;
}
String clip(const String &s, int n) {
  int i = 0;
  while (n-- && i < s.length())
    i = offsetChar(s, i);
  return s.substring(0, i);
}
String tailText(String s, int n) {
  int i = s.length();
  while (n-- && i) {
    do {
      --i;
    } while (i && (s[i] & 192) == 128);
  }
  return s.substring(i);
}
void box(int x, int y, int w, int h, bool on) {
  screen.fillRoundRect(x, y, w, h, 4, on ? 0x29F0 : 0x1108);
}
void tile(int id, int x, int y) {
  bool on = menu == id;
  uint16_t c = tones[id % 6];
  box(x, y, 49, 42, on);
  if (on)
    screen.drawRoundRect(x, y, 49, 42, 5, c);
  x += 24;
  y += 15;
  screen.fillRoundRect(x - 11, y - 10, 23, 21, 5, c);
  if (id == 4) {
    screen.fillRect(x - 8, y - 4, 17, 10, bg);
    screen.fillRect(x - 8, y - 6, 7, 3, bg);
  } else if (id == 2) {
    screen.drawCircle(x, y, 7, bg);
    screen.drawFastVLine(x, y - 5, 6, bg);
    screen.drawLine(x, y, x + 4, y + 2, bg);
  } else if (id == 7) {
    for (int i = 1; i <= 3; i++)
      screen.drawCircle(x, y + 5, i * 3, bg);
    screen.fillRect(x - 10, y + 6, 21, 5, c);
  } else if (id == 1 || id == 6) {
    for (int j = -4; j <= 4; j += 4)
      screen.drawFastHLine(x - 6, y + j, j == 4 ? 8 : 13, bg);
  } else
    txt(x - 5, y - 7,
        id >= 9   ? "P"
        : id == 0 ? "+"
        : id == 3 ? "@"
        : id == 5 ? "*"
                  : "B",
        bg, 2);
  String s = clip(id >= 9 ? labels[id - 9] : String(titles[id + 1]), 7);
  int chars = 0;
  for (int i = 0; i < s.length(); i = offsetChar(s, i))
    chars++;
  line(x - 3 * chars, y + 15, s, on ? white : dull);
}
String keyLabel(int i) {
  if (i >= 36) {
    const char *fn[] = {"Aa", "RU", "#+", "SPACE", "DEL", "SAVE"};
    return fn[i - 36];
  }
  String s = layer == 0   ? "qwertyuiop01asdfghjkl234zxcvbnm56789"
             : layer == 1 ? "QWERTYUIOP01ASDFGHJKL234ZXCVBNM56789"
             : layer == 2 ? "éöóêåíãøùçõúôûâàïğîëäæı¸ÿ÷ñìèòüáş.,?"
                          : "!@#$%^&*()_+-=[]{};:'\",.<>/?\\|~" +
                                String(char(96)) + "vbnm";
  int a = 0;
  while (i--)
    a = offsetChar(s, a);
  return s.substring(a, offsetChar(s, a));
}
void keyboard() {
  line(5, 20,
       clip(mode == 5   ? String("ÃÎĞÎÄ")
            : mode == 4 ? String("ÈÌß BLE")
            : mode == 3 ? ssid
            : mode == 1 ? String("ÇÀÌÅÒÊÀ")
                        : String("ÇÀÄÀ×À"),
            17),
       gold);
  line(117, 20,
       layer == 0   ? "abc"
       : layer == 1 ? "ABC"
       : layer == 2 ? "RU"
                    : "#+",
       aqua);
  String s = tailText(draft, 23);
  if (mode == 3)
    for (int i = 0; i < s.length(); i++)
      s.setCharAt(i, '*');
  line(5, 34, s + "_", white);
  for (int i = 0; i < 42; i++) {
    int x = i < 36 ? 2 + i % 12 * 13 : 2 + i % 6 * 26,
        y = i < 36 ? 49 + i / 12 * 19 : 106;
    box(x, y, i < 36 ? 12 : 25, 17, key == i);
    if (key == i)
      screen.fillRoundRect(x, y, i < 36 ? 12 : 25, 17, 3, aqua);
    line(x + (i < 36 ? 3 : 1), y + 5, i == 39 ? "SPC" : keyLabel(i),
         key == i ? bg : white);
  }
}
void row(int i, int cur, String s) {
  int y = 18 + (i % 6) * 15;
  box(3, y, 154, 14, i == cur);
  line(7, y + 3, clip(s, 24), i == cur ? aqua : white);
}
void showText() {
  rows = 0;
  int a = 0;
  while (a < body.length()) {
    int b = a;
    for (int j = 0; j < 25 && b < body.length() && body[b] != '\n'; j++)
      b = offsetChar(body, b);
    if (rows >= scrollY && rows < scrollY + 10)
      line(4, 17 + (rows - scrollY) * 10, body.substring(a, b), white);
    a = b + (b < body.length() && body[b] == '\n');
    rows++;
  }
}
#include "shell.h"
void paint() {
  if (panelSleep)
    return;
  if (app == 13 && !mode) {
    home();
    present();
    return;
  }
  screen.fillScreen(bg);
  line(5, 4,
       app ? clip(app == 10 ? viewTitle : String(titles[app]), 15)
           : String("<  ") + String(menu / 6 + 1) + "/" +
                 String((14 + extra) / 6) + "  >",
       white);
  if (volume)
    line(96, 4, "USB", aqua);
  if (WiFi.status() == WL_CONNECTED)
    line(122, 4, "W", gold);
  if (peer && peer->isConnected())
    line(139, 4, "BT", aqua);
  String hint = "MENU  ÄÎÌÎÉ";
  if (mode)
    keyboard();
  else if (app >= 14)
    hint = specialPage();
  else if (!app) {
    for (int i = 0; i < 6; i++) {
      int id = menu / 6 * 6 + i;
      if (id < 9 + extra)
        tile(id, 4 + i % 3 * 52, 18 + i / 3 * 46);
    }
    hint = menu >= 9 ? String(menu - 9 < usbApps ? "USB / " : "ROM / ") +
                           labels[menu - 9]
           : volume  ? "USB   " + String(usbApps) + " APPS"
                     : "OK  ÎÒÊĞÛÒÜ";
  } else if (app == 1) {
    line(6, 18, num, gold);
    for (int i = 0; i < 20; i++) {
      int x = 4 + i % 4 * 39, y = 30 + i / 4 * 19;
      box(x, y, 36, 17, idx == i);
      line(x + 14, y + 4, String(pad[i]), idx == i ? aqua : white);
    }
    hint = "";
  } else if (app == 2) {
    for (int i = idx / 6 * 6; i < 8 && i < idx / 6 * 6 + 6; i++)
      row(i, idx,
          String(done & (1 << i) ? "[X] " : "[ ] ") +
              (task[i].length() ? task[i] : String(i + 1)));
    hint = "OK  ÃÎÒÎÂÎ   >  ÏĞÀÂÊÀ";
  } else if (app == 3) {
    uint32_t t = durationMs() / 1000;
    char b[25];
    snprintf(b, sizeof b, "%02lu:%02lu:%02lu", t / 3600, t / 60 % 60, t % 60);
    txt(26, 51, b, aqua, 2);
    hint = "OK ÑÒÀĞÒ / ÏÀÓÇÀ  < ÑÁĞÎÑ";
  } else if (app == 4) {
    line(5, 35, radio ? "WorkS3" : "WI-FI AP OFF", aqua);
    if (radio) {
      line(5, 55, pass, white);
      line(5, 75, WiFi.softAPIP().toString(), gold);
    }
    hint = "OK  ON / OFF";
  } else if (app == 5) {
    if (!volume)
      line(4, 50, usbStatus, gold);
    else
      for (int i = cursor / 6 * 6; i < countFiles && i < cursor / 6 * 6 + 6;
           i++)
        row(i, cursor, files[i]);
    hint = volume ? files[cursor] : "FAT32";
  } else if (app == 6) {
    row(0, idx, "ÎÁÍÎÂËÅÍÈß / GitHub");
    row(1, idx, "ÃÎĞÎÄ / ÏÎÃÎÄÀ");
    row(2, idx, "ÊÀËÅÍÄÀĞÜ");
    line(6, 76, String("ATLAS  ") + versionText, aqua);
    line(6, 94, "RAM " + String(ESP.getFreeHeap() / 1024) + " K", dull);
  } else if (app == 7) {
    showText();
    hint = "OK  ÏĞÀÂÊÀ";
  } else if (app == 9) {
    int n = bleCount();
    bool linked = peer && peer->isConnected();
    bool busy = finder && finder->isScanning();
    if (idx > n)
      idx = 0;
    if (bleInfo && idx) {
      auto &it = nearby[idx - 1];
      line(5, 20, clip(it.label(), 24), aqua);
      line(5, 36, clip(it.name.length() ? it.name : it.kind, 24), white);
      line(5, 52, it.address, dull);
      line(5, 68, String(it.signal) + " dBm", gold);
      line(5, 84, it.dev->isConnectable() ? "ÄÎÑÒÓÏÍÎ" : "ÒÎËÜÊÎ ÂÅÙÀÍÈÅ",
           white);
      line(5, 100, "< ÈÌß     > ÑÏÈÑÎÊ", aqua);
    } else {
      for (int i = idx / 6 * 6; i <= n && i < idx / 6 * 6 + 6; i++) {
        if (!i) {
          row(0, idx,
              busy     ? "ÏÎÈÑÊ ..."
              : linked ? "ÎÒÊËŞ×ÈÒÜ"
                       : "ÏÎÂÒÎĞÈÒÜ ÏÎÈÑÊ");
          continue;
        }
        auto &it = nearby[i - 1];
        row(i, idx, clip(String(it.appeared ? "+ " : "") + it.label(), 18));
        line(126, 21 + (i % 6) * 15, String(it.signal),
             it.signal >= -65 ? aqua : dull);
      }
    }
    hint = notice.length() ? notice
           : busy          ? String("BLE / 7 ÑÅÊ")
           : idx ? String(bleInfo ? "MENU  ÍÀÇÀÄ" : "< ÈÌß    > ÄÅÒÀËÈ")
           : previousCount >= 0
               ? "ÍÎÂÛÕ + " + String(newCount) + " / " + String(n)
               : "ÍÀÉÄÅÍÎ " + String(n) + "   dBm";
  } else if (app == 8) {
    int n = WiFi.scanComplete();
    for (int i = idx / 6 * 6; i <= max(n, 0) && i < idx / 6 * 6 + 6; i++) {
      if (!i)
        row(0, idx,
            WiFi.isConnected() ? "ÎÒÊËŞ×ÈÒÜ"
            : n == -1          ? "ÏÎÈÑÊ ..."
                               : "ÏÎÈÑÊ");
      else
        row(i, idx, String(WiFi.RSSI(i - 1)) + " " + WiFi.SSID(i - 1));
    }
    hint = WiFi.isConnected() ? WiFi.localIP().toString() : notice;
  } else if (app == 10) {
    if (imageView) {
      screen.drawRGBBitmap(0, 15, pixels, 160, 100);
      hint = pages ? String(page + 1) + "/" + String(pages) + "    OK ZOOM"
                   : "MENU  ÍÀÇÀÄ";
    } else
      showText();
  } else {
    line(5, 30, viewTitle, aqua);
    line(5, 52, "ÄÎÂÅĞßÅØÜ ÔÀÉËÓ?", white);
    line(5, 75, app == 11 ? "OK  ÇÀÏÓÑÒÈÒÜ PY" : "RIGHT  ÓÑÒÀÍÎÂÈÒÜ", gold);
    hint = "MENU  ÎÒÌÅÍÀ";
  }
  if (hint.length() && !mode)
    line(5, 118, clip(hint, 25), dull);
  present();
}
