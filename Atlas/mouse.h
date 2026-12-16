// USB HID boot mouse, serviced in the UI thread. A transfer is owned until its
// callback returns.
namespace Pointer {
usb_host_client_handle_t client = nullptr;
usb_device_handle_t dev = nullptr;
usb_transfer_t *ctrl = nullptr, *input = nullptr;
uint8_t pending = 0, iface = 0;
bool gone = false, waiting = false, claimed = false;
void event(const usb_host_client_event_msg_t *e, void *) {
  if (e->event == USB_HOST_CLIENT_EVENT_NEW_DEV)
    pending = e->new_dev.address;
  else if (e->event == USB_HOST_CLIENT_EVENT_DEV_GONE &&
           dev == e->dev_gone.dev_hdl)
    gone = true;
}
void begin() {
  usb_host_client_config_t c = {};
  c.max_num_event_msg = 6;
  c.async.client_event_callback = event;
  if (hostReady)
    usbLog("mouse", usb_host_client_register(&c, &client));
}
// Request report protocol only for a layout that we can actually decode.
// Otherwise retain support for the standard three-byte boot protocol.
bool inspecting = false;
int reportId = -1;
struct Field {
  int offset = -1, width = 0;
  int extract(const uint8_t *data, int length, bool sign = true) const {
    if (offset < 0 || width < 1 || width > 16 || offset + width > length * 8)
      return 0;
    int v = 0;
    for (int i = 0; i < width; i++) {
      int bit = offset + i;
      v |= ((data[bit / 8] >> (bit % 8)) & 1) << i;
    }
    if (sign && (v & (1 << (width - 1))))
      v -= 1 << width;
    return v;
  }
};
Field buttons, xAxis, yAxis, wheel;
int wheelLayout(const uint8_t *p, int n) {
  int bits = 0, size = 0, count = 0, id = 0, page = 0, usage[12] = {}, num = 0;
  buttons = xAxis = yAxis = wheel = Field{};
  for (int pos = 0; pos < n;) {
    int tag = p[pos++];
    if (tag == 0xfe)
      return -1;
    int len = tag & 3;
    if (len == 3)
      len = 4;
    if (pos + len > n)
      return -1;
    unsigned v = le(p + pos, len);
    pos += len;
    switch (tag & 0xfc) {
    case 0x04:
      page = v;
      break;
    case 0x74:
      if (v > 32)
        return -1;
      size = v;
      break;
    case 0x94:
      if (v > 256)
        return -1;
      count = v;
      break;
    case 0x84:
      id = v;
      bits = 0;
      buttons = xAxis = yAxis = wheel = Field{};
      break;
    case 0x08:
      if (num < 12)
        usage[num++] = v;
      break;
    case 0x80:
      if (page == 9 && size == 1 && count >= 2 && !(v & 1) &&
          buttons.offset < 0)
        buttons = {bits, 2};
      if (page == 1 && size >= 2 && size <= 16 && (v & 4) && !(v & 1)) {
        for (int j = 0; j < num && j < count; j++) {
          Field f{bits + j * size, size};
          if (usage[j] == 0x30)
            xAxis = f;
          if (usage[j] == 0x31)
            yAxis = f;
          if (usage[j] == 0x38)
            wheel = f;
        }
      }
      if (buttons.offset >= 0 && xAxis.offset >= 0 && yAxis.offset >= 0 &&
          wheel.offset >= 0)
        return id;
      bits += count * size;
      num = 0;
      break;
    default:
      if ((tag & 12) == 0)
        num = 0;
    }
  }
  return -1;
}
bool protocol() {
  uint8_t request[] = {0x21, 11, uint8_t(reportId >= 0), 0, iface, 0, 0, 0};
  memcpy(ctrl->data_buffer, request, 8);
  ctrl->num_bytes = 8;
  return usb_host_transfer_submit_control(client, ctrl) == ESP_OK;
}
void receive(usb_transfer_t *t) {
  waiting = false;
  if (gone)
    return;
  if (t == ctrl && inspecting) {
    inspecting = false;
    if (t->status == USB_TRANSFER_STATUS_COMPLETED && t->actual_num_bytes > 8)
      reportId = wheelLayout(t->data_buffer + 8, t->actual_num_bytes - 8);
    Serial.printf(
        "[HID] descriptor=%d status=%d layout=%d axes=%d/%d wheel=%d\n",
        t->actual_num_bytes, t->status, reportId, xAxis.width, yAxis.width,
        wheel.offset);
    if (reportId < 0 && t->status == USB_TRANSFER_STATUS_COMPLETED) {
      for (int i = 8; i < t->actual_num_bytes && i < 168; i++)
        Serial.printf("%02x", t->data_buffer[i]);
      Serial.println();
    }
    waiting = protocol();
    gone = !waiting;
    return;
  }
  if (t->status != USB_TRANSFER_STATUS_COMPLETED) {
    if (t == ctrl && reportId >= 0) {
      reportId = -1;
      waiting = protocol();
      gone = !waiting;
      return;
    }
    gone = true;
    return;
  }
  if (t == input) {
    int len = t->actual_num_bytes;
    if (reportId < 0)
      usbReport(t->data_buffer, len);
    else if (len > 0 && (!reportId || t->data_buffer[0] == reportId)) {
      const uint8_t *p = t->data_buffer + (reportId ? 1 : 0);
      if (reportId)
        len--;
      int x = xAxis.extract(p, len), y = yAxis.extract(p, len),
          z = wheel.extract(p, len);
      uint8_t sample[] = {uint8_t(buttons.extract(p, len, false)),
                          uint8_t(constrain(x, -127, 127)),
                          uint8_t(constrain(y, -127, 127)),
                          uint8_t(constrain(z, -127, 127))};
      usbReport(sample, 4);
    }
  }
  waiting = usb_host_transfer_submit(input) == ESP_OK;
  gone = !waiting;
}
bool configure() {
  const usb_config_desc_t *cfg;
  if (usb_host_get_active_config_descriptor(dev, &cfg) != ESP_OK)
    return false;
  auto p = (const uint8_t *)cfg;
  bool match = false;
  int descriptorLen = 0;
  reportId = -1;
  inspecting = false;
  for (int i = 0; i + 2 <= cfg->wTotalLength;) {
    auto a = p + i;
    if (a[0] < 2 || i + a[0] > cfg->wTotalLength)
      return false;
    i += a[0];
    if (a[1] == 4) {
      match = a[0] >= 9 && !a[3] && a[5] == 3 && a[6] == 1 && a[7] == 2;
      if (match)
        iface = a[2];
    }
    if (match && a[1] == 0x21 && a[0] >= 9 && a[6] == 0x22)
      descriptorLen = le(a + 7, 2);
    if (!match || a[1] != 5 || a[0] < 7 || !(a[2] & 128) || (a[3] & 3) != 3)
      continue;
    int size = le(a + 4, 2);
    if (size < 3 || size > 64)
      return false;
    if (usb_host_interface_claim(client, dev, iface, 0) != ESP_OK)
      return false;
    claimed = true;
    if (usb_host_transfer_alloc(size, 0, &input) != ESP_OK ||
        usb_host_transfer_alloc(520, 0, &ctrl) != ESP_OK)
      return false;
    input->device_handle = dev;
    input->bEndpointAddress = a[2];
    input->num_bytes = size;
    input->callback = receive;
    ctrl->device_handle = dev;
    ctrl->bEndpointAddress = 0;
    ctrl->num_bytes = 8;
    ctrl->callback = receive;
    if (descriptorLen > 0 && descriptorLen <= 512) {
      uint8_t req[] = {0x81,
                       6,
                       0,
                       0x22,
                       iface,
                       0,
                       uint8_t(descriptorLen),
                       uint8_t(descriptorLen >> 8)};
      memcpy(ctrl->data_buffer, req, 8);
      ctrl->num_bytes = descriptorLen + 8;
      inspecting = true;
      waiting = usb_host_transfer_submit_control(client, ctrl) == ESP_OK;
      if (!waiting)
        inspecting = false;
    }
    if (!inspecting)
      waiting = protocol();
    return waiting;
  }
  return false;
}
void poll() {
  if (!client)
    return;
  usb_host_client_handle_events(client, 0);
  if (gone && !waiting && dev) {
    if (claimed)
      usbReport(nullptr, 0);
    if (claimed)
      usb_host_interface_release(client, dev, iface);
    if (input)
      usb_host_transfer_free(input);
    if (ctrl)
      usb_host_transfer_free(ctrl);
    usb_host_device_close(client, dev);
    input = ctrl = nullptr;
    dev = nullptr;
    gone = claimed = false;
  }
  if (!dev && pending) {
    uint8_t addr = pending;
    pending = 0;
    if (usb_host_device_open(client, addr, &dev) == ESP_OK) {
      gone = !configure();
      if (!gone)
        Serial.println("[ATLAS] USB HID boot");
    }
  }
}
} // namespace Pointer
