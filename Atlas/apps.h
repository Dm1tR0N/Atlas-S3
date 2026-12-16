String apps[24], labels[24], note, ssid, draft, notice;
int extra = 0, mode = 0, key = 0, layer = 0, backApp = 0, rows = 0;
const char *titles[] = {"ATLAS",  "СЧЕТ",      "ДЕЛА",    "ТАЙМЕР", "ПУЛЬТ",
                        "ФАЙЛЫ",  "СИСТЕМА",   "ЗАМЕТКА", "WI-FI",  "BLE",
                        "ОБЗОР",  "ЗАПУСК",    "UPDATE",  "ATLAS",  "КАЛЕНДАРЬ",
                        "ПОГОДА", "ОБНОВЛЕНИЯ"};
const char bundled[] = R"PY(# Atlas 1: Primes
for x in range(2, 101):
    for i in range(2, x):
        if x % i == 0:
            break
    else:
        print(x)
)PY";
int usbApps = 0;
void discover() {
  extra = usbApps = 0;
  bool primes = false, archive = false;
  if (volume) {
    String dirs[40] = {"/usb", "/usb/APPS"};
    int paths = 2, inspected = 0, scripts = 0;
    for (int i = 0; i < paths && extra < 23 && inspected < 2000; i++) {
      String path = dirs[i];
      DIR *d = opendir(path.c_str());
      if (!d)
        continue;
      while (extra < 23 && inspected++ < 2000) {
        auto e = readdir(d);
        if (!e)
          break;
        String name = e->d_name;
        if (name.startsWith("."))
          continue;
        String p = path + "/" + name;
        if (e->d_type == DT_DIR) {
          if (paths < 40 && !p.equalsIgnoreCase("/usb/APPS") &&
              p.length() < 190)
            dirs[paths++] = p;
          continue;
        }
        if (name.equalsIgnoreCase("Atlas-USB.zip"))
          archive = true;
        if (suffix(name) != "py")
          continue;
        ++scripts;
        Buffer b;
        if (!b.read(p, 16384))
          continue;
        const char *src = (char *)b.p;
        if (b.len >= 3 && !memcmp(src, "\xef\xbb\xbf", 3))
          src += 3;
        String header = String(src).substring(0, 80);
        int end = header.indexOf('\n');
        if (end >= 0)
          header.remove(end);
        header.trim();
        if (!header.startsWith("# Atlas 1:"))
          continue;
        header.remove(0, 10);
        header.trim();
        if (header.equalsIgnoreCase("Primes"))
          primes = true;
        apps[extra] = p;
        labels[extra++] = header.length() ? header : name;
      }
      closedir(d);
    }
    Serial.printf("[ATLAS] paths=%d py=%d zip=%d\n", paths, scripts, archive);
  }
  usbApps = extra;
  if (!primes) {
    apps[extra] = "rom/Primes.py";
    labels[extra++] = "Primes";
  }
  menu = usbApps ? 9 : 4;
  Serial.printf("[ATLAS] usbApps=%d builtin=%d\n", usbApps, !primes);
}
void openFile(String p) {
  backApp = app;
  app = 10;
  body = "";
  opened = p;
  viewTitle = leaf(p);
  scrollY = pages = page = panX = panY = 0;
  zoom = 1;
  imageView = false;
  String ex = suffix(p);
  if (ex == "py") {
    app = 11;
    return;
  }
  if (viewTitle.equalsIgnoreCase("Atlas.bin")) {
    app = 12;
    return;
  }
  if (ex == "pdf" || ex == "doc" || ex == "xls" || ex == "ppt" ||
      ex == "xlsx" || ex == "pptx" || ex == "docx") {
    opened = p + ".atp";
    if ((imageView = pageRead()))
      return;
    opened = p;
    if (ex.endsWith("x"))
      office(p, ex);
    else
      body =
          "НА ПК ПЕРЕТАЩИ PDF\nНА AtlasKit / Pages.cmd\nСКОПИРУЙ .ATP НА USB";
  } else if (ex == "atp")
    imageView = pageRead();
  else if (ex == "jpeg" || ex == "jpg" || ex == "png" || ex == "bmp")
    imageView = imageFile(p, ex);
  else if (ex == "txt" || ex == "csv" || ex == "json" || ex == "log" ||
           ex == "md" || ex == "ini" || ex == "xml") {
    Buffer b;
    if (b.read(p, 46000, true))
      body = (char *)b.p;
  }
  if (!imageView && !body.length())
    body = "ФАЙЛ НЕ ПРОЧИТАН";
}
void upgrade() {
  Buffer sha;
  if (!sha.read(opened + ".sha256", 80)) {
    body = "НЕТ SHA256";
    return;
  }
  String want = (char *)sha.p;
  want.trim();
  want.toLowerCase();
  FILE *f = fopen(opened.c_str(), "rb");
  if (!f)
    return;
  fseek(f, 0, SEEK_END);
  long n = ftell(f);
  rewind(f);
  bool ok =
      n > 100000 && n <= 0x330000 && want.length() == 64 && Update.begin(n);
  uint8_t chunk[2048], out[32];
  mbedtls_sha256_context ctx;
  mbedtls_sha256_init(&ctx);
  mbedtls_sha256_starts(&ctx, 0);
  while (ok && n > 0) {
    size_t z = fread(chunk, 1, min(n, 2048L), f);
    ok = z && Update.write(chunk, z) == z;
    mbedtls_sha256_update(&ctx, chunk, z);
    n -= z;
    delay(1);
  }
  fclose(f);
  mbedtls_sha256_finish(&ctx, out);
  mbedtls_sha256_free(&ctx);
  char actual[65];
  for (int i = 0; i < 32; i++)
    sprintf(actual + 2 * i, "%02x", out[i]);
  if (ok && want == actual && Update.end()) {
    releaseDrive();
    ESP.restart();
  }
  Update.abort();
  body = "UPDATE ERROR";
}
NimBLEClient *peer = nullptr;
NimBLEScan *finder = nullptr;
QueueHandle_t mouseQ;
void mouseData(uint8_t *b, size_t n) {
  if (n < 3)
    return;
  static int x = 0, y = 0, last = 0;
  x += int8_t(b[1]);
  y += int8_t(b[2]);
  char k = (b[0] & ~last & 1)   ? 'o'
           : (b[0] & ~last & 2) ? 'h'
           : abs(x) > 24        ? (x > 0 ? 'r' : 'l')
           : abs(y) > 24        ? (y > 0 ? 'n' : 'p')
                                : 0;
  last = b[0];
  if (k) {
    x = y = 0;
    if (mouseQ)
      xQueueSend(mouseQ, &k, 0);
  }
}
struct BleItem {
  const NimBLEAdvertisedDevice *dev;
  String name, alias, kind, address, key;
  int signal, score;
  bool appeared = false;
  String label() const {
    if (alias.length())
      return alias;
    if (name.length())
      return name;
    return kind + " " + address.substring(12, 14) + address.substring(15);
  }
};
BleItem nearby[32];
bool bleInfo = false;
int found = -1;
String previousBLE[32];
int previousCount = -1, newCount = 0;
String companyHint(const NimBLEAdvertisedDevice *d) {
  if (!d->haveManufacturerData())
    return "";
  auto bytes = d->getManufacturerData();
  if (bytes.size() < 2)
    return "";
  uint16_t code = uint8_t(bytes[0]) | (uint16_t(uint8_t(bytes[1])) << 8);
  switch (code) {
  case 0x004c:
    return "Apple";
  case 0x0006:
    return "Microsoft";
  case 0x0075:
    return "Samsung";
  case 0x00e0:
    return "Google";
  case 0x0157:
    return "Huawei";
  case 0x038f:
    return "Xiaomi";
  default:
    return "";
  }
}
String deviceKind(const NimBLEAdvertisedDevice *d) {
  if (d->haveAppearance()) {
    int a = d->getAppearance();
    if (a == 0x3c2)
      return "МЫШЬ";
    if (a == 0x3c1)
      return "КЛАВИАТУРА";
    if (a == 0x3c4)
      return "ГЕЙМПАД";
    if (a / 64 == 1)
      return "ТЕЛЕФОН";
    if (a / 64 == 2)
      return "КОМПЬЮТЕР";
    if (a / 64 == 3)
      return "ЧАСЫ";
    if (a / 64 == 15)
      return "ВВОД HID";
  }
  if (d->isAdvertisingService(NimBLEUUID((uint16_t)0x1812)))
    return "ВВОД HID";
  if (d->isAdvertisingService(NimBLEUUID((uint16_t)0x180d)))
    return "ПУЛЬСОМЕТР";
  String company = companyHint(d);
  if (company.length())
    return company + "?";
  return d->isConnectable() ? "БЕЗ ИМЕНИ" : "ВЕЩАНИЕ";
}
void scanBLE(bool compare = false) {
  previousCount = compare ? found : -1;
  for (int j = 0; j < previousCount; j++)
    previousBLE[j] = nearby[j].address;
  newCount = 0;
  bleInfo = false;
  notice = "";
  found = -1;
  if (!finder) {
    if (!NimBLEDevice::init("Atlas"))
      return;
    finder = NimBLEDevice::getScan();
    finder->setActiveScan(true);
    finder->setMaxResults(32);
    finder->setInterval(90);
    finder->setWindow(80);
  }
  if (!finder->isScanning())
    finder->start(7000);
  idx = 0;
}
int bleCount() {
  if (!finder || finder->isScanning())
    return 0;
  if (found >= 0)
    return found;
  auto list = finder->getResults();
  found = 0;
  int named = 0, available = 0;
  for (int j = 0; j < list.getCount() && found < 32; j++) {
    auto d = list.getDevice(j);
    if (!d)
      continue;
    BleItem item;
    item.dev = d;
    item.address = d->getAddress().toString().c_str();
    item.address.toUpperCase();
    item.key = "b" + item.address;
    item.key.replace(":", "");
    item.alias = prefs.getString(item.key.c_str(), "");
    item.name = d->getName().c_str();
    item.name.trim();
    if (!item.name.length())
      item.name = d->getPayloadByType(0x08).c_str();
    item.name.trim();
    item.kind = deviceKind(d);
    item.signal = d->getRSSI();
    if (item.name.length())
      named++;
    if (d->isConnectable())
      available++;
    item.score = (item.alias.length() ? 600 : 0) +
                 (d->isConnectable() ? 300 : 0) +
                 (item.name.length() ? 150 : 0) + item.signal;
    item.appeared = previousCount >= 0;
    for (int k = 0; k < previousCount; k++) {
      if (previousBLE[k] == item.address) {
        item.appeared = false;
        break;
      }
    }
    if (item.appeared) {
      newCount++;
      item.score += 1500;
    }
    int pos = found++;
    while (pos && nearby[pos - 1].score < item.score) {
      nearby[pos] = nearby[pos - 1];
      --pos;
    }
    nearby[pos] = item;
  }
  Serial.printf("[BLE] total=%d named=%d connectable=%d\n", found, named,
                available);
  return found;
}
void saveAlias(String value) {
  if (!idx || idx > bleCount())
    return;
  auto &item = nearby[idx - 1];
  value.trim();
  if (value.length() ? prefs.putString(item.key.c_str(), value) > 0
                     : (!prefs.isKey(item.key.c_str()) ||
                        prefs.remove(item.key.c_str()))) {
    item.alias = value;
    notice = "OK";
  } else
    notice = "SAVE ERROR";
}
void connectBLE() {
  if (!finder || finder->isScanning())
    return;
  if (peer && peer->isConnected()) {
    peer->disconnect();
    notice = "OFF";
    return;
  }
  if (!idx) {
    scanBLE(true);
    return;
  }
  if (idx > bleCount())
    return;
  auto &item = nearby[idx - 1];
  auto dev = item.dev;
  if (!dev->isConnectable()) {
    notice = "ТОЛЬКО ВЕЩАНИЕ";
    return;
  }
  if (!dev)
    return;
  if (!peer)
    peer = NimBLEDevice::createClient();
  if (!peer)
    return;
  peer->setConnectTimeout(4000);
  if (!peer->connect(dev)) {
    notice = "ERROR";
    return;
  }
  notice = "GATT OK";
  auto remoteName = peer->getValue(NimBLEUUID((uint16_t)0x1800),
                                   NimBLEUUID((uint16_t)0x2a00));
  if (remoteName.size()) {
    String text(remoteName.c_str());
    text.trim();
    if (text.length())
      item.name = text;
  }
  if (!peer->isConnected()) {
    notice = "OFF";
    return;
  }
  auto hid = peer->getService("1812");
  if (!hid)
    return;
  auto boot = hid->getCharacteristic("2a33");
  auto proto = hid->getCharacteristic("2a4e");
  if (boot && proto)
    proto->writeValue((uint8_t)0, false);
  if (!boot)
    boot = hid->getCharacteristic("2a4d");
  if (boot && boot->canNotify() &&
      boot->subscribe(true, [](NimBLERemoteCharacteristic *, uint8_t *b,
                               size_t n, bool) { mouseData(b, n); }))
    notice = "HID OK";
}
