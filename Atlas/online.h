#pragma once
#include <ArduinoJson.h>
#include <esp_http_client.h>
#include <esp_crt_bundle.h>
#include <time.h>
constexpr int versionNumber = 10400;
const char *versionText = "1.4.0";
struct City {
  char name[52], region[58];
  float lat, lon;
  int offset;
};
City city = {"Омск", "RU", 54.99f, 73.37f, 21600};
struct NetJob {
  int type, count, code, temp, condition, offset;
  char query[64], version[24];
  City place, list[5];
};
NetJob job = {}, choices = {};
QueueHandle_t finished;
bool fetching = false, needForecast = true, hasWeather = false;
String weatherStatus = "WI-FI", releaseStatus = "OK  ПРОВЕРИТЬ";
int degrees = 0, sky = 0, monthShift = 0;
uint32_t lastForecast = 0;
String urlText(const char *s) {
  String out;
  while (*s) {
    uint8_t b = *s++;
    char hex[4];
    snprintf(hex, sizeof hex, "%%%02X", b);
    out += hex;
  }
  return out;
}
struct Response {
  char data[6000];
  int used;
  bool overflow;
};
esp_err_t collectHttp(esp_http_client_event_t *e) {
  if (e->event_id == HTTP_EVENT_ON_DATA && e->data_len > 0) {
    auto *r = (Response *)e->user_data;
    if (e->data_len >= int(sizeof r->data) - r->used) {
      r->overflow = true;
      return ESP_FAIL;
    }
    memcpy(r->data + r->used, e->data, e->data_len);
    r->used += e->data_len;
    r->data[r->used] = 0;
  }
  return ESP_OK;
}
void fetchOnline() {
  String url;
  if (job.type == 1)
    url = "https://api.open-meteo.com/v1/forecast?latitude=" +
          String(job.place.lat, 4) + "&longitude=" + String(job.place.lon, 4) +
          "&current=temperature_2m,weather_code&timezone=auto";
  if (job.type == 2)
    url = "https://geocoding-api.open-meteo.com/v1/"
          "search?count=5&language=ru&name=" +
          urlText(job.query);
  if (job.type == 3)
    url = "https://raw.githubusercontent.com/Dm1tR0N/Atlas-S3/main/version.txt";
  Response *r = (Response *)ps_calloc(1, sizeof(Response));
  if (!r)
    return;
  esp_http_client_config_t cfg = {};
  cfg.url = url.c_str();
  cfg.crt_bundle_attach = esp_crt_bundle_attach;
  cfg.timeout_ms = 8500;
  cfg.event_handler = collectHttp;
  cfg.user_data = r;
  cfg.disable_auto_redirect = true;
  auto h = esp_http_client_init(&cfg);
  if (h) {
    auto err = esp_http_client_perform(h);
    int http = esp_http_client_get_status_code(h);
    esp_http_client_cleanup(h);
    Serial.printf("[HTTPS] job=%d http=%d err=%d\n", job.type, http, err);
    if (err == ESP_OK && http == 200 && !r->overflow) {
      if (job.type == 3) {
        int a, b, c;
        if (sscanf(r->data, "%3d.%2d.%2d", &a, &b, &c) == 3 && a >= 0 &&
            b >= 0 && c >= 0) {
          job.code = a * 10000 + b * 100 + c;
          snprintf(job.version, sizeof job.version, "%d.%d.%d", a, b, c);
        }
      } else {
        JsonDocument doc;
        if (!deserializeJson(doc, r->data)) {
          if (job.type == 1 && doc["current"]["temperature_2m"].is<float>() &&
              doc["utc_offset_seconds"].is<int>()) {
            job.temp = lroundf(doc["current"]["temperature_2m"].as<float>());
            job.condition = doc["current"]["weather_code"] | 0;
            job.offset = doc["utc_offset_seconds"].as<int>();
            job.code = 1;
          } else if (job.type == 2) {
            for (JsonObject obj : doc["results"].as<JsonArray>()) {
              if (job.count >= 5)
                break;
              City &c = job.list[job.count++];
              snprintf(c.name, sizeof c.name, "%s", obj["name"] | "");
              snprintf(c.region, sizeof c.region, "%s %s",
                       obj["country_code"] | "", obj["admin1"] | "");
              c.lat = obj["latitude"].as<float>();
              c.lon = obj["longitude"].as<float>();
              c.offset = 0;
            }
            job.code = 1;
          }
        }
      }
    }
  }
  free(r);
}
void webJob(void *) {
  fetchOnline();
  uint8_t done = 1;
  xQueueSend(finished, &done, portMAX_DELAY);
  vTaskDelete(nullptr);
}
void requestNet(int type, String q = "") {
  String &msg = type == 3 ? releaseStatus : weatherStatus;
  if (fetching) {
    msg = "ЗАНЯТО / ПОВТОРИ";
    return;
  }
  if (!WiFi.isConnected()) {
    msg = "НУЖЕН WI-FI";
    return;
  }
  if (time(nullptr) < 1700000000) {
    msg = "ЖДЕМ NTP";
    return;
  }
  job = {};
  job.type = type;
  job.place = city;
  snprintf(job.query, sizeof job.query, "%s", q.c_str());
  if (!finished)
    finished = xQueueCreate(1, 1);
  fetching = true;
  msg = "ЗАПРОС ...";
  if (!finished ||
      xTaskCreate(webJob, "https", 12288, nullptr, 1, nullptr) != pdPASS) {
    fetching = false;
    msg = "НЕТ ПАМЯТИ";
  }
}
void netStart() {
  if (prefs.getBytesLength("city") == sizeof city)
    prefs.getBytes("city", &city, sizeof city);
  WiFi.mode(WIFI_STA);
  WiFi.begin();
}
bool pollOnline() {
  static bool online = false;
  bool changed = false;
  uint8_t flag;
  if (finished && xQueueReceive(finished, &flag, 0)) {
    fetching = false;
    changed = true;
    if (job.type == 3)
      releaseStatus = !job.code                  ? "ОШИБКА HTTPS"
                      : job.code > versionNumber ? "ЕСТЬ " + String(job.version)
                                                 : String("ВЕРСИЯ АКТУАЛЬНА");
    else if (!job.code)
      weatherStatus = "ОШИБКА HTTPS";
    else if (job.type == 2) {
      choices = job;
      if (app == 15)
        idx = 0;
      weatherStatus = choices.count ? "ВЫБЕРИ ГОРОД" : "НЕ НАЙДЕНО";
    } else {
      hasWeather = true;
      degrees = job.temp;
      sky = job.condition;
      weatherStatus = "Open-Meteo";
      if (city.offset != job.offset) {
        city.offset = job.offset;
        prefs.putBytes("city", &city, sizeof city);
      }
    }
  }
  bool active = WiFi.isConnected();
  if (active != online) {
    online = active;
    changed = true;
    if (active) {
      configTime(0, 0, "pool.ntp.org", "time.google.com");
      needForecast = true;
    }
  }
  if (active && !fetching && !choices.count && time(nullptr) > 1700000000 &&
      (needForecast || millis() - lastForecast > 1800000)) {
    lastForecast = millis();
    needForecast = false;
    requestNet(1);
    changed = true;
  }
  return changed;
}
