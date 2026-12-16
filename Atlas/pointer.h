void usbReport(uint8_t *b, int n) {
  static int last = 0;
  if (n < 3) {
    last = 0;
    if (showMouse) {
      showMouse = false;
      paint();
    }
    return;
  }
  int click = b[0] & ~last;
  last = b[0];
  int dx = int8_t(b[1]), dy = int8_t(b[2]), wheel = n > 3 ? int8_t(b[3]) : 0;
  bool move = dx || dy || !showMouse;
  showMouse = true;
  mx = constrain(mx + dx, 0, 159);
  my = constrain(my + dy, 0, 127);
  if (panelSleep) {
    if (move || click)
      setStandby(false);
    return;
  }
  if (click & 2) {
    action('h');
    return;
  }
  if (app == 11 || app == 12) {
    if (move)
      paint();
    return;
  }
  if (wheel && !app) {
    int count = (14 + extra) / 6;
    menu = 6 * cycle(menu / 6, wheel > 0 ? -1 : 1, count);
    paint();
    return;
  }
  if (wheel) {
    action(wheel > 0 ? 'p' : 'n');
    return;
  }
  if (!move && !(click & 1))
    return;
  bool hit = false;
  if (mode) {
    if (mx >= 2 && mx < 158 && my >= 49 && my < 123) {
      key =
          my >= 106 ? 36 + (mx - 2) / 26 : (my - 49) / 19 * 12 + (mx - 2) / 13;
      hit = true;
    }
  } else if (app == 13) {
    if (my >= 106 && mx < 59) {
      focusHome = 0;
      hit = true;
    } else if (my >= 106 && usbApps && (click & 1)) {
      menu = 9;
      app = 0;
      action('o');
      return;
    } else if (my >= 68 && my <= 103) {
      focusHome = 1 + min(2, mx / 52);
      hit = true;
    } else if (my >= 17 && my < 61) {
      focusHome = mx < 80 ? 4 : 5;
      hit = true;
    }
  } else if (!app) {
    if (my >= 18 && my < 110) {
      int i = menu / 6 * 6 + (my - 18) / 46 * 3 + min(mx / 52, 2);
      if (i < 9 + extra) {
        menu = i;
        hit = true;
      }
    } else if (my < 16 && (click & 1)) {
      int pages = (14 + extra) / 6;
      menu = 6 * cycle(menu / 6, mx < 32 ? -1 : 1, pages);
      paint();
      return;
    }
  } else if (app == 1) {
    if (my >= 30 && my < 125) {
      idx = (my - 30) / 19 * 4 + min(mx / 39, 3);
      hit = true;
    }
  } else if (app == 6 || app == 2 || app == 5 || app == 8 || app == 9 ||
             (app == 15 && choices.count)) {
    if (app == 9 && bleInfo) {
      if (click & 1)
        action(my >= 94 ? 'r' : 'o');
      else
        paint();
      return;
    }
    if (my >= 18 && my < 108) {
      int total = app == 6   ? 3
                  : app == 2 ? 8
                  : app == 5 ? countFiles
                  : app == 8 ? max(int(WiFi.scanComplete()), 0) + 1
                  : app == 9 ? bleCount() + 1
                             : choices.count;
      unsigned &cur = app == 5 ? cursor : idx;
      int i = cur / 6 * 6 + (my - 18) / 15;
      if (i < total) {
        cur = i;
        hit = true;
      }
    }
    if ((click & 1) && my >= 110 && (app == 2 || app == 9)) {
      action(app == 2 || mx > 80 ? 'r' : 'l');
      return;
    }
  } else if (app == 14 && my < 39 && (click & 1)) {
    action(mx < 80 ? 'l' : 'r');
    return;
  } else
    hit = true;
  if ((click & 1) && hit)
    action('o');
  else
    paint();
}
