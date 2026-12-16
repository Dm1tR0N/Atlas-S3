#include "desktop.h"
int cycle(int v, int d, int n) { return (v + d + n) % n; }
void edit(int m, String s) {
  mode = m;
  draft = s;
  key = layer = 0;
}
void keyboardKey(char k, int d) {
  if (k == 'h') {
    mode = 0;
    draft = "";
    return;
  }
  if (k == 'l' || k == 'r')
    key = cycle(key, d, 42);
  else if (k == 'n')
    key = key >= 36   ? (key - 36) * 2
          : key >= 24 ? 36 + (key - 24) / 2
                      : key + 12;
  else if (k == 'p')
    key = key >= 36 ? 24 + (key - 36) * 2 : key < 12 ? 36 + key / 2 : key - 12;
  else if (k == 'o') {
    if (key == 36)
      layer = layer == 0 ? 1 : 0;
    else if (key == 37)
      layer = 2;
    else if (key == 38)
      layer = 3;
    else if (key == 40) {
      int i = draft.length();
      if (i) {
        do {
          --i;
        } while (i && (draft[i] & 192) == 128);
        draft.remove(i);
      }
    } else if (key == 41) {
      if (mode == 1) {
        note = body = draft;
        scrollY = 0;
        prefs.putString("note", note);
      }
      if (mode == 2) {
        task[idx] = draft;
        prefs.putString(String(idx).c_str(), draft);
      }
      if (mode == 4)
        saveAlias(draft);
      if (mode == 5 && draft.length())
        requestNet(2, draft);
      if (mode == 3) {
        WiFi.begin(ssid.c_str(), draft.c_str());
        notice = "WI-FI ...";
        idx = 0;
      }
      mode = 0;
      draft = "";
    } else {
      String c = key == 39 ? " " : keyLabel(key);
      if (draft.length() + c.length() <= (mode == 1   ? 1000
                                          : mode == 3 ? 63
                                                      : 42))
        draft += c;
    }
  }
}
void action(char k) {
  if (panelSleep) {
    setStandby(false);
    return;
  }
  if (k == 's') {
    setStandby(true);
    return;
  }
  int d = k == 'l' || k == 'p' ? -1 : 1;
  bool ok = k == 'o';
  if (mode)
    keyboardKey(k, d);
  else if (app == 9 && bleInfo && k == 'h') {
    bleInfo = false;
    notice = "";
  } else if (k == 'h') {
    if (app == 15 && choices.count) {
      choices.count = 0;
      idx = 0;
      weatherStatus = "Open-Meteo";
      paint();
      return;
    }
    if (app == 15 && fetching && job.type == 2) {
      weatherStatus = "ЗАПРОС ...";
      paint();
      return;
    }
    app = (app >= 10 && app <= 12) ? backApp : (app == 13 ? 0 : 13);
    focusHome = 0;
    idx = 0;
  } else if (app == 13) {
    if (!ok)
      focusHome = cycle(focusHome, d, 6);
    else if (!focusHome) {
      app = 0;
      menu = usbApps ? 9 : 0;
    } else if (focusHome >= 4) {
      app = focusHome == 4 ? 14 : 15;
      idx = 0;
      monthShift = 0;
    } else {
      app = 0;
      menu = focusHome == 1 ? 4 : focusHome == 2 ? 7 : 5;
      action('o');
      return;
    }
  } else if (app == 6) {
    if (!ok)
      idx = cycle(idx, d, 3);
    else {
      app = idx == 0 ? 16 : idx == 1 ? 15 : 14;
      idx = 0;
      monthShift = 0;
      if (app == 16)
        requestNet(3);
    }
  } else if (app == 14) {
    monthShift = ok ? 0 : constrain(monthShift + d, -120, 120);
  } else if (app == 15) {
    if (choices.count) {
      if (ok) {
        city = choices.list[idx];
        prefs.putBytes("city", &city, sizeof city);
        hasWeather = false;
        choices.count = 0;
        idx = 0;
        needForecast = true;
        weatherStatus = "...";
      } else
        idx = cycle(idx, d, choices.count);
    } else if (ok && !fetching)
      edit(5, "");
    else if (k == 'r')
      requestNet(1);
  } else if (app == 16) {
    if (ok)
      requestNet(3);
  } else if (!app) {
    if (!ok)
      menu = cycle(menu, (k == 'p' || k == 'n') ? 3 * d : d, 9 + extra);
    else if (menu >= 9)
      openFile(apps[menu - 9]);
    else {
      app = menu + 1;
      idx = 0;
      notice = "";
      if (app == 7) {
        body = note;
        scrollY = 0;
      }
      if (app == 8) {
        if (radio) {
          web.stop();
          WiFi.softAPdisconnect(true);
          radio = false;
        }
        WiFi.mode(WIFI_STA);
        if (WiFi.scanComplete() != -1)
          WiFi.scanNetworks(true);
      }
      if (app == 9)
        scanBLE();
    }
  } else if (app == 1) {
    if (ok)
      calc(pad[idx]);
    else
      idx = cycle(idx, d * ((k == 'p' || k == 'n') ? 4 : 1), 20);
  } else if (app == 2) {
    if (k == 'r')
      edit(2, task[idx]);
    else if (ok) {
      done ^= 1 << idx;
      prefs.putUInt("done", done);
    } else
      idx = cycle(idx, d, 8);
  } else if (app == 3) {
    if (ok) {
      elapsed = durationMs();
      started = millis();
      running = !running;
    }
    if (k == 'l') {
      running = false;
      elapsed = 0;
    }
  } else if (app == 4 && ok) {
    if (radio) {
      web.stop();
      WiFi.softAPdisconnect(true);
      radio = false;
    } else {
      WiFi.mode(WIFI_AP);
      radio = WiFi.softAP("WorkS3", pass.c_str());
      if (radio)
        web.begin();
    }
  } else if (app == 5 && volume) {
    if (!ok)
      cursor = cycle(cursor, d, countFiles);
    else if (!cursor) {
      if (folder == "/usb") {
        releaseDrive();
        discover();
        usbStatus = "USB EJECTED";
      } else {
        folder.remove(folder.lastIndexOf('/'));
        scanFolder();
      }
    } else if (files[cursor].startsWith("/")) {
      folder += files[cursor];
      scanFolder();
    } else
      openFile(folder + "/" + files[cursor]);
  } else if (app == 8) {
    int n = WiFi.scanComplete();
    if (!ok)
      idx = cycle(idx, d, max(n, 0) + 1);
    else if (!idx) {
      if (WiFi.isConnected()) {
        WiFi.disconnect();
        notice = "OFF";
      } else if (n != -1)
        WiFi.scanNetworks(true);
    } else if (idx <= n) {
      ssid = WiFi.SSID(idx - 1);
      edit(3, "");
    }
  } else if (app == 9) {
    int n = bleCount();
    notice = "";
    if (ok) {
      if (idx && peer && peer->isConnected())
        notice = "СНАЧАЛА ОТКЛЮЧИ";
      else
        connectBLE();
    } else if (idx && idx <= n && k == 'l')
      edit(4, nearby[idx - 1].alias);
    else if (idx && k == 'r')
      bleInfo = !bleInfo;
    else if (k == 'n' || k == 'p')
      idx = cycle(idx, d, n + 1);
    if (!idx)
      bleInfo = false;
  } else if (app == 7 || app == 10) {
    if (app == 7 && ok)
      edit(1, note);
    else if (app == 10 && imageView && pages && volume) {
      if (ok)
        zoom = 4 - zoom;
      else if (zoom == 1) {
        page += d;
        panX = panY = 0;
      } else if (k == 'l' || k == 'r')
        panX += d * 70;
      else
        panY += d * 50;
      imageView = pageRead();
    } else if (!ok)
      scrollY = constrain(scrollY + d * ((k == 'l' || k == 'r') ? 9 : 1), 0,
                          max(rows - 10, 0));
  } else if (app == 11 && ok && (volume || opened == "rom/Primes.py")) {
    Buffer b;
    app = 10;
    if (opened == "rom/Primes.py")
      python(bundled);
    else if (b.read(opened, 16384))
      python((char *)b.p +
             (b.len >= 3 && !memcmp(b.p, "\xef\xbb\xbf", 3) ? 3 : 0));
    else
      body = "PY / MAX 16 KB";
  } else if (app == 12 && k == 'r' && volume) {
    app = 10;
    body = "UPDATE ...";
    paint();
    upgrade();
  }
  paint();
}
#include "pointer.h"
#include "mouse.h"

#include "boot.h"
void loop() {
  pollKeys();
  Pointer::poll();
  static uint32_t lastHome = 0;
  bool update = pollOnline();
  if (!mode && !panelSleep &&
      ((app == 13 && millis() - lastHome >= 10000) ||
       (update && (app >= 13 || app == 6)))) {
    lastHome = millis();
    paint();
  }
  bool had = volume != nullptr;
  if (pollUSB()) {
    if (had != (volume != nullptr)) {
      discover();
      if (!volume && app >= 10 && app <= 12)
        app = 5;
    }
    paint();
  }
  char m;
  if (mouseQ && xQueueReceive(mouseQ, &m, 0) &&
      ((app != 12 && app != 11) || m == 'h'))
    action(m);
  if (radio)
    web.handleClient();
  static uint32_t last = 0, press = 0;
  if (!digitalRead(0)) {
    if (!press)
      press = millis();
  } else if (press) {
    uint32_t t = millis() - press;
    press = 0;
    if (t > 35)
      action(t > 1800 ? 'h' : t > 450 ? 'o' : 'n');
  }
  if (millis() - last > (panelSleep ? 110 : 600)) {
    last = millis();
    if (panelSleep) {
      int n = last / 110;
      screen.fillScreen(0);
      txt(abs(n % 192 - 96), abs(n % 218 - 109), "ATLAS", tones[n / 90 % 6], 2);
      lcd.drawRGBBitmap(0, 0, screen.getBuffer(), 160, 128);
    } else if (!mode && ((running && app == 3) || app == 8 || app == 9))
      paint();
  }
  delay(4);
}
