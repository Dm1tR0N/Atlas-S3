#pragma once
#include <driver/rtc_io.h>
bool keysOn = false, panelSleep = false;
void setStandby(bool asleep) {
  panelSleep = asleep;
  if (asleep)
    lcd.fillScreen(0x0000);
  else
    paint();
}
void startKeys() {
  pinMode(6, INPUT);
  pinMode(7, INPUT);
  analogReadResolution(12);
  keysOn = true;
  for (int p = 4; p <= 5; p++) {
    auto g = (gpio_num_t)p;
    analogRead(p);
    gpio_set_direction(g, GPIO_MODE_INPUT);
    gpio_set_pull_mode(g, GPIO_FLOATING);
    rtc_gpio_pulldown_dis(g);
    if (rtc_gpio_pullup_dis(g) != ESP_OK)
      keysOn = false;
  }
}
void drawKeys() {
  line(5, 20, "СТРЕЛКИ   ВЫБОР", white);
  line(5, 35, "OK        ВВОД", white);
  line(5, 50, "MENU      ДОМОЙ", white);
  line(5, 65, "STANDBY   ЭКРАН", white);
  line(5, 84, "BOOT: ВКЛ / ВЫКЛ", dull);
  line(5, 99, keysOn ? "HUMAX ВКЛ" : "HUMAX ВЫКЛ", gold);
}
// Only sink current through an open drain. Both leads float between scans.
void selectPair(int adc, int ret) {
  gpio_set_level((gpio_num_t)ret, 0);
  gpio_set_direction((gpio_num_t)ret, GPIO_MODE_OUTPUT_OD);
  rtc_gpio_pullup_en((gpio_num_t)adc);
}
int finishPair(int adc, int ret) {
  int a[11];
  analogRead(adc);
  for (int i = 0; i < 11; i++) {
    int x = analogRead(adc), j = i;
    while (j && a[j - 1] > x) {
      a[j] = a[j - 1];
      j--;
    }
    a[j] = x;
    delayMicroseconds(120);
  }
  rtc_gpio_pullup_dis((gpio_num_t)adc);
  gpio_set_direction((gpio_num_t)ret, GPIO_MODE_INPUT);
  return a[5];
}
char classify(int x, int y) {
  static int prev = 0, fall = 0;
  static bool standby = false;
  if (x > 575 && y > 800 && prev > 800 && y < 1250) {
    fall = max(0, fall + prev - y);
    if (fall >= 60 && y < 1185)
      standby = true;
    if (y > prev + 7)
      standby = false;
  } else {
    standby = false;
    fall = 0;
  }
  prev = y;
  if (y < 90)
    return 'o';
  if (y >= 145 && y <= 370)
    return 'h';
  if (x < 55)
    return 'n';
  if (x >= 130 && x < 240)
    return 'l';
  if (x >= 240 && x <= 345)
    return 'p';
  if (x >= 365 && x < 520)
    return 'r';
  if (x >= 575)
    return standby && y < 1195 ? 's' : '-';
  return '?';
}
// Keep both resistor ladders on a fixed cadence, independent of SPI and USB.
QueueHandle_t panelQ;
void panelWorker(void *) {
  char candidate = '?', held = 0;
  bool armed = false;
  unsigned samples = 0;
  uint32_t next = 0, report = 0;
  for (;;) {
    selectPair(5, 6);
    delay(16);
    int x = finishPair(5, 6);
    selectPair(4, 7);
    delay(16);
    int y = finishPair(4, 7);
    uint32_t now = millis();
    char c = classify(x, y);
    if (now - report > 3000) {
      Serial.printf("[PANEL] %d %d %c\n", x, y, c);
      report = now;
    }
    if (c != candidate) {
      candidate = c;
      samples = 0;
    }
    ++samples;
    if (c == '-' && samples >= 2) {
      armed = true;
      held = 0;
    }
    if (c != '-' && c != '?' && samples >= (c == 's' ? 6 : 3)) {
      const bool repeat =
          held == c && strchr("pnlr", c) && int32_t(now - next) >= 0;
      if (armed || repeat) {
        next = now + (armed ? 550 : 180);
        armed = false;
        held = c;
        xQueueSend(panelQ, &c, 0);
      }
    }
    delay(4);
  }
}
void launchPanel() {
  panelQ = xQueueCreate(4, 1);
  if (keysOn && panelQ)
    keysOn = xTaskCreatePinnedToCore(panelWorker, "panel", 4096, nullptr, 3,
                                     nullptr, 1) == pdPASS;
}
void pollKeys() {
  char k;
  if (panelQ && xQueueReceive(panelQ, &k, 0)) {
    Serial.printf("[PANEL] key=%c app=%u\n", k, app);
    action(k);
  }
}
