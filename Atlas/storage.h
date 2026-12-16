#pragma once
#include "src/msc_host_vfs.h"
#include <dirent.h>
#include <sys/stat.h>
QueueHandle_t usbQueue;
msc_host_device_handle_t drive = nullptr;
msc_host_vfs_handle_t volume = nullptr;
String usbStatus = "ОЖИДАНИЕ USB", folder = "/usb", files[192], preview[9];
unsigned countFiles = 0, cursor = 0;
bool reading = false;
static unsigned wireMask = 0;
static bool mapping = false;
#include "soc/usb_struct.h"
static bool hostReady = false, mscReady = false;
static unsigned portBits = 0, enumerated = 0, attachCount = 0;
static volatile unsigned lostEvents = 0;
static esp_err_t usbLog(const char *stage, esp_err_t err) {
  Serial.printf("[USB %lu] %s %s (0x%x)\n", millis(), stage,
                esp_err_to_name(err), unsigned(err));
  return err;
}
static bool tracePort() {
  static uint32_t last = 0, report = 0;
  uint32_t now = millis();
  if (now - last < 25)
    return false;
  last = now;
  unsigned bits = 0, n = 0;
  int clients = 0;
  if (hostReady) {
    // Read only. HPRT bit 0 connected, 2 enabled, 10:11 line state.
    uint32_t raw = USB0.hprt;
    bits = raw & 0xc05;
    usb_host_lib_info_t info = {};
    if (usb_host_lib_info(&info) == ESP_OK) {
      n = info.num_devices;
      clients = info.num_clients;
    }
  }
  bool changed = (bits & 5) != (portBits & 5) || n != enumerated;
  if ((bits & 1) && !(portBits & 1))
    ++attachCount;
  bool log = changed || (!n && bits != portBits && now - report > 100) ||
             now - report >= 2000;
  portBits = bits;
  enumerated = n;
  if (log) {
    report = now;
    Serial.printf(
        "[USB %lu] host=%d msc=%d clients=%d conn=%u enabled=%u line=%u "
        "enum=%u attaches=%u drive=%d mounted=%d dropped=%u\n",
        now, hostReady, mscReady, clients, bits & 1, (bits >> 2) & 1,
        bits >> 10, n, attachCount, drive != nullptr, volume != nullptr,
        lostEvents);
  }
  return changed && !mapping && !drive;
}
void startUSB() {
  usbQueue = xQueueCreate(8, sizeof(msc_host_event_t));
  usb_host_config_t h = {};
  h.intr_flags = ESP_INTR_FLAG_LEVEL1;
  if (!usbQueue || usbLog("host_install", usb_host_install(&h)) != ESP_OK) {
    usbStatus = "HOST ERROR";
    return;
  }
  if (xTaskCreate(
          [](void *) {
            for (;;) {
              uint32_t flags;
              usb_host_lib_handle_events(portMAX_DELAY, &flags);
            }
          },
          "host", 4096, nullptr, 5, nullptr) != pdPASS) {
    usbStatus = "TASK ERROR";
    return;
  }
  hostReady = true;
  msc_host_driver_config_t c = {};
  c.create_backround_task = true;
  c.stack_size = 6144;
  c.task_priority = 5;
  c.core_id = tskNO_AFFINITY;
  c.callback = [](const msc_host_event_t *e, void *) {
    if (xQueueSend(usbQueue, e, 0) != pdTRUE)
      ++lostEvents;
  };
  mscReady = usbLog("msc_install", msc_host_install(&c)) == ESP_OK;
  if (!mscReady)
    usbStatus = "MSC ERROR";
}
void scanFolder() {
  cursor = 0;
  reading = false;
  countFiles = 1;
  files[0] = folder == "/usb" ? "[EJECT]" : "[..]";
  DIR *d = opendir(folder.c_str());
  if (!d) {
    usbStatus = "DIR ERROR";
    return;
  }
  usbStatus = "USB / FAT";
  while (auto e = readdir(d)) {
    if (e->d_name[0] == '.')
      continue;
    if (countFiles == 192) {
      usbStatus = "USB / LIMIT 191";
      break;
    }
    files[countFiles++] = String(e->d_type == DT_DIR ? "/" : "") + e->d_name;
  }
  closedir(d);
}
void releaseDrive() {
  if (volume) {
    msc_host_vfs_unregister(volume);
    volume = nullptr;
  }
  if (drive) {
    msc_host_uninstall_device(drive);
    drive = nullptr;
  }
  folder = "/usb";
  countFiles = cursor = 0;
  reading = false;
}
bool pollUSB() {
  bool refresh = tracePort();
  msc_host_event_t e;
  if (!usbQueue || !xQueueReceive(usbQueue, &e, 0))
    return refresh;
  Serial.printf("[USB] MSC event=%s\n",
                e.event == msc_host_event_t::MSC_DEVICE_CONNECTED ? "connected"
                                                                  : "gone");
  if (e.event == msc_host_event_t::MSC_DEVICE_CONNECTED && !drive) {
    esp_vfs_fat_mount_config_t cfg = {};
    cfg.max_files = 3;
    cfg.format_if_mount_failed = false;
    if (usbLog("device_install",
               msc_host_install_device(e.device.address, &drive)) != ESP_OK) {
      drive = nullptr;
      usbStatus = "DEVICE ERROR";
    } else if (usbLog("FAT_mount", msc_host_vfs_register(drive, "/usb", &cfg,
                                                         &volume)) != ESP_OK) {
      volume = nullptr;
      usbStatus = "FAT MOUNT ERROR";
    } else
      scanFolder();
  } else if (e.event == msc_host_event_t::MSC_DEVICE_DISCONNECTED &&
             drive == e.device.handle) {
    releaseDrive();
    usbStatus = "ОЖИДАНИЕ USB";
  }
  return true;
}
